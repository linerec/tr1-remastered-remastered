// Offline logic test for featherfall.cpp, jump.cpp (double + infinite jump) and fireproof.cpp: a fake game image with
// only what those mods read, fake engine functions behind the fireproof hooks, and stubs for the proxy/facing helpers.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
void lara_extra_steps(int) {}

static uint32_t g_raw = 0;
uint32_t raw_input_flags() { return g_raw; }
int16_t raw_input_axis(int) { return 0; }
static bool g_push = false;          // push_direction stub
static int16_t g_push_dir = 0;
bool push_direction(uint32_t, int16_t, int16_t, int16_t* dir) { if (g_push) *dir = g_push_dir; return g_push; }
static bool g_facing_steers = false; // facing_air_redirect stub
static int g_redirects = 0;
static int16_t g_redirect_dir = 0;
bool facing_air_redirect(int16_t dir) { ++g_redirects; g_redirect_dir = dir; return g_facing_steers; }

// fireproof hooks: remember each hook by the address it patched, hand back a fake "original"
static void* g_hook_lava = nullptr;
static void* g_hook_flame = nullptr;
static void* g_hook_drop = nullptr;
static void __fastcall fake_lava_burn(uint64_t);
static void __fastcall fake_flame(int16_t);
static void __fastcall fake_drop(int16_t);
bool install_entry_hook(uint8_t* fn, const uint8_t*, size_t, size_t stolen, void* hook, void** orig_out) {
    const uint32_t rva = static_cast<uint32_t>(fn - g_base);
    if (rva == tr1::RVA_LAVA_BURN && stolen == 5) { g_hook_lava = hook; *orig_out = reinterpret_cast<void*>(&fake_lava_burn); return true; }
    if (rva == tr1::RVA_FLAME_CONTROL && stolen == 8) { g_hook_flame = hook; *orig_out = reinterpret_cast<void*>(&fake_flame); return true; }
    if (rva == tr1::RVA_LAVA_FX_CONTROL && stolen == 5) { g_hook_drop = hook; *orig_out = reinterpret_cast<void*>(&fake_drop); return true; }
    return false;
}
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
static uint8_t* info() { return g_base + tr1::RVA_LARA_INFO; }
static int16_t hp() { return get<int16_t>(g_item, tr1::ITEM_HITPOINTS); }
static int16_t fs() { return get<int16_t>(g_item, tr1::ITEM_FALL_SPEED); }
static int16_t state() { return get<int16_t>(g_item, tr1::ITEM_STATE); }
static uint16_t flags() { return get<uint16_t>(g_item, tr1::ITEM_FLAGS); }
static uint16_t burn() { return get<uint16_t>(info(), tr1::INFO_FLAGS_3C) & 0x10; }

namespace trmod {
// What the engine does (tomb1_orig.dll): LavaBurn kills her and sets her alight; a stuck flame burns 5 hit points a tick
// unless water_status is 3, in which case it goes out; a lava drop takes 10.
static int g_lava_calls = 0;
static void __fastcall fake_lava_burn(uint64_t) {
    ++g_lava_calls;
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, -1);
    put<uint16_t>(info(), tr1::INFO_FLAGS_3C, static_cast<uint16_t>(get<uint16_t>(info(), tr1::INFO_FLAGS_3C) | 0x10));
}
static void __fastcall fake_flame(int16_t) {
    if (get<int16_t>(info(), tr1::INFO_WATER_STATUS) == 3) {
        put<uint16_t>(info(), tr1::INFO_FLAGS_3C, static_cast<uint16_t>(get<uint16_t>(info(), tr1::INFO_FLAGS_3C) & ~0x10));
        return;
    }
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, static_cast<int16_t>(hp() - 5));
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, static_cast<uint16_t>(flags() | 0x10));
    put<uint16_t>(info(), tr1::INFO_FLAGS_3C, static_cast<uint16_t>(get<uint16_t>(info(), tr1::INFO_FLAGS_3C) | 0x10));
}
static void __fastcall fake_drop(int16_t) {
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, static_cast<int16_t>(hp() - 10));
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, static_cast<uint16_t>(flags() | 0x10));
}
}  // namespace trmod

static void airborne(int16_t st, int16_t fall) {
    put<int32_t>(g_item, tr1::ITEM_STATE, (static_cast<int32_t>(st) << 16) | static_cast<uint16_t>(st));
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, fall);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
}
static void landed() { put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0); }
static void tick_jump(uint32_t raw) { g_raw = raw; jump_mod.pre(); }

int main() {
    g_base = alloc(0x430000);
    g_item = alloc(0x400);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_item);
    uint8_t* anims = alloc(0x2000);
    put<uint8_t*>(g_base, tr1::RVA_ANIMS_PTR, anims);
    put<int16_t>(anims, tr1::ANIM_FALL_FORWARD * tr1::ANIM_STRIDE + tr1::ANIM_FIRST_FRAME, 1234);
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    put<int16_t>(info(), tr1::INFO_WATER_STATUS, 0);

    printf("1. Feather fall\n");
    featherfall_mod.init();
    featherfall_mod.on = false;
    airborne(tr1::ST_FAST_FALL, 150);
    featherfall_mod.pre();
    check(fs() == 150, "off: fall speed untouched");
    featherfall_mod.on = true;
    airborne(tr1::ST_FORWARD_JUMP, 104);
    featherfall_mod.pre();
    featherfall_mod.post();
    check(fs() == 104, "a normal jump (104 on landing) is not touched");
    airborne(tr1::ST_FORWARD_JUMP, 116);
    featherfall_mod.pre();
    check(fs() == 108, "faster than 110: the float starts, speed eased down by 8");
    for (int i = 0; i < 20; ++i) featherfall_mod.post();
    check(fs() == 40, "...down to the float speed 40");
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, 46);   // gravity during the tick
    featherfall_mod.post();
    check(fs() == 40, "gravity pushes it to 46: held at 40 (lands far below the damage limit of 140)");
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, -60);  // relaunched upwards (e.g. an air jump) while floating
    featherfall_mod.pre();
    check(fs() == -60, "going up: untouched");
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, 70);
    featherfall_mod.pre();
    check(fs() == 62, "coming down again in the same fall: still floating");
    landed();
    featherfall_mod.post();
    airborne(tr1::ST_FORWARD_JUMP, 70);
    featherfall_mod.pre();
    check(fs() == 70, "after landing the float is over: a new jump is normal again");
    airborne(tr1::ST_FAST_FALL, 150);
    put<int16_t>(info(), tr1::INFO_WATER_STATUS, 1);
    featherfall_mod.pre();
    check(fs() == 150, "in water: untouched");
    put<int16_t>(info(), tr1::INFO_WATER_STATUS, 0);
    featherfall_mod.on = false;

    printf("2. Double jump\n");
    jump_mod.init();
    infjump_mod.init();
    jump_mod.on = true;
    infjump_mod.on = false;
    landed();
    tick_jump(tr1::IN_JUMP);                           // the press that starts the jump, on the ground
    airborne(tr1::ST_FORWARD_JUMP, -80);
    for (int i = 0; i < 4; ++i) tick_jump(tr1::IN_JUMP);   // still held: not a new press
    check(fs() == -80, "holding the key from the take-off does not double jump");
    tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == -104, "a new press in the air: launched again (-104)");
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, 30);
    tick_jump(0);
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == 30, "only once per jump");
    landed();
    tick_jump(0);

    printf("3. Infinite jump\n");
    infjump_mod.on = true;
    airborne(tr1::ST_FORWARD_JUMP, 20);
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == -104, "first air jump");
    put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, 10);
    tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == 10, "pressed again 2 ticks later: too soon (cooldown 4)");
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == -104, "after the cooldown: again");
    for (int n = 0; n < 5; ++n) {
        put<int16_t>(g_item, tr1::ITEM_FALL_SPEED, 50);
        for (int i = 0; i < 4; ++i) tick_jump(0);
        tick_jump(tr1::IN_JUMP);
    }
    check(fs() == -104, "and again, as often as you like");
    printf("    with a direction\n");
    g_push = true;
    g_push_dir = 0x2000;
    g_facing_steers = false;
    put<int16_t>(g_item, tr1::ITEM_ROT_Y, 0);
    put<int16_t>(g_item, tr1::ITEM_SPEED, 10);
    airborne(tr1::ST_BACK_JUMP, 30);
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == -104 && state() == tr1::ST_FORWARD_JUMP && get<int16_t>(g_item, tr1::ITEM_ANIM) == tr1::ANIM_FALL_FORWARD &&
              get<int16_t>(g_item, tr1::ITEM_FRAME) == 1234,
          "from a back jump with a direction: forward-fall pose, so the engine moves her along her yaw");
    check(get<int16_t>(g_item, tr1::ITEM_ROT_Y) == 0x2000 && g_redirects == 1 && g_redirect_dir == 0x2000,
          "facing not steering: she turns to the pushed direction herself (facing was told too)");
    check(get<int16_t>(g_item, tr1::ITEM_SPEED) == 40, "horizontal speed raised to air_speed 40");
    g_facing_steers = true;
    g_push_dir = -0x3000;
    put<int16_t>(g_item, tr1::ITEM_SPEED, 47);
    airborne(tr1::ST_REACH, 30);
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(state() == tr1::ST_REACH && get<int16_t>(g_item, tr1::ITEM_ROT_Y) == 0x2000 && g_redirect_dir == -0x3000,
          "reaching: stays reaching (can still grab); facing steers the yaw, so it is left to facing");
    check(get<int16_t>(g_item, tr1::ITEM_SPEED) == 47, "a faster speed is kept");
    g_push = false;
    airborne(tr1::ST_LEFT_JUMP, 30);
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == -104 && state() == tr1::ST_LEFT_JUMP, "no direction held: a straight boost, the side jump carries on");
    airborne(tr1::ST_STOP, 30);                        // not a jump state (e.g. landing frame)
    for (int i = 0; i < 4; ++i) tick_jump(0);
    tick_jump(tr1::IN_JUMP);
    check(fs() == 30, "not in a jump state: nothing");
    landed();
    tick_jump(0);
    infjump_mod.on = false;
    jump_mod.on = false;

    printf("4. Fireproof\n");
    check(fireproof_mod.init(), "init: all three hooks installed");
    auto lava = reinterpret_cast<void(__fastcall*)(uint64_t)>(g_hook_lava);
    auto flame = reinterpret_cast<void(__fastcall*)(int16_t)>(g_hook_flame);
    auto drop = reinterpret_cast<void(__fastcall*)(int16_t)>(g_hook_drop);
    fireproof_mod.on = false;
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    lava(0);
    check(hp() == -1 && burn(), "off: lava kills her and sets her alight (engine unchanged)");
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    put<uint16_t>(info(), tr1::INFO_FLAGS_3C, 0);
    flame(1);
    check(hp() == 995, "off: a flame burns 5");
    fireproof_mod.on = true;
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);
    put<uint16_t>(info(), tr1::INFO_FLAGS_3C, 0);
    put<uint16_t>(g_item, tr1::ITEM_FLAGS, 0);
    const int calls = g_lava_calls;
    lava(0);
    check(hp() == 1000 && !burn() && g_lava_calls == calls, "on: lava floor skipped entirely (no death, no flames)");
    put<uint16_t>(info(), tr1::INFO_FLAGS_3C, 0x10);   // already burning (e.g. set alight before the mod was turned on)
    put<int16_t>(info(), tr1::INFO_WATER_STATUS, 0);
    flame(1);
    check(!burn() && hp() == 1000, "a flame stuck to her: put out (the engine's water_status 3 case), no damage");
    check(get<int16_t>(info(), tr1::INFO_WATER_STATUS) == 0, "water_status is back to what it was");
    drop(2);
    check(hp() == 1000 && (flags() & 0x10) == 0, "a lava drop: hit points and the hit flag given back");
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 0);
    drop(2);
    check(hp() == -10, "already dead: not revived");
    put<int16_t>(g_item, tr1::ITEM_HITPOINTS, 1000);

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
