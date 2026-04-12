# Squad Team

> Firmware-first squad for the Octolamp GitHub tribute build.

## Coordinator

| Name | Role | Notes |
|------|------|-------|
| Squad | Coordinator | Routes work, enforces handoffs and reviewer gates. |

## Members

| Name | Role | Charter | Status |
|------|------|---------|--------|
| Blackbeard | Lead | `.squad/agents/blackbeard/charter.md` | ✅ Active |
| Anne Bonny | Firmware Dev | `.squad/agents/anne-bonny/charter.md` | ✅ Active |
| Bartholomew Roberts | Platform Dev | `.squad/agents/bartholomew-roberts/charter.md` | ✅ Active |
| Calico Jack | Connectivity Dev | `.squad/agents/calico-jack/charter.md` | ✅ Active |
| Mary Read | Tester | `.squad/agents/mary-read/charter.md` | ✅ Active |
| Scribe | Session Logger | `.squad/agents/scribe/charter.md` | 📋 Silent |
| Ralph | Work Monitor | — | 🔄 Monitor |

## Coding Agent

<!-- copilot-auto-assign: false -->

| Name | Role | Charter | Status |
|------|------|---------|--------|
| @copilot | Coding Agent | — | 🤖 Coding Agent |

### Capabilities

**🟢 Good fit — auto-route when enabled:**
- Small firmware bug fixes with clear reproduction steps
- CMake, include, and build hygiene changes with clear acceptance criteria
- Test scaffolding, validation helpers, and config cleanup
- Documentation fixes and README updates tied to a specific task
- Small isolated features that follow an agreed firmware pattern

**🟡 Needs review — route to @copilot but flag for squad member PR review:**
- Medium firmware features with written acceptance criteria
- Refactors in established Pico SDK modules
- Network or LED configuration work with clear test expectations

**🔴 Not suitable — route to squad member instead:**
- Firmware architecture and module boundaries
- Timing-critical LED driver design
- Wireless stack design and hardware integration trade-offs
- Security-sensitive or credential-handling changes
- Ambiguous requirements that need hardware or product judgment

## Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12
- **Default LEDs:** 160
- **Design goals:** organized, easy to follow, self-documenting, simple to extend
