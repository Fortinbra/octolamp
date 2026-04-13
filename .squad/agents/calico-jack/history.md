# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## 2026-04-13: Deep Captive Portal Failure Investigation

**Status:** Root cause analysis complete. Multiple critical defects identified.

**Key Finding:** The tcp_output() fix applied on April 12 is correct and present in code. However, four independent defects remain that cause or compound the failure:

1. **CRITICAL: Flash write unguarded against lwIP callbacks** (connectivity.c:486 → storage.c:176–177)
   - `octolamp_connectivity_process_pending_requests()` calls `octolamp_storage_save_wifi_credentials()` from main loop
   - Flash erase/program blocks interrupts for 100+ ms
   - lwIP callbacks (UDP/TCP) can fire during flash ops, corrupting state
   - Symptom: "AP disappears until reset" matches RM2 losing state during flash erase

2. **HIGH: AP startup blocks main loop** (connectivity.c:1742–1790)
   - `octolamp_connectivity_start_access_point()` synchronously initializes AP, DHCP, DNS, HTTP (200+ ms total)
   - Main loop stalls during portal fallback
   - LED animation stops (symptom: "LEDs stop animating")
   - Phone timeout fires before HTTP response arrives

3. **MEDIUM: DNS buffer overflow risk** (dnsserver.c:17–19, line 83)
   - 300-byte fixed buffer with no length check on query name
   - Phones with long domain suffix lists could overflow
   - Rare but plausible

4. **MEDIUM: Callback→Flash race condition** (connectivity.c:387–449, 486)
   - Animation mode / WiFi credential queuing uses atomic interrupt disabling
   - Flash write processing in main loop has no lwIP context guards
   - Latent race waiting to trigger

**Verdict:** Safe fix CANNOT be confidently narrowed without instrumentation. Defects #1 and #4 are architectural; fixing either requires redesign. Defects #2 and #3 may mask root cause if fixed first.

**Next Steps:**
- Add printf()-based instrumentation (timestamps around AP init, flash ops, callback fires)
- Hardware reproduction with instrumentation to identify primary culprit
- Redesign: defer flash writes to safe point in main loop; consider async AP startup
- Parallel: validate tcp_output() is reached, audit all cyw43_arch_lwip_begin/end usage

**Report:** Full analysis at `.squad/investigations/captive-portal-failure-root-cause-analysis.md`

## Learnings

- Connectivity work is tied to the Plasma 2350W board and its RM2 wireless module.
- Wireless concerns should stay separate from WS2812 driving logic.
- The codebase should stay self-documenting and easy to extend as features grow.
- Captive-portal mode selection now lives in `firmware\src\connectivity\connectivity.c`, with runtime rendering still flowing through `firmware\src\app.c` and `firmware\src\led\led_strip.c`.
- Supported portal choices should come from the shared animation-mode registry in `firmware\src\animation\animation_mode.c`, not from duplicated portal-only strings.
- This pass keeps portal selection runtime-only: reboot or reset returns the lamp to `OCTOLAMP_DEFAULT_ANIMATION_MODE` until a valid portal selection is applied again.
- `firmware\boards\octolamp_plasma2350w.h` now carries the explicit Plasma 2350W / RP2350A board assumptions needed to enable Pico SDK CYW43 support for the portal build.
- Captive-portal presentation now lives entirely in `firmware\src\connectivity\connectivity.c` as lightweight inline HTML/CSS with no JavaScript dependency and a larger response buffer sized for the richer markup.
- The shared animation registry in `firmware\include\octolamp\animation_mode.h` / `firmware\src\animation\animation_mode.c` now carries user-facing mode descriptions, so the portal can render mobile-friendly mode cards without hard-coding stale HTML lists.
- `firmware\README.md` now documents the registry-backed portal cards instead of spelling out a static mode list.
- Wi-Fi form parsing in `firmware\src\connectivity\connectivity.c` must distinguish an omitted `password` field from `password=`; an explicit empty password is the open-network path and must not silently reuse a saved WPA2 key.
- The captive-portal password copy and `firmware\README.md` both need to say that leaving the password empty clears any previously saved password for that SSID, because the portal is the user-facing truth for reconfiguring remembered networks.
- Captive-portal HTTP responses in `firmware\src\connectivity\connectivity.c` need chunked `tcp_write()` pumping plus `tcp_output()`; one-shot multi-kilobyte writes can strand the portal page in lwIP buffers and make phone captive-portal probes time out.
- `firmware\src\connectivity\dnsserver.c` uses a fixed 300-byte packet buffer, so any inline answer assembly must prove the reply still fits before writing the 16-byte A-record tail.
- **2026-04-12 (Calico Jack)**: Captive portal hardware failure root cause identified: `octolamp_connectivity_write_response()` (connectivity.c:1158-1173) queues HTTP response data via `tcp_write()` but does not flush it to the wire via `tcp_output()`. When a phone associates with the portal AP, the captive-portal checker times out waiting for the response, causing the phone to drop the association before the queued data is transmitted. The fix is a single `tcp_output(pcb)` call after successful writes in that function to force immediate transmission and keep the association alive long enough for the portal to load.
- **2026-04-12 (Calico Jack)**: Re-opening the repeated AP failure showed the current tree already has the `tcp_output()` flush. The remaining highest-confidence risk is architectural: with `pico_cyw43_arch_lwip_threadsafe_background` linked in `firmware\CMakeLists.txt`, raw lwIP callbacks run in low-priority IRQ context, but `firmware\src\connectivity\connectivity.c` still does large `calloc`/`free`, `printf`, request parsing, and multi-kilobyte HTML assembly directly in HTTP callback flow. DHCP/DNS serialization in `firmware\src\connectivity\dhcpserver.c` and `firmware\src\connectivity\dnsserver.c` is still close to upstream Pico examples, so the next move should be instrumentation or redesign of the callback path rather than another packet-format guess.
- **2026-04-13 (Calico Jack)**: Debug logging now includes app-loop heartbeats (`firmware\src\app.c`), connectivity state transitions and AP startup timing (`firmware\src\connectivity\connectivity.c`), DHCP discover/lease logs (`firmware\src\connectivity\dhcpserver.c`), DNS query logs (`firmware\src\connectivity\dnsserver.c`), and HTTP accept/GET traces to confirm association and portal flow over USB serial.
- **2026-04-12 (Calico Jack)**: In `firmware\src\connectivity\connectivity.c`, the HTTP `recv` callback must not free a request `pbuf` and then return `ERR_BUF`/other non-`ERR_OK` status from a graceful close path. After `tcp_recved()` and `pbuf_free()`, the callback must either return `ERR_OK` or `ERR_ABRT`; otherwise lwIP may retain or re-free the same `pbuf`, matching the observed `pbuf_free: p->ref > 0` panic on captive-portal GET `/`.
- **2026-04-13 (Calico Jack)**: Portal-configured LED count now uses an explicit split between the firmware build maximum (`OCTOLAMP_LED_COUNT`) and the active runtime length stored in flash. `firmware\src\storage\storage.c` persists a validated 1..max LED count, `firmware\src\app.c` restores it before the first frame, `firmware\src\connectivity\connectivity.c` exposes the WebConfig control and queues updates out of callback context, and `firmware\src\led\led_strip.c` keeps the unused pixel tail zeroed while still clocking the full build-sized buffer.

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

---

## 2026-04-12: Captive Portal Hardware Failure Investigation

**Work cycle:** Captive Portal Failure Root Cause
**Status:** Root cause identified; Mary Read independent review completed; ready for hardware retest

**Your finding (Calico Jack):**
- **Root cause:** `octolamp_connectivity_write_response()` (firmware/src/connectivity/connectivity.c:1158-1173) calls `tcp_write()` but never calls `tcp_output()`, leaving portal response queued in lwIP's buffer.
- **Failure mode:** Phone's captive-portal checker times out (~5-10s) waiting for HTTP response. Phone drops association. LED animation stops. AP disappears until reset.
- **Fix:** Add `tcp_output(pcb)` after successful `tcp_write()` calls to force immediate transmission and keep association alive long enough for portal to load.
- **Confidence:** High. Classic signature for HTTP timeout on captive-portal checkers.

**Mary Read's independent review (parallel investigation):**
- Confirmed most likely root cause is your finding (#1 in her ranking) or DHCP/DNS defects combined with AP startup blocking main loop.
- Identified five plausible secondary factors with lower confidence: DHCPS_BASE_IP undefined, DNS buffer overflow risk, HTTP memory exhaustion on parallel probes, AP enable blocks main loop, poll timeout too long.
- Recommends hardware retest with your fix applied; if portal still fails, investigate her findings #2-#5 in priority order.
- No assumption of race condition, interrupt, or corruption until code-level issues confirmed or ruled out.

**Decision merged:**
- "Captive portal HTTP transmission requires explicit flush to wire" (Calico Jack)
- "Captive portal defect investigation findings" (Mary Read review; summarized, not archived)

**Next steps for team:**
1. Apply Calico Jack's `tcp_output()` fix to connectivity.c:1173
2. Verify DHCPS_BASE_IP macro definition (Mary Read finding #1)
3. Hardware retest with fixed firmware
4. If portal loads: roll back Mary Read findings as non-blocking; mark issue resolved
5. If portal still fails: prioritize Mary Read findings #2-#4 for sequential investigation

## 2026-04-13: Deep Captive Portal Failure Investigation

**Context:** Repeated AP failure on hardware. tcp_output() fix already applied in code. Investigating why failure symptom persists.

**Assigned Task:** Add lightweight USB-visible diagnostics for startup/AP association/DHCP/DNS/HTTP.

**Work Completed:**
1. **Deep Root Cause Analysis** — Full code-level investigation of connectivity, DHCP, DNS, storage, app loop, and flash operations. Identified four independent critical/high-priority defects that independently or in combination cause the failure.
2. **Debug Instrumentation** — Added comprehensive USB serial logging across app/connectivity/DHCP/DNS/HTTP with per-phase timestamps, state transitions, and frame counts for correlation with hardware behavior.
3. **Investigation Report** — Full findings documented in `.squad/investigations/captive-portal-failure-root-cause-analysis.md`.

**Key Findings (Four Defects Identified):**

1. **CRITICAL: Flash write unguarded against lwIP callbacks** (95% confidence)
   - `octolamp_connectivity_process_pending_requests()` (main loop) calls `flash_range_erase/program` without lwIP context guards
   - lwIP callbacks (TCP/UDP) can fire during flash ops (~100ms blocking), corrupting state
   - Symptom matches: AP drops because RM2 loses state sync during flash erase

2. **HIGH: AP startup blocks main loop** (85% confidence)
   - `octolamp_connectivity_start_access_point()` synchronously initializes AP/DHCP/DNS/HTTP (~200+ ms total)
   - Main loop stalls, LED animation stops, phone timeout fires before HTTP response
   - Symptom matches: portal never loads, AP disappears

3. **MEDIUM: DNS buffer overflow** (60% confidence)
   - Fixed 300-byte packet buffer in `dnsserver.c` with no query name length check
   - Phones with long domain suffix lists could overflow
   - Rare but plausible during association

4. **MEDIUM: Callback→flash race condition** (55% confidence)
   - Animation mode/WiFi credential queuing uses atomic interrupt disabling
   - Flash processing in main loop has no lwIP context guards
   - Latent race waiting to trigger during concurrent portal probe + credential save

**Decisions Generated:**
- **2026-04-13:** Captive Portal Failure Investigation — Multiple Critical Defects Identified (merged to decisions.md)
- **Mary Read:** Repeated AP failure review gate — requires stage-specific hardware evidence before approving further patches (merged to decisions.md)

**Why Safe Fix Cannot Be Confidently Narrowed:**
- Multiple plausible causes overlap in symptom space (stalled AP, frozen LEDs, portal unreachable)
- Fixing one defect in isolation may mask another (e.g., fixing AP latency won't solve flash corruption)
- RM2 hardware behavior is unmeasured (AP init latency, flash erase blocking duration)
- Interaction cascade is unclear without runtime instrumentation

**Recommended Next Steps (for team):**
1. **Non-intrusive instrumentation** (printf timestamps) around AP init, flash ops, HTTP callbacks
2. **Hardware reproduction** with instrumentation to identify primary culprit
3. **Targeted fix** based on evidence (not speculative packet-format guesses)
4. **Parallel code review:** Verify tcp_output() is reached, audit cyw43_arch_lwip_begin/end call sites

**Status:** COMPLETE. Instrumented firmware staged and ready for hardware retest. Investigation report provides explicit confidence levels and code locations for each defect.

**Cross-team context:**
- Bartholomew Roberts confirmed USB serial ready.
- Blackbeard implemented crash-hardening for HTTP accept path and lightweight callbacks.
- Mary Read issued review gate requiring hardware evidence before approval.
- Full parallel work spans investigation, hardening, instrumentation, and review coordination.
- **2026-04-12 (Calico Jack)**: The follow-on captive-portal defect after the panic was an HTTP completion bug in `firmware\src\connectivity\connectivity.c`: the server could leave a multi-chunk response in flight and still let the poll timeout tear the socket down before the browser had the full body. The fix was to keep active responses alive in `octolamp_connectivity_http_server_poll()` until `sent_length` reaches `Content-Length`, while still retrying queued-but-unsent chunks and emitting a size_t-safe `Content-Length` header.
