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

## Examples
- `firmware\src\led\led_strip.c` exposes `octolamp_led_strip_render_rainbow_chase(size_t phase)`.
- `firmware\src\app.c` advances `animation_phase` and calls `octolamp_led_strip_show()`.

## Anti-Patterns
- Building animation-specific pixel math directly into `app.c`.
- Hiding default animation behavior behind unrelated utility layers.
