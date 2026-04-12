# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

### AP Crash Hardening (2026-04-12)
- The most credible association-time board-wide crash path in the captive portal was HTTP accept-time heap pressure, not another speculative UI bug.
- `firmware\src\connectivity\connectivity.c` previously allocated roughly 5.9 KB per accepted HTTP client in the lwIP callback path; on Pico builds with default malloc panic behavior, that can make phone probe bursts look like a full firmware crash.
- The safe hardening seam is a fixed static HTTP connection pool with an explicit small connection limit, so captive-portal client probes cannot trigger heap allocation or OOM panic during association.
- `firmware\src\connectivity\connectivity.c` is the primary file for AP/HTTP crash hardening, while `firmware\src\connectivity\dhcpserver.c` and `firmware\src\connectivity\dnsserver.c` remain separate validation gates for lease and redirect proof.

### AP Crash Hardening Follow-up (2026-04-12)
- HTTP lwIP callbacks in `firmware\src\connectivity\connectivity.c` should stay lightweight; diagnostic logging now happens from `octolamp_connectivity_poll()` instead of inside accept/error callbacks.
- Connection-state reuse now resets only metadata (not full buffer memset) to avoid multi-kilobyte memory clearing in association-time callbacks.

### Captive Portal Architecture (2026-04-12)
- Captive portal uses `pico_cyw43_arch_lwip_threadsafe_background` for thread-safe lwIP access; TCP callbacks run inside automatic `cyw43_arch_lwip_begin/end` context and must NOT re-wrap.
- DHCP server assigns leases via octet-only writes (yiaddr[3] = DHCPS_BASE_IP + index), which is fragile; safe fix requires full 4-octet IP calculation and explicit copy.
- DNS and DHCP response packet building lacks cumulative bounds checking; option writing can overflow without validation.
- HTTP connection pool is unbounded, allowing parallel captive-portal probes to exhaust heap; safe fix requires connection limit (1–2) or pooling.
- Portal failure signature (AP visible, associates, HTTP times out, drops) indicates either DHCP lease failure or connection exhaustion, not necessarily AP startup latency.
- Pico SDK `cyw43_arch_enable_ap_mode()` blocks 1–3 seconds; this is documented hardware behavior, not a bug.

### Firmware Architecture Insights
- The firmware work is centered in `firmware\`.
- The hardware target is the Pimoroni Plasma 2350W using RP2350A and the RM2 wireless module.
- WS2812 LED count must stay configurable with a default of 160.
- Code should stay organized, easy to follow, self-documenting, and simple to extend.
- The firmware workspace now builds from `firmware\CMakeLists.txt` with SDK defaults resolved in `firmware\cmake\pico_sdk_import.cmake`.
- The initial module seams are `src\platform\`, `src\led\`, `src\connectivity\`, `src\storage\`, and a thin `src\app.c` composition root.
- LED count is centralized through `firmware\config\octolamp_config.h.in` and generated into `octolamp\config.h`.
- `firmware\README.md` documents the structure and build flow for the Plasma 2350W target.
- The default chase now lives entirely in `firmware\src\led\led_strip.c` as a four-head, full-strip rainbow chase that advances several LEDs per frame so motion still reads at the default 75 ms timing.
- Normal runtime keeps the onboard status LED off; `firmware\src\app.c` reserves it for the explicit fault blink path.
- The key behavior surfaces for this work are `firmware\src\app.c`, `firmware\src\led\led_strip.c`, `firmware\src\platform\board.c`, and `firmware\README.md`.
- Shared animation selection now runs through `firmware\include\octolamp\animation_mode.h`, so app, LED rendering, and connectivity share one explicit enum surface.
- `firmware\src\led\led_strip.c` now exposes a generic animation renderer plus a solid `rainbow fade` mode, while keeping chase and fade pixel generation inside the LED module.
- `firmware\src\connectivity\connectivity.c` now owns captive-portal animation selection state and defaults cleanly back to `OCTOLAMP_DEFAULT_ANIMATION_MODE` until setup writes a choice.
- `firmware\CMakeLists.txt`, `firmware\config\octolamp_config.h.in`, and `firmware\README.md` now centralize the default startup animation as an obvious firmware configuration surface.
- Firmware validation succeeded with configure + build through the Visual Studio-bundled CMake against `firmware\build`.
- `firmware\src\storage\storage.c` provides explicit flash persistence using a single 4KB sector at the end of the 4MB flash.
- Storage module persists Wi-Fi credentials (SSID/password) and animation mode across restarts and power cycles.
- Connectivity state machine supports `STATION_CONNECTING`, `STATION_CONNECTED`, and `CAPTIVE_PORTAL` states with explicit fallback.
- Startup behavior: storage init → default animation render → try saved Wi-Fi → fallback to portal if connection fails.
- The `octolamp_connectivity_poll()` function must be called in the main loop to monitor station connection health.
- Flash handoff uses `C:\ws\octolamp\firmware\build\octolamp_firmware.uf2` as the reviewed artifact path.
- On this hardware, the BOOTSEL mass-storage mount may present on `D:\` with a volume label like `RP2350`; `INFO_UF2.TXT` and `INDEX.HTM` are the reliable BOOTSEL markers.
- After a successful UF2 copy, the BOOTSEL drive can disappear immediately as the board resets into firmware; treat that disappearance as expected success when the copy itself completed.
- The latest captive-portal fix handoff succeeded by copying `firmware\build\octolamp_firmware.uf2` to BOOTSEL drive `D:\`; immediate drive disappearance matched the expected post-flash reset behavior.

## Cross-Team Context (2026-04-12)

**Cycle:** Animation Portal Feature  
**Parallel work by other agents:**
- **Calico Jack** completed the RM2 captive portal AP with animation mode selection form, wired to the connectivity interface created here, with runtime-only selection and explicit startup fallback behavior.
- **Mary Read** completed default runtime review (APPROVE) and set a review gate for upcoming rainbow fade and portal mode work, requiring explicit animation ownership, startup fallback documentation, and persistence promise coverage.
- **Bartholomew Roberts** successfully flashed the reviewed firmware build to the RP2040 board in BOOTSEL mode.

**Team decisions merged into decisions.md:**
- **Explicit animation mode seam:** The shared enum (`octolamp_animation_mode_t`) is now the only cross-module representation for LED modes.
- **Captive portal runtime-only:** Portal selections are transient; startup behavior is explicit with fallback to compiled `OCTOLAMP_DEFAULT_ANIMATION_MODE`.
- **Default runtime approved:** Build artifact `firmware\build\octolamp_firmware.uf2` passed full review.
- **Rainbow fade + portal review gate:** Future work must prove animation ownership, startup fallback, and persistence promise.

## 2026-04-13: Crash-Hardening Pass for AP Failure

**Context:** Hardware reproduction revealed "AP visible → phone associates → LEDs stop → portal never loads → AP disappears until reset" failure. Root cause analysis identified HTTP accept-time OOM panic as strongest crash vector.

**Assigned Task:** Crash-hardening pass for likely association-time panic/wedge path.

**Work Completed:**
1. **Fixed Static HTTP Connection Pool** — Moved `octolamp_http_connection_state_t` allocation from heap-based per-connection to fixed static pool in `firmware\src\connectivity\connectivity.c` with explicit backlog limit (`OCTOLAMP_CONNECTIVITY_HTTP_CONNECTION_LIMIT = 2`).
2. **Lightweight Callback Path** — Removed multi-kilobyte state clears and `printf` diagnostics from TCP callbacks (`accept`, `recv`, `error`). Replaced with lightweight counters reported from `octolamp_connectivity_poll()` main-loop reporting.
3. **Response Streaming** — Ensured HTTP response chunking respects lwIP send-buffer limits. Updated response generation to queue in manageable pieces and call `tcp_output()` after each flush.

**Decisions Generated:**
- **2026-04-13:** Harden captive-portal HTTP accept path against association-time OOM panic (merged to decisions.md)
- **2026-04-13:** Keep captive-portal lwIP callbacks lightweight (merged to decisions.md)

**Findings:**
- Pico SDK default malloc panic behavior can turn heap exhaustion during captive-portal probes into board-wide panic.
- lwIP threadsafe_background mode runs callbacks in low-priority IRQ context; heavy work (calloc, printf, HTML assembly) in callbacks can starve main loop.
- Fixed static pool gives deterministic backpressure and removes accept-time allocation risk.

**Status:** COMPLETE. Crash-hardened firmware staged and ready for hardware retest with instrumentation.

**Cross-team context:**
- Bartholomew Roberts confirmed USB-serial debugging is ready (no CMake overrides needed).
- Calico Jack added comprehensive debug logging for AP/DHCP/DNS/HTTP startup visibility.
- Mary Read issued repeated AP failure review gate requiring stage-specific hardware evidence before approving further patches.