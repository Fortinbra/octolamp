---
name: "persisted-animation-review-gate"
description: "Review persisted animation selection by checking startup ownership, flash fallback paths, and truthful user-facing source labels."
domain: "testing"
confidence: "high"
source: "earned"
---

## Context
Use this when firmware grows from runtime-only animation selection into persisted selection across reboot or power loss.

## Patterns
- Trace the full seam across `app`, `connectivity`, `storage`, and README; persistence is not approved from one save function alone.
- Check who owns the first visible frame after boot. If startup renders a compiled default before persisted state loads, the review must either accept that explicitly or block the feature.
- Treat missing, invalid, or stale stored animation values as first-class fallback cases.
- Require user-facing copy to distinguish firmware default, fresh portal apply, and persisted-on-boot state whenever those paths differ.
- Verify that animation persistence does not regress other persisted storage fields sharing the same flash page.

## Examples
- `firmware\src\app.c`: startup currently renders `OCTOLAMP_DEFAULT_ANIMATION_MODE` before connectivity initialization.
- `firmware\src\connectivity\connectivity.c`: `octolamp_connectivity_load_persisted_animation_mode()` reloads flash-backed mode state during startup, and `octolamp_connectivity_set_animation_mode_selection()` persists new selections.
- `firmware\src\storage\storage.c`: animation mode shares a flash page and flags byte with Wi-Fi credentials, so regression review must cover both.
- `firmware\README.md`: persistence claims are only acceptable when they match the boot-time visual behavior and fallback semantics.

## Anti-Patterns
- Assuming `save_animation_mode()` means reboot persistence is already proven.
- Ignoring a boot-time flash of the compiled default when the feature promise sounds like "comes back in the saved mode."
- Reusing `portal selection` wording after the mode was actually restored from flash on boot.
- Reviewing only the happy path and skipping corrupt or unsupported stored enum values.
