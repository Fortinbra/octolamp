#include "octolamp/storage.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "octolamp/config.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

/**
 * Storage layout uses a single 4KB flash sector at the end of flash.
 *
 * The RP2350 has 4MB flash; we reserve the last sector for user data.
 * Sector offset: 4MB - 4KB = 0x3FF000
 *
 * Layout within the sector (256-byte page):
 *   [0x00..0x03] Magic bytes "OLMP" (OctolampP)
 *   [0x04]       Format version (1)
 *   [0x05]       Flags: bit 0 = has_wifi, bit 1 = has_animation_mode, bit 2 = has_led_count
 *   [0x06..0x26] Wi-Fi SSID (33 bytes, null-terminated)
 *   [0x27..0x66] Wi-Fi password (64 bytes, null-terminated)
 *   [0x67]       Animation mode (1 byte enum value)
 *   [0x68..0x69] Active LED count (uint16_t, little-endian)
 *   [0x6A..0xFF] Reserved for future use
 *
 * Flash writes require erasing the full 4KB sector first, then writing
 * 256-byte pages. We read the sector into RAM, modify it, erase, and write back.
 */

#define OCTOLAMP_STORAGE_SECTOR_SIZE 4096u
#define OCTOLAMP_STORAGE_PAGE_SIZE 256u
#define OCTOLAMP_STORAGE_FLASH_SIZE (4u * 1024u * 1024u)
#define OCTOLAMP_STORAGE_SECTOR_OFFSET (OCTOLAMP_STORAGE_FLASH_SIZE - OCTOLAMP_STORAGE_SECTOR_SIZE)

#define OCTOLAMP_STORAGE_MAGIC_0 'O'
#define OCTOLAMP_STORAGE_MAGIC_1 'L'
#define OCTOLAMP_STORAGE_MAGIC_2 'M'
#define OCTOLAMP_STORAGE_MAGIC_3 'P'
#define OCTOLAMP_STORAGE_FORMAT_VERSION 1u

#define OCTOLAMP_STORAGE_FLAG_HAS_WIFI (1u << 0)
#define OCTOLAMP_STORAGE_FLAG_HAS_ANIMATION_MODE (1u << 1)
#define OCTOLAMP_STORAGE_FLAG_HAS_LED_COUNT (1u << 2)

#define OCTOLAMP_STORAGE_OFFSET_MAGIC 0u
#define OCTOLAMP_STORAGE_OFFSET_VERSION 4u
#define OCTOLAMP_STORAGE_OFFSET_FLAGS 5u
#define OCTOLAMP_STORAGE_OFFSET_WIFI_SSID 6u
#define OCTOLAMP_STORAGE_OFFSET_WIFI_PASSWORD (OCTOLAMP_STORAGE_OFFSET_WIFI_SSID + OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH)
#define OCTOLAMP_STORAGE_OFFSET_ANIMATION_MODE (OCTOLAMP_STORAGE_OFFSET_WIFI_PASSWORD + OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH)
#define OCTOLAMP_STORAGE_OFFSET_LED_COUNT (OCTOLAMP_STORAGE_OFFSET_ANIMATION_MODE + 1u)

/**
 * RAM cache of the storage page to minimize flash reads.
 */
typedef struct octolamp_storage_cache
{
    bool initialized;
    bool valid;
    uint8_t flags;
    octolamp_wifi_credentials_t wifi_credentials;
    octolamp_animation_mode_t animation_mode;
    size_t led_count;
} octolamp_storage_cache_t;

static octolamp_storage_cache_t s_cache = {
    .initialized = false,
    .valid = false,
    .flags = 0u,
    .led_count = OCTOLAMP_DEFAULT_LED_COUNT,
};

static bool octolamp_storage_is_valid_led_count(size_t led_count)
{
    return (led_count > 0u) && (led_count <= OCTOLAMP_LED_COUNT_MAX);
}

/**
 * Get a read pointer to flash storage.
 */
static const uint8_t *octolamp_storage_flash_read_ptr(void)
{
    return (const uint8_t *)(XIP_BASE + OCTOLAMP_STORAGE_SECTOR_OFFSET);
}

/**
 * Validate the magic bytes and version at the start of the storage sector.
 */
static bool octolamp_storage_validate_header(const uint8_t *data)
{
    if (data[OCTOLAMP_STORAGE_OFFSET_MAGIC + 0] != OCTOLAMP_STORAGE_MAGIC_0)
    {
        return false;
    }
    if (data[OCTOLAMP_STORAGE_OFFSET_MAGIC + 1] != OCTOLAMP_STORAGE_MAGIC_1)
    {
        return false;
    }
    if (data[OCTOLAMP_STORAGE_OFFSET_MAGIC + 2] != OCTOLAMP_STORAGE_MAGIC_2)
    {
        return false;
    }
    if (data[OCTOLAMP_STORAGE_OFFSET_MAGIC + 3] != OCTOLAMP_STORAGE_MAGIC_3)
    {
        return false;
    }
    if (data[OCTOLAMP_STORAGE_OFFSET_VERSION] != OCTOLAMP_STORAGE_FORMAT_VERSION)
    {
        return false;
    }

    return true;
}

/**
 * Read storage data from flash into the cache.
 */
static void octolamp_storage_load_from_flash(void)
{
    const uint8_t *const flash_data = octolamp_storage_flash_read_ptr();

    if (!octolamp_storage_validate_header(flash_data))
    {
        printf("Storage: no valid data in flash (magic/version mismatch).\n");
        s_cache.valid = false;
        s_cache.flags = 0u;
        memset(&s_cache.wifi_credentials, 0, sizeof(s_cache.wifi_credentials));
        s_cache.animation_mode = OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE;
        s_cache.led_count = OCTOLAMP_DEFAULT_LED_COUNT;
        return;
    }

    s_cache.valid = true;
    s_cache.flags = flash_data[OCTOLAMP_STORAGE_OFFSET_FLAGS];

    memcpy(
        s_cache.wifi_credentials.ssid,
        &flash_data[OCTOLAMP_STORAGE_OFFSET_WIFI_SSID],
        OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH
    );
    s_cache.wifi_credentials.ssid[OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH - 1] = '\0';

    memcpy(
        s_cache.wifi_credentials.password,
        &flash_data[OCTOLAMP_STORAGE_OFFSET_WIFI_PASSWORD],
        OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH
    );
    s_cache.wifi_credentials.password[OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH - 1] = '\0';

    s_cache.animation_mode = (octolamp_animation_mode_t)flash_data[OCTOLAMP_STORAGE_OFFSET_ANIMATION_MODE];
    s_cache.led_count =
        (size_t)flash_data[OCTOLAMP_STORAGE_OFFSET_LED_COUNT] |
        ((size_t)flash_data[OCTOLAMP_STORAGE_OFFSET_LED_COUNT + 1u] << 8u);

    if (!octolamp_storage_is_valid_led_count(s_cache.led_count))
    {
        s_cache.flags &= (uint8_t)~OCTOLAMP_STORAGE_FLAG_HAS_LED_COUNT;
        s_cache.led_count = OCTOLAMP_DEFAULT_LED_COUNT;
    }

    printf("Storage: loaded from flash, flags=0x%02X.\n", s_cache.flags);
}

/**
 * Write current cache state to flash.
 *
 * Flash operations must be performed with interrupts disabled.
 */
static bool octolamp_storage_write_to_flash(void)
{
    uint8_t page_buffer[OCTOLAMP_STORAGE_PAGE_SIZE];
    memset(page_buffer, 0xFF, sizeof(page_buffer));

    page_buffer[OCTOLAMP_STORAGE_OFFSET_MAGIC + 0] = OCTOLAMP_STORAGE_MAGIC_0;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_MAGIC + 1] = OCTOLAMP_STORAGE_MAGIC_1;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_MAGIC + 2] = OCTOLAMP_STORAGE_MAGIC_2;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_MAGIC + 3] = OCTOLAMP_STORAGE_MAGIC_3;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_VERSION] = OCTOLAMP_STORAGE_FORMAT_VERSION;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_FLAGS] = s_cache.flags;

    memcpy(
        &page_buffer[OCTOLAMP_STORAGE_OFFSET_WIFI_SSID],
        s_cache.wifi_credentials.ssid,
        OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH
    );
    memcpy(
        &page_buffer[OCTOLAMP_STORAGE_OFFSET_WIFI_PASSWORD],
        s_cache.wifi_credentials.password,
        OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH
    );
    page_buffer[OCTOLAMP_STORAGE_OFFSET_ANIMATION_MODE] = (uint8_t)s_cache.animation_mode;
    page_buffer[OCTOLAMP_STORAGE_OFFSET_LED_COUNT] = (uint8_t)(s_cache.led_count & 0xffu);
    page_buffer[OCTOLAMP_STORAGE_OFFSET_LED_COUNT + 1u] = (uint8_t)((s_cache.led_count >> 8u) & 0xffu);

    const uint32_t interrupts = save_and_disable_interrupts();
    flash_range_erase(OCTOLAMP_STORAGE_SECTOR_OFFSET, OCTOLAMP_STORAGE_SECTOR_SIZE);
    flash_range_program(OCTOLAMP_STORAGE_SECTOR_OFFSET, page_buffer, OCTOLAMP_STORAGE_PAGE_SIZE);
    restore_interrupts(interrupts);

    printf("Storage: wrote to flash, flags=0x%02X.\n", s_cache.flags);
    s_cache.valid = true;

    return true;
}

bool octolamp_storage_init(void)
{
    if (s_cache.initialized)
    {
        return true;
    }

    printf("Storage: initializing from flash at offset 0x%X.\n", OCTOLAMP_STORAGE_SECTOR_OFFSET);
    octolamp_storage_load_from_flash();
    s_cache.initialized = true;

    return true;
}

bool octolamp_storage_has_wifi_credentials(void)
{
    if (!s_cache.initialized)
    {
        return false;
    }

    if (!s_cache.valid)
    {
        return false;
    }

    if ((s_cache.flags & OCTOLAMP_STORAGE_FLAG_HAS_WIFI) == 0)
    {
        return false;
    }

    return s_cache.wifi_credentials.ssid[0] != '\0';
}

bool octolamp_storage_load_wifi_credentials(octolamp_wifi_credentials_t *credentials)
{
    if (credentials == NULL)
    {
        return false;
    }

    if (!octolamp_storage_has_wifi_credentials())
    {
        return false;
    }

    memcpy(credentials, &s_cache.wifi_credentials, sizeof(*credentials));
    return true;
}

bool octolamp_storage_save_wifi_credentials(const octolamp_wifi_credentials_t *credentials)
{
    if (credentials == NULL)
    {
        printf("Storage: cannot save null credentials.\n");
        return false;
    }

    if (credentials->ssid[0] == '\0')
    {
        printf("Storage: cannot save credentials with empty SSID.\n");
        return false;
    }

    memcpy(&s_cache.wifi_credentials, credentials, sizeof(s_cache.wifi_credentials));
    s_cache.wifi_credentials.ssid[OCTOLAMP_STORAGE_WIFI_SSID_MAX_LENGTH - 1] = '\0';
    s_cache.wifi_credentials.password[OCTOLAMP_STORAGE_WIFI_PASSWORD_MAX_LENGTH - 1] = '\0';
    s_cache.flags |= OCTOLAMP_STORAGE_FLAG_HAS_WIFI;

    printf("Storage: saving Wi-Fi credentials for SSID '%s'.\n", s_cache.wifi_credentials.ssid);
    return octolamp_storage_write_to_flash();
}

bool octolamp_storage_clear_wifi_credentials(void)
{
    memset(&s_cache.wifi_credentials, 0, sizeof(s_cache.wifi_credentials));
    s_cache.flags &= (uint8_t)~OCTOLAMP_STORAGE_FLAG_HAS_WIFI;

    printf("Storage: clearing Wi-Fi credentials.\n");
    return octolamp_storage_write_to_flash();
}

bool octolamp_storage_has_animation_mode(void)
{
    if (!s_cache.initialized)
    {
        return false;
    }

    if (!s_cache.valid)
    {
        return false;
    }

    if ((s_cache.flags & OCTOLAMP_STORAGE_FLAG_HAS_ANIMATION_MODE) == 0)
    {
        return false;
    }

    return octolamp_animation_mode_is_valid(s_cache.animation_mode);
}

bool octolamp_storage_load_animation_mode(octolamp_animation_mode_t *mode)
{
    if (mode == NULL)
    {
        return false;
    }

    if (!octolamp_storage_has_animation_mode())
    {
        return false;
    }

    *mode = s_cache.animation_mode;
    return true;
}

bool octolamp_storage_save_animation_mode(octolamp_animation_mode_t mode)
{
    if (!octolamp_animation_mode_is_valid(mode))
    {
        printf("Storage: cannot save invalid animation mode %d.\n", (int)mode);
        return false;
    }

    s_cache.animation_mode = mode;
    s_cache.flags |= OCTOLAMP_STORAGE_FLAG_HAS_ANIMATION_MODE;

    printf("Storage: saving animation mode '%s'.\n", octolamp_animation_mode_label(mode));
    return octolamp_storage_write_to_flash();
}

bool octolamp_storage_clear_animation_mode(void)
{
    s_cache.animation_mode = OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE;
    s_cache.flags &= (uint8_t)~OCTOLAMP_STORAGE_FLAG_HAS_ANIMATION_MODE;

    printf("Storage: clearing animation mode.\n");
    return octolamp_storage_write_to_flash();
}

bool octolamp_storage_has_led_count(void)
{
    if (!s_cache.initialized)
    {
        return false;
    }

    if (!s_cache.valid)
    {
        return false;
    }

    if ((s_cache.flags & OCTOLAMP_STORAGE_FLAG_HAS_LED_COUNT) == 0)
    {
        return false;
    }

    return octolamp_storage_is_valid_led_count(s_cache.led_count);
}

bool octolamp_storage_load_led_count(size_t *led_count)
{
    if (led_count == NULL)
    {
        return false;
    }

    if (!octolamp_storage_has_led_count())
    {
        return false;
    }

    *led_count = s_cache.led_count;
    return true;
}

bool octolamp_storage_save_led_count(size_t led_count)
{
    if (!octolamp_storage_is_valid_led_count(led_count))
    {
        printf("Storage: cannot save invalid LED count %u.\n", (unsigned)led_count);
        return false;
    }

    s_cache.led_count = led_count;
    s_cache.flags |= OCTOLAMP_STORAGE_FLAG_HAS_LED_COUNT;

    printf("Storage: saving LED count %u.\n", (unsigned)led_count);
    return octolamp_storage_write_to_flash();
}

bool octolamp_storage_clear_led_count(void)
{
    s_cache.led_count = OCTOLAMP_DEFAULT_LED_COUNT;
    s_cache.flags &= (uint8_t)~OCTOLAMP_STORAGE_FLAG_HAS_LED_COUNT;

    printf("Storage: clearing LED count.\n");
    return octolamp_storage_write_to_flash();
}
