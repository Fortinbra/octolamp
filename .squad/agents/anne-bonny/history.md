# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- Core firmware work belongs in `firmware\`.
- WS2812 RGB LEDs are the primary output path.
- LED count must remain configurable with a default of 160.
- The codebase should favor readability and extension over clever tricks.
