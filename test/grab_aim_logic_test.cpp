// Offline logic test for grab.cpp and aim.cpp: a fake game image in memory with the real weapon table values (read
// from tomb1_orig.dll) and the structures the mods touch. The level geometry for the ledge probe is a fake floor
// function (g_grab_floor_height) instead of the engine's GetFloor/GetHeight.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
extern int (*g_grab_floor_height)(int x, int y, int z, int16_t room);
static int g_cfg_air = 1, g_cfg_climb = 1;
static const wchar_t* g_cfg_climb_speed = L"1.5";
static int g_extra_steps = 0;
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t* key, int def) {
    if (wcscmp(key, L"air") == 0) return g_cfg_air;
    if (wcscmp(key, L"climb") == 0) return g_cfg_climb;
    return def;
}
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    wcscpy_s(out, n, wcscmp(key, L"climb_speed") == 0 ? g_cfg_climb_speed : def);
}
void lara_extra_steps(int n) { g_extra_steps += n; }
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static uint8_t* alloc(size_t n) { return static_cast<uint8_t*>(VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)); }
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_item = nullptr;
static uint8_t* g_iface = nullptr;

// ---- fake level: flat ground at y = 0; a raised block whose top is g_ledge_top, starting g_ledge_at units ahead
// along +z (or +x when g_ledge_on_x). Engine Y grows downward, so a ledge 800 units up has top -800.
static bool g_has_ledge = false, g_ledge_on_x = false, g_all_walls = false;
static int g_ledge_at = 300, g_ledge_top = -800;
static int g_probe_calls = 0, g_last_room = -1;
static int fake_floor(int x, int, int z, int16_t room) {
    ++g_probe_calls;
    g_last_room = room;
    if (g_all_walls) return tr1::NO_HEIGHT;
    const int along = g_ledge_on_x ? x : z;
    if (g_has_ledge && along >= g_ledge_at) return g_ledge_top;
    return 0;
}
static void level(bool ledge, int at = 300, int top = -800, bool on_x = false) {
    g_has_ledge = ledge; g_ledge_at = at; g_ledge_top = top; g_ledge_on_x = on_x; g_all_walls = false;
}

// The four shipped entries (values printed from tomb1_orig.dll .data:0x11C6C0).
static void fill_weapon_table() {
    struct W { int16_t lock[4], left[4], right[4], speed, acc; int32_t height, dmg, dist; int16_t recoil, flash, sample; };
    const W w[4] = {
        {{-10920, 10920, -10920, 10920}, {-30940, 10920, -14560, 14560}, {-10920, 30940, -14560, 14560}, 1820, 1456, 650, 1, 8192, 9, 3, 8},
        {{-10920, 10920, -10920, 10920}, {-30940, 10920, -14560, 14560}, {-10920, 30940, -14560, 14560}, 1820, 1456, 650, 2, 8192, 9, 3, 44},
        {{-10920, 10920, -10920, 10920}, {-30940, 10920, -14560, 14560}, {-10920, 30940, -14560, 14560}, 1820, 1456, 650, 1, 8192, 3, 2, 43},
        {{-10920, 10920, -10010, 10010}, {-30940, 10920, -14560, 14560}, {-10920, 30940, -14560, 14560}, 1820, 0, 500, 4, 8192, 9, 3, 45},
    };
    for (int k = 0; k < 4; ++k) {
        uint8_t* e = g_base + tr1::RVA_WEAPON_TABLE + k * tr1::WEAPON_STRIDE;
        memcpy(e, w[k].lock, 8); memcpy(e + 8, w[k].left, 8); memcpy(e + 16, w[k].right, 8);
        put<int16_t>(e, 0x18, w[k].speed); put<int16_t>(e, 0x1A, w[k].acc);
        put<int32_t>(e, 0x1C, w[k].height); put<int32_t>(e, 0x20, w[k].dmg); put<int32_t>(e, 0x24, w[k].dist);
        put<int16_t>(e, 0x28, w[k].recoil); put<int16_t>(e, 0x2A, w[k].flash); put<int16_t>(e, 0x2C, w[k].sample);
    }
}

static void setup_world() {
    g_base = alloc(0x430000);
    g_iface = alloc(0x1000);
    g_iface[tr1::IFACE_FLAGS] = 2;                       // modern controls
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 0);
    put<int32_t>(g_iface, tr1::IFACE_PAD_SCHEME, 0);
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, g_iface);
    g_item = alloc(0x400);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_item);
    fill_weapon_table();
    g_grab_floor_height = fake_floor;
}

struct Pose { int16_t state; int y = 0; int16_t fall = 0; int16_t speed = 30; int16_t dir = 0; bool airborne = false; };
static void set_pose(const Pose& p, int16_t gun = 0, int16_t water = 0, int16_t hp = 1000) {
    put<int32_t>(g_item, tr1::ITEM_STATE, (static_cast<int32_t>(p.state) << 16) | static_cast<uint16_t>(p.state));
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, hp);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, p.airborne ? tr1::ITEM_AIRBORNE : 0);
    put<int32_t>(g_item, tr1::ITEM_POS_X, 0);
    put<int32_t>(g_item, tr1::ITEM_POS_Y, p.y);
    put<int32_t>(g_item, tr1::ITEM_POS_Z, 0);
    put<int16_t>(g_item, tr1::ITEM_ROOM, 7);
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, p.fall);
    put<int16_t>(g_item, tr1::ITEM_SPEED, p.speed);
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, p.dir);
    put<int16_t>(g_base, tr1::RVA_MOVE_ANGLE, p.dir);
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, gun);
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_WATER_STATUS, water);
}
static void tick_pre(uint32_t raw, int16_t cc2 = 0) {
    put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, raw);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES, 0);
    put<int16_t>(g_base, tr1::RVA_INPUT_AXES + 2, cc2);
    grab_mod.pre();
}
static void scene(const Pose& p, uint32_t raw, int16_t cc2 = 0, int16_t gun = 0, int16_t water = 0, int16_t hp = 1000) {
    set_pose(p, gun, water, hp);
    tick_pre(raw, cc2);
}
static void set_state(int16_t s) { put<int32_t>(g_item, tr1::ITEM_STATE, (static_cast<int32_t>(s) << 16) | static_cast<uint16_t>(s)); }
static uint32_t input() { return get<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS); }
static const uint32_t A = tr1::IN_ACTION_MODERN;
static void reinit() { grab_mod.init(); grab_mod.on = true; }
// a jump that caught a ledge: reaching (key on), the engine catches during the tick, then post()
static void catch_ledge(int16_t rot_y) {
    Pose reach{tr1::ST_REACH}; reach.y = -300; reach.fall = 10; reach.dir = rot_y; reach.airborne = true;
    scene(reach, 0x1);
    set_state(tr1::ST_HANG);
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_GUN_STATUS, 1);   // the engine marks the hands busy
    grab_mod.post();
}
static void hang_pose(int16_t rot_y = 0) { Pose h{tr1::ST_HANG}; h.dir = rot_y; set_pose(h, 1); }   // gun_status 1 while hanging

int main() {
    setup_world();
    reinit();

    printf("1. Auto grab in a forward jump: only with a reachable ledge ahead\n");
    Pose jump{tr1::ST_FORWARD_JUMP}; jump.y = -200; jump.fall = -60; jump.airborne = true;   // still rising 300 units
    level(false);
    scene(jump, 0x1, 256);
    check(input() == 0x1, "flat ground ahead: no grab key, so no arms-up pose");
    level(true, 300, -1000);                                   // ledge top 800 above her feet, 300 units ahead
    g_probe_calls = 0;
    scene(jump, 0x1, 256);
    check(input() == (0x1 | A), "ledge 800 up, 300 ahead: grab key on, other bits kept");
    check(g_probe_calls > 0 && g_last_room == 7, "probe asked the engine floor lookup, starting from her room");
    level(true, 300, -2500);
    scene(jump, 0x1, 256);
    check(input() == 0x1, "ledge far above what the hands can reach: untouched");
    level(true, 2000, -1000);
    scene(jump, 0x1, 256);
    check(input() == 0x1, "ledge too far ahead for this jump: untouched");
    Pose strong = jump; strong.fall = -104;                    // rises another ~900: she simply lands on a low ledge
    level(true, 300, -600);
    scene(strong, 0x1, 256);
    check(input() == 0x1, "ledge she will clear and land on: untouched (no hang for nothing)");
    level(true, 300, -1700);
    scene(strong, 0x1, 256);
    check(input() == (0x1 | A), "ledge above her landing height but within reach at the top of the jump: grab key on");
    Pose falling = jump; falling.fall = 20;
    level(true, 300, -500);
    scene(falling, 0x1, 256);
    check(input() == (0x1 | A), "falling short of a ledge just above her feet: grab key on");
    level(true, 300, -260);
    scene(falling, 0x1, 256);
    check(input() == 0x1, "ledge only 60 above her feet (under half a click): she lands on it, untouched");
    g_all_walls = true;
    scene(jump, 0x1, 256);
    check(input() == 0x1, "only wall sectors (NO_HEIGHT) ahead: untouched");
    Pose east = jump; east.dir = 0x4000;                        // moving along +x
    level(true, 300, -1000, true);
    scene(east, 0x1, 256);
    check(input() == (0x1 | A), "probe follows the movement direction (+x)");
    level(true, 300, -1000, false);
    scene(east, 0x1, 256);
    check(input() == 0x1, "ledge only off to the side (+z) while moving +x: untouched");
    level(false);
    Pose reach{tr1::ST_REACH}; reach.y = -300; reach.airborne = true;
    scene(reach, 0x0);
    check(input() == A, "already reaching: key stays on");
    level(true, 300, -1000);
    scene(jump, 0x1, 256, 4);
    check(input() == 0x1, "weapons out (gun status 4): untouched, the key is 'fire'");
    scene(jump, 0x1, 256, 0, 1);
    check(input() == 0x1, "underwater: untouched");
    scene(jump, 0x1, 256, 0, 0, 0);
    check(input() == 0x1, "dead: untouched");
    Pose back{tr1::ST_BACK_JUMP}; back.y = -200; back.airborne = true;
    scene(back, 0x2);
    check(input() == 0x2, "back jump: untouched");
    Pose fall{tr1::ST_FAST_FALL}; fall.y = -200; fall.fall = 30; fall.airborne = true;
    scene(fall, 0x1);
    check(input() == 0x1, "free fall: untouched");
    g_cfg_air = 2; reinit();
    level(false);
    scene(jump, 0x1, 256);
    check(input() == (0x1 | A), "air=2: every forward jump reaches, as before");
    g_cfg_air = 0; reinit();
    level(true, 300, -1000);
    scene(jump, 0x1, 256);
    check(input() == 0x1, "air=0: never");
    g_cfg_air = 1; reinit();

    printf("2. Up-jump next to a ledge\n");
    Pose up{tr1::ST_UP_JUMP}; up.y = 0; up.fall = 0; up.speed = 0;
    level(true, 200, -700);
    scene(up, 0x0);
    check(input() == A, "standing up-jump, ledge 700 up right in front: grab key on");
    level(true, 200, -1500);
    scene(up, 0x0);
    check(input() == 0x0, "ledge 1500 up before the launch: out of reach yet");
    Pose up2 = up; up2.y = -100; up2.fall = -104; up2.airborne = true;
    scene(up2, 0x0);
    check(input() == A, "same ledge once launched (rises ~900 more): grab key on");
    level(true, 200, -700);
    Pose up3 = up; up3.y = -100; up3.fall = -98; up3.airborne = true;          // rising past a ledge that is lower than the top
    scene(up3, 0x0);
    check(input() == A, "up-jump rising past a lower ledge: key stays on (she cannot land on a ledge in front of her)");
    level(true, 200, -1500);
    level(false);
    scene(up2, 0x0);
    check(input() == 0x0, "up-jump with nothing above: untouched (no arms-up pose)");

    printf("3. Climb straight up after an automatic grab\n");
    level(true, 300, -1000);
    put<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW, 0);
    catch_ledge(0);
    hang_pose();
    tick_pre(0x0);
    check(input() == (0x1 | A), "hanging after the grab, camera behind her: FORWARD (+ grab) pressed for her");
    tick_pre(0x88);
    check(input() == (0x80 | 0x1 | A), "her own left/right keys are replaced (no shimmy), other bits kept");
    struct { int16_t rot; uint32_t bit; const char* what; } cam[] = {
        {0x2000, 0x1, "camera 45 degrees off: no rotation -> FORWARD"},
        {0x2001, 0x8, "camera just over 45 degrees off: RIGHT (lara_as_hang turns it into FORWARD)"},
        {0x4000, 0x8, "camera at her side (90): RIGHT"},
        {-0x8000, 0x2, "camera facing her (180): BACK"},
        {-0x4000, 0x4, "camera at her other side (270): LEFT"},
        {-0x2000, 0x1, "camera 315 (= -45): FORWARD"},
    };
    for (auto& c : cam) {
        catch_ledge(c.rot);
        hang_pose(c.rot);
        tick_pre(0x0);
        check(input() == (c.bit | A), c.what);
    }
    catch_ledge(0);
    hang_pose();
    tick_pre(0x2);
    check(input() == 0x2, "back (S) held: she stays hanging, nothing pressed");
    tick_pre(0x0);
    check(input() == 0x0, "and the automatic climb is off for this hang");
    catch_ledge(0);
    hang_pose();
    for (int i = 0; i < 30; ++i) tick_pre(0x0);
    tick_pre(0x0);
    check(input() == 0x0, "after 1 s (no room to climb) she just hangs; the player has control again");
    set_pose(Pose{tr1::ST_REACH});
    tick_pre(0x0);                                              // reach without a grab this tick
    set_state(tr1::ST_STOP);
    grab_mod.post();
    hang_pose();
    grab_mod.post();                                           // a hang the mod did not cause (no key this tick)
    tick_pre(0x0);
    check(input() == 0x0, "a hang the mod did not cause: nothing pressed");
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 3);              // classic controls: no rotation, classic action bit
    catch_ledge(0x4000);
    hang_pose(0x4000);
    tick_pre(0x0);
    check(input() == (0x1 | tr1::IN_ACTION_CLASSIC), "classic controls: FORWARD + classic grab bit, whatever the camera");
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 0);
    g_cfg_climb = 0; reinit();
    catch_ledge(0);
    hang_pose();
    tick_pre(0x0);
    check(input() == 0x0, "climb=0: she only hangs");
    g_cfg_climb = 1; reinit();

    printf("4. Faster climb-up\n");
    catch_ledge(0);
    g_extra_steps = 0;
    for (int i = 0; i < 4; ++i) { set_pose(Pose{tr1::ST_HANG_UP}); grab_mod.post(); }
    check(g_extra_steps == 2, "climb_speed 1.5: one extra Lara step every second tick of the climb-up (2 in 4)");
    set_pose(Pose{tr1::ST_STOP});
    grab_mod.post();
    g_extra_steps = 0;
    set_pose(Pose{tr1::ST_HANG_UP});
    grab_mod.post(); grab_mod.post();
    check(g_extra_steps == 0, "a climb-up the mod did not start (or after she stood up): normal speed");
    g_cfg_climb_speed = L"1.0"; reinit();
    catch_ledge(0);
    g_extra_steps = 0;
    for (int i = 0; i < 4; ++i) { set_pose(Pose{tr1::ST_HANG_UP}); grab_mod.post(); }
    check(g_extra_steps == 0, "climb_speed 1.0: normal speed");
    g_cfg_climb_speed = L"1.5"; reinit();

    printf("5. Auto mantle on the ground\n");
    Pose run{tr1::ST_RUN};
    scene(run, 0x1, 256);
    check(input() == (0x1 | A), "running forward (W): action switched on, so LaraTestClimb can start a climb");
    scene(run, 0x5, 256);
    check(input() == (0x5 | A), "running forward-left (W+A): also");
    scene(Pose{tr1::ST_WALK}, 0x81, 256);
    check(input() == (0x81 | A), "walking forward");
    scene(run, 0x0, 256);
    check(input() == A, "analog stick pushed forward (no key bit): also");
    scene(run, 0x0, 0);
    check(input() == 0x0, "running state but no forward input: untouched");
    scene(run, 0x2, 0);
    check(input() == 0x2, "back pressed: untouched");
    scene(Pose{tr1::ST_STOP}, 0x1, 256);
    check(input() == 0x1, "standing still: never (the key would grab blocks and flip switches)");
    scene(Pose{tr1::ST_COMPRESS}, 0x1, 256);
    check(input() == 0x1, "crouching for a jump: untouched");
    Pose runair = run; runair.airborne = true;
    scene(runair, 0x1, 256);
    check(input() == 0x1, "run state with the airborne flag: untouched");
    scene(run, 0x1, 256, 2);
    check(input() == 0x1, "weapons drawing: untouched");
    grab_mod.on = false;
    scene(run, 0x1, 256);
    check(input() == 0x1, "mod switched off in the menu: untouched");
    grab_mod.on = true;
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 3);
    scene(run, 0x1, 256);
    check(input() == (0x1 | tr1::IN_ACTION_CLASSIC), "classic scheme: the classic action bit (0x40)");
    put<int32_t>(g_iface, tr1::IFACE_PAD_SCHEME, 6);
    scene(run, 0x1, 256);
    check(input() == (0x1 | A), "classic scheme with pad scheme 6: the engine reads the modern bit, so do we");
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 0);
    put<int32_t>(g_iface, tr1::IFACE_PAD_SCHEME, 0);

    printf("6. Aim assist: weapon table\n");
    fill_weapon_table();
    uint8_t before[4][tr1::WEAPON_STRIDE];
    for (int k = 0; k < 4; ++k) memcpy(before[k], g_base + tr1::RVA_WEAPON_TABLE + k * tr1::WEAPON_STRIDE, tr1::WEAPON_STRIDE);
    check(aim_mod.init(), "table recognised as the shipped one");
    uint8_t* pistol = g_base + tr1::RVA_WEAPON_TABLE;
    uint8_t* shotgun = g_base + tr1::RVA_WEAPON_TABLE + 3 * tr1::WEAPON_STRIDE;
    check(get<int16_t>(pistol, 0) == -14196 && get<int16_t>(pistol, 2) == 14196, "lock yaw +-60 -> +-78 degrees (x1.3 = 14196)");
    check(get<int16_t>(pistol, 4) == -14196 && get<int16_t>(pistol, 6) == 14196, "lock pitch scaled too");
    check(get<int16_t>(pistol, 8) == -32000, "left arm yaw -170 degrees clamps at -32000, never wraps");
    check(get<int16_t>(pistol, 12) == -16000 && get<int16_t>(pistol, 14) == 16000, "arm pitch limits clamp at 16000 (< 90 degrees)");
    check(get<int16_t>(pistol, 0x18) == 2730, "aim speed x1.5");
    check(get<int16_t>(pistol, 0x1A) == 874, "spread x0.6");
    check(get<int32_t>(pistol, 0x24) == 10240, "lock range x1.25");
    check(get<int32_t>(pistol, 0x20) == 1 && get<int32_t>(shotgun, 0x20) == 4, "damage untouched");
    check(get<int16_t>(shotgun, 0x1A) == 0, "shotgun has no spread and gets none");
    check(get<int16_t>(shotgun, 4) == -13013, "shotgun's own pitch lock (+-10010) scaled from its own value");
    check(get<int16_t>(pistol, 0x2C) == 8 && get<int16_t>(shotgun, 0x2C) == 45, "sample numbers untouched");

    printf("7. Menu toggle restores the originals exactly\n");
    aim_mod.on_toggle(false);
    bool same = true;
    for (int k = 0; k < 4; ++k) same = same && memcmp(before[k], g_base + tr1::RVA_WEAPON_TABLE + k * tr1::WEAPON_STRIDE, tr1::WEAPON_STRIDE) == 0;
    check(same, "off: all four entries are byte-identical to the shipped table");
    aim_mod.on_toggle(true);
    check(get<int16_t>(pistol, 0) == -14196, "on again: scaled again (from the saved originals, no compounding)");
    aim_mod.on_toggle(true);
    check(get<int16_t>(pistol, 0) == -14196 && get<int16_t>(pistol, 0x18) == 2730, "toggling on twice does not scale twice");

    printf("8. Unknown game build\n");
    fill_weapon_table();
    put<int16_t>(g_base, tr1::RVA_WEAPON_TABLE + 2 * tr1::WEAPON_STRIDE + 0x2C, 99);   // a sample number that differs
    check(!aim_mod.init(), "table that does not match: mod unavailable");
    check(get<int16_t>(g_base, tr1::RVA_WEAPON_TABLE) == -10920, "and nothing was written");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
