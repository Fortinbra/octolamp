# Bartholomew Roberts
## Platform Dev

### Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

### Learnings

- The active firmware target is the Pimoroni Plasma 2350W on RP2350A.
- The RM2 wireless module is part of the board context and should be treated as a first-class platform concern.
- Build and board wiring belong in `firmware\` and should stay easy to follow.
- LED count defaults should be centralized, not scattered.
- Root `.gitignore` now carries repo-local tool ignores for `.copilot\` and selected `.vscode\*.json` files without masking shareable editor config wholesale.
- Firmware build hygiene should stay explicit at the repo root: ignore `firmware\build\` plus CMake/Ninja byproducts and binary outputs, but keep `firmware\` source, docs, and checked-in configuration visible to Git.
- Key paths for platform build hygiene are `.gitignore`, `firmware\README.md`, and generated artifacts under `firmware\build\`.
- `firmware\cmake\pico_sdk_import.cmake` now seeds `PICO_TOOLCHAIN_PATH` from standard Windows Arm GNU Toolchain install roots when the variable is unset, so fresh firmware configure runs do not depend on PATH luck.
- Pico SDK firmware builds still need a native host compiler environment for `pioasm` and `picotool`; on this machine the validated path was a Visual Studio Developer shell with CMake and Ninja.
- Successful board artifacts land at `firmware\build\octolamp_firmware.uf2`, `.elf`, `.bin`, and `.hex`.
- For hardware-debug builds, `firmware\CMakeLists.txt` now enables USB stdio by default and seeds Pico SDK's `PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS` from `OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS` so boot logs survive USB CDC enumeration.
- The operator-facing notes for USB log capture live in `firmware\README.md` under the build defaults and `## USB serial logging`.
- Firmware builds still require a host-side CMake install; when CMake is missing, the configure/build step cannot run even if the SDK/toolchain are present.
- When CMake is missing from PATH, the Visual Studio 2022 Preview CMake at `C:\Program Files\Microsoft Visual Studio\2022\Preview\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe` can still configure and build the firmware.

#### 2026-04-12: Captive Portal Investigation Findings

**Context:** RM2 AP visible, phone associates, portal never loads, AP disappears after ~5–10s. Root cause analysis of API-context correctness, callback safety, AP-mode setup.

**Key Findings (by confidence):**
1. **PRIMARY (HIGH):** HTTP response flush missing in `tcp_write()` → `tcp_output()` chain.
   - Location: `connectivity.c:1165–1233` (`octolamp_connectivity_write_response`)
   - Without explicit `tcp_output(pcb)` call after `tcp_write()`, lwIP queues the data but doesn't transmit.
   - Phone's captive-portal checker has ~5–10s timeout; if flush is missing, response sits in buffer and timeout fires.
   - **Status:** Already documented in decisions as HIGH confidence fix (Calico Jack decision 2026-04-12).

2. **SECONDARY (MEDIUM):** Unsafe malloc/free in lwIP callback context (IRQ).
   - TCP callbacks (`http_server_accept`, `http_server_recv`, `http_server_err`) call `calloc()` and `free()`.
   - lwIP callbacks run in low-priority IRQ context per SDK docs, not thread-safe for concurrent heap access from main loop.
   - **Mitigation:** Animation/Wi-Fi saves already use queued pending flags + interrupt-safe access. Connection state allocation (one per accept, backlog=1) is low-frequency, low risk.
   - **No immediate fix needed** unless connection pooling is added.

3. **TERTIARY (LOW):** AP-mode setup uses multiple `cyw43_arch_lwip_begin/end` sequences instead of single bracket.
   - Follows correct threadsafe_background usage but adds startup latency (3–4 lock acquisitions).
   - Pico example consolidates AP enable + TCP setup into fewer bracket pairs.
   - **Optimization only**, not root cause of failure.

4. **QUATERNARY (MEDIUM):** HTTP connection state allocation in callback may fail under heap pressure.
   - `calloc(1, ~5920 bytes)` in `http_server_accept` returns `ERR_MEM` silently.
   - Phone sees: "port 80 refuses connection" and gives up after retries.
   - **No immediate fix needed** at single-connection (backlog=1) loads, but could add pre-allocation if parallel connections are supported later.

**API-Context Correctness:**
- Code correctly uses `cyw43_arch_lwip_begin/end` for non-callback lwIP operations (threadsafe_background mode).
- Code correctly brackets storage operations with interrupt disable/restore.
- No fundamental architectural mismatch with Pico SDK patterns detected.

**Pattern Mismatch vs Examples:**
- Pico example (`picow_access_point.c`) does not call `tcp_output()` explicitly because it uses poll mode (no background async task). Octolamp uses threadsafe_background, which requires explicit flush.
- This is a KEY difference: poll mode relies on main loop calling `cyw43_arch_poll()` frequently, which implicitly flushes. Background mode must call `tcp_output()` explicitly to force transmission.

**Instrumentation Needed (if tcp_output fix alone doesn't resolve):**
- Timestamp AP enable → DHCP ready → DNS ready → HTTP server ready (identify blocking phase).
- Log every `tcp_write()` and `tcp_output()` call with payload size.
- Log malloc success/failure in `http_server_accept()`.
- Correlate with phone captive-portal checker debug output (if available).

**File References:**
- `firmware\src\connectivity\connectivity.c` (1925 lines, ~5 critical functions for HTTP + AP setup)
- `firmware\src\connectivity\dhcpserver.c` (328 lines, correct allocation pattern, no issues found)
- `firmware\src\connectivity\dnsserver.c` (203 lines, correct pattern, no issues found)
- `firmware\CMakeLists.txt` (links `pico_cyw43_arch_lwip_threadsafe_background`)

**Decision:** Refer investigation summary to `.squad/decisions/inbox/bartholomew-roberts-captive-portal-investigation.md` for full details and safe fix recommendations.
- The captive-portal HTTP path in `firmware\src\connectivity\connectivity.c` allocates an `octolamp_http_connection_state_t` per accepted TCP client; with the current 512-byte request buffer, 256-byte headers buffer, and 5120-byte body buffer, that state is roughly 5.9 KB per connection.
- Pico SDK `pico_malloc` defaults `PICO_MALLOC_PANIC` to 1, so a failed `calloc` in the lwIP callback path panics the board instead of returning a recoverable `NULL`; on captive-portal probes this can look like a reset or hard stall immediately after client association.
- The local Plasma 2350W board header in `firmware\boards\octolamp_plasma2350w.h` has drift from Pimoroni's reference header, including `PICO_DEFAULT_SPI 1` instead of 0 and `CYW43_PIN_WL_DYNAMIC 0` instead of 1, so board-level Wi-Fi bring-up assumptions should be compared against Pimoroni prior art before blaming app logic.

### Work Completed

- **2026-04-12T01:44:15Z:** Toolchain auto-detection implemented. Windows Arm GNU Toolchain path seeds `PICO_TOOLCHAIN_PATH` when unset, ensuring configure/build success without PATH preconditions. Firmware binary produced and ready for flash.

### Decisions Made

- **2026-04-12:** Firmware gitignore hygiene stays explicit and narrow (merged from inbox)
- **2026-04-12:** Auto-detect standard Windows Arm GNU toolchain installs for firmware builds (merged from inbox)

## 2026-04-13: Debug-Prep Batch Work

**Context:** Prepare firmware for hardware retest of captive-portal failure with full USB visibility and crash-hardening.

**Assigned Task:** Confirm/rebuild USB-serial debug firmware with explicit cmake path.

**Findings:**
- USB CDC stdio already enabled by default in Pico SDK firmware when linked with `pico_stdio_usb`.
- No CMake path overrides required; `firmware\cmake\pico_sdk_import.cmake` handles Windows Arm GNU Toolchain auto-detection correctly.
- Firmware build succeeds without additional toolchain configuration.

**Result:** COMPLETE. Firmware ready for instrumentation pass by Calico Jack. USB serial is baseline-working and ready for debug logging.

**Cross-team context:**
- Blackbeard implemented crash-hardening pass: fixed static HTTP connection pool, lightweight callbacks.
- Calico Jack added comprehensive debug logging across app/connectivity/DHCP/DNS/HTTP with USB visibility.
- All work staged and ready for hardware retest.
