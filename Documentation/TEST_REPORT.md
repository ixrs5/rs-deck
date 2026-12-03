# RS-Deck validation report

## Source checks completed in this build session

- Firmware pin table matches the requested map: OLED SDA 21 / SCL 22; buttons
  13, 14, 18, 19, 23, 25, 26, 27; Shift 32.
- Firmware uses INPUT_PULLUP and interprets active-low switches.
- Startup logo is `RS`, drawn and faded by the ESP32 SSD1306 firmware. Its timing
  is 600 ms fade-in + 400 ms hold + 650 ms fade-out (1.65 seconds nominal).
- Startup animation is not called from Bluetooth connect/reconnect handling.
- Button scanning, Bluetooth servicing and animation updates all run from the
  non-blocking loop; the animation does not use `delay()`.
- Firmware and PC application agree on newline-delimited protocol v1 frame names.
- PC app gates its Connected state on a received `PONG|1|...` heartbeat.
- PC app stores profiles and actions under `%APPDATA%\RS-Deck\config.json`.
- Python files passed `compileall` syntax checks.
- Five automated unit tests passed in the initial baseline; the latest logo-enabled update is covered by the eight-test run recorded below.

## Not physically verified here

- Arduino firmware compilation against the exact ESP32 board package version.
- Actual Bluetooth pairing and SPP COM-port creation in Windows.
- Actual PC ↔ ESP32 reconnect behavior on the user's adapter and board.
- OLED contrast fade appearance on the physical 128×64 panel.
- Real push-button debounce and triple-click feel on the enclosure.
- Windows hotkey/text injection into Premiere Pro, Photoshop and OBS.
- Tray/startup behavior and screen scrolling on the user's Windows laptop.

The Qt desktop UI could not be launched in this build container because PySide6
and pyserial are not installed here; the launcher installs them on Windows. These
checks require the target hardware and Windows environment. Use the installation
checklist and keep the first tests harmless (for example, open Notepad or a text
file before assigning editing shortcuts).


## Latest repository update — 2026-12-03

- Added the saved latest ESP32 sketch with OLED logo transfer and the 260 ms
  home/logo slide transitions; the logo remains visible for one second.
- Added OLED idle contrast reduction after 30 seconds without a physical
  button press. A button press restores full contrast. No sleep mode is used,
  so the Bluetooth SPP loop and input scanning remain active.
- Added the PC-side 128×64 monochrome logo conversion and per-action upload UI.
- Added the dual-USB OpenSCAD enclosure source and printing notes.
- Python source validation: 8 unit tests passed, including configuration
  persistence for logos, transfer-frame size limits and hotkey parsing.
- Python modules passed `py_compile`.
- OpenSCAD F6 exports completed for shell, panel and cover. Each exported
  mesh was reported as a simple 3D object by CGAL.

Not physically verified:
- Arduino firmware compilation for the user's installed ESP32 core/libraries.
- Bluetooth pairing, SPP connection, reconnection or Windows UI behavior.
- OLED transfer/animation on the physical display.
- Battery-life improvement under real use.
- Physical fit of the USB cutouts, boards, battery, OLED PCB and slide switch.
  The two Micro-USB-sized openings remain provisional assumptions.
