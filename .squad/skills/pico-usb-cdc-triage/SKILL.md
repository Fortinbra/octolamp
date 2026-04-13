---
name: "pico-usb-cdc-triage"
description: "Trace why a Pico SDK firmware does not enumerate as a USB CDC serial device, separating board config issues from SDK/build blockers."
domain: "firmware-platform"
confidence: "high"
source: "earned"
---

## Context
Use this when a Pico or RP2350 firmware appears to run on hardware, but no USB serial device shows up on the host.

## Patterns
- Trace the path end to end: target CMake option -> `pico_enable_stdio_usb(...)` -> Pico SDK `pico_stdio` target wiring -> `stdio_init_all()` in application startup.
- Inspect the generated build directory, not just source defaults; stale CMake cache values can silently keep USB stdio off.
- Check the Pico SDK TinyUSB availability early. If `lib\tinyusb` is missing or uninitialized, the SDK disables USB support even when the firmware requests it.
- Confirm the final ELF or link graph contains USB stdio pieces before blaming board headers or Windows drivers.

## Examples
- `firmware\CMakeLists.txt` enables USB stdio for `octolamp_firmware`, but `firmware\build\CMakeCache.txt` can still show a stale `OCTOLAMP_ENABLE_USB_STDIO=OFF`.
- `C:\ws\pico-sdk\src\rp2_common\tinyusb\CMakeLists.txt` warns that USB support is unavailable when `C:\ws\pico-sdk\lib\tinyusb` does not contain the expected TinyUSB content.
- `C:\ws\pico-sdk\src\rp2_common\pico_stdio_usb\CMakeLists.txt` only defines `pico_stdio_usb` when `tinyusb_device_unmarked` exists.

## Anti-Patterns
- Editing the board header first when the SDK never built USB support.
- Trusting README defaults or source-level options without checking the live build cache.
- Assuming LED activity proves USB CDC was compiled in.
