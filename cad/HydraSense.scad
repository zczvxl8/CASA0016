part = "exploded";
$fn = 80;
eps = 0.02;

body_w = 160;
body_d = 160;
body_h = 48;
corner_r = 12;
wall = 3;
floor_t = 3.2;
lid_t = 3.6;
lid_hole_d = 104;
platform_d = 100;
platform_t = 6;
platform_gap_z = 2.4;

panel_w = 146;
panel_h = 46;
panel_t = 2.5;
panel_cz = 25;
front_open_w = 126;
front_open_h = 45;
front_open_cz = 27.5;
front_screw_x = 68;
front_screw_z = [11, 37];
front_boss_depth = 10;

oled_center_x = -27.5;
oled_pitch_x = 27.1;
oled_pitch_y = 25;
oled_mount_d = 2.7;
oled_slot_extra = 0.6;
oled_window_w = 30.5;
oled_window_h = 17;
oled_window_offset = [0, 0];

encoder_x = 12;
pot_x = 41;
knob_thread_d = 6.4;
knob_clearance = 0.4;
encoder_tab_offset = [];
pot_tab_offset = [];
tab_d = 2.2;

strip_length = 120;
strip_width = 11.9;
strip_thickness = 3.6;
strip_side_clearance = 0.5;
groove_depth = 2.0;
groove_y = 65;
wire_port_length = 9;
wire_port_width = 5;
entry_slit = 3.4;

cable_exit_w = 18;
cable_exit_h = 10;
cable_exit_x = -45;
cable_exit_z = 14;

lc_reference_length = 80;
lc_height = 12.7;

lc_first_hole_from_end = 5;
lc_moving_pitch = 15;
lc_fixed_pitch = 15;
lc_moving_clearance_d = 4.5;
lc_fixed_clearance_d = 5.5;
lc_slot_travel = 1;
lc_fixed_head_clearance_d = 11;
lc_moving_head_clearance_d = 9.6;
lc_moving_head_pocket_depth = 5.5;

fixed_base_pad_w = 56;
fixed_base_pad_l = 40;
fixed_base_pad_top = 6;
fixed_foot_w = 50;
fixed_foot_l = 36;
fixed_foot_t = 4;
fixed_block_w = 30;
fixed_block_l = 32;
fixed_block_top = 20;
fixed_contact_w = 14;
fixed_contact_l = 25;
fixed_contact_h = 3;
fixed_head_pocket_top = 16;
fixed_mount_screw_x = 19.5;
fixed_mount_screw_y = 11;
moving_contact_w = 14;
moving_contact_l = 25;
moving_contact_h = 2;
moving_stem_w = 24;
moving_stem_l = 28;
moving_flange_d = 44;
moving_flange_t = 5;
platform_mount_x = 16;

m3_clearance_d = 3.4;
m3_nut_af = 5.8;
m3_nut_t = 2.6;
platform_head_d = 6.6;
platform_head_depth = 2.2;
lid_post_x = 69;
lid_post_y = 55;
lid_post_d = 12;
lid_nut_z = 41.5;
lid_nut_slot_h = 2.7;
foot_recess_d = 14;
foot_recess_depth = 0.5;

front_y = -body_d / 2;
lc_fixed_y = lc_reference_length - 2 * lc_first_hole_from_end
             - (lc_moving_pitch + lc_fixed_pitch) / 2;
fixed_mount_h = fixed_block_top + fixed_contact_h;
lc_lower_z = fixed_base_pad_top + fixed_mount_h;
lc_upper_z = lc_lower_z + lc_height;
platform_under_z = body_h + lid_t + platform_gap_z;
moving_mount_h = platform_under_z - lc_upper_z;

assert(wall > 1.5 && floor_t >= 3, "Enclosure wall/floor is too thin.");
assert(lid_hole_d > platform_d, "Platform must not contact the fixed lid.");
assert(moving_mount_h > moving_contact_h + moving_flange_t + 3,
       "Not enough vertical space for the moving adapter.");
assert(moving_mount_h > lc_moving_head_pocket_depth + 5,
       "Moving adapter head pocket leaves too little material.");
assert(fixed_head_pocket_top < fixed_block_top - 2,
       "Fixed adapter head pocket leaves too little load-bearing material.");
assert(lc_fixed_pitch + lc_fixed_head_clearance_d + lc_slot_travel
       < fixed_block_l, "Fixed head pockets break out of the adapter body.");
assert(lc_moving_pitch + lc_moving_head_clearance_d + lc_slot_travel
       < moving_stem_l, "Moving head pockets break out of the stem.");
assert(lc_fixed_pitch + lc_fixed_clearance_d + lc_slot_travel
       < fixed_contact_l, "Fixed slots exceed the end contact pad.");
assert(lc_moving_pitch + lc_moving_clearance_d + lc_slot_travel
       < moving_contact_l, "Moving slots exceed the end contact pad.");
assert(lc_fixed_y + fixed_base_pad_l / 2 < body_d / 2 - wall,
       "Fixed mount pad collides with the rear wall.");
assert(platform_mount_x - m3_nut_af/(2*cos(30)) > moving_stem_w/2 + 0.4,
       "Moving-mount stem blocks nut insertion from below.");
assert(moving_flange_t - m3_nut_t >= 2.2,
       "Moving flange nut pocket leaves too little retaining material.");

module rounded_rect(w, d, r) {
    offset(r=r) square([w - 2*r, d - 2*r], center=true);
}

module rounded_prism(w, d, h, r=2) {
    linear_extrude(height=h) rounded_rect(w, d, r);
}

module slot_z(d, travel, h) {
    hull() {
        translate([0, -travel/2, 0]) cylinder(d=d, h=h);
        translate([0,  travel/2, 0]) cylinder(d=d, h=h);
    }
}

module hex_z(af, h) {
    cylinder(d=af / cos(30), h=h, $fn=6);
}

module hole_y(x, y, z, d, length) {
    translate([x, y, z]) rotate([-90, 0, 0]) cylinder(d=d, h=length);
}

module lid_post_solid(sx, sy) {
    x = sx * lid_post_x;
    y = sy * lid_post_y;
    translate([x, y, floor_t-eps])
        cylinder(d=lid_post_d, h=body_h-floor_t+eps);

    translate([sx > 0 ? x : -body_w/2, y-3, floor_t-eps])
        cube([body_w/2-lid_post_x, 6, body_h-floor_t+eps]);
}

module lid_post_cuts(sx, sy) {
    translate([sx*lid_post_x, sy*lid_post_y, body_h-13])
        cylinder(d=m3_clearance_d, h=13+eps);
    translate([sx*lid_post_x, sy*lid_post_y, lid_nut_z])
        hex_z(m3_nut_af, lid_nut_slot_h);

    translate([sx*lid_post_x, sy*lid_post_y, lid_nut_z])
        rotate([0, 0, sx > 0 ? 0 : 180])
            translate([-12, -m3_nut_af/2, 0])
                cube([12, m3_nut_af, lid_nut_slot_h]);
}

module base() {
    difference() {
        union() {
            difference() {
                rounded_prism(body_w, body_d, body_h, corner_r);
                translate([0, 0, floor_t])
                    rounded_prism(body_w-2*wall, body_d-2*wall,
                                  body_h-floor_t+eps, corner_r-wall);
            }

            translate([0, lc_fixed_y, 0])
                rounded_prism(fixed_base_pad_w, fixed_base_pad_l,
                              fixed_base_pad_top, 3);
            for (sx=[-1,1], sy=[-1,1]) lid_post_solid(sx, sy);

            for (sx=[-1,1])
                translate([sx*front_screw_x-4.5, front_y, floor_t-eps])
                    cube([9, front_boss_depth, body_h-floor_t+eps]);
        }

        translate([-front_open_w/2, front_y-1,
                   front_open_cz-front_open_h/2])
            cube([front_open_w, wall+2, front_open_h]);
        for (sx=[-1,1], sy=[-1,1]) lid_post_cuts(sx, sy);
        for (sx=[-1,1], z=front_screw_z) {
            hole_y(sx*front_screw_x, front_y-1, z,
                   m3_clearance_d, front_boss_depth+2);
            translate([sx*front_screw_x, front_y+front_boss_depth-m3_nut_t, z])
                rotate([-90,0,0]) hex_z(m3_nut_af, m3_nut_t+eps);
        }
        for (sx=[-1,1], sy=[-1,1]) {
            translate([sx*fixed_mount_screw_x,
                       lc_fixed_y+sy*fixed_mount_screw_y, -eps])
                cylinder(d=m3_clearance_d, h=fixed_base_pad_top+2*eps);
            translate([sx*fixed_mount_screw_x,
                       lc_fixed_y+sy*fixed_mount_screw_y, -eps])
                hex_z(m3_nut_af, m3_nut_t+eps);
        }

        for (sx=[-1,1], y=[-25,-15,-5,5,15,25])
            translate([sx > 0 ? body_w/2-wall-1 : -body_w/2-1, y-1.5, 14])
                cube([wall+2, 3, 14]);

        translate([cable_exit_x, body_d/2-wall-1, cable_exit_z])
            rotate([-90,0,0])
                rounded_prism(cable_exit_w, cable_exit_h, wall+2, 2);
        for (x=[-60,60], y=[-60,60])
            translate([x, y, -eps])
                cylinder(d=foot_recess_d, h=foot_recess_depth+eps);
    }
}

module lid() {
    $fn = 96;
    end_clearance = 1;
    channel_w = strip_width + 2 * strip_side_clearance;
    port_x = -strip_length / 2 - end_clearance - wire_port_length / 2;
    pocket_left = port_x - wire_port_length / 2 - end_clearance;
    pocket_right = strip_length / 2 + end_clearance;
    tie_x = strip_length / 3;
    tie_gap = channel_w / 2 + 2.5;
    tie_length = 13;
    tie_width = 2;
    seat_r = 4;

    assert(strip_length >= 45 && strip_width > 0 && strip_thickness > 0);
    assert(strip_side_clearance >= 0 && groove_depth > 0 && lid_t - groove_depth >= 1.6,
           "Check groove depth and floor thickness");
    assert(wire_port_length >= wire_port_width && wire_port_width > entry_slit
           && entry_slit > 0 && wire_port_width + 1 <= channel_w, "Check wire port size");
    assert(pocket_left > -body_w/2 + wall + 2 && pocket_right < body_w/2 - wall - 2,
           "Strip extends beyond usable lid width");
    assert(groove_y - channel_w/2 >= lid_hole_d/2 + 3, "Groove too close to centre hole");
    assert(strip_length/2 + end_clearance <= lid_post_x - seat_r
           || groove_y - channel_w/2 >= lid_post_y + seat_r, "Groove overlaps screw seat");
    assert(groove_y - wire_port_width/2 >= lid_post_y + seat_r,
           "Wire port too close to screw seat");
    assert(groove_y + tie_gap + tie_width/2 < body_d/2 - wall,
           "Tie slots overlap rear wall");
    assert(tie_x + tie_length/2 < lid_post_x - lid_post_d/2 - 1
           && tie_x - tie_length/2 > 0, "Tie slots overlap screw posts");

    module slot(length, width) {
        hull()
            for (x = [-(length - width)/2, (length - width)/2])
                translate([x, 0]) circle(d=width);
    }

    module openings() {
        circle(d=lid_hole_d, $fn=80);
        for (x = [-lid_post_x, lid_post_x], y = [-lid_post_y, lid_post_y])
            translate([x, y]) circle(d=m3_clearance_d, $fn=80);

        translate([port_x, groove_y]) {
            slot(wire_port_length, wire_port_width);
            translate([-entry_slit/2, 0])
                square([entry_slit, body_d/2 - groove_y + 1]);
        }

        for (x = [-tie_x, tie_x], y = [groove_y - tie_gap, groove_y + tie_gap])
            translate([x, y]) slot(tie_length, tie_width);
    }

    difference() {
        linear_extrude(height=lid_t)
            difference() {
                let($fn=80) rounded_rect(body_w, body_d, corner_r);
                openings();
            }
        translate([0, 0, lid_t - groove_depth])
            linear_extrude(height=groove_depth + eps)
                difference() {
                    translate([(pocket_left + pocket_right)/2, groove_y])
                        rounded_rect(pocket_right - pocket_left, channel_w, 0.8);
                    for (x = [-lid_post_x, lid_post_x])
                        translate([x, lid_post_y]) circle(r=seat_r);
                }
    }
}

module front_bore(x, y, diameter) {
    translate([x, y, -eps])
        cylinder(d=diameter, h=panel_t + 2*eps);
}

module oled_mount_slots() {
    for (sx = [-1, 1], sy = [-1, 1]) {
        dx = sx * oled_pitch_x / 2;
        dy = sy * oled_pitch_y / 2;
        translate([oled_center_x + dx, dy, 0])
            rotate([0, 0, atan2(dy, dx)])
                hull()
                    for (end = [-1, 1])
                        front_bore(end * oled_slot_extra / 2, 0, oled_mount_d);
    }
}

module rotary_opening(x, tab) {
    front_bore(x, 0, knob_thread_d + knob_clearance);
    if (len(tab) == 2) front_bore(x + tab[0], tab[1], tab_d);
}

module front_panel() {
    assert(oled_mount_d > 0 && oled_slot_extra >= 0);
    assert(knob_thread_d > 0 && knob_clearance >= 0);
    difference() {
        rounded_prism(panel_w, panel_h, panel_t, 2);
        let ($fn = 100) {
            translate([oled_center_x + oled_window_offset[0], oled_window_offset[1], -eps])
                rounded_prism(oled_window_w, oled_window_h, panel_t + 2*eps, 0.7);
            oled_mount_slots();
            rotary_opening(encoder_x, encoder_tab_offset);
            rotary_opening(pot_x, pot_tab_offset);
        }
        for (sx = [-1, 1], z = front_screw_z)
            front_bore(sx * front_screw_x, z - panel_cz, m3_clearance_d);
    }
}

module assembled_front_panel() {
    translate([0, front_y, panel_cz]) rotate([90, 0, 0]) front_panel();
}

module platform() {
    difference() {
        cylinder(d=platform_d, h=platform_t);
        for (x=[-platform_mount_x, platform_mount_x]) {
            translate([x,0,-eps])
                cylinder(d=m3_clearance_d, h=platform_t+2*eps);
            translate([x,0,platform_t-platform_head_depth])
                cylinder(d=platform_head_d, h=platform_head_depth+eps);
        }
    }
}

module fixed_mount() {
    difference() {
        union() {
            rounded_prism(fixed_foot_w, fixed_foot_l, fixed_foot_t, 3);
            translate([0,0,fixed_foot_t-eps])
                rounded_prism(fixed_block_w, fixed_block_l,
                              fixed_block_top-fixed_foot_t+eps, 2);
            translate([0,0,fixed_block_top-eps])
                rounded_prism(fixed_contact_w, fixed_contact_l,
                              fixed_contact_h+eps, 0.7);
        }
        for (y=[-lc_fixed_pitch/2,lc_fixed_pitch/2]) {
            translate([0,y,-eps])
                slot_z(lc_fixed_clearance_d, lc_slot_travel, fixed_mount_h+2*eps);

            translate([0,y,-eps])
                slot_z(lc_fixed_head_clearance_d, lc_slot_travel,
                       fixed_head_pocket_top+eps);
        }
        for (sx=[-1,1], sy=[-1,1])
            translate([sx*fixed_mount_screw_x, sy*fixed_mount_screw_y, -eps])
                cylinder(d=m3_clearance_d, h=fixed_foot_t+2*eps);
    }
}

module moving_mount_functional() {
    difference() {
        union() {
            rounded_prism(moving_contact_w, moving_contact_l, moving_contact_h, 0.7);
            translate([0,0,moving_contact_h-eps])
                rounded_prism(moving_stem_w, moving_stem_l,
                              moving_mount_h-moving_flange_t-moving_contact_h+2*eps, 2);
            translate([0,0,moving_mount_h-moving_flange_t])
                cylinder(d=moving_flange_d, h=moving_flange_t);
        }
        for (y=[-lc_moving_pitch/2,lc_moving_pitch/2]) {
            translate([0,y,-eps])
                slot_z(lc_moving_clearance_d, lc_slot_travel, moving_mount_h+2*eps);
            translate([0,y,moving_mount_h-lc_moving_head_pocket_depth])
                slot_z(lc_moving_head_clearance_d, lc_slot_travel,
                       lc_moving_head_pocket_depth+eps);
        }
        for (x=[-platform_mount_x,platform_mount_x]) {
            translate([x,0,moving_mount_h-moving_flange_t-eps])
                cylinder(d=m3_clearance_d, h=moving_flange_t+2*eps);

            translate([x,0,moving_mount_h-moving_flange_t-eps])
                hex_z(m3_nut_af, m3_nut_t+eps);
        }
    }
}

module moving_mount_print() {

    translate([0,0,moving_mount_h]) rotate([180,0,0]) moving_mount_functional();
}

module hole_test(pitch, d) {
    difference() {
        rounded_prism(28, 30, 3, 2);
        for(y=[-pitch/2,pitch/2])
            translate([0,y,-eps]) slot_z(d, lc_slot_travel, 3+2*eps);
    }
}

module panel_sample(x, width, height) {
    intersection() {
        translate([-x, 0, 0]) front_panel();
        rounded_prism(width, height, panel_t, 2);
    }
}

module assembly(spread = 0) {
    base();
    translate([0, -35*spread, 0]) assembled_front_panel();
    translate([0, lc_fixed_y, fixed_base_pad_top + 25*spread]) fixed_mount();
    translate([0, 0, lc_upper_z + 45*spread]) moving_mount_functional();
    translate([0, 0, body_h + 72*spread]) lid();
    translate([0, 0, platform_under_z + 98*spread]) platform();
}

if (part == "assembly") assembly();
else if (part == "exploded") assembly(1);
else if (part == "base") base();
else if (part == "lid") lid();
else if (part == "front_panel") front_panel();
else if (part == "platform") platform();
else if (part == "fixed_mount") fixed_mount();
else if (part == "moving_mount") moving_mount_print();
else if (part == "oled_fit_test") panel_sample(oled_center_x, 42, 36);
else if (part == "button_fit_test") panel_sample((encoder_x + pot_x)/2, abs(pot_x - encoder_x) + 20, 20);
else if (part == "fixed_hole_test") hole_test(lc_fixed_pitch, lc_fixed_clearance_d);
else if (part == "moving_hole_test") hole_test(lc_moving_pitch, lc_moving_clearance_d);
else assert(false, str("Unknown part: ", part));
