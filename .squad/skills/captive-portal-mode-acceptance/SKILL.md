---
name: "captive-portal-mode-acceptance"
description: "Review embedded captive-portal animation selection so defaults, persistence, and failure paths are explicit."
domain: "testing"
confidence: "high"
source: "earned"
---

## Context
Use this when firmware adds a user-facing configuration flow that selects runtime animation modes over Wi-Fi or a captive portal. It applies especially when the current runtime has a single hard-coded animation path and connectivity is being introduced behind a stub seam.

## Patterns
- Define the pre-portal default: what animation runs before networking is ready or before the user makes a choice.
- Match boot-path claims to init order: if connectivity starts before LED initialization, do not claim the default animation is already rendering during Wi-Fi bring-up unless the code actually renders it.
- If the product promise says the default animation is visible during bring-up, render the first default frame before calling connectivity startup and resume the animation loop from the next phase.
- Require a single source of truth for the active animation mode so `app`, `connectivity`, and LED rendering do not disagree.
- Generate the portal's selectable mode list from the shared animation-mode registry so the UI cannot drift from what the firmware can actually render.
- Test invalid, missing, stale, and unapplied selections explicitly; every one needs a deterministic fallback.
- Make persistence semantics testable: either selection survives reboot or it does not, but the implementation and UX must say which.
- Verify the portal lists only supported modes and reflects the current active mode without implying a change that was not successfully applied.

## Examples
- `firmware\src\app.c`: today the app loop directly renders one animation, so any selectable mode feature must make that ownership change explicit.
- `firmware\src\app.c` plus `firmware\README.md`: if README says the compiled default keeps rendering before Wi-Fi is ready, the app startup order must show LED initialization and rendering happening during that window instead of only after connectivity setup returns.
- `firmware\src\app.c` plus `firmware\src\connectivity\connectivity.c`: a startup log claiming the default is active during captive-portal bring-up is only trustworthy after `octolamp_led_strip_render_animation(..., 0u)` and `octolamp_led_strip_show()` happen before `octolamp_connectivity_init()`.
- `firmware\src\connectivity\connectivity.c` and `firmware\include\octolamp\connectivity.h`: connectivity currently exposes only a disabled stub, so reviewers should expect startup and failure behavior to be newly defined rather than inherited.
- `firmware\src\led\led_strip.c` and `firmware\include\octolamp\led_strip.h`: each user-visible mode should have a clear rendering seam and acceptance checks tied to visible output.

## Anti-Patterns
- Treating the portal UI as proof that selection works end to end.
- Documenting a comforting startup story that the boot sequence does not actually implement.
- Letting reboot behavior depend on incidental static initialization or RAM leftovers.
- Accepting an enum or query parameter addition without checking unsupported values and fallback behavior.
- Mixing mode persistence, Wi-Fi join state, and rendering logic so future debugging requires tracing three modules at once.
