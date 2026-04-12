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

📌 **2026-04-13T00:00:00Z:** Completed debug-prep batch orchestration logging, session summary, decision merge (5 new critical decisions added to decisions.md), and agent history updates. Three agents (Bartholomew Roberts, Blackbeard, Calico Jack) completed crash-hardening and instrumentation work. Firmware ready for hardware retest. Decisions merged from inbox and staging prepared for git commit.

📌 **2026-04-12T04:27:54Z:** Logged Blackbeard captive-portal TCP flush fix flash. UF2 with `tcp_output()` call successfully flashed to RP2350A BOOTSEL drive D:\. Device reset to running firmware. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T04:10:56Z:** Logged Blackbeard flash handoff. UF2 successfully flashed to RP2350A board in BOOTSEL mode. No decision inbox to merge. Decisions.md remains at ~12KB (under archive threshold).

📌 **2026-04-12T01:36:18Z:** Merged Bartholomew Roberts firmware gitignore decision into decisions.md. Updated Bartholomew Roberts history with platform context and decisions log. Committed orchestration state.

📌 Team cast finalized on 2026-04-12 for Pico SDK firmware work.

## Learnings

- WS2812 LED count must stay configurable with a default of 160.
- The firmware should stay organized, easy to follow, self-documenting, and simple to extend.
