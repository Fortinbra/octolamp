#include <stdbool.h>
#include <stdio.h>

#include "octolamp/board.h"
#include "octolamp/config.h"
#include "octolamp/connectivity.h"
#include "octolamp/led_strip.h"
#include "octolamp/storage.h"
#include "pico/stdlib.h"
#include "pico/time.h"

static octolamp_animation_mode_t octolamp_resolve_animation_mode(void)
{
    if (octolamp_connectivity_has_animation_mode_selection())
    {
        return octolamp_connectivity_selected_animation_mode();
    }

    return OCTOLAMP_DEFAULT_ANIMATION_MODE;
}

static size_t octolamp_resolve_led_count(void)
{
    size_t led_count = OCTOLAMP_DEFAULT_LED_COUNT;

    if (octolamp_storage_has_led_count() && octolamp_storage_load_led_count(&led_count))
    {
        return led_count;
    }

    return OCTOLAMP_DEFAULT_LED_COUNT;
}

static void octolamp_signal_error(void)
{
    while (true)
    {
        octolamp_board_set_status_led(true);
        sleep_ms(150);
        octolamp_board_set_status_led(false);
        sleep_ms(150);
    }
}

static void octolamp_start_default_animation(size_t led_count)
{
    if (!octolamp_led_strip_set_length(led_count))
    {
        printf("LED strip length configuration failed.\n");
        octolamp_signal_error();
    }

    if (!octolamp_led_strip_init())
    {
        printf("LED strip initialization failed.\n");
        octolamp_signal_error();
    }

    octolamp_led_strip_render_animation(OCTOLAMP_DEFAULT_ANIMATION_MODE, 0u);
    octolamp_led_strip_show();
    printf(
        "Startup LED animation active before Wi-Fi bring-up: %s\n",
        octolamp_animation_mode_label(OCTOLAMP_DEFAULT_ANIMATION_MODE)
    );
}

int octolamp_app_run(void)
{
    stdio_init_all();
    octolamp_board_init();

    if (!octolamp_storage_init())
    {
        printf("Storage initialization failed.\n");
        octolamp_signal_error();
    }

    const size_t configured_led_count = octolamp_resolve_led_count();

    octolamp_start_default_animation(configured_led_count);
    octolamp_connectivity_init();

    printf("Octolamp firmware booting for Plasma 2350W / RP2350A\n");
    printf(
        "Configured LEDs: %u active (default %u, build max %u)\n",
        (unsigned)octolamp_led_strip_length(),
        (unsigned)OCTOLAMP_DEFAULT_LED_COUNT,
        (unsigned)octolamp_led_strip_max_length()
    );
    printf("Connectivity: %s\n", octolamp_connectivity_label());

    const octolamp_connectivity_state_t conn_state = octolamp_connectivity_state();
    if (conn_state == OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL)
    {
        printf("Portal SSID: %s\n", octolamp_connectivity_portal_ssid());
        printf("Portal URL: %s\n", octolamp_connectivity_portal_url());
    }
    else if (conn_state == OCTOLAMP_CONNECTIVITY_STATION_CONNECTED)
    {
        printf("Station IP: %s\n", octolamp_connectivity_station_ip());
    }

    printf("Default LED animation: %s\n", octolamp_animation_mode_label(OCTOLAMP_DEFAULT_ANIMATION_MODE));

    octolamp_animation_mode_t active_animation_mode = octolamp_resolve_animation_mode();
    size_t animation_phase = 1u;
    octolamp_board_set_status_led(false);
    if (active_animation_mode != OCTOLAMP_DEFAULT_ANIMATION_MODE)
    {
        printf(
            "Saved LED animation restored after startup: %s\n",
            octolamp_animation_mode_label(active_animation_mode)
        );
    }
    printf("Active LED animation: %s\n", octolamp_animation_mode_label(active_animation_mode));
    printf("App loop starting.\n");

    absolute_time_t last_heartbeat = get_absolute_time();
    uint32_t heartbeat_index = 0u;

    while (true)
    {
        octolamp_connectivity_poll();

        const octolamp_animation_mode_t requested_animation_mode = octolamp_resolve_animation_mode();

        if (requested_animation_mode != active_animation_mode)
        {
            active_animation_mode = requested_animation_mode;
            animation_phase = 0u;
            printf("Active LED animation: %s\n", octolamp_animation_mode_label(active_animation_mode));
        }

        octolamp_led_strip_render_animation(active_animation_mode, animation_phase);
        octolamp_led_strip_show();

        animation_phase += 1u;
        const absolute_time_t now = get_absolute_time();
        if (absolute_time_diff_us(last_heartbeat, now) >= 5000000)
        {
            last_heartbeat = now;
            heartbeat_index++;
            printf(
                "App heartbeat %u: connectivity=%s, animation=%s, phase=%u\n",
                (unsigned)heartbeat_index,
                octolamp_connectivity_label(),
                octolamp_animation_mode_label(active_animation_mode),
                (unsigned)animation_phase
            );
        }
        sleep_ms(OCTOLAMP_FRAME_DELAY_MS);
    }
}
