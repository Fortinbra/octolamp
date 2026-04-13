#include "octolamp/connectivity.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "octolamp/config.h"
#include "octolamp/storage.h"
#include "octolamp/led_strip.h"
#include "dhcpserver.h"
#include "dnsserver.h"
#include "hardware/sync.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/tcp.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"

#define OCTOLAMP_CONNECTIVITY_HTTP_PORT 80
#define OCTOLAMP_CONNECTIVITY_HTTP_POLL_INTERVAL_S 5
#define OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT 2
#define OCTOLAMP_CONNECTIVITY_REQUEST_BUFFER_LENGTH 512
#define OCTOLAMP_CONNECTIVITY_RESPONSE_HEADER_LENGTH 384
#define OCTOLAMP_CONNECTIVITY_RESPONSE_BODY_LENGTH 6144
#define OCTOLAMP_CONNECTIVITY_METHOD_LENGTH 8
#define OCTOLAMP_CONNECTIVITY_URI_LENGTH 160
#define OCTOLAMP_CONNECTIVITY_QUERY_VALUE_LENGTH 64

#define OCTOLAMP_CONNECTIVITY_STATION_CONNECT_TIMEOUT_MS 15000
#define OCTOLAMP_CONNECTIVITY_STATION_POLL_INTERVAL_MS 500
#define OCTOLAMP_CONNECTIVITY_STATION_CONNECTED_PORTAL_GRACE_MS 10000

typedef struct octolamp_http_connection_state
{
    bool in_use;
    bool close_pending;
    struct tcp_pcb *pcb;
    size_t sent_length;
    size_t queued_length;
    size_t header_length;
    size_t body_length;
    char request[OCTOLAMP_CONNECTIVITY_REQUEST_BUFFER_LENGTH];
    char headers[OCTOLAMP_CONNECTIVITY_RESPONSE_HEADER_LENGTH];
    char body[OCTOLAMP_CONNECTIVITY_RESPONSE_BODY_LENGTH];
} octolamp_http_connection_state_t;

typedef enum octolamp_connectivity_wifi_failure_reason
{
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NONE = 0,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_START_FAILED,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_TIMEOUT,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_TIMEOUT,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_AUTH,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NETWORK_NOT_FOUND,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_FAILED,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_CONNECTION_LOST,
    OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_LOST,
} octolamp_connectivity_wifi_failure_reason_t;

typedef struct octolamp_connectivity_runtime
{
    volatile octolamp_connectivity_state_t state;
    volatile bool has_animation_mode_selection;
    volatile octolamp_animation_mode_t selected_animation_mode;
    volatile bool has_led_count_selection;
    volatile size_t selected_led_count;
    bool cyw43_initialized;
    bool ap_mode_enabled;
    bool station_mode_enabled;
    struct tcp_pcb *server_pcb;
    ip_addr_t gateway;
    ip_addr_t netmask;
    dhcp_server_t dhcp_server;
    dns_server_t dns_server;
    char station_ip_str[16];
    absolute_time_t station_connect_start;
    absolute_time_t portal_shutdown_deadline;
    uint32_t station_poll_count;
    bool portal_shutdown_pending;
    octolamp_connectivity_wifi_failure_reason_t wifi_failure_reason;
    volatile bool pending_animation_mode_save;
    volatile octolamp_animation_mode_t pending_animation_mode;
    volatile bool pending_led_count_save;
    volatile size_t pending_led_count;
    volatile bool pending_wifi_credentials_save;
    octolamp_wifi_credentials_t pending_wifi_credentials;
    volatile uint32_t http_drop_count;
    volatile uint32_t http_error_count;
    volatile err_t http_last_error;
    uint32_t http_drop_count_reported;
    uint32_t http_error_count_reported;
} octolamp_connectivity_runtime_t;

static octolamp_connectivity_runtime_t s_runtime = {
    .state = OCTOLAMP_CONNECTIVITY_STARTING,
    .has_animation_mode_selection = false,
    .selected_animation_mode = OCTOLAMP_DEFAULT_ANIMATION_MODE,
    .has_led_count_selection = false,
    .selected_led_count = OCTOLAMP_DEFAULT_LED_COUNT,
    .station_ip_str = "0.0.0.0",
    .wifi_failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NONE,
};

static octolamp_http_connection_state_t s_http_connections[OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT];
static uint32_t s_http_accept_count = 0u;
static int s_station_last_link_status = -999;
static absolute_time_t s_station_last_log_time;

static const char *octolamp_connectivity_link_status_label(int link_status)
{
    switch (link_status)
    {
    case CYW43_LINK_DOWN:
        return "down";
    case CYW43_LINK_JOIN:
        return "join";
    case CYW43_LINK_NOIP:
        return "noip";
    case CYW43_LINK_FAIL:
        return "fail";
    case CYW43_LINK_NONET:
        return "nonet";
    case CYW43_LINK_BADAUTH:
        return "badauth";
    case CYW43_LINK_UP:
        return "up";
    default:
        return "unknown";
    }
}

static void octolamp_connectivity_format_ip(const ip_addr_t *addr, char *buffer, size_t length)
{
    if ((buffer == NULL) || (length == 0u))
    {
        return;
    }

    if (IP_IS_V4(addr))
    {
        ip4addr_ntoa_r(ip_2_ip4(addr), buffer, (int)length);
        return;
    }

    snprintf(buffer, length, "unknown");
}

static void octolamp_connectivity_reset_http_connection_state(
    octolamp_http_connection_state_t *connection_state,
    bool in_use
)
{
    if (connection_state == NULL)
    {
        return;
    }

    connection_state->in_use = in_use;
    connection_state->close_pending = false;
    connection_state->pcb = NULL;
    connection_state->sent_length = 0u;
    connection_state->queued_length = 0u;
    connection_state->header_length = 0u;
    connection_state->body_length = 0u;
}

static octolamp_http_connection_state_t *octolamp_connectivity_reserve_http_connection_state(void)
{
    for (size_t index = 0; index < OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT; ++index)
    {
        octolamp_http_connection_state_t *const connection_state = &s_http_connections[index];

        if (!connection_state->in_use)
        {
            octolamp_connectivity_reset_http_connection_state(connection_state, true);
            return connection_state;
        }
    }

    return NULL;
}

static void octolamp_connectivity_release_http_connection_state(octolamp_http_connection_state_t *connection_state)
{
    if (connection_state == NULL)
    {
        return;
    }

    octolamp_connectivity_reset_http_connection_state(connection_state, false);
}

static void octolamp_connectivity_detach_http_callbacks(struct tcp_pcb *client_pcb)
{
    if (client_pcb == NULL)
    {
        return;
    }

    tcp_arg(client_pcb, NULL);
    tcp_poll(client_pcb, NULL, 0);
    tcp_sent(client_pcb, NULL);
    tcp_recv(client_pcb, NULL);
    tcp_err(client_pcb, NULL);
}

static void octolamp_connectivity_note_http_drop(void)
{
    const uint32_t interrupts = save_and_disable_interrupts();
    ++s_runtime.http_drop_count;
    restore_interrupts(interrupts);
}

static void octolamp_connectivity_note_http_error(err_t err)
{
    const uint32_t interrupts = save_and_disable_interrupts();
    s_runtime.http_last_error = err;
    ++s_runtime.http_error_count;
    restore_interrupts(interrupts);
}

static void octolamp_connectivity_report_http_diagnostics(void)
{
    uint32_t drop_count = 0u;
    uint32_t error_count = 0u;
    err_t last_error = ERR_OK;

    const uint32_t interrupts = save_and_disable_interrupts();
    drop_count = s_runtime.http_drop_count;
    error_count = s_runtime.http_error_count;
    last_error = s_runtime.http_last_error;
    restore_interrupts(interrupts);

    if (drop_count != s_runtime.http_drop_count_reported)
    {
        printf(
            "Connectivity HTTP dropped %lu connection(s) (limit %u).\n",
            (unsigned long)drop_count,
            (unsigned)OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT
        );
        s_runtime.http_drop_count_reported = drop_count;
    }

    if (error_count != s_runtime.http_error_count_reported)
    {
        printf(
            "Connectivity HTTP client error: %d (count %lu)\n",
            (int)last_error,
            (unsigned long)error_count
        );
        s_runtime.http_error_count_reported = error_count;
    }
}

static err_t octolamp_connectivity_close_http_connection(
    octolamp_http_connection_state_t *connection_state,
    struct tcp_pcb *client_pcb,
    err_t close_error
)
{
    if (connection_state == NULL)
    {
        if (client_pcb != NULL)
        {
            octolamp_connectivity_detach_http_callbacks(client_pcb);

            if (tcp_close(client_pcb) != ERR_OK)
            {
                tcp_abort(client_pcb);
                return ERR_ABRT;
            }
        }

        return close_error;
    }

    connection_state->close_pending = false;

    if (client_pcb != NULL)
    {
        const err_t err = tcp_close(client_pcb);

        if (err == ERR_MEM)
        {
            connection_state->close_pending = true;
            return ERR_OK;
        }

        if (err != ERR_OK)
        {
            octolamp_connectivity_detach_http_callbacks(client_pcb);
            tcp_abort(client_pcb);
            close_error = ERR_ABRT;
        }
    }

    octolamp_connectivity_release_http_connection_state(connection_state);
    return close_error;
}

static err_t octolamp_connectivity_close_http_connection_from_recv(
    octolamp_http_connection_state_t *connection_state,
    struct tcp_pcb *client_pcb,
    err_t close_error
)
{
    const err_t err = octolamp_connectivity_close_http_connection(connection_state, client_pcb, close_error);
    return err == ERR_ABRT ? ERR_ABRT : ERR_OK;
}

static size_t octolamp_connectivity_response_total_length(const octolamp_http_connection_state_t *connection_state)
{
    return connection_state->header_length + connection_state->body_length;
}

static bool octolamp_connectivity_response_fully_queued(const octolamp_http_connection_state_t *connection_state)
{
    return connection_state->queued_length >= octolamp_connectivity_response_total_length(connection_state);
}

static bool octolamp_connectivity_response_fully_sent(const octolamp_http_connection_state_t *connection_state)
{
    return connection_state->sent_length >= octolamp_connectivity_response_total_length(connection_state);
}

static void octolamp_connectivity_close_http_server(void)
{
    if (s_runtime.server_pcb != NULL)
    {
        cyw43_arch_lwip_begin();
        tcp_arg(s_runtime.server_pcb, NULL);
        tcp_close(s_runtime.server_pcb);
        cyw43_arch_lwip_end();
        s_runtime.server_pcb = NULL;
    }
}

static const struct netif *octolamp_connectivity_station_netif(void)
{
    return &cyw43_state.netif[CYW43_ITF_STA];
}

static int octolamp_connectivity_station_link_status(void)
{
    return cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
}

static bool octolamp_connectivity_station_has_dhcp_lease(void)
{
    if (!s_runtime.station_mode_enabled)
    {
        return false;
    }

    const struct netif *const netif = octolamp_connectivity_station_netif();

    if (!netif_is_up(netif))
    {
        return false;
    }

    return !ip4_addr_isany_val(*netif_ip4_addr(netif));
}

static void octolamp_connectivity_stop_access_point(void)
{
    if (!s_runtime.ap_mode_enabled)
    {
        return;
    }

    cyw43_arch_lwip_begin();
    dns_server_deinit(&s_runtime.dns_server);
    dhcp_server_deinit(&s_runtime.dhcp_server);
    cyw43_arch_disable_ap_mode();
    cyw43_arch_lwip_end();

    s_runtime.ap_mode_enabled = false;
}

static void octolamp_connectivity_stop_station_mode(void)
{
    if (s_runtime.station_mode_enabled)
    {
        cyw43_arch_lwip_begin();
        cyw43_wifi_leave(&cyw43_state, CYW43_ITF_STA);
        cyw43_arch_lwip_end();
        s_runtime.station_mode_enabled = false;
    }

    snprintf(s_runtime.station_ip_str, sizeof(s_runtime.station_ip_str), "0.0.0.0");
    s_runtime.portal_shutdown_pending = false;
}

static void octolamp_connectivity_update_station_ip(void)
{
    const struct netif *const netif = octolamp_connectivity_station_netif();

    if (octolamp_connectivity_station_has_dhcp_lease())
    {
        ip4addr_ntoa_r(netif_ip4_addr(netif), s_runtime.station_ip_str, sizeof(s_runtime.station_ip_str));
    }
    else
    {
        snprintf(s_runtime.station_ip_str, sizeof(s_runtime.station_ip_str), "0.0.0.0");
    }
}

static bool octolamp_connectivity_is_station_connected(void)
{
    return octolamp_connectivity_station_link_status() == CYW43_LINK_UP &&
           octolamp_connectivity_station_has_dhcp_lease();
}

static void octolamp_connectivity_clear_wifi_failure(void)
{
    s_runtime.wifi_failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NONE;
}

static void octolamp_connectivity_record_wifi_failure(octolamp_connectivity_wifi_failure_reason_t reason)
{
    s_runtime.wifi_failure_reason = reason;
}

static bool octolamp_connectivity_start_station_mode(const octolamp_wifi_credentials_t *credentials)
{
    if (credentials == NULL || credentials->ssid[0] == '\0')
    {
        printf("Connectivity: cannot start station mode without SSID.\n");
        return false;
    }

    if (!s_runtime.cyw43_initialized)
    {
        printf("Connectivity: CYW43 not initialized, cannot start station mode.\n");
        return false;
    }

    octolamp_connectivity_stop_station_mode();
    cyw43_arch_enable_sta_mode();
    s_runtime.station_mode_enabled = true;
    s_runtime.station_connect_start = get_absolute_time();
    s_runtime.station_poll_count = 0u;
    s_runtime.portal_shutdown_pending = false;
    octolamp_connectivity_clear_wifi_failure();
    s_runtime.state = OCTOLAMP_CONNECTIVITY_STATION_CONNECTING;
    s_station_last_link_status = -999;
    s_station_last_log_time = s_runtime.station_connect_start;

    printf(
        "Connectivity: connecting to Wi-Fi SSID '%s' (timeout %u ms)...\n",
        credentials->ssid,
        OCTOLAMP_CONNECTIVITY_STATION_CONNECT_TIMEOUT_MS
    );

    const uint32_t auth = (credentials->password[0] != '\0') ? CYW43_AUTH_WPA2_AES_PSK : CYW43_AUTH_OPEN;

    const int result = cyw43_arch_wifi_connect_async(
        credentials->ssid,
        credentials->password[0] != '\0' ? credentials->password : NULL,
        auth
    );

    if (result != 0)
    {
        printf("Connectivity: Wi-Fi connect request failed with code %d.\n", result);
        octolamp_connectivity_record_wifi_failure(OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_START_FAILED);
        octolamp_connectivity_stop_station_mode();
        s_runtime.state = s_runtime.ap_mode_enabled ? OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL : OCTOLAMP_CONNECTIVITY_STARTING;
        return false;
    }

    return true;
}

static bool octolamp_connectivity_start_access_point(void);

static void octolamp_connectivity_fallback_to_portal(octolamp_connectivity_wifi_failure_reason_t reason)
{
    printf("Connectivity: falling back to captive portal mode.\n");
    octolamp_connectivity_record_wifi_failure(reason);
    octolamp_connectivity_stop_station_mode();

    if (!octolamp_connectivity_start_access_point())
    {
        printf("Connectivity: failed to start access point after station failure.\n");
        s_runtime.state = OCTOLAMP_CONNECTIVITY_ERROR;
    }
}

static bool octolamp_connectivity_poll_station_connecting(void)
{
    s_runtime.station_poll_count++;
    octolamp_connectivity_update_station_ip();

    const absolute_time_t now = get_absolute_time();
    const int64_t elapsed_ms = absolute_time_diff_us(s_runtime.station_connect_start, now) / 1000;
    const int link_status = octolamp_connectivity_station_link_status();

    if (link_status != s_station_last_link_status)
    {
        printf(
            "Connectivity: station link status %s (%d).\n",
            octolamp_connectivity_link_status_label(link_status),
            link_status
        );
        s_station_last_link_status = link_status;
        s_station_last_log_time = now;
    }
    else if (absolute_time_diff_us(s_station_last_log_time, now) >= 5000000)
    {
        printf(
            "Connectivity: station still %s after %lld ms.\n",
            octolamp_connectivity_link_status_label(link_status),
            elapsed_ms
        );
        s_station_last_log_time = now;
    }

    if (octolamp_connectivity_is_station_connected())
    {
        s_runtime.state = OCTOLAMP_CONNECTIVITY_STATION_CONNECTED;
        s_runtime.portal_shutdown_pending = s_runtime.ap_mode_enabled;
        s_runtime.portal_shutdown_deadline = make_timeout_time_ms(OCTOLAMP_CONNECTIVITY_STATION_CONNECTED_PORTAL_GRACE_MS);
        printf(
            "Connectivity: Wi-Fi connected with DHCP address %s.\n",
            s_runtime.station_ip_str
        );
        return true;
    }

    if (link_status == CYW43_LINK_FAIL ||
        link_status == CYW43_LINK_NONET ||
        link_status == CYW43_LINK_BADAUTH)
    {
        octolamp_connectivity_wifi_failure_reason_t failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_FAILED;

        if (link_status == CYW43_LINK_NONET)
        {
            failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NETWORK_NOT_FOUND;
        }
        else if (link_status == CYW43_LINK_BADAUTH)
        {
            failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_AUTH;
        }

        printf(
            "Connectivity: Wi-Fi connection failed (link_status=%d) after %lld ms.\n",
            link_status,
            elapsed_ms
        );
        octolamp_connectivity_fallback_to_portal(failure_reason);
        return false;
    }

    if (elapsed_ms >= OCTOLAMP_CONNECTIVITY_STATION_CONNECT_TIMEOUT_MS)
    {
        if (link_status == CYW43_LINK_NOIP)
        {
            printf(
                "Connectivity: DHCP timed out after %lld ms without a local IP address.\n",
                elapsed_ms
            );
            octolamp_connectivity_fallback_to_portal(OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_TIMEOUT);
            return false;
        }

        printf(
            "Connectivity: Wi-Fi join timed out after %lld ms (link_status=%d).\n",
            elapsed_ms,
            link_status
        );
        octolamp_connectivity_fallback_to_portal(OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_TIMEOUT);
        return false;
    }

    return true;
}

static bool octolamp_connectivity_poll_station_connected(void)
{
    octolamp_connectivity_update_station_ip();

    if (!octolamp_connectivity_is_station_connected())
    {
        const int link_status = octolamp_connectivity_station_link_status();

        if (link_status == CYW43_LINK_NOIP)
        {
            printf("Connectivity: DHCP lease lost, reverting to captive portal.\n");
            octolamp_connectivity_fallback_to_portal(OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_LOST);
            return false;
        }

        printf("Connectivity: Wi-Fi connection lost, reverting to captive portal.\n");
        octolamp_connectivity_fallback_to_portal(OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_CONNECTION_LOST);
        return false;
    }

    if (s_runtime.portal_shutdown_pending && time_reached(s_runtime.portal_shutdown_deadline))
    {
        printf("Connectivity: local Wi-Fi is stable; closing captive portal access point.\n");
        octolamp_connectivity_stop_access_point();
        s_runtime.portal_shutdown_pending = false;
    }

    return true;
}

static bool octolamp_connectivity_queue_animation_mode_selection(octolamp_animation_mode_t mode)
{
    if (!octolamp_animation_mode_is_valid(mode))
    {
        printf("Connectivity rejected invalid queued animation mode value: %d\n", (int)mode);
        return false;
    }

    const uint32_t interrupts = save_and_disable_interrupts();
    const bool already_pending = s_runtime.pending_animation_mode_save;

    if (!already_pending)
    {
        s_runtime.pending_animation_mode = mode;
        s_runtime.pending_animation_mode_save = true;
    }

    restore_interrupts(interrupts);

    if (already_pending)
    {
        printf("Connectivity deferred animation update because another update is still pending.\n");
        return false;
    }

    printf("Connectivity queued animation mode update: %s\n", octolamp_animation_mode_label(mode));
    return true;
}

static bool octolamp_connectivity_queue_led_count_selection(size_t led_count)
{
    if ((led_count == 0u) || (led_count > octolamp_led_strip_max_length()))
    {
        printf("Connectivity rejected invalid queued LED count value: %u\n", (unsigned)led_count);
        return false;
    }

    const uint32_t interrupts = save_and_disable_interrupts();
    const bool already_pending = s_runtime.pending_led_count_save;

    if (!already_pending)
    {
        s_runtime.pending_led_count = led_count;
        s_runtime.pending_led_count_save = true;
    }

    restore_interrupts(interrupts);

    if (already_pending)
    {
        printf("Connectivity deferred LED count update because another update is still pending.\n");
        return false;
    }

    printf("Connectivity queued LED count update: %u\n", (unsigned)led_count);
    return true;
}

static bool octolamp_connectivity_queue_wifi_credentials(const octolamp_wifi_credentials_t *credentials)
{
    if (credentials == NULL)
    {
        printf("Connectivity cannot queue null Wi-Fi credentials.\n");
        return false;
    }

    if (credentials->ssid[0] == '\0')
    {
        printf("Connectivity cannot queue Wi-Fi credentials with empty SSID.\n");
        return false;
    }

    const uint32_t interrupts = save_and_disable_interrupts();
    const bool already_pending = s_runtime.pending_wifi_credentials_save;

    if (!already_pending)
    {
        memcpy(&s_runtime.pending_wifi_credentials, credentials, sizeof(s_runtime.pending_wifi_credentials));
        s_runtime.pending_wifi_credentials_save = true;
    }

    restore_interrupts(interrupts);

    if (already_pending)
    {
        printf("Connectivity deferred Wi-Fi update because another update is still pending.\n");
        return false;
    }

    printf("Connectivity queued Wi-Fi credential update for SSID '%s'.\n", credentials->ssid);
    return true;
}

static void octolamp_connectivity_process_pending_requests(void)
{
    bool has_pending_animation_mode = false;
    octolamp_animation_mode_t pending_animation_mode = OCTOLAMP_DEFAULT_ANIMATION_MODE;
    bool has_pending_led_count = false;
    size_t pending_led_count = OCTOLAMP_DEFAULT_LED_COUNT;
    bool has_pending_wifi_credentials = false;
    octolamp_wifi_credentials_t pending_wifi_credentials = {0};

    const uint32_t interrupts = save_and_disable_interrupts();

    if (s_runtime.pending_animation_mode_save)
    {
        pending_animation_mode = (octolamp_animation_mode_t)s_runtime.pending_animation_mode;
        s_runtime.pending_animation_mode_save = false;
        has_pending_animation_mode = true;
    }

    if (s_runtime.pending_led_count_save)
    {
        pending_led_count = s_runtime.pending_led_count;
        s_runtime.pending_led_count_save = false;
        has_pending_led_count = true;
    }

    if (s_runtime.pending_wifi_credentials_save)
    {
        memcpy(&pending_wifi_credentials, &s_runtime.pending_wifi_credentials, sizeof(pending_wifi_credentials));
        s_runtime.pending_wifi_credentials_save = false;
        has_pending_wifi_credentials = true;
    }

    restore_interrupts(interrupts);

    if (has_pending_animation_mode)
    {
        printf("Connectivity applying queued animation mode: %s\n", octolamp_animation_mode_label(pending_animation_mode));

        if (!octolamp_connectivity_set_animation_mode_selection(pending_animation_mode))
        {
            printf(
                "Connectivity failed to apply queued animation mode: %s\n",
                octolamp_animation_mode_label(pending_animation_mode)
            );
        }
    }

    if (has_pending_led_count)
    {
        printf("Connectivity applying queued LED count: %u\n", (unsigned)pending_led_count);

        if (!octolamp_connectivity_set_led_count_selection(pending_led_count))
        {
            printf("Connectivity failed to apply queued LED count: %u\n", (unsigned)pending_led_count);
        }
    }

    if (has_pending_wifi_credentials)
    {
        printf("Connectivity applying queued Wi-Fi credentials for SSID '%s'.\n", pending_wifi_credentials.ssid);

        if (!octolamp_storage_save_wifi_credentials(&pending_wifi_credentials))
        {
            printf(
                "Connectivity failed to persist queued Wi-Fi credentials for SSID '%s'.\n",
                pending_wifi_credentials.ssid
            );
            return;
        }

        printf("Connectivity persisted queued Wi-Fi credentials for SSID '%s'.\n", pending_wifi_credentials.ssid);

        if (!octolamp_connectivity_start_station_mode(&pending_wifi_credentials))
        {
            printf(
                "Connectivity could not start queued Wi-Fi connection for SSID '%s'; remaining in setup mode.\n",
                pending_wifi_credentials.ssid
            );
        }
    }
}

static bool octolamp_connectivity_appendf(char *buffer, size_t buffer_length, size_t *used_length, const char *format, ...)
{
    if (*used_length >= buffer_length)
    {
        return false;
    }

    va_list args;
    va_start(args, format);
    const int written = vsnprintf(buffer + *used_length, buffer_length - *used_length, format, args);
    va_end(args);

    if ((written < 0) || ((size_t)written >= (buffer_length - *used_length)))
    {
        return false;
    }

    *used_length += (size_t)written;
    return true;
}

static bool octolamp_connectivity_snprintf(char *buffer, size_t buffer_length, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int written = vsnprintf(buffer, buffer_length, format, args);
    va_end(args);

    return (written >= 0) && ((size_t)written < buffer_length);
}

static int octolamp_connectivity_hex_digit_value(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    return -1;
}

static void octolamp_connectivity_url_decode(char *output, const char *input, size_t output_length)
{
    size_t out_idx = 0;

    while (*input && out_idx < output_length - 1)
    {
        if (*input == '%' && input[1] && input[2])
        {
            const int high = octolamp_connectivity_hex_digit_value(input[1]);
            const int low = octolamp_connectivity_hex_digit_value(input[2]);

            if (high >= 0 && low >= 0)
            {
                output[out_idx++] = (char)((high << 4) | low);
                input += 3;
                continue;
            }
        }
        else if (*input == '+')
        {
            output[out_idx++] = ' ';
            input++;
            continue;
        }

        output[out_idx++] = *input++;
    }

    output[out_idx] = '\0';
}

static const char *octolamp_connectivity_configured_wifi_ssid(void)
{
    const char *const ssid = octolamp_connectivity_wifi_ssid();
    return ssid[0] != '\0' ? ssid : "(none)";
}

static const char *octolamp_connectivity_wifi_status_badge_class(void)
{
    switch (s_runtime.state)
    {
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTED:
        return "status-ok";
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTING:
    case OCTOLAMP_CONNECTIVITY_STARTING:
        return "status-warn";
    case OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL:
        return octolamp_storage_has_wifi_credentials() ? "status-bad" : "status-warn";
    case OCTOLAMP_CONNECTIVITY_ERROR:
        return "status-bad";
    default:
        return "status-warn";
    }
}

static bool octolamp_connectivity_format_wifi_status_badge(char *buffer, size_t buffer_length)
{
    switch (s_runtime.state)
    {
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTING:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "connecting");
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTED:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "connected at %s", s_runtime.station_ip_str);
    case OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL:
        if (octolamp_storage_has_wifi_credentials())
        {
            return octolamp_connectivity_snprintf(buffer, buffer_length, "failed");
        }
        return octolamp_connectivity_snprintf(buffer, buffer_length, "not configured");
    case OCTOLAMP_CONNECTIVITY_ERROR:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "failed");
    case OCTOLAMP_CONNECTIVITY_STARTING:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "checking saved Wi-Fi");
    default:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "unknown");
    }
}

static const char *octolamp_connectivity_wifi_failure_detail(void)
{
    switch (s_runtime.wifi_failure_reason)
    {
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_START_FAILED:
        return "The lamp saved your credentials, but the Wi-Fi client could not start from them.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_TIMEOUT:
        return "The lamp timed out while trying to join the saved Wi-Fi network.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_TIMEOUT:
        return "The lamp joined the saved Wi-Fi network, but DHCP did not assign a local-network address in time.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_AUTH:
        return "The saved Wi-Fi password was rejected by the network.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NETWORK_NOT_FOUND:
        return "The saved Wi-Fi network was not found.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_JOIN_FAILED:
        return "The saved Wi-Fi join failed before the lamp could reach your local network.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_CONNECTION_LOST:
        return "The lamp lost its Wi-Fi connection and reopened setup mode.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_DHCP_LOST:
        return "The lamp lost its DHCP address and reopened setup mode.";
    case OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NONE:
    default:
        return "The lamp is serving its setup portal.";
    }
}

static bool octolamp_connectivity_format_wifi_status_detail(char *buffer, size_t buffer_length)
{
    const char *const ssid = octolamp_connectivity_configured_wifi_ssid();

    switch (s_runtime.state)
    {
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTING:
        return octolamp_connectivity_snprintf(
                   buffer,
                   buffer_length,
                   "Saved credentials for '%s' are in flash. The lamp is waiting for Wi-Fi join and a DHCP lease.",
                   ssid
               );
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTED:
        if (s_runtime.ap_mode_enabled)
        {
            return octolamp_connectivity_snprintf(
                       buffer,
                       buffer_length,
                       "Saved credentials for '%s' worked. The lamp is on your local network at http://%s and the setup portal will stay up briefly so you can note that address.",
                       ssid,
                       s_runtime.station_ip_str
                   );
        }

        return octolamp_connectivity_snprintf(
                   buffer,
                   buffer_length,
                   "Saved credentials for '%s' worked. The lamp is on your local network at http://%s.",
                   ssid,
                   s_runtime.station_ip_str
               );
    case OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL:
        if (octolamp_storage_has_wifi_credentials())
        {
            return octolamp_connectivity_snprintf(
                       buffer,
                       buffer_length,
                       "%s The lamp returned to setup mode so you can try '%s' again or enter a different network.",
                       octolamp_connectivity_wifi_failure_detail(),
                       ssid
                   );
        }

        return octolamp_connectivity_snprintf(
                   buffer,
                   buffer_length,
                   "No Wi-Fi credentials are saved yet. Enter them below to persist them across restarts and power cycles."
               );
    case OCTOLAMP_CONNECTIVITY_ERROR:
        return octolamp_connectivity_snprintf(
                   buffer,
                   buffer_length,
                   "The Wi-Fi hardware could not start, so the lamp cannot serve either local-network or setup traffic right now."
               );
    case OCTOLAMP_CONNECTIVITY_STARTING:
        return octolamp_connectivity_snprintf(
                   buffer,
                   buffer_length,
                   "The lamp is checking flash for saved Wi-Fi credentials before it decides between local-network mode and the setup portal."
               );
    default:
        return octolamp_connectivity_snprintf(buffer, buffer_length, "The lamp's Wi-Fi status is unavailable.");
    }
}

static const char *octolamp_connectivity_active_mode_source_label(void)
{
    return octolamp_connectivity_has_animation_mode_selection() ? "saved selection" : "firmware default";
}

static const char *octolamp_connectivity_active_mode_source_badge_class(void)
{
    return octolamp_connectivity_has_animation_mode_selection() ? "status-ok" : "status-warn";
}

static const char *octolamp_connectivity_active_led_count_source_label(void)
{
    return octolamp_connectivity_has_led_count_selection() ? "saved selection" : "firmware default";
}

static const char *octolamp_connectivity_active_led_count_source_badge_class(void)
{
    return octolamp_connectivity_has_led_count_selection() ? "status-ok" : "status-warn";
}

static const char *octolamp_connectivity_mode_description(const octolamp_animation_mode_option_t *option)
{
    if ((option == NULL) || (option->description == NULL) || (option->description[0] == '\0'))
    {
        return "This firmware build does not include a mode description.";
    }

    return option->description;
}

static bool octolamp_connectivity_append_page_start(
    char *buffer,
    size_t buffer_length,
    size_t *used_length,
    const char *title
)
{
    return octolamp_connectivity_appendf(
        buffer,
        buffer_length,
        used_length,
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>%s</title>"
        "<style>"
        "body{margin:0;background:#f8fafc;color:#0f172a;font-family:Arial,sans-serif;line-height:1.45}"
        "main{max-width:40rem;margin:0 auto;padding:1rem}section{background:#fff;border:1px solid #cbd5e1;border-radius:.75rem;padding:1rem}"
        "h1,h2,h3,p,ul{margin:.75rem 0}ul{padding-left:1.25rem}.status{display:inline-block;padding:.25rem .6rem;border-radius:999px;font-weight:700}"
        ".status-ok{background:#dcfce7;color:#166534}.status-warn{background:#fef3c7;color:#92400e}.status-bad{background:#fee2e2;color:#991b1b}"
        ".meta{margin:.5rem 0 0;padding-left:1.1rem}.meta li{margin:.25rem 0}.field{margin:.75rem 0}.field label{display:block;font-weight:700;margin-bottom:.25rem}"
        "input[type=text],input[type=password],input[type=number]{width:100%%;max-width:100%%;padding:.65rem;border:1px solid #94a3b8;border-radius:.4rem}"
        "fieldset{border:0;padding:0;margin:0}.mode-option{margin:.6rem 0;padding:.65rem;border:1px solid #cbd5e1;border-radius:.5rem}"
        "button,a.button-link{display:inline-block;border:0;border-radius:.45rem;background:#2563eb;color:#fff;padding:.7rem .95rem;font-weight:700;text-decoration:none}"
        "small{color:#475569}hr{border:0;border-top:1px solid #e2e8f0;margin:1rem 0}"
        "</style></head><body><main><section>",
        title
    );
}

static bool octolamp_connectivity_append_page_end(char *buffer, size_t buffer_length, size_t *used_length)
{
    return octolamp_connectivity_appendf(buffer, buffer_length, used_length, "</section></main></body></html>");
}

static bool octolamp_connectivity_append_wifi_status_section(
    char *buffer,
    size_t buffer_length,
    size_t *used_length
)
{
    char status_badge[64];
    char detail[320];

    if (!octolamp_connectivity_format_wifi_status_badge(status_badge, sizeof(status_badge)) ||
        !octolamp_connectivity_format_wifi_status_detail(detail, sizeof(detail)))
    {
        return false;
    }

    return octolamp_connectivity_appendf(
        buffer,
        buffer_length,
        used_length,
        "<hr>"
        "<h2>Wi-Fi status</h2>"
        "<p><span class=\"status %s\">%s</span></p>"
        "<ul class=\"meta\">"
        "<li>Saved SSID: %s</li>"
        "<li>Portal AP: %s</li>"
        "</ul>"
        "<p>%s</p>",
        octolamp_connectivity_wifi_status_badge_class(),
        status_badge,
        octolamp_connectivity_configured_wifi_ssid(),
        s_runtime.ap_mode_enabled ? "active" : "off",
        detail
    );
}

static bool octolamp_connectivity_append_mode_option(
    char *buffer,
    size_t buffer_length,
    size_t *used_length,
    const octolamp_animation_mode_option_t *option,
    octolamp_animation_mode_t active_mode
)
{
    if (option == NULL)
    {
        return false;
    }

    char note[80];
    note[0] = '\0';

    if ((option->mode == active_mode) && (option->mode == OCTOLAMP_DEFAULT_ANIMATION_MODE))
    {
        if (!octolamp_connectivity_snprintf(note, sizeof(note), "Active now. Startup default."))
        {
            return false;
        }
    }
    else if (option->mode == active_mode)
    {
        if (!octolamp_connectivity_snprintf(note, sizeof(note), "Active now."))
        {
            return false;
        }
    }
    else if (option->mode == OCTOLAMP_DEFAULT_ANIMATION_MODE)
    {
        if (!octolamp_connectivity_snprintf(note, sizeof(note), "Startup default."))
        {
            return false;
        }
    }

    if (!octolamp_connectivity_appendf(
            buffer,
            buffer_length,
            used_length,
            "<div class=\"mode-option\"><label><input type=\"radio\" name=\"mode\" value=\"%s\"%s> <strong>%s</strong></label>"
            "<br><small>%s%s%s</small>",
            option->slug,
            option->mode == active_mode ? " checked" : "",
            option->label,
            octolamp_connectivity_mode_description(option),
            note[0] != '\0' ? " " : "",
            note
        ))
    {
        return false;
    }

    return octolamp_connectivity_appendf(buffer, buffer_length, used_length, "</div>");
}

static bool octolamp_connectivity_build_portal_page(char *buffer, size_t buffer_length)
{
    const octolamp_animation_mode_t active_mode = octolamp_connectivity_selected_animation_mode();
    const size_t active_led_count = octolamp_connectivity_selected_led_count();
    size_t used_length = 0u;

    if (!octolamp_connectivity_append_page_start(buffer, buffer_length, &used_length, "Octolamp setup"))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
            buffer,
            buffer_length,
            &used_length,
            "<h1>Octolamp Setup</h1>"
            "<p>Join <strong>%s</strong>, then open this page to configure Wi-Fi, LED count, and the runtime animation.</p>"
            "<ul class=\"meta\">"
            "<li>Setup AP: %s</li>"
            "<li>Settings are saved to flash.</li>"
            "</ul>",
            OCTOLAMP_CAPTIVE_PORTAL_SSID,
            OCTOLAMP_CAPTIVE_PORTAL_SSID
        ))
    {
        return false;
    }

    if (!octolamp_connectivity_append_wifi_status_section(buffer, buffer_length, &used_length))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
            buffer,
            buffer_length,
            &used_length,
            "<h2>Wi-Fi Network</h2>"
            "<p>Enter your home Wi-Fi credentials. The lamp keeps this portal available until join and DHCP both succeed.</p>"
            "<form action=\"/wifi\" method=\"get\">"
            "<div class=\"field\">"
            "<label for=\"ssid\">Network name (SSID)</label>"
            "<input type=\"text\" id=\"ssid\" name=\"ssid\" maxlength=\"32\" value=\"%s\" required>"
            "</div>"
            "<div class=\"field\">"
            "<label for=\"password\">Password</label>"
            "<input type=\"password\" id=\"password\" name=\"password\" maxlength=\"63\" placeholder=\"%s\">"
            "<small>Leave the password empty only for open Wi-Fi networks.</small>"
            "</div>"
            "<button type=\"submit\">Save &amp; Connect</button>"
            "</form>",
            octolamp_storage_has_wifi_credentials() ? octolamp_connectivity_wifi_ssid() : "",
            octolamp_storage_has_wifi_credentials() ? "(enter WPA2 password or leave empty for open Wi-Fi)" : "(required for WPA2; leave empty for open Wi-Fi)"
        ))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
            buffer,
            buffer_length,
            &used_length,
            "<hr>"
            "<h2>LED Count</h2>"
            "<p><span class=\"status %s\">Active LEDs: %u</span></p>"
            "<ul class=\"meta\"><li>Source: %s</li><li>Firmware default: %u LEDs</li><li>Portal changes are bounded to 1-%u LEDs for this firmware build.</li></ul>"
            "<form action=\"/led-count\" method=\"get\">"
            "<div class=\"field\">"
            "<label for=\"count\">Number of LEDs</label>"
            "<input type=\"number\" id=\"count\" name=\"count\" min=\"1\" max=\"%u\" value=\"%u\" required>"
            "<small>Use this when the attached strip is shorter or longer than the firmware default, up to the firmware build maximum.</small>"
            "</div>"
            "<button type=\"submit\">Save LED count</button>"
            "</form>"
            "<hr>"
            "<h2>Animation</h2>"
            "<p><span class=\"status %s\">Active: %s</span></p>"
            "<ul class=\"meta\"><li>Source: %s</li><li>Saved animation resumes after startup finishes.</li></ul>"
            "<form action=\"/apply\" method=\"get\"><fieldset>",
            octolamp_connectivity_active_led_count_source_badge_class(),
            (unsigned)active_led_count,
            octolamp_connectivity_active_led_count_source_label(),
            (unsigned)OCTOLAMP_DEFAULT_LED_COUNT,
            (unsigned)octolamp_led_strip_max_length(),
            (unsigned)octolamp_led_strip_max_length(),
            (unsigned)active_led_count,
            octolamp_connectivity_active_mode_source_badge_class(),
            octolamp_animation_mode_label(active_mode),
            octolamp_connectivity_active_mode_source_label()
        ))
    {
        return false;
    }

    for (size_t index = 0u; index < octolamp_animation_mode_option_count(); ++index)
    {
        const octolamp_animation_mode_option_t *const option = octolamp_animation_mode_option_at(index);

        if ((option == NULL) || !octolamp_animation_mode_is_valid(option->mode))
        {
            continue;
        }

        if (!octolamp_connectivity_append_mode_option(buffer, buffer_length, &used_length, option, active_mode))
        {
            return false;
        }
    }

    if (!octolamp_connectivity_appendf(
        buffer,
        buffer_length,
        &used_length,
        "</fieldset><button type=\"submit\">Apply animation</button></form>"
    ))
    {
        return false;
    }

    return octolamp_connectivity_append_page_end(buffer, buffer_length, &used_length);
}

static bool octolamp_connectivity_build_led_count_result_page(
    char *buffer,
    size_t buffer_length,
    const char *heading,
    const char *message,
    const char *status_class,
    size_t active_led_count
)
{
    size_t used_length = 0u;

    if (!octolamp_connectivity_append_page_start(buffer, buffer_length, &used_length, "Octolamp setup"))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
            buffer,
            buffer_length,
            &used_length,
            "<p><span class=\"status %s\">%s</span></p>"
            "<h1>%s</h1><p>%s</p>"
            "<ul class=\"meta\">"
            "<li>Active LEDs: %u</li>"
            "<li>LED count source: %s</li>"
            "<li>Build maximum: %u</li>"
            "</ul>"
            "<p><a class=\"button-link\" href=\"/\">Back to setup</a></p>",
            status_class,
            heading,
            heading,
            message,
            (unsigned)active_led_count,
            octolamp_connectivity_active_led_count_source_label(),
            (unsigned)octolamp_led_strip_max_length()
        ))
    {
        return false;
    }

    return octolamp_connectivity_append_page_end(buffer, buffer_length, &used_length);
}

static bool octolamp_connectivity_build_apply_result_page(
    char *buffer,
    size_t buffer_length,
    const char *heading,
    const char *message,
    const char *status_class,
    octolamp_animation_mode_t active_mode
)
{
    size_t used_length = 0u;

    if (!octolamp_connectivity_append_page_start(buffer, buffer_length, &used_length, "Octolamp setup"))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
        buffer,
        buffer_length,
        &used_length,
        "<p><span class=\"status %s\">%s</span></p>"
        "<h1>%s</h1><p>%s</p>"
        "<ul class=\"meta\">"
        "<li>Active animation: %s</li>"
        "<li>Mode source: %s</li>"
        "</ul>"
        "<p>Saved animation settings take effect immediately and return after startup finishes.</p>"
        "<p><a class=\"button-link\" href=\"/\">Back to setup</a></p>",
        status_class,
        heading,
        heading,
        message,
        octolamp_animation_mode_label(active_mode),
        octolamp_connectivity_active_mode_source_label()
    ))
    {
        return false;
    }

    return octolamp_connectivity_append_page_end(buffer, buffer_length, &used_length);
}

static bool octolamp_connectivity_build_wifi_result_page(
    char *buffer,
    size_t buffer_length,
    const char *heading,
    const char *message,
    const char *status_class,
    const char *ssid
)
{
    size_t used_length = 0u;

    if (!octolamp_connectivity_append_page_start(buffer, buffer_length, &used_length, "Octolamp setup"))
    {
        return false;
    }

    if (!octolamp_connectivity_appendf(
        buffer,
        buffer_length,
        &used_length,
        "<p><span class=\"status %s\">%s</span></p>"
        "<h1>%s</h1><p>%s</p>"
        "<ul class=\"meta\">"
        "<li>SSID: %s</li>"
        "</ul>"
        "<p>The lamp will keep or return to setup mode if the saved connection does not complete.</p>"
        "<p><a class=\"button-link\" href=\"/\">Back to setup</a></p>",
        status_class,
        heading,
        heading,
        message,
        ssid[0] != '\0' ? ssid : "(none)"
    ))
    {
        return false;
    }

    if (!octolamp_connectivity_append_wifi_status_section(buffer, buffer_length, &used_length))
    {
        return false;
    }

    return octolamp_connectivity_append_page_end(buffer, buffer_length, &used_length);
}

static bool octolamp_connectivity_query_value(
    const char *query,
    const char *key,
    char *value,
    size_t value_length,
    bool *found
)
{
    if ((key == NULL) || (value == NULL) || (value_length == 0u) || (found == NULL))
    {
        return false;
    }

    *found = false;
    value[0] = '\0';

    if (query == NULL)
    {
        return true;
    }

    const size_t key_length = strlen(key);
    const char *cursor = query;

    while ((cursor != NULL) && (*cursor != '\0'))
    {
        if ((strncmp(cursor, key, key_length) == 0) && (cursor[key_length] == '='))
        {
            cursor += key_length + 1u;
            const char *const end = strchr(cursor, '&');
            const size_t copy_length = end != NULL ? (size_t)(end - cursor) : strlen(cursor);

            if (copy_length >= value_length)
            {
                return false;
            }

            memcpy(value, cursor, copy_length);
            value[copy_length] = '\0';
            *found = true;
            return true;
        }

        cursor = strchr(cursor, '&');

        if (cursor != NULL)
        {
            ++cursor;
        }
    }

    return true;
}

static bool octolamp_connectivity_parse_led_count(const char *value, size_t *led_count)
{
    if ((value == NULL) || (led_count == NULL) || (value[0] == '\0'))
    {
        return false;
    }

    char *end = NULL;
    const unsigned long parsed = strtoul(value, &end, 10);

    if ((end == value) || (end == NULL) || (*end != '\0'))
    {
        return false;
    }

    if ((parsed == 0ul) || (parsed > octolamp_led_strip_max_length()))
    {
        return false;
    }

    *led_count = (size_t)parsed;
    return true;
}

static bool octolamp_connectivity_prepare_response(
    octolamp_http_connection_state_t *connection_state,
    int status_code,
    const char *status_text,
    const char *content_type,
    const char *body
)
{
    connection_state->body_length = body != NULL ? strlen(body) : 0u;

    if ((body != NULL) && (connection_state->body_length >= sizeof(connection_state->body)))
    {
        return false;
    }

    if ((body != NULL) && (body != connection_state->body))
    {
        memcpy(connection_state->body, body, connection_state->body_length + 1u);
    }
    else if (body == NULL)
    {
        connection_state->body[0] = '\0';
    }

    const int header_length = snprintf(
        connection_state->headers,
        sizeof(connection_state->headers),
        "HTTP/1.0 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store, no-cache, must-revalidate\r\n"
        "Pragma: no-cache\r\n"
        "Expires: 0\r\n"
        "Connection: close\r\n"
        "Server: Octolamp\r\n"
        "X-Content-Type-Options: nosniff\r\n\r\n",
        status_code,
        status_text,
        content_type,
        connection_state->body_length
    );

    if ((header_length < 0) || ((size_t)header_length >= sizeof(connection_state->headers)))
    {
        return false;
    }

    connection_state->header_length = (size_t)header_length;
    connection_state->sent_length = 0u;
    connection_state->queued_length = 0u;
    connection_state->close_pending = false;
    return true;
}

static err_t octolamp_connectivity_write_response(octolamp_http_connection_state_t *connection_state, struct tcp_pcb *pcb)
{
    bool queued_any = false;
    const size_t total_length = octolamp_connectivity_response_total_length(connection_state);

    while (connection_state->queued_length < total_length)
    {
        const u16_t send_buffer_length = tcp_sndbuf(pcb);

        if (send_buffer_length == 0u)
        {
            break;
        }

        size_t chunk_length = total_length - connection_state->queued_length;

        if (connection_state->queued_length < connection_state->header_length)
        {
            chunk_length = connection_state->header_length - connection_state->queued_length;
        }
        else
        {
            chunk_length = total_length - connection_state->queued_length;
        }

        if (chunk_length > (size_t)pcb->mss)
        {
            chunk_length = (size_t)pcb->mss;
        }

        if (chunk_length > (size_t)send_buffer_length)
        {
            chunk_length = (size_t)send_buffer_length;
        }

        const void *payload = NULL;

        if (connection_state->queued_length < connection_state->header_length)
        {
            payload = connection_state->headers + connection_state->queued_length;
        }
        else
        {
            payload = connection_state->body + (connection_state->queued_length - connection_state->header_length);
        }

        const err_t write_error = tcp_write(pcb, payload, (u16_t)chunk_length, TCP_WRITE_FLAG_COPY);

        if (write_error == ERR_MEM)
        {
            break;
        }

        if (write_error != ERR_OK)
        {
            return write_error;
        }

        connection_state->queued_length += chunk_length;
        queued_any = true;
    }

    if (!queued_any)
    {
        return ERR_OK;
    }

    return tcp_output(pcb);
}

static err_t octolamp_connectivity_handle_get_request(
    octolamp_http_connection_state_t *connection_state,
    struct tcp_pcb *pcb,
    char *uri
)
{
    char *query = strchr(uri, '?');

    if (query != NULL)
    {
        *query++ = '\0';
    }

    printf("Connectivity HTTP GET %s%s\n", uri, query != NULL ? " (query)" : "");

    if (strcmp(uri, "/apply") == 0)
    {
        char requested_mode[OCTOLAMP_CONNECTIVITY_QUERY_VALUE_LENGTH];
        octolamp_animation_mode_t mode = OCTOLAMP_DEFAULT_ANIMATION_MODE;
        bool has_mode = false;

        if (!octolamp_connectivity_query_value(query, "mode", requested_mode, sizeof(requested_mode), &has_mode) ||
            !has_mode)
        {
            printf("Connectivity portal request missing mode parameter.\n");

            if (!octolamp_connectivity_build_apply_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Animation not changed",
                    "No animation mode was provided, so the current runtime mode stays in place.",
                    "status-warn",
                    octolamp_connectivity_selected_animation_mode()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (!octolamp_animation_mode_from_slug(requested_mode, &mode))
        {
            printf("Connectivity portal rejected unsupported mode '%s'.\n", requested_mode);

            if (!octolamp_connectivity_build_apply_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Unsupported animation",
                    "That mode is not supported by this firmware build, so the current runtime mode stays in place.",
                    "status-warn",
                    octolamp_connectivity_selected_animation_mode()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (!octolamp_connectivity_queue_animation_mode_selection(mode))
        {
            if (!octolamp_connectivity_build_apply_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Animation not changed",
                    "The requested mode could not be queued right now. Wait a moment and try again.",
                    "status-bad",
                    octolamp_connectivity_selected_animation_mode()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    500,
                    "Internal Server Error",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        char message[128];
        const int message_length = snprintf(
            message,
            sizeof(message),
            "Queued %s from the captive portal. The lamp will persist and apply it as soon as this request finishes.",
            octolamp_animation_mode_label(mode)
        );

        if ((message_length < 0) || ((size_t)message_length >= sizeof(message)))
        {
            return ERR_BUF;
        }

        if (!octolamp_connectivity_build_apply_result_page(
                connection_state->body,
                sizeof(connection_state->body),
                "Animation updated",
                message,
                "status-ok",
                mode
            ))
        {
            return ERR_BUF;
        }

        if (!octolamp_connectivity_prepare_response(connection_state, 200, "OK", "text/html; charset=utf-8", connection_state->body))
        {
            return ERR_BUF;
        }

        return octolamp_connectivity_write_response(connection_state, pcb);
    }

    if (strcmp(uri, "/wifi") == 0)
    {
        char ssid_encoded[OCTOLAMP_CONNECTIVITY_QUERY_VALUE_LENGTH];
        char password_encoded[OCTOLAMP_CONNECTIVITY_QUERY_VALUE_LENGTH];
        octolamp_wifi_credentials_t credentials = {0};
        bool has_ssid = false;
        bool has_password = false;
        bool reused_password = false;

        if (!octolamp_connectivity_query_value(query, "ssid", ssid_encoded, sizeof(ssid_encoded), &has_ssid) ||
            !has_ssid)
        {
            printf("Connectivity portal Wi-Fi request missing SSID.\n");

            if (!octolamp_connectivity_build_wifi_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Wi-Fi not saved",
                    "No network name (SSID) was provided.",
                    "status-warn",
                    ""
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        octolamp_connectivity_url_decode(credentials.ssid, ssid_encoded, sizeof(credentials.ssid));

        if (credentials.ssid[0] == '\0')
        {
            printf("Connectivity portal Wi-Fi request has empty SSID after decode.\n");

            if (!octolamp_connectivity_build_wifi_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Wi-Fi not saved",
                    "The network name cannot be empty.",
                    "status-warn",
                    ""
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (!octolamp_connectivity_query_value(query, "password", password_encoded, sizeof(password_encoded), &has_password))
        {
            printf("Connectivity portal Wi-Fi request has invalid password parameter.\n");

            if (!octolamp_connectivity_build_wifi_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Wi-Fi not saved",
                    "The Wi-Fi password field was too long to process.",
                    "status-warn",
                    credentials.ssid
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (has_password)
        {
            octolamp_connectivity_url_decode(credentials.password, password_encoded, sizeof(credentials.password));
        }
        else
        {
            octolamp_wifi_credentials_t existing = {0};
            if (octolamp_storage_load_wifi_credentials(&existing) &&
                strcmp(existing.ssid, credentials.ssid) == 0)
            {
                memcpy(credentials.password, existing.password, sizeof(credentials.password));
                reused_password = true;
                printf("Connectivity: keeping existing password for SSID '%s'.\n", credentials.ssid);
            }
        }

        const char *password_state = "omitted";
        if (has_password)
        {
            password_state = credentials.password[0] != '\0' ? "provided" : "empty";
        }
        else if (reused_password)
        {
            password_state = "omitted (reuse saved)";
        }

        printf(
            "Connectivity portal received Wi-Fi credentials: SSID '%s' (password %s).\n",
            credentials.ssid,
            password_state
        );

        if (!octolamp_connectivity_queue_wifi_credentials(&credentials))
        {
            printf("Connectivity portal failed to save Wi-Fi credentials.\n");

            if (!octolamp_connectivity_build_wifi_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "Wi-Fi not queued",
                    "The lamp could not queue this Wi-Fi update right now. Wait a moment and try again.",
                    "status-bad",
                    credentials.ssid
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    500,
                    "Internal Server Error",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        char message[192];
        snprintf(
            message,
            sizeof(message),
            "Wi-Fi credentials queued for '%s'. The lamp will save them and start connecting as soon as this request finishes.",
            credentials.ssid
        );

        if (!octolamp_connectivity_build_wifi_result_page(
                connection_state->body,
                sizeof(connection_state->body),
                "Wi-Fi queued",
                message,
                "status-ok",
                credentials.ssid
            ))
        {
            return ERR_BUF;
        }

        if (!octolamp_connectivity_prepare_response(connection_state, 200, "OK", "text/html; charset=utf-8", connection_state->body))
        {
            return ERR_BUF;
        }

        return octolamp_connectivity_write_response(connection_state, pcb);
    }

    if (strcmp(uri, "/led-count") == 0)
    {
        char requested_count[OCTOLAMP_CONNECTIVITY_QUERY_VALUE_LENGTH];
        size_t led_count = octolamp_connectivity_selected_led_count();
        bool has_count = false;

        if (!octolamp_connectivity_query_value(query, "count", requested_count, sizeof(requested_count), &has_count) ||
            !has_count)
        {
            printf("Connectivity portal request missing LED count parameter.\n");

            if (!octolamp_connectivity_build_led_count_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "LED count not changed",
                    "No LED count was provided, so the current active length stays in place.",
                    "status-warn",
                    octolamp_connectivity_selected_led_count()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (!octolamp_connectivity_parse_led_count(requested_count, &led_count))
        {
            printf("Connectivity portal rejected unsupported LED count '%s'.\n", requested_count);

            if (!octolamp_connectivity_build_led_count_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "LED count not changed",
                    "That LED count is outside this firmware build's supported range.",
                    "status-warn",
                    octolamp_connectivity_selected_led_count()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    400,
                    "Bad Request",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        if (!octolamp_connectivity_queue_led_count_selection(led_count))
        {
            if (!octolamp_connectivity_build_led_count_result_page(
                    connection_state->body,
                    sizeof(connection_state->body),
                    "LED count not changed",
                    "The requested LED count could not be queued right now. Wait a moment and try again.",
                    "status-bad",
                    octolamp_connectivity_selected_led_count()
                ))
            {
                return ERR_BUF;
            }

            if (!octolamp_connectivity_prepare_response(
                    connection_state,
                    500,
                    "Internal Server Error",
                    "text/html; charset=utf-8",
                    connection_state->body
                ))
            {
                return ERR_BUF;
            }

            return octolamp_connectivity_write_response(connection_state, pcb);
        }

        const size_t active_led_count = octolamp_connectivity_selected_led_count();
        char message[224];
        const int message_length = snprintf(
            message,
            sizeof(message),
            "Queued LED count %u from the captive portal. The lamp keeps %u active LEDs until this response finishes, then persists and applies the new count on the next main-loop poll.",
            (unsigned)led_count,
            (unsigned)active_led_count
        );

        if ((message_length < 0) || ((size_t)message_length >= sizeof(message)))
        {
            return ERR_BUF;
        }

        if (!octolamp_connectivity_build_led_count_result_page(
                connection_state->body,
                sizeof(connection_state->body),
                "LED count queued",
                message,
                "status-ok",
                active_led_count
            ))
        {
            return ERR_BUF;
        }

        if (!octolamp_connectivity_prepare_response(connection_state, 200, "OK", "text/html; charset=utf-8", connection_state->body))
        {
            return ERR_BUF;
        }

        return octolamp_connectivity_write_response(connection_state, pcb);
    }

    if (!octolamp_connectivity_build_portal_page(connection_state->body, sizeof(connection_state->body)))
    {
        return ERR_BUF;
    }

    if (!octolamp_connectivity_prepare_response(connection_state, 200, "OK", "text/html; charset=utf-8", connection_state->body))
    {
        return ERR_BUF;
    }

    return octolamp_connectivity_write_response(connection_state, pcb);
}

static err_t octolamp_connectivity_http_server_sent(void *arg, struct tcp_pcb *pcb, u16_t length)
{
    octolamp_http_connection_state_t *const connection_state = arg;
    connection_state->sent_length += length;

    if (connection_state->close_pending)
    {
        return octolamp_connectivity_close_http_connection(connection_state, pcb, ERR_OK);
    }

    if (octolamp_connectivity_response_fully_sent(connection_state))
    {
        return octolamp_connectivity_close_http_connection(connection_state, pcb, ERR_OK);
    }

    const err_t write_error = octolamp_connectivity_write_response(connection_state, pcb);
    if (write_error != ERR_OK)
    {
        return octolamp_connectivity_close_http_connection(connection_state, pcb, write_error);
    }

    return ERR_OK;
}

static err_t octolamp_connectivity_http_server_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *packet, err_t err)
{
    octolamp_http_connection_state_t *const connection_state = arg;

    if (packet == NULL)
    {
        return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, ERR_OK);
    }

    if ((err != ERR_OK) || (packet->tot_len == 0u))
    {
        pbuf_free(packet);
        return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, err);
    }

    const size_t copy_length = packet->tot_len >= sizeof(connection_state->request)
                                   ? sizeof(connection_state->request) - 1u
                                   : packet->tot_len;
    pbuf_copy_partial(packet, connection_state->request, (u16_t)copy_length, 0);
    connection_state->request[copy_length] = '\0';
    tcp_recved(pcb, packet->tot_len);
    pbuf_free(packet);

    char method[OCTOLAMP_CONNECTIVITY_METHOD_LENGTH];
    char uri[OCTOLAMP_CONNECTIVITY_URI_LENGTH];

    if (sscanf(connection_state->request, "%7s %159s", method, uri) != 2)
    {
        if (!octolamp_connectivity_prepare_response(
                connection_state,
                400,
                "Bad Request",
                "text/plain; charset=utf-8",
                "Malformed request."
            ))
        {
            return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, ERR_BUF);
        }

        const err_t write_err = octolamp_connectivity_write_response(connection_state, pcb);
        if (write_err != ERR_OK)
        {
            return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, write_err);
        }

        return ERR_OK;
    }

    if (strcmp(method, "GET") != 0)
    {
        if (!octolamp_connectivity_prepare_response(
                connection_state,
                405,
                "Method Not Allowed",
                "text/plain; charset=utf-8",
                "Only HTTP GET is supported."
            ))
        {
            return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, ERR_BUF);
        }

        const err_t write_err = octolamp_connectivity_write_response(connection_state, pcb);
        if (write_err != ERR_OK)
        {
            return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, write_err);
        }

        return ERR_OK;
    }

    const err_t request_err = octolamp_connectivity_handle_get_request(connection_state, pcb, uri);
    if (request_err != ERR_OK)
    {
        return octolamp_connectivity_close_http_connection_from_recv(connection_state, pcb, request_err);
    }

    return ERR_OK;
}

static err_t octolamp_connectivity_http_server_poll(void *arg, struct tcp_pcb *pcb)
{
    octolamp_http_connection_state_t *const connection_state = arg;
    const size_t total_length = connection_state != NULL ? octolamp_connectivity_response_total_length(connection_state) : 0u;

    if ((connection_state != NULL) && connection_state->close_pending)
    {
        return octolamp_connectivity_close_http_connection(connection_state, pcb, ERR_OK);
    }

    if ((connection_state != NULL) && (total_length > 0u))
    {
        if (!octolamp_connectivity_response_fully_queued(connection_state))
        {
            const err_t write_error = octolamp_connectivity_write_response(connection_state, pcb);
            if (write_error != ERR_OK)
            {
                return octolamp_connectivity_close_http_connection(connection_state, pcb, write_error);
            }
        }

        if (!octolamp_connectivity_response_fully_sent(connection_state))
        {
            return ERR_OK;
        }
    }

    return octolamp_connectivity_close_http_connection(connection_state, pcb, ERR_OK);
}

static void octolamp_connectivity_http_server_err(void *arg, err_t err)
{
    octolamp_http_connection_state_t *const connection_state = arg;

    if ((connection_state != NULL) && (err != ERR_ABRT))
    {
        octolamp_connectivity_note_http_error(err);
        octolamp_connectivity_release_http_connection_state(connection_state);
    }
}

static err_t octolamp_connectivity_http_server_accept(void *arg, struct tcp_pcb *client_pcb, err_t err)
{
    (void)arg;

    if ((err != ERR_OK) || (client_pcb == NULL))
    {
        return ERR_VAL;
    }

    octolamp_http_connection_state_t *const connection_state = octolamp_connectivity_reserve_http_connection_state();

    if (connection_state == NULL)
    {
        octolamp_connectivity_note_http_drop();
        tcp_abort(client_pcb);
        return ERR_ABRT;
    }

    connection_state->pcb = client_pcb;
    tcp_arg(client_pcb, connection_state);
    tcp_sent(client_pcb, octolamp_connectivity_http_server_sent);
    tcp_recv(client_pcb, octolamp_connectivity_http_server_recv);
    tcp_poll(client_pcb, octolamp_connectivity_http_server_poll, OCTOLAMP_CONNECTIVITY_HTTP_POLL_INTERVAL_S * 2);
    tcp_err(client_pcb, octolamp_connectivity_http_server_err);

    char remote_ip_str[16] = "unknown";
    octolamp_connectivity_format_ip(&client_pcb->remote_ip, remote_ip_str, sizeof(remote_ip_str));
    s_http_accept_count++;
    printf(
        "Connectivity HTTP accept #%u from %s:%u\n",
        (unsigned)s_http_accept_count,
        remote_ip_str,
        (unsigned)client_pcb->remote_port
    );

    return ERR_OK;
}

static bool octolamp_connectivity_open_http_server(void)
{
    bool success = false;
    cyw43_arch_lwip_begin();

    struct tcp_pcb *const pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);

    if (pcb == NULL)
    {
        printf("Connectivity HTTP server allocation failed.\n");
        goto cleanup;
    }

    const err_t bind_error = tcp_bind(pcb, IP_ANY_TYPE, OCTOLAMP_CONNECTIVITY_HTTP_PORT);

    if (bind_error != ERR_OK)
    {
        printf("Connectivity HTTP server bind failed: %d\n", bind_error);
        tcp_close(pcb);
        goto cleanup;
    }

    s_runtime.server_pcb = tcp_listen_with_backlog(pcb, OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT);

    if (s_runtime.server_pcb == NULL)
    {
        printf("Connectivity HTTP server listen failed.\n");
        tcp_close(pcb);
        goto cleanup;
    }

    tcp_arg(s_runtime.server_pcb, &s_runtime);
    tcp_accept(s_runtime.server_pcb, octolamp_connectivity_http_server_accept);
    success = true;

cleanup:
    cyw43_arch_lwip_end();
    return success;
}

static bool octolamp_connectivity_start_access_point(void)
{
    if (!s_runtime.cyw43_initialized)
    {
        printf("Connectivity: CYW43 not initialized, cannot start access point.\n");
        return false;
    }

    if (s_runtime.ap_mode_enabled)
    {
        s_runtime.state = OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL;
        printf("Connectivity: captive portal already running.\n");
        return true;
    }

    const absolute_time_t ap_start = get_absolute_time();
    printf("Connectivity: starting captive portal access point (SSID '%s').\n", OCTOLAMP_CAPTIVE_PORTAL_SSID);

    cyw43_arch_lwip_begin();
    cyw43_arch_enable_ap_mode(OCTOLAMP_CAPTIVE_PORTAL_SSID, NULL, CYW43_AUTH_OPEN);
    cyw43_arch_lwip_end();
    s_runtime.ap_mode_enabled = true;

    ip4_addr_t gateway;
    ip4_addr_t netmask;
    gateway.addr = PP_HTONL(CYW43_DEFAULT_IP_AP_ADDRESS);
    netmask.addr = PP_HTONL(CYW43_DEFAULT_IP_MASK);
    ip_addr_copy_from_ip4(s_runtime.gateway, gateway);
    ip_addr_copy_from_ip4(s_runtime.netmask, netmask);

    printf("Connectivity: access point enabled, starting DHCP/DNS/HTTP servers.\n");

    cyw43_arch_lwip_begin();
    const bool dhcp_started = dhcp_server_init(&s_runtime.dhcp_server, &s_runtime.gateway, &s_runtime.netmask);
    cyw43_arch_lwip_end();

    if (!dhcp_started)
    {
        printf("Connectivity: DHCP server did not start.\n");
        octolamp_connectivity_stop_access_point();
        return false;
    }

    cyw43_arch_lwip_begin();
    const bool dns_started = dns_server_init(&s_runtime.dns_server, &s_runtime.gateway);
    cyw43_arch_lwip_end();

    if (!dns_started)
    {
        printf("Connectivity: DNS server did not start.\n");
        octolamp_connectivity_stop_access_point();
        return false;
    }

    if ((s_runtime.server_pcb == NULL) && !octolamp_connectivity_open_http_server())
    {
        printf("Connectivity: captive portal HTTP server did not start.\n");
        octolamp_connectivity_stop_access_point();
        return false;
    }

    s_runtime.state = OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL;
    const int64_t elapsed_ms = absolute_time_diff_us(ap_start, get_absolute_time()) / 1000;
    printf(
        "Connectivity: captive portal ready in %lld ms. Join '%s' and browse to %s.\n",
        elapsed_ms,
        OCTOLAMP_CAPTIVE_PORTAL_SSID,
        OCTOLAMP_CAPTIVE_PORTAL_URL
    );

    return true;
}

static void octolamp_connectivity_load_persisted_animation_mode(void)
{
    octolamp_animation_mode_t mode = OCTOLAMP_DEFAULT_ANIMATION_MODE;

    if (octolamp_storage_has_animation_mode() && octolamp_storage_load_animation_mode(&mode))
    {
        s_runtime.selected_animation_mode = mode;
        s_runtime.has_animation_mode_selection = true;
        printf("Connectivity: loaded persisted animation mode '%s'.\n", octolamp_animation_mode_label(mode));
    }
    else
    {
        s_runtime.selected_animation_mode = OCTOLAMP_DEFAULT_ANIMATION_MODE;
        s_runtime.has_animation_mode_selection = false;
        printf("Connectivity: no persisted animation mode, using firmware default.\n");
    }
}

static void octolamp_connectivity_load_persisted_led_count(void)
{
    size_t led_count = OCTOLAMP_DEFAULT_LED_COUNT;

    if (octolamp_storage_has_led_count() && octolamp_storage_load_led_count(&led_count))
    {
        if (octolamp_led_strip_set_length(led_count))
        {
            s_runtime.selected_led_count = led_count;
            s_runtime.has_led_count_selection = true;
            printf("Connectivity: loaded persisted LED count %u.\n", (unsigned)led_count);
            return;
        }

        printf("Connectivity: persisted LED count %u could not be applied; using firmware default.\n", (unsigned)led_count);
    }

    s_runtime.selected_led_count = octolamp_led_strip_length();
    s_runtime.has_led_count_selection = false;
    printf("Connectivity: no persisted LED count, using firmware default active length.\n");
}

void octolamp_connectivity_init(void)
{
    s_runtime.state = OCTOLAMP_CONNECTIVITY_STARTING;
    s_runtime.server_pcb = NULL;
    s_runtime.cyw43_initialized = false;
    s_runtime.ap_mode_enabled = false;
    s_runtime.station_mode_enabled = false;
    s_runtime.portal_shutdown_pending = false;
    s_runtime.wifi_failure_reason = OCTOLAMP_CONNECTIVITY_WIFI_FAILURE_NONE;
    s_runtime.pending_animation_mode_save = false;
    s_runtime.pending_animation_mode = OCTOLAMP_DEFAULT_ANIMATION_MODE;
    s_runtime.has_led_count_selection = false;
    s_runtime.selected_led_count = octolamp_led_strip_length();
    s_runtime.pending_led_count_save = false;
    s_runtime.pending_led_count = octolamp_led_strip_length();
    s_runtime.pending_wifi_credentials_save = false;
    memset(&s_runtime.pending_wifi_credentials, 0, sizeof(s_runtime.pending_wifi_credentials));
    s_runtime.http_drop_count = 0u;
    s_runtime.http_error_count = 0u;
    s_runtime.http_last_error = ERR_OK;
    s_runtime.http_drop_count_reported = 0u;
    s_runtime.http_error_count_reported = 0u;
    snprintf(s_runtime.station_ip_str, sizeof(s_runtime.station_ip_str), "0.0.0.0");
    s_http_accept_count = 0u;
    s_station_last_link_status = -999;
    s_station_last_log_time = get_absolute_time();

    octolamp_connectivity_load_persisted_animation_mode();
    octolamp_connectivity_load_persisted_led_count();

    printf("Connectivity: initializing RM2 wireless module...\n");

    if (cyw43_arch_init() != 0)
    {
        printf("Connectivity startup failed: CYW43 init did not succeed.\n");
        s_runtime.state = OCTOLAMP_CONNECTIVITY_ERROR;
        return;
    }

    s_runtime.cyw43_initialized = true;

    if (!octolamp_connectivity_open_http_server())
    {
        printf("Connectivity startup failed: HTTP server did not start.\n");
        octolamp_connectivity_close_http_server();
        cyw43_arch_deinit();
        s_runtime.cyw43_initialized = false;
        s_runtime.state = OCTOLAMP_CONNECTIVITY_ERROR;
        return;
    }

    octolamp_wifi_credentials_t credentials = {0};

    if (octolamp_storage_has_wifi_credentials() && octolamp_storage_load_wifi_credentials(&credentials))
    {
        printf("Connectivity: found saved Wi-Fi credentials for SSID '%s'.\n", credentials.ssid);

        if (octolamp_connectivity_start_station_mode(&credentials))
        {
            printf("Connectivity: attempting station mode connection and waiting for DHCP.\n");
            return;
        }

        printf("Connectivity: station mode start failed, falling back to portal.\n");
    }
    else
    {
        printf("Connectivity: no saved Wi-Fi credentials, starting captive portal.\n");
    }

    if (!octolamp_connectivity_start_access_point())
    {
        s_runtime.state = OCTOLAMP_CONNECTIVITY_ERROR;
    }
}

void octolamp_connectivity_poll(void)
{
    static bool logged_state = false;
    static octolamp_connectivity_state_t last_state = OCTOLAMP_CONNECTIVITY_STARTING;

    octolamp_connectivity_process_pending_requests();
    octolamp_connectivity_report_http_diagnostics();

    if (!logged_state)
    {
        last_state = s_runtime.state;
        logged_state = true;
        printf("Connectivity state: %s\n", octolamp_connectivity_label());
    }
    else if (s_runtime.state != last_state)
    {
        last_state = s_runtime.state;
        printf("Connectivity state changed: %s\n", octolamp_connectivity_label());

        if (s_runtime.state == OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL)
        {
            printf("Portal SSID: %s\n", octolamp_connectivity_portal_ssid());
            printf("Portal URL: %s\n", octolamp_connectivity_portal_url());
        }
        else if (s_runtime.state == OCTOLAMP_CONNECTIVITY_STATION_CONNECTED)
        {
            printf("Station IP: %s\n", octolamp_connectivity_station_ip());
        }
    }

    switch (s_runtime.state)
    {
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTING:
        octolamp_connectivity_poll_station_connecting();
        break;

    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTED:
        octolamp_connectivity_poll_station_connected();
        break;

    default:
        break;
    }
}

octolamp_connectivity_state_t octolamp_connectivity_state(void)
{
    return s_runtime.state;
}

const char *octolamp_connectivity_label(void)
{
    switch (s_runtime.state)
    {
    case OCTOLAMP_CONNECTIVITY_STARTING:
        return "starting (checking for saved Wi-Fi)";
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTING:
        return "connecting to saved Wi-Fi and waiting for DHCP";
    case OCTOLAMP_CONNECTIVITY_STATION_CONNECTED:
        return "connected to local Wi-Fi with DHCP";
    case OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL:
        if (octolamp_storage_has_wifi_credentials())
        {
            return "captive portal (saved Wi-Fi failed, setup reopened)";
        }
        return "captive portal (Wi-Fi not configured)";
    case OCTOLAMP_CONNECTIVITY_ERROR:
        return "error (Wi-Fi unavailable)";
    default:
        return "unknown state";
    }
}

const char *octolamp_connectivity_portal_ssid(void)
{
    return OCTOLAMP_CAPTIVE_PORTAL_SSID;
}

const char *octolamp_connectivity_portal_url(void)
{
    return OCTOLAMP_CAPTIVE_PORTAL_URL;
}

const char *octolamp_connectivity_station_ip(void)
{
    return s_runtime.station_ip_str;
}

bool octolamp_connectivity_has_animation_mode_selection(void)
{
    return s_runtime.has_animation_mode_selection &&
           octolamp_animation_mode_is_valid((octolamp_animation_mode_t)s_runtime.selected_animation_mode);
}

octolamp_animation_mode_t octolamp_connectivity_selected_animation_mode(void)
{
    const octolamp_animation_mode_t selected_mode = (octolamp_animation_mode_t)s_runtime.selected_animation_mode;

    if (!octolamp_animation_mode_is_valid(selected_mode))
    {
        return OCTOLAMP_DEFAULT_ANIMATION_MODE;
    }

    return selected_mode;
}

bool octolamp_connectivity_has_led_count_selection(void)
{
    return s_runtime.has_led_count_selection &&
           (s_runtime.selected_led_count > 0u) &&
           (s_runtime.selected_led_count <= octolamp_led_strip_max_length());
}

size_t octolamp_connectivity_selected_led_count(void)
{
    const size_t selected_led_count = s_runtime.selected_led_count;

    if ((selected_led_count == 0u) || (selected_led_count > octolamp_led_strip_max_length()))
    {
        return octolamp_led_strip_length();
    }

    return selected_led_count;
}

bool octolamp_connectivity_set_animation_mode_selection(octolamp_animation_mode_t mode)
{
    if (!octolamp_animation_mode_is_valid(mode))
    {
        printf("Connectivity rejected invalid animation mode value: %d\n", (int)mode);
        return false;
    }

    if (!octolamp_storage_save_animation_mode(mode))
    {
        printf("Connectivity failed to persist animation mode: %s\n", octolamp_animation_mode_label(mode));
        return false;
    }

    s_runtime.selected_animation_mode = mode;
    s_runtime.has_animation_mode_selection = true;
    printf("Connectivity persisted animation mode: %s\n", octolamp_animation_mode_label(mode));

    return true;
}

bool octolamp_connectivity_set_led_count_selection(size_t led_count)
{
    if ((led_count == 0u) || (led_count > octolamp_led_strip_max_length()))
    {
        printf("Connectivity rejected invalid LED count value: %u\n", (unsigned)led_count);
        return false;
    }

    if (!octolamp_storage_save_led_count(led_count))
    {
        printf("Connectivity failed to persist LED count: %u\n", (unsigned)led_count);
        return false;
    }

    if (!octolamp_led_strip_set_length(led_count))
    {
        printf("Connectivity failed to apply LED count: %u\n", (unsigned)led_count);
        return false;
    }

    s_runtime.selected_led_count = led_count;
    s_runtime.has_led_count_selection = true;
    printf("Connectivity persisted LED count: %u\n", (unsigned)led_count);

    return true;
}

bool octolamp_connectivity_has_wifi_credentials(void)
{
    return octolamp_storage_has_wifi_credentials();
}

const char *octolamp_connectivity_wifi_ssid(void)
{
    static octolamp_wifi_credentials_t credentials;

    if (octolamp_storage_load_wifi_credentials(&credentials))
    {
        return credentials.ssid;
    }

    return "";
}
