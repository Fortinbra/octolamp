#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "octolamp/animation_mode.h"

/**
 * Connectivity states for the firmware.
 *
 * The startup sequence tries saved Wi-Fi credentials first (STATION_CONNECTING).
 * On success, transitions to STATION_CONNECTED only after a DHCP-assigned address exists.
 * On failure (no saved credentials, join timeout, DHCP timeout, or disconnect),
 * falls back to CAPTIVE_PORTAL mode for Wi-Fi provisioning.
 */
typedef enum octolamp_connectivity_state
{
    OCTOLAMP_CONNECTIVITY_STARTING = 0,
    OCTOLAMP_CONNECTIVITY_STATION_CONNECTING,
    OCTOLAMP_CONNECTIVITY_STATION_CONNECTED,
    OCTOLAMP_CONNECTIVITY_CAPTIVE_PORTAL,
    OCTOLAMP_CONNECTIVITY_ERROR,
} octolamp_connectivity_state_t;

/**
 * Initialize connectivity.
 *
 * Startup behavior:
 *   1. If saved Wi-Fi credentials exist, attempt station-mode connection.
 *   2. If station join and DHCP both succeed, stay in STATION_CONNECTED state.
 *   3. If station connection fails or no credentials exist, start captive portal.
 *
 * The captive portal allows users to configure Wi-Fi credentials, LED count, and animation mode.
 * Wi-Fi credentials plus portal-applied LED and animation selections are persisted to flash.
 * On reboot, the compiled startup animation still renders first; any saved mode is
 * restored during connectivity initialization and becomes the active runtime mode.
 */
void octolamp_connectivity_init(void);

/**
 * Poll connectivity state machine.
 *
 * Call this periodically (e.g., from the main loop) to monitor station connection
 * health, wait for DHCP completion, and trigger fallback to captive portal if the
 * connection or DHCP lease fails.
 */
void octolamp_connectivity_poll(void);

/**
 * Get the current connectivity state.
 */
octolamp_connectivity_state_t octolamp_connectivity_state(void);

/**
 * Get a human-readable label for the current connectivity state.
 */
const char *octolamp_connectivity_label(void);

/**
 * Get the captive portal SSID (when in AP mode).
 */
const char *octolamp_connectivity_portal_ssid(void);

/**
 * Get the captive portal URL (when in AP mode).
 */
const char *octolamp_connectivity_portal_url(void);

/**
 * Get the station-mode IP address as a string (when connected).
 *
 * Returns "0.0.0.0" until the station has a real DHCP lease.
 */
const char *octolamp_connectivity_station_ip(void);

/**
 * Check if a flash-backed animation mode selection exists.
 */
bool octolamp_connectivity_has_animation_mode_selection(void);

/**
 * Get the current animation mode (saved selection or firmware default).
 */
octolamp_animation_mode_t octolamp_connectivity_selected_animation_mode(void);

/**
 * Set the animation mode selection and persist it to flash immediately.
 */
bool octolamp_connectivity_set_animation_mode_selection(octolamp_animation_mode_t mode);

/**
 * Check if a flash-backed LED count selection exists.
 */
bool octolamp_connectivity_has_led_count_selection(void);

/**
 * Get the current active LED count (saved selection or firmware default active count).
 */
size_t octolamp_connectivity_selected_led_count(void);

/**
 * Set the active LED count and persist it to flash immediately.
 */
bool octolamp_connectivity_set_led_count_selection(size_t led_count);

/**
 * Check if Wi-Fi credentials have been configured.
 */
bool octolamp_connectivity_has_wifi_credentials(void);

/**
 * Get the configured Wi-Fi SSID (may be empty if not configured).
 */
const char *octolamp_connectivity_wifi_ssid(void);
