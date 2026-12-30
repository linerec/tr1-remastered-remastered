// Lara's motorbike: rides where a level has one (Lara's Home with trr_home: it stands before the house, as on the
// level's loading screen). TR1 has no vehicles at all, so everything is here; the parts of TR3's quad bike that this
// follows are named where they are used.
//
// Data: trr_home (motorbike.py) puts object 182 (TR1's unused BOAT slot) into the level with the bike's model and one
// frame of animation, appends the rider's 29 animations to Lara's (TR3's quad bike rider, re-fitted to the bike, states
// 71..94) and writes <LEVEL>.BIK next to the level. A level without a .BIK (every original level) has no bike, and this
// file then does nothing.
//
// How it runs:
//   * LaraAboveWater 0x21250 (hooked) is Lara's whole tick on land: her state, her animation, her collision. While she
//     rides it is not called; the bike's tick runs instead (TR3 does the same inside its own LaraAboveWater). So no
//     state table of the engine ever sees the riding states, and the camera, which comes after, follows as usual.
//   * The engine keeps TR3's "in a vehicle" field (interface +0x7F4): with it the chase camera stays behind the item
//     (0x4A40) and the weapon hotkeys are off.
//   * The riding itself (the ground, walls, speed, leaning) is bike_sim.cpp; bike_world.h tells it what the level looks
//     like. This file plays the rider's animations and puts the result into the two items.
//   * The bike's one frame of animation is rewritten in memory as the bars turn and the stand folds. The wheels cannot
//     turn there (the renderer blends a tick's two poses, and a wheel turns too far between them), so its draw routine
//     is wrapped and turns them in both poses, by the angle for the moment being drawn.
#include <windows.h>
#include <xinput.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bike_sim.h"
#include "boat.h" // JOY boat
#include "cycle_sim.h"
#include "pace.h"
#include "pose_bank.h"
#include "bike_world.h"
#include "home_draw.h"
#include "fight_style.h"
#include "estate_drive.h"
#include "common.h"
#include "city_cars.h"
#include "city_game.h"
#include "city_life.h"
#include "city_physics.h"
#include "city_tops.h"
#include "city_twos.h"
#include "engine_voice.h"
#include "game_tr1.h"
#include "sound.h"
#include "two_rider.h"
#include "vehicle_pool.h"
#include "vehicle_rt.h"
#include "vehicle_sound_bridge.h"
#include "city_bus.h"
#include "city_rooms.h"
#include "sea_play.h"
#include "warps.h"
#include "whale.h"
#include "venice.h"
#include "rig.h"
#include "strip_link.h"
#include "city_beach_visits.h"

namespace trmod {
namespace {

using bike::kPi;

constexpr uint32_t RVA_LARA_ABOVE_WATER = 0x21250;   // D: void LaraAboveWater(ITEM* lara)
constexpr uint32_t RVA_UPDATE_ROOM      = 0x7770;    // D: void (ITEM* lara, int dy): her floor, and ItemNewRoom for her
constexpr uint32_t RVA_TEST_TRIGGERS    = 0xA100;    // D: void TestTriggers(uint16* data, int heavy); data may be null
constexpr uint32_t RVA_TEST_BOUNDS      = 0x81F0;    // D: int TestBoundsCollide(ITEM*, ITEM* lara, int radius)
constexpr uint32_t RVA_ITEM_PUSH_LARA   = 0x7D60;    // D: void ItemPushLara(ITEM*, ITEM* lara, COLL*, int spaz, int big)
constexpr uint32_t RVA_CAMERA_DISTANCE  = 0x420C7C;  // D: int32, 0x600 again after every camera tick
constexpr uint32_t IFACE_VEHICLE = 0x7F4;            // int32
constexpr uint32_t ITEM_ROT_Z = 0x68, ITEM_JOINTS_PREV = 0x1F0, OBJECT_SHADOW = 0x52, ANIM_STATE = 0x0A;
constexpr uint32_t COLL_RADIUS = 0x48;
constexpr uint32_t INFO_HEAD_Y = 0x100;              // int16 x6: head y, x, z, torso y, x, z
constexpr int ANIM_STAND = 11;                       // Lara standing (TR1's number and TR3's)

// TR3's quad bike animations, in their order there
enum { A_DRIVE = 2, A_LEFT = 3, A_LEFT_HELD = 4, A_FALL = 6, A_FALLING = 7, A_LAND = 8, A_ON_RIGHT = 9, A_OFF_RIGHT = 10,
       A_HIT_REAR = 11, A_HIT_FRONT = 12, A_HIT_LEFT = 13, A_HIT_RIGHT = 14, A_STOP = 16, A_REV = 17, A_IDLE = 18,
       A_RIGHT = 20, A_RIGHT_HELD = 21, A_ON_LEFT = 23, A_OFF_LEFT = 24, N_ANIMS = 29 };
constexpr int BESIDE = 512;                          // getting on and off: she stands this far from the middle
constexpr float PARKED_LEAN = -9.0f * kPi / 180;     // on its side stand
constexpr float FOOT_LEAN = -4.5f * kPi / 180;       // standing on her left foot
constexpr float STAND_FOLDED = -82.0f * kPi / 180;
constexpr float PARKED_FORK = -22.0f * kPi / 180;    // the bars turned towards the stand

using LaraFn = void(__fastcall*)(uint8_t*);
using DrawFn = void(__fastcall*)(uint8_t*);
LaraFn g_orig_above_water = nullptr;
DrawFn g_orig_draw = nullptr;
bool g_hooked = false, g_dead = false;

// ------------------------------------------------------------------------------------------------ the level's bike
struct Data {
    bool ready = false;
    int object = -1, item = -1, anim = -1;
    float axis[3] = {0, -1, 0};                      // the steering head's axis
    float wheel_f = 146, wheel_r = 145;              // the tyres' radii
    struct Fork { int anim; float a, b; };           // the bars' angle at an animation's first and last frame, degrees
    std::vector<Fork> forks;
};
Data g_data;
int g_loaded_level = -100;
uint8_t* g_loaded_item = nullptr;

enum Phase { PARKED, GETTING_ON, RIDING, GETTING_OFF };
struct Ride {
    Phase phase = PARKED;
    bike::State s;
    int anim = A_IDLE, frame = 0;
    int side = -1;                                   // getting on / off: -1 left, 1 right
    float from_x = 0, from_z = 0, from_yaw = 0;      // getting on: how far she is from where the animation has her
    float fork = 0, stand = 0;                       // as they are now (radians)
    float spin_f0 = 0, spin_r0 = 0;                  // the wheels' roll a tick ago
    bool asked_on = false;                           // the action key: she gets on in the next tick
    bool starting = false;                           // ... which is this one
    bool want_off = false;                           // she stops and gets off
    bool gas_let_go = false;                         // ... the gas has been let go since she decided that
    int missed = 0;                                  // ticks in which LaraAboveWater was not called
    int16_t mouse = 0;                               // the camera's own turn, as it was left
    int mouse_still = 0;
};
Ride g_ride;
bike::Tuning g_tuning;
float g_engine_volume = 1;

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
uint8_t* item_at(int i) { return global<uint8_t*>(tr1::RVA_ITEMS_PTR) + i * tr1::ITEM_STRIDE; }
uint8_t* bike_item() { return item_at(g_data.item); }
uint8_t* bike_object() { return g_base + tr1::RVA_OBJECTS + g_data.object * tr1::OBJECT_STRIDE; }
uint8_t* iface() { return global<uint8_t*>(tr1::RVA_IFACE_PTR); }
uint8_t* anim_rec(int a) { return global<uint8_t*>(tr1::RVA_ANIMS_PTR) + a * tr1::ANIM_STRIDE; }
int16_t first_frame(int a) { return at<int16_t>(anim_rec(a), tr1::ANIM_FIRST_FRAME); }
int length(int a) {   // of one of the rider's animations, in ticks
    return at<int16_t>(anim_rec(g_data.anim + a), tr1::ANIM_FRAME_END) - first_frame(g_data.anim + a) + 1;
}
int16_t units(float a) { return static_cast<int16_t>(static_cast<int>(std::lround(a * 32768.0f / kPi))); }
float radians(int16_t a) { return a * kPi / 32768.0f; }
float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
int32_t whole(float v) { return static_cast<int32_t>(std::lround(v)); }
float ease(float t, float a, float b) {
    const float u = clampf((t - a) / (b - a), 0, 1);
    return u * u * (3 - 2 * u);
}
bool modern() {
    uint8_t* f = iface();
    return f && (f[tr1::IFACE_FLAGS] & 2) && at<int32_t>(f, tr1::IFACE_SCHEME) != 3;
}
void vehicle_field(int v) {
    if (uint8_t* f = iface()) at<int32_t>(f, IFACE_VEHICLE) = v;
}

// ------------------------------------------------------------------------------------------------ the model
void turn_about(const float k[3], float a, float m[3][3]) {
    const float c = std::cos(a), s = std::sin(a), t = 1 - c;
    const float r[3][3] = {{t * k[0] * k[0] + c, t * k[0] * k[1] - s * k[2], t * k[0] * k[2] + s * k[1]},
                           {t * k[0] * k[1] + s * k[2], t * k[1] * k[1] + c, t * k[1] * k[2] - s * k[0]},
                           {t * k[0] * k[2] - s * k[1], t * k[1] * k[2] + s * k[0], t * k[2] * k[2] + c}};
    memcpy(m, r, sizeof(r));
}
// A mesh's rotation in the bike's only frame: 10 int16 (box, offset, count), then x:10 y:10 z:10 a mesh.
void mesh_rotation(int mesh, const float axis[3], float angle) {
    float m[3][3];
    turn_about(axis, angle, m);
    const float x = std::asin(clampf(-m[1][2], -1, 1));
    const float y = std::atan2(m[0][2], m[2][2]), z = std::atan2(m[1][0], m[1][1]);
    auto ten = [](float a) { return static_cast<uint32_t>(std::lround(a * 512.0f / kPi)) & 0x3FF; };
    uint8_t* frame = *reinterpret_cast<uint8_t**>(anim_rec(at<int16_t>(bike_object(), tr1::OBJECT_ANIM_INDEX)));
    *reinterpret_cast<uint32_t*>(frame + 20 + mesh * 4) = ten(x) << 20 | ten(y) << 10 | ten(z);
}
void pose_model() {
    static const float sideways[3] = {1, 0, 0};
    mesh_rotation(1, g_data.axis, -g_ride.fork);     // the fork, with the front wheel on it
    mesh_rotation(4, sideways, g_ride.stand);
}

// Turns a wheel about its axle in the item's two poses (3 rows of x, y, z, translation); `keep` takes what they were.
void spin(uint8_t* item, int mesh, float a, int32_t keep[2][12]) {
    const float c = std::cos(a), s = std::sin(a);
    const uint32_t from[2] = {ITEM_JOINTS_PREV, tr1::ITEM_JOINT_MATRICES};
    for (int p = 0; p < 2; ++p) {
        int32_t* m = reinterpret_cast<int32_t*>(item + from[p]) + mesh * 12;
        memcpy(keep[p], m, 48);
        for (int r = 0; r < 3; ++r) {
            const float y = static_cast<float>(m[r * 4 + 1]), z = static_cast<float>(m[r * 4 + 2]);
            m[r * 4 + 1] = whole(y * c + z * s);
            m[r * 4 + 2] = whole(z * c - y * s);
        }
    }
}
void unspin(uint8_t* item, int mesh, const int32_t keep[2][12]) {
    memcpy(item + ITEM_JOINTS_PREV + mesh * 48, keep[0], 48);
    memcpy(item + tr1::ITEM_JOINT_MATRICES + mesh * 48, keep[1], 48);
}
void __fastcall draw_hook(uint8_t* item) {
    if (!g_data.ready || item != bike_item()) {
        g_orig_draw(item);
        return;
    }
    const float k = clampf(global<int32_t>(tr1::RVA_FRAME_FRAC) / 256.0f, 0, 1);
    const bike::State& s = g_ride.s;
    int32_t front[2][12], rear[2][12];
    spin(item, 2, -std::fmod((g_ride.spin_f0 + (s.spin_f - g_ride.spin_f0) * k) / g_data.wheel_f, 2 * kPi), front);
    spin(item, 3, -std::fmod((g_ride.spin_r0 + (s.spin_r - g_ride.spin_r0) * k) / g_data.wheel_r, 2 * kPi), rear);
    g_orig_draw(item);
    unspin(item, 2, front);
    unspin(item, 3, rear);
}

void __fastcall control_none(int16_t) {}
// Walking into it: solid, like any object (TR3 takes this moment to get on; here she asks, see bike_offer()).
void __fastcall collision(int16_t number, uint8_t* lara, uint8_t* coll) {
    if (bike_riding() || city::tops::over(number)) return;       // (she stands on it)
    uint8_t* item = item_at(number);
    const auto touch = reinterpret_cast<int(__fastcall*)(uint8_t*, uint8_t*, int)>(g_base + RVA_TEST_BOUNDS);
    const auto push = reinterpret_cast<void(__fastcall*)(uint8_t*, uint8_t*, uint8_t*, int, int)>(g_base + RVA_ITEM_PUSH_LARA);
    if (touch(item, lara, at<int32_t>(coll, COLL_RADIUS))) push(item, lara, coll, 0, 1);
}

// ------------------------------------------------------------------------------------------------ the controls
using PadFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
PadFn pad_fn() {
    static bool tried = false;
    static PadFn fn = nullptr;
    if (!tried) {
        tried = true;
        for (const wchar_t* dll : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
            const HMODULE m = LoadLibraryExW(dll, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (m) fn = reinterpret_cast<PadFn>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
            if (fn) break;
        }
    }
    return fn;
}
bool read_pad(XINPUT_GAMEPAD* pad) {
    static int slot = -1, wait = 0;
    const PadFn get = pad_fn();
    if (!get || !game_focused()) return false;
    XINPUT_STATE st = {};
    if (slot >= 0) {
        if (get(slot, &st) == ERROR_SUCCESS) {
            *pad = st.Gamepad;
            return true;
        }
        slot = -1;
    }
    if (wait-- > 0) return false;   // looking for a pad is slow: once in two seconds
    wait = 60;
    for (DWORD i = 0; i < 4; ++i)
        if (get(i, &st) == ERROR_SUCCESS) {
            slot = static_cast<int>(i);
            *pad = st.Gamepad;
            return true;
        }
    return false;
}
float past(float v, float zone) { return std::fabs(v) < zone ? 0 : (v - (v < 0 ? -zone : zone)) / (1 - zone); }

// A drive without hands, for checking it in the game: [bike] test = on 60 g90 gl40 gr40 b60 off, in a trr_test.ini only.
// Each step is what is held (g gas, b brake, l left, r right, h rear brake, - nothing; L, R: half a turn of the bars)
// and for how many ticks; "on" waits until she stands by the bike and gets on, "off" gets off, "warp:x:z:deg" moves the
// bike (blocks), "to:x:z" rides there (no faster than the bend ahead allows).
// "parkped" / "parkmot" move the parked roadster / motorbike to Lara's
// floor and heading, including across unconnected rooms, for chase tests.
struct Step {
    char held[8] = "";
    int ticks = 0;
    float x = 0, z = 0, deg = 0;
    bool warp = false, to = false;
};
std::vector<Step> g_test;
size_t g_test_at = 0;
int g_test_tick = 0;
wchar_t g_test_line[1024] = L"";
void test_load() {                     // again and again: a new line in the file is a new drive
    wchar_t line[1024];
    if (!cfg_testing()) return;
    cfg_str(L"bike", L"test", L"", line, 1024);
    if (!wcscmp(line, g_test_line)) return;
    wcscpy_s(g_test_line, line);
    g_test.clear();
    g_test_at = 0;
    g_test_tick = 0;
    wchar_t* rest = nullptr;
    for (wchar_t* w = wcstok_s(line, L" ", &rest); w; w = wcstok_s(nullptr, L" ", &rest)) {
        Step s;
        if (swscanf_s(w, L"warp:%f:%f:%f", &s.x, &s.z, &s.deg) == 3) {
            s.warp = true;
        } else if (swscanf_s(w, L"to:%f:%f", &s.x, &s.z) == 2) {
            s.to = true;
        } else {
            size_t n = 0;
            while (*w && (*w < L'0' || *w > L'9')) {
                if (n < sizeof(s.held) - 1) s.held[n++] = static_cast<char>(*w);
                ++w;
            }
            s.ticks = _wtoi(w);
        }
        g_test.push_back(s);
    }
    log("bike: a test drive of %zu steps", g_test.size());
}
bool test_input(bike::Input* in) {
    if (g_test_at >= g_test.size()) return false;
    const Step& s = g_test[g_test_at];
    if (s.warp || !strcmp(s.held, "on") || !strcmp(s.held, "off")) return true;
    if (s.to) {
        const float off = bike::wrap(std::atan2(s.x * 1024 - g_ride.s.x, s.z * 1024 - g_ride.s.z) - g_ride.s.yaw);
        float room = 60;                                              // speed for the bend after this point
        if (g_test_at + 1 < g_test.size() && g_test[g_test_at + 1].to) {
            const Step& n = g_test[g_test_at + 1];
            const float bend = bike::wrap(std::atan2(n.x - s.x, n.z - s.z) - std::atan2(s.x * 1024 - g_ride.s.x, s.z * 1024 - g_ride.s.z));
            room = std::fmax(60.0f, 230 - 170 * std::fabs(bend));
        }
        const float left = std::hypot(s.x * 1024 - g_ride.s.x, s.z * 1024 - g_ride.s.z);
        const float fast = std::fmax(45.0f, std::fmin(230 - 150 * std::fabs(off), room + left * 0.05f));
        in->steer = clampf(off * 2.5f, -1, 1);
        if (g_ride.s.speed < fast) in->gas = 1;
        else if (g_ride.s.speed > fast + 15) in->brake = 0.6f;
        return true;
    }
    for (const char* c = s.held; *c; ++c) {
        if (*c == 'g') in->gas = 1;
        if (*c == 'b') in->brake = 1;
        if (*c == 'h') in->hand = true;
        if (*c == 'l' || *c == 'L') in->steer = *c == 'l' ? -1.0f : -0.5f;
        if (*c == 'r' || *c == 'R') in->steer = *c == 'r' ? 1.0f : 0.5f;
    }
    return true;
}

// Keys: forward = gas, back = brake (and back), left / right, jump = the rear brake. Pad: the left stick steers, the
// triggers are gas and brake; the stick forward and back work too while no trigger is used.
bike::Input read_controls() {
    bike::Input in;
    if (test_input(&in)) return in;
    if (menu_is_open() || input_gate_active() || quest_scene_on()) {
        in.brake = g_ride.s.speed > 2 ? 0.6f : 0;
        return in;
    }
    const uint32_t raw = raw_input_flags();
    if (raw & 1) in.gas = 1;
    if (raw & 2) in.brake = 1;
    const bool left = (raw & 0x404) != 0, right = (raw & 0x808) != 0;
    if (left != right) in.steer = left ? -1.0f : 1.0f;
    if (raw & tr1::IN_JUMP) in.hand = true;
    float sx = clampf(raw_input_axis(0) / 256.0f, -1, 1), sy = clampf(raw_input_axis(1) / 256.0f, -1, 1);
    XINPUT_GAMEPAD pad;
    if (read_pad(&pad)) {
        const float px = past(clampf(pad.sThumbLX / 32767.0f, -1, 1), 0.16f);
        const float py = past(clampf(pad.sThumbLY / 32767.0f, -1, 1), 0.22f);
        const float rt = past(pad.bRightTrigger / 255.0f, 0.06f), lt = past(pad.bLeftTrigger / 255.0f, 0.06f);
        if (px != 0) sx = px;
        if (rt > 0 || lt > 0) {
            sy = 0;
            in.gas = std::fmax(in.gas, rt);
            in.brake = std::fmax(in.brake, lt);
        } else if (py != 0) {
            sy = py;
        }
    }
    if (left == right && sx != 0) in.steer = sx * (0.45f + 0.55f * std::fabs(sx));   // finer near the middle
    if (!(raw & 3)) {
        if (sy > 0.35f) in.gas = std::fmax(in.gas, (sy - 0.35f) / 0.65f);
        if (sy < -0.35f) in.brake = std::fmax(in.brake, (-sy - 0.35f) / 0.65f);
    }
    return in;
}

// ------------------------------------------------------------------------------------------------ the rider
void play(int a, int frame = 0) {
    g_ride.anim = a;
    g_ride.frame = frame;
}
void put_anim(uint8_t* lara) {
    const int a = g_data.anim + g_ride.anim;
    at<int16_t>(lara, tr1::ITEM_ANIM) = static_cast<int16_t>(a);
    at<int16_t>(lara, tr1::ITEM_FRAME) = static_cast<int16_t>(first_frame(a) + g_ride.frame);
    at<int16_t>(lara, tr1::ITEM_STATE) = at<int16_t>(lara, tr1::ITEM_GOAL) = at<int16_t>(anim_rec(a), ANIM_STATE);
}
float fork_for(int a, int frame) {   // the bars' angle her hands have in this frame
    for (const Data::Fork& f : g_data.forks)
        if (f.anim == a) {
            const float u = ease(static_cast<float>(frame), 0, static_cast<float>(length(a) - 1));
            return (f.a + (f.b - f.a) * u) * kPi / 180;
        }
    return 0;
}
// the next frame; false at the end
bool run_on() { return ++g_ride.frame < length(g_ride.anim); }
void run_round() { g_ride.frame = (g_ride.frame + 1) % length(g_ride.anim); }

// Which animation, and where in it. TR3's AnimateQuad 0x9F810 walks through the states by their dispatches; here the
// turn's frame is the steering itself, so her arms, the bars and the stick agree at every moment.
void animate_rider(const bike::Input& in) {
    const bike::State& s = g_ride.s;
    const int a = g_ride.anim;
    const bool still = std::fabs(s.speed) < 3 && s.ground();
    const bool go = in.gas > 0.1f && !in.hand;
    if (s.crash > 0) {
        static const int k[4] = {A_HIT_FRONT, A_HIT_REAR, A_HIT_LEFT, A_HIT_RIGHT};
        play(k[s.crash_side]);
        return;
    }
    if (a >= A_HIT_REAR && a <= A_HIT_RIGHT) {
        if (!run_on()) play(still && !go ? A_STOP : A_DRIVE);
        return;
    }
    if (!s.ground()) {
        if (a == A_FALL) {
            if (!run_on()) play(A_FALLING);
        } else if (a != A_FALLING) {
            if (std::fmin(s.vf, s.vr) > 16) play(A_FALL);             // not for a hop
            else if (a != A_DRIVE) play(A_DRIVE);
        }
        return;
    }
    if (a == A_FALL || a == A_FALLING) {
        play(A_LAND);
        return;
    }
    if (a == A_LAND) {
        if (!run_on()) play(A_DRIVE);
        return;
    }
    if (still && !go) {
        const bool rev = in.hand && in.gas > 0.3f;
        if (a == A_IDLE) {
            if (rev) play(A_REV);
            else run_round();
        } else if (a == A_REV) {
            if (!run_on()) play(rev ? A_REV : A_IDLE);
        } else if (a == A_STOP) {
            if (!run_on()) play(A_IDLE);
        } else {
            play(A_STOP);
        }
        return;
    }
    if (a == A_IDLE || a == A_REV) play(A_STOP, length(A_STOP) - 1);
    if (g_ride.anim == A_STOP) {                                      // moving off: the foot comes up again
        g_ride.frame -= 2;
        if (g_ride.frame > 0) return;
        play(A_DRIVE);
        return;
    }
    // steering: less of it shows at speed, where the bike leans instead
    const float turn = s.steer * (1 - 0.45f * clampf(std::fabs(s.speed) / g_tuning.top, 0, 1));
    const int in_anim = turn < 0 ? A_LEFT : A_RIGHT, held = turn < 0 ? A_LEFT_HELD : A_RIGHT_HELD;
    const int last = length(in_anim) - 1, f = static_cast<int>(std::lround(std::fabs(turn) * last));
    const int want = f == 0 ? static_cast<int>(A_DRIVE) : f >= last ? held : in_anim;
    if (want == in_anim) play(in_anim, f);
    else if (g_ride.anim != want) play(want);
    else run_round();
}

// ------------------------------------------------------------------------------------------------ getting on and off
void set_vehicle(bool on) {
    if (!on) street::state().rider = {};
    vehicle_field(on ? 1 : 0);
    // The mouse turns the view about the bike now, not about the world (0x4A40).
    if (!modern()) return;
    int16_t* yaw = &global<int16_t>(tr1::RVA_MOVE_REF_YAW);
    yaw[0] = yaw[1] = static_cast<int16_t>(on ? yaw[0] - units(g_ride.s.yaw) : yaw[0] + units(g_ride.s.yaw));
    g_ride.mouse = yaw[0];
}
void new_room(int number, int16_t room) {
    if (room != at<int16_t>(item_at(number), tr1::ITEM_ROOM))
        reinterpret_cast<void(__fastcall*)(int16_t, int16_t)>(g_base + tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>(number), room);
}
void put_bike(int16_t seed = -1) {
    const bike::State& s = g_ride.s;
    uint8_t* b = bike_item();
    at<int32_t>(b, tr1::ITEM_POS_X) = whole(s.x);
    at<int32_t>(b, tr1::ITEM_POS_Y) = whole(s.y());
    at<int32_t>(b, tr1::ITEM_POS_Z) = whole(s.z);
    at<int16_t>(b, tr1::ITEM_ROT_X) = units(s.pitch());
    at<int16_t>(b, tr1::ITEM_ROT_Y) = units(s.yaw);
    at<int16_t>(b, ITEM_ROT_Z) = units(s.lean);
    int16_t room = seed >= 0 ? seed : at<int16_t>(b, tr1::ITEM_ROOM);
    GameWorld::sector(whole(s.x), whole(s.y()) - 300, whole(s.z), &room);
    new_room(g_data.item, room);
}
void update_her_room(uint8_t* lara) {
    reinterpret_cast<void(__fastcall*)(uint8_t*, int)>(g_base + RVA_UPDATE_ROOM)(lara, -381);
}
// Lara where the bike is, or off it by (dx, dz, dyaw) while she gets on, leaning with it by `lean`.
void put_lara(uint8_t* lara, float dx, float dz, float dyaw, float lean) {
    const bike::State& s = g_ride.s;
    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(s.x + dx);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(s.y());
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(s.z + dz);
    at<int16_t>(lara, tr1::ITEM_ROT_X) = units(s.pitch());
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = units(s.yaw + dyaw);
    at<int16_t>(lara, ITEM_ROT_Z) = units(lean);
    at<int16_t>(lara, tr1::ITEM_SPEED) = static_cast<int16_t>(whole(s.speed));
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(lara, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    global<int16_t>(tr1::RVA_MOVE_ANGLE) = units(s.dir);
    update_her_room(lara);
}

bool beside(uint8_t* lara, int* side) {
    const bike::State& s = g_ride.s;
    const float dx = at<int32_t>(lara, tr1::ITEM_POS_X) - s.x, dz = at<int32_t>(lara, tr1::ITEM_POS_Z) - s.z;
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    const float right = dx * c - dz * n, ahead = dx * n + dz * c;
    *side = right < 0 ? -1 : 1;
    return std::fabs(right) < 720 && std::fabs(ahead) < 560 && std::fabs(at<int32_t>(lara, tr1::ITEM_POS_Y) - s.y()) < 200;
}

// What the action key would do: 0 nothing, 1 get on, 2 get off, 3 stop first and get off then (no prompt for that).
int offer() {
    uint8_t* lara = tr1::lara_item();
    if (!lara || lara != g_loaded_item) return 0;
    if (g_ride.phase == RIDING) return g_ride.want_off ? 0 : std::fabs(g_ride.s.speed) < 26 && g_ride.s.ground() ? 2 : 3;
    int side;
    if (g_ride.phase != PARKED || at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) != 0 ||
        at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0 || (at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE))
        return 0;
    return beside(lara, &side) ? 1 : 0;
}

void get_on(uint8_t* lara) {
    Ride& r = g_ride;
    beside(lara, &r.side);
    r.phase = GETTING_ON;
    r.want_off = false;
    // the animation starts 512 units beside the bike, facing it; she is somewhere near that
    r.from_x = at<int32_t>(lara, tr1::ITEM_POS_X) - (r.s.x + r.side * BESIDE * std::cos(r.s.yaw));
    r.from_z = at<int32_t>(lara, tr1::ITEM_POS_Z) - (r.s.z - r.side * BESIDE * std::sin(r.s.yaw));
    r.from_yaw = bike::wrap(radians(at<int16_t>(lara, tr1::ITEM_ROT_Y)) - (r.s.yaw - r.side * kPi / 2));
    play(r.side < 0 ? A_ON_LEFT : A_ON_RIGHT);
    at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 1;          // her hands are busy
    memset(tr1::lara_info() + INFO_HEAD_Y, 0, 12);
    set_vehicle(true);
    log("bike: she gets on from the %s", r.side < 0 ? "left" : "right");
}
bool start_off() {
    Ride& r = g_ride;
    GameWorld w(at<int16_t>(bike_item(), tr1::ITEM_ROOM), r.s.x, r.s.y(), r.s.z);
    float y;
    if (bike::room_beside(r.s, w, -1, BESIDE, &y)) r.side = -1;       // the side its stand is on
    else if (bike::room_beside(r.s, w, 1, BESIDE, &y)) r.side = 1;
    else return false;
    r.phase = GETTING_OFF;
    r.s.speed = r.s.turn = 0;
    play(r.side < 0 ? A_OFF_LEFT : A_OFF_RIGHT);
    return true;
}
void stand_up(uint8_t* lara) {
    at<int16_t>(lara, tr1::ITEM_ANIM) = ANIM_STAND;
    at<int16_t>(lara, tr1::ITEM_FRAME) = first_frame(ANIM_STAND);
    at<int16_t>(lara, tr1::ITEM_STATE) = at<int16_t>(lara, tr1::ITEM_GOAL) = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_ROT_X) = at<int16_t>(lara, ITEM_ROT_Z) = 0;
    at<int16_t>(lara, tr1::ITEM_SPEED) = at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 0;
    memset(tr1::lara_info() + INFO_HEAD_Y, 0, 12);
}
// Between two walls there is no side to get off to. Asked a second time, she climbs over it: dark, and she stands where there is
// room (quest_carry). ends: her ride's own end.
bool off_in_the_dark(float x, float y, float z, int room, void (*ends)()) {
    static ULONGLONG asked = 0;
    const ULONGLONG t = GetTickCount64();
    const bool twice = asked && t - asked < 15000;
    asked = t;
    Carry c;
    if (!twice || quest_carrying() || !veh_rt::room_beside(x, y, z, room, 420, c)) return false;
    asked = 0;
    c.in_the_dark = ends;
    c.words = quest_in_korean() ? L"\uc548\uc7a5\uc744 \ud0c0\ub118\uc5b4 \ub0b4\ub838\ub2e4. \uc6b0\uc544\ud558\uc9c0\ub294 \uc54a\uc558\ub2e4." : L"Off over the back. It was not elegant.";
    return quest_carry(c);
}
void home_bike_ends() {
    g_ride.phase = PARKED;
    g_ride.want_off = false;
    set_vehicle(false);
    if (uint8_t* const lara = tr1::lara_item()) stand_up(lara);
    sound::engine(EngineSound(), 0, 0, 0);
    veh_rt::set_legacy_bike_state(false, g_data.item, g_ride.s.x, g_ride.s.y(), g_ride.s.z, g_ride.s.yaw, 0.0f, g_ride.s.ground());
    veh_rt::rest_boarding();
}
void stand_beside(uint8_t* lara) {   // TR3: 0x9E510
    Ride& r = g_ride;
    const float a = bike::wrap(r.s.yaw - r.side * kPi / 2);           // facing the bike
    const float x = r.s.x - BESIDE * std::sin(a), z = r.s.z - BESIDE * std::cos(a);
    float y = r.s.y();
    {
        GameWorld w(at<int16_t>(bike_item(), tr1::ITEM_ROOM), r.s.x, y, r.s.z);
        const bike::Ground g = w.at(x, y, z);
        if (!g.wall) y = g.floor;
    }
    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(x);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(y);
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(z);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = units(a);
    stand_up(lara);
    update_her_room(lara);
    r.phase = PARKED;
    veh_rt::rest_boarding();
    set_vehicle(false);
    log("bike: she gets off at %.1f %.1f", r.s.x / 1024, r.s.z / 1024);
}

// ------------------------------------------------------------------------------------------------ the tick
void camera() {
    // The engine's camera trails what it follows by four ticks of its speed, which is all the distance speed needs.
    // After a look round with the mouse the view comes back behind her.
    const float v = clampf(std::fabs(g_ride.s.speed) / g_tuning.top, 0, 1);
    global<int32_t>(RVA_CAMERA_DISTANCE) = static_cast<int32_t>(1400 - 480 * v - clampf((std::fabs(g_ride.s.speed) - 210) * 1.6f, 0, 420));
    if (!modern() || g_ride.phase == PARKED) return;
    int16_t* yaw = &global<int16_t>(tr1::RVA_MOVE_REF_YAW);
    g_ride.mouse_still = yaw[0] != g_ride.mouse ? 0 : g_ride.mouse_still + 1;
    if ((g_ride.phase == GETTING_ON || (g_ride.mouse_still > 35 && v > 0.12f)) && yaw[0] != 0) {
        const int now = yaw[0];
        yaw[0] = yaw[1] = static_cast<int16_t>(std::abs(now) < 40 ? 0 : now - now / 14 - (now > 0 ? 1 : -1));
    }
    g_ride.mouse = yaw[0];
}

void sound_tick() {
    const Ride& r = g_ride;
    const float f = static_cast<float>(r.frame);
    EngineSound e;
    e.on = r.phase == RIDING || (r.phase == GETTING_ON && r.frame > 44);
    e.rpm = r.phase == RIDING ? r.s.rpm : 1050 + 1100 * ease(f, 44, 47) * (1 - ease(f, 48, 58));   // it catches
    e.load = r.phase == RIDING ? r.s.load : 0.3f;
    e.gain = g_engine_volume;
    e.car_model = 182;
    e.redline = 6600.f;
    e.speed = r.s.speed;
    e.gear = r.s.gear + 1;
    e.shifting = r.s.shift > 0;
    sound::engine(e, r.s.x / 1024, r.s.y() / 1024, r.s.z / 1024);
}

// Kingsmere's walls and lamp posts (city_game.cpp).
void city_contact(const street::Pose& was) {
    bike::State& s = g_ride.s;
    float y = s.y(), vx = std::sin(s.dir) * s.speed, vz = std::cos(s.dir) * s.speed, speed = s.speed, turn = s.turn;
    const auto k = city::ride({was.x, was.y, was.z, was.yaw, &s.x, &y, &s.z, &s.yaw, &vx, &vz, &speed, &turn, 150.f, 470.f, 470.f, 520.f, 290.f, 9001});
    if (k.dv < .5f) return;
    s.speed = speed;
    if (k.dv > s.crash) { s.crash = k.dv; s.crash_side = std::fabs(k.lx) > std::fabs(k.lz) * .5f ? (k.lx < 0 ? 2 : 3) : k.lz > 0 ? 0 : 1; }
}

void riding(uint8_t* lara) {
    Ride& r = g_ride;
    bike::Input in = read_controls();
    if (r.want_off) {
        if (in.gas < 0.1f) r.gas_let_go = true;
        else if (r.gas_let_go) r.want_off = false;                    // gas again: she rides on after all
    }
    if (r.want_off) {
        const float steer = in.steer;
        in = bike::halt(r.s);
        in.steer = steer;
    }
    {
        // A carrier can still be linked to a distant room after a long trip.
        // Probe from the rider, whose room is resolved by the game each tick.
        GameWorld w(at<int16_t>(lara, tr1::ITEM_ROOM), r.s.x, r.s.y(), r.s.z);
        const street::Pose before{r.s.x,r.s.y(),r.s.z,r.s.yaw};
        w.vehicleItem=g_data.item;
        w.motion=true;
        bike::step(r.s, in, w, g_tuning, FOOT_LEAN);
        city_contact(before);
        street::state().rider={{r.s.x,r.s.y(),r.s.z,r.s.yaw},r.s.speed,182};
        const float blow = speeds::old(r.s.crash);
        if (blow > 14.f)
            veh_audio::push_cue_3d(veh::impact_sound(blow, true), std::fmin(1.f, .25f + blow/125.f),
                                   r.s.x/1024, r.s.y()/1024, r.s.z/1024);
        if (r.s.crash>0 && w.contactedCar) street_crash(lara,r.s.crash,false,w.contactedCar);
        if(street::state().ready){
            street::state().drag=0;
            street_contact(g_data.item,182,before,{r.s.x,r.s.y(),r.s.z,r.s.yaw},true);
            r.s.speed*=1-street::state().drag;
        }
    }
    if (r.s.crash > 0) log("bike: ran into something, %.0f, at %.1f %.1f", r.s.crash, r.s.x / 1024, r.s.z / 1024);
    if (r.s.landed > 40) log("bike: landed, %.0f, at %.1f %.1f", r.s.landed, r.s.x / 1024, r.s.z / 1024);
    animate_rider(in);
    r.stand = STAND_FOLDED;
    r.fork += clampf(fork_for(r.anim, r.frame) - r.fork, -0.12f, 0.12f);
    put_bike(at<int16_t>(lara, tr1::ITEM_ROOM));
    put_lara(lara, 0, 0, 0, r.s.lean);
    put_anim(lara);
    int16_t& head = at<int16_t>(tr1::lara_info(), INFO_HEAD_Y);       // she looks into the bend
    head = static_cast<int16_t>(head + (static_cast<int>(r.s.steer * 0x1400) - head) / 5);
    if (r.want_off && std::fabs(r.s.speed) < 1 && r.s.ground() && r.anim == A_IDLE && !start_off()) {
        r.want_off = false;
        if (!off_in_the_dark(r.s.x, r.s.y(), r.s.z, at<int16_t>(lara, tr1::ITEM_ROOM), &home_bike_ends)) street::state().blocked = 1;
        log("bike: no room to get off here");
    }
}

void ride_tick(uint8_t* lara) {
    Ride& r = g_ride;
    r.spin_f0 = r.s.spin_f;
    r.spin_r0 = r.s.spin_r;
    const float f = static_cast<float>(r.frame);
    if (r.phase == GETTING_ON) {
        const float away = 1 - ease(f, 0, 12);
        r.s.lean = PARKED_LEAN + (FOOT_LEAN - PARKED_LEAN) * ease(f, 20, 44);
        r.stand = STAND_FOLDED * ease(f, 40, 54);
        r.fork = PARKED_FORK * (1 - ease(f, 16, 30));
        put_bike();
        put_lara(lara, r.from_x * away, r.from_z * away, r.from_yaw * away, r.s.lean * ease(f, 16, 46));
        put_anim(lara);
        if (!run_on()) {
            r.phase = RIDING;
            play(A_IDLE);
        }
    } else if (r.phase == GETTING_OFF) {
        r.s.lean = FOOT_LEAN + (PARKED_LEAN - FOOT_LEAN) * ease(f, 8, 30);
        r.stand = STAND_FOLDED * (1 - ease(f, 2, 12));
        r.fork = PARKED_FORK * ease(f, 34, 48);
        put_bike();
        put_lara(lara, 0, 0, 0, r.s.lean * (1 - ease(f, 10, 34)));
        put_anim(lara);
        if (!run_on()) stand_beside(lara);
    } else {
        riding(lara);
    }
    pose_model();
    camera();
    sound_tick();
    if (r.phase == PARKED || !r.s.ground()) return;
    // the floor's triggers (music, sounds), as she would set them off on foot
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    const int x = at<int32_t>(lara, tr1::ITEM_POS_X), y = at<int32_t>(lara, tr1::ITEM_POS_Y) - 381, z = at<int32_t>(lara, tr1::ITEM_POS_Z);
    if (GameWorld::height(GameWorld::sector(x, y, z, &room), x, y, z) != tr1::NO_HEIGHT)
        reinterpret_cast<void(__fastcall*)(uint16_t*, int)>(g_base + RVA_TEST_TRIGGERS)(global<uint16_t*>(tr1::RVA_TRIGGER_INDEX), 0);
}

#include "resident_skin.inl"
#include "estate_car.inl"
#include "cycle.inl"
#include "two_wheels.inl"

// Off the bike at once, wherever that is.
void let_go(uint8_t* lara) {
    g_ride.phase = PARKED;
    g_ride.starting = g_ride.asked_on = false;
    set_vehicle(false);
    stand_up(lara);
    sound::engine(EngineSound(), 0, 0, 0);
}

void give_up(const char* where) {
    g_dead = true;
    drive.ready = false;
    resident_skin::clear();
    street::reset();
    g_data.ready = false;
    log("bike: access violation %s; no riding for this run", where);
}
bool ride_guarded(uint8_t* lara) {   // true: this was Lara's tick
    __try {
        if (veh_rt::handle_lara_tick(lara)) return true;
        if (two::now.active()) return two::tick(lara);
        if (road::ride.active()) {
            const bool handled = road::tick(lara);
            veh_rt::set_legacy_cycle_state(road::ride.active(), road::item,
                                           road::ride.s.x, road::ride.s.y(), road::ride.s.z,
                                           road::ride.s.yaw, road::ride.s.speed, road::ride.s.ground());
            return handled;
        }
        if (drive.active()) return estate_tick(lara);
        if (!g_data.ready) return false;
        if (g_ride.starting) get_on(lara);
        g_ride.starting = false;
        g_ride.missed = 0;
        if (g_ride.phase == PARKED) return false;
        if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {            // she died on it: the engine goes on from there
            let_go(lara);
            return false;
        }
        ride_tick(lara);
        veh_rt::set_legacy_bike_state(g_ride.phase != PARKED, g_data.item, g_ride.s.x, g_ride.s.y(), g_ride.s.z,
                                      g_ride.s.yaw, g_ride.s.speed, g_ride.s.ground());
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        two::reset();
        road::reset();
        give_up("while she rides");
    }
    __try {
        let_go(lara);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return true;
}
void __fastcall above_water_hook(uint8_t* lara) {
    if (boat::riding() && lara==g_loaded_item) return; // JOY boat
    if ((g_data.ready || drive.ready || road::ride.ready || veh_rt::is_ready()) &&
        lara == g_loaded_item && ride_guarded(lara)) return;
    g_orig_above_water(lara);
}

// ------------------------------------------------------------------------------------------------ the level's data
bool level_matches(int object, int item, int anim) {
    if (object < 0 || object >= tr1::OBJECT_COUNT || item < 0 || item >= 256 || anim < 0) return false;
    __try {
        uint8_t* o = g_base + tr1::RVA_OBJECTS + object * tr1::OBJECT_STRIDE;
        if (!(at<uint16_t>(o, tr1::OBJECT_FLAGS) & 1) || at<int16_t>(o, tr1::OBJECT_NMESHES) != 5) return false;
        if (at<int16_t>(item_at(item), tr1::ITEM_OBJECT) != object) return false;
        return at<int16_t>(anim_rec(anim + A_DRIVE), ANIM_STATE) == 71 && at<int16_t>(anim_rec(anim + A_IDLE), ANIM_STATE) == 85 &&
               at<int16_t>(anim_rec(anim + A_OFF_LEFT), ANIM_STATE) == 94;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool read_data(int level, Data* d) {
    if (level < 0 || level >= 0x1A) return false;
    const char* name = reinterpret_cast<const char* const*>(g_base + tr1::RVA_LEVEL_PATHS)[level];
    if (!name) return false;
    char rel[MAX_PATH];
    strncpy_s(rel, name, _TRUNCATE);
    char* dot = strrchr(rel, '.');
    if (!dot) return false;
    strcpy_s(dot, rel + sizeof(rel) - dot, ".BIK");
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%ls\\%hs", module_dir(), rel);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;   // no motorbike in this level
    char line[256];
    int count = 0, state = 0, k = 0;
    float a, b, c;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf_s(line, "object %d", &k) == 1) d->object = k;
        else if (sscanf_s(line, "item %d", &k) == 1) d->item = k;
        else if (sscanf_s(line, "anim_base %d %d", &k, &count) == 2) d->anim = k;
        else if (sscanf_s(line, "state_base %d", &k) == 1) state = k;
        else if (sscanf_s(line, "steer_axis %f %f %f", &a, &b, &c) == 3) { d->axis[0] = a; d->axis[1] = b; d->axis[2] = c; }
        else if (sscanf_s(line, "wheels %f %f", &a, &b) == 2 && a > 20 && b > 20) { d->wheel_f = a; d->wheel_r = b; }
        else if (sscanf_s(line, "fork %d %f %f", &k, &a, &b) == 3) d->forks.push_back({k, a, b});
    }
    fclose(f);
    if (count == N_ANIMS && state == 70 && level_matches(d->object, d->item, d->anim)) return true;
    log("bike: %hs does not fit the level (level data out of date?); no motorbike", rel);
    return false;
}
void load_level(int level) {
    if (g_ride.phase != PARKED) vehicle_field(0);
    g_data = Data();
    g_ride = Ride();
    sound::engine(EngineSound(), 0, 0, 0);
    Data d;
    if (read_data(level, &d)) {
        g_data = d;
        uint8_t* o = bike_object();
        at<void*>(o, tr1::OBJECT_CONTROL) = reinterpret_cast<void*>(&control_none);
        at<void*>(o, tr1::OBJECT_COLLISION) = reinterpret_cast<void*>(&collision);
        at<int16_t>(o, OBJECT_SHADOW) = 150;
        void*& draw = at<void*>(o, tr1::OBJECT_DRAW);
        if (draw != reinterpret_cast<void*>(&draw_hook)) {
            g_orig_draw = reinterpret_cast<DrawFn>(draw);
            draw = reinterpret_cast<void*>(&draw_hook);
        }
        uint8_t* it = bike_item();
        const float x = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_X)), y = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Y));
        const float z = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Z));
        {
            GameWorld w(at<int16_t>(it, tr1::ITEM_ROOM), x, y, z);
            bike::place(g_ride.s, w, x, y, z, radians(at<int16_t>(it, tr1::ITEM_ROT_Y)));
        }
        g_ride.s.lean = PARKED_LEAN;
        g_ride.fork = PARKED_FORK;
        put_bike();
        pose_model();
        g_data.ready = true;
        log("bike: item %d at %.2f %.2f, room %d, floor %.0f; riding animations from %d; %d pictures in the level", d.item, x / 1024,
            z / 1024, at<int16_t>(it, tr1::ITEM_ROOM), g_ride.s.y(), d.anim, global<uint16_t>(tr1::RVA_TEX_COUNT));
    }
    // Cars and bicycle are decoupled from GYM.BIK so missing .BIK never disables them.
    // Clear resident_skin before veh_rt installs its wrappers so the chain is always rebuilt cleanly.
    resident_skin::clear();
    estate_load(level);
    if (level == 0) resident_skin::load();
    if (level == 0) road::load();
    two::load();
}

void test_tick() {
    static int since = 0;
    if (++since % 15 == 0) test_load();
    if (g_test_at >= g_test.size() || global<int32_t>(tr1::RVA_LEVEL_TIMER) < 90) return;
    const Step& s = g_test[g_test_at];
    const bike::State& b = g_ride.s;
    bool done;
    if (!strcmp(s.held,"parkped") || !strcmp(s.held,"parkmot")) {
        const bool pedal = !strcmp(s.held,"parkped");
        auto* lara = tr1::lara_item();
        if (lara && !bike_riding() && (!pedal || road::ride.ready)) {
            const int16_t room = at<int16_t>(lara,tr1::ITEM_ROOM);
            const float x = float(at<int32_t>(lara,tr1::ITEM_POS_X));
            const float y = float(at<int32_t>(lara,tr1::ITEM_POS_Y));
            const float z = float(at<int32_t>(lara,tr1::ITEM_POS_Z));
            const float yaw = radians(at<int16_t>(lara,tr1::ITEM_ROT_Y));
            GameWorld w(room,x,y,z,pedal ? 875 : 760);
            const auto ground = w.at(x,y,z);
            if (!ground.wall && std::fabs(ground.floor-y)<220.f) {
                if (pedal) {
                    bike::place(road::ride.s,w,x,y,z,yaw,cycle::axle);
                    road::put(room);
                } else {
                    bike::place(g_ride.s,w,x,y,z,yaw);
                    g_ride.s.lean=PARKED_LEAN;
                    put_bike(room);
                }
                // An unmounted relocation bypasses the rider's normal dismount
                // sync. Move its collision proxy and interpolation origin too.
                const int item = pedal ? road::item : g_data.item;
                const auto& parked = pedal ? road::ride.s : g_ride.s;
                veh_rt::notify_traffic_pose(item, at<int16_t>(item_at(item),tr1::ITEM_OBJECT),
                    parked.x, parked.y(), parked.z, parked.yaw, at<int16_t>(item_at(item),tr1::ITEM_ROOM), true);
                log("bike: parked %s in room %d",pedal ? "bicycle" : "motorbike",room);
            }
        }
        done=true;
    } else if (s.warp) {
        GameWorld w(at<int16_t>(bike_item(), tr1::ITEM_ROOM), b.x, b.y(), b.z);
        bike::place(g_ride.s, w, s.x * 1024, b.y(), s.z * 1024, s.deg * kPi / 180);
        g_ride.s.lean = g_ride.phase == PARKED ? PARKED_LEAN : 0;
        put_bike();
        done = true;
    } else if (!strcmp(s.held, "on")) {
        if (g_ride.phase == PARKED && g_test_tick >= s.ticks && offer() == 1) bike_act();
        done = g_ride.phase == RIDING;
    } else if (!strcmp(s.held, "off")) {
        if (g_ride.phase == RIDING && !g_ride.want_off) bike_act();
        done = g_ride.phase == PARKED;
    } else if (s.to) {
        done = std::hypot(s.x * 1024 - b.x, s.z * 1024 - b.z) < 1300 || g_test_tick >= 600;
        if (g_test_tick >= 600) log("bike: did not get to %.1f %.1f", s.x, s.z);
    } else {
        done = g_test_tick >= s.ticks;
    }
    if ((g_test_tick % 5 == 0 && g_ride.phase != PARKED) || done)
        log("bike: test %zu %s t%d: %.2f %.2f y %.0f yaw %.0f lean %.0f pitch %.0f speed %.0f turn %.3f rpm %.0f gear %d anim %d/%d"
            " phase %d missed %d", g_test_at, s.held, g_test_tick, b.x / 1024, b.z / 1024, b.y(), b.yaw * 57.3f, b.lean * 57.3f,
            b.pitch() * 57.3f, b.speed, b.turn, b.rpm, b.gear + 1, g_ride.anim, g_ride.frame, g_ride.phase, g_ride.missed);
    ++g_test_tick;
    if (!done) return;
    g_test_tick = 0;
    if (++g_test_at == g_test.size()) log("bike: test drive over");
}

// Runs only on the game thread. Do not carry the old room, motion or
// camera interpolation across a checkpoint boundary.
bool road_trip(uint8_t* lara,const roads::Point& p,bool scene=false) {
    if (!lara || two::now.active() || (quest_scene_on() && !scene) || drive.active() || p.room<0 || p.room>=global<int16_t>(tr1::RVA_ROOM_COUNT) ||
        at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0 ||
        at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0) return false;
    const bool pedal=road::ride.active();
    const bool motor=g_data.ready && g_ride.phase!=PARKED;
    if ((pedal && road::ride.phase!=RIDING) || (motor && g_ride.phase!=RIDING) ||
        (!bike_riding() && (at<int16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE))) return false;
    const int16_t room=int16_t(p.room);
    const float x=float(p.x), y=float(p.y), z=float(p.z), yaw=p.yaw*kPi/180.f;
    GameWorld w(room,x,y,z,pedal || motor ? 875 : 1200);
    const auto floor=w.at(x,y,z);
    if (floor.wall || std::fabs(floor.floor-y)>128.f || !veh_rt::drive_checkpoint(lara,p,pedal || motor)) return false;
    if (pedal) {
        bike::place(road::ride.s,w,x,y,z,yaw,cycle::axle);
        road::ride.hop={};
        road::ride.stop=false;
        road::ride.mouse=0;
        road::put(room);
    } else if (motor) {
        bike::place(g_ride.s,w,x,y,z,yaw);
        g_ride.want_off=false;
        g_ride.mouse=0;
        put_bike(room);
    }
    const int index=int((lara-global<uint8_t*>(tr1::RVA_ITEMS_PTR))/tr1::ITEM_STRIDE);
    new_room(index,room);
    at<int32_t>(lara,tr1::ITEM_POS_X)=p.x;
    at<int32_t>(lara,tr1::ITEM_POS_Y)=p.y;
    at<int32_t>(lara,tr1::ITEM_POS_Z)=p.z;
    at<int16_t>(lara,tr1::ITEM_ROT_Y)=units(yaw);
    at<int16_t>(lara,tr1::ITEM_SPEED)=at<int16_t>(lara,tr1::ITEM_FALL_SPEED)=0;
    auto* ref=&global<int16_t>(tr1::RVA_MOVE_REF_YAW);
    ref[0]=ref[1]=0;
    global<int16_t>(tr1::RVA_MOVE_ANGLE)=units(yaw);
    const float back=pedal || motor ? 1450.f : 2780.f;
    const int32_t eye[]={p.x-whole(back*std::sin(yaw)),p.y-980,p.z-whole(back*std::cos(yaw))};
    const int32_t target[]={p.x,p.y-520,p.z};
    auto* cam=g_base+tr1::RVA_CAMERA_POS_X;
    auto* tgt=g_base+tr1::RVA_CAMERA_TARGET_X;
    std::memcpy(cam,eye,sizeof eye);
    std::memcpy(tgt,target,sizeof target);
    at<int16_t>(cam,12)=at<int16_t>(tgt,12)=room;
    return true;
}

void level_tick() {
    uint8_t* lara = tr1::lara_item();
    uint8_t* items = g_base ? global<uint8_t*>(tr1::RVA_ITEMS_PTR) : nullptr;
    const uintptr_t ip = reinterpret_cast<uintptr_t>(items);
    const uintptr_t lp = reinterpret_cast<uintptr_t>(lara);
    const bool ptrs_coherent = (ip != 0u && lp >= ip &&
                                ((lp - ip) % tr1::ITEM_STRIDE) == 0u &&
                                ((lp - ip) / tr1::ITEM_STRIDE) < 255u);
    const int level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    if (lara != g_loaded_item || level != g_loaded_level || (g_loaded_item && !ptrs_coherent)) {
        two::reset();
        road::reset();
        estate_reset();
        if (lara && ptrs_coherent) {
            g_loaded_item = lara;
            g_loaded_level = level;
            load_level(level);
        } else {
            g_loaded_item = nullptr;
            g_loaded_level = -1;
            g_data.ready = false;
            veh_rt::on_level_exit(false);
        }
    }
    veh_rt::pre_tick(lara);
    const auto helm=boat::riding()?read_controls():bike::Input{}; // JOY boat
    boat::tick(ptrs_coherent && level==0?lara:nullptr,helm.gas-helm.brake,helm.steer);
    const bool home=ptrs_coherent && level==0 && veh_rt::is_ready();
    roads::available().store(home);
    warps::available().store(home && city::rooms_ready());
    if (!menu_is_open()) {
        const int stop=roads::pending().exchange(-1);
        if (stop>=0 && stop<roads::count) {
            const bool moved=home && road_trip(lara,roads::points[stop]);
            log("road: checkpoint %d %s",stop+1,moved ? "ready" : "unavailable");
        }
    }
    if (!g_data.ready && !drive.ready && !road::ride.ready && !veh_rt::is_ready()) return;
    veh_rt::set_legacy_bike_state(g_data.ready && g_ride.phase != PARKED, g_data.item,
                                  g_ride.s.x, g_ride.s.y(), g_ride.s.z, g_ride.s.yaw, g_ride.s.speed, g_ride.s.ground());
    veh_rt::set_legacy_cycle_state(road::ride.active(), road::item,
                                   road::ride.s.x, road::ride.s.y(), road::ride.s.z, road::ride.s.yaw,
                                   road::ride.s.speed, road::ride.s.ground());
    if (two::now.active()) { two::missed(lara); return; }
    if (road::ride.active()) {
        if (++road::ride.missed > 2) {
            road::leave(lara);
            veh_rt::set_legacy_cycle_state(road::ride.active(), road::item,
                                           road::ride.s.x, road::ride.s.y(), road::ride.s.z,
                                           road::ride.s.yaw, road::ride.s.speed, road::ride.s.ground());
        }
        return;
    }
    if (g_data.ready && cfg_testing() && !drive.active()) test_tick();
    if (drive.active() && ++drive.missed > 2) {
        if (drive.phase != PARKED) estate_camera(false);
        drive.request = drive.stop = false;
        drive.phase = PARKED;
        drive.car.speed = 0;
        estate_pose(0);
        estate_unselect();
        at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 0;
        sound::engine(EngineSound(), 0, 0, 0);
    }
    g_ride.starting = g_ride.asked_on && g_ride.phase == PARKED && offer() == 1;
    g_ride.asked_on = false;
    if (g_ride.phase != PARKED && ++g_ride.missed > 2) {   // she is in water (a cheat, a script): no bike there
        log("bike: she left it without getting off");
        g_ride.phase = PARKED;
        set_vehicle(false);
        at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 0;
        sound::engine(EngineSound(), 0, 0, 0);
        veh_rt::set_legacy_bike_state(false, g_data.item, g_ride.s.x, g_ride.s.y(), g_ride.s.z,
                                      g_ride.s.yaw, 0.0f, g_ride.s.ground());
    }
    if (quest_mod.available) return;                    // the quests' prompt asks (quest.cpp)
    static bool held = false;
    const bool act = (raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN)) != 0;
    if (act && !held && bike_offer()) bike_act();
    held = act;
}
// The list of places sends her when her own turn is over: the engine gives an item another room only at the end of the tick, and
// moved before it she would look for the new floor in the room she came from. None there: she was thrown to the sky.
void sent(uint8_t* lara) {
    if (menu_is_open()) return;
    const bool home=lara && roads::available().load();
    const int place=warps::pending().exchange(-1);
    if (place>=0) {
        const bool free=home && !bike_riding() && !veh_rt::is_bailing() && !city::bus_aboard() && !quest_staged() && !quest_scene_on() &&
            !strip::flying && !boat::riding() && at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0;
        const auto& piece=warps::places[place];
        const bool strip_=piece.kind==warps::Strip;                     // the grass behind the house: the strip sets her down itself
        const bool there=!free ? false : !strip_ ? city::rooms_warp(lara,place) :
            strip::hooks.test && city::rooms_here()<0 && at<int16_t>(lara,tr1::ITEM_STATE)==tr1::AS_STOP;
        if (there && piece.gates && (strip_ || piece.kind==warps::Parlour || piece.kind==warps::Quay)) venice::call(unsigned(piece.gates));
        if (there && (piece.kind==warps::Slip || piece.kind==warps::School)) rig::call(unsigned(piece.gates));
        if (there && strip_) {
            year::go_at(almanac::day_of(12,28),22.f);
            strip::hooks.test(piece.room);
        }
        if (!there) { log("warp: %d not from here",place); city::rooms_say("kd_nowarp",L""); }
        else if (const auto& to=warps::places[place]; to.kind==warps::Sea) seaplay::call(to.gates/4,to.gates%4);
        else if (to.kind==warps::Street && to.room) { moments::visit(to.gates); if (!strcmp(to.room,"whale")) whale::arm(); }
    }
}
void bike_pre() {
    if (g_dead) return;
    __try {
        level_tick();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        give_up("while the level's bike was set up");
    }
}
void bike_post() {
    if (g_dead) return;
    __try {
        veh_rt::post_tick(tr1::lara_item());
        sent(tr1::lara_item());
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

float cfg_float(const wchar_t* key, float def, float lo, float hi) {
    wchar_t buf[24], d[24];
    swprintf_s(d, L"%g", def);
    cfg_str(L"bike", key, d, buf, 24);
    return clampf(static_cast<float>(_wtof(buf)), lo, hi);
}

bool bike_init() {
    if (!cfg_int(L"bike", L"enabled", 1)) return false;
    const float steering = cfg_float(L"steering", 1, 0.4f, 2.5f);
    g_tuning.top = cfg_float(L"top_speed", g_tuning.top, 60, 320);
    g_tuning.accel = cfg_float(L"acceleration", g_tuning.accel, 1, 15);
    speeds::choose(static_cast<float>(cfg_int(L"vehicles", L"vehicle_speed", 100)));
    speeds::quicken(g_tuning);                                // 210 is 460 today (pace.h)
    g_tuning.circle /= steering;
    g_tuning.side *= steering;
    g_engine_volume = cfg_float(L"engine_volume", 100, 0, 200) / 100;
    test_load();
    if (!g_hooked) {
        static const uint8_t expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10};
        void* orig = nullptr;
        if (!install_entry_hook(g_base + RVA_LARA_ABOVE_WATER, expect, sizeof(expect), 5, reinterpret_cast<void*>(&above_water_hook), &orig)) {
            log("bike: LaraAboveWater hook not installed; no riding");
            return false;
        }
        g_orig_above_water = reinterpret_cast<LaraFn>(orig);
        g_hooked = true;
    }
    bike_mod.on = true;
    veh_rt::init();
    level_lifecycle_register([](int, bool exiting) {
        if (exiting) bike_level_end();
    });
    log("bike: hooked LaraAboveWater at +0x%X; top speed %.0f, acceleration %.1f, steering x%.2f", RVA_LARA_ABOVE_WATER, g_tuning.top,
        g_tuning.accel, steering);
    return true;
}

}  // namespace

bool bike_riding() {
    if (boat::riding()) return true; // JOY boat
    return veh_rt::is_riding() || two::now.active() || road::ride.active() || drive.active() ||
           (g_data.ready && (g_ride.phase != PARKED || g_ride.starting));
}

// Only while she rides, and nothing of the town's two-wheelers: road_trip() would lend her a car on foot.
bool ride_trip(uint8_t* lara, const roads::Point* p) {
    if (!lara || two::now.active() || drive.active()) return false;
    veh_rt::Drives d;
    const bool can = (road::ride.active() && road::ride.phase == RIDING) || (g_data.ready && g_ride.phase == RIDING) || veh_rt::drives(d);
    return can && (!p || road_trip(lara, *p, true));
}

bool two_riding(float* half, float* length) {
    if (two::now.thing < 0) return false;
    if (half) *half = two::pedals() ? 130.f : 160.f;
    if (length) *length = two::now.kind.axle + two::now.kind.radius;
    return true;
}
// Words for the action key beside one of Kingsmere's two-wheelers or on it; nullptr: it has nothing to do with them.
const wchar_t* two_prompt(bool ko) {
    int k = 0;
    city::TwoNear n;
    city::TwoKind kind = two::now.kind;
    __try { k = two::offer(tr1::lara_item(), &n); } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
    if (!k) return nullptr;
    if (bike_stopping()) return ko ? L"\uba48\ucd94\ub294 \uc911" : L"Stopping";
    if (k == 2) return ko ? L"\ub0b4\ub9ac\uae30" : L"Get off";
    if (k != 1 && k != 4) return L"";
    if (!city::two_kind(n.kind, kind)) return nullptr;
    const int which = kind.pedals ? 2 : kind.mass > 150 ? 0 : 1;
    static const wchar_t* const en[2][3] = {{L"Ride motorcycle", L"Ride moped", L"Ride bicycle"},
                                            {L"Pick up motorcycle", L"Pick up moped", L"Pick up bicycle"}};
    static const wchar_t* const kr[2][3] = {
        {L"\uc624\ud1a0\ubc14\uc774 \ud0c0\uae30", L"\uc2a4\ucfe0\ud130 \ud0c0\uae30", L"\uc790\uc804\uac70 \ud0c0\uae30"},
        {L"\uc624\ud1a0\ubc14\uc774 \uc77c\uc73c\ud0a4\uae30", L"\uc2a4\ucfe0\ud130 \uc77c\uc73c\ud0a4\uae30", L"\uc790\uc804\uac70 \uc77c\uc73c\ud0a4\uae30"}};
    return (ko ? kr : en)[k == 4][which];
}
bool bike_stopping() {
    return (two::now.thing >= 0 && two::now.r.phase == RIDING && two::now.r.want_off) || (g_ride.phase == RIDING && g_ride.want_off) ||
           (road::ride.phase == RIDING && road::ride.stop) || (drive.phase == RIDING && drive.stop);
}
bool cycle_prompt() { return road::ride.ready && (road::ride.active() || road::offer()==1); }
bool cycle_intro(bool allowed) {
    auto& r=road::ride;
    if (!r.ready) return false;
    if (!allowed || r.active()) {
        r.intro=0;
        return false;
    }
    if (!r.seen && road::close_to(tr1::lara_item(),1580)) {
        r.seen=true;
        r.intro=99;
        log("cycle: first approach");
    }
    if (r.intro==99) {
        bool ok=sound::play("cycle_again");
        if(cfg_testing())log("cycle: voice %d",int(ok));
    }
    if (!r.intro) return false;
    --r.intro;
    return true;
}
bool estate_car_prompt() { return drive.ready && (drive.active() || estate_offer() == 1); }
bool estate_car_blocks(double x,double y,double z,double radius,double fromX,double fromZ,bool ignoreDriver) {
    if (veh_rt::blocks_npc(x, y, z, radius, fromX, fromZ, ignoreDriver)) return true;
    if (!drive.ready) return false;
    // When veh_rt owns item 239 (moorland90) and legacy estate drive is inactive, do not keep a ghost OBB at Market Mews.
    if (veh_rt::is_ready() && !drive.active()) return false;
    if (drive.item!=street::wagon && std::fabs(y-drive.homeCar.y)<850) {
        const float d=estate::distance(drive.homeCar,float(x),float(z));
        if(d<radius && d<estate::distance(drive.homeCar,float(fromX),float(fromZ)))return true;
    }
    if(ignoreDriver && drive.active())return false;
    if(std::fabs(y-drive.car.y)>850)return false;
    const float d = estate::distance(drive.car,float(x),float(z));
    return d < radius && d < estate::distance(drive.car,float(fromX),float(fromZ));
}

int bike_offer() {
    __try {
        if (const int k = two::offer(tr1::lara_item())) return k < 0 ? 0 : k;
        const int vo = veh_rt::offer(tr1::lara_item(), nullptr, false);
        if (vo || veh_rt::is_riding()) return vo;
        const int roadster=road::offer();
        if (roadster || road::ride.active()) return roadster;
        const int car = estate_offer();
        if (car || drive.active()) return car;
        return g_data.ready ? offer() : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool bike_offer_at(float& x, float& z) {      // THOUGHT: city_talk.inl
    __try {
        uint8_t* lara = tr1::lara_item();
        city::TwoNear n;
        const int k = two::offer(lara, &n);
        if (k == 1 || k == 4) { x = n.x; z = n.z; return true; }
        if (veh_rt::offer_at(lara, x, z)) return true;
        const int item = road::offer() == 1 ? 240 : estate_offer() == 1 ? drive.candidate : -1;
        if (item >= 0) {
            x = static_cast<float>(at<int32_t>(item_at(item), tr1::ITEM_POS_X));
            z = static_cast<float>(at<int32_t>(item_at(item), tr1::ITEM_POS_Z));
            return true;
        }
        if (g_data.ready && offer() == 1) { x = g_ride.s.x; z = g_ride.s.z; return true; }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
unsigned pad_cross() {
    XINPUT_GAMEPAD pad = {};
    return read_pad(&pad) ? pad.wButtons & 15u : 0u;
}
void bike_act() {
    if (veh_rt::boarding_rests() && !bike_riding()) return;             // the press that got her off, or one more in haste
    if (two::act(tr1::lara_item())) return;
    if (veh_rt::act(tr1::lara_item())) return;
    if (road::ride.active()) {
        if (road::ride.phase==RIDING) road::ride.stop=true;
        return;
    }
    if (road::offer()==1) { road::ride.request=true; return; }
    if (drive.active()) {
        if (drive.phase == RIDING) drive.stop = true;
        return;
    }
    if (estate_offer() == 1) {
        drive.requested=drive.candidate;
        drive.request=true;
        return;
    }
    if (g_ride.phase == PARKED) g_ride.asked_on = true;
    else if (g_ride.phase == RIDING && !g_ride.want_off) {
        g_ride.want_off = true;
        g_ride.gas_let_go = false;
    }
}
void bike_level_end() {
    boat::leave(); // JOY boat
    veh_rt::on_level_exit(false);
    resident_skin::clear();
    two::reset();
    if (road::ride.ready) g_loaded_item=nullptr;
    road::reset();
    street::reset();
    if (drive.ready) {
        drive = EstateSession();
        g_loaded_item = nullptr;
        __try { vehicle_field(0); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    g_loaded_item = nullptr;
    if (g_ride.phase == PARKED) return;
    g_ride.phase = PARKED;
    __try {
        vehicle_field(0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

Mod bike_mod = {"bike", nullptr, bike_init, bike_pre, bike_post, nullptr, false, false};   // no menu entry

}  // namespace trmod
