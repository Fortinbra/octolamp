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
- A visible default chase here needs an explicit brightness mask with dark gaps; sliding a full-strip rainbow alone is not enough to read as a chase.
- The onboard status LED should stay off during normal runtime and remain reserved for explicit fault signaling.
- The firmware build now validates successfully with `cmake --build firmware\build` once CMake is available in the shell.

## Team Decisions & History

### 2026-04-12: Rainbow Chase Default Animation Complete
- **Work:** Implemented full-chain rainbow chase as default animation
- **Changes:** Animation rendering moved to LED module (`led_strip.c`); `app.c` reduced to timing/phase logic
- **Decision:** LED animation rendering stays in the LED module (recorded in shared decisions.md)
- **Status:** Build blocked on local machine (arm-none-eabi-gcc not installed); implementation verified through code review

### 2026-04-12: Chase Visibility and Status LED Runtime Cleanup
- **Work:** Changed the default animation to a repeating rainbow chase with dark gaps and removed the normal-runtime onboard LED heartbeat
- **Changes:** `firmware\src\led\led_strip.c` now applies a chase intensity mask before show; `firmware\src\app.c` keeps the status LED off outside the error path; `firmware\README.md` wording updated
- **Decision:** Keep the status LED dark during normal runtime and use it only for explicit fault signaling; visible chase defaults need dark space, not just hue motion
- **Status:** Firmware rebuild succeeded with the existing `firmware\build` directory
