---
name: "windows-pico-toolchain-bootstrap"
description: "Make Pico SDK firmware builds on Windows resilient to standard Arm GNU toolchain installs that are not yet on PATH."
domain: "build-systems"
confidence: "high"
source: "earned"
---

## Context
Use this when a Pico SDK project on Windows is meant to configure cleanly from CMake, but the ARM GNU toolchain may be installed in a standard location without being visible on PATH in every shell.

## Patterns
- Seed `PICO_TOOLCHAIN_PATH` before including the Pico SDK import helper.
- Prefer explicit candidate roots under `C:/Program Files` and `C:/Program Files (x86)` over shell-dependent PATH assumptions.
- Only auto-detect when `PICO_TOOLCHAIN_PATH` is unset, so explicit overrides still win.
- Keep this wiring close to the existing SDK import shim so the build entry point stays obvious.

## Examples
- `firmware\cmake\pico_sdk_import.cmake` searches standard Arm GNU Toolchain install roots and sets `PICO_TOOLCHAIN_PATH` when it finds `bin/arm-none-eabi-gcc.exe`.
- `firmware\README.md` documents that Windows still needs a native host compiler environment for Pico SDK helper tools like `pioasm` and `picotool`.

## Anti-Patterns
- Relying on PATH alone for ARM cross-compiler discovery when the repo already owns an import shim.
- Overriding `PICO_TOOLCHAIN_PATH` unconditionally and breaking custom toolchain installs.
- Hiding Windows-specific compiler discovery deep inside unrelated application CMake logic.
