---
name: "bootsel-flash-handoff"
description: "Safely flash a reviewed UF2 to a handed-off RP2040/RP2350 board in BOOTSEL mode on Windows."
domain: "operations"
confidence: "high"
source: "earned"
---

## Context
Use this when a user physically hands over a board that is already in BOOTSEL mode and wants a reviewed UF2 flashed without changing production source. It is especially useful on Windows, where the BOOTSEL mount letter is stable enough to inspect directly but the volume label may vary by board or boot ROM presentation.

## Patterns
- Verify the reviewed UF2 artifact exists before touching the mounted drive.
- Identify the BOOTSEL mount from marker files such as `INFO_UF2.TXT` and `INDEX.HTM`; do not rely on a single expected volume label.
- If the drive both exists and looks like BOOTSEL, copy the UF2 to the root of that drive with overwrite enabled.
- After copy, allow a short pause and then re-check the drive letter.
- Treat post-copy disappearance of the BOOTSEL drive as expected success when the copy itself completed, because the board often reboots out of bootloader mode immediately.
- Report the outcome in human terms: artifact flashed, drive not present, or drive present but not recognizable as BOOTSEL.

## Examples
- Reviewed artifact: `C:\ws\octolamp\firmware\build\octolamp_firmware.uf2`
- Observed BOOTSEL markers on `D:\`: `INFO_UF2.TXT`, `INDEX.HTM`
- Expected success behavior: UF2 copy succeeds, then `D:\` disappears as the board resets into the new firmware.

## Anti-Patterns
- Assuming `RPI-RP2` is the only valid BOOTSEL volume label.
- Treating drive disappearance after a successful copy as a failure.
- Flashing a board from an unverified or ambiguous artifact path.
