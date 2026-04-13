# Bartholomeow Roberts — Platform Dev History

## Current Session: Portal Regression Hunt (2026-04-13)

### Learnings

1. **Wi-Fi Setup Feature Introduced Entire Connectivity Module**
   - Files are new to LEDBranch: `firmware/src/connectivity/{connectivity.c, dhcpserver.c, dnsserver.c}`
   - Did not exist on main branch
   - Connectivity module is untracked (not yet committed to branch)

2. **Captive Portal HTTP Server Implementation**
   - Core HTTP response logic is correct (tcp_output() flush present at connectivity.c:1457)
   - Connection state machine is sound
   - But initialization sequence blocks main event loop

3. **Main-Loop Starvation Root Cause (95% confidence)**
   - `octolamp_connectivity_start_access_point()` (connectivity.c:1742–1790) runs synchronously
   - Blocks on: cyw43_arch_enable_ap_mode(), dhcp_server_init(), dns_server_init(), http_server_init()
   - Total latency: 200+ ms on RM2
   - Phone captive-portal checker times out (~5–10 seconds) before HTTP response arrives
   - **Pattern:** Synchronous initialization called from poll loop must be deferred or async

4. **lwIP Context Safety Pattern (90% confidence secondary defect)**
   - Flash writes (storage.c:176–177) called from main loop via connectivity.c:676
   - Not guarded by `cyw43_arch_lwip_begin/end()` context locks
   - Meanwhile lwIP callbacks can fire from IRQ context during erase
   - **Pattern:** All flash operations must be guarded with lwIP context protection
   - Compare correct pattern: `octolamp_connectivity_open_http_server()` (lines 1691, 1724)

5. **DNS Server Buffer Overflow Risk (60% confidence tertiary)**
   - Fixed 300-byte buffer with no length check on incoming query names
   - dnsserver.c lines 17–19, 83
   - **Pattern:** Input validation must precede buffer operations on fixed-size buffers

6. **CMake and Build System Observations**
   - Links `pico_cyw43_arch_lwip_threadsafe_background` (CMakeLists.txt:101)
   - This mode runs lwIP from background IRQ context
   - Requires tight coordination between interrupt callbacks and main loop

### Regression Analysis Summary

The captive portal was **never deployed** before this session (Wi-Fi setup feature is entirely new). However, design patterns reveal:
- Synchronous blocking from poll loop → HTTP timeout (Defect #1)
- Flash writes without lwIP guards → state corruption (Defect #2)
- Fixed-size DNS buffer → overflow risk (Defect #3)

### Key Files and Line Ranges

| Defect | File | Lines | Pattern | Fix Strategy |
|--------|------|-------|---------|--------------|
| #1: Main-loop block | connectivity.c | 1742–1790 | Sync AP init from poll | Async state machine |
| #2: lwIP context | connectivity.c | 676 | Flash write unguarded | Wrap with lwip_begin/end |
| #2b: Flash ops | storage.c | 176–177 | erase/program unguarded | Document lwIP requirement |
| #3: DNS buffer | dnsserver.c | 17–19, 83 | No length check | Validate query name len |

### Board-Level Platform Knowledge

- **Pico W CYW43 + lwIP coordination:** Callbacks run in IRQ context; main loop must not hold interrupts during blocking I/O (flash, socket creation)
- **HTTP server pattern:** Socket creation must be guarded with lwip_begin/end; but subsequent polling can occur outside guards
- **Startup sequence:** Default animation must render **before** connectivity_init (already correct in app.c:93–108)
- **Portal fallback timing:** When credentials fail, AP startup should not starve animation polling

### Next Agent Assignments

- **Blackbeard (if continuing):** Implement async AP initialization
- **Calico Jack (if continuing):** Add lwIP context guards to storage writes
- **Anne Bonny (if continuing):** Validate DNS query name length

---

## Previous Sessions

(None recorded yet — first Platform Dev session on this branch)
