# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

- Captive portal regression (2026-04-13) is now APPROVED for production: Hardware validation confirms real phone successfully loads portal page, multiple reloads complete without error, LED animation heartbeat stable through interaction, HTTP response flush (`tcp_output`) is explicitly called after `tcp_write`, and `Connection: close` header properly signals response boundary to browser. All five acceptance gate criteria satisfied.
- Portal-visibility approval now requires hardware proof of a browser-accepted HTTP completion in `firmware\src\connectivity\connectivity.c`: repeated `GET /` plus stable heartbeats in `firmware\src\app.c` are necessary but not sufficient until the phone visibly renders the page or equivalent response-completion evidence is captured.
- Current HTTP panic review is centered on `firmware\src\connectivity\connectivity.c` callbacks `octolamp_connectivity_http_server_recv`, `octolamp_connectivity_http_server_sent`, `octolamp_connectivity_http_server_err`, and `octolamp_connectivity_close_http_connection`; approval now requires proof that each inbound lwIP `pbuf` and each HTTP connection slot has exactly one owner and one terminal release path.
- The latest hardware trace proves the app loop, AP, DHCP, and at least initial DNS/HTTP accept survive until the first `GET /`; for this symptom, reviewers should bias toward HTTP callback ownership/lifecycle mistakes before reopening earlier-stage speculation.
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
- AP-association review for the captive portal now spans `firmware\src\connectivity\connectivity.c`, `firmware\src\connectivity\dhcpserver.c`, `firmware\src\connectivity\dnsserver.c`, `firmware\src\app.c`, and `firmware\README.md`; the right reviewer question is "what happens the moment a client associates?" rather than only "does the portal HTML look right?"
- Current most-plausible onboarding break is in the DHCP/DNS packet path: both `firmware\src\connectivity\dhcpserver.c` and `firmware\src\connectivity\dnsserver.c` copy lwIP address storage directly into wire packets, so association can fail before any portal page renders even though the AP itself advertises correctly.
- Future captive-portal fixes must prove association stability on hardware: default LEDs keep animating while a phone joins, the phone receives a `192.168.4.x` lease, DNS redirects to `192.168.4.1`, the portal page actually opens, and the AP stays reachable until an explicitly verified station-success handoff shuts it down.
- Current source already calls `tcp_output(pcb)` in `firmware\src\connectivity\connectivity.c` after queueing HTTP response bytes, so unchanged association-time failure after a reflash is not enough to approve another HTTP-only explanation.
- The tighter repeated-failure gate now needs proof of stage separation on hardware: no reset (stable boot/session marker or reset-cause evidence across association), no app-loop wedge (animation/heartbeat continuity through join), and real DHCP plus DNS success before any claim that HTTP is the remaining blocker.
- In the current source, the most plausible still-unproven root cause is wire-format IP serialization: `firmware\src\connectivity\dhcpserver.c` writes `yiaddr` and DHCP options from `ip4_addr_get_u32(...)` storage, and `firmware\src\connectivity\dnsserver.c` copies `server->ip.addr` straight into the DNS A record, which is not the same as proving clients see `192.168.4.1` / `192.168.4.x` on the wire.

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

- WebConfig LED-count review now spans `firmware\src\connectivity\connectivity.c`, `firmware\src\storage\storage.c`, `firmware\src\led\led_strip.c`, `firmware\src\app.c`, `firmware\include\octolamp\storage.h`, `firmware\include\octolamp\led_strip.h`, `firmware\config\octolamp_config.h.in`, `firmware\CMakeLists.txt`, and `firmware\README.md`; the baseline design started compile-time only because `OCTOLAMP_LED_COUNT` came from CMake and sized the static LED buffer; current review now also covers the new runtime seams in storage and connectivity.
- Reviewer gate for portal LED-count work must prove explicit bounds, persistence across reboot and power loss, clearly documented application timing, non-destructive interaction with saved Wi-Fi and animation state, and no regression of the now-working captive-portal/local-Wi-Fi flows.
- Reviewer trap for this feature: `firmware\CMakeLists.txt` says LED count must be a positive integer, but the current regex check still accepts `0`; any WebConfig implementation must reject zero explicitly instead of copying that ambiguity into runtime validation.
- Current `/led-count` success copy in `firmware\src\connectivity\connectivity.c` is a reviewer truthfulness trap: it reports `LED count updated` and prints the requested active count before `octolamp_connectivity_process_pending_requests()` applies the queued save, so approval needs either clearer queued-vs-active wording or proof that the count is already authoritative by response time.
## Captive Portal Failure Analysis (2026-04-12)

**Symptom:** AP is visible but phone cannot reach portal; LED animation visible but portal never loads, AP disappears until reset.

**Root-cause review identified six code-level findings across association/DHCP/DNS/HTTP paths:**

### Critical Findings (High Risk)
1. **DHCPS_BASE_IP undefined** — `firmware\src\connectivity\dhcpserver.c:252,265,284` uses macro without visible definition; if undefined, DHCP lease addresses become 0 or garbage, phone cannot route to `192.168.4.1`.
2. **DNS buffer overflow** — `firmware\src\connectivity\dnsserver.c:146–160` writes response answer section without bounds checking; long incoming queries (>255-byte domains) overflow stack buffer and crash.
3. **HTTP accept() exhausts heap** — `firmware\src\connectivity\connectivity.c:1605–1610` allocates 6KB per client without limits; modern phones send 5–10 parallel captive-portal probes, exhausting RP2350A's ~100KB heap in seconds.

### Medium-Risk Findings
4. **AP enable blocks animation loop** — `firmware\src\connectivity\connectivity.c:1676–1679` wraps radio startup in `cyw43_arch_lwip_begin/end()`, pausing background thread; if RM2 module startup takes >500ms, LED animation stops visibly.
5. **Poll timeout too generous** — `firmware\src\connectivity\connectivity.c:1616` uses 10-second TCP poll interval; idle clients hold resources for 10 seconds instead of 2–3, amplifying memory exhaustion under concurrent load.
6. **Sloppy byte order** — `firmware\src\connectivity\dnsserver.c:165` inconsistently applies `htons()` to DNS response fields (minor code quality issue, no functional impact when values are zero).

**Confidence ranking:** Finding 1–3 are high-confidence; finding 4 is medium; finding 5–6 are speculative but real.

**Recommended next step:** Hardware test with real phone; check for DHCPS_BASE_IP definition in full source; add bounds validation to DNS response construction and connection limits to HTTP server before field deployment.

---

## 2026-04-12: Captive Portal Failure Investigation (Cross-Agent Context)

**Parallel work (Calico Jack):**
- Conducted independent connectivity-path investigation and identified a **single primary root cause** with very high confidence: `octolamp_connectivity_write_response()` (firmware/src/connectivity/connectivity.c:1158-1173) calls `tcp_write()` but never calls `tcp_output()`.
- **Failure mode:** Phone's captive-portal checker times out waiting for HTTP response before lwIP background task flushes buffered data to the wire. Phone drops association; LED stops; AP resets.
- **Fix:** One-line change—add `tcp_output(pcb)` after successful `tcp_write()` calls to force immediate transmission.
- **Confidence:** High. Classic signature for HTTP timeouts on captive-portal checkers; single-point-of-failure explanation for all observed symptoms.

**Calico Jack's finding vs. Your findings:**
- Calico Jack's root cause (tcp transmission) is **different from and independent of** your findings 1–6. Your findings remain valid; Calico Jack's finding is the most direct match to the observed failure mode.
- Your finding #4 (AP enable blocks animation) is **complementary**: if RM2 startup also delays entering portal state, the combined effect (blocked animation + slow portal response + phone timeout) is more likely to trigger observer notification of failure.
- Your finding #1 (DHCPS_BASE_IP) is still critical to verify and fix, as it would cause secondary failures even if Calico Jack's fix resolves the primary timing issue.
- Your finding #3 (HTTP heap exhaustion) is plausible secondary cause if the phone retries after initial timeout.

**Decision merged:**
- "Captive portal HTTP transmission requires explicit flush to wire" (Calico Jack primary finding)
- "Captive portal defect investigation findings" (Your review; summarized as six findings with confidence ranking)

**Next steps for team:**
1. **Apply Calico Jack's tcp_output() fix immediately** — highest confidence, single-line change, direct symptom match
2. **Hardware retest with Calico Jack fix applied** — verify portal loads and stays associated
3. **Verify DHCPS_BASE_IP definition** — check if Your finding #1 is a real defect (critical either way)
4. **If portal still fails post-fix:** Prioritize Your findings #2, #3, #4 in that order for sequential investigation
5. **Preventive:** Add Your recommended bounds checks (DNS) and connection limits (HTTP) regardless of whether they're blocking current failure

**Status:** Two-agent consensus on primary (Calico Jack) + secondary risks (You); ready for hardware validation with Calico Jack fix applied.

## 2026-04-14: Larger LED Strip Gate Review

**Request:** User needs 295 LEDs (180 LEDs/m dense strip) via WebConfig.

**Current state violations:**
- `OCTOLAMP_LED_COUNT=160` is the compile-time ceiling baked into every layer: static pixel buffer, storage validation, and portal form bounds.
- No runtime path exists to grow past the build maximum; the user must rebuild with `-DOCTOLAMP_LED_COUNT=295` or higher.

**Key architectural findings:**
- One source of truth works correctly: `octolamp_led_strip_max_length()` returns `OCTOLAMP_LED_COUNT` and all validation uses it.
- Storage stores LED count as `uint16_t`, so counts up to 65535 are representable. Validation still gates against the build max.
- Downgrade safety: if saved count > build max after a smaller firmware flash, `octolamp_storage_is_valid_led_count()` rejects it and falls back to build max.
- RAM check: 295 × 3 bytes = 885 bytes for the pixel buffer; RP2350 has 520 KB SRAM — trivially safe.

**Gate summary (see `.squad\decisions\inbox\mary-larger-led-strip-gate.md`):**
1. Single source of truth: build max propagates everywhere automatically.
2. Bounds: reject 0, negatives, overflow, above-max without silent mutation.
3. Persistence: survives reboot and cold boot; downgrade clamps safely.
4. Timing: result page must say "queued" if apply is deferred.
5. Grow/shrink: dark pixels above new count; no garbage on grow.
6. Regressions: portal and Wi-Fi must still work after larger builds.

**Affected paths for any future work:**
- `firmware\CMakeLists.txt`, `firmware\config\octolamp_config.h.in`
- `firmware\src\led\led_strip.c` (buffer, length helpers)
- `firmware\src\storage\storage.c` (validation)
- `firmware\src\connectivity\connectivity.c` (portal bounds, result pages)
- `firmware\src\app.c` (startup resolution)
- `firmware\README.md`

## 2026-04-14: Gamma Correction Gate Review

**Request:** Add gamma correction per Adafruit quick-fix (256-entry gamma8 LUT, ~2.8 exponent), applied per RGB channel before wire output.

**Current architecture observations:**
- Animation renderers all write linear RGB to `s_pixels[]` — clean separation.
- Brightness scaling is centralized in `octolamp_scale_channel()` inside `octolamp_pack_grb()`.
- Output path is single-point: `octolamp_pack_grb() → octolamp_put_pixel() → PIO`.
- No gamma exists yet — confirmed via codebase grep.

**Correct insertion point:** Gamma LUT lookup MUST happen in `octolamp_pack_grb()` AFTER brightness scaling, BEFORE wire packing. This preserves linear animation math and keeps the output path single-point.

**Gate criteria defined in `.squad\decisions\inbox\mary-gamma-correction-gate.md`:**
1. Gamma applied at correct location (after brightness, before wire)
2. Linear animation model preserved (renderers unchanged)
3. 256-entry lookup table matching Adafruit values
4. Boundary conditions safe (0→0, 255→255, no overflow)
5. No timing regression (3 LUT lookups per pixel trivially fits 75ms frame budget)
6. Maintainability (comment citing source)

**Status:** ACCEPTANCE CRITERIA DEFINED — no implementation exists yet; awaiting implementation for verdict.

**Key file for future gamma work:**
- `firmware\src\led\led_strip.c` lines 148–160 (the `octolamp_pack_grb` output path)


- Gamma correction implementation APPROVED (2026-04-14): The irmware\src\led\led_strip.c now contains a centralized s_gamma8[256] lookup table at lines 27-44, matching Adafruit's reference table byte-for-byte. Gamma is applied inside octolamp_pack_grb() after octolamp_scale_channel() (brightness) and before GRB wire packing — correct order preserved. All five animation renderers remain linear RGB and untouched by gamma logic. Boundaries verified: s_gamma8[0]=0 and s_gamma8[255]=255. No gamma spread to renderers. irmware\README.md line 83 documents the architecture truthfully. All acceptance gate criteria satisfied.
