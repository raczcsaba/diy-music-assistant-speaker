// DigiAMP smart speaker case — speaker option A
// Dayton ND105-4 woofer + ND20FA-6 tweeter, active 2-way (PCM5102A + TPA3118D2, DSP crossover)
// ESP32-S3 N16R8, LD2410C radar, BH1750, AHT20+BMP280, INMP441 mic, KY-040, TTP223,
// two WS2815 strips: VU halo behind a translucent ring at the top, ambient glow under the plinth.
//
// Stack (bottom → top): base (plinth, ambient strip) · body (sealed 5.2 L vented chamber)
// · gasket · bay (electronics, airtight floor) · light_ring (translucent) · top_cap (controls, mic, VU strip skirt)
//
// Render one part:  openscad -D 'part="body"' -o body.stl smart-speaker.scad
// Coordinates: x = width, y = depth (front is -y), z = up. Units: mm.

part = "assembly"; // [assembly, body, bay, top_cap, light_ring, base, rear_plate, tray, gasket, knob, woofer_fit, tweeter_fit]
explode = 0;       // assembly only: gap between parts

$fn = 96;

// ---------- outer shape ----------
W = 190;  D = 180;  R = 40;        // rounded-rectangle footprint
wall = 4;  front_t = 10;  floor_t = 5;
ch_h = 190;                        // inner chamber height
body_h = floor_t + ch_h;

// ---------- drivers (from Dayton spec sheets; print woofer_fit / tweeter_fit to confirm) ----------
wf_cut = 93;   wf_od = 105;  wf_flange = 0;   // ND105-4 (Dayton sheet): cutout 93, frame 105 across flats / 120 over the ears; surface-mounted
wf_bc = 108.5; wf_holes = 4; wf_hole_ang = 45; // bolt circle 108.5, 4 x 4.2 mm holes on the diagonals
wf_z = 84;                                      // woofer centre height above body bottom (frame clears the port roof)
tw_cut = 33.3; tw_od = 45;   tw_face = 2.2;     // ND20FA-6 (Dayton sheet): 33 press-fit body, 45 faceplate ~2 mm, 15 deep
tw_z = 164;

// ---------- port: L-shaped slot. Mouth under the woofer, runs along the floor, turns up at the rear wall ----------
// 60 x 18 mm = 10.8 cm2, centre-line ~179 mm -> tuned ~56 Hz. Keeps air speed < 17 m/s at 30 W with a 42 Hz LR4 high-pass in the DSP.
port_w = 63;  port_h = 18;  port_wall = 3;  // 63 = 2 x 30 mm channels + 3 mm centre divider
port_len = D - wall + port_wall;                // centre-line length (front mouth -> rear turn -> exit)
rib_t = 3;  rib_d = 8;                          // stiffening ribs on side and rear walls

// ---------- electronics bay ----------
bay_wall = 3.5;  bay_floor = 5;  bay_h = 55;
op_w = 80;  op_h = 34;  plate_t = 3;           // rear opening + plate
dc_d = 11.6;  usb_w = 13;  usb_h = 7;          // Hestore DC-21SC: 11.5 mm hole, panel max 3.5 mm; USB-C slot

// ---------- light ring + top ----------
ring_t = 1.6;  ring_h = 20;                    // translucent band (vase mode friendly)
skirt_in = 12;  skirt_t = 2.5;                 // VU strip carrier, 12 mm behind the ring = soft diffusion
strip_w = 12.5;  strip_recess = 0.8;           // fits 10–12 mm strips
top_t = 3;

// ---------- base / plinth ----------
base_in = 14;  base_h = 24;  base_wall = 3;
feet_d = 12;  feet_depth = 1.5;

// ---------- hardware ----------
ins_d = 4.2;  ins_depth = 5.5;                 // M3 heat-set insert 5 x 4.2 mm
scr_d = 3.4;  head_d = 6;

// ---------- positions ----------
rim_pts = [ [-77.6,-72.6],[77.6,-72.6],[-77.6,72.6],[77.6,72.6],  // corners
            [-(W/2-8),0],[W/2-8,0],                              // sides
            [-45,-(D/2-8)],[45,-(D/2-8)] ];                      // front
rim_dir = [ [-0.707,-0.707],[0.707,-0.707],[-0.707,0.707],[0.707,0.707], [-1,0],[1,0], [0,-1],[0,-1] ];  // towards the nearest wall
base_pts = [[-60,-50],[60,-50],[-60,50],[60,50]];
col_pts  = [[-55,-50],[55,-50],[-55,50],[55,50]];                // top-cap columns
tray_pts = [[-65,-25],[65,-25],[-65,25],[65,25]];
cond = [-70,62];  cond_d = 9;                                    // wiring conduit base <-> bay
spk_hole = [60,-60];                                             // speaker wires chamber -> bay
mic = [0,58];  lux = [-35,45];  enc = [25,-38];  touch = [-40,-38];
radar_x = 20;  ir_x = -25;

// ---------- helpers ----------
module rr(w,d,r) offset(r=r) square([w-2*r, d-2*r], center=true);
function perim(w,d,r) = 2*(w-2*r) + 2*(d-2*r) + 2*PI*r;
module chamber2d() intersection() {
    offset(delta=-wall) rr(W,D,R);
    translate([-W/2, -D/2+front_t]) square([W, D]);
}

// =====================================================================
module body() {
    difference() {
        union() {
            difference() {
                linear_extrude(body_h) rr(W,D,R);
                translate([0,0,floor_t]) linear_extrude(body_h) chamber2d();
            }
            for (i = [0:len(rim_pts)-1]) let(p = rim_pts[i], d = rim_dir[i]) {
                translate([p[0],p[1],body_h-12]) cylinder(r=5, h=12);
                hull() {                                                   // 45° gusset grown out of the wall
                    translate([p[0],p[1],body_h-12]) cylinder(r=5, h=0.01);
                    translate([p[0]+d[0]*6, p[1]+d[1]*6, body_h-12-13]) cylinder(r=1.5, h=0.01);
                }
            }
            for (p = base_pts) translate([p[0],p[1],floor_t-0.01]) cylinder(r=6, h=3);
            translate([cond[0],cond[1],0]) cylinder(d=cond_d+4, h=body_h);
            // L-port: side walls run to the rear wall, roof stops port_h short of it (the turn + exit)
            translate([-port_w/2-port_wall, -D/2+front_t-0.01, floor_t-0.01])
                cube([port_w+2*port_wall, D-front_t-wall+0.02, port_h+port_wall]);
            // stiffening ribs (vertical, print without support)
            for (sx = [-1,1], y = [-10, 45]) translate([sx*(W/2-wall-rib_d/2), y, floor_t+ch_h/2-0.5]) cube([rib_d+0.02, rib_t, ch_h-1], center=true);
            for (x = [-50, 50]) translate([x, D/2-wall-rib_d/2, floor_t+ch_h/2-0.5]) cube([rib_t, rib_d+0.02, ch_h-1], center=true);
        }
        for (p = rim_pts)  translate([p[0],p[1],body_h-ins_depth]) cylinder(d=ins_d, h=ins_depth+1);
        for (p = base_pts) translate([p[0],p[1],-1]) cylinder(d=ins_d, h=ins_depth+1);
        translate([cond[0],cond[1],-1]) cylinder(d=cond_d, h=body_h+2);
        // port air: floor run + upward exit at the rear, flared mouth and flared exit edge
        translate([-port_w/2, -D/2-1, floor_t]) cube([port_w, D-wall+1, port_h]);
        translate([-port_w/2, D/2-wall-port_h, floor_t]) cube([port_w, port_h, port_h+port_wall+1]);
        translate([-port_w/2, D/2-wall-port_h, floor_t+port_h+port_wall]) rotate([45,0,0]) translate([0,-3,-3]) cube([port_w, 6, 6]);
        hull() {
            translate([-port_w/2, -D/2+4, floor_t]) cube([port_w, 0.01, port_h]);
            translate([-port_w/2-4, -D/2-0.01, floor_t]) cube([port_w+8, 0.01, port_h+4]);
        }
        woofer_cut();
        tweeter_cut();
    }
    // centre divider in the port: halves the roof bridge and stiffens it
    translate([-1.5, -D/2+front_t, floor_t-0.01]) cube([3, D-front_t-wall-port_h-front_t+10, port_h+0.02]);
}

module woofer_cut() translate([0,-D/2,wf_z]) rotate([-90,0,0]) {
    // teardrop clipped flat 50 mm above centre: prints without sag, hidden behind the frame (52.5 mm)
    translate([0,0,-1]) intersection() {
        hull() { cylinder(d=wf_cut, h=front_t+2); translate([0,-wf_cut/2*1.414,0]) cylinder(d=0.2, h=front_t+2); }
        translate([-60,-50,-1]) cube([120, 120, front_t+4]);
    }
    translate([0,0,-1]) cylinder(d=wf_od+1, h=wf_flange+1);
    for (i = [0:wf_holes-1]) rotate([0,0,wf_hole_ang+i*360/wf_holes])
        translate([wf_bc/2,0,0]) cylinder(d=ins_d, h=wf_flange+ins_depth);
}
module tweeter_cut() translate([0,-D/2,tw_z]) rotate([-90,0,0]) {
    translate([0,0,-1]) hull() { cylinder(d=tw_cut, h=front_t+2); translate([0,-tw_cut/2*1.414,0]) cylinder(d=0.2, h=front_t+2); }  // teardrop: prints without sag
    translate([0,0,-1]) cylinder(d=tw_od+1, h=tw_face+1);
}

// =====================================================================
module bay() {
    top = bay_floor + bay_h;
    difference() {
        union() {
            linear_extrude(bay_floor) rr(W,D,R);
            linear_extrude(top) difference() { rr(W,D,R); offset(delta=-bay_wall) rr(W,D,R); }
            // lip that centres the light ring
            translate([0,0,top-0.01]) linear_extrude(3) difference() {
                offset(delta=-ring_t-0.3) rr(W,D,R); offset(delta=-bay_wall) rr(W,D,R);
            }
            for (p = col_pts)  translate([p[0],p[1],0]) cylinder(r=5, h=top+ring_h);
            for (p = tray_pts) translate([p[0],p[1],0]) cylinder(r=4, h=bay_floor+6);
            // thick frame around the rear opening
            translate([-op_w/2-10, D/2-bay_wall-5, bay_floor-0.01]) cube([op_w+20, 5.02, op_h+16]);
        }
        for (p = rim_pts) translate([p[0],p[1],-1]) cylinder(d=scr_d, h=bay_floor+2);
        translate([cond[0],cond[1],-1]) cylinder(d=cond_d, h=bay_floor+2);
        translate([spk_hole[0],spk_hole[1],-1]) cylinder(d=6, h=bay_floor+2);
        for (p = col_pts)  translate([p[0],p[1],top+ring_h-ins_depth]) cylinder(d=ins_d, h=ins_depth+1);
        for (p = tray_pts) translate([p[0],p[1],bay_floor+6-ins_depth]) cylinder(d=ins_d, h=ins_depth+1);
        // rear opening, plate recess, plate inserts
        for (sx = [-1,1]) translate([sx > 0 ? 2 : -op_w/2, D/2-bay_wall-6, bay_floor+6]) cube([op_w/2-2, bay_wall+7, op_h]);  // two windows, 4 mm centre pillar
        translate([-op_w/2-9, D/2-plate_t, bay_floor+2]) cube([op_w+18, plate_t+1, op_h+8]);
        for (s = [-1,1]) translate([s*(op_w/2+5), D/2-plate_t+0.01, bay_floor+6+op_h/2])
            rotate([90,0,0]) cylinder(d=ins_d, h=ins_depth);
        // side vents (amp heat)
        for (s = [-1,1]) for (i = [0:5])
            translate([s*(W/2-bay_wall/2)-(bay_wall+2)/2, -35+i*12, bay_floor+12]) cube([bay_wall+2, 4, 30]);
        // radar window: thinned to 1.5 mm from inside
        hull() {
            translate([radar_x-15, -D/2+1.5, bay_floor+18]) cube([30, bay_wall, 24]);
            translate([radar_x-0.05, -D/2+1.5, bay_floor+18+24+15]) cube([0.1, bay_wall, 0.1]);   // 45° roof, no bridge
        }
        // IR receiver hole
        translate([ir_x, -D/2-1, bay_floor+30]) rotate([-90,0,0]) cylinder(d=5.5, h=bay_wall+2);
    }
}

// =====================================================================
module top_cap() {   // modelled with the underside at z=0; print upside down
    difference() {
        union() {
            linear_extrude(top_t) rr(W,D,R);
            translate([0,0,-3]) linear_extrude(3.01) difference() {
                offset(delta=-ring_t-0.3) rr(W,D,R); offset(delta=-ring_t-1.8) rr(W,D,R);
            }
            translate([0,0,-ring_h]) linear_extrude(ring_h+0.01) difference() {
                offset(delta=-skirt_in) rr(W,D,R); offset(delta=-skirt_in-skirt_t) rr(W,D,R);
            }
            translate([mic[0],mic[1],-2]) cylinder(d=16, h=2.01);          // mic gasket seat
        }
        // VU strip channel on the outside of the skirt
        translate([0,0,-ring_h/2-strip_w/2]) linear_extrude(strip_w) difference() {
            offset(delta=-skirt_in+0.01) rr(W,D,R); offset(delta=-skirt_in-strip_recess) rr(W,D,R);
        }
        // wire notch for the strip ends (rear centre)
        translate([-6, D/2-skirt_in-skirt_t-1, -ring_h-1]) cube([12, skirt_t+2, 9]);
        // column screws, countersunk on the top face
        for (p = col_pts) translate([p[0],p[1],0]) {
            translate([0,0,-1]) cylinder(d=scr_d, h=top_t+2);
            translate([0,0,top_t-1.8]) cylinder(d1=scr_d, d2=6.6, h=1.81);
        }
        translate([enc[0],enc[1],-1]) cylinder(d=7.5, h=top_t+2);                  // KY-040 shaft
        translate([touch[0],touch[1],-1]) cylinder(d=20, h=1+top_t-1.2);            // TTP223 pocket from inside: 1.2 mm skin
        translate([touch[0],touch[1],top_t-0.6]) difference() {                     // engraved ring mark on top
            cylinder(d=25, h=1); cylinder(d=23, h=1);
        }
        translate([mic[0],mic[1],-3]) cylinder(d=1.4, h=top_t+4);                  // mic port
        translate([mic[0],mic[1],-3]) cylinder(d=4, h=3);                          // pocket for module port
        translate([lux[0],lux[1],-1]) cylinder(d=8, h=top_t+2);                    // BH1750 window
        translate([lux[0],lux[1],-1]) cylinder(d=11, h=1.5+1);                     // seat for a clear disc
    }
}

module light_ring() linear_extrude(ring_h) difference() { rr(W,D,R); offset(delta=-ring_t) rr(W,D,R); }

// =====================================================================
module base() {
    bw = W-2*base_in;  bd = D-2*base_in;  br = R-base_in;
    pk = [34, 24];                                   // AHT20 pocket (outer)
    difference() {
        union() {
            difference() {
                linear_extrude(base_h) rr(bw,bd,br);
                translate([0,0,base_wall]) linear_extrude(base_h) offset(delta=-base_wall) rr(bw,bd,br);
            }
            for (p = base_pts) translate([p[0],p[1],0]) cylinder(d=10, h=base_h);
            translate([-pk[0]/2, bd/2-base_wall-pk[1]+0.01, 0]) cube([pk[0], pk[1], base_h]);
        }
        // ambient strip channel (LEDs face outwards, hidden under the body overhang)
        translate([0,0,4]) linear_extrude(strip_w) difference() {
            rr(bw+2,bd+2,br+1); offset(delta=-strip_recess) rr(bw,bd,br);
        }
        translate([22, bd/2-base_wall-1, 4+strip_w/2]) rotate([-90,0,0]) cylinder(d=5, h=base_wall+2); // strip wires in
        // screws from below (M3x10), counterbored
        for (p = base_pts) translate([p[0],p[1],-1]) {
            cylinder(d=scr_d, h=base_h+2);
            cylinder(d=head_d+0.5, h=base_h-4+1);
        }
        // feet
        for (sx = [-1,1], sy = [-1,1]) translate([sx*(bw/2-16), sy*(bd/2-16), -0.01])
            cylinder(d=feet_d+0.4, h=feet_depth);
        // AHT20 pocket: hollow, vented through the bottom, sealed from the plinth except a wire hole
        translate([-pk[0]/2+2, bd/2-base_wall-pk[1]+2, base_wall]) cube([pk[0]-4, pk[1]-2-base_wall+0.5, base_h]);
        for (i = [0:4]) translate([-12+i*6, bd/2-base_wall-pk[1]+5, -1]) cube([2.5, pk[1]-9, base_wall+2]);
        translate([0, bd/2-base_wall-pk[1]-1, base_h-6]) rotate([-90,0,0]) cylinder(d=4, h=4);
    }
}

// =====================================================================
module rear_plate() {   // flat: x across, y up, z = thickness (outer face at z=0)
    pw = op_w+18;  ph = op_h+8;
    difference() {
        translate([-pw/2,0,0]) cube([pw, ph, plate_t]);
        translate([-24, ph/2, -1]) cylinder(d=dc_d, h=plate_t+2);                       // DC in
        translate([4, ph/2-usb_h/2, -1]) linear_extrude(plate_t+2)                      // ESP USB-C
            offset(r=2) translate([2,2]) square([usb_w-4, usb_h-4]);
        for (i = [0:3]) translate([22+i*5, 8, -1]) cube([2.5, ph-16, plate_t+2]);       // vents
        for (s = [-1,1]) translate([s*(op_w/2+5), 4+op_h/2, 0]) {
            translate([0,0,-1]) cylinder(d=scr_d, h=plate_t+2);
            translate([0,0,-0.01]) cylinder(d1=6.6, d2=scr_d, h=1.8);
        }
    }
}

module tray() {          // 10 mm grid for M3 standoffs; boards attach anywhere
    tw = 150;  td = 70;
    difference() {
        translate([-tw/2,-td/2,0]) cube([tw, td, 3]);
        for (x = [-70:10:70], y = [-30:10:30])
            if (min([for (p = tray_pts) norm([x-p[0], y-p[1]])]) > 8)
                translate([x,y,-1]) cylinder(d=3.2, h=5, $fn=24);
        for (p = tray_pts) translate([p[0],p[1],-1]) cylinder(d=scr_d, h=5);
    }
}

module gasket() linear_extrude(1.2) difference() {   // TPU, or use as a template for foam tape
    union() {
        difference() { rr(W,D,R); chamber2d(); }
        for (p = rim_pts) translate(p) circle(r=6.5);
        translate(cond) circle(d=cond_d+8);
    }
    for (p = rim_pts) translate(p) circle(d=scr_d);
    translate(cond) circle(d=cond_d);
}


module knob() difference() {        // KY-040: 6 mm D-shaft (4.5 mm across the flat), sits 1 mm above the cap
    union() {
        cylinder(d=26, h=12, $fn=48);
        for (i = [0:29]) rotate([0,0,i*12]) translate([13,0,0]) cylinder(d=1.6, h=12, $fn=12);   // grip ribs
    }
    translate([0,0,1.2]) intersection() {
        cylinder(d=6.2, h=12, $fn=32);
        translate([-3.1,-3.1,0]) cube([6.2, 4.5+1.5, 12]);
    }
    translate([0,0,12-0.6]) difference() { cylinder(d=20, h=1); cylinder(d=18.4, h=1); }   // ring mark
    translate([-0.8, 7, 12-0.8]) cube([1.6, 5, 1]);                                       // pointer
}

// test prints: print these first and check the drivers fit
module woofer_fit() difference() {
    cylinder(d=128, h=front_t);
    translate([0,0,front_t]) mirror([0,0,1])
        { translate([0,0,-1]) cylinder(d=wf_cut, h=front_t+2);
          translate([0,0,-1]) cylinder(d=wf_od+1, h=wf_flange+1);
          for (i = [0:wf_holes-1]) rotate([0,0,wf_hole_ang+i*360/wf_holes])
              translate([wf_bc/2,0,0]) cylinder(d=ins_d, h=wf_flange+ins_depth); }
}
module tweeter_fit() difference() {
    cylinder(d=tw_od+14, h=front_t);
    translate([0,0,front_t]) mirror([0,0,1]) {
        translate([0,0,-1]) cylinder(d=tw_cut, h=front_t+2);
        translate([0,0,-1]) cylinder(d=tw_od+1, h=tw_face+1);
    }
}

// =====================================================================
module assembly() {
    z_body = base_h + explode;
    z_bay  = z_body + body_h + 1.2 + 2*explode;
    z_ring = z_bay + bay_floor + bay_h + explode;
    z_cap  = z_ring + ring_h + explode;
    color("dimgray") base();
    color("gainsboro") translate([0,0,z_body]) body();
    color("darkorange") translate([0,0,z_body+body_h+explode]) gasket();
    color("gainsboro") translate([0,0,z_bay]) bay();
    color("white", 0.45) translate([0,0,z_ring]) light_ring();
    color("dimgray") translate([0,0,z_cap]) top_cap();
    color("dimgray") translate([0, D/2+explode, z_bay+bay_floor+2]) rotate([90,0,0]) rear_plate();
    color("steelblue") translate([0,0,z_bay+bay_floor+6]) tray();
    color("silver") translate([enc[0],enc[1],z_cap+top_t+1+explode]) knob();
}

if (part == "assembly")    assembly();
if (part == "body")        body();
if (part == "bay")         bay();
if (part == "top_cap")     translate([0,0,top_t]) mirror([0,0,1]) top_cap();      // flipped: top face on the bed
if (part == "light_ring")  light_ring();
if (part == "base")        base();
if (part == "rear_plate")  rear_plate();
if (part == "tray")        tray();
if (part == "gasket")      gasket();
if (part == "knob")        translate([0,0,12]) mirror([0,0,1]) knob();   // printed top face down
if (part == "woofer_fit")  woofer_fit();
if (part == "tweeter_fit") tweeter_fit();

// ---------- numbers ----------
area   = (W-2*wall)*(D-2*wall) - (4-PI)*pow(R-wall,2) - (front_t-wall)*(W-2*wall);
gross  = area*ch_h;
minus  = 170e3 + 20e3                                             // woofer + tweeter displacement
       + (port_w+2*port_wall)*(port_h+port_wall)*(D-front_t-wall) + 6*rib_t*rib_d*ch_h
       + PI*pow((cond_d+4)/2,2)*ch_h + len(rim_pts)*PI*25*14 + 4*PI*36*3;
vnet   = gross - minus;
leff   = port_len + 1.6*sqrt(port_w*port_h/PI);
fb     = 343000/(2*PI) * sqrt(port_w*port_h/(vnet*leff));
echo(str("Net box volume ~", round(vnet/1e4)/100, " L, port tuning ~", round(fb), " Hz"));
echo(str("VU strip path ~", round(perim(W-2*(skirt_in+strip_recess), D-2*(skirt_in+strip_recess), R-skirt_in-strip_recess)), " mm"));
echo(str("Ambient strip path ~", round(perim(W-2*(base_in+strip_recess), D-2*(base_in+strip_recess), R-base_in-strip_recess)), " mm"));
echo(str("Total height ~", base_h + body_h + 1.2 + bay_floor + bay_h + ring_h + top_t, " mm"));
