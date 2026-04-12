---
name: "firmware-mode-selection-surface"
description: "Share firmware mode selection through explicit enums while keeping rendering and connectivity separate."
domain: "firmware"
confidence: "high"
source: "earned"
---

## Context
Use this when multiple firmware modules need to agree on a runtime mode, but only one module should render pixels and another should own user-facing configuration flow.

## Patterns
- Put the shared mode enum and labels in a small dedicated header/source pair.
- Keep `app.c` as the composition root that resolves the active mode, applies fallback defaults, and advances time.
- Keep LED modules responsible for rendering a mode once selected, preferably behind a single dispatch function plus mode-specific renderers.
- Let connectivity own user-driven selection state with explicit getters/setters so portal handlers can plug in later without smuggling strings into the app loop.
- Centralize the firmware default mode in generated config so boot behavior stays obvious when no user choice exists yet.

## Examples
- `firmware\include\octolamp\animation_mode.h` defines `octolamp_animation_mode_t` for both LED and connectivity code.
- `firmware\src\app.c` resolves `OCTOLAMP_DEFAULT_ANIMATION_MODE` unless connectivity reports a portal selection.
- `firmware\src\connectivity\connectivity.c` exposes `octolamp_connectivity_set_animation_mode_selection(...)` for future captive-portal handlers.
- `firmware\src\led\led_strip.c` switches on the shared enum and delegates to per-mode renderers.

## Anti-Patterns
- Letting portal code call LED rendering functions directly.
- Passing animation names around as strings between connectivity, app, and LED modules.
- Hiding the startup default in connectivity internals instead of generated firmware configuration.
- Growing `app.c` into the place where pixel math or portal form parsing happens.
