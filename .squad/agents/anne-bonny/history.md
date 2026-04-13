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
- If startup docs promise the compiled default animation is already live during Wi-Fi bring-up, `firmware\src\app.c` should initialize the strip and push an initial frame before `octolamp_connectivity_init()`.
- `firmware\src\connectivity\connectivity.c` and `firmware\README.md` both describe boot-time animation ownership, so they need to stay aligned with the actual init order in `firmware\src\app.c`.
- New animation examples should be added through the shared registry in `firmware\src\animation\animation_mode.c` so the captive portal surface updates automatically from the same source of truth.
- Richer LED modes here work best as stateless renderers in `firmware\src\led\led_strip.c`, using shared palette, pulse, and deterministic sparkle helpers derived from `(phase, index)`.
- Key paths for adding shared animation examples are `firmware\include\octolamp\animation_mode.h`, `firmware\src\animation\animation_mode.c`, `firmware\include\octolamp\led_strip.h`, `firmware\src\led\led_strip.c`, `firmware\CMakeLists.txt`, and `firmware\README.md`.
- Fortinbra explicitly gave dealer's choice on new animations, so the right move is to add several showcase modes without disturbing the existing chase, fade, startup, or registry seams.
- Station-mode Wi-Fi success here must be keyed off `cyw43_tcpip_link_status(..., CYW43_ITF_STA) == CYW43_LINK_UP` plus a non-zero STA netif IP, not the earlier join-only status.
- The captive-portal acceptance seam now needs explicit human-visible Wi-Fi outcomes in the HTTP UI: saved, connecting, connected at the real DHCP IP, and failed with the fallback reason.
- Keeping the HTTP status surface alive across AP-to-STA handoff makes Wi-Fi setup readable without relying on disabled serial logs; the main implementation lives in `firmware\src\connectivity\connectivity.c`, with the promise documented in `firmware\include\octolamp\connectivity.h` and `firmware\README.md`.
- Persisted animation mode already rides the flash-backed storage layer: `firmware\src\connectivity\connectivity.c` loads the saved enum during `octolamp_connectivity_init()` and writes new selections immediately through `octolamp_storage_save_animation_mode()`.
- Reboot behavior must stay explicit: `firmware\src\app.c` shows the compiled startup default first, then runtime can switch to the saved animation once connectivity startup restores it; keep `firmware\src\connectivity\connectivity.c`, `firmware\include\octolamp\connectivity.h`, and `firmware\README.md` aligned on that handoff.
- For phone-facing captive portal work here, keep the HTTP surface boring: a small HTML page from `firmware\src\connectivity\connectivity.c`, explicit `Content-Length`, conservative no-cache headers, and clean `Connection: close` semantics beat richer styling.
- If lwIP `tcp_close()` returns `ERR_MEM` after a response is fully acknowledged, do not immediately abort the client socket; mark the Octolamp HTTP slot pending-close and retry from `sent`/`poll` so real phones see a graceful portal response.
- The current portal-rendering compatibility seam lives in `firmware\src\connectivity\connectivity.c`; a successful rebuild artifact lands at `firmware\build\octolamp_firmware.uf2`.
- LED-count capacity work here is safest when the firmware keeps a separate build-time ceiling (`OCTOLAMP_LED_COUNT`) and startup default active length (`OCTOLAMP_DEFAULT_LED_COUNT`), with storage and portal validation both bounded by the ceiling while startup still honors the saved count before the first visible frame.
- Gamma correction for WS2812 output should stay centralized in `firmware\src\led\led_strip.c` at the final emit path, so animations and stored pixel intent remain linear RGB.
- The Adafruit-style `gamma8` lookup now lives alongside the LED output pack step; `firmware\README.md` documents that brightness limiting and gamma correction both happen right before pixels are sent.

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

### 2026-04-12: Startup Animation Sequencing Fix + Portal Approval
- **Work:** Revised boot init order to render compiled default animation before Wi-Fi connectivity startup
- **Changes:** `firmware\src\app.c` now initializes strip and renders phase 0 before `octolamp_connectivity_init()`; updated startup docs in `firmware\src\connectivity\connectivity.c` and `firmware\README.md` to match actual code flow
- **Decision:** Mary Read APPROVED the full animation-portal feature set after this blocker was fixed
- **Status:** Feature ready for merge; portal mode selection, rainbow-fade rendering, and runtime-only persistence all approved; all startup behavior documented and code-backed

### 2026-04-12: Added shared aurora, sunset pulse, and twinkle examples
- **Work:** Expanded the shared animation-mode surface with three extra showcase modes
- **Changes:** Added aurora, sunset pulse, and twinkle to `firmware\include\octolamp\animation_mode.h`, `firmware\src\animation\animation_mode.c`, `firmware\include\octolamp\led_strip.h`, `firmware\src\led\led_strip.c`, `firmware\CMakeLists.txt`, and `firmware\README.md`; updated the LED animation surface skill with the stateless helper pattern
- **Decision:** New examples stay registry-driven and render statelessly in the LED module so the portal, app loop, and startup fallback seams remain unchanged
- **Status:** Firmware rebuild succeeded in `firmware\build`

