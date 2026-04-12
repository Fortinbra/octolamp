---
name: "led-runtime-acceptance"
description: "Review default LED firmware behavior against visible animation and onboard LED runtime expectations."
domain: "testing"
confidence: "high"
source: "earned"
---

## Context
Use this when firmware exposes a named default LED effect and a board status LED, especially when user feedback says the visual result does not match the intended behavior.

## Patterns
- Test the named animation on the shipped defaults, not just by reading the function name.
- Treat a visible chase as an explicit acceptance criterion: motion should be obvious along the strip at default LED count and frame delay.
- Keep the onboard/status LED off during normal runtime unless there is a stated product requirement for heartbeat behavior.
- Reserve the onboard/status LED for explicit diagnostic or fault paths so runtime visuals stay attributable to the strip itself.
- When animation choice is persisted, state the full contract in code-facing and user-facing surfaces: when the mode is written, whether it survives reboot/power loss, and whether boot shows the compiled default before restoring the saved mode.

## Examples
- `firmware\src\led\led_strip.c`: a phase-shifted full-strip rainbow can look static enough to fail a "chase" expectation even though it animates numerically.
- `firmware\src\app.c` and `firmware\src\platform\board.c`: initializing the onboard LED off is not sufficient if the main loop turns it back into a heartbeat.

## Anti-Patterns
- Assuming any hue shift qualifies as a chase effect.
- Hiding normal-runtime heartbeat behavior in the app loop when the user expects the onboard LED to stay dark.
- Documenting an effect name in `README.md` without checking that hardware behavior matches human expectations.
