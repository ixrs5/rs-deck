# RS-Deck Bluetooth SPP protocol v1

Transport: Bluetooth Classic Serial Port Profile (SPP) over the Windows outgoing
Bluetooth COM port. Each frame is UTF-8 text terminated by LF (\n). CR is
ignored. The ESP32 discards frames longer than its fixed receive buffer limit.

All commands use protocol version 1. Fields are separated by |.

## PC → ESP32

| Frame | Meaning |
|---|---|
| `HELLO_PC|1` | PC identifies protocol version. |
| `PING|1` | Heartbeat request. |
| `TIME|<unix_seconds>` | Synchronize the ESP32 clock from the PC. |
| `PROFILE|<url_encoded_name>` | Set the OLED profile label. |
| `LOGO_BEGIN|1|<duration_ms>|<chunk_count>` | Begin transfer of a 128×64 monochrome logo. The current firmware uses a fixed one-second hold; the duration field is reserved for future configurability. |
| `LOGO_DATA|1|<chunk_index>|<hex_bytes>` | Send an ordered bitmap chunk (up to 48 bytes / 96 hex characters). |
| `LOGO_END|1` | Finish transfer and start the logo overlay animation. |
| `LOGO_HIDE|1` | Cancel the logo overlay and return to the home screen. |

## ESP32 → PC

| Frame | Meaning |
|---|---|
| `HELLO|1|RS-Deck` | Device identification and protocol version. |
| `PONG|1|<millis>` | Heartbeat response; proves the serial application link is alive. |
| `BTN|<1..8>|<0_or_1>` | Button press and active layer (0=normal, 1=Shift). |
| `SHIFT|<0_or_1>` | Current Shift-layer state. |
| `PROFILE_NEXT` | Three-click Shift sequence; PC advances the profile and resets the layer. |
| `PROFILE_ACK|1|<url_encoded_name>` | Device accepted the profile label. |

## Connection semantics

Windows pairing is not a live application connection. The PC app opens the
configured outgoing COM port and sends `PING|1`. It only displays Connected
after receiving `PONG|1|...`. If no heartbeat arrives for six seconds, the app
closes the port and retries. The firmware checks `BluetoothSerial.hasClient()`
before sending data.

## Shift multi-click behavior

The Shift button is debounced in firmware. One click toggles the layer after the
430 ms multi-click window. If an action button is pressed during that window,
a pending single click is committed immediately before the action event is sent.
Three or more clicks inside the window request one profile advance and reset
the layer to Normal. Two clicks do nothing.

## Time handling

The PC sends Unix epoch seconds. The firmware configures Bangladesh UTC+6
(POSIX `BDT-6`) so the OLED shows Bangladesh local time. The ESP32 clock keeps
running after PC disconnect; it is synchronized again on reconnection.

## OLED logo format and animation

The Windows app accepts PNG, JPG/JPEG, BMP and GIF images. It converts each
image to a centered 128×64, one-bit monochrome bitmap (1024 bytes). The bitmap
is sent in 48-byte chunks, matching the firmware's receive-buffer limit. The
home screen slides away, the logo slides in and remains for one second, then
the home screen slides back. Each slide takes approximately 260 ms.

## OLED power-saving behavior

After 30 seconds without a physical button press, the firmware lowers OLED
contrast. Any button press restores normal contrast. This does not use ESP32
deep sleep or modem sleep: button scanning and Bluetooth SPP heartbeat handling
continue normally. The contrast reduction is a modest display-power measure,
not a guarantee of a particular battery-life increase.
