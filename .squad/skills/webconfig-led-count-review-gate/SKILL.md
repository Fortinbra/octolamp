---
name: "webconfig-led-count-review-gate"
description: "Review WebConfig LED-count changes by checking bounds, flash migration, timing, and portal/Wi-Fi regressions."
domain: "testing"
confidence: "high"
source: "earned"
---

## Context
Use this when Octolamp moves LED-count selection from compile-time CMake configuration into a user-facing WebConfig or captive-portal flow.

## Patterns
- Treat LED count as a cross-module seam, not a form field. Review `connectivity`, `storage`, `led`, `app`, generated config, and README together.
- Require one canonical bounds definition. Reject zero, overflow, and above-maximum values explicitly; do not inherit the current `OCTOLAMP_LED_COUNT` CMake loophole where the error text says "positive integer" but the regex allows `0`.
- Separate the build-time strip ceiling from the shipped startup default active length when product needs to support denser strips without rebuilding for every install. The portal and storage range should follow the ceiling; the no-selection startup path should follow the explicit default.
- Verify storage migration preserves the already-working Wi-Fi credentials and saved animation mode that share the flash page.
- Force the implementation to say when a new count applies: immediately, after re-init, next boot, or some other explicit point. Hidden timing is a blocker.
- Check both shrink and grow behavior. Shrinking must stop writes above the new count; growing must define the first visible state of newly active pixels.
- Treat captive portal and local-Wi-Fi regressions as first-class acceptance items. A working count form is not enough if the phone can no longer open the portal or the lamp no longer rejoins local Wi-Fi after reboot.
- Require queued-versus-active wording to be truthful. If the HTTP response is sent before the main loop applies a pending LED-count save, the result page must say "queued" rather than implying the new count is already active.

## Examples
- `firmware\CMakeLists.txt` and `firmware\config\octolamp_config.h.in`: keep the CMake-controlled build ceiling explicit and add a separate generated default active count when the portal needs to go above the shipped default.
- `firmware\src\led\led_strip.c`: `s_pixels[OCTOLAMP_LED_COUNT_MAX]` and full-buffer writes still use the ceiling, while `octolamp_led_strip_length()` carries the active runtime length and `octolamp_led_strip_set_length()` clears the tail for both shrink and grow transitions.
- `firmware\src\storage\storage.c`: the flash layout already persists Wi-Fi credentials and animation mode, so adding LED count must not silently corrupt those fields.
- `firmware\src\app.c`: startup prints the configured LED count and seeds the first frame before connectivity finishes; once count is user-configurable, boot-time truth and first visible frame must stay explicit.
- `firmware\src\connectivity\connectivity.c`: portal/result pages already explain Wi-Fi and animation behavior, so the LED-count feature must be equally honest about validation, persistence, and timing.

## Anti-Patterns
- Adding `<input name="led_count">` to the portal and calling the feature done.
- Accepting `0`, negative text, or out-of-range values because parsing stops early or an integer cast wraps.
- Writing a new flash field without proving old Wi-Fi credentials and saved animation mode survive.
- Claiming "applies immediately" without proving the render loop, trailing pixels, and HTTP serving stay stable.
- Writing a queued LED-count response as if the new count is already active; reviewers need the page text to distinguish `queued` from `now active` unless code proves they are the same moment.
- Claiming persistence without reboot and cold-boot evidence.
- Approving the feature while the now-working captive portal or local-Wi-Fi flow regresses.
