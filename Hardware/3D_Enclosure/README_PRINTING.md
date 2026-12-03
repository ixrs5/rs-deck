# RS-Deck printable enclosure — dual-USB first-fit revision

## Source file
- `RS_Deck_Enclosure.scad` — editable parametric OpenSCAD source.
- Export separate shell, control panel and bottom cover meshes by changing the `PART` value at the top of the SCAD file to `"shell"`, `"panel"` or `"cover"`. Use `"assembly"` only for preview.

## Design dimensions and assumptions
- Overall footprint: 160 × 135 mm.
- Front height: 26 mm; rear height: 40 mm (approximately 5.9° slope).
- ESP32 DevKit tray: approximately 58 × 28 mm.
- Charging/boost module tray: approximately 25 × 30 mm.
- Battery tray: approximately 18 × 25 mm footprint; battery thickness was not supplied.
- Nine 7.4 × 7.4 mm button-cap openings. Tactile switches glue to shallow 12.5 × 12.5 mm underside seats.
- OLED window: 22.4 × 24.9 mm with a larger bezel recess. The OLED PCB dimensions were not supplied; test-fit before gluing.
- Potentiometer area remains blank for drilling to the actual component size.
- Slide-switch actuator slot is on the left wall.
- Four M3-compatible screw positions secure the removable bottom cover.

## Dual USB access — provisional
1. Charging/boost module USB opening: front wall, centred at X=25.5 mm.
2. ESP32 programming USB opening: right wall, centred along Y=91 mm.

Both openings are 10.5 × 6.0 mm with 1.0 mm rounded corners. These are provisional clearances for common Micro-USB Type-B connectors. The exact connector types, port-face orientations and board positions have not been measured against the physical parts. If either connector is full-size USB Type-B or USB-C, revise the cutout. **Do not print the full enclosure until both ports have been checked against the actual boards and plugs.**

## Printing
- Shell: flat bottom on the build plate, open side upward.
- Control panel: print flat.
- Bottom cover: print flat.
- Suggested starting settings: 0.20 mm layer height, 3–4 walls, 20–25% infill and 4 top/bottom layers. Use your printer's normal PLA profile; PETG is also suitable.
- This is a first-fit model, not a production-tolerance design. A small port-wall test coupon is recommended before printing the complete shell.

## Assembly
1. Test both USB openings and the slide-switch slot against the actual component orientation.
2. Glue the tactile switches to the underside seats, centred under the nine openings.
3. Align and glue the OLED PCB to the underside of its bezel.
4. Secure the ESP32, charging/boost module and battery in their trays with suitable non-conductive mounting tape or cable ties.
5. Route wires so the bottom cover cannot pinch them.
6. Fit the cover using four compatible screws. Pilot bores are 2.7 mm; verify screw type and length before tightening.

## Exporting STLs in OpenSCAD
1. Open `RS_Deck_Enclosure.scad`.
2. Set `PART = "shell"`, press F6, then File → Export → Export as STL.
3. Repeat for `"panel"` and `"cover"`.
4. Use `"assembly"` only as a visual reference; do not print the assembled preview as one piece.

USB opening dimensions are controlled by `USB_PORT_W` and `USB_PORT_H`. Their positions are controlled by `CHARGE_USB_X`, `CHARGE_USB_Z`, `ESP32_USB_Y` and `ESP32_USB_Z`.
