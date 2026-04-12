---
name: "led-animation-surface"
description: "Keep LED animation generation inside the LED module while the app owns timing."
domain: "firmware"
confidence: "high"
source: "earned"
---

## Context
Use this when firmware needs a default LED behavior that should stay readable from the app loop down to the pixel buffer.

## Patterns
- Put animation frame generation in the LED module, close to the framebuffer it writes.
- Keep `app.c` focused on startup, timing, and phase progression.
- Expose a small rendering function so new animations can be added without threading pixel math through the composition root.
- For chase-style defaults, generate the rainbow color and then apply an explicit brightness mask with dark gaps so the motion reads as a chase on hardware.
- On long strips with coarse frame timing, express chase speed as LEDs-per-frame inside the LED renderer and distribute multiple heads across the full strip so motion stays obvious without changing the app loop contract.
- For richer non-chase effects, keep renderers stateless by deriving palette shifts, pulses, and sparkle timing from shared `(phase, index)` helpers instead of hidden mode-specific runtime state.

## Examples
- `firmware\src\led\led_strip.c` exposes `octolamp_led_strip_render_rainbow_chase(size_t phase)`.
- `firmware\src\app.c` advances `animation_phase` and calls `octolamp_led_strip_show()`.
- `firmware\src\led\led_strip.c` uses a small chase-period helper plus per-pixel intensity scaling to keep the visual effect obvious without bloating `app.c`.
- `firmware\src\led\led_strip.c` can derive equally spaced chase heads from `octolamp_led_strip_length()` and move them by a fixed LED step each frame when the default 75 ms cadence would otherwise read as sluggish.
- `firmware\src\led\led_strip.c` can also build aurora, pulse, or twinkle variants from tiny helpers like palette blending, triangle-wave brightness, and deterministic hash offsets while preserving the same `render(mode, phase)` seam.

## Anti-Patterns
- Building animation-specific pixel math directly into `app.c`.
- Hiding default animation behavior behind unrelated utility layers.
- Calling a full-strip hue shift a "chase" when the hardware result never creates visible leading edges or gaps.
- Slowing the whole product down by tweaking global frame timing when the real problem is that the chase does not travel far enough per frame to read on the physical strip.
