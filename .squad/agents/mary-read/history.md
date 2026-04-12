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
- `firmware\src\app.c` currently toggles the onboard status LED in the normal render loop; user-facing runtime should keep that LED off and reserve it for fault signaling unless a requirement says otherwise.
- `firmware\src\led\led_strip.c` names the default effect `octolamp_led_strip_render_rainbow_chase`, but the current implementation is a full-strip rainbow gradient shifted by phase, so visible chase behavior must be verified on hardware instead of inferred from the function name.
- Default LED runtime review crosses `firmware\src\app.c`, `firmware\src\platform\board.c`, `firmware\src\led\led_strip.c`, and `firmware\README.md`.
