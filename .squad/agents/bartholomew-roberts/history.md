# Bartholomew Roberts
## Platform Dev

### Project Context

- **Owner:** Fortinbra
- **Project:** octolamp
- **Stack:** C/C++, Raspberry Pi Pico SDK, CMake, RP2350A, Pimoroni Plasma 2350W, Raspberry Pi RM2 wireless, WS2812 LEDs
- **Description:** GitHub tribute lamp firmware in `firmware\` driving WS2812 RGB LEDs on the Plasma 2350W
- **Created:** 2026-04-12

### Learnings

- The active firmware target is the Pimoroni Plasma 2350W on RP2350A.
- The RM2 wireless module is part of the board context and should be treated as a first-class platform concern.
- Build and board wiring belong in `firmware\` and should stay easy to follow.
- LED count defaults should be centralized, not scattered.
- Root `.gitignore` now carries repo-local tool ignores for `.copilot\` and selected `.vscode\*.json` files without masking shareable editor config wholesale.
- Firmware build hygiene should stay explicit at the repo root: ignore `firmware\build\` plus CMake/Ninja byproducts and binary outputs, but keep `firmware\` source, docs, and checked-in configuration visible to Git.
- Key paths for platform build hygiene are `.gitignore`, `firmware\README.md`, and generated artifacts under `firmware\build\`.
- `firmware\cmake\pico_sdk_import.cmake` now seeds `PICO_TOOLCHAIN_PATH` from standard Windows Arm GNU Toolchain install roots when the variable is unset, so fresh firmware configure runs do not depend on PATH luck.
- Pico SDK firmware builds still need a native host compiler environment for `pioasm` and `picotool`; on this machine the validated path was a Visual Studio Developer shell with CMake and Ninja.
- Successful board artifacts land at `firmware\build\octolamp_firmware.uf2`, `.elf`, `.bin`, and `.hex`.

### Work Completed

- **2026-04-12T01:44:15Z:** Toolchain auto-detection implemented. Windows Arm GNU Toolchain path seeds `PICO_TOOLCHAIN_PATH` when unset, ensuring configure/build success without PATH preconditions. Firmware binary produced and ready for flash.

### Decisions Made

- **2026-04-12:** Firmware gitignore hygiene stays explicit and narrow (merged from inbox)
- **2026-04-12:** Auto-detect standard Windows Arm GNU toolchain installs for firmware builds (merged from inbox)
