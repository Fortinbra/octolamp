# Pico USB stdio audit

## When to use

Use this when Pico/RP2040/RP2350 firmware appears alive but the host never sees a USB serial device.

## Checks

1. Inspect the active build cache, not just source defaults.
   - Confirm the project-specific USB option is actually `ON`.
   - Confirm the generated cache did not leave `PICO_STDIO_USB` disabled.
2. Inspect the generated target graph (`build.ninja` or equivalent).
   - Look for `LIB_PICO_STDIO_USB` in compile defines.
   - Look for `pico_stdio_usb` in the linked target inputs.
3. Fresh-configure once in a clean build directory.
   - Watch configure output for TinyUSB warnings.
   - If TinyUSB is unavailable, `pico_enable_stdio_usb(...)` in CMake is not enough.
   - Prefer a configure-time guard in the project CMake when USB stdio is required, so missing TinyUSB fails loudly instead of producing a misleading non-CDC firmware.
4. Only then inspect firmware startup order.
   - If `stdio_init_all()` runs first, later storage/Wi-Fi work is usually not the reason the device never enumerates.
5. Compare the board header against vendor reference, but treat board drift as a secondary investigation unless USB-specific defines are missing.

## Octolamp-specific notes

- Main startup seam: `firmware\src\app.c`
- Build surface: `firmware\CMakeLists.txt`
- Board assumptions: `firmware\boards\octolamp_plasma2350w.h`
- Reviewed artifact path: `firmware\build\octolamp_firmware.uf2`
