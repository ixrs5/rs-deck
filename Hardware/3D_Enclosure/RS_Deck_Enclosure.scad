/*
  RS-Deck enclosure - parametric OpenSCAD source
  Units: millimetres

  Parts exported separately with PART="shell", "panel", or "cover".
  PART="assembly" renders an assembled preview.

  Design assumptions:
  - Existing ESP32 DevKit footprint: 58 x 28 mm (larger estimate supplied)
  - OLED visible opening: 22.4 x 24.9 mm for a 20 x 22.5 mm active display
  - Nine 7.4 x 7.4 mm button cap openings (based on the previously supplied 7 mm cap size)
  - Tact switches are glue-mounted to shallow 12.5 x 12.5 mm underside seats.
  - Potentiometer area is intentionally left uncut for later drilling to the exact part.
  - Two provisional Micro-USB Type-B access openings are provided:
      * charging/boost board: front wall, aligned with the charger tray
      * ESP32 programming: right wall, aligned with the ESP32 tray
    Confirm connector type and board orientation before printing the final case.
*/

$fn = 48;
PART = "assembly"; // shell | panel | cover | assembly

// Main envelope
W = 160;
D = 135;
FRONT_H = 26;
BACK_H = 40;
SLOPE_ANGLE = atan((BACK_H-FRONT_H)/D);
WALL = 2.4;
FLOOR = 2.4;
PANEL_W = 159.2;
PANEL_D = 134.2;
PANEL_T = 3.0;
PANEL_X = (W-PANEL_W)/2;
PANEL_Y = (D-PANEL_D)/2;

// USB access openings. Sized with clearance for common Micro-USB Type-B plugs.
// If your connectors are full-size USB Type-B or USB-C, adjust these parameters.
USB_PORT_W = 10.5; // opening width along the wall
USB_PORT_H = 6.0;  // opening height
USB_PORT_R = 1.0;  // corner radius
CHARGE_USB_X = 25.5; // centred over the charging/boost module tray
CHARGE_USB_Z = 12.0;
ESP32_USB_Y = 91.0;  // aligned with the ESP32 DevKit tray
ESP32_USB_Z = 12.0;

function top_z(y) = FRONT_H + (BACK_H-FRONT_H)*y/D;

module rounded_rect_2d(w,h,r) {
    offset(r=r) offset(delta=-r) square([w,h], center=true);
}

module wedge(x0,y0,x1,y1,z0,z_front,z_back) {
    // Rectangular prism with a top plane rising from front to rear.
    polyhedron(
        points=[
            [x0,y0,z0], [x1,y0,z0], [x1,y1,z0], [x0,y1,z0],
            [x0,y0,z_front], [x1,y0,z_front], [x1,y1,z_back], [x0,y1,z_back]
        ],
        faces=[
            [0,3,2,1], [0,1,5,4], [1,2,6,5],
            [2,3,7,6], [3,0,4,7], [4,5,6,7]
        ],
        convexity=10
    );
}

module rounded_square_cut(cx,cy,w,h,r,z0,z1) {
    translate([cx,cy,z0]) linear_extrude(height=z1-z0)
        rounded_rect_2d(w,h,r);
}

module tray_frame(cx,cy,inner_w,inner_d,wall=1.6,rail_h=4.5,base_t=1.6) {
    // Glue/tie-down tray: open centre with low retaining rails.
    translate([cx-inner_w/2-wall, cy-inner_d/2-wall, FLOOR])
        cube([inner_w+2*wall, inner_d+2*wall, base_t]);
    translate([cx-inner_w/2-wall, cy-inner_d/2-wall, FLOOR+base_t])
        cube([wall, inner_d+2*wall, rail_h]);
    translate([cx+inner_w/2, cy-inner_d/2-wall, FLOOR+base_t])
        cube([wall, inner_d+2*wall, rail_h]);
    translate([cx-inner_w/2, cy-inner_d/2-wall, FLOOR+base_t])
        cube([inner_w, wall, rail_h]);
    translate([cx-inner_w/2, cy+inner_d/2, FLOOR+base_t])
        cube([inner_w, wall, rail_h]);
}

module tie_slot(cx,cy,z=FLOOR-0.1) {
    translate([cx,cy,z]) linear_extrude(height=2.0)
        rounded_rect_2d(3.0,12.0,1.3);
}

module front_usb_cutout(cx, cz) {
    // Rounded aperture through the front wall; extrusion runs from inside to outside.
    translate([cx, WALL+1, cz])
        rotate([90,0,0])
            linear_extrude(height=WALL+2)
                rounded_rect_2d(USB_PORT_W, USB_PORT_H, USB_PORT_R);
}

module right_usb_cutout(cy, cz) {
    // Local X maps to vertical Z, local Y maps to wall direction Y.
    translate([W-WALL-1, cy, cz])
        rotate([0,90,0])
            linear_extrude(height=WALL+2)
                rounded_rect_2d(USB_PORT_H, USB_PORT_W, USB_PORT_R);
}

module shell_part() {
    difference() {
        union() {
            wedge(0,0,W,D,0,FRONT_H,BACK_H);

            // Four reinforced screw bosses for the removable underside cover.
            for (p=[[8,8],[W-8,8],[8,D-8],[W-8,D-8]]) {
                translate([p[0],p[1],FLOOR-0.02]) cylinder(h=12.0,d=7.6);
            }

            // Component support trays; parts can be secured with glue or small cable ties.
            tray_frame(25.5,28.5,27,32,1.5,4.0,1.5);  // charging / boost board ~25 x 30
            tray_frame(25.5,111.5,20,27,1.5,4.0,1.5); // battery ~18 x 25
            tray_frame(125.0,91.0,58,28,1.5,3.8,1.5); // ESP32 DevKit ~58 x 28

            // Tie slots around the ESP32 tray and battery tray.
            tie_slot(97,77); tie_slot(153,77);
            tie_slot(97,105); tie_slot(153,105);
            tie_slot(13.5,98); tie_slot(37.5,98);
        }

        // Open-top inner cavity. Keeping the floor and side walls gives a printable tub.
        wedge(WALL,WALL,W-WALL,D-WALL, FLOOR,
              top_z(WALL)+1.0, top_z(D-WALL)+1.0);

        // USB access 1: charging/boost module, through the front wall.
        front_usb_cutout(CHARGE_USB_X, CHARGE_USB_Z);

        // USB access 2: ESP32 programming connector, through the right side wall.
        right_usb_cutout(ESP32_USB_Y, ESP32_USB_Z);

        // Generic slide-switch actuator slot through the left side wall.
        translate([-1,17,12]) cube([WALL+2,10,4]);

        // Boss pilot bores, sized for M3 self-tapping screws or a compatible insert plan.
        for (p=[[8,8],[W-8,8],[8,D-8],[W-8,D-8]]) {
            translate([p[0],p[1],-0.2]) cylinder(h=13.0,d=2.7);
        }
    }
}

module panel_part() {
    difference() {
        // Flat panel prints flat; during assembly it is rotated to match the sloped shell rim.
        translate([PANEL_W/2,PANEL_D/2,0])
            linear_extrude(height=PANEL_T)
                rounded_rect_2d(PANEL_W,PANEL_D,1.8);

        // Eight standard button openings, two rows of four.
        for (x=[44,68,92,116])
            for (y=[36,61])
                rounded_square_cut(x-PANEL_X,y-PANEL_Y,7.4,7.4,0.9,-0.2,PANEL_T+0.2);

        // Shift button at the lower-left of the button area.
        rounded_square_cut(18-PANEL_X,61-PANEL_Y,7.4,7.4,0.9,-0.2,PANEL_T+0.2);

        // Shallow underside seats: tactile switches glue to these; no clips or switch mounts.
        for (x=[44,68,92,116])
            for (y=[36,61])
                rounded_square_cut(x-PANEL_X,y-PANEL_Y,12.5,12.5,1.1,-0.05,1.0);
        rounded_square_cut(18-PANEL_X,61-PANEL_Y,12.5,12.5,1.1,-0.05,1.0);

        // OLED bezel recess and through-window. Active display is ~20 x 22.5 mm.
        rounded_square_cut(80-PANEL_X,105-PANEL_Y,28.0,30.0,2.0,PANEL_T-0.9,PANEL_T+0.2);
        rounded_square_cut(80-PANEL_X,105-PANEL_Y,22.4,24.9,1.0,-0.2,PANEL_T+0.2);
    }
}

module cover_part() {
    difference() {
        translate([W/2,D/2,-2.4]) linear_extrude(height=2.4)
            rounded_rect_2d(W-4,D-4,1.8);
        for (p=[[8,8],[W-8,8],[8,D-8],[W-8,D-8]])
            translate([p[0],p[1],-2.6]) cylinder(h=2.8,d=3.4);
    }
}

module assembly_preview() {
    color([0.18,0.19,0.21]) shell_part();
    // Panel sits on the sloped perimeter of the shell.
    color([0.27,0.28,0.31])
        translate([PANEL_X,PANEL_Y,FRONT_H])
            rotate([SLOPE_ANGLE,0,0])
                translate([-PANEL_X,-PANEL_Y,0]) panel_part();
    color([0.12,0.13,0.14]) cover_part();
}

if (PART=="shell") shell_part();
else if (PART=="panel") panel_part();
else if (PART=="cover") cover_part();
else assembly_preview();