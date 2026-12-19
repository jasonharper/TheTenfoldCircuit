include <BOSL2/std.scad>

// =========================================================
// Heater-Shield Enclosure for Gameduino 3 (4.3") on Mega 2560
// =========================================================
render_part         = "both"; // Options: "base", "lid", "both", "base_text", "lid_text"
show_hardware_ghost = true;   // True: shows translucent Mega, Screen, & Post lugs (preview only)

// --- Dual-Color Flush Inlay Text Settings (0.4 mm thick) ---
text_depth          = 0.4;
label_font          = "Philosopher:style=Bold";
title_font          = "Philosopher:style=Bold Italic";
post_label_size     = 12;
post_label_r        = 54.0;  // Radial distance of 0-9 labels from 20-gon center (clears screen bezel)
title_text          = "The Tenfold Circuit";
title_size          = 12;
title_arc_r         = 57.0;  // Matching arc radius on the bottom of the base
title_arc_span      = 180;   // Angular span (degrees) for "The Tenfold Circuit" along the bottom arc

// --- Measured Hardware Dimensions & Overhangs ---
mega_w = 53.34;
mega_l = 101.60;

gd_overhang_left   = 14.0; // Gameduino extends 14 mm left of Mega
gd_overhang_right  = 38.0; // Gameduino extends 38 mm right of Mega
mega_overhang_top  = 2.5;  // Mega extends 2.5 mm above Gameduino
mega_overhang_bot  = 32.0; // Mega extends 32 mm below Gameduino

screen_pcb_w     = gd_overhang_left + mega_w + gd_overhang_right; // 105.34 mm
screen_pcb_h     = mega_l - mega_overhang_top - mega_overhang_bot; // 67.10 mm
active_w         = 95.0;   // 480x272 visible touch area width
active_h         = 53.9;   // 480x272 visible touch area height
win_margin       = 2.0;    // 2 mm extra clearance all the way around active area

// Active area has ~4 mm margin on +Y (top) and ~9 mm on -Y (bottom)
active_margin_top = 4.0;
active_margin_bot = 9.0;
screen_win_off_y  = (active_margin_bot - active_margin_top) / 2; // +2.5 mm shift toward +Y

// --- Enclosure & 20-Gon Geometry ---
wall         = 2.6;    // Sidewall thickness
floor_h      = 2.4;    // Bottom plate thickness
side_margin  = 6.5;    // Space on left/right of screen PCB (gives 1.0 mm clearance to wall-merged bosses)
top_margin   = 6.0;    // Space above screen PCB (leaves 3.5 mm above Mega top edge)

// Derived offsets (keep screen centered horizontally at X = 0)
mega_offset_x = (gd_overhang_left - gd_overhang_right) / 2; // -12.0 mm
mega_offset_y = top_margin - mega_overhang_top;            //   3.5 mm

R_inner      = (screen_pcb_w / 2) + side_margin; // 59.17 mm apothem (118.34 mm inner width)
R_vert_in    = R_inner / cos(180 / 20);
R_vert_out   = (R_inner + wall) / cos(180 / 20);

top_straight_h = 73.0; // Distance from 20-gon center to inner top wall
standoff_h     = 3.0;  // Height of Mega PCB above inner floor
stack_h        = 19.0; // Height from bottom of Mega PCB to top of screen display
case_h         = floor_h + standoff_h + stack_h; // 24.4 mm

// --- Double-D Binding Posts (5/16" dia, 1/4" flats, horizontal flats) ---
dd_dia            = 7.94 + 0.30; // 8.24 mm
dd_flats          = 6.35 + 0.25; // 6.60 mm
post_z            = case_h - 12.0; // 12.4 mm (12 mm below top edge of base wall)
post_inward_depth = 21.0;          // Internal shaft + nut + solder lug depth measured from OUTER wall

// --- Arduino Mega 2560 Mounting Holes & Top Connectors (from Top-Left of Mega) ---
mega_holes = [
    [2.54,  -13.97], // Top-left (Barrel jack side)
    [50.80, -15.24], // Top-right (USB side)
    [7.62,  -66.04], // Mid-left
    [35.56, -66.04], // Mid-right
    [2.54,  -96.52], // Bottom-left
    [50.80, -90.17]  // Bottom-right
];

barrel_center_x = 8.34;  // DC Barrel Power Jack center from Mega left edge (-X side)
usb_center_x    = 38.34; // USB Type-B Jack center from Mega left edge (+X side)

// --- 4 Lid Boss Positions (#4-40 Screws, merged 0.9 mm into sidewalls) ---
lid_bosses = [
    [-R_inner + 2.3, top_straight_h - 3.6],
    [ R_inner - 2.3, top_straight_h - 3.6],
    [-R_inner + 2.3, 2.0],
    [ R_inner - 2.3, 2.0]
];

// Global X,Y origin of the Mega's Top-Left corner
mega_x0 = -mega_w / 2 + mega_offset_x;
mega_y0 = top_straight_h - mega_offset_y;

// --- Reusable 2D Profiles ---
module shield_2d(r_vert, top_y) {
    apothem = r_vert * cos(180 / 20);
    hull() {
        translate([-apothem, 0])
            square([2 * apothem, top_y]);
        circle(r = r_vert, $fn = 20);
    }
}

module double_d_2d(d, flats) {
    intersection() {
        circle(d = d, $fn = 48);
        square([d + 2, flats], center = true);
    }
}

// =========================================================
// DUAL-COLOR TEXT SOLIDS (0.4 mm thick flush inlays)
// =========================================================

// 2D profiles for labels 0-9 aligned radially above the 10 binding posts
module lid_labels_2d() {
    for (i = [0 : 9]) {
        facet_angle = -171 + i * 18;
        rotate([0, 0, facet_angle])
            translate([post_label_r, 0])
                rotate([0, 0, 90])
                    text(str(i), size = post_label_size, font = label_font,
                         halign = "center", valign = "center", $fn = 32);
    }
}

// 3D solid for lid labels (Z = lid_t - text_depth to lid_t)
module lid_labels_3d(lid_t = 2.6) {
    translate([0, 0, lid_t - text_depth])
        linear_extrude(text_depth)
            lid_labels_2d();
}

// 2D profile for "The Tenfold Circuit" along the bottom arc (in lid top-view coordinates)
module base_title_2d() {
    // Arc runs counter-clockwise from left (-X) through bottom (-90 deg) to right (+X)
    start_ang = -90 - title_arc_span / 2;
    end_ang   = -90 + title_arc_span / 2;
    title_arc = arc(n = 96, r = title_arc_r, angle = [start_ang, end_ang]);

    path_text(title_arc, title_text, size = title_size, font = title_font, textmetrics=true, kern=0.7,
              center = true, valign = "center", $fn = 32);
}

// 3D solid for bottom-of-base title (Z = 0 to text_depth, mirrored so it reads left-to-right when flipped over)
module base_title_3d() {
    mirror([1, 0, 0])
        linear_extrude(text_depth)
            base_title_2d();
}

// =========================================================
// VISUALIZATION GHOST: MEGA 2560, SCREEN, & POST LUGS
// =========================================================
module hardware_ghost() {
    pcb_z     = floor_h + standoff_h;
    screen_cy = top_straight_h - top_margin - (screen_pcb_h / 2);

    // 1. Arduino Mega 2560 PCB + Headers (10 mm total) + Top Connectors (Blue)
    %color("DodgerBlue", 0.35) {
        // Mega PCB + Female Headers envelope (10 mm thick)
        translate([mega_x0, mega_y0 - mega_l, pcb_z])
            cube([mega_w, mega_l, 10.0]);

        // DC Barrel Power Jack (-X side)
        translate([mega_x0 + barrel_center_x - 4.5, mega_y0 - 11.0, pcb_z + 1.6])
            cube([9.0, 14.0, 11.0]);

        // USB Type-B Jack (+X side)
        translate([mega_x0 + usb_center_x - 6.0, mega_y0 - 10.0, pcb_z + 1.6])
            cube([12.0, 16.0, 11.0]);
    }

    // 2. Gameduino 3 4.3" Screen Module Envelope (Green)
    %color("LimeGreen", 0.25) {
        translate([-screen_pcb_w / 2, screen_cy - screen_pcb_h / 2, pcb_z + stack_h - 6.0])
            cube([screen_pcb_w, screen_pcb_h, 6.0]);
    }

    // 3. Tapered Internal Binding Post Shaft / Nut / Solder Lug Envelopes (Red/Orange)
    // Tapers from 11 mm at inner wall down to 2 mm at inner tip (21 mm from outer wall)
    %color("OrangeRed", 0.40) {
        inward_len = post_inward_depth - wall; // 18.4 mm inside inner wall
        for (i = [0 : 9]) {
            facet_angle = -171 + i * 18;
            rotate([0, 0, facet_angle])
                translate([R_inner - inward_len, 0, post_z])
                    rotate([0, 90, 0]) {
                        // Tapered internal lug/pin section
                        cylinder(h = inward_len, d1 = 2.0, d2 = 11.0, $fn = 24);
                        // External threaded post body through wall & outside
                        translate([0, 0, inward_len])
                            cylinder(h = wall + 12.0, d = 11.0, $fn = 24);
                    }
        }
    }
}

// =========================================================
// PART 1: MAIN ENCLOSURE BASE
// =========================================================
module enclosure_base() {
    pcb_z = floor_h + standoff_h;

    difference() {
        union() {
            // 1. Hollow Outer Shell
            difference() {
                linear_extrude(case_h)
                    shield_2d(R_vert_out, top_straight_h + wall);

                translate([0, 0, floor_h])
                    linear_extrude(case_h)
                        shield_2d(R_vert_in, top_straight_h);
            }

            // 2. 6 Arduino Mega Mounting Standoffs (3 mm tall, M3 SHCS)
            for (h = mega_holes) {
                translate([mega_x0 + h[0], mega_y0 + h[1], floor_h - 0.1])
                    cylinder(h = standoff_h + 0.1, d = 6.5, $fn = 32);
            }

            // 3. 4 Lid Screw Bosses (#4-40 self-tapping, merged into sidewalls)
            for (b = lid_bosses) {
                translate([b[0], b[1], floor_h - 0.1])
                    cylinder(h = case_h - floor_h + 0.1, d = 6.4, $fn = 32);
            }
        }

        // Pilot Holes in Mega Standoffs (2.6 mm for M3x6 screws, extending down to Z = 1.0)
        for (h = mega_holes) {
            translate([mega_x0 + h[0], mega_y0 + h[1], 1.0])
                cylinder(h = pcb_z - 1.0 + 0.2, d = 2.6, $fn = 24);
        }

        // Pilot Holes in Lid Bosses (2.35 mm for #4-40 self-tap)
        for (b = lid_bosses) {
            translate([b[0], b[1], case_h - 12])
                cylinder(h = 12.5, d = 2.35, $fn = 24);
        }

        // Top Wall Cutout 1: DC Barrel Power Jack (-X side)
        translate([mega_x0 + barrel_center_x, top_straight_h - 1, pcb_z + 1.6 + 5.5])
            cube([11.0, wall * 4, 12.5], center = true);

        // Top Wall Cutout 2: USB Type-B Port (+X side, +generous plug boot clearance)
        translate([mega_x0 + usb_center_x, top_straight_h - 1, pcb_z + 1.6 + 5.5])
            cube([14.0, wall * 4, 12.5], center = true);

        // 10 Double-D Binding Post Holes on the 20-Gon Facets
        for (i = [0 : 9]) {
            facet_angle = -171 + i * 18;
            rotate([0, 0, facet_angle])
                translate([R_inner - 1, 0, post_z])
                    rotate([0, 90, 0])
                        rotate([0, 0, 90])
                            linear_extrude(wall + 4)
                                double_d_2d(dd_dia, dd_flats);
        }

        // Flush Dual-Color Recess on Bottom Face for "The Tenfold Circuit" (Z = -0.05 to 0.4)
        translate([0, 0, -0.05])
            linear_extrude(text_depth + 0.05)
                mirror([1, 0, 0])
                    base_title_2d();
    }
}

// =========================================================
// PART 2: TOP BEZEL LID (Prints flat upside-down)
// =========================================================
module bezel_lid() {
    lid_t   = 2.6;  // Thick enough for #4-40 countersink + 45-degree screen bevel
    lip_h   = 2.0;  // Alignment lip depth inside base walls
    lip_w   = 1.8;  // Continuous perimeter lip width
    lip_tol = 0.25;
    chamfer = 1.6;  // 45-degree bevel flare on top edge of screen window
    R_lip   = (R_inner - lip_tol) / cos(180 / 20);

    // Screen center Y relative to 20-gon center & window dimensions (+2 mm margin all around)
    screen_cy = top_straight_h - top_margin - (screen_pcb_h / 2);
    win_cy    = screen_cy + screen_win_off_y;
    win_w     = active_w + 2 * win_margin;
    win_h     = active_h + 2 * win_margin;

    difference() {
        union() {
            // Outer top cap matching outer shield perimeter (Z = 0 to lid_t)
            linear_extrude(lid_t)
                shield_2d(R_vert_out, top_straight_h + wall);

            // Continuous hollow perimeter alignment lip (Z = -lip_h to 0), notched for bosses
            difference() {
                translate([0, 0, -lip_h])
                    linear_extrude(lip_h + 0.01)
                        shield_2d(R_lip, top_straight_h - lip_tol);

                translate([0, 0, -lip_h - 0.1])
                    linear_extrude(lip_h + 0.2)
                        shield_2d(R_lip - (lip_w / cos(180 / 20)), top_straight_h - lip_tol - lip_w);

                // Clearance notches in alignment lip around the 4 wall-merged bosses
                for (b = lid_bosses) {
                    translate([b[0], b[1], -lip_h - 0.1])
                        cylinder(h = lip_h + 0.2, d = 7.0, $fn = 32);
                }
            }
        }

        // Screen Window Straight Through-Cut (active area + 2 mm margin all around)
        translate([0, win_cy, -lip_h - 0.2])
            linear_extrude(lid_t + lip_h + 0.4)
                square([win_w, win_h], center = true);

        // 45-Degree Bevel Flare on Top Edge of Screen Window
        translate([0, win_cy, lid_t - chamfer])
            hull() {
                linear_extrude(0.01)
                    square([win_w, win_h], center = true);
                translate([0, 0, chamfer + 0.01])
                    linear_extrude(0.01)
                        square([win_w + 2 * chamfer, win_h + 2 * chamfer], center = true);
            }

        // 4 Countersunk Holes for #4-40 Flat-Head Screws (3.1 mm clearance, 6.2 mm head)
        for (b = lid_bosses) {
            translate([b[0], b[1], -lip_h - 0.2])
                cylinder(h = lid_t + lip_h + 0.4, d = 3.1, $fn = 24);

            translate([b[0], b[1], lid_t - 1.8])
                cylinder(h = 1.9, d1 = 3.1, d2 = 6.2, $fn = 24);
        }

        // Flush Dual-Color Recess on Top Bezel Face for Labels 0-9 (Z = lid_t - 0.4 to lid_t + 0.05)
        translate([0, 0, lid_t - text_depth])
            linear_extrude(text_depth + 0.05)
                lid_labels_2d();
    }
}

// =========================================================
// RENDER ASSEMBLY & MULTI-COLOR EXPORT MODES
// =========================================================
// Usage for dual-color printing (0.4 mm flush face-down inlays):
//   1. Export base: set render_part = "base" -> export base.stl
//                   set render_part = "base_text" -> export base_text.stl (load together in slicer!)
//   2. Export lid:  set render_part = "lid" -> export lid.stl (already flipped face-down)
//                   set render_part = "lid_text" -> export lid_text.stl (flipped face-down to match!)

    enclosure_base();
    color("red") base_title_3d();
    if (show_hardware_ghost) hardware_ghost();
    // Lid shown floating slightly above the base for fit check
    translate([0, 0, case_h + 56.0])
        bezel_lid();
    translate([0, 0, case_h + 56.0])
        color("red") lid_labels_3d(2.6);

