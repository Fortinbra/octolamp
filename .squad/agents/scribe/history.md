# Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

## Core Context

The squad is cast from Famous Pirates and is centered on firmware work inside `firmware\`.

### Scribe Role

- Silent. Never speaks to the user. Works in the background.
- Owns `.squad/log/`, `.squad/decisions.md`, `.squad/decisions/inbox/`, cross-agent context propagation.

## Recent Updates

📌 **2026-04-14T17:00:00Z:** Logged LED gamma-correction implementation completion. Anne Bonny's centralized Adafruit-style `gamma8` lookup (256-entry table in `firmware\src\led\led_strip.c` lines 27-44) applied after brightness scaling and before WS2812 packing. Mary Read's full-gate acceptance audit passed all seven criteria (table correctness, placement, boundary safety, animation linearity preservation, documentation). Merged three decision inbox entries into decisions.md: Anne Bonny's architecture decision (output-time gamma to keep animations linear), Mary Read's gate criteria (seven acceptance rules with reviewer blocks), and Mary Read's verdict (APPROVED with byte-by-byte Adafruit match verification). Feature complete; firmware rebuild committed. Inbox files renamed to MERGED status.

📌 **2026-04-14T16:45:00Z:** Logged LED gamma-correction implementation request. Anne Bonny will implement lookup-table method following Adafruit guidance; Mary Read will define reviewer gate covering table correctness, application coverage, and real-hardware validation. External reference: Adafruit's established gamma-correction approach. No decision inbox entries to merge yet (awaiting Anne Bonny and Mary Read decisions). Session kickoff complete.

📌 **2026-04-14T00:00:00Z:** Logged larger-strip LED ceiling implementation request and merged two decision inbox entries. Anne Bonny's decision document splits LED count into build ceiling (`OCTOLAMP_LED_COUNT`) and startup default (`OCTOLAMP_DEFAULT_LED_COUNT`), enabling 300-LED ceiling with 160-pixel default without code change. Mary Read's comprehensive reviewer gate covers bounds validation, persistence (including downgrade safety), application timing, grow/shrink behavior, and regression protection. Both decisions integrated into decisions.md. Inbox entries renamed to MERGED status. Feature architecture is approved and ready for implementation phase.

📌 **2026-04-13T06:00:00Z:** Logged LED-count WebConfig feature request and merged six decision inbox entries. Created comprehensive session log documenting feature scope (1–512+ LED count range, 295 as immediate target, persistent storage, validation bounds, regression protection). Merged Calico Jack's architectural decision (build-max plus runtime active-length pattern), Mary Read's review gate (five acceptance criteria with reviewer block rules), and five supporting decisions from Anne Bonny, Blackbeard, and Bartholomeow Roberts covering the captive-portal regression investigation, HTTP response completion analysis, and portal rendering compatibility. All inbox entries renamed to MERGED status. Feature is ready for implementation phase with explicit acceptance criteria defined.

📌 **2026-04-13T05:45:00Z:** Logged LED-count WebConfig feature kickoff. Calico Jack assigned to build web UI configuration surface and HTTP backend integration. Mary Read assigned to define reviewer gate and acceptance criteria. No inbox entries merged (all prior decisions already resolved). Feature is ready to begin implementation.

📌 **2026-04-13T04:30:00Z:** Logged new browser-side clue from Fortinbra: Chrome shows ERR_EMPTY_RESPONSE on the phone, and repeated GET / requests in serial logs were manual refreshes, not automatic retries. This is a stronger symptom of HTTP response-completion fault. Updated identity/now.md to reflect HTTP response-delivery focus and refined regression scope to firmware\src\connectivity\connectivity.c. No decision inbox entries to merge. Anne Bonny's revision and Blackbeard's review proceed under Mary Read's gate.

📌 **2026-04-13T03:15:00Z:** Logged regression clue from Fortinbra: captive portal worked before Wi-Fi setup feature was added. This narrows the search space to integration issues rather than fundamental protocol failures. Bartholomeow Roberts is running history diff to isolate the likely regression in commits; Anne Bonny and Blackbeard continue response-path investigation per Mary Read's gate policy. Merged one ready inbox decision: Blackbeard's comprehensive portal compatibility analysis (FAULT #1 buffer overflow, FAULT #2 send saturation, FAULT #3 premature close) with ranked severity and acceptance criteria for Anne Bonny's next revision. Decision provides specification for both author and reviewer. Decisions.md expanded with two new entries: regression clue and compatibility analysis.

📌 **2026-04-13T02:35:00Z:**Logged continuing hardware stability—board remains stable, HTTP GET / continues to arrive, captive portal still not visible after prior response-completion work. Anne Bonny now assumes authorship of next HTTP response revision per Mary Read gate policy (different author required). Blackbeard is reviewing the compatibility fault. Merged two ready inbox decisions into decisions.md: Calico Jack's HTTP response-completion requirement (poll callback, retry writes, Content-Length tracking) and Mary Read's portal-visibility acceptance story (visible hardware render, stable repeats, response-completion evidence, real-phone proof, lifecycle clarity). Both decisions provide specification for Anne Bonny's revision and Blackbeard's review.

📌 **2026-04-13T01:15:00Z:** Logged major hardware progress: USB serial works, panic is fixed, board stays alive through repeated DHCP/DNS/HTTP traffic. The remaining blocker is captive-portal visibility—the server accepts GET requests but the phone never displays the portal page. Calico Jack is fixing the HTTP response/portal visibility path in `firmware\src\connectivity\connectivity.c`. Mary Read is defining the reviewer gate. Merged two ready inbox decisions into decisions.md: Calico Jack's pbuf ownership fix (normalize recv teardown) and Mary Read's HTTP pbuf panic review gate with explicit acceptance criteria for future revisions.

📌 **2026-04-13T01:00:00Z:** Logged hardware trace proving captive portal reaches DHCP, DNS, and HTTP accept/GET before panicking with 'pbuf_free: p->ref > 0'. Calico Jack is fixing the HTTP pbuf ownership path. Mary Read is defining the reviewer gate for the revision. Added new decision to decisions.md documenting the major connectivity stride and in-flight work. Merged three ready inbox entries (bartholomeow-restore-usb-stdio.md, bartholomeow-usb-serial.md, blackbeard-usb-serial.md) into decisions.md as consolidated USB serial and SDK/build validation strategy.

📌 **2026-04-13T00:45:00Z:** Logged TinyUSB repair and firmware rebuild. Bartholomeow Roberts initialized `C:\ws\pico-sdk\lib\tinyusb` with full library content, added configure-time guard in `firmware\CMakeLists.txt` to enforce USB stdio availability, reconfigured and rebuilt `firmware\build` with `-DOCTOLAMP_ENABLE_USB_STDIO=ON`. New `firmware\build\octolamp_firmware.uf2` verified with pico_stdio_usb and TinyUSB symbols present. Merged three critical decisions from inbox into decisions.md: SDK/build validation strategy, three-condition USB CDC gate, and configure-time guard for unavailable USB stdio. Firmware ready for hardware retest with known data-capable USB cable.

📌 **2026-04-12T22:24:16Z:** Logged USB serial enumeration investigation kickoff. Blackbeard auditing firmware USB bring-up in `firmware\src\connectivity\`. Bartholomew Roberts tracing board/platform USB enumeration in RP2350A setup and Pico SDK integration. Problem: LEDs run but Windows does not enumerate serial device. No decision inbox entries to merge.

📌 **2026-04-13T00:00:00Z:** Completed debug-prep batch orchestration logging, session summary, decision merge (5 new critical decisions added to decisions.md), and agent history updates. Three agents (Bartholomew Roberts, Blackbeard, Calico Jack) completed crash-hardening and instrumentation work. Firmware ready for hardware retest. Decisions merged from inbox and staging prepared for git commit.

📌 **2026-04-13T00:30:00Z:** Merged USB serial enumeration investigation findings. Blackbeard & Bartholomew Roberts completed root-cause analysis: missing TinyUSB initialization in `C:\ws\pico-sdk\lib\tinyusb` prevents `pico_stdio_usb` linkage despite source defaults and correct startup sequencing. New decision added to decisions.md. No further inbox entries. Decisions.md now ~25KB (monitor for archival). Orchestration logs prepared for both agents covering USB-serial investigation and debug-prep phases.

📌 **2026-04-12T04:27:54Z:** Logged Blackbeard captive-portal TCP flush fix flash. UF2 with `tcp_output()` call successfully flashed to RP2350A BOOTSEL drive D:\. Device reset to running firmware. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T04:10:56Z:** Logged Blackbeard flash handoff. UF2 successfully flashed to RP2350A board in BOOTSEL mode. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T01:36:18Z:** Merged Bartholomew Roberts firmware gitignore decision into decisions.md. Updated Bartholomew Roberts history with platform context and decisions log. Committed orchestration state.

📌 Team cast finalized on 2026-04-12 for Pico SDK firmware work.

📌 **2026-04-13T05:45:00Z:** Logged LED-count WebConfig feature kickoff. Calico Jack assigned to build web UI configuration surface and HTTP backend integration. Mary Read assigned to define reviewer gate and acceptance criteria. No inbox entries merged (all prior decisions already resolved). Feature is ready to begin implementation.

📌 **2026-04-13T04:30:00Z:** Logged new browser-side clue from Fortinbra: Chrome shows ERR_EMPTY_RESPONSE on the phone, and repeated GET / requests in serial logs were manual refreshes, not automatic retries. This is a stronger symptom of HTTP response-completion fault. Updated identity/now.md to reflect HTTP response-delivery focus and refined regression scope to firmware\src\connectivity\connectivity.c. No decision inbox entries to merge. Anne Bonny's revision and Blackbeard's review proceed under Mary Read's gate.

📌 **2026-04-13T03:15:00Z:** Logged regression clue from Fortinbra: captive portal worked before Wi-Fi setup feature was added. This narrows the search space to integration issues rather than fundamental protocol failures. Bartholomeow Roberts is running history diff to isolate the likely regression in commits; Anne Bonny and Blackbeard continue response-path investigation per Mary Read's gate policy. Merged one ready inbox decision: Blackbeard's comprehensive portal compatibility analysis (FAULT #1 buffer overflow, FAULT #2 send saturation, FAULT #3 premature close) with ranked severity and acceptance criteria for Anne Bonny's next revision. Decision provides specification for both author and reviewer. Decisions.md expanded with two new entries: regression clue and compatibility analysis.

📌 **2026-04-13T02:35:00Z:**Logged continuing hardware stability—board remains stable, HTTP GET / continues to arrive, captive portal still not visible after prior response-completion work. Anne Bonny now assumes authorship of next HTTP response revision per Mary Read gate policy (different author required). Blackbeard is reviewing the compatibility fault. Merged two ready inbox decisions into decisions.md: Calico Jack's HTTP response-completion requirement (poll callback, retry writes, Content-Length tracking) and Mary Read's portal-visibility acceptance story (visible hardware render, stable repeats, response-completion evidence, real-phone proof, lifecycle clarity). Both decisions provide specification for Anne Bonny's revision and Blackbeard's review.

📌 **2026-04-13T01:15:00Z:** Logged major hardware progress: USB serial works, panic is fixed, board stays alive through repeated DHCP/DNS/HTTP traffic. The remaining blocker is captive-portal visibility—the server accepts GET requests but the phone never displays the portal page. Calico Jack is fixing the HTTP response/portal visibility path in `firmware\src\connectivity\connectivity.c`. Mary Read is defining the reviewer gate. Merged two ready inbox decisions into decisions.md: Calico Jack's pbuf ownership fix (normalize recv teardown) and Mary Read's HTTP pbuf panic review gate with explicit acceptance criteria for future revisions.

📌 **2026-04-13T01:00:00Z:** Logged hardware trace proving captive portal reaches DHCP, DNS, and HTTP accept/GET before panicking with 'pbuf_free: p->ref > 0'. Calico Jack is fixing the HTTP pbuf ownership path. Mary Read is defining the reviewer gate for the revision. Added new decision to decisions.md documenting the major connectivity stride and in-flight work. Merged three ready inbox entries (bartholomeow-restore-usb-stdio.md, bartholomeow-usb-serial.md, blackbeard-usb-serial.md) into decisions.md as consolidated USB serial and SDK/build validation strategy.

📌 **2026-04-13T00:45:00Z:** Logged TinyUSB repair and firmware rebuild. Bartholomeow Roberts initialized `C:\ws\pico-sdk\lib\tinyusb` with full library content, added configure-time guard in `firmware\CMakeLists.txt` to enforce USB stdio availability, reconfigured and rebuilt `firmware\build` with `-DOCTOLAMP_ENABLE_USB_STDIO=ON`. New `firmware\build\octolamp_firmware.uf2` verified with pico_stdio_usb and TinyUSB symbols present. Merged three critical decisions from inbox into decisions.md: SDK/build validation strategy, three-condition USB CDC gate, and configure-time guard for unavailable USB stdio. Firmware ready for hardware retest with known data-capable USB cable.

📌 **2026-04-12T22:24:16Z:** Logged USB serial enumeration investigation kickoff. Blackbeard auditing firmware USB bring-up in `firmware\src\connectivity\`. Bartholomew Roberts tracing board/platform USB enumeration in RP2350A setup and Pico SDK integration. Problem: LEDs run but Windows does not enumerate serial device. No decision inbox entries to merge.

📌 **2026-04-13T00:00:00Z:** Completed debug-prep batch orchestration logging, session summary, decision merge (5 new critical decisions added to decisions.md), and agent history updates. Three agents (Bartholomew Roberts, Blackbeard, Calico Jack) completed crash-hardening and instrumentation work. Firmware ready for hardware retest. Decisions merged from inbox and staging prepared for git commit.

📌 **2026-04-13T00:30:00Z:** Merged USB serial enumeration investigation findings. Blackbeard & Bartholomew Roberts completed root-cause analysis: missing TinyUSB initialization in `C:\ws\pico-sdk\lib\tinyusb` prevents `pico_stdio_usb` linkage despite source defaults and correct startup sequencing. New decision added to decisions.md. No further inbox entries. Decisions.md now ~25KB (monitor for archival). Orchestration logs prepared for both agents covering USB-serial investigation and debug-prep phases.

📌 **2026-04-12T04:27:54Z:** Logged Blackbeard captive-portal TCP flush fix flash. UF2 with `tcp_output()` call successfully flashed to RP2350A BOOTSEL drive D:\. Device reset to running firmware. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T04:10:56Z:** Logged Blackbeard flash handoff. UF2 successfully flashed to RP2350A board in BOOTSEL mode. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T01:36:18Z:** Merged Bartholomew Roberts firmware gitignore decision into decisions.md. Updated Bartholomew Roberts history with platform context and decisions log. Committed orchestration state.

📌 Team cast finalized on 2026-04-12 for Pico SDK firmware work.

## Learnings

- WS2812 LED count must stay configurable with a default of 160.
- The firmware should stay organized, easy to follow, self-documenting, and simple to extend.

