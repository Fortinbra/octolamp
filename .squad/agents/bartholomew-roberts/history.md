# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- The active firmware target is the Pimoroni Plasma 2350W on RP2350A.
- The RM2 wireless module is part of the board context and should be treated as a first-class platform concern.
- Build and board wiring belong in `firmware\` and should stay easy to follow.
- LED count defaults should be centralized, not scattered.
