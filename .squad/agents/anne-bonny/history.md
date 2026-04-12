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
- The default animation now reads as `app.c` timing plus `src\led\led_strip.c` frame generation via `octolamp_led_strip_render_rainbow_chase`.
- Team preference here is to keep animation logic close to the LED framebuffer and keep `app.c` thin.
- Key paths for LED behavior are `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\include\octolamp\led_strip.h`, and `firmware\README.md`.

## Team Decisions & History

### 2026-04-12: Rainbow Chase Default Animation Complete
- **Work:** Implemented full-chain rainbow chase as default animation
- **Changes:** Animation rendering moved to LED module (`led_strip.c`); `app.c` reduced to timing/phase logic
- **Decision:** LED animation rendering stays in the LED module (recorded in shared decisions.md)
- **Status:** Build blocked on local machine (arm-none-eabi-gcc not installed); implementation verified through code review
