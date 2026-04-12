---
name: "pico-firmware-layout"
description: "How this repo structures Pico SDK firmware work for Octolamp"
domain: "firmware-architecture"
confidence: "high"
source: "earned"
---

## Context

Use this pattern when adding or reviewing code in `firmware\` for the Plasma 2350W / RP2350A target. The goal is to keep board setup, LED transport, and future wireless work separated by obvious seams.

## Patterns

### Centralize build-time configuration

Keep project-wide firmware settings in `firmware\CMakeLists.txt` and generate `octolamp\config.h` from `firmware\config\octolamp_config.h.in`. The LED count defaults to 160 and should stay configurable through `-DOCTOLAMP_LED_COUNT=...`.

### Keep module seams explicit

Use `src\platform\` for board-specific initialization, `src\led\` for WS2812 transport and framebuffer logic, `src\connectivity\` for network-facing work, and keep `src\app.c` as the composition root. New features should plug into one of those seams rather than introducing cross-cutting helpers.

### Default SDK paths to C:\ws

Resolve Pico SDK support files through `firmware\cmake\pico_sdk_import.cmake`, which defaults `PICO_SDK_PATH`, `PICO_EXTRAS_PATH`, and `PICO_EXAMPLES_PATH` to `C:\ws` but still allows overrides.

## Examples

- `firmware\CMakeLists.txt`
- `firmware\config\octolamp_config.h.in`
- `firmware\src\platform\board.c`
- `firmware\src\led\led_strip.c`
- `firmware\src\connectivity\connectivity.c`

## Anti-Patterns

- Hiding board configuration across multiple source files.
- Mixing LED transport logic with future connectivity logic.
- Hard-coding strip length in source instead of the generated config header.
