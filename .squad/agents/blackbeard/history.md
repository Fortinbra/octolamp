# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- The firmware work is centered in `firmware\`.
- The hardware target is the Pimoroni Plasma 2350W using RP2350A and the RM2 wireless module.
- WS2812 LED count must stay configurable with a default of 160.
- Code should stay organized, easy to follow, self-documenting, and simple to extend.
- The firmware workspace now builds from `firmware\CMakeLists.txt` with SDK defaults resolved in `firmware\cmake\pico_sdk_import.cmake`.
- The initial module seams are `src\platform\`, `src\led\`, `src\connectivity\`, `src\storage\`, and a thin `src\app.c` composition root.
- LED count is centralized through `firmware\config\octolamp_config.h.in` and generated into `octolamp\config.h`.
- `firmware\README.md` documents the structure and build flow for the Plasma 2350W target.
- The default chase now lives entirely in `firmware\src\led\led_strip.c` as a four-head, full-strip rainbow chase that advances several LEDs per frame so motion still reads at the default 75 ms timing.
- Normal runtime keeps the onboard status LED off; `firmware\src\app.c` reserves it for the explicit fault blink path.
- The key behavior surfaces for this work are `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\src\platform\board.c`, and `firmware\README.md`.
- Shared animation selection now runs through `firmware\include\octolamp\animation_mode.h`, so app, LED rendering, and connectivity share one explicit enum surface.
- `firmware\src\led\led_strip.c` now exposes a generic animation renderer plus a solid `rainbow fade` mode, while keeping chase and fade pixel generation inside the LED module.
- `firmware\src\connectivity\connectivity.c` now owns captive-portal animation selection state and defaults cleanly back to `OCTOLAMP_DEFAULT_ANIMATION_MODE` until setup writes a choice.
- `firmware\CMakeLists.txt`, `firmware\config\octolamp_config.h.in`, and `firmware\README.md` now centralize the default startup animation as an obvious firmware configuration surface.
- Firmware validation succeeded with configure + build through the Visual Studio-bundled CMake against `firmware\build`.
- `firmware\src\storage\storage.c` provides explicit flash persistence using a single 4KB sector at the end of the 4MB flash.
- Storage module persists Wi-Fi credentials (SSID/password) and animation mode across restarts and power cycles.
- Connectivity state machine supports `STATION_CONNECTING`, `STATION_CONNECTED`, and `CAPTIVE_PORTAL` states with explicit fallback.
- Startup behavior: storage init → default animation render → try saved Wi-Fi → fallback to portal if connection fails.
- The `octolamp_connectivity_poll()` function must be called in the main loop to monitor station connection health.
- Flash handoff uses `C:\ws\octolamp\firmware\build\octolamp_firmware.uf2` as the reviewed artifact path.
- On this hardware, the BOOTSEL mass-storage mount may present on `D:\` with a volume label like `RP2350`; `INFO_UF2.TXT` and `INDEX.HTM` are the reliable BOOTSEL markers.
- After a successful UF2 copy, the BOOTSEL drive can disappear immediately as the board resets into firmware; treat that disappearance as expected success when the copy itself completed.
- The latest captive-portal fix handoff succeeded by copying `firmware\build\octolamp_firmware.uf2` to BOOTSEL drive `D:\`; immediate drive disappearance matched the expected post-flash reset behavior.

## Cross-Team Context (2026-04-12)

**Cycle:** Animation Portal Feature  
**Parallel work by other agents:**
- **Calico Jack** completed the RM2 captive portal AP with animation mode selection form, wired to the connectivity interface created here, with runtime-only selection and explicit startup fallback behavior.
- **Mary Read** completed default runtime review (APPROVE) and set a review gate for upcoming rainbow fade and portal mode work, requiring explicit animation ownership, startup fallback documentation, and persistence promise coverage.
- **Bartholomew Roberts** successfully flashed the reviewed firmware build to the RP2040 board in BOOTSEL mode.

**Team decisions merged into decisions.md:**
- **Explicit animation mode seam:** The shared enum (`octolamp_animation_mode_t`) is now the only cross-module representation for LED modes.
- **Captive portal runtime-only:** Portal selections are transient; startup behavior is explicit with fallback to compiled `OCTOLAMP_DEFAULT_ANIMATION_MODE`.
- **Default runtime approved:** Build artifact `firmware\build\octolamp_firmware.uf2` passed full review.
- **Rainbow fade + portal review gate:** Future work must prove animation ownership, startup fallback, and persistence promise.

