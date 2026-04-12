# Squad Decisions

## Active Decisions

### 2026-04-12: Firmware gitignore hygiene stays explicit and narrow
**By:** Bartholomew Roberts
**What:** Keep repository ignore rules explicit and narrow: ignore local Copilot and per-user VS Code state, and ignore firmware CMake/Ninja build outputs and produced binaries under `firmware\`, while leaving source, docs, and committed project configuration trackable.
**Why:** This keeps board bring-up and toolchain setup boring for the next person. Generated firmware artifacts stop polluting status during local builds, but the ignore rules are still scoped tightly enough that future shared configuration in `firmware\` or `.vscode\` can be committed deliberately.

### 2026-04-12: Default LED animation stays in the LED module
**By:** Anne Bonny
**What:** The default firmware animation now renders a full-chain rainbow chase through `octolamp_led_strip_render_rainbow_chase`, while `src\app.c` only advances the phase and timing.
**Why:** This keeps the path from configuration to pixels easy to follow and leaves a clear seam for adding more animations without growing `app.c` into another hardware bucket.

### 2026-04-12: Firmware work is centered in `firmware\`
**By:** Fortinbra (via Squad)
**What:** New implementation work is centered on a Pico SDK firmware project inside `firmware\`, targeting the Pimoroni Plasma 2350W with the RP2350A and Raspberry Pi RM2 wireless module.
**Why:** The project needs a consistent hardware and folder baseline so all future work lands in the same place and uses the same device assumptions.

### 2026-04-12: Firmware should stay clear and easy to extend
**By:** Fortinbra (via Squad)
**What:** Firmware code should be organized, easy to follow, self-documenting, and simple to extend.
**Why:** This is hardware-facing code that will grow over time, so clarity and extension safety are more valuable than clever abstractions.

### 2026-04-12: WS2812 LED count is configurable with a default of 160
**By:** Fortinbra (via Squad)
**What:** The number of WS2812 RGB LEDs must remain configurable, with 160 as the default value.
**Why:** Physical builds can vary, but the firmware and tests need a stable default expectation.

### 2026-04-12: Firmware module seams keep hardware concerns distinct
**By:** Blackbeard (after Fortinbra authorization)
**What:** Initial Pico SDK firmware split into `platform`, `led`, `connectivity`, and thin `app` composition root, with LED count centralized in generated config header.
**Why:** Keeps the Plasma 2350W board setup obvious, leaves clean seam for future RM2 wireless work, avoids coupling LED transport to connectivity decisions too early.

### 2026-04-12: Auto-detect standard Windows Arm GNU toolchain installs for firmware builds
**By:** Bartholomew Roberts
**What:** When `PICO_TOOLCHAIN_PATH` is unset, `firmware\cmake\pico_sdk_import.cmake` searches standard Windows Arm GNU Toolchain install roots and seeds the path before handing off to the Pico SDK.
**Why:** Firmware README advertises straightforward `cmake -S firmware -B firmware\build -G Ninja` path. With toolchain installed but not on PATH, configure would fail even though compiler is present. This keeps firmware bring-up explicit inside `firmware\`, reduces shell-specific surprises for Windows builders, and leaves manual overrides available.

## Governance

- All meaningful changes require team consensus
- Document architectural decisions here
- Keep history focused on work, decisions focused on direction
