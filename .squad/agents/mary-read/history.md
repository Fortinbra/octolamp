# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- Test plans need to cover configurable LED counts with 160 as the default.
- Firmware readability and extension safety are explicit project requirements, not nice-to-haves.
- Hardware assumptions should be obvious in code and configuration.
