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
- Current accepted default runtime keeps the onboard LED dark by calling `octolamp_board_set_status_led(false)` at startup and never re-enabling it outside `octolamp_signal_error()`.
- The default chase now uses four evenly spaced heads, 12-LED tails, and a 3-LED step per 75 ms frame in `firmware\src\led\led_strip.c`, which yields obvious travel over the 160-LED default strip without changing the global frame delay.
- The shipped artifact for review is `firmware\build\octolamp_firmware.uf2`; from bootsel mode it is ready to copy to the board's mounted drive.
- Upcoming review for a rainbow-fade solid-color mode must prove the whole strip stays a single hue per frame, transitions stay smooth through wraparound, and the mode still respects brightness scaling and configured LED count.
- Upcoming review for captive-portal animation selection must prove who owns the selected mode, what happens before Wi-Fi comes up, how invalid or missing selections fall back, and whether the chosen mode persists across reboot/reset.
- Any implementation that adds portal-driven mode selection will need review across `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\include\octolamp\led_strip.h`, `firmware\src\connectivity\connectivity.c`, `firmware\include\octolamp\connectivity.h`, and `firmware\config\octolamp_config.h.in`.
- Current portal review found the rainbow fade renderer is correctly full-strip and uniform per frame, but startup sequencing still matters: `firmware\src\app.c` calls `octolamp_connectivity_init()` before `octolamp_led_strip_init()`, so reviewers must not accept docs that claim the default animation is already rendering during Wi-Fi bring-up unless code proves it.
- Firmware build validation succeeded from a plain shell only after calling Visual Studio `vcvars64.bat`, then running the bundled CMake and Ninja tools to produce `firmware\build\octolamp_firmware.uf2`.
- Approved portal revision now fixes that sequencing gap by calling `octolamp_start_default_animation()` in `firmware\src\app.c` before `octolamp_connectivity_init()`, rendering phase 0 of the compiled default and then resuming from phase 1 after Wi-Fi setup.
- Accepted rainbow fade + portal selection surface spans `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\src\connectivity\connectivity.c`, `firmware\include\octolamp\animation_mode.h`, `firmware\src\animation\animation_mode.c`, and `firmware\README.md`; the portal mode list is generated from the shared animation registry and remains runtime-only.

**Cross-Team Context (2026-04-12, updated after startup fix + approval)**

**Cycle:** Animation Portal Feature (Complete)  
**Parallel work by other agents:**
- **Anne Bonny** fixed the startup-sequence blocker: LED initialization now precedes connectivity init; compiled default renders before Wi-Fi startup
- **Blackbeard** designed and implemented the animation mode enum seam (`octolamp_animation_mode_t`), consolidating LED rendering inside the LED module and establishing a narrow connectivity state interface for portal-driven selection
- **Calico Jack** built the RM2 captive portal AP with animation mode selection form, wired to the interface Blackbeard created, with runtime-only selection and explicit startup fallback behavior
- **Bartholomew Roberts** successfully flashed the reviewed firmware build to the RP2040 board in BOOTSEL mode

**Team decisions merged into decisions.md (final set):**
- **Startup animation before connectivity:** Compiled default now genuinely renders during Wi-Fi bring-up as documented
- **Explicit animation mode seam:** Shared enum is sole cross-module representation; connectivity and LED properly sealed
- **Rainbow fade solid color:** Uniform full-strip per frame, confirmed and approved
- **Captive portal selection (runtime-only):** Portal-backed mode choice is transient; startup fallback is explicit with compiled default
- **Feature approved:** Full animation portal feature ready for merge

**Status:** COMPLETE—all three features (rainbow fade, portal selection, explicit startup behavior) approved and merged into decisions.md

