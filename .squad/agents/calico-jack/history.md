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
- Captive-portal mode selection now lives in `firmware\src\connectivity\connectivity.c`, with runtime rendering still flowing through `firmware\src\app.c` and `firmware\src\led\led_strip.c`.
- Supported portal choices should come from the shared animation-mode registry in `firmware\src\animation\animation_mode.c`, not from duplicated portal-only strings.
- This pass keeps portal selection runtime-only: reboot or reset returns the lamp to `OCTOLAMP_DEFAULT_ANIMATION_MODE` until a valid portal selection is applied again.
- `firmware\boards\octolamp_plasma2350w.h` now carries the explicit Plasma 2350W / RP2350A board assumptions needed to enable Pico SDK CYW43 support for the portal build.

## Cross-Team Context (2026-04-12)

**Cycle:** Animation Portal Feature  
**Parallel work by other agents:**
- **Blackbeard** designed and implemented the animation mode enum seam (`octolamp_animation_mode_t`), establishing a narrow state interface in connectivity for portal-driven selection without leaking portal details into the LED module.
- **Mary Read** completed default runtime review (APPROVE) and set a review gate for upcoming rainbow fade and portal mode work, requiring explicit animation ownership, startup fallback documentation, and persistence promise coverage.
- **Bartholomew Roberts** successfully flashed the reviewed firmware build to the RP2040 board in BOOTSEL mode.

**Team decisions merged into decisions.md:**
- **Explicit animation mode seam:** The shared enum is now the only cross-module representation for LED modes; connectivity owns selection state through a narrow interface.
- **Captive portal runtime-only:** Portal selections applied here are transient; startup behavior is explicit with fallback to compiled default.
- **Default runtime approved:** Build artifact passed full review.
- **Rainbow fade + portal review gate:** Future work must prove animation ownership, startup fallback, and persistence promise.

