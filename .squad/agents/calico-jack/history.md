# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- Connectivity work is tied to the Plasma 2350W board and its RM2 wireless module.
- Wireless concerns should stay separate from WS2812 driving logic.
- The codebase should stay self-documenting and easy to extend as features grow.
