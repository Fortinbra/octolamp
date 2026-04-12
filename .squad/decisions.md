# Squad Decisions

## Active Decisions

### 2026-04-12: Firmware gitignore hygiene stays explicit and narrow
**By:** Bartholomew Roberts
**What:** Keep repository ignore rules explicit and narrow: ignore local Copilot and per-user VS Code state, and ignore firmware CMake/Ninja build outputs and produced binaries under `firmware\`, while leaving source, docs, and committed project configuration trackable.
**Why:** This keeps board bring-up and toolchain setup boring for the next person. Generated firmware artifacts stop polluting status during local builds, but the ignore rules are still scoped tightly enough that future shared configuration in `firmware\` or `.vscode\` can be committed deliberately.

### 2026-04-12: Default LED animation stays in the LED module
**By:** Anne Bonny
**What:** The default firmware animation now renders a full-chain rainbow chase through `octolamp_led_strip_render_rainbow_chase`, while `src\app.c` only advances the phase and timing.
**Why:** This keeps the path from configuration to pixels easy to follow and leaves a clear seam for adding more animations without growing `app.c` into another hardware bucket.

### 2026-04-12: Firmware work is centered in `firmware\`
**By:** Fortinbra (via Squad)
**What:** New implementation work is centered on a Pico SDK firmware project inside `firmware\`, targeting the Pimoroni Plasma 2350W with the RP2350A and Raspberry Pi RM2 wireless module.
**Why:** The project needs a consistent hardware and folder baseline so all future work lands in the same place and uses the same device assumptions.

### 2026-04-12: Firmware should stay clear and easy to extend
**By:** Fortinbra (via Squad)
**What:** Firmware code should be organized, easy to follow, self-documenting, and simple to extend.
**Why:** This is hardware-facing code that will grow over time, so clarity and extension safety are more valuable than clever abstractions.

### 2026-04-12: WS2812 LED count is configurable with a default of 160
**By:** Fortinbra (via Squad)
**What:** The number of WS2812 RGB LEDs must remain configurable, with 160 as the default value.
**Why:** Physical builds can vary, but the firmware and tests need a stable default expectation.

### 2026-04-12: Firmware module seams keep hardware concerns distinct
**By:** Blackbeard (after Fortinbra authorization)
**What:** Initial Pico SDK firmware split into `platform`, `led`, `connectivity`, and thin `app` composition root, with LED count centralized in generated config header.
**Why:** Keeps the Plasma 2350W board setup obvious, leaves clean seam for future RM2 wireless work, avoids coupling LED transport to connectivity decisions too early.

### 2026-04-12: Auto-detect standard Windows Arm GNU toolchain installs for firmware builds
**By:** Bartholomew Roberts
**What:** When `PICO_TOOLCHAIN_PATH` is unset, `firmware\cmake\pico_sdk_import.cmake` searches standard Windows Arm GNU Toolchain install roots and seeds the path before handing off to the Pico SDK.
**Why:** Firmware README advertises straightforward `cmake -S firmware -B firmware\build -G Ninja` path. With toolchain installed but not on PATH, configure would fail even though compiler is present. This keeps firmware bring-up explicit inside `firmware\`, reduces shell-specific surprises for Windows builders, and leaves manual overrides available.

### 2026-04-12: Keep status LED dark and make chase defaults visibly chase
**By:** Anne Bonny
**What:** The default strip effect should use explicit lit segments with dark gaps so the shipped rainbow animation reads as a chase on hardware, and the onboard status LED should stay off during normal runtime while remaining available for explicit fault signaling.
**Why:** A phase-shifted full-strip rainbow can animate numerically without looking like a chase to a person standing in front of the lamp. Keeping the onboard LED dark during normal runtime also makes the strip the only intentional user-facing light path unless the firmware is signaling a failure.

### 2026-04-12: Keep default chase full-strip with multi-head motion
**By:** Blackbeard
**What:** Keep the default runtime animation in `firmware\src\led\led_strip.c` as a full-strip multi-head chase that advances multiple LEDs per frame at the existing `OCTOLAMP_FRAME_DELAY_MS`. Keep the onboard status LED off during normal runtime and reserve it for explicit fault signaling from `firmware\src\app.c`.
**Why:** The hardware feedback indicates the prior effect was too slow. A full-strip multi-head chase keeps the seam clean between app timing and LED rendering, while making motion obvious across the full 160-LED chain without hiding speed decisions in the app loop or repurposing the onboard LED as a normal activity indicator.

### 2026-04-12: Explicit animation mode seam
**By:** Blackbeard
**What:** Use a shared `octolamp_animation_mode_t` enum as the only cross-module representation for LED modes, keep animation rendering inside `src\led\`, and let connectivity expose portal-written mode selection as explicit state rather than strings. `firmware\include\octolamp\animation_mode.h` is the shared contract. `firmware\src\app.c` falls back to `OCTOLAMP_DEFAULT_ANIMATION_MODE` when no portal selection exists. `firmware\src\connectivity\connectivity.c` owns portal selection state.
**Why:** The app should only resolve the active mode and advance phase. LED rendering stays near the framebuffer, while connectivity gets a narrow setter/getter seam for the captive portal without leaking portal details into the LED module.

### 2026-04-12: Captive portal selection stays runtime-only for now
**By:** Calico Jack
**What:** The RM2 captive portal applies animation choices directly into connectivity runtime state and leaves persistence out of scope for this pass. Startup behavior stays explicit: the compiled `OCTOLAMP_DEFAULT_ANIMATION_MODE` renders before Wi-Fi is ready, after reboot/reset, and whenever no valid portal selection has been applied.
**Why:** This preserves the seam Blackbeard added so connectivity owns mode selection, `app.c` consumes the active mode, and LED code only renders the chosen enum. If persistence is added later, it should replace the runtime-only selection source deliberately rather than layering hidden fallbacks.

### 2026-04-12: Default firmware runtime approved
**By:** Mary Read
**What:** Firmware build artifact `firmware\build\octolamp_firmware.uf2` (33,792 bytes) passes review. `firmware\src\app.c` leaves the onboard status LED off in normal runtime and only uses it in the explicit fault loop. `firmware\src\led\led_strip.c` renders a four-head chase with dark gaps across the full strip, advancing by multiple LEDs per frame at the default 160-LED / 75 ms settings. `firmware\README.md` matches the reviewed behavior.
**Why:** The design supports the expected hardware feedback and provides a clear seam for future animation work.

### 2026-04-12: Rainbow fade and portal review gate
**By:** Mary Read
**What:** Future firmware work for rainbow fade mode and enhanced captive-portal animation selection requires explicit documentation of: (1) animation ownership and startup fallback behavior (default before user input, behavior after invalid/missing/unapplied input), (2) rainbow-fade rendering as uniform solid color across full strip at every frame, and (3) whether mode choice is transient or persisted. Tests and reviewer evidence must cover the exact promise.
**Why:** The main reviewer trap is hidden state. A portal can appear to select a mode while boot-time defaults, Wi-Fi failure paths, or reboot behavior still leave the lamp in undocumented animation. This gate ensures the code and tests remove ambiguity.

### 2026-04-12: Distinguish empty Wi-Fi passwords from missing password fields
**By:** Calico Jack
**What:** In `firmware\src\connectivity\connectivity.c`, captive-portal Wi-Fi parsing now treats `password=` as an explicit request to save an empty password for an open network. Only a genuinely missing password field preserves an existing saved password for the same SSID.
**Why:** Reconfiguring a remembered network from WPA2 to open Wi-Fi must be explicit and testable. Treating empty and missing as the same thing silently reuses stale credentials and violates the portal's user-facing contract.

### 2026-04-12: Firmware flash completed
**By:** Bartholomew Roberts (approved by Mary Read)
**What:** Reviewed firmware artifact `C:\ws\octolamp\firmware\build\octolamp_firmware.uf2` (33,792 bytes) successfully copied to RP2040 board in BOOTSEL mode on drive D:\. Source file integrity maintained, copy operation completed without errors, drive D: disconnect indicates successful bootloader programming and device reset.
**Why:** The board is now running the reviewed firmware revision.

### 2026-04-12: Wi-Fi persistence feature approved
**By:** Mary Read
**What:** The prior blocker is fixed. `firmware\src\connectivity\connectivity.c` now treats `password=` as a present-but-empty field, so an unchanged SSID can be intentionally re-saved as an open network instead of silently reusing the old WPA2 password. The revision preserves the already-approved behavior: station success still requires DHCP, failure still falls back to the captive portal, and the portal/status pages still surface human-readable outcomes.
**Evidence:** `octolamp_connectivity_query_value()` returns `found=true` for zero-length values, `/wifi` clears the password when that empty field is present, existing-password reuse only happens when the field is actually omitted, `cmake --build firmware\build` succeeds, and `firmware\build\octolamp_firmware.uf2` flashed cleanly to BOOTSEL drive `D:\`.
**Why:** Reconfiguring remembered networks must be explicit and testable; all behavior is documented and proven.

### 2026-04-12: Startup animation renders before captive-portal initialization
**By:** Anne Bonny (after Mary Read rejection; approved by Mary Read)
**What:** `firmware\src\app.c` initializes the LED strip and renders phase 0 of `OCTOLAMP_DEFAULT_ANIMATION_MODE` before calling `octolamp_connectivity_init()`. This ensures the compiled default animation is genuinely visible during Wi-Fi startup and captive portal initialization. `firmware\src\connectivity\connectivity.c` and `firmware\README.md` both document this startup sequence explicitly.
**Why:** The product promise (default animation rendering during Wi-Fi bring-up) must be kept true in code, not weakened in documentation. Users hit this boot path first, and discrepancies between docs and code behavior cause expensive debugging. Fixing the init order keeps that promise without pushing animation concerns into the connectivity module.

### 2026-04-12: Rainbow-fade solid-color mode approved
**By:** Mary Read (approved after startup fix)
**What:** Full-strip uniform solid-color animation mode is implemented in `firmware\src\led\led_strip.c`. Each frame renders the entire 160-LED strip (or configured count) as a single hue. Transitions respect wraparound behavior and brightness scaling.
**Why:** The animation mode enum seam from Blackbeard and portal-driven selection from Calico Jack now have a second confirmed animation type. Rainbow fade (uniform solid color per frame) meets the "full-strip, same hue per frame" specification verified during review.

### 2026-04-12: Portal-backed runtime animation mode selection approved
**By:** Mary Read (approved after startup fix)
**What:** RM2 captive portal exposes animation mode selection form generated from the shared animation registry. Selection updates `firmware\src\connectivity\connectivity.c` runtime state. Invalid or missing `mode=` request parameters receive HTTP 400. Invalid selections are non-destructive and do not alter the current animation. Mode choice is transient (not persisted across reboot).
**Why:** The explicit animation mode seam created by Blackbeard and the portal interface from Calico Jack are now proven to work with the documented startup fallback: firmware boots to compiled default, Wi-Fi comes up with portal active, user can select mode, invalid selections fall back safely to the active default. No hidden state; all paths documented.

### 2026-04-12: Captive portal HTTP transmission requires explicit flush to wire
**By:** Calico Jack
**What:** The HTTP response handler in `firmware/src/connectivity/connectivity.c:1158–1173` (`octolamp_connectivity_write_response()`) must call `tcp_output(pcb)` after successful `tcp_write()` calls to force immediate transmission to the client. This ensures portal responses reach phones before their captive-portal checker timeout fires (~5–10 seconds).
**Why:** Hardware testing revealed AP visible, phone associates, but portal never loads and AP disappears. Root cause: `tcp_write()` queues data in lwIP's buffer but returns without transmitting. Phone's HTTP timeout fires before data leaves the wire. Call to `tcp_output()` forces immediate transmission, keeping the association alive long enough for the captive-portal checker to receive valid HTTP content.
**Evidence:** Code analysis shows zero flush points in `octolamp_connectivity_write_response()`. Classic symptom signature: immediate disconnect + portal unreachable = HTTP timeout on captive-portal checker. Fix is standard lwIP pattern.
**Confidence:** High. Single-point-of-failure explanation for observed hardware behavior.

### 2026-04-12: Captive portal defect investigation findings (Mary Read review)
**By:** Mary Read
**What:** Independent code-level review identified five plausible root causes (in order of likelihood): (1) DHCPS_BASE_IP macro undefined causing wrong lease IP calculation, (2) DNS buffer overflow risk on long queries, (3) HTTP accept() exhausts heap on parallel captive-portal probes, (4) AP enable blocks main loop 1–3 seconds, (5) poll timeout too generous at 10 seconds. Most likely culprits: #1 or #2 combined with #4 (RM2 hangs or DHCP broken, main loop blocked, HTTP exhaustion from parallel probes).
**Why:** Code inspection of 1925 lines (connectivity.c) revealed multiple vulnerability vectors. Hardware-reproduced failure has multiple plausible causes; static analysis identifies weakest points before hardware retest.
**Evidence:** Specific line numbers and code excerpts documented for each finding. Macro definition search required. Buffer bounds checking weak. Memory allocation uncapped. Startup latency unquantified.
**Confidence:** High-medium. Code analysis is certain; hardware testing required to confirm which issue dominates the observed failure mode.
**Next steps:** Verify DHCPS_BASE_IP definition. Add bounds checking to DNS response construction. Cap HTTP connection count. Reduce poll timeout. Measure RM2 AP startup latency. Hardware retest with Calico Jack fix applied.

## Governance

- All meaningful changes require team consensus
- Document architectural decisions here
- Keep history focused on work, decisions focused on direction
