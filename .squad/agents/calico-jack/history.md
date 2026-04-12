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
- Captive-portal presentation now lives entirely in `firmware\src\connectivity\connectivity.c` as lightweight inline HTML/CSS with no JavaScript dependency and a larger response buffer sized for the richer markup.
- The shared animation registry in `firmware\include\octolamp\animation_mode.h` / `firmware\src\animation\animation_mode.c` now carries user-facing mode descriptions, so the portal can render mobile-friendly mode cards without hard-coding stale HTML lists.
- `firmware\README.md` now documents the registry-backed portal cards instead of spelling out a static mode list.
- Wi-Fi form parsing in `firmware\src\connectivity\connectivity.c` must distinguish an omitted `password` field from `password=`; an explicit empty password is the open-network path and must not silently reuse a saved WPA2 key.
- The captive-portal password copy and `firmware\README.md` both need to say that leaving the password empty clears any previously saved password for that SSID, because the portal is the user-facing truth for reconfiguring remembered networks.
- Captive-portal HTTP responses in `firmware\src\connectivity\connectivity.c` need chunked `tcp_write()` pumping plus `tcp_output()`; one-shot multi-kilobyte writes can strand the portal page in lwIP buffers and make phone captive-portal probes time out.
- `firmware\src\connectivity\dnsserver.c` uses a fixed 300-byte packet buffer, so any inline answer assembly must prove the reply still fits before writing the 16-byte A-record tail.
- **2026-04-12 (Calico Jack)**: Captive portal hardware failure root cause identified: `octolamp_connectivity_write_response()` (connectivity.c:1158-1173) queues HTTP response data via `tcp_write()` but does not flush it to the wire via `tcp_output()`. When a phone associates with the portal AP, the captive-portal checker times out waiting for the response, causing the phone to drop the association before the queued data is transmitted. The fix is a single `tcp_output(pcb)` call after successful writes in that function to force immediate transmission and keep the association alive long enough for the portal to load.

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

