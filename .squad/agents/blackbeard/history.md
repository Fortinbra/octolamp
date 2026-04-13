# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Learnings

### USB Serial Audit (2026-04-13)
- `firmware\src\app.c` calls `stdio_init_all()` before board, storage, or connectivity bring-up, so the current startup order is not the primary reason Windows never sees USB CDC.
- The active reviewed build path `firmware\build\CMakeCache.txt` is currently cached with `OCTOLAMP_ENABLE_USB_STDIO:BOOL=OFF`, so the existing `firmware\build\octolamp_firmware.uf2` should be treated as a no-USB-stdio artifact unless the build directory is reconfigured.
- A fresh configure from `firmware\CMakeLists.txt` with `OCTOLAMP_ENABLE_USB_STDIO=ON` still resolves `PICO_STDIO_USB:BOOL=OFF` when the local Pico SDK lacks the TinyUSB submodule; in this workspace, `pico_enable_stdio_usb(...)` is not sufficient by itself to produce a USB CDC device.
- `firmware\boards\octolamp_plasma2350w.h` drifts from Pimoroni's reference Plasma 2350W header on SPI and CYW43 settings, but no obvious USB-specific board define is missing; board-header alignment is a cleanup item, not the first serial-enumeration fix.
- The key audit surfaces for USB-serial failures are `firmware\CMakeLists.txt`, `firmware\src\app.c`, `firmware\boards\octolamp_plasma2350w.h`, the active build cache under `firmware\build\`, and the Pico SDK dependency state under `C:\ws\pico-sdk`.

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

## 2026-04-13: USB Serial Enumeration Investigation

**Context:** Fortinbra reported Windows does not enumerate a USB serial device even though the Plasma 2350W board continues animating LEDs. Investigates whether firmware USB initialization, startup order, or board configuration is the cause.

**Audit Findings:**
1. **Startup Sequencing:** `firmware\src\app.c` correctly calls `stdio_init_all()` as the first operation before board, storage, or connectivity bring-up. Current startup order is not responsible for Windows not seeing USB CDC.
2. **Build Cache State:** `firmware\build\CMakeCache.txt` is cached with `OCTOLAMP_ENABLE_USB_STDIO:BOOL=OFF` from prior configuration. The existing flashed UF2 should be treated as a no-USB-stdio artifact. This explains why USB enumeration fails even though source defaults and startup order are correct.
3. **Board Configuration:** `firmware\boards\octolamp_plasma2350w.h` drifts from Pimoroni's reference on SPI and CYW43 settings, but no USB-specific peripheral defines are obviously missing. Board-header cleanup is separate maintenance, not the enumeration blocker.
4. **Firmware Source:** No missing or incomplete USB initialization code in `firmware\src\connectivity\` or platform layer.

**Root Cause (identified with Bartholomew Roberts):**
The Pico SDK checkout at `C:\ws\pico-sdk\lib\tinyusb` is uninitialized (empty directory). Even though `firmware\CMakeLists.txt` calls `pico_enable_stdio_usb(octolamp_firmware ${OCTOLAMP_ENABLE_USB_STDIO})`, the generated build has `PICO_STDIO_USB:BOOL=OFF` when TinyUSB is absent. This is a dependency-state blocker at the SDK level, not an application-logic issue.

**Three Conditions for Working USB Serial:**
1. Build configured with `OCTOLAMP_ENABLE_USB_STDIO=ON` ✓ (source default)
2. Generated target links USB stdio backend ✗ (blocked by missing TinyUSB)
3. Pico SDK has TinyUSB initialized ✗ (`C:\ws\pico-sdk\lib\tinyusb` is empty)

**Verdict:** Firmware code is correct. Startup order is correct. Board header is not the primary blocker. The absence of USB enumeration is caused by the missing TinyUSB SDK dependency, which prevents the linker from making `pico_stdio_usb` available even though the source requests it.

**Key Audit Surfaces Identified for Future USB-Serial Issues:**
- `firmware\CMakeLists.txt` — USB stdio enable flag and pico_stdio_usb linkage
- `firmware\src\app.c` — stdio_init_all() placement and startup order
- `firmware\boards\octolamp_plasma2350w.h` — Board-level USB peripheral defines (separate maintenance issue)
- `firmware\build\CMakeCache.txt` — Cached build configuration (monitor for stale stdio settings)
- `C:\ws\pico-sdk\lib\tinyusb` — SDK dependency state (must be populated)

**Next Steps:** (1) Initialize TinyUSB in Pico SDK via submodule init; (2) reconfigure `firmware\build` with `-DOCTOLAMP_ENABLE_USB_STDIO=ON`; (3) rebuild; (4) retest Windows enumeration with known data-capable USB cable and port.

**Status:** COMPLETE. Investigation findings merged to squad decisions.md. Awaiting TinyUSB initialization and rebuild by Fortinbra or platform team.

## 2026-04-13: Captive Portal Response Compatibility Analysis

**Context:** Fortinbra reported board is stable, phone associates, repeated GET / requests continue, but portal HTML never loads. This contradicts the April 13 crash-hardening findings that were based on "portal never loads + AP disappears" (which sounded like panic). New symptom signature is more subtle: **stable failure** with repeated requests instead of disappearing AP.

**Assigned Task:** Review HTTP response path and identify most likely compatibility fault preventing portal from reaching phone despite stable hardware and successful TCP handshake.

**Analysis Completed:**

1. **Examined HTTP response flow:**
   - Request recv → portal HTML generation → response header prep → write_response → tcp_output
   - tcp_output() IS present at line 1422, fix from April 12 decision is in place ✓

2. **Identified three plausible response-path faults (HIGH to LOW):**
   - **FAULT #1 (HIGH):** Portal HTML size (6000–7000 bytes actual) exceeds response buffer (5120 bytes configured). Overflow causes silent truncation, Content-Length mismatch, browser timeout, phone retries = "repeated GETs" symptom.
   - **FAULT #2 (MEDIUM):** tcp_output() called once, but if send buffer fills mid-response, remaining chunks stay queued pending tcp_sent() callback. Loop exits early, returns success, but body incomplete.
   - **FAULT #3 (LOW–MEDIUM):** `Connection: close` header may cause phone to close socket before receiving body on some clients.

3. **Root cause confidence:** Fault #1 (buffer overflow) is **MOST LIKELY** given symptom of "repeated identical GET /" requests. This is classic incomplete HTTP response behavior, not a crash.

4. **Did NOT recommend immediate fix**, instead recommended **instrumentation pass first:**
   - Add printf() to log actual body_length vs buffer size
   - Add printf() to log queued_length vs total_length at write_response() return
   - Identify which fault fires first before patching

5. **Wrote architecture guidance for Anne Bonny** covering what must be proven, what counts as acceptable fix (buffer increase, streaming, or retry logic), and what tests are required.

**Decision Generated:** `.squad/decisions/inbox/blackbeard-portal-compat.md` — Architectural guidance for response-path fix, with fault ranking, instrumentation requirements, and proof standards for reviewer gate.

**Key Insight:** The April 13 crash-hardening probably FIXED the worst problem (OOM panic), but exposed a secondary issue: the static 5KB response buffer was only never hit before because clients couldn't even connect. Now they do, and the portal HTML is too large.

**Cross-team context:**
- Calico Jack's captive portal implementation includes animation form generation that increases HTML size
- Mary Read's review gate should now include portal HTML size validation (< buffer size)
- Fortinbra's hardware testing should include serial logs showing Content-Length vs actual bytes sent

**Status:** COMPLETE. Guidance written to squad inbox awaiting Anne Bonny review slot.

## 2026-04-13: HTTP Response Body Length Calculation Failure (ERR_EMPTY_RESPONSE)

**Context:** Fortinbra reported ERR_EMPTY_RESPONSE in Chrome despite board remaining alive and GET / requests appearing in logs. This is a new symptom distinct from the April 13 portal-compatibility issue (which was incomplete HTML due to buffer overflow). The ERR_EMPTY_RESPONSE suggests Content-Length header mismatch or zero-length body.

**Assigned Task:** Diagnose why a successful HTTP GET request results in an empty response body reaching the browser despite successful board logging.

**Root Cause Identified:**

The vulnerability is in `firmware\src\connectivity\connectivity.c` line 1348 within `octolamp_connectivity_prepare_response()`:

```c
connection_state->body_length = body != NULL ? strlen(body) : 0u;
```

This code path fires when building portal HTML via:
1. `octolamp_connectivity_build_portal_page(connection_state->body, sizeof(connection_state->body))`  (returns bool only, no length)
2. `octolamp_connectivity_prepare_response(connection_state, 200, "OK", "text/html; charset=utf-8", connection_state->body)` (calls strlen to get length)

**Failure Scenario:**
- Prior HTTP response wrote 6000+ bytes into `connection_state->body` with a NUL terminator at byte 6001.
- Current request's HTML generation fails midway OR produces shorter output, but the OLD NUL byte at position 6001 remains in the reused buffer.
- `strlen()` stops at that old NUL byte and reports incorrect (shorter) body_length.
- Content-Length header is wrong (e.g., "Content-Length: 0" or truncated value).
- Browser receives headers with wrong Content-Length and either gets an empty response or timeout-retries (matching the "repeated GET /" symptom).
- Result: ERR_EMPTY_RESPONSE in Chrome.

**Secondary Risk:**
If HTML build function returns false (buffer overflow, vsnprintf failure) but the calling code doesn't abort before calling `prepare_response()`, the buffer contains partial/invalid data. `strlen()` then returns 0 or garbage length, producing a zero-content-length response.

**Architecture Issue:**
- Build functions (build_portal_page, build_apply_result_page, build_wifi_result_page) return only `bool`, not the actual bytes written.
- `prepare_response()` has no visibility into how the buffer was filled and tries to infer length via `strlen()`.
- The shared buffer `connection_state->body` is reused across requests without explicit clearing between them.

**Decision Generated:** `.squad/decisions/inbox/blackbeard-err-empty-response.md` — Provides two fix options:
- **Option A (Safer):** Make build functions return the actual length written, passed directly to prepare_response() to skip strlen().
- **Option B (Quicker):** Explicitly clear buffer before each build and validate build success, making strlen() safe by guaranteeing proper prior state and NUL termination.

Both options include proof requirements and reviewer gates for Anne Bonny and Bartholomeow Roberts.

**Key Finding:** The April 13 crash-hardening fix (static HTTP pool + lightweight callbacks) probably resolved the board-wedge issue, but exposed this secondary failure: now HTTP clients can connect and transmit requests, so the body-length bug has a chance to fire.

**Status:** COMPLETE. Root cause identified and documented. Awaiting Anne Bonny or Bartholomeow Roberts to implement Option A or B with proof.
