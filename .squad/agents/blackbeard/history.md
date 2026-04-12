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
- The initial module seams are `src\platform\`, `src\led\`, `src\connectivity\`, and a thin `src\app.c` composition root.
- LED count is centralized through `firmware\config\octolamp_config.h.in` and generated into `octolamp\config.h`.
- `firmware\README.md` documents the structure and build flow for the Plasma 2350W target.
- The default chase now lives entirely in `firmware\src\led\led_strip.c` as a four-head, full-strip rainbow chase that advances several LEDs per frame so motion still reads at the default 75 ms timing.
- Normal runtime keeps the onboard status LED off; `firmware\src\app.c` reserves it for the explicit fault blink path.
- The key behavior surfaces for this work are `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\src\platform\board.c`, and `firmware\README.md`.
