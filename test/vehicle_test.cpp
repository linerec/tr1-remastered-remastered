// Offline unit test suite for trmod::veh (vehicle_def, vehicle_sim, vehicle_damage, vehicle_audio).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/vehicle_def.h"
#include "../src/vehicle_damage.h"
#include "../src/vehicle_sim.h"
#include "../src/vehicle_audio.h"

using namespace trmod::veh;

namespace {

int g_fail = 0;

void check(bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

bool sane_sim(const SimState& s) {
    const float v[] = {s.x, s.y, s.z, s.yaw, s.pitch, s.roll, s.vx, s.vy, s.vz,
                       s.speed, s.yaw_rate, s.steer, s.lean, s.rpm, s.turbo_boost, s.nitrous_charge};
    for (float f : v) {
        if (!std::isfinite(f) || std::fabs(f) > 1e7f) return false;
    }
    return true;
}

// Complete Wave-1 .vehicle definitions matching docs/VEHICLES.md Section 8.3
const char* kWestboroughVeh = R"VEH(
; 1\trr_vehicles\westborough.vehicle

[vehicle wendover]
name = Wendover 2000
level = 0
object = 139
model = WBSALOON
wreck_object = 58
archetype = car
rarity = common
value = 900
lock_chance = 0.35
alarm = no
hotwire_sec = 2.0
traffic_role = saloon

[body]
half_width = 407
front = 910
rear = 910
height = 700
clearance = 760
mass_kg = 1380
camera_dist = 2780
bone_count = 32
steering_bone = 1
steering_axis = 0 -0.45 0.89
steering_max_deg = 420

[handling]
drive = rwd
top_speed = 220
reverse_speed = 48
accel = 4.4
brake = 7.2
handbrake = 5.2
coast = 0.55
aero_drag = 0.25
steer_deg = 31
steer_speed_drop = 0.52
grip = 0.95
offroad_grip = 0.02
handbrake_grip = 0.28
drift_assist = 0.58
abs = no
susp_travel = 84
susp_stiff = 0.25
susp_damp = 0.32
roll_deg = 5.8
pitch_deg = 4.2
kerb_climb = 190

[engine]
timbre = inline4
gears = 5
idle_rpm = 820
redline_rpm = 6200
turbo = 0.0
backfire = 0.10
horn = dual_tone
volume = 0.82

[damage]
engine_hp = 180
fuel_hp = 90
steering_hp = 120
susp_hp = 130
tyre_hp = 50
door_glass_hp = 35
bumper_absorb = 0.45
cabin_protect = 0.46
can_burn = yes
can_explode = yes
fire_drain_rate = 1.6
roll_fire_sec = 4.0
burn_sec = 3.5
blast_radius = 4.5
blast_lift = 55
blast_damage = 500
smoulder_sec = 25
engine_pos = 0 -270 630
fuel_pos = 0 -220 -660

[wheel fl]
pos = -330 -138 560
radius = 138
rim_radius = 94
rim_bone = 2
tyre_bone = 3
steers = yes
driven = no

[wheel fr]
pos = 330 -138 560
radius = 138
rim_radius = 94
rim_bone = 4
tyre_bone = 5
steers = yes
driven = no

[wheel rl]
pos = -330 -138 -560
radius = 138
rim_radius = 94
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 330 -138 -560
radius = 138
rim_radius = 94
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -388 -360 345
axis = 0 1 0
open_deg = 65
hp = 110
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 388 -360 345
axis = 0 1 0
open_deg = -65
hp = 110
board_side = right

[door door_rl]
bone = 14
glass_bone = 15
kind = door
hinge = front
pivot = -388 -360 -95
axis = 0 1 0
open_deg = 62
hp = 105
board_side = none

[door door_rr]
bone = 16
glass_bone = 17
kind = door
hinge = front
pivot = 388 -360 -95
axis = 0 1 0
open_deg = -62
hp = 105
board_side = none

[door bonnet]
bone = 18
kind = bonnet
hinge = rear
pivot = 0 -425 385
axis = 1 0 0
open_deg = 48
hp = 110

[door boot]
bone = 19
kind = boot
hinge = front
pivot = 0 -430 -590
axis = 1 0 0
open_deg = -58
hp = 110

[seat driver]
rider_set = car_pdp
pos = 168 -250 85
door = door_fr
alt_door = door_fl
entry_x = 788
entry_z = 102
anim_enter_r = 1224
anim_enter_l = 1226
anim_drive = 1225
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 36

[part bumper_f]
bone = 20
zone = front
kind = bumper
hp = 120

[part bumper_r]
bone = 21
zone = rear
kind = bumper
hp = 120

[part wing_fl]
bone = 22
zone = fl
kind = wing
hp = 100

[part wing_fr]
bone = 23
zone = fr
kind = wing
hp = 100

[part glass_front]
bone = 24
alt_bone = 25
zone = front
kind = glass_front
hp = 60
detachable = no

[part glass_rear]
bone = 26
zone = rear
kind = glass_rear
hp = 45
detachable = no

[light fl]
bone = 27
pos = -295 -315 895
kind = headlight
hp = 40

[light fr]
bone = 28
pos = 295 -315 895
kind = headlight
hp = 40

[light rl]
bone = 29
pos = -305 -330 -895
kind = taillight
hp = 40

[light rr]
bone = 30
pos = 305 -330 -895
kind = taillight
hp = 40

[livery navy]
name = Midnight Navy
paint = 34 52 84
weight = 24

[livery moss]
name = Moss Green
paint = 42 74 52
weight = 22

[livery claret]
name = Claret Burgundy
paint = 108 32 42
weight = 18

[livery pewter]
name = Pewter Silver
paint = 164 170 176
weight = 22

[livery cream]
name = Old English Cream
paint = 214 206 184
weight = 14

[vehicle wendover_taxi]
base_def = wendover
name = Westborough Hackney Cab
object = 137
model = WBCAB
value = 750
traffic_role = taxi

[body]
mass_kg = 1440

[handling]
top_speed = 205
accel = 4.0
steer_deg = 32
grip = 0.92
kerb_climb = 195

[seat driver]
anim_enter_r = 1216
anim_enter_l = 1218
anim_drive = 1217

[part roof_extra]
bone = 31
zone = roof
kind = roof_extra
hp = 50

[light roof]
bone = 31
pos = 0 -725 140
kind = taxi_sign
hp = 50

[livery hackney]
name = Hackney Black & Cream
paint = 26 28 32
roof_paint = 222 212 178
show_extra = yes
weight = 100
)VEH";

const char* kMoorlandVeh = R"VEH(
; 1\trr_vehicles\moorland90.vehicle

[vehicle moorland90]
name = Moorland 90
level = 0
object = 140
model = WB90
wreck_object = 59
archetype = car
rarity = uncommon
value = 1400
lock_chance = 0.45
alarm = no
hotwire_sec = 2.2

[body]
half_width = 445
front = 835
rear = 925
height = 895
clearance = 960
mass_kg = 1950
camera_dist = 2940
bone_count = 29
steering_bone = 1
steering_axis = 0 -0.58 0.81
steering_max_deg = 480

[handling]
drive = awd
top_speed = 208
reverse_speed = 46
accel = 4.1
brake = 6.6
handbrake = 5.6
coast = 0.62
aero_drag = 0.32
steer_deg = 33
steer_speed_drop = 0.48
grip = 0.92
offroad_grip = 0.30
handbrake_grip = 0.36
drift_assist = 0.48
abs = no
susp_travel = 135
susp_stiff = 0.22
susp_damp = 0.34
roll_deg = 7.4
pitch_deg = 5.2
kerb_climb = 265

[engine]
timbre = diesel4x4
gears = 5
idle_rpm = 720
redline_rpm = 4600
turbo = 0.20
backfire = 0.05
horn = truck
volume = 0.90

[damage]
engine_hp = 280
fuel_hp = 150
steering_hp = 200
susp_hp = 240
tyre_hp = 85
door_glass_hp = 45
bumper_absorb = 0.55
cabin_protect = 0.42
can_burn = yes
can_explode = yes
fire_drain_rate = 1.3
roll_fire_sec = 4.5
burn_sec = 4.0
blast_radius = 4.8
blast_lift = 42
blast_damage = 540
smoulder_sec = 28
engine_pos = 0 -360 560
fuel_pos = 0 -260 -620

[wheel fl]
pos = -340 -174 530
radius = 174
rim_radius = 112
rim_bone = 2
tyre_bone = 3
steers = yes
driven = yes

[wheel fr]
pos = 340 -174 530
radius = 174
rim_radius = 112
rim_bone = 4
tyre_bone = 5
steers = yes
driven = yes

[wheel rl]
pos = -340 -174 -530
radius = 174
rim_radius = 112
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 340 -174 -530
radius = 174
rim_radius = 112
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -402 -430 272
axis = 0 1 0
open_deg = 70
hp = 160
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 402 -430 272
axis = 0 1 0
open_deg = -70
hp = 160
board_side = right

[door bonnet]
bone = 14
kind = bonnet
hinge = rear
pivot = 0 -545 310
axis = 1 0 0
open_deg = 50
hp = 160

[door boot]
bone = 15
glass_bone = 16
kind = tailgate
hinge = side_left
pivot = -395 -460 -860
axis = 0 1 0
open_deg = 85
hp = 170

[seat driver]
rider_set = car_pdp
pos = 185 -375 18
door = door_fr
alt_door = door_fl
entry_x = 813
entry_z = 0
anim_enter_r = 1214
clip_enter_l = moorland.enter.left
anim_drive = 1215
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 36

[part spare_wheel]
bone = 17
zone = rear
kind = roof_extra
hp = 95

[part bumper_f]
bone = 18
zone = front
kind = bumper
hp = 220

[part bumper_r]
bone = 19
zone = rear
kind = bumper
hp = 200

[part wing_fl]
bone = 20
zone = fl
kind = wing
hp = 150

[part wing_fr]
bone = 21
zone = fr
kind = wing
hp = 150

[part glass_front]
bone = 22
alt_bone = 23
zone = front
kind = glass_front
hp = 80
detachable = no

[light fl]
bone = 24
pos = -295 -430 825
kind = headlight
hp = 60

[light fr]
bone = 25
pos = 295 -430 825
kind = headlight
hp = 60

[light rl]
bone = 26
pos = -320 -395 -880
kind = taillight
hp = 60

[light rr]
bone = 27
pos = 320 -395 -880
kind = taillight
hp = 60

[part roof_extra]
bone = 28
zone = roof
kind = roof_extra
hp = 90

[livery estate_green]
name = Heritage Estate Green
paint = 46 84 56
roof_paint = 226 220 202
show_extra = yes
weight = 40

[livery limestone]
name = Limestone Sand
paint = 196 184 152
roof_paint = 226 220 202
show_extra = yes
weight = 20

[livery slate]
name = Moor Slate
paint = 72 82 92
roof_paint = 210 212 214
show_extra = yes
weight = 20

[livery coastguard_navy]
name = Coastguard Navy
paint = 32 52 86
roof_paint = 232 234 236
show_extra = yes
weight = 20

[spawn market_mews]
at = 22.78 86.50 2560 0
room = 120
livery = estate_green

[spawn a37_farm_court]
at = 28.80 317.80 2560 0
room = 188
hours = 7 19
weather = any
)VEH";

const char* kAldwychVeh = R"VEH(
; 1\trr_vehicles\aldwych_gt.vehicle

[vehicle aldwych_gt]
name = Aldwych GT
level = 0
object = 119
model = ALDWYCHGT
wreck_object = 60
archetype = car
rarity = rare
value = 3200
lock_chance = 1.0
alarm = yes
hotwire_sec = 3.5
traffic_role = rare_cruiser

[body]
half_width = 430
front = 895
rear = 895
height = 580
clearance = 680
mass_kg = 1180
camera_dist = 2720
bone_count = 28
steering_bone = 1
steering_axis = 0 -0.34 0.94
steering_max_deg = 340

[handling]
drive = rwd
top_speed = 285
reverse_speed = 58
accel = 6.8
brake = 9.6
handbrake = 6.2
coast = 0.46
aero_drag = 0.22
steer_deg = 30
steer_speed_drop = 0.56
grip = 1.18
offroad_grip = 0.0
handbrake_grip = 0.25
drift_assist = 0.65
abs = yes
susp_travel = 62
susp_stiff = 0.38
susp_damp = 0.36
roll_deg = 3.2
pitch_deg = 2.8
kerb_climb = 165

[engine]
timbre = turbo6
gears = 6
idle_rpm = 950
redline_rpm = 7800
turbo = 0.85
backfire = 0.72
horn = sport
volume = 0.95

[damage]
engine_hp = 160
fuel_hp = 80
steering_hp = 105
susp_hp = 110
tyre_hp = 45
door_glass_hp = 35
bumper_absorb = 0.40
cabin_protect = 0.48
can_burn = yes
can_explode = yes
fire_drain_rate = 1.9
roll_fire_sec = 3.8
burn_sec = 3.0
blast_radius = 4.6
blast_lift = 60
blast_damage = 520
smoulder_sec = 25
engine_pos = 0 -220 580
fuel_pos = 0 -210 -610

[wheel fl]
pos = -355 -144 545
radius = 144
rim_radius = 104
rim_bone = 2
tyre_bone = 3
steers = yes
driven = no

[wheel fr]
pos = 355 -144 545
radius = 144
rim_radius = 104
rim_bone = 4
tyre_bone = 5
steers = yes
driven = no

[wheel rl]
pos = -355 -144 -545
radius = 144
rim_radius = 104
rim_bone = 6
tyre_bone = 7
steers = no
driven = yes

[wheel rr]
pos = 355 -144 -545
radius = 144
rim_radius = 104
rim_bone = 8
tyre_bone = 9
steers = no
driven = yes

[door door_fl]
bone = 10
glass_bone = 11
kind = door
hinge = front
pivot = -408 -305 320
axis = 0 1 0
open_deg = 62
hp = 90
board_side = left

[door door_fr]
bone = 12
glass_bone = 13
kind = door
hinge = front
pivot = 408 -305 320
axis = 0 1 0
open_deg = -62
hp = 90
board_side = right

[door bonnet]
bone = 14
kind = bonnet
hinge = rear
pivot = 0 -355 370
axis = 1 0 0
open_deg = 45
hp = 90

[door boot]
bone = 15
glass_bone = 16
kind = hatch
hinge = lift
pivot = 0 -555 -285
axis = 1 0 0
open_deg = -60
hp = 90

[seat driver]
rider_set = car_pdp
pos = 175 -205 15
door = door_fr
alt_door = door_fl
entry_x = 805
entry_z = 30
clip_enter_r = aldwych.enter.right
clip_enter_l = aldwych.enter.left
clip_drive = aldwych.steer
clip_bail_r = bail.car.right
clip_bail_l = bail.car.left
enter_ticks = 34

[part bumper_f]
bone = 17
zone = front
kind = bumper
hp = 95

[part bumper_r]
bone = 18
zone = rear
kind = bumper
hp = 95

[part wing_fl]
bone = 19
zone = fl
kind = wing
hp = 85

[part wing_fr]
bone = 20
zone = fr
kind = wing
hp = 85

[part glass_front]
bone = 21
alt_bone = 22
zone = front
kind = glass_front
hp = 55
detachable = no

[light fl]
bone = 23
pos = -310 -255 875
kind = headlight
hp = 35

[light fr]
bone = 24
pos = 310 -255 875
kind = headlight
hp = 35

[light rl]
bone = 25
pos = -320 -275 -880
kind = taillight
hp = 35

[light rr]
bone = 26
pos = 320 -275 -880
kind = taillight
hp = 35

[part roof_extra]
bone = 27
zone = roof
kind = roof_extra
hp = 45

[livery midnight]
name = Metallic Midnight Blue
paint = 28 48 92
show_extra = no
weight = 40

[livery signal_red]
name = Signal Red
paint = 178 28 32
show_extra = no
weight = 35

[livery champagne]
name = Champagne Silver
paint = 192 186 172
show_extra = no
weight = 25

[spawn esplanade_evening]
at = 167.00 188.50 2560 180
room = 153
hours = 18 2
weather = any
owner_npc = yes

[spawn clock_square_evening]
at = 133.00 156.75 2560 90
room = 142
hours = 18 2
weather = any
owner_npc = yes

[spawn inn_evening]
at = 4.50 162.60 2560 90
room = 198
hours = 19 1
weather = dry
owner_npc = yes

[vehicle aldwych_special]
base_def = aldwych_gt
name = Aldwych Special
rarity = one_off
value = 5500
hotwire_sec = 4.0

[body]
mass_kg = 1110

[handling]
top_speed = 310
accel = 7.6
brake = 10.5
grip = 1.28
susp_stiff = 0.44
roll_deg = 2.4
kerb_climb = 155

[engine]
turbo = 1.0
backfire = 0.90

[livery night_meet_gold]
name = Night Meet Green & Gold
paint = 18 76 46
roof_paint = 212 174 68
show_extra = yes
weight = 100

[spawn night_meet]
at = 45.00 447.20 2560 113
room = 197
hours = 22 2
weather = clear
livery = night_meet_gold
owner_npc = yes
)VEH";

const char* kLegacyVeh = R"VEH(
[vehicle bus]
name = Double-Decker Bus
level = 0
object = 138
archetype = heavy
rarity = common
value = 1800
traffic_role = bus

[body]
half_width = 484
front = 1378
rear = 1378
height = 1667
clearance = 1710
mass_kg = 11500
bone_count = 3

[handling]
drive = rwd
top_speed = 146
reverse_speed = 32
accel = 2.1
brake = 4.6
handbrake = 4.2
coast = 0.55
aero_drag = 0.34
steer_deg = 44
steer_speed_drop = 0.45
grip = 0.82
abs = no
susp_travel = 95
susp_stiff = 0.24
susp_damp = 0.36
kerb_climb = 200

[engine]
timbre = bus_diesel
gears = 4
idle_rpm = 600
redline_rpm = 3400
horn = air_horn

[damage]
engine_hp = 380
fuel_hp = 180
tyre_hp = 110
fire_drain_rate = 0.9
burn_sec = 5.5
blast_radius = 5.5
blast_lift = 25

[wheel fl]
pos = -430 -156 870
radius = 156
rim_bone = 0
tyre_bone = 0
steers = yes
driven = no

[wheel fr]
pos = 430 -156 870
radius = 156
rim_bone = 0
tyre_bone = 0
steers = yes
driven = no

[wheel rl]
pos = -430 -156 -870
radius = 156
rim_bone = 0
tyre_bone = 0
steers = no
driven = yes

[wheel rr]
pos = 430 -156 -870
radius = 156
rim_bone = 0
tyre_bone = 0
steers = no
driven = yes

[vehicle motorbike]
name = Cafe Racer
level = 0
object = 182
archetype = two_wheel
rarity = uncommon
value = 950

[body]
half_width = 170
front = 493
rear = 493
height = 620
clearance = 760
mass_kg = 210
bone_count = 6

[handling]
drive = two_wheel
top_speed = 235
reverse_speed = 24
accel = 6.2
brake = 8.0
handbrake = 4.5
coast = 0.50
aero_drag = 0.26
steer_deg = 28
steer_speed_drop = 0.48
grip = 1.05
susp_travel = 75
susp_stiff = 0.30
susp_damp = 0.34
lean_max_deg = 39
kerb_climb = 280

[engine]
timbre = twin_bike
gears = 5
idle_rpm = 1000
redline_rpm = 7200
backfire = 0.45
horn = bike_beep

[damage]
engine_hp = 110
fuel_hp = 55
tyre_hp = 38
fire_drain_rate = 2.4
burn_sec = 2.2
blast_radius = 2.5
blast_lift = 70

[wheel front]
pos = 0 -145 322
radius = 145
rim_bone = 2
tyre_bone = -1
steers = yes
driven = no

[wheel rear]
pos = 0 -145 -322
radius = 145
rim_bone = 3
tyre_bone = -1
steers = no
driven = yes

[vehicle bicycle]
name = Touring Roadster
level = 0
object = 118
archetype = pedal
rarity = common
value = 180

[body]
half_width = 135
front = 372
rear = 372
height = 600
clearance = 720
mass_kg = 16
bone_count = 4
crank_bone = 1

[handling]
drive = pedal
top_speed = 88
reverse_speed = 10
accel = 2.2
brake = 5.0
handbrake = 0
coast = 0.68
aero_drag = 0.24
steer_deg = 34
steer_speed_drop = 0.40
grip = 0.90
susp_travel = 36
susp_stiff = 0.36
susp_damp = 0.38
lean_max_deg = 26
hop_impulse = 68
hop_charge_ticks = 18
kerb_climb = 160

[engine]
timbre = pedal_silent
gears = 1
idle_rpm = 60
redline_rpm = 180
horn = cycle_bell

[wheel front]
pos = 0 -120 223
radius = 120
rim_bone = 2
tyre_bone = -1
steers = yes
driven = no

[wheel rear]
pos = 0 -120 -223
radius = 120
rim_bone = 3
tyre_bone = -1
steers = no
driven = yes
)VEH";

struct TestWorld : WorldQuery {
    Surface surf = Surface::Asphalt;
    float wet = 0.f, snow = 0.f;
    float base_floor = 2560.f;
    float base_ceiling = -32000.f;
    bool swimmable = false;
    bool split_wet_left = false; // left x < 0 is wet, right x >= 0 is dry
    float drop_z_lt = -1e9f;     // floor drops +1024 for z < drop_z_lt
    float low_ceil_z0 = 1e9f, low_ceil_y = -32000.f;
    float bump_z0 = 1e9f, bump_z1 = 1e9f, bump_h = 0.f;
    // Optional curved corridor walls for bus turn test
    bool arc_corridor = false;
    float arc_cx = 1945.f, arc_r_in = 1050.f, arc_r_out = 2850.f;

    struct Post { float x, z, r; int inst; float mass; };
    std::vector<Post> posts;
    struct BoxSolid { float x0, z0, x1, z1; int inst; float mass; };
    std::vector<BoxSolid> boxes;

    int at_calls = 0;
    int solid_calls = 0;
    int last_solid_inst = -1;
    Vec3 solid_normal_sum{};
    int solid_normal_cnt = 0;

    void reset_contact_accum() {
        last_solid_inst = -1;
        solid_normal_sum = {};
        solid_normal_cnt = 0;
    }
    Vec3 avg_solid_normal() const {
        if (solid_normal_cnt <= 0) return {0.f, 0.f, -1.f};
        const float len = std::hypot(solid_normal_sum.x, solid_normal_sum.z);
        if (len < 1e-4f) return {0.f, 0.f, -1.f};
        return {solid_normal_sum.x / len, 0.f, solid_normal_sum.z / len};
    }

    GroundSample at(float x, float, float z) override {
        ++at_calls;
        GroundSample g{};
        g.floor = base_floor;
        g.ceiling = base_ceiling;
        if (z < drop_z_lt) g.floor += 1024.f;
        if (z >= low_ceil_z0) g.ceiling = low_ceil_y;
        if (z >= bump_z0 && z <= bump_z1) g.floor -= bump_h;
        if (arc_corridor) {
            const float r = std::hypot(arc_cx - x, z);
            if (r < arc_r_in || r > arc_r_out) g.wall = true;
        }
        g.surface = surf;
        g.wet = split_wet_left ? (x < 0.f ? 1.0f : 0.0f) : wet;
        g.snow = snow;
        g.swimmable_water = swimmable;
        return g;
    }

    bool solid(float x, float, float z, float* dx, float* dz,
               int* hit_instance, Vec3* normal, float* other_mass) override {
        ++solid_calls;
        for (const Post& p : posts) {
            const float ex = x - p.x, ez = z - p.z;
            const float d = std::hypot(ex, ez);
            if (d >= p.r) continue;
            const float nx = (d > 1e-3f) ? (ex / d) : 0.f;
            const float nz = (d > 1e-3f) ? (ez / d) : -1.f;
            if (dx) *dx = nx * (p.r - d);
            if (dz) *dz = nz * (p.r - d);
            if (hit_instance) *hit_instance = p.inst;
            if (normal) *normal = {nx, 0.f, nz};
            if (other_mass) *other_mass = p.mass;
            last_solid_inst = p.inst;
            solid_normal_sum.x += nx; solid_normal_sum.z += nz; ++solid_normal_cnt;
            return true;
        }
        for (const BoxSolid& b : boxes) {
            if (x < b.x0 || x > b.x1 || z < b.z0 || z > b.z1) continue;
            const float d_l = x - b.x0, d_r = b.x1 - x, d_b = z - b.z0, d_t = b.z1 - z;
            float ox = 0.f, oz = 0.f, nx = 0.f, nz = 0.f;
            const float m = std::min(std::min(d_l, d_r), std::min(d_b, d_t));
            if (m == d_b)      { oz = -d_b; nz = -1.f; }
            else if (m == d_t) { oz =  d_t; nz =  1.f; }
            else if (m == d_l) { ox = -d_l; nx = -1.f; }
            else               { ox =  d_r; nx =  1.f; }
            if (dx) *dx = ox;
            if (dz) *dz = oz;
            if (hit_instance) *hit_instance = b.inst;
            if (normal) *normal = {nx, 0.f, nz};
            if (other_mass) *other_mass = b.mass;
            last_solid_inst = b.inst;
            solid_normal_sum.x += nx; solid_normal_sum.z += nz; ++solid_normal_cnt;
            return true;
        }
        return false;
    }
};

// Measures FINAL steady-state speed (not peak, without refilling nitrous)
float measure_steady_speed(const VehicleDef& def, Surface surf, const UpgradeLevels& upg = {},
                           float slipstream = 0.f, int ticks = 500) {
    TestWorld w;
    w.surf = surf;
    SimState s;
    place(s, w, def, 0.f, 2560.f, 0.f, 0.f);
    DriveEffects fx;
    Input in{};
    in.gas = 1.f;
    for (int i = 0; i < ticks; ++i) {
        step(s, in, w, def, upg, fx, slipstream, 1.f);
        if (!sane_sim(s)) return -1.f;
    }
    return s.speed;
}

float measure_stop_distance(const VehicleDef& def, const UpgradeLevels& upg, float start_speed,
                            bool* saw_abs, bool* saw_lock, float* max_front_slip, float* front_spin_delta = nullptr) {
    TestWorld w;
    SimState s;
    place(s, w, def, 0.f, 2560.f, 0.f, 0.f);
    s.speed = start_speed;
    s.vz = start_speed;
    DriveEffects fx;
    Input in{};
    in.brake = 1.f;
    if (saw_abs) *saw_abs = false;
    if (saw_lock) *saw_lock = false;
    if (max_front_slip) *max_front_slip = 0.f;
    const float spin0 = s.wheel_spin[0];
    for (int i = 0; i < 200 && s.speed > 0.5f; ++i) {
        step(s, in, w, def, upg, fx, 0.f, 1.f);
        if (saw_abs && s.abs_active) *saw_abs = true;
        if (saw_lock && s.locked_brakes) *saw_lock = true;
        if (max_front_slip) *max_front_slip = std::max(*max_front_slip, s.wheel_slip[0]);
    }
    if (front_spin_delta) *front_spin_delta = s.wheel_spin[0] - spin0;
    return s.z;
}

void suite_parser(DefBank& bank) {
    std::printf("Suite 1: Parser & Inheritance\n");

    const bool p1 = parse_vehicle_text("westborough.vehicle", kWestboroughVeh, bank);
    const bool p2 = parse_vehicle_text("moorland90.vehicle", kMoorlandVeh, bank);
    const bool p3 = parse_vehicle_text("aldwych_gt.vehicle", kAldwychVeh, bank);
    const bool p4 = parse_vehicle_text("legacy.vehicle", kLegacyVeh, bank);
    const bool rv = resolve_and_validate(bank);

    check(p1 && p2 && p3 && p4 && rv && bank.problems.empty(), "parse & validate all Wave-1 + legacy vehicles cleanly");
    check(bank.defs.size() == 8, "all 8 definitions loaded");

    const VehicleDef* wend = bank.find("wendover");
    const VehicleDef* taxi = bank.find("wendover_taxi");
    const VehicleDef* moor = bank.find("moorland90");
    const VehicleDef* gt   = bank.find("aldwych_gt");
    const VehicleDef* spec = bank.find("aldwych_special");
    check(wend && taxi && moor && gt && spec, "all 5 Wave-1 vehicle defs found by id");

    if (wend && taxi) {
        check(wend->livery_count == 5 && taxi->livery_count == 1 && std::strcmp(taxi->liveries[0].id, "hackney") == 0,
              "wendover_taxi replaces civilian liveries with hackney livery");
        check(taxi->liveries[0].has_roof_paint && taxi->liveries[0].show_extra,
              "hackney livery preserves roof_paint and show_extra");
        check(taxi->object_id == 137 && taxi->wreck_object_id == 58 && std::fabs(taxi->body.mass_kg - 1440.f) < 0.1f,
              "wendover_taxi overrides object/mass while inheriting wreck_object");
        check(taxi->wheel_count == 4 && taxi->door_count == 6 && taxi->part_count == 7 && taxi->light_count == 5,
              "wendover_taxi inherits wheels/doors and appends roof_extra + taxi_sign light");
        check(taxi->seat_count == 1 && taxi->seats[0].anim_enter_r == 1216 && taxi->seats[0].anim_drive == 1217 &&
              std::strcmp(taxi->seats[0].door, "door_fr") == 0 && std::strcmp(taxi->seats[0].clip_bail_r, "bail.car.right") == 0,
              "wendover_taxi merges [seat driver] anim overrides while preserving parent door & bail clips");

        const uint32_t mask = wend->body_bone_mask();
        check((mask & (1u << 0)) != 0 && (mask & (1u << 10)) != 0 && (mask & (1u << 20)) != 0,
              "body_bone_mask includes chassis, doors, bumpers");
        check((mask & (1u << 1)) == 0 && (mask & (1u << 2)) == 0 && (mask & (1u << 3)) == 0 &&
              (mask & (1u << 11)) == 0 && (mask & (1u << 24)) == 0 && (mask & (1u << 27)) == 0,
              "body_bone_mask excludes steering, wheels, glass, and lights");
    }

    if (gt && spec) {
        check(gt->spawn_count == 3 && spec->spawn_count == 1 && std::strcmp(spec->spawns[0].id, "night_meet") == 0,
              "aldwych_special replaces ordinary GT spawns with night_meet");
        check(gt->livery_count == 3 && spec->livery_count == 1 && std::strcmp(spec->liveries[0].id, "night_meet_gold") == 0,
              "aldwych_special replaces ordinary GT liveries with night_meet_gold");
        check(spec->object_id == 119 && spec->wreck_object_id == 60 && spec->rarity == Rarity::OneOff &&
              spec->alarm && std::fabs(spec->handling.top_speed - 310.f) < 0.1f && std::fabs(spec->engine.turbo - 1.0f) < 0.01f,
              "aldwych_special inherits object/wreck/alarm and overrides top_speed/turbo/rarity");
        check(bank.by_object(119, 0) == gt, "by_object(119) returns primary definition");
    }

    // Locale filename exclusion & overlay
    check(!is_locale_vehicle_filename("westborough.vehicle") &&
          !is_locale_vehicle_filename("1\\trr_vehicles\\aldwych_gt.vehicle") &&
          !is_locale_vehicle_filename("westborough.txt"),
          "is_locale_vehicle_filename rejects base .vehicle and non-.vehicle files");
    check(is_locale_vehicle_filename("westborough.ko.vehicle") &&
          is_locale_vehicle_filename("1\\trr_vehicles\\aldwych_gt.de.vehicle"),
          "is_locale_vehicle_filename detects *.<lang>.vehicle overlays");

    {
        DefBank loc = bank;
        const char* de_loc =
            "[vehicle wendover]\n"
            "name = Wendover 2000 Limousine\n"
            "[livery navy]\n"
            "name = Mitternachtsblau\n";
        check(apply_vehicle_locale("westborough.de.vehicle", de_loc, loc), "apply_vehicle_locale succeeds");
        const VehicleDef* w = loc.find("wendover");
        check(w && std::strcmp(w->name, "Wendover 2000 Limousine") == 0 &&
              std::strcmp(w->liveries[0].name, "Mitternachtsblau") == 0 &&
              std::fabs(w->handling.top_speed - 220.f) < 0.1f,
              "locale overlay updates display names without changing physics");
    }

    // F1: Iterative inheritance (200-deep chain passes stack-free) & 3000-def file fails budget cleanly
    {
        std::string deep;
        for (int i = 0; i < 199; ++i) {
            deep += "[vehicle v" + std::to_string(i) + "]\nbase_def = v" + std::to_string(i + 1) + "\n";
        }
        deep += "[vehicle v199]\nobject = 155\n[handling]\ntop_speed = 195\n";
        DefBank db;
        check(parse_vehicle_text("deep.vehicle", deep, db) && resolve_and_validate(db) &&
              db.defs.size() == 200 && std::fabs(db.find("v0")->handling.top_speed - 195.f) < 0.1f,
              "F1: iterative base_def resolves 200-deep chain stack-safely");

        std::string huge;
        for (int i = 0; i < 3000; ++i) {
            huge += "[vehicle h" + std::to_string(i) + "]\nbase_def = h" + std::to_string(i + 1) + "\n";
        }
        huge += "[vehicle h3000]\nobject = 155\n";
        DefBank hb;
        const bool hp = parse_vehicle_text("huge.vehicle", huge, hb);
        const bool hr = resolve_and_validate(hb);
        check(!hp && !hr && hb.defs.empty() && !hb.problems.empty() && hb.problems.size() <= 257,
              "F1: 3000-def chain fails budget cleanly with bounded memory and diagnostics");
    }

    // F2: Physical range validator rejects steer_speed_drop=-1, reverse_speed=-48, 1e38 mass, 2e38 HP, fire_drain=0
    {
        const char* bad_nums =
            "[vehicle b_sdrop]\nobject = 150\n[handling]\nsteer_speed_drop = -1\n"
            "[vehicle b_rev]\nobject = 151\n[handling]\nreverse_speed = -48\n"
            "[vehicle b_mass]\nobject = 152\n[body]\nmass_kg = 1e38\n"
            "[vehicle b_hp]\nobject = 153\n[damage]\nengine_hp = 2e38\n"
            "[vehicle b_drag]\nobject = 154\n[handling]\naero_drag = 0\n"
            "[vehicle b_drain]\nobject = 155\n[damage]\nfire_drain_rate = 0\n";
        DefBank nb;
        parse_vehicle_text("badnums.vehicle", bad_nums, nb);
        const bool ok = resolve_and_validate(nb);
        check(!ok && nb.defs.empty() && nb.problems.size() >= 6,
              "F2: validator rejects negative steer_speed_drop/reverse_speed, 1e38 mass/HP, zero drag/drain");
    }

    // F5: Mixed good/bad candidate fails reload commit (preserving good survivors) while warning-only succeeds
    {
        DefBank live = bank;
        DefBank mixed;
        const char* mixed_txt =
            "[vehicle ok_edge]\nobject = 189\n"
            "[vehicle bad_obj]\nobject = 190\n"
            "[vehicle bad_wreck]\nobject = 150\nwreck_object = 190\n";
        parse_vehicle_text("mixed_obj.vehicle", mixed_txt, mixed);
        const bool ok_mixed = resolve_and_validate(mixed);
        if (ok_mixed) live = mixed;
        check(!ok_mixed && mixed.defs.size() == 1 && mixed.find("ok_edge") != nullptr &&
              mixed.find("bad_obj") == nullptr && live.defs.size() == 8,
              "F5: mixed good/bad candidate preserves survivor for diagnostics but refuses partial reload commit");

        DefBank warn_only;
        const char* warn_txt = "[vehicle warn_car]\nobject = 152\nunknown_future_key = 42\n";
        const bool wp = parse_vehicle_text("warn.vehicle", warn_txt, warn_only);
        const bool wr = resolve_and_validate(warn_only);
        check(wp && wr && warn_only.defs.size() == 1 && !warn_only.problems.empty(),
              "F5: warning-only candidate parses true, resolves true, and collects warning");

        DefBank diag;
        const char* diag_txt =
            "[vehicle dup]\nobject = 150\n[vehicle dup]\nobject = 151\n"
            "[vehicle cyc1]\nbase_def = cyc2\nobject = 152\n[vehicle cyc2]\nbase_def = cyc1\nobject = 153\n"
            "[vehicle nobase]\nbase_def = missing_parent\nobject = 154\n";
        parse_vehicle_text("diag.vehicle", diag_txt, diag);
        const bool dr = resolve_and_validate(diag);
        bool all_have_loc = !diag.problems.empty();
        for (const std::string& m : diag.problems) {
            if (m.find("diag.vehicle:") == std::string::npos) all_have_loc = false;
        }
        check(!dr && all_have_loc, "F5: duplicate ID, missing base, and cycle errors include file:line");
    }

    // F6: Copy/move before resolve, double resolve, moved fatal NaN bank, and missing-metadata base_def rejection
    {
        const char* inh_txt =
            "[vehicle p]\nobject = 160\n[damage]\nburn_sec = 3.0\n"
            "[wheel fl]\npos = -300 -150 500\nradius = 150\n[wheel fr]\npos = 300 -150 500\nradius = 150\n"
            "[wheel rl]\npos = -300 -150 -500\nradius = 150\n[wheel rr]\npos = 300 -150 -500\nradius = 150\n"
            "[vehicle c]\nbase_def = p\nobject = 161\n[damage]\nburn_sec = 6.0\n[wheel fl]\nradius = 170\n";
        DefBank orig;
        parse_vehicle_text("copy_test.vehicle", inh_txt, orig);
        DefBank copy = orig;
        check(resolve_and_validate(copy) && std::fabs(copy.find("c")->damage.burn_sec - 6.0f) < 0.01f &&
              std::fabs(copy.find("c")->wheels[0].radius - 170.f) < 0.01f,
              "F6: copied DefBank before resolve preserves high-bit and wheel overrides");
        check(resolve_and_validate(orig) && std::fabs(orig.find("c")->damage.burn_sec - 6.0f) < 0.01f,
              "F6: resolving original after copy still applies all overrides");
        check(resolve_and_validate(orig) && std::fabs(orig.find("c")->damage.burn_sec - 6.0f) < 0.01f &&
              std::fabs(orig.find("c")->wheels[0].radius - 170.f) < 0.01f,
              "F6: resolving original a second time stays idempotent");

        DefBank nan_b;
        parse_vehicle_text("nanmove.vehicle", "[vehicle bad]\nobject = 162\n[handling]\naccel = nan\n", nan_b);
        DefBank moved = std::move(nan_b);
        check(!resolve_and_validate(moved) && moved.defs.empty(),
              "F6: moving bank with accel=NaN still rejects the bad definition");

        DefBank manual;
        VehicleDef p_m{}, c_m{};
        std::memcpy(p_m.id, "mp", 3); p_m.object_id = 165;
        std::memcpy(c_m.id, "mc", 3); std::memcpy(c_m.base_def, "mp", 3); c_m.object_id = 166;
        manual.defs.push_back(p_m); manual.defs.push_back(c_m);
        check(!resolve_and_validate(manual) && manual.find("mc") == nullptr,
              "F6: missing parse metadata rejects base_def merge instead of reconstructing from 64 bits");
    }

    // F7: Malformed [vehicle] never mutates previous vehicle; failed locale [livery missing] never renames vehicle
    {
        DefBank mb;
        const char* txt =
            "[vehicle alpha]\nobject = 170\n[handling]\ntop_speed = 200\n"
            "[vehicle]\n[handling]\ntop_speed = 800\n";
        parse_vehicle_text("malformed.vehicle", txt, mb);
        resolve_and_validate(mb);
        const VehicleDef* a = mb.find("alpha");
        check(a && std::fabs(a->handling.top_speed - 200.f) < 0.1f,
              "F7: bare [vehicle] invalidates active target so [handling] cannot edit previous vehicle");

        DefBank lb = bank;
        const char* bad_loc = "[vehicle wendover]\n[livery missing_livery]\nname = WrongPaint\n";
        const bool lok = apply_vehicle_locale("bad.de.vehicle", bad_loc, lb);
        check(!lok && std::strcmp(lb.find("wendover")->name, "Wendover 2000") == 0,
              "F7: failed locale [livery missing] ignores subsequent name instead of renaming vehicle");
    }

    // F8: Overlong IDs, embedded NUL, duplicate scalar warning, bad door/livery refs, incomplete wheels, UTF-8 display
    {
        DefBank ob;
        const char* trunc_w =
            "[vehicle wtrunc]\nobject = 171\n"
            "[wheel abcdefg1]\npos = -300 -140 500\n[wheel abcdefg2]\npos = 300 -140 500\n";
        check(!parse_vehicle_text("trunc.vehicle", trunc_w, ob) && !resolve_and_validate(ob),
              "F8: overlong wheel IDs rejected before truncation");

        DefBank nulb;
        std::string with_nul = "[vehicle nulv]\nobject = 172\n[handling]\ntop_speed = 100";
        with_nul.push_back('\0');
        with_nul += "junk\n";
        check(!parse_vehicle_text("nul.vehicle", with_nul, nulb),
              "F8: embedded NUL byte rejected cleanly");

        DefBank incw;
        const char* one_wheel =
            "[vehicle onew]\nobject = 173\narchetype = car\n[wheel fl]\npos = -300 -140 500\n";
        parse_vehicle_text("onew.vehicle", one_wheel, incw);
        check(!resolve_and_validate(incw) && incw.defs.empty(),
              "F8: 1-wheel car rejected as incomplete wheel set");

        DefBank badref;
        const char* ref_txt =
            "[vehicle refcar]\nobject = 174\n[seat driver]\ndoor = ghost_door\n"
            "[spawn s0]\nat = 1 1 2560 0\nlivery = ghost_liv\n";
        parse_vehicle_text("ref.vehicle", ref_txt, badref);
        check(!resolve_and_validate(badref) && badref.defs.empty(),
              "F8: unknown seat.door and spawn.livery references rejected after inheritance");

        // UTF-8 safe display name truncation & duplicate scalar warning
        DefBank u8b;
        std::string u8 = "[vehicle u8car]\nobject = 175\nname = ";
        for (int i = 0; i < 20; ++i) u8 += "\xEA\xB0\x80"; // 60 bytes of 3-byte Hangul U+AC00
        u8 += "\n[handling]\ntop_speed = 180\ntop_speed = 190\n";
        check(parse_vehicle_text("u8.vehicle", u8, u8b) && resolve_and_validate(u8b),
              "F8: UTF-8 display truncation and duplicate scalar warning stay non-fatal");
        const VehicleDef* u8v = u8b.find("u8car");
        const size_t u8_len = u8v ? std::strlen(u8v->name) : 0;
        check(u8_len == 45 && u8b.problems.size() >= 2,
              "F8: 3-byte UTF-8 name truncates cleanly on code-point boundary (45 bytes, not 47)");
    }

    // inherit_liveries=yes & inherit_spawns=yes
    {
        DefBank inh;
        const char* txt =
            "[vehicle parent_v]\nobject = 160\n[livery a]\nname = A\npaint = 10 20 30\n[spawn s1]\nat = 10 10 2560 0\nroom = 1\n"
            "[vehicle child_v]\nbase_def = parent_v\nobject = 161\ninherit_liveries = yes\ninherit_spawns = yes\n"
            "[livery b]\nname = B\npaint = 40 50 60\n[spawn s2]\nat = 20 20 2560 90\nroom = 2\n";
        parse_vehicle_text("inherit.vehicle", txt, inh);
        check(resolve_and_validate(inh) && inh.find("child_v") != nullptr &&
              inh.find("child_v")->livery_count == 2 && inh.find("child_v")->spawn_count == 2,
              "inherit_liveries=yes and inherit_spawns=yes append child entries onto parent");
    }
}

void suite_sim(const DefBank& bank) {
    std::printf("Suite 2: Handling, Normalized Drag, Positive Damping & Upgrades\n");

    const VehicleDef& wend = *bank.find("wendover");
    const VehicleDef& taxi = *bank.find("wendover_taxi");
    const VehicleDef& moor = *bank.find("moorland90");
    const VehicleDef& gt   = *bank.find("aldwych_gt");
    const VehicleDef& spec = *bank.find("aldwych_special");
    const VehicleDef& bus  = *bank.find("bus");
    const VehicleDef& bike = *bank.find("motorbike");
    const VehicleDef& cyc  = *bank.find("bicycle");

    // 1. Steady-state achieved top speeds within +/-5% of spec on flat asphalt (F31: final speed, not peak)
    const VehicleDef* all[] = {&wend, &taxi, &moor, &gt, &spec, &bus, &bike, &cyc};
    bool all_tops_ok = true;
    for (const VehicleDef* d : all) {
        const float v = measure_steady_speed(*d, Surface::Asphalt);
        const float err = std::fabs(v - d->handling.top_speed) / d->handling.top_speed;
        if (err > 0.05f) {
            std::printf("    steady speed mismatch %s: got %.2f expected %.2f (err %.1f%%)\n",
                        d->id, v, d->handling.top_speed, err * 100.f);
            all_tops_ok = false;
        }
    }
    check(all_tops_ok, "all 8 vehicles settle to steady-state top_speed within +/-5% on flat asphalt");

    // Full lock must actually change heading, without braking a powered
    // vehicle to a crawl. Wet roads still need a wider turning circle.
    bool carries_speed = true, wet_arc = true, lift_off = true;
    for (const VehicleDef* d : all) {
        if (d->archetype == Archetype::Pedal) continue;
        for (float side : {-1.f, 1.f}) {
            float dry_angle = 0;
            for (int mode = 0; mode < 3; ++mode) {
                TestWorld w;
                if (mode == 1) w.wet = 1;
                SimState s;
                DriveEffects fx;
                Input in{};
                in.gas = 1;
                place(s,w,*d,0,2560,0,0);
                for (int t=0; t<165; ++t) step(s,in,w,*d,{},fx,0,1);
                const float entry = s.speed;
                in.steer = side;
                if (mode == 2) in.gas = 0;
                float turn = 0;
                for (int t=0; t<60; ++t) {
                    const float yaw = s.yaw;
                    step(s,in,w,*d,{},fx,0,1);
                    turn += side * wrap_angle(s.yaw-yaw);
                    if (mode == 0) carries_speed &= s.speed > .78f*entry && s.speed < 1.04f*entry;
                }
                if (mode == 0) {
                    dry_angle = turn;
                    carries_speed &= turn >= 1.57f;
                } else if (mode == 1) wet_arc &= turn > 1.f && turn < dry_angle * .96f;
                else lift_off &= s.speed < .88f*entry;
            }
        }
    }
    check(carries_speed, "all powered vehicles carry speed through left and right bends");
    check(wet_arc, "wet roads widen the full-lock turn for each powered vehicle");
    check(lift_off, "lifting in a bend still sheds speed");


    {
        // The church drive rises two clicks per cell, then one at the crest.
        struct Driveway : TestWorld {
            GroundSample at(float x, float y, float z) override {
                auto g = TestWorld::at(x,y,z);
                g.floor -= std::max(0.f,std::min(2560.f,z*.5f))
                         + std::max(0.f,std::min(256.f,(z-5120.f)*.25f));
                return g;
            }
        } w;
        Input gas{};
        gas.gas = 1;
        for (float start : {-2560.f, 325.f, 1700.f}) {
            SimState s;
            place(s,w,wend,0,2560,start,0);
            float slowest = 0.f;
            for (int t=0; t<150 && s.z<7200; ++t) {
                step(s,gas,w,wend,{},{},0,1);
                slowest = std::min(slowest,s.speed);
            }
            check(s.z >= 7200 && slowest > -3 && s.speed > 35 && std::fabs(s.y+256)<90,
                  "church driveway: climb from street or restart on ramp without rolling back");
        }
    }
    // Shoulder the load under power without interpreting squat as a hill.
    {
        bool planted = true, punch = true;
        int lost_contacts = 0;
        for (const VehicleDef* d : all) {
            if (d->archetype != Archetype::Car) continue;
            TestWorld w;
            SimState s;
            DriveEffects fx;
            Input in{};
            in.gas = 1;
            place(s,w,*d,0,2560,0,0);
            float nose = 0;
            for (int t=1; t<=90; ++t) {
                step(s,in,w,*d,{},fx,0,1);
                nose = std::max(nose, s.pitch);
                if (t==30) punch &= s.speed > d->handling.top_speed * .48f;
                for (int k=0; k<4; ++k) {
                    if (!s.wheel_ground[k]) ++lost_contacts;
                }
            }
            planted &= nose > .008f && nose < .06f;
        }
        check(punch, "stock cars pass 48 percent of top speed in the first second");
        check(planted && lost_contacts == 0, "full-throttle pitch settles without unloading a wheel on level asphalt");
    }
    {
        struct Grade : TestWorld {
            float slope = 0;
            GroundSample at(float x, float y, float z) override {
                auto g = TestWorld::at(x,y,z);
                g.floor -= slope*z;
                return g;
            }
        } w;
        auto coast = [&](float slope) {
            w.slope = slope;
            SimState s;
            place(s,w,wend,0,2560,0,0);
            s.vz = s.speed = 115.f;
            step(s,{},w,wend,{},{},0,1);
            return s.speed;
        };
        const float flat = coast(0);
        check(coast(.08f) < flat-.20f && coast(-.08f) > flat+.20f,
              "gravity still follows the road on climbs and descents");
    }
    {
        TestWorld w;
        SimState s;
        place(s,w,wend,0,2560,0,0);
        s.vz = s.speed = 180.f;
        Input in{};
        in.gas = 1;
        float slide = 0, exit_yaw = 0;
        for (int t=0; t<48; ++t) {
            in.handbrake = t < 8;
            in.steer = t < 14 ? 1.f : 0.f;
            step(s,in,w,wend,{},{},0,1);
            if (t==7) slide = std::fabs(s.vx*std::cos(s.yaw) - s.vz*std::sin(s.yaw));
            if (t==27) exit_yaw = s.yaw;
        }
        check(slide > 20.f && s.speed > 170.f && std::fabs(wrap_angle(s.yaw-exit_yaw)) < .018f,
              "handbrake starts a slide and neutral steering recovers without residual yaw");
    }

    // F18: Coast-down matches docs/VEHICLES.md:153 (0.55 + 4.4 * 0.85 * 0.25 = 1.485 u/t)
    {
        TestWorld w; SimState s; DriveEffects fx;
        place(s, w, wend, 0, 2560, 0, 0);
        s.speed = 220.f; s.vz = 220.f; s.gear = 5;
        step(s, Input{}, w, wend, {}, fx, 0.f, 1.f);
        const float loss = 220.f - s.speed;
        check(std::fabs(loss - 1.485f) < 0.08f, "F18: coast lift-off from 220 loses ~1.485 u/t as specified");
    }

    // Slipstream gives extra steady top speed
    const float v_solo = measure_steady_speed(wend, Surface::Asphalt, {}, 0.f);
    const float v_slip = measure_steady_speed(wend, Surface::Asphalt, {}, 1.f);
    check(v_slip > v_solo * 1.02f, "slipstream reduces aero drag and raises steady top speed");

    // F2 runtime guards: unvalidated steer_speed_drop=-1, huge 1e38 masses, and NaN SimState
    {
        TestWorld w; SimState s; DriveEffects fx;
        VehicleDef bad_d = wend;
        bad_d.handling.top_speed = 100.f; bad_d.handling.coast = 0.f; bad_d.handling.steer_speed_drop = -1.f;
        place(s, w, bad_d, 0, 2560, 0, 0);
        s.speed = 100.f; s.vz = 100.f; s.gear = 5;
        Input go{}; go.gas = 1.f;
        step(s, go, w, bad_d, {}, fx, 0.f, 1.f);
        check(sane_sim(s), "F2: runtime clamps negative steer_speed_drop without producing NaN");

        SimState a{}, b{};
        a.vz = 100.f; a.speed = 100.f;
        resolve_vehicle_crash(a, 1e38f, b, 1e38f, {0, 0, 1});
        check(sane_sim(a) && sane_sim(b) && b.vz > 40.f, "F2: 1e38 mass collision stays finite via bounded double ratio");

        TestWorld w_nan; SimState s_nan;
        s_nan.x = std::numeric_limits<float>::quiet_NaN();
        step(s_nan, Input{}, w_nan, wend, {}, fx, 0.f, 1.f);
        check(w_nan.at_calls == 0 && w_nan.solid_calls == 0, "F2: non-finite SimState rejected before world queries");
    }

    // F3: 3-tick catch-up airborne landing at y=2500, vy=+140 never falls through floor
    {
        TestWorld w; SimState s; DriveEffects fx;
        place(s, w, wend, 0, 2560, 0, 0);
        s.y = 2500.f; s.vy = 140.f;
        for (int i = 0; i < 4; ++i) { s.wheel_ground[i] = false; s.wheel_comp[i] = 0.f; }
        step(s, Input{}, w, wend, {}, fx, 0.f, 3.f);
        const float first_land_vy = s.landed_vy;
        int extra_lands = 0;
        for (int i = 0; i < 30; ++i) {
            step(s, Input{}, w, wend, {}, fx, 0.f, 1.f);
            if (s.landed_vy > 14.f) ++extra_lands;
        }
        check(sane_sim(s) && std::fabs(s.y - 2560.f) < 6.f && std::fabs(s.vy) < 1.f &&
              first_land_vy >= 135.f && extra_lands == 0,
              "F3: 3-tick airborne drop at vy=+140 catches floor, settles at y=2560, and reports landing once");
    }

    // F4: Dynamic vehicle contact through real WorldQuery::solid + step() + resolve_vehicle_crash()
    {
        TestWorld w; SimState sa, sb; DriveEffects fx;
        place(sa, w, wend, 0.f, 2560.f, 0.f, 0.f);
        place(sb, w, wend, 0.f, 2560.f, 1860.f, 0.f); // near face of B at z = 1860 - 910 = 950
        sa.speed = 100.f; sa.vz = 100.f;
        w.boxes.push_back({-407.f, 950.f, 407.f, 2770.f, 77, wend.body.mass_kg});

        w.reset_contact_accum();
        step(sa, Input{}, w, wend, {}, fx, 0.f, 1.f);
        check(sa.crash_other_instance == 77 && sa.vz > 90.f && std::fabs(sa.crash_local.x) < 1.0f,
              "F4: dynamic contact preserves pre-impact velocity and averages centered face contact to x~0");

        const float p_before = wend.body.mass_kg * sa.vz + wend.body.mass_kg * sb.vz;
        // Pass A-to-B normal (negated averaged push-out normal from B's near face)
        const Vec3 avg_n = w.avg_solid_normal();
        const Vec3 normal_ab = sa.crash_normal;
        check(std::fabs(normal_ab.x + avg_n.x) < 0.001f && std::fabs(normal_ab.z + avg_n.z) < 0.001f,
              "F4: production solver uses the sampled face normal");
        resolve_vehicle_crash(sa, wend.body.mass_kg, sb, wend.body.mass_kg, normal_ab);
        const float p_after = wend.body.mass_kg * sa.vz + wend.body.mass_kg * sb.vz;
        check(std::fabs(p_before - p_after) < 1.f && sb.vz > 50.f && sa.vz < 50.f &&
              sa.crash_dv > 50.f && sb.crash_dv > 50.f,
              "F4: step() + callback + resolve_vehicle_crash transfers equal-mass momentum cleanly");
    }

    // Closing speed along the contact normal, independent of chassis
    // separation, step order, and the last impact on the other vehicle.
    {
        SimState a{}, b{};
        a.vz = 120.f; b.vz = 80.f;
        b.crash_dv = 90.f;
        const float rear = resolve_vehicle_crash(a, 1400.f, b, 1400.f, {0,0,1});
        check(std::fabs(rear - 24.f) < 0.001f && std::fabs(b.vz - 104.f) < 0.001f,
              "moving target: new rear-end impulse excludes the previous hit");
        check(resolve_vehicle_crash(a, 1400.f, b, 1400.f, {0,0,1}) == 0.f,
              "moving target: separating pair cannot repeat damage");
        a = {}; b = {};
        a.vz = 60.f; b.vz = -60.f;
        const float head = resolve_vehicle_crash(a, 1200.f, b, 2400.f, {0,0,1});
        check(std::fabs(head - 48.f) < 0.001f && std::fabs(a.crash_dv - 96.f) < 0.001f,
              "head on: heavier vehicle has the smaller speed change");
        a = {}; b = {};
        b.x = 800.f; b.z = 600.f;
        a.vz = 115.f; b.vz = 60.f;
        check(resolve_vehicle_crash(a, 1200.f, b, 1200.f, {1,0,0}) == 0.f,
              "offset sideswipe: parallel motion does not cause a frontal impact");
        a.vx = 50.f; a.crash_other_instance = 7;
        a.crash_local = {385.f,-220.f,650.f};
        b.crash_local = {0.f,-220.f,900.f};
        const float side = resolve_vehicle_crash(a, 1200.f, b, 1200.f, {1,0,0});
        check(std::fabs(side - 30.f) < 0.001f && b.vz == 60.f && a.vz == 115.f &&
              b.crash_local.x == -415.f && b.crash_local.z == 50.f,
              "side: preserve tangential motion and locate the struck panel");
    }

    // Paired single-variable ABS vs non-ABS test (F31: identical stock brakes, only def.handling.abs flipped)
    {
        VehicleDef wend_abs = wend; wend_abs.handling.abs = true;
        bool abs_y = false, lock_y = false, abs_n = false, lock_n = false;
        float slip_a = 0.f, slip_n = 0.f, spin_a = 0.f, spin_n = 0.f;
        const float d_noabs = measure_stop_distance(wend,     {}, 200.f, &abs_n, &lock_n, &slip_n, &spin_n);
        const float d_abs   = measure_stop_distance(wend_abs, {}, 200.f, &abs_y, &lock_y, &slip_a, &spin_a);
        UpgradeLevels u_b1{}; u_b1.brakes = 1;
        UpgradeLevels u_b2{}; u_b2.brakes = 2;
        const float d_b1 = measure_stop_distance(wend, u_b1, 200.f, nullptr, nullptr, nullptr);
        const float d_b2 = measure_stop_distance(wend, u_b2, 200.f, nullptr, nullptr, nullptr);
        check(lock_n && !abs_n && slip_n > 0.7f && spin_n < 1.5f,
              "F12/F31: non-ABS full brake locks front wheels (near-zero wheel spin) with high slip");
        check(abs_y && !lock_y && d_abs < d_noabs && spin_a > 5.f && d_b2 < d_b1,
              "F31: paired single-variable ABS stops shorter while keeping wheels rolling; carbon beats vented");
    }

    // Positive compression damping on bumps & downward drop
    {
        TestWorld w;
        w.bump_z0 = 400.f; w.bump_z1 = 12000.f; w.bump_h = 55.f;
        VehicleDef low_d = wend; low_d.handling.susp_damp = 0.06f;
        VehicleDef hi_d  = wend; hi_d.handling.susp_damp  = 0.55f;
        SimState sl, sh;
        place(sl, w, low_d, 0.f, 2560.f, 0.f, 0.f);
        place(sh, w, hi_d,  0.f, 2560.f, 0.f, 0.f);
        sl.vz = sh.vz = 90.f; sl.speed = sh.speed = 90.f;
        DriveEffects fx; Input in{}; in.gas = 0.35f;
        float osc_low = 0.f, osc_hi = 0.f;
        for (int i = 0; i < 60; ++i) {
            step(sl, in, w, low_d, {}, fx, 0.f, 1.f);
            step(sh, in, w, hi_d,  {}, fx, 0.f, 1.f);
            if (i >= 12) { osc_low += std::fabs(sl.vy); osc_hi += std::fabs(sh.vy); }
        }
        check(sane_sim(sl) && sane_sim(sh) && osc_hi < osc_low * 0.6f && std::fabs(sh.y - (2560.f - 55.f)) < 6.f,
              "positive compression damping damps bump oscillation cleanly and settles onto bump height");

        TestWorld flat; SimState dl, dh;
        place(dl, flat, low_d, 0.f, 2560.f, 0.f, 0.f);
        place(dh, flat, hi_d,  0.f, 2560.f, 0.f, 0.f);
        dl.vy = dh.vy = 24.f;
        float max_sink_low = 0.f, max_sink_hi = 0.f;
        for (int i = 0; i < 30; ++i) {
            step(dl, Input{}, flat, low_d, {}, fx, 0.f, 1.f);
            step(dh, Input{}, flat, hi_d,  {}, fx, 0.f, 1.f);
            max_sink_low = std::max(max_sink_low, dl.y - 2560.f);
            max_sink_hi  = std::max(max_sink_hi,  dh.y - 2560.f);
        }
        check(max_sink_hi < max_sink_low, "positive compression damping resists downward compression plunge");
    }

    // F9 & F31: Leading-edge hull catches posts at gap offsets for Bus (146, x=59.25), Special (438 in 6th, r=27.5, x=51.875), reverse, and side slide
    {
        TestWorld wb;
        wb.posts.push_back({59.25f, 6000.f, 55.f, -1, 5000.f});
        SimState sb; place(sb, wb, bus, 0.f, 2560.f, 1000.f, 0.f);
        sb.speed = 146.f; sb.vz = 146.f; sb.gear = 4;
        DriveEffects fx; Input go{}; go.gas = 1.f;
        bool bus_hit = false;
        for (int i = 0; i < 40; ++i) {
            step(sb, go, wb, bus, {}, fx, 0.f, 1.f);
            if (sb.crash_dv > 40.f) { bus_hit = true; break; }
        }
        check(bus_hit && sb.z < 6000.f, "F9: Bus at 146 catches r=55 post at mid-probe offset x=59.25");

        UpgradeLevels max_u{}; max_u.engine = 2; max_u.nitrous = 1;
        TestWorld ws;
        ws.posts.push_back({51.875f, 6000.f, 27.5f, -1, 5000.f}); // 55-unit-wide narrow post!
        SimState ss; place(ss, ws, spec, 0.f, 2560.f, 1000.f, 0.f);
        ss.speed = 438.f; ss.vz = 438.f; ss.gear = 6; // F31: top gear so no shift dip before impact!
        Input nit{}; nit.gas = 1.f; nit.nitrous = true;
        bool spec_hit = false; float pre_speed = 0.f;
        for (int i = 0; i < 20; ++i) {
            const float v_prev = ss.speed;
            step(ss, nit, ws, spec, max_u, fx, 0.f, 1.f);
            if (ss.crash_dv > 50.f) { spec_hit = true; pre_speed = v_prev; break; }
        }
        check(spec_hit && pre_speed >= 430.f && ss.z < 6000.f,
              "F9/F31: Special at >=430 u/t in 6th catches 55u-wide post at x=51.875 without tunneling");

        // Reverse & lateral slide post checks
        TestWorld wr; wr.posts.push_back({20.f, -2000.f, 30.f, -1, 5000.f});
        SimState sr; place(sr, wr, wend, 0.f, 2560.f, 0.f, 0.f);
        sr.speed = -45.f; sr.vz = -45.f;
        bool rev_hit = false;
        for (int i = 0; i < 40; ++i) { step(sr, Input{}, wr, wend, {}, fx, 0.f, 1.f); if (sr.crash_dv > 10.f) { rev_hit = true; break; } }
        check(rev_hit && sr.z > -2000.f, "F9: reverse hull catches narrow post");

        TestWorld wl; wl.posts.push_back({640.f, 15.f, 30.f, -1, 5000.f});
        SimState sl; place(sl, wl, wend, 0.f, 2560.f, 0.f, 0.f);
        sl.vx = 95.f; sl.vz = 0.f;
        bool side_hit = false;
        for (int i = 0; i < 20; ++i) { step(sl, Input{}, wl, wend, {}, fx, 0.f, 1.f); if (sl.crash_dv > 10.f) { side_hit = true; break; } }
        check(side_hit && sl.x < 640.f, "F9: lateral side-slide catches narrow post");
    }

    // F10: Low ceiling blocks horizontal hull entry & clamps upward hop/blast, while bad start can escape
    {
        TestWorld w;
        w.low_ceil_z0 = 1024.f; w.low_ceil_y = 2100.f; // 460u headroom < Wendover 760u clearance
        SimState s; place(s, w, wend, 0.f, 2560.f, 0.f, 0.f);
        DriveEffects fx; Input go{}; go.gas = 1.f;
        for (int i = 0; i < 60; ++i) step(s, go, w, wend, {}, fx, 0.f, 1.f);
        check(s.z < 1024.f, "F10: low ceiling (460u headroom) blocks Wendover (760u clearance)");

        // Upward blast impulse clamped below ceiling
        TestWorld wc; wc.base_ceiling = 1700.f; // 860u headroom, height 700u => roof can rise at most 160u
        SimState sb; place(sb, wc, wend, 0.f, 2560.f, 0.f, 0.f);
        apply_blast_impulse(sb, 80.f, 0.f, 0.f);
        float min_y = sb.y;
        for (int i = 0; i < 30; ++i) { step(sb, Input{}, wc, wend, {}, fx, 0.f, 1.f); min_y = std::min(min_y, sb.y); }
        check(min_y >= 1700.f + wend.body.height - 1.f, "F10: upward blast lift clamped cleanly under low ceiling");

        // Starting inside bad ceiling overlap can still reverse out into clear space
        SimState se; place(se, w, wend, 0.f, 2560.f, 2000.f, 0.f);
        se.speed = -40.f; se.vz = -40.f;
        for (int i = 0; i < 50; ++i) step(se, Input{}, w, wend, {}, fx, 0.f, 1.f);
        check(se.z < 1024.f, "F10: vehicle starting inside low-ceiling overlap can escape into open space");
    }

    // F11: Driven-wheel contact (RWD 1100 does not launch!) + split-mu wet/dry yaw pull
    {
        TestWorld w;
        w.drop_z_lt = 0.f; // rear wheels (z = -560) over 1024u drop, front wheels (z = +560) on flat floor
        SimState s; place(s, w, wend, 0.f, 2560.f, 0.f, 0.f);
        s.y = 2560.f; s.pitch = 0.f;
        DriveEffects fx; Input go{}; go.gas = 1.f;
        const float rspin0 = s.wheel_spin[2];
        step(s, go, w, wend, {}, fx, 0.f, 1.f);
        check(s.wheel_ground[0] && s.wheel_ground[1] && !s.wheel_ground[2] && !s.wheel_ground[3] &&
              s.speed < 0.5f && (s.wheel_spin[2] - rspin0) > 0.2f,
              "F11: RWD with contacts 1100 cannot accelerate while airborne rear tyres spin freely");

        TestWorld ws; ws.split_wet_left = true;
        SimState sp; place(sp, ws, wend, 0.f, 2560.f, 0.f, 0.f);
        sp.speed = 120.f; sp.vz = 120.f;
        Input brk{}; brk.brake = 0.7f;
        for (int i = 0; i < 15; ++i) step(sp, brk, ws, wend, {}, fx, 0.f, 1.f);
        check(std::fabs(sp.yaw) > 0.01f, "F11/F31: split-mu wet left / dry right braking produces yaw pull");
    }

    // F12: Burnout input-to-damage (gas + handbrake from rest), handbrake wheel lock, opposite-lock drift assist
    {
        TestWorld w; SimState s; HealthState h; init_health(h, wend); DriveEffects fx;
        place(s, w, wend, 0.f, 2560.f, 0.f, 0.f);
        Input burn{}; burn.gas = 1.f; burn.handbrake = true;
        for (int i = 0; i < 180; ++i) {
            step(s, burn, w, wend, {}, fx, 0.f, 1.f);
            step_damage(h, wend, {}, s.speed, s.yaw_rate, s.roll, s.pitch, s.wheel_slip, s.x, s.y, s.z, false, false, 1.f / 30.f, fx);
        }
        check(s.z < 120.f && s.wheel_spin[2] > 30.f && h.wheel_burnout_ticks[2] >= 120 && h.tyre_hp[2] == 0.f,
              "F12/F31: real gas+handbrake from rest holds car, spins rears, and wears rear tyres to flat");

        // Handbrake at speed locks rear wheel_spin (zero rotation delta)
        DriveEffects fx_clean{};
        SimState sh; place(sh, w, wend, 0.f, 2560.f, 0.f, 0.f);
        sh.speed = 140.f; sh.vz = 140.f;
        const float rs0 = sh.wheel_spin[2];
        Input hb{}; hb.handbrake = true;
        step(sh, hb, w, wend, {}, fx_clean, 0.f, 1.f);
        check(std::fabs(sh.wheel_spin[2] - rs0) < 1e-4f && sh.wheel_slip[2] > 0.8f,
              "F12: handbrake at speed locks rear wheels with zero spin advance");

        // Opposite-lock drift assist: identical slide entry, active spin arrest on opposite lock, and cleaner recovery
        VehicleDef no_ast = wend; no_ast.handling.drift_assist = 0.0f;
        VehicleDef hi_ast = wend; hi_ast.handling.drift_assist = 0.90f;
        SimState s0, s1;
        place(s0, w, no_ast, 0, 2560, 0, 0); place(s1, w, hi_ast, 0, 2560, 0, 0);
        s0.speed = s1.speed = 160.f; s0.vz = s1.vz = 160.f;
        Input ent{}; ent.gas = 0.4f; ent.steer = 1.f; ent.handbrake = true;
        for (int i = 0; i < 12; ++i) {
            step(s0, ent, w, no_ast, {}, fx_clean, 0.f, 1.f);
            step(s1, ent, w, hi_ast, {}, fx_clean, 0.f, 1.f);
        }
        // Phase 1 (slide entry): identical tail-out yaw_rate > 0 and v_lat < 0
        const float entry_vlat0 = s0.vx * std::cos(s0.yaw) - s0.vz * std::sin(s0.yaw);
        const float entry_vlat1 = s1.vx * std::cos(s1.yaw) - s1.vz * std::sin(s1.yaw);
        const bool entry_same = (std::fabs(s0.yaw_rate - s1.yaw_rate) < 1e-4f && s0.yaw_rate > 0.04f &&
                                 std::fabs(entry_vlat0 - entry_vlat1) < 1e-3f && entry_vlat0 < -25.f);
        // Phase 2 (opposite lock): counter-steer (steer = -1) catches spin-out faster with assist
        Input rec{}; rec.gas = 0.5f; rec.steer = -1.f;
        for (int i = 0; i < 5; ++i) {
            step(s0, rec, w, no_ast, {}, fx_clean, 0.f, 1.f);
            step(s1, rec, w, hi_ast, {}, fx_clean, 0.f, 1.f);
        }
        const float catch_vlat0 = std::fabs(s0.vx * std::cos(s0.yaw) - s0.vz * std::sin(s0.yaw));
        const float catch_vlat1 = std::fabs(s1.vx * std::cos(s1.yaw) - s1.vz * std::sin(s1.yaw));
        const bool opp_catch = (s1.steer < 0.f && s1.yaw_rate < s0.yaw_rate && catch_vlat1 < catch_vlat0);
        // Phase 3 (recovery): assist straightens slide with much less residual slip and yaw overshoot
        for (int i = 0; i < 5; ++i) {
            step(s0, rec, w, no_ast, {}, fx_clean, 0.f, 1.f);
            step(s1, rec, w, hi_ast, {}, fx_clean, 0.f, 1.f);
        }
        const float vlat0 = std::fabs(s0.vx * std::cos(s0.yaw) - s0.vz * std::sin(s0.yaw));
        const float vlat1 = std::fabs(s1.vx * std::cos(s1.yaw) - s1.vz * std::sin(s1.yaw));
        check(entry_same && opp_catch && vlat1 < vlat0 && std::fabs(s1.yaw_rate) < std::fabs(s0.yaw_rate),
              "F12/F31: drift assist leaves slide entry sharp, catches opposite lock, and stabilizes recovery");
    }

    // F13: Flats drop chassis downward (+Y) rather than lifting it
    {
        TestWorld w; SimState s4, s1; DriveEffects fx4{}, fx1{};
        for (int i = 0; i < 4; ++i) fx4.wheel_drop[i] = 28.f;
        fx1.wheel_drop[0] = 28.f; // FL only
        place(s4, w, wend, 0, 2560, 0, 0);
        place(s1, w, wend, 0, 2560, 0, 0);
        for (int i = 0; i < 60; ++i) {
            step(s4, Input{}, w, wend, {}, fx4, 0.f, 1.f);
            step(s1, Input{}, w, wend, {}, fx1, 0.f, 1.f);
        }
        check(std::fabs(s4.y - 2588.f) < 3.f && s1.y > 2564.f && s1.roll < -0.01f && s1.pitch < -0.005f,
              "F13: four flats settle 28u lower (y=2588) and single FL flat sags FL corner down");
    }

    // F14: Airborne yaw preserves inertial XZ trajectory & deep water applies drag without wheel contact
    {
        TestWorld w; SimState sa; DriveEffects fx;
        place(sa, w, wend, 0, 2560, 0, 0);
        sa.y = 1500.f; sa.vx = 0.f; sa.vz = 100.f; sa.speed = 100.f; sa.yaw_rate = 0.05f;
        for (int i = 0; i < 4; ++i) { sa.wheel_ground[i] = false; sa.wheel_comp[i] = 0.f; }
        for (int i = 0; i < 5; ++i) step(sa, Input{}, w, wend, {}, fx, 0.f, 1.f);
        check(std::fabs(sa.vx) < 0.01f && std::fabs(sa.vz - 100.f) < 0.01f && sa.yaw > 0.15f,
              "F14: airborne yaw preserves purely inertial XZ velocity");

        TestWorld ww; ww.base_floor = 4000.f; ww.swimmable = true;
        SimState sw; place(sw, ww, wend, 0, 2560, 0, 0);
        sw.y = 2560.f; sw.vx = 0.f; sw.vz = 150.f; sw.speed = 150.f;
        for (int i = 0; i < 4; ++i) { sw.wheel_ground[i] = false; sw.wheel_comp[i] = 0.f; }
        for (int i = 0; i < 10; ++i) step(sw, Input{}, ww, wend, {}, fx, 0.f, 1.f);
        check(sw.submerged && sw.vz < 75.f, "F14: deep swimmable water decelerates submerged vehicle without floor contact");
    }

    // F15: Inverted car stays inverted through step() + step_damage() and ignites at 4.0 s
    {
        TestWorld w; SimState s; HealthState h; init_health(h, wend); DriveEffects fx;
        place(s, w, wend, 0, 2560, 0, 0);
        s.roll = 3.14159265f;
        Input go{}; go.gas = 1.f;
        bool lit = false; int lit_tick = -1;
        for (int i = 1; i <= 150; ++i) {
            step(s, go, w, wend, {}, fx, 0.f, 1.f);
            DamageEvents ev = step_damage(h, wend, {}, s.speed, s.yaw_rate, s.roll, s.pitch, s.wheel_slip, s.x, s.y, s.z, false, false, 1.f / 30.f, fx);
            if (ev.started_engine_fire) { lit = true; lit_tick = i; }
        }
        check(lit && lit_tick == 120 && std::fabs(s.roll) > 2.5f && std::fabs(s.speed) < 1.f,
              "F15: inverted car stays inverted with gas held and ignites EngineFire on exact tick 120 (4.0 s)");
    }

    // F16: Empty nitrous has zero chatter after 4s depletion and scales last partial tick
    {
        TestWorld w; SimState s; DriveEffects fx;
        UpgradeLevels u_n{}; u_n.engine = 2; u_n.nitrous = 1;
        place(s, w, spec, 0, 2560, 0, 0);
        Input ni{}; ni.gas = 1.f; ni.nitrous = true;
        int on_first_120 = 0, on_after = 0;
        for (int i = 0; i < 200; ++i) {
            step(s, ni, w, spec, u_n, fx, 0.f, 1.f);
            if (i < 120) { if (s.nitrous_on) ++on_first_120; }
            else         { if (s.nitrous_on) ++on_after; }
        }
        check(on_first_120 == 120 && on_after == 0,
              "F16/F31: nitrous runs 120 ticks (4 s) then stays off with zero chatter while recharging below 20%");
        // Keep holding until charge reaches 20% (100 ticks at 0.2/tick) -> re-engages cleanly
        bool reengaged = false;
        for (int i = 0; i < 35; ++i) {
            step(s, ni, w, spec, u_n, fx, 0.f, 1.f);
            if (s.nitrous_on) reengaged = true;
        }
        check(reengaged, "F16: nitrous re-engages cleanly once recharge reaches 20% threshold");
    }

    // Distinct upgrades + class separation
    {
        UpgradeLevels u0{}, u_e1{}, u_e2{}, u_t1{}, u_t2{}, u_s1{}, u_s2{};
        u_e1.engine = 1; u_e2.engine = 2;
        u_t1.tyres = 1;  u_t2.tyres = 2;
        u_s1.suspension = 1; u_s2.suspension = 2;

        const float ve0 = measure_steady_speed(wend, Surface::Asphalt, u0);
        const float ve1 = measure_steady_speed(wend, Surface::Asphalt, u_e1);
        const float ve2 = measure_steady_speed(wend, Surface::Asphalt, u_e2);
        check(ve1 > ve0 * 1.08f && ve2 > ve1 * 1.08f, "engine S1 & S2 produce distinct steady speed gains");

        const float vsand0 = measure_steady_speed(wend, Surface::Sand, u0);
        const float vsand2 = measure_steady_speed(wend, Surface::Sand, u_t2);
        check(vsand2 > vsand0 * 1.12f, "off-road tyres markedly improve sand speed");

        const float d_t0 = measure_stop_distance(gt, u0, 220.f, nullptr, nullptr, nullptr);
        const float d_t1 = measure_stop_distance(gt, u_t1, 220.f, nullptr, nullptr, nullptr);
        check(d_t1 < d_t0, "sport tyres increase dry asphalt grip");

        TestWorld w; SimState s1, s2; DriveEffects fx;
        place(s1, w, wend, 0, 2560, 0, 0); place(s2, w, wend, 0, 2560, 0, 0);
        for (int i = 0; i < 40; ++i) {
            step(s1, Input{}, w, wend, u_s1, fx, 0, 1);
            step(s2, Input{}, w, wend, u_s2, fx, 0, 1);
        }
        check(std::fabs(s1.wheel_comp[0] - s2.wheel_comp[0]) > 1.0f, "suspension S1 vs S2 produce distinct ride compression");

        const float gt_asp   = measure_steady_speed(gt, Surface::Asphalt);
        const float wend_asp = measure_steady_speed(wend, Surface::Asphalt);
        const float m90_sand = measure_steady_speed(moor, Surface::Sand);
        const float gt_sand  = measure_steady_speed(gt, Surface::Sand);
        const float m90_snow = measure_steady_speed(moor, Surface::Snow);
        const float gt_snow  = measure_steady_speed(gt, Surface::Snow);
        check(gt_asp > wend_asp * 1.22f, "Aldwych GT dominates Wendover on asphalt");
        check(m90_sand > gt_sand * 1.10f && m90_snow > gt_snow * 1.08f,
              "Moorland 90 outperforms Aldwych GT on both beach sand and snow");
    }

    // F17 & F31: Bus 1945u corner inside walled corridor + traffic zero target speed stays still
    {
        TestWorld w; w.arc_corridor = true;
        SimState sb;
        const float R = 1945.f;
        place(sb, w, bus, 0.f, 2560.f, 0.f, 0.f);
        sb.speed = 36.f; sb.vz = 36.f;
        DriveEffects fx;
        bool reversed = false, completed_90 = false, hit_wall = false;
        for (int i = 0; i < 240; ++i) {
            const float ang = std::atan2(sb.z, R - sb.x);
            const float aim_ang = std::min(1.75f, ang + 0.42f);
            step_traffic_ai(sb, w, bus, {}, fx, R - R * std::cos(aim_ang), R * std::sin(aim_ang), 65.f, false);
            if (sb.speed < -0.5f) reversed = true;
            if (sb.crash_dv > 1.f) hit_wall = true;
            if (ang >= 1.55f) { completed_90 = true; break; }
        }
        check(completed_90 && !reversed && !hit_wall,
              "F31: Double-Decker Bus completes walled 1945u corridor corner with zero wall hits and zero reversing");

        TestWorld wz; SimState sz; place(sz, wz, wend, 0.f, 2560.f, 0.f, 0.f);
        for (int i = 0; i < 100; ++i) step_traffic_ai(sz, wz, wend, {}, fx, 0.f, 5000.f, 0.f, false);
        check(std::fabs(sz.z) < 0.5f && std::fabs(sz.speed) < 0.5f,
              "F17: traffic AI commanded to target_speed=0 stays stationary without creeping or reversing");

        SimState sy; place(sy, wz, wend, 0.f, 2560.f, 0.f, 0.f);
        sy.speed = 90.f; sy.vz = 90.f;
        for (int i = 0; i < 60; ++i) step_traffic_ai(sy, wz, wend, {}, fx, 0.f, 5000.f, 90.f, true);
        check(std::fabs(sy.speed) < 0.5f && sy.speed >= -0.1f, "F17: traffic yield_stop brakes to rest without reversing");
    }

    // Empty coasting drift, motorbike lean, bicycle bunny-hop (verifying zero mid-air impulse!), and F30 parked query cost
    {
        TestWorld w; DriveEffects fx;
        SimState s; place(s, w, wend, 0.f, 2560.f, 0.f, 0.f);
        s.speed = 130.f; s.vz = 130.f;
        begin_empty_coast(s, 0.14f);
        Input bogus{}; bogus.gas = 1.f;
        for (int i = 0; i < 360; ++i) step(s, bogus, w, wend, {}, fx, 0.f, 1.f);
        check(s.coasting_empty && std::fabs(s.speed) < 0.5f && s.x > 100.f && s.yaw > 0.05f,
              "empty coasting ignores gas, drifts gently sideways, and slows to a halt");

        SimState sb; place(sb, w, bike, 0.f, 2560.f, 0.f, 0.f);
        sb.speed = 150.f; sb.vz = 150.f;
        Input turn{}; turn.gas = 0.7f; turn.steer = 1.f;
        float max_lean = 0.f;
        for (int i = 0; i < 45; ++i) { step(sb, turn, w, bike, {}, fx, 0.f, 1.f); max_lean = std::max(max_lean, std::fabs(sb.lean)); }
        check(max_lean > 0.28f && max_lean <= 0.72f, "motorbike leans smoothly into turns");

        bool second_impulse = false;
        auto do_hop = [&](int hold_ticks) -> float {
            SimState sc; place(sc, w, cyc, 0.f, 2560.f, 0.f, 0.f);
            Input h{}; h.hop = true;
            for (int i = 0; i < hold_ticks; ++i) step(sc, h, w, cyc, {}, fx, 0.f, 1.f);
            h.hop = false;
            step(sc, h, w, cyc, {}, fx, 0.f, 1.f);
            float max_lift = 0.f;
            for (int i = 0; i < 60; ++i) {
                const bool airborne = !sc.wheel_ground[0] && !sc.wheel_ground[1];
                const float vy_before = sc.vy;
                Input air{}; air.hop = (i % 2 == 1);
                step(sc, air, w, cyc, {}, fx, 0.f, 1.f);
                if (airborne && !sc.wheel_ground[0] && !sc.wheel_ground[1] && sc.vy < vy_before - 1.f) {
                    second_impulse = true;
                }
                max_lift = std::max(max_lift, 2560.f - sc.y);
            }
            return max_lift;
        };
        const float h_short = do_hop(2), h_full = do_hop(18), h_over = do_hop(45);
        check(!second_impulse && h_short > 40.f && h_full > h_short * 1.4f && std::fabs(h_full - h_over) < 1.0f,
              "F31: bicycle bunny-hop scales up to hop_charge_ticks and produces zero mid-air second impulse");

        // F30: Parked stationary vehicle skips horizontal hull sweep queries (4 at calls, 0 solid calls)
        TestWorld wp; SimState sp;
        place(sp, wp, wend, 0.f, 2560.f, 0.f, 0.f);
        wp.at_calls = 0; wp.solid_calls = 0;
        step(sp, Input{}, wp, wend, {}, fx, 0.f, 1.f);
        check(wp.at_calls <= 4 && wp.solid_calls == 0,
              "F30: parked stationary vehicle issues <=4 at() and 0 solid() queries per tick");
    }
}

void suite_damage(const DefBank& bank) {
    std::printf("Suite 3: 8-Stage Fire, Damage & Capabilities\n");

    const VehicleDef& wend = *bank.find("wendover");
    {
        HealthState h; init_health(h, wend);
        const auto hit = wend.wheels[0].pos;
        const auto first = apply_gunshot(h, wend, {}, hit, 100.f);
        const auto again = apply_gunshot(h, wend, {}, hit, 100.f);
        check(first.tyre_burst && !again.tyre_burst, "puncture sounds once per intact tyre");
        DamageEvents ev{};
        ev.shattered_glass = 1u << wend.lights[0].bone;
        ev.detached_bones = 1u << wend.wheels[0].tyre_bone;
        const auto lamps = break_sounds(wend, ev);
        ev.shattered_glass |= 1u << wend.doors[0].glass_bone;
        ev.detached_bones |= 1u << wend.doors[0].bone;
        const auto parts = break_sounds(wend, ev);
        check(lamps.lamp && !lamps.window && !lamps.panel && parts.window && parts.panel,
              "lamp and shredded tyre distinct from glass and falling bodywork");
    }
    const VehicleDef& taxi = *bank.find("wendover_taxi");
    const VehicleDef& gt   = *bank.find("aldwych_gt");
    const VehicleDef& bus  = *bank.find("bus");
    const VehicleDef& bike = *bank.find("motorbike");
    const VehicleDef& cyc  = *bank.find("bicycle");
    const float slip0[4] = {0, 0, 0, 0};

    // 1. 8-stage fire progression + exact tick 105 detonation + zero lag on DriveEffects (F27)
    {
        HealthState h; init_health(h, wend); DriveEffects fx;
        check(h.fire_stage == FireStage::Clean, "starts Clean");

        h.engine_hp = wend.damage.engine_hp * 0.60f;
        step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h.fire_stage == FireStage::SteamWhite && fx.power_mul < 0.95f, "stage 1 SteamWhite at 60% engine");

        h.engine_hp = wend.damage.engine_hp * 0.35f;
        step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h.fire_stage == FireStage::SmokeGrey && fx.power_mul < 0.85f, "stage 2 SmokeGrey at 35% engine");

        h.engine_hp = wend.damage.engine_hp * 0.18f;
        step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h.fire_stage == FireStage::SmokeBlack && fx.power_mul < 0.70f, "stage 3 SmokeBlack at 18% engine");

        h.engine_hp = wend.damage.engine_hp * 0.09f;
        DamageEvents ev_ef = step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h.fire_stage == FireStage::EngineFire && ev_ef.started_engine_fire, "stage 4 EngineFire at 9% engine");

        bool saw_full = false;
        for (int i = 0; i < 600 && !saw_full; ++i) {
            DamageEvents ev = step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
            if (ev.started_full_fire) saw_full = true;
        }
        check(saw_full && h.fire_stage == FireStage::FullFire && fx.emergency_bail,
              "stage 5 FullFire reached via autonomous EngineFire drain");

        // Exact 3.5 s countdown = exact tick 105! And on tick 105 DriveEffects already reflects Wrecked (F27)!
        int exp_tick = -1, exp_count = 0;
        DriveEffects fx_at_boom{};
        for (int i = 1; i <= 150; ++i) {
            DamageEvents ev = step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
            if (ev.exploded) { ++exp_count; exp_tick = i; fx_at_boom = fx; }
        }
        check(exp_count == 1 && exp_tick == 105 && h.fire_stage == FireStage::Wrecked &&
              !fx_at_boom.emergency_bail && fx_at_boom.lamp_mask == 0 && fx_at_boom.fire_stage == FireStage::Wrecked,
              "F27: 3.5s FullFire explodes on exact tick 105 with immediate Wrecked DriveEffects (lamps=0, bail=false)");

        DamageEvents ev_again = apply_blast(h, wend, {}, 0.5f);
        DamageEvents ev_step2 = step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.0f, fx);
        check(!ev_again.exploded && !ev_step2.exploded && h.smoulder_timer < wend.damage.smoulder_sec,
              "Wrecked shell smoulders down and never re-explodes");
    }

    // F15 & F27: Continuous 4.0s rollover (exact tick 120) vs interrupted rollover resetting cleanly
    {
        HealthState h; init_health(h, wend); DriveEffects fx;
        for (int i = 0; i < 105; ++i) step_damage(h, wend, {}, 0, 0, 2.9f, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        for (int i = 0; i < 6; ++i)   step_damage(h, wend, {}, 0, 0, 0.0f, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        for (int i = 0; i < 28; ++i)  step_damage(h, wend, {}, 0, 0, 2.9f, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h.fire_stage == FireStage::Clean, "F15: brief upright recovery resets rollover timer cleanly");
    }

    // F27: Rain cooling immediately outputs SmokeBlack DriveEffects on transition tick
    {
        HealthState hr; init_health(hr, wend); DriveEffects fx;
        hr.fire_stage = FireStage::EngineFire; hr.engine_hp = wend.damage.engine_hp * 0.10f;
        bool cooled = false; DriveEffects fx_cool{};
        for (int i = 0; i < 100; ++i) {
            if (step_damage(hr, wend, {}, 0.f, 0, 0, 0, slip0, 0, 0, 0, true, false, 1.f / 30.f, fx).extinguished) {
                cooled = true; fx_cool = fx; break;
            }
        }
        check(cooled && hr.fire_stage == FireStage::SmokeBlack && fx_cool.fire_intensity == 0.f &&
              std::fabs(fx_cool.power_mul - 0.62f) < 0.01f,
              "F27: rain cooling immediately outputs SmokeBlack DriveEffects without 1-tick lag");
    }

    // Water extinguishes EngineFire safely, NOT FullFire
    {
        HealthState h1, h2; init_health(h1, wend); init_health(h2, wend); DriveEffects fx;
        h1.fire_stage = FireStage::EngineFire; h1.engine_hp = 12.f;
        DamageEvents w1 = apply_water(h1, wend, true);
        check(w1.extinguished && w1.flooded && h1.fire_stage == FireStage::Flooded,
              "water extinguishes EngineFire safely into Flooded");

        h2.fire_stage = FireStage::FullFire; h2.burn_timer = 1.0f;
        DamageEvents w2 = apply_water(h2, wend, true);
        check(!w2.extinguished && !w2.flooded && h2.fire_stage == FireStage::FullFire,
              "water cannot extinguish FullFire");
    }

    // F19: Loading zero fuel HP or zero engine HP NEVER starts FullFire or explosion; restore_inert_wreck stays inert
    {
        HealthState h; init_health(h, wend); DriveEffects fx;
        apply_gunshot(h, wend, {}, wend.damage.fuel_pos, 55.f); // ruptures fuel tank to 0
        float norm[32]{};
        export_named_health(h, wend, {}, norm);
        HealthState loaded;
        import_named_health(loaded, wend, {}, norm);
        bool ignited = false, boom = false;
        for (int i = 0; i < 200; ++i) {
            DamageEvents ev = step_damage(loaded, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
            if (ev.started_full_fire) ignited = true;
            if (ev.exploded) boom = true;
        }
        check(!ignited && !boom && loaded.fire_stage != FireStage::FullFire && fx.stalled,
              "F19: importing ruptured zero-fuel vehicle stays stalled and never spontaneously explodes");

        HealthState wr; restore_inert_wreck(wr, wend);
        bool wr_boom = false;
        for (int i = 0; i < 120; ++i) {
            if (step_damage(wr, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx).exploded) wr_boom = true;
        }
        check(!wr_boom && wr.fire_stage == FireStage::Wrecked && wr.exploded_once,
              "F19: restore_inert_wreck restores inert wrecked shell cleanly");
    }

    // F20: Moving full 16-node trail preserves ignition & U-turn trail does not shortcut across bend
    {
        HealthState h; init_health(h, wend); DriveEffects fx;
        apply_gunshot(h, wend, {}, wend.damage.fuel_pos, 35.f);
        float cz = 0.f;
        for (int i = 0; i < 16; ++i) {
            cz = static_cast<float>(i) * 220.f;
            step_damage(h, wend, {}, 60.f, 0, 0, 0, slip0, 0.f, 2560.f, cz, false, false, 1.f / 30.f, fx);
        }
        check(h.fuel_trail_count == 16 && ignite_fuel_trail(h, 0.f, 0.f, 50.f),
              "F20: full 16-node trail ignited at oldest node 0");

        bool reached = false;
        for (int i = 1; i <= 25 && !reached; ++i) {
            cz += 220.f; // continue moving while full trail burns!
            if (step_damage(h, wend, {}, 60.f, 0, 0, 0, slip0, 0.f, 2560.f, cz, false, false, 1.f / 30.f, fx).started_full_fire) {
                reached = true;
            }
        }
        check(reached && h.fire_stage == FireStage::FullFire,
              "F20: full moving 16-node trail propagates flame before recycling nodes and ignites tank");

        // U-turn bend check: nodes go out along x=0 (z=0..1500) then back along x=300 (z=1500..0).
        // Node 0 at (0,0) is 300u from node 15 at (300,0) across the gap, but >3000u along the trail!
        HealthState hb; init_health(hb, wend); hb.fuel_leaking = true;
        hb.fuel_trail_count = 16;
        for (int i = 0; i < 8; ++i)  hb.fuel_trail[i]     = {0.f,   2560.f, i * 250.f,          10.f, false};
        for (int i = 0; i < 8; ++i)  hb.fuel_trail[8 + i] = {300.f, 2560.f, (7 - i) * 250.f,    10.f, false};
        hb.fuel_trail[0].burning = true;
        step_damage(hb, wend, {}, 0, 0, 0, 0, slip0, 300.f, 2560.f, 0.f, false, false, 1.f / 30.f, fx);
        check(!hb.fuel_trail[15].burning && hb.fire_stage < FireStage::FullFire,
              "F20: ordered trail propagation does not shortcut across a U-turn bend");
    }

    // F21: dt=0 leaves timers untouched; 60 Hz flat tyre shreds at 3.0s (tick 180); 1s door flap stays finite
    {
        HealthState h; init_health(h, wend); DriveEffects fx;
        h.fire_stage = FireStage::FullFire; h.burn_timer = 3.5f;
        step_damage(h, wend, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 0.f, fx);
        check(h.burn_timer == 3.5f, "F21: dt_sec=0 does not decrement burn_timer");

        HealthState hf; init_health(hf, wend); hf.tyre_hp[2] = 0.f;
        for (int i = 0; i < 179; ++i) step_damage(hf, wend, {}, 55.f, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 60.f, fx);
        const bool before_3s = fx.tyre_shredded[2];
        step_damage(hf, wend, {}, 55.f, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 60.f, fx);
        check(!before_3s && fx.tyre_shredded[2], "F21: 60 Hz rolling flat shreds on exact tick 180 (3.0 s, not 1.5 s)");

        HealthState hd; init_health(hd, wend); hd.door_hp[0] = 25.f;
        for (int i = 0; i < 100; ++i) step_damage(hd, wend, {}, 80.f, 0.5f, 0, 0, slip0, 0, 0, 0, false, false, 1.0f, fx);
        check(std::isfinite(hd.door_flap[0]) && std::isfinite(hd.door_flap_vel[0]),
              "F21: 1-second updates keep unlatched door flap velocity finite and stable");
    }

    // F22: Powered car with can_burn=no preserves Flooded and loses power / stalls on engine damage
    {
        VehicleDef noburn = wend; noburn.damage.can_burn = false; noburn.caps = noburn.compute_caps();
        HealthState h1; init_health(h1, noburn); DriveEffects fx;
        apply_water(h1, noburn, true);
        step_damage(h1, noburn, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(h1.fire_stage == FireStage::Flooded && fx.stalled && fx.power_mul == 0.f,
              "F22: powered can_burn=no vehicle preserves Flooded state and stalls");

        HealthState h2; init_health(h2, noburn); h2.engine_hp = 0.f;
        step_damage(h2, noburn, {}, 0, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
        check(fx.stalled && fx.power_mul == 0.f && h2.fire_stage != FireStage::EngineFire && h2.fire_stage != FireStage::FullFire,
              "F22: powered can_burn=no vehicle stalls at 0 engine HP without burning");
    }

    // F23: Motorbike rear-right impact hits actual rear wheel; swapped FL/RR wheel order persists canonically
    {
        HealthState hb; init_health(hb, bike);
        apply_impact(hb, bike, {}, {160.f, -150.f, -450.f}, 100.f, 1.f);
        check(hb.susp_hp[1] < bike.damage.susp_hp && hb.susp_hp[3] == bike.damage.susp_hp,
              "F23: motorbike rear-right impact damages actual rear wheel (index 1), not unused slot 3");

        VehicleDef swapped = wend;
        std::swap(swapped.wheels[0], swapped.wheels[3]); // index 0 is now RR, index 3 is now FL
        HealthState hs; init_health(hs, swapped);
        apply_gunshot(hs, swapped, {}, swapped.wheels[3].pos, 20.f); // shoot FL (now at index 3)
        float ex[32]{};
        export_named_health(hs, swapped, {}, ex);
        check(ex[static_cast<int>(PartSlotId::TyreFL)] < 0.1f && ex[static_cast<int>(PartSlotId::TyreRR)] == 1.f,
              "F23: swapped FL/RR wheel declarations export canonically to TyreFL and TyreRR");
    }

    // F24 & F25: GT hatch glass & Taxi sign persist on reload; GT hatch shot never hits unrelated door_fr
    {
        HealthState hg; init_health(hg, gt);
        apply_impact(hg, gt, {}, {0.f, -200.f, -885.f}, 145.f, 1.f); // shatters hatch glass (bone 16)
        check((hg.mesh_bits & (1u << 16)) == 0, "F24: GT rear impact shatters hatch glass bone 16");
        float norm[32]{}; export_named_health(hg, gt, {}, norm);
        HealthState hg2; import_named_health(hg2, gt, {}, norm);
        check(hg2.door_glass_hp[3] == 0.f && (hg2.mesh_bits & (1u << 16)) == 0,
              "F24: GT hatch glass damage persists through export/import_named_health (bone 16 stays hidden)");

        HealthState ht; init_health(ht, taxi);
        apply_gunshot(ht, taxi, {}, taxi.lights[4].pos, 28.f); // shoot taxi sign (bone 31)
        check((ht.mesh_bits & (1u << 31)) == 0, "F24: Taxi sign shot hides bone 31");
        export_named_health(ht, taxi, {}, norm);
        HealthState ht2; import_named_health(ht2, taxi, {}, norm);
        check((ht2.mesh_bits & (1u << 31)) == 0, "F24: Taxi sign bone 31 stays hidden after reload");

        // F25: 28-damage shot at GT hatch pivot hits hatch glass, NOT door_fr!
        HealthState hg3; init_health(hg3, gt);
        apply_gunshot(hg3, gt, {}, {0.f, -555.f, -285.f}, 28.f);
        check(hg3.door_glass_hp[3] == 0.f && hg3.door_hp[1] == gt.doors[1].hp,
              "F25: shot at GT hatch pivot shatters hatch glass and leaves door_fr untouched");
    }

    // F26: Blast falloff gates strictly at radius & apply_blast_source differentiates Bus vs Bike source blasts
    {
        HealthState h5; init_health(h5, wend);
        apply_blast(h5, wend, {}, 5.0f); // beyond 4.5-block blast_radius
        check(h5.engine_hp == wend.damage.engine_hp, "F26: apply_blast at 5.0 blocks (> 4.5 radius) deals zero damage");

        HealthState hb_v, hk_v; init_health(hb_v, wend); init_health(hk_v, wend);
        apply_blast_source(hb_v, wend, {}, 3.5f, bus.damage.blast_radius, bus.damage.blast_damage);
        apply_blast_source(hk_v, wend, {}, 3.5f, bike.damage.blast_radius, bike.damage.blast_damage);
        check(hb_v.engine_hp < wend.damage.engine_hp && hk_v.engine_hp == wend.damage.engine_hp,
              "F26: apply_blast_source uses source radius/damage (Bus hurts at 3.5 blk, Bike does not)");
    }

    // F31: 32-slot distinct sentinel persistence round-trip + Armour ratio preservation + legacy capabilities
    {
        HealthState h; UpgradeLevels u0{}, u2{}; u2.armour = 2;
        init_health(h, wend, u0);
        apply_impact(h, wend, u0, {0.f, -260.f, 900.f}, 95.f, 1.2f);
        const float r_before = overall_damage_ratio(h, wend, u0);
        rescale_for_armour(h, u0, u2);
        const float r_after = overall_damage_ratio(h, wend, u2);
        check(r_before > 0.05f && std::fabs(r_before - r_after) < 1e-4f,
              "rescale_for_armour preserves overall_damage_ratio identically");

        float sent[32]{};
        for (int i = 0; i < 32; ++i) sent[i] = 0.15f + 0.025f * static_cast<float>(i);
        // Wendover has all slots except RoofExtra (slot 31); test on Taxi which has all 32 slots!
        HealthState ht; import_named_health(ht, taxi, u2, sent);
        float out[32]{}; export_named_health(ht, taxi, u2, out);
        bool all32 = true;
        for (int i = 0; i < 32; ++i) if (std::fabs(out[i] - sent[i]) > 1e-4f) all32 = false;
        check(all32, "F31: 32 distinct sentinel values round-trip identically across every PartSlotId slot on Taxi");

        // Legacy capabilities: bicycle never burns/explodes; welded bus keeps chassis bit 0
        HealthState hc; init_health(hc, cyc); DriveEffects fx;
        apply_impact(hc, cyc, {}, {0, -200, 350}, 180.f, 2.f);
        DamageEvents cb = apply_blast(hc, cyc, {}, 0.2f);
        DamageEvents cw = apply_water(hc, cyc, true);
        bool cyc_clean = !cb.started_engine_fire && !cb.exploded && !cw.flooded;
        for (int i = 0; i < 180; ++i) {
            DamageEvents cs = step_damage(hc, cyc, {}, 0, 0, 3.0f, 0, slip0, 0, 0, 0, false, true, 1.f / 30.f, fx);
            if (cs.started_engine_fire || cs.started_full_fire || cs.exploded) cyc_clean = false;
        }
        check(cyc_clean && hc.fire_stage == FireStage::Clean,
              "bicycle never catches fire, floods, or explodes under extreme abuse");

        HealthState hbus; init_health(hbus, bus);
        hbus.tyre_hp[0] = 0.f; hbus.tyre_hp[2] = 0.f;
        uint32_t bus_det = 0;
        for (int i = 0; i < 110; ++i) {
            DamageEvents ev = step_damage(hbus, bus, {}, 50.f, 0, 0, 0, slip0, 0, 0, 0, false, false, 1.f / 30.f, fx);
            bus_det |= ev.detached_bones;
        }
        check((hbus.mesh_bits & 1u) == 1u && (bus_det & 1u) == 0u && fx.tyre_shredded[0] && fx.top_mul < 0.9f,
              "welded bus shredded tyres keep chassis bit 0 intact while applying drive penalties");
    }
}

void suite_audio() {
    std::printf("Suite 4: Audio & Cues\n");

    auto stats = [](const std::vector<float>& L, const std::vector<float>& R,
                    float& out_peak, float& out_rms, bool& out_finite) {
        out_peak = 0.f; double sum2 = 0.0; out_finite = true;
        for (size_t i = 0; i < L.size(); ++i) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { out_finite = false; continue; }
            out_peak = std::max(out_peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
            sum2 += 0.5 * (double(L[i]) * L[i] + double(R[i]) * R[i]);
        }
        out_rms = static_cast<float>(std::sqrt(sum2 / std::max<size_t>(1, L.size())));
    };

    // 1. Full silence when idle/off
    {
        VehicleAudio a; a.reset();
        AudioParams off{}; off.on = false; a.set(off);
        std::vector<float> L(4410, 0.f), R(4410, 0.f);
        a.render(L.data(), R.data(), 4410);
        float pk = 0, rms = 0; bool fin = true; stats(L, R, pk, rms, fin);
        check(fin && pk == 0.f && rms == 0.f, "full silence when idle/off");
    }

    // 2. All 5 powered engine timbres bounded, finite, non-silent, and distinct
    const Timbre timbres[5] = {
        Timbre::Inline4, Timbre::Turbo6, Timbre::Diesel4x4, Timbre::BusDiesel, Timbre::TwinBike
    };
    std::vector<std::vector<float>> captures(5);
    bool all_timbres_ok = true;
    for (int t = 0; t < 5; ++t) {
        VehicleAudio a; a.reset();
        AudioParams p{}; p.on = true; p.timbre = timbres[t]; p.rpm = 3200.f; p.redline = 6800.f;
        p.load = 0.72f; p.speed = 110.f; p.turbo = (timbres[t] == Timbre::Turbo6) ? 0.85f : 0.f; p.gain = 0.90f;
        a.set(p);
        std::vector<float> L(8820, 0.f), R(8820, 0.f);
        a.render(L.data(), R.data(), 8820);
        float pk = 0, rms = 0; bool fin = true; stats(L, R, pk, rms, fin);
        if (!fin || pk > 1.0f || rms < 0.015f) all_timbres_ok = false;
        captures[t] = std::move(L);
    }
    {
        auto width = [](float speed) {
            VehicleAudio a;
            a.reset();
            AudioParams p{};
            p.speed = speed;
            p.on = true;
            a.set(p);
            std::vector<float> left(16000), right(16000);
            a.render(left.data(),right.data(),16000);
            double side = 0;
            for (int i=8000; i<16000; ++i) {
                float diff = left[i]-right[i];
                side += diff*diff;
            }
            return std::sqrt(side/8000.);
        };
        const double fast = width(220.f);
        check(width(0.f)==0 && fast > .01 && fast > 4*width(80.f),
              "wind opens up in stereo at road speed and stays silent at rest");
    }
    check(all_timbres_ok, "all 5 engine timbres produce bounded (|s|<=1), finite, non-silent audio");

    {   // the open car of 1935: turns over, idles unevenly and misses now and then, is even when it pulls, crackles when she lifts
        OldSix six;
        OldSix::In in;
        in.on = true;
        float side = 0, pk = 0;
        bool fin = true;
        const auto run = [&](float seconds) {
            double e = 0;
            const int n = int(seconds * 44100);
            for (int i = 0; i < n; ++i) { const float y = six.next(in, 1 / 44100.f, side); fin = fin && std::isfinite(y) && std::isfinite(side); pk = (std::max)(pk, std::fabs(y)); e += double(y) * y; }
            return std::sqrt(e / n);
        };
        run(1); check(six.cold() > .95f, "the old six begins cold");
        in.rpm = 2500; in.load = .7f; in.gear = 3; run(60); check(six.cold() < .05f, "a minute's driving warms it");
        in.rpm = 600; in.load = 0; in.gear = 0; run(4);
        const int before = six.missed();
        const double idle = run(40);
        const int idling = six.missed() - before;
        check(idling >= 6 && idling <= 30, "warm and idling one cylinder misses every second to seventh second");
        in.rpm = 2600; in.load = .7f; in.gear = 4; run(2);
        const int pulling = six.missed();
        const double loud = run(20);
        check(six.missed() == pulling && loud > 2 * idle, "pulling it misses nothing and is louder");
        in.on = false; run(3); check(six.sleeping(), "switched off it falls silent");
        check(fin && pk < 3, "the old six stays finite and within bounds");
        float parp = 0, after = 0;
        for (int i = 0; i < 44100; ++i) { const float y = std::fabs(six.horn(i < 6000, 1 / 44100.f)); (i < 13000 ? parp : after) = (std::max)(i < 13000 ? parp : after, y); }          // even a short tap squeezes for a fifth of a second
        check(parp > .2f && after < .3f * parp, "a tap on the bulb is one parp");
    }

    bool distinct = true;
    for (int i = 0; i < 5; ++i) {
        for (int j = i + 1; j < 5; ++j) {
            double diff2 = 0.0;
            for (size_t k = 2000; k < 8820; ++k) { const double d = captures[i][k] - captures[j][k]; diff2 += d * d; }
            if (std::sqrt(diff2 / 6820.0) < 0.01) distinct = false;
        }
    }
    check(distinct, "all 5 engine timbres produce distinct waveforms");

    // F28: Old skid never reappears on left channel when hard-right bell wakes silent voice; off backfire decays cleanly
    {
        VehicleAudio a; a.reset();
        AudioParams p{}; p.on = false; p.surface = Surface::Asphalt; p.skid_slip = 1.0f; p.gain = 0.90f;
        a.set(p);
        std::vector<float> L(13230, 0.f), R(13230, 0.f);
        a.render(L.data(), R.data(), 13230); // 300 ms skid
        p.skid_slip = 0.f; a.set(p);
        std::vector<float> L1(44100, 0.f), R1(44100, 0.f);
        a.render(L1.data(), R1.data(), 44100); // 1 second off -> settles to zero before sleeping
        a.trigger(SoundCue::CycleBell, 1.0f, 1.0f); // hard-right bell (pan = +1 => left gain = 0)
        std::vector<float> L2(8820, 0.f), R2(8820, 0.f);
        a.render(L2.data(), R2.data(), 8820);
        float pkL = 0.f, pkR = 0.f;
        for (size_t i = 0; i < L2.size(); ++i) {
            pkL = std::max(pkL, std::fabs(L2[i]));
            pkR = std::max(pkR, std::fabs(R2[i]));
        }
        check(pkL < 1e-4f && pkR > 0.05f, "F28: old skid does not reappear on left channel when hard-right cue plays");

        // Backfire set while engine is off must not keep voice awake or emit sound
        VehicleAudio b; b.reset();
        AudioParams pb{}; pb.on = false; pb.backfire = true;
        b.set(pb);
        std::fill(L2.begin(), L2.end(), 0.f); std::fill(R2.begin(), R2.end(), 0.f);
        b.render(L2.data(), R2.data(), 8820);
        float pk = 0, rms = 0; bool fin = true; stats(L2, R2, pk, rms, fin);
        check(fin && pk == 0.f, "F28: backfire while engine off stays silent and never latches awake");
    }

    // F29: Muted CycleBell horn (gain=0) stays silent; zero-intensity trigger stays silent
    {
        VehicleAudio a; a.reset();
        AudioParams p{}; p.on = true; p.timbre = Timbre::PedalSilent; p.horn = HornKind::CycleBell; p.horn_on = true; p.gain = 0.f;
        a.set(p);
        std::vector<float> L(8820, 0.f), R(8820, 0.f);
        a.render(L.data(), R.data(), 8820);
        float pk = 0, rms = 0; bool fin = true; stats(L, R, pk, rms, fin);
        check(fin && pk == 0.f, "F29: CycleBell horn with gain=0 produces exact silence");

        VehicleAudio b; b.reset();
        b.trigger(SoundCue::ExplosionBoom, 0.f, 0.f);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        b.render(L.data(), R.data(), 8820);
        stats(L, R, pk, rms, fin);
        check(fin && pk == 0.f, "F29: zero-intensity cue trigger is dropped without sound");
    }

    // F30 & F31: PedalSilent sleeps stopped, and coasting (load=0) has distinctly stronger click RMS than pedalling (load=0.6)
    {
        VehicleAudio a; a.reset();
        AudioParams p{}; p.on = true; p.timbre = Timbre::PedalSilent; p.horn = HornKind::CycleBell; p.speed = 0.f;
        a.set(p);
        std::vector<float> L0(8820, 0.f), R0(8820, 0.f);
        a.render(L0.data(), R0.data(), 8820);
        float pk0 = 0, rms0 = 0; bool fin0 = true; stats(L0, R0, pk0, rms0, fin0);

        VehicleAudio ac; ac.reset();
        AudioParams pc = p; pc.speed = 65.f; pc.load = 0.f; ac.set(pc);
        std::vector<float> Lc(17640, 0.f), Rc(17640, 0.f); ac.render(Lc.data(), Rc.data(), 17640);
        float pkc = 0, rmsc = 0; bool finc = true; stats(Lc, Rc, pkc, rmsc, finc);

        VehicleAudio ap; ap.reset();
        AudioParams pp = p; pp.speed = 65.f; pp.load = 0.6f; ap.set(pp);
        std::vector<float> Lp(17640, 0.f), Rp(17640, 0.f); ap.render(Lp.data(), Rp.data(), 17640);
        float pkp = 0, rmsp = 0; bool finp = true; stats(Lp, Rp, pkp, rmsp, finp);

        check(fin0 && pk0 == 0.f && finc && finp && rmsc > rmsp * 1.8f,
              "F30/F31: PedalSilent is silent stopped and coasting freewheel clicks stand clearly above pedalling hum");
    }

    {
        std::vector<uint8_t> data{'T','R','V','1',52,0,0,0};
        for (int i = 0; i < 52; ++i) {
            data.insert(data.end(), {0,1,0,0});
            for (int j = 0; j < 256; ++j) data.insert(data.end(), {0, uint8_t(8+i)});
        }
        DriveBank bank;
        check(bank.decode(data) && bank.ready(), "complete drive bank accepted");
        data.pop_back();
        check(!bank.decode(data) && bank.clip(51).size() == 256, "partial bank cannot replace a good one");
        data[8] = 0xff; data[11] = 0xff;
        check(!bank.decode(data), "reject invalid drive layer length");
        const int ids[] = {139,137,140,119,119,138,182};
        bool mapped = drive_model(118) == -1;
        for (int i = 0; i < 7; ++i) {
            VehicleAudio a;
            a.bind(&bank);
            AudioParams p{};
            p.on = true; p.gear = 1; p.model = drive_model(ids[i], i == 4 ? "aldwych_special" : nullptr);
            float l[1024]{}, r[1024]{};
            a.set(p); a.render(l,r,1024,8000);
            mapped &= p.model == i && a.take_starts() == (uint64_t{7} << (i*5));
            p.gear = 2; p.shift_dip = true; a.set(p); a.render(l,r,1024);
            mapped &= a.take_starts() == (uint64_t{8} << (i*5));
            a.set(p); a.render(l,r,1024);
            mapped &= !a.take_starts();
            p.gear = 1; a.set(p); a.render(l,r,1024);
            mapped &= a.take_starts() == (uint64_t{16} << (i*5));
            a.bind(nullptr); a.set(p); a.render(l,r,1024);
            mapped &= !a.take_starts();
        }
        check(mapped, "seven motors, single up/down shift edges, fallback after bank retirement");
        VehicleAudio a;
        a.bind(&bank);
        a.trigger(SoundCue::MetalScrape,.6f,1);
        float l[40]{}, r[40]{};
        a.render(l,r,40);
        bool once = a.take_starts() && r[2] > .1f && l[2] == 0;
        a.trigger(SoundCue::MetalScrape,.6f,1);
        a.render(l,r,40);
        check(once && !a.take_starts(), "sliding contact is panned and not retriggered each tick");
        a.trigger(SoundCue::Crush, 1.f);
        a.trigger(SoundCue::Dent, .6f);
        a.trigger(SoundCue::CrashThud, .3f);
        a.trigger(SoundCue::GlassCrack, .52f);
        a.render(l,r,40);
        const auto starts = a.take_starts() >> 35;
        check((starts == 0x10010 || starts == 0x10020), "one crash across damage bands with separate glass");
        check(impact_sound(21,false)==SoundCue::CrashThud && impact_sound(55,false)==SoundCue::Dent &&
              impact_sound(100,false)==SoundCue::Crush && impact_sound(55,true)==SoundCue::BikeSlide,
              "impact selection uses speed lost and vehicle type");
    }

    // Procedural fallback plus tyre screech and full stress mix
    {
        const SoundCue all_cues[] = {
            SoundCue::CrashThud, SoundCue::MetalScrape, SoundCue::GlassShatter, SoundCue::StarterCrank,
            SoundCue::TyreBurst, SoundCue::PanelRattle, SoundCue::SuspThud, SoundCue::FireRoar,
            SoundCue::ExplosionBoom, SoundCue::BailRoll, SoundCue::CycleBell
        };
        bool cues_ok = true;
        for (SoundCue c : all_cues) {
            VehicleAudio a; a.reset();
            a.trigger(c, 1.0f, 0.25f);
            std::vector<float> L(8820, 0.f), R(8820, 0.f);
            a.render(L.data(), R.data(), 8820);
            float pk = 0, rms = 0; bool fin = true; stats(L, R, pk, rms, fin);
            if (!fin || pk > 1.0f || rms < 0.01f) cues_ok = false;
        }
        check(cues_ok, "all 11 discrete SoundCue triggers produce bounded finite non-silent audio");

        VehicleAudio a; a.reset();
        AudioParams p{}; p.on = false; p.surface = Surface::Asphalt; p.skid_slip = 0.90f; p.gain = 0.90f;
        a.set(p);
        std::vector<float> L(8820, 0.f), R(8820, 0.f);
        a.render(L.data(), R.data(), 8820);
        float pk = 0, rms = 0; bool fin = true; stats(L, R, pk, rms, fin);
        check(fin && pk <= 1.0f && rms > 0.03f, "tyre screech on asphalt slip produces clear bounded output");
        a.reset();
        p.skid_slip = 0.19f;
        a.set(p);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        a.render(L.data(), R.data(), 8820);
        stats(L, R, pk, rms, fin);
        check(fin && pk == 0.f, "light cornering slip alone does not trigger a squeal");

        p.on = true; p.timbre = Timbre::Turbo6; p.rpm = 7500.f; p.load = 1.f; p.turbo = 1.f;
        p.backfire = true; p.rim_spark = 1.f; p.fire_intensity = 1.f; p.horn_on = true; p.alarm_on = true;
        p.nitrous = true; p.open_air = true; p.speed = 300.f;
        a.set(p);
        for (int k = 0; k < 12; ++k) a.trigger(SoundCue::ExplosionBoom, 1.2f, -0.5f + 0.08f * k);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        a.render(L.data(), R.data(), 8820);
        stats(L, R, pk, rms, fin);
        check(fin && pk <= 1.0f && rms > 0.1f, "full stress mix with voice stealing remains strictly finite and within [-1, 1]");
    }
}

} // namespace

int main() {
    DefBank bank;
    suite_parser(bank);
    if (g_fail == 0) {
        suite_sim(bank);
        suite_damage(bank);
        suite_audio();
    }
    if (g_fail == 0) {
        std::puts("ALL PASS");
        return 0;
    }
    std::printf("FAILED: %d check(s)\n", g_fail);
    return 1;
}
