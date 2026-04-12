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
- Captive-portal UI polish lives inside `firmware\src\connectivity\connectivity.c` as inline HTML assembled through `octolamp_connectivity_appendf`; reviewers need explicit buffer checks because the response body is capped at 2048 bytes and overflow paths fail with `ERR_BUF`.
- Animation-example review must treat `firmware\include\octolamp\animation_mode.h` plus `firmware\src\animation\animation_mode.c` as the public registry surface: every new example needs enum coverage, slug/label coverage, renderer dispatch coverage in `firmware\src\led\led_strip.c`, and README/portal alignment.
- Reviewer trap for "prettier portal" work: styling can accidentally hide the active-mode/source text or weaken runtime-only and reboot fallback messaging, which is more important than visual polish.
- Approved animation expansion now spans five registry-backed modes end to end: `firmware\include\octolamp\animation_mode.h`, `firmware\src\animation\animation_mode.c`, `firmware\src\led\led_strip.c`, `firmware\CMakeLists.txt`, and `firmware\README.md` all agree on `RAINBOW_CHASE`, `RAINBOW_FADE`, `AURORA`, `SUNSET_PULSE`, and `TWINKLE`.
- Captive-portal operational truth is now mirrored on both the main selection page and the apply-result page in `firmware\src\connectivity\connectivity.c`: each page shows the active mode, whether it came from the firmware default or a portal selection, and the runtime-only reboot fallback story.
- The polished portal currently fits inside the 4096-byte response body budget, but only narrowly (about 4029 bytes for the default-config main page), so future copy or extra modes need another buffer-budget check before approval.
- Current connectivity surface is still AP-only and animation-only: `firmware\include\octolamp\connectivity.h` exposes `STARTING`, `CAPTIVE_PORTAL`, and `ERROR` states, while `firmware\src\connectivity\connectivity.c` starts an open AP plus DHCP/DNS/HTTP portal and does not yet expose station-connected, station-connecting, or credential-persisted states.
- For requested Wi-Fi onboarding, acceptance must separate "portal submit succeeded" from "lamp joined the home network": reviewers need explicit evidence for persisted credential write/read, station-mode DHCP lease acquisition, reboot and cold-boot reuse of saved credentials, and fallback back to captive portal after failed join attempts.
- Reviewer trap for Wi-Fi onboarding: a captive portal that says "saved" or "connected" is not enough if the firmware never proves which IP it obtained, whether credentials survived flash reload, or what the user sees when association/authentication/DHCP fails.
- Current Wi-Fi persistence pass does write credentials to flash in `firmware\src\storage\storage.c` and reloads them during `firmware\src\connectivity\connectivity.c` startup, but the acceptance gate still fails if reviewer evidence never shows restart/cold-boot reuse on hardware.
- In `firmware\src\connectivity\connectivity.c`, `CYW43_LINK_JOIN` is not sufficient proof of local-network success; acceptance needs a real non-zero station IP plus a distinct DHCP-timeout fallback path instead of reporting success with `0.0.0.0`.
- With `OCTOLAMP_ENABLE_USB_STDIO` and `OCTOLAMP_ENABLE_UART_STDIO` off by default, serial `printf` output in `firmware\src\app.c` and `firmware\src\connectivity\connectivity.c` cannot count as the required human-visible "connecting / connected at <ip> / failed" outcome text.
- Wi-Fi portal review now spans `firmware\src\connectivity\connectivity.c`, `firmware\src\storage\storage.c`, `firmware\include\octolamp\connectivity.h`, `firmware\include\octolamp\storage.h`, `firmware\src\app.c`, and `firmware\README.md`; build validation on this workstation still requires Visual Studio `vcvars64.bat` plus the bundled CMake.
- Reviewer trap for Wi-Fi credential forms: the query parser must distinguish "parameter missing" from "parameter present but intentionally empty", or the lamp can silently keep an old password and block switching a saved SSID from WPA2 to open-network mode.
- Approved Wi-Fi persistence revision now fixes that trap in `firmware\src\connectivity\connectivity.c`: `octolamp_connectivity_query_value()` accepts `password=` as a found empty value, while the `/wifi` handler only preserves an existing password when the field is truly omitted for the same SSID.
- Current accepted Wi-Fi persistence surface preserves the earlier gate: `firmware\src\connectivity\connectivity.c`, `firmware\src\storage\storage.c`, `firmware\include\octolamp\connectivity.h`, `firmware\include\octolamp\storage.h`, `firmware\src\app.c`, and `firmware\README.md` still require DHCP-backed success, explicit human-facing outcomes, and captive-portal fallback.
- Review evidence for this pass included a successful `cmake --build firmware\build` run in the Visual Studio toolchain environment and flashing `firmware\build\octolamp_firmware.uf2` to BOOTSEL drive `D:\`, after which the drive disappeared as expected.
- Persisted animation selection now appears wired through flash storage: `firmware\src\storage\storage.c` stores the mode behind `OCTOLAMP_STORAGE_FLAG_HAS_ANIMATION_MODE`, while `firmware\src\connectivity\connectivity.c` loads it during startup and saves new selections from `/apply`.
- Current startup sequencing still matters for persistence review: `firmware\src\app.c` renders phase 0 of `OCTOLAMP_DEFAULT_ANIMATION_MODE` before `octolamp_connectivity_init()` loads any persisted mode, so approval must explicitly decide whether that one-frame default flash is acceptable or whether persisted mode must own the first visible frame after reboot.
- Reviewer trap for persisted animation work: `firmware\src\connectivity\connectivity.c` still labels any active non-default mode source as `portal selection`, even when it was reloaded from flash on boot, so docs and UI copy can overstate what happened unless they distinguish persisted state from a fresh portal action.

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


- Persisted animation selection is now approved across `firmware\src\app.c`, `firmware\src\connectivity\connectivity.c`, `firmware\src\storage\storage.c`, `firmware\include\octolamp\storage.h`, and `firmware\README.md`: applying a mode writes flash immediately, reboot shows the compiled default for the first frame by design, startup then restores the saved mode, and missing/corrupt/invalid stored values fall back through the existing storage validation path.
