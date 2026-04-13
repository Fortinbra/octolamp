#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "octolamp/animation_mode.h"

/**
 * Maximum Wi-Fi SSID length (32 bytes per IEEE 802.11, plus null terminator).
 */
#define OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH 33

/**
 * Maximum Wi-Fi password length (63 bytes for WPA2-PSK, plus null terminator).
 */
#define OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH 64

/**
 * Wi-Fi credentials stored in persistent flash.
 */
typedef struct octolamp_wifi_credentials
{
    char ssid[OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH];
    char password[OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH];
} octolamp_wifi_credentials_t;

/**
 * Initialize the storage subsystem.
 *
 * Must be called once at startup before any other storage functions.
 * Reads stored values from flash into RAM for fast access.
 *
 * @return true on success, false if flash initialization failed.
 */
bool octolamp_storage_init(void);

/**
 * Check if Wi-Fi credentials have been saved.
 *
 * @return true if valid credentials exist in flash, false otherwise.
 */
bool octolamp_storage_has_wifi_credentials(void);

/**
 * Load Wi-Fi credentials from flash.
 *
 * @param credentials Output structure to populate with SSID and password.
 * @return true if valid credentials were loaded, false otherwise.
 */
bool octolamp_storage_load_wifi_credentials(octolamp_wifi_credentials_t *credentials);

/**
 * Save Wi-Fi credentials to flash.
 *
 * Persists credentials across restarts and power cycles.
 * SSID must be non-empty; password may be empty for open networks.
 *
 * @param credentials SSID and password to persist.
 * @return true on successful write, false on validation or flash error.
 */
bool octolamp_storage_save_wifi_credentials(const octolamp_wifi_credentials_t *credentials);

/**
 * Clear Wi-Fi credentials from flash.
 *
 * After clearing, has_wifi_credentials returns false.
 *
 * @return true on success, false on flash error.
 */
bool octolamp_storage_clear_wifi_credentials(void);

/**
 * Check if an animation mode has been persisted.
 *
 * @return true if a valid animation mode exists in flash, false otherwise.
 */
bool octolamp_storage_has_animation_mode(void);

/**
 * Load the persisted animation mode from flash.
 *
 * @param mode Output pointer to receive the animation mode.
 * @return true if a valid mode was loaded, false otherwise.
 */
bool octolamp_storage_load_animation_mode(octolamp_animation_mode_t *mode);

/**
 * Save the animation mode to flash.
 *
 * Persists the mode selection across restarts and power cycles.
 *
 * @param mode The animation mode to persist.
 * @return true on success, false on validation or flash error.
 */
bool octolamp_storage_save_animation_mode(octolamp_animation_mode_t mode);

/**
 * Clear the persisted animation mode from flash.
 *
 * After clearing, has_animation_mode returns false and startup uses the compiled default.
 *
 * @return true on success, false on flash error.
 */
bool octolamp_storage_clear_animation_mode(void);

/**
 * Check if an LED count has been persisted.
 *
 * @return true if a valid LED count exists in flash, false otherwise.
 */
bool octolamp_storage_has_led_count(void);

/**
 * Load the persisted LED count from flash.
 *
 * @param led_count Output pointer to receive the active LED count.
 * @return true if a valid count was loaded, false otherwise.
 */
bool octolamp_storage_load_led_count(size_t *led_count);

/**
 * Save the active LED count to flash.
 *
 * Persists the user-selected LED count across restarts and power cycles.
 * The count must be between 1 and the firmware build's maximum LED count.
 *
 * @param led_count The active LED count to persist.
 * @return true on success, false on validation or flash error.
 */
bool octolamp_storage_save_led_count(size_t led_count);

/**
 * Clear the persisted LED count from flash.
 *
 * After clearing, startup uses the firmware default active LED count.
 *
 * @return true on success, false on flash error.
 */
bool octolamp_storage_clear_led_count(void);
