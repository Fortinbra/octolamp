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
