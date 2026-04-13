# Firmware

This folder is the Pico SDK firmware workspace for the Octolamp Plasma 2350W / RP2350A target.

## Structure

- `CMakeLists.txt` — central build entry point and configuration surface
- `boards\octolamp_plasma2350w.h` — local Pico SDK board definition for the Plasma 2350W / RP2350A target, including RM2 Wi-Fi wiring assumptions
- `cmake\pico_sdk_import.cmake` — defaults Pico SDK paths to `C:\ws`
- `config\octolamp_config.h.in` — generated firmware configuration, including default LED count and startup animation
- `include\octolamp\` — public module interfaces
- `src\animation\` — shared animation-mode enums and labels used across modules
- `src\platform\` — board-specific hardware setup
- `src\led\` — WS2812 transport and framebuffer logic
- `src\connectivity\` — captive-portal selection seam for future RM2 wireless work
- `src\app.c` — simple composition root that advances the default animation

## Build

The project defaults to:

- `PICO_SDK_PATH=C:\ws\pico-sdk`
- `PICO_EXTRAS_PATH=C:\ws\pico-extras`
- `PICO_EXAMPLES_PATH=C:\ws\pico-examples`
- `PICO_TOOLCHAIN_PATH=<auto-detected on Windows from standard Arm GNU Toolchain installs when not already on PATH>`
- `PICO_BOARD=octolamp_plasma2350w`
- `OCTOLAMP_LED_COUNT=300` (firmware build maximum; the portal can save any active count up to this ceiling)
- `OCTOLAMP_DEFAULT_LED_COUNT=160` (firmware default active strip length before any saved selection is restored)
- `OCTOLAMP_DEFAULT_ANIMATION_MODE=RAINBOW_CHASE`
- `OCTOLAMP_CAPTIVE_PORTAL_SSID=Octolamp Setup`
- `OCTOLAMP_ENABLE_USB_STDIO=ON`
- `OCTOLAMP_USB_STDIO_CONNECT_WAIT_TIMEOUT_MS=5000`
- `OCTOLAMP_ENABLE_UART_STDIO=OFF`
- available animation modes: `RAINBOW_CHASE`, `RAINBOW_FADE`, `AURORA`, `SUNSET_PULSE`, `TWINKLE`

Example configure and build:

```powershell
cmake -S firmware -B firmware\build -G Ninja
cmake --build firmware\build
```

On Windows, the Pico SDK still needs a native host C/C++ toolchain to build helper tools such as `pioasm` and `picotool`. On this workstation, the reliable path was a Visual Studio Developer shell plus the bundled CMake/Ninja tools.

Wireless captive-portal builds also need the Pico SDK wireless dependencies available to the build (`lwIP` and the CYW43 driver content used by the Pico W / RM2 stack). A stock Pico SDK checkout with its wireless content initialized is the expected baseline.

To change the firmware build's maximum supported strip length:

```powershell
cmake -S firmware -B firmware\build -G Ninja -DOCTOLAMP_LED_COUNT=320
```

To change the firmware's default active strip length without reducing the larger portal ceiling:

```powershell
cmake -S firmware -B firmware\build -G Ninja -DOCTOLAMP_DEFAULT_LED_COUNT=200
```

To boot straight into the solid rainbow fade before any portal choice is applied:

```powershell
cmake -S firmware -B firmware\build -G Ninja -DOCTOLAMP_DEFAULT_ANIMATION_MODE=RAINBOW_FADE
```

Any mode in the shared registry can be used as the compiled startup default:

```powershell
cmake -S firmware -B firmware\build -G Ninja -DOCTOLAMP_DEFAULT_ANIMATION_MODE=AURORA
```

To turn USB CDC logging back off for a release-style build:

```powershell
cmake -S firmware -B firmware\build -G Ninja -DOCTOLAMP_ENABLE_USB_STDIO=OFF
```

## Notes

- LED mode selection is shared through `octolamp_animation_mode_t`, so app, LED rendering, and connectivity all speak the same enum surface.
- The generated `octolamp\config.h` header carries the firmware build's maximum LED count, the firmware default active LED count, and the default startup animation.
- The captive portal can persist an active LED count from 1 through `OCTOLAMP_LED_COUNT`; shrinking keeps the inactive tail dark, and growing starts newly active pixels from black before the next rendered frame.
- The LED module now exposes a four-head rainbow chase, a solid rainbow fade, aurora bands, a sunset pulse, and a twinkle pattern, with `src\app.c` resolving the active LED count before startup and the active mode during runtime.
- The animation framebuffer stays in linear RGB; `src\led\led_strip.c` applies the shared Adafruit-style `gamma8` lookup table per channel right before WS2812 output, after the global brightness limit.
- The onboard status LED stays off during normal runtime and remains available for explicit fault signaling.
- USB CDC stdio is enabled by default for the current hardware-debug round, and startup waits up to 5 seconds for a host terminal so early boot logs are less likely to be lost.
- UART stdio remains opt-in so the base project does not assume extra serial wiring.

## USB serial logging

Use this for the next AP / captive-portal test pass:

1. Build and flash the normal firmware UF2.
2. Connect the board's USB data port to the host computer.
3. Open the board's USB serial port in your terminal program before resetting or power-cycling the board.
4. Reset or power-cycle the board, then watch the boot log as the firmware starts, brings up Wi-Fi, and falls back to or serves the setup AP.

The firmware waits up to 5 seconds at boot for the USB CDC host connection when `OCTOLAMP_ENABLE_USB_STDIO=ON`, then continues automatically if no terminal is attached.

## Wi-Fi provisioning and persistence

The firmware uses explicit flash storage (`src\storage\`) to persist Wi-Fi credentials, LED count, and animation mode across restarts and power cycles.

### Startup behavior

1. Storage subsystem initializes and loads any persisted data from flash.
2. LED strip initializes and renders the first frame of the compiled startup animation.
3. LED strip startup restores any saved LED count before the first frame is rendered; otherwise it uses `OCTOLAMP_DEFAULT_LED_COUNT`.
4. Connectivity initialization restores any saved animation mode from flash into runtime state.
5. If saved Wi-Fi credentials exist, the firmware attempts station-mode connection.
6. Station-mode success only counts after both Wi-Fi join and DHCP finish; `0.0.0.0` is never treated as connected.
7. If the station connection succeeds, the lamp operates normally on the local network with a real DHCP-assigned address.
8. If Wi-Fi join fails, DHCP times out, the link drops, or no credentials are saved, the firmware starts or reopens the captive portal.

That means a reboot always begins with the saved active LED count already applied for the first rendered frame. If a different animation was previously saved, runtime switches back to that saved mode once connectivity startup has restored it.

### Captive portal mode

- The RM2 module starts an open access point named `Octolamp Setup`.
- A captive portal at `http://192.168.4.1` allows users to configure Wi-Fi credentials, LED count, and animation mode.
- Wi-Fi credentials, LED count, and animation mode are persisted to flash storage.
- LED count is validated against the firmware build's explicit range of `1..OCTOLAMP_LED_COUNT` before it is accepted.
- Applying an LED count queues the change out of the HTTP callback path, then persists it and applies it on the next main-loop poll immediately after the request finishes; unused pixels stay dark.
- Applying an animation writes the selected shared-registry mode to flash immediately.
- Submitting an empty Wi-Fi password explicitly saves that SSID as an open network; only a missing password field preserves an already-saved password for the same SSID.
- After saving Wi-Fi credentials, the lamp immediately starts a station-mode connection attempt while keeping the setup portal available long enough to surface the result.
- The portal shows explicit Wi-Fi outcomes in human terms: `saved`, `connecting`, `connected at <ip>`, or `failed`.

### Station mode

- When connected to the local network, the lamp uses a DHCP-assigned IP address.
- The local-network status page and the setup portal both show the real assigned address as `connected at <ip>`.
- The main loop polls connection health; if the connection drops, the firmware falls back to captive portal mode.
- LED count changes are persisted immediately and survive reboots; after a reboot, the lamp starts with the saved active length already applied, otherwise it falls back to `OCTOLAMP_DEFAULT_LED_COUNT`.
- Animation mode changes are persisted immediately and survive reboots; after a reboot, the lamp first shows the compiled startup default, then restores the saved mode once startup finishes.

### Fallback behavior

- If station-mode connection fails at any point, including a DHCP timeout after Wi-Fi join, the firmware automatically starts the captive portal.
- The user can re-enter Wi-Fi credentials through the portal to try again.
- The lamp keeps rendering the active (or default) animation throughout all connectivity transitions.

## Storage layout

The storage module uses a single 4KB flash sector at the end of the 4MB flash. The sector contains:

- Magic bytes and format version for validation
- Flags indicating which values have been saved
- Wi-Fi SSID (up to 32 characters) and password (up to 63 characters)
- Active LED count
- Animation mode selection

Flash writes erase the full sector and rewrite the data page. The storage API caches values in RAM after initialization for fast reads.

## Captive portal usage

1. Power the board and wait for the lamp to start its compiled default animation.
2. If no Wi-Fi credentials are saved, or if the saved network is unavailable, the lamp starts the captive portal automatically.
3. Join the open Wi-Fi network named `Octolamp Setup`. It is a local setup network, not an internet uplink.
4. Browse to `http://192.168.4.1` if your device does not open the captive portal automatically.
5. Enter your home Wi-Fi network name (SSID) and password, then tap **Save & Connect**. Leave the password empty only for open Wi-Fi; submitting an empty password clears any previously saved password for that SSID. Credentials are saved to flash immediately.
6. Set **Number of LEDs** to the active strip length you actually wired, from 1 up to the firmware build maximum shown on the page. The default build ships with a 160-LED startup length but a 300-LED portal ceiling, so denser strips such as a 295-pixel run can be configured without rebuilding. Tap **Save LED count**. The lamp applies the new active length after the request completes, writes it to flash, and reuses it after reboot or power loss.
7. Choose one of the supported animation mode cards:
   - `rainbow chase` — bright moving heads with dark gaps
   - `rainbow fade` — full-strip uniform hue fade
   - `aurora` — cool drifting bands with shimmer
   - `sunset pulse` — warm whole-lamp breathing wash
   - `twinkle` — dim background with warm/cool sparkles
8. Tap **Apply animation**. The active animation updates immediately, is written to flash right away, and persists across reboots and power cycles.
9. Watch the Wi-Fi status card: it moves through `saved`, `connecting`, then either `connected at <ip>` or `failed`.
10. If the connection succeeds, browse to the shown local-network IP from a device on the same Wi-Fi network.
11. Reboot or power-cycle the lamp later. It will reuse the saved Wi-Fi network automatically, restore the saved LED count before the first frame, and if you saved a non-default animation it again starts on the compiled startup default for the first frame before returning to your saved mode once startup finishes.
