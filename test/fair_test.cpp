// Offline logic test for fair.cpp (Fair Combat). The mod hooks four engine functions; here each hook gets a fake
// original that records what it was called with, and the game's memory is a fake image (Lara, camera, items).
// Geometry: Lara at the origin; the camera looks along +z (yaw 0), so +z is in view and -z is behind her.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/fair_math.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
static const wchar_t* g_preset = L"standard";
static int g_cfg_notice = -1, g_cfg_shooters = -1, g_cfg_first = -1, g_cfg_nopass = -1, g_cfg_arrival = -1, g_cfg_grace = -1;
static const wchar_t* g_cfg_hit = nullptr;
static const wchar_t* g_cfg_slow = nullptr;
int cfg_int(const wchar_t*, const wchar_t* key, int def) {
    if (!wcscmp(key, L"notice") && g_cfg_notice >= 0) return g_cfg_notice;
    if (!wcscmp(key, L"ranged_shooters") && g_cfg_shooters >= 0) return g_cfg_shooters;
    if (!wcscmp(key, L"ranged_first") && g_cfg_first >= 0) return g_cfg_first;
    if (!wcscmp(key, L"no_pass") && g_cfg_nopass >= 0) return g_cfg_nopass;
    if (!wcscmp(key, L"arrival") && g_cfg_arrival >= 0) return g_cfg_arrival;
    if (!wcscmp(key, L"hurt_grace") && g_cfg_grace >= 0) return g_cfg_grace;
    return def;
}
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    const wchar_t* v = def;
    if (!wcscmp(key, L"preset")) v = g_preset;
    if (!wcscmp(key, L"ranged_hit") && g_cfg_hit) v = g_cfg_hit;
    if (!wcscmp(key, L"slow") && g_cfg_slow) v = g_cfg_slow;
    wcscpy_s(out, n, v);
}
void lara_extra_steps(int) {}
int aim_view_offset() { return 0; }
Mod aimfire_mod = {"aimfire", nullptr, nullptr, nullptr, nullptr, nullptr, true, true};   // installed (available) and on
Mod camera_mod = {"camera", nullptr, nullptr, nullptr, nullptr, nullptr, true, true};

// --- fake originals ---
static void* g_hook_ai = nullptr;
static void* g_hook_anim = nullptr;
static void* g_hook_shot = nullptr;
static void* g_hook_hurt = nullptr;
static int g_shot_last_d2 = 0, g_hurt_calls = 0, g_anim_calls = 0;
static int g_anim_dx = 0, g_anim_dz = 0, g_anim_dy = 0;   // what the fake CreatureAnimation moves the item by
static int16_t g_anim_room_after = -1;                    // -1 = unchanged
static uint8_t* g_items_for_anim = nullptr;
static void __fastcall orig_ai(uint8_t*, uint8_t* ai) {   // the engine's result when she is seen: close, ahead, zone 5
    *reinterpret_cast<uint16_t*>(ai + tr1::AI_ZONE) = 5;
    *reinterpret_cast<uint16_t*>(ai + tr1::AI_ENEMY_ZONE) = 5;
    *reinterpret_cast<int32_t*>(ai + tr1::AI_DISTANCE) = 4096 * 4096;
    *reinterpret_cast<uint32_t*>(ai + tr1::AI_AHEAD) = 1;
    *reinterpret_cast<uint32_t*>(ai + tr1::AI_BITE) = 1;
    *reinterpret_cast<int16_t*>(ai + tr1::AI_ANGLE) = 123;
    *reinterpret_cast<int16_t*>(ai + tr1::AI_FACING) = 456;
}
static int64_t __fastcall orig_anim(int16_t n, int16_t, int16_t) {
    ++g_anim_calls;
    uint8_t* it = g_items_for_anim + static_cast<size_t>(n) * tr1::ITEM_STRIDE;
    *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_X) += g_anim_dx;
    *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Y) += g_anim_dy;
    *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Z) += g_anim_dz;
    if (g_anim_room_after >= 0) *reinterpret_cast<int16_t*>(it + tr1::ITEM_ROOM) = g_anim_room_after;
    return 1;
}
static bool __fastcall orig_shot(uint8_t*, int d2, int32_t*, int16_t) {
    g_shot_last_d2 = d2;
    return d2 < tr1::SHOT_MISS_DIST2;   // the fake hits whenever the engine would not certainly miss
}
static int __fastcall orig_hurt(int dmg, int, unsigned, char, uint8_t*) { ++g_hurt_calls; return dmg; }

bool install_entry_hook(uint8_t* fn, const uint8_t*, size_t, size_t stolen, void* hook, void** orig_out) {
    const uint32_t rva = static_cast<uint32_t>(fn - g_base);
    if (rva == tr1::RVA_CREATURE_AI_INFO && stolen == 8) { g_hook_ai = hook; *orig_out = reinterpret_cast<void*>(&orig_ai); return true; }
    if (rva == tr1::RVA_CREATURE_ANIM && stolen == 10) { g_hook_anim = hook; *orig_out = reinterpret_cast<void*>(&orig_anim); return true; }
    if (rva == tr1::RVA_SHOT_LARA && stolen == 6) { g_hook_shot = hook; *orig_out = reinterpret_cast<void*>(&orig_shot); return true; }
    if (rva == tr1::RVA_DAMAGE_LARA && stolen == 9) { g_hook_hurt = hook; *orig_out = reinterpret_cast<void*>(&orig_hurt); return true; }
    return false;
}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

using AiFn = void(__fastcall*)(uint8_t*, uint8_t*);
using AnimFn = int64_t(__fastcall*)(int16_t, int16_t, int16_t);
using ShotFn = bool(__fastcall*)(uint8_t*, int, int32_t*, int16_t);
using HurtFn = int(__fastcall*)(int, int, unsigned, char, uint8_t*);

static uint8_t* g_lara = nullptr;      // the current Lara item
static uint8_t* g_lara_a = nullptr;
static uint8_t* g_lara_b = nullptr;
static uint8_t* g_items = nullptr;
static uint8_t* g_iface = nullptr;
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; }
static void place(int n, int id, int x, int z, int mood, int16_t room = 1) {
    uint8_t* it = item(n);
    memset(it, 0, tr1::ITEM_STRIDE);
    put<int16_t>(it, tr1::ITEM_OBJECT, static_cast<int16_t>(id));
    put<int32_t>(it, tr1::ITEM_POS_X, x);
    put<int32_t>(it, tr1::ITEM_POS_Y, 0);
    put<int32_t>(it, tr1::ITEM_POS_Z, z);
    put<int16_t>(it, tr1::ITEM_ROOM, room);
    put<int16_t>(it, tr1::ITEM_HITPOINTS, 100);
    // the creature block: 0x58 bytes, mood at +0x14
    static uint8_t creatures[16][0x58];
    memset(creatures[n], 0, 0x58);
    put<int32_t>(creatures[n], tr1::CREATURE_MOOD, mood);
    put<uint8_t*>(it, tr1::ITEM_CREATURE, creatures[n]);
}
static void set_tick_pre() { fair_mod.pre(); }   // advances the mod's tick by one
static void ticks(int n) { for (int i = 0; i < n; ++i) set_tick_pre(); }
static void new_level() {   // another Lara pointer makes the mod forget the old enemies
    uint8_t* next = g_lara == g_lara_a ? g_lara_b : g_lara_a;
    memcpy(next, g_lara, 0x1000);
    g_lara = next;
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    ticks(1);
}

static bool seen_by_engine(uint8_t* ai) {   // true when the AI info is the original's (she is seen)
    return *reinterpret_cast<int32_t*>(ai + tr1::AI_DISTANCE) == 4096 * 4096 && *reinterpret_cast<uint16_t*>(ai + tr1::AI_ENEMY_ZONE) == 5;
}
static bool unseen_state(uint8_t* ai) {      // the engine's own "she is not seen" state
    return *reinterpret_cast<uint16_t*>(ai + tr1::AI_ENEMY_ZONE) == 0x4000 && *reinterpret_cast<int32_t*>(ai + tr1::AI_DISTANCE) == 0x7FFFFFFF &&
           *reinterpret_cast<uint64_t*>(ai + tr1::AI_AHEAD) == 0 && *reinterpret_cast<int16_t*>(ai + tr1::AI_ANGLE) == 0 &&
           *reinterpret_cast<int16_t*>(ai + tr1::AI_FACING) == 0;
}
static bool reinit(const wchar_t* preset) {
    g_preset = preset;
    return fair_mod.init();
}

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_lara_a = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_lara_b = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_lara = g_lara_a;
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 16, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_iface = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_items_for_anim = g_items;
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, g_lara);
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, g_iface);
    g_iface[tr1::IFACE_FLAGS] = 2;                       // Modern Controls on
    put<int32_t>(g_iface, tr1::IFACE_SCHEME, 0);
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
    put<int32_t>(g_lara, tr1::ITEM_POS_X, 0);
    put<int32_t>(g_lara, tr1::ITEM_POS_Z, 0);
    put<int32_t>(g_base, tr1::RVA_CAMERA_POS_X, 0);      // the camera 1200 behind her, looking at her: view yaw 0
    put<int32_t>(g_base, tr1::RVA_CAMERA_POS_X + 8, -1200);
    put<int32_t>(g_base, tr1::RVA_CAMERA_TARGET_X, 0);
    put<int32_t>(g_base, tr1::RVA_CAMERA_TARGET_X + 8, 0);
    put<int32_t>(g_base, tr1::RVA_CAMERA_TYPE, 0);

    printf("0. Math\n");
    {
        using namespace trmod::fairmath;
        const double f = 70.0 * kPi / 180.0, b = 130.0 * kPi / 180.0;
        check(zone(0.0, f, b) == 0.0 && zone(70.0 * kPi / 180.0, f, b) == 0.0, "in view (up to 70 degrees): 0");
        check(std::fabs(zone(100.0 * kPi / 180.0, f, b) - 0.5) < 1e-9 && std::fabs(zone(-100.0 * kPi / 180.0, f, b) - 0.5) < 1e-9,
              "100 degrees either side: halfway");
        check(zone(130.0 * kPi / 180.0, f, b) == 1.0 && zone(kPi, f, b) == 1.0, "from 130 degrees on: 1");
        check(std::fabs(wrap(3.0 * kPi) - kPi) < 1e-9 && std::fabs(wrap(-0.5) + 0.5) < 1e-12, "angles wrap");
        check(ramp(500, 1024, 3072) == 0.0 && ramp(5000, 1024, 3072) == 1.0 && std::fabs(ramp(2048, 1024, 3072) - 0.5) < 1e-9, "ramp");
    }

    check(reinit(L"standard") && g_hook_ai && g_hook_anim && g_hook_shot && g_hook_hurt, "init: all four hooks installed");
    auto ai = reinterpret_cast<AiFn>(g_hook_ai);
    auto anim = reinterpret_cast<AnimFn>(g_hook_anim);
    auto shot = reinterpret_cast<ShotFn>(g_hook_shot);
    auto hurt = reinterpret_cast<HurtFn>(g_hook_hurt);
    check(fair_mod.on, "on by default with the standard preset");
    uint8_t aibuf[64];

    printf("1. Notice (AIInfo)\n");
    place(1, 12, 0, 2500, 0);                            // a lion in view, bored
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(1), aibuf);
    check(seen_by_engine(aibuf), "in view: the engine's information passes untouched");
    place(2, 12, 0, -3500, 0);                           // behind her
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(2), aibuf);
    check(unseen_state(aibuf), "behind her and bored: she is not seen (the engine's own 'not seen' state)");
    int held = 0, first_seen = -1;
    for (int t = 0; t < 60; ++t) {
        memset(aibuf, 0, sizeof(aibuf));
        ai(item(2), aibuf);
        if (unseen_state(aibuf)) ++held;
        else if (first_seen < 0) first_seen = t;
        set_tick_pre();
    }
    check(first_seen > 25 && first_seen < 45 && held == first_seen, "she is noticed after the delay (36 ticks at full strength), and stays noticed");
    place(3, 12, 0, -2500, 1);                           // hunting already
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(3), aibuf);
    check(seen_by_engine(aibuf), "an enemy that already hunts her is not blinded");
    place(4, 12, 0, -2500, 0);
    put<uint16_t>(item(4), tr1::ITEM_FLAGS, tr1::ITEM_HIT_STATUS);
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(4), aibuf);
    check(seen_by_engine(aibuf), "an enemy she just hit notices her at once");
    place(5, 12, 0, -500, 0);                            // right behind her but close
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(5), aibuf);
    check(seen_by_engine(aibuf), "right next to her (half a tile): no delay");
    place(6, 18, 0, -2500, 0);                           // a boss (id 18)
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(6), aibuf);
    check(seen_by_engine(aibuf), "bosses are left alone");
    place(8, 12, static_cast<int>(2500 * 0.9397), static_cast<int>(-2500 * 0.342), 0);   // 110 degrees to her right: partly behind
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(8), aibuf);
    check(unseen_state(aibuf), "110 degrees off (zone 2/3): delayed too");

    printf("2. The camera turns: 'behind' follows the view\n");
    place(9, 12, 0, 2500, 0);                            // in front of her...
    put<int32_t>(g_base, tr1::RVA_CAMERA_POS_X + 8, 1200);   // ...but now the camera is in front of her looking back at her (yaw 180)
    memset(aibuf, 0, sizeof(aibuf));
    ai(item(9), aibuf);
    check(unseen_state(aibuf), "the same enemy is behind the view once the camera turns round");
    put<int32_t>(g_base, tr1::RVA_CAMERA_POS_X + 8, -1200);

    printf("3. Shooting (ShotLara)\n");
    const int hit_d2 = 3000 * 3000;
    place(1, 27, 0, 3000, 0);                            // Larson in view
    reinit(L"standard");
    int ok = 0;
    for (int i = 0; i < 200; ++i) { ticks(1); ok += shot(item(1), hit_d2, nullptr, 0) && g_shot_last_d2 == hit_d2; }
    check(ok == 200, "in view: every shot is the game's own (never changed)");
    place(2, 27, 0, -3000, 0);                           // Larson behind her
    reinit(L"standard");
    int hits = 0, n = 0;
    ticks(40);
    for (int i = 0; i < 4000; ++i) { ticks(1); hits += shot(item(2), hit_d2, nullptr, 0) ? 1 : 0; ++n; }
    check(hits > 0.2 * n && hits < 0.3 * n, "behind her: about a quarter of the shots stay (standard: x0.25)");
    check(shot(item(2), tr1::SHOT_MISS_DIST2 + 5, nullptr, 0) == false && g_shot_last_d2 == tr1::SHOT_MISS_DIST2 + 5,
          "a shot that is a certain miss anyway is passed on as it is");
    // the first shots of a fresh exchange from behind always miss
    g_cfg_hit = L"1"; g_cfg_shooters = 0;
    reinit(L"standard");
    place(3, 27, 0, -3000, 0);
    ticks(100);
    int early = 0, late = 0;
    for (int i = 0; i < 20; ++i) {
        ticks(1);
        const bool h = shot(item(3), hit_d2, nullptr, 0);
        if (i < 8) early += h ? 1 : 0; else if (i >= 11) late += h ? 1 : 0;
    }
    check(early == 0 && late == 9, "the first 10 ticks of an out-of-view exchange miss, later shots go through");
    ticks(100);
    int again = 0;
    for (int i = 0; i < 5; ++i) { ticks(1); again += shot(item(3), hit_d2, nullptr, 0) ? 1 : 0; }
    check(again == 0, "after a pause the next exchange of fire starts with misses again");
    // crowd limit
    g_cfg_first = 0; g_cfg_shooters = 1; g_cfg_hit = L"1";
    reinit(L"standard");
    place(4, 27, 0, -3000, 0);
    place(5, 28, 500, -3000, 0);
    ticks(10);
    int a = 0, b = 0;
    for (int i = 0; i < 100; ++i) { ticks(1); a += shot(item(4), hit_d2, nullptr, 0) ? 1 : 0; b += shot(item(5), hit_d2, nullptr, 0) ? 1 : 0; }
    check(a == 100 && b == 0, "two out-of-view shooters, one at a time: the one that got there first hits, the other misses");
    ticks(40);
    int b2 = 0;
    for (int i = 0; i < 20; ++i) { ticks(1); b2 += shot(item(5), hit_d2, nullptr, 0) ? 1 : 0; }
    check(b2 == 20, "when the first stops for a second the other gets the turn");
    g_cfg_shooters = g_cfg_first = -1; g_cfg_hit = nullptr;
    reinit(L"standard");

    printf("4. Movement (CreatureAnimation)\n");
    // a lion at her right side, hunting; one step takes it behind her within 3 tiles: the step is taken back
    place(1, 12, 1500, 200, 1);                          // 82 degrees off the view: in view
    g_anim_dx = -100; g_anim_dz = -700; g_anim_dy = 0; g_anim_room_after = -1;
    anim(1, 0, 0);                                       // -> (1400, -500): 109 degrees, past the middle
    check(get<int32_t>(item(1), tr1::ITEM_POS_X) == 1500 && get<int32_t>(item(1), tr1::ITEM_POS_Z) == 200,
          "a hunting lion that would run from her front past her back close to her stays where it was");
    place(1, 12, 1500, 200, 1);
    g_anim_dx = 0; g_anim_dz = 300;
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == 500, "moving toward her front is not touched");
    place(1, 12, 1500, 200, 1);
    g_anim_dx = -100; g_anim_dz = -700; g_anim_dy = 300;   // a jump or a step: left alone
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == -500, "a jump (large height change) is not touched");
    g_anim_dy = 0;
    place(1, 12, 1500, 200, 1);
    g_anim_room_after = 3;
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == -500, "a step into another room is not touched");
    g_anim_room_after = -1;
    place(1, 9, 1500, 200, 1);                           // a bat
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == -500, "bats are not held back");
    place(1, 12, 1500, 200, 0);                          // a bored lion
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == -500, "an enemy that does not hunt her is not held back");
    place(1, 12, 5000, 200, 1);                          // far away
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) < 0, "far from her (beyond no_pass) it may run round");
    // never a deadlock
    place(1, 12, 1500, 200, 1);
    int blocked = 0, passed_at = -1;
    for (int i = 0; i < 200; ++i) {
        place(1, 12, 1500, 200, 1);
        ticks(1);
        anim(1, 0, 0);
        if (get<int32_t>(item(1), tr1::ITEM_POS_Z) == 200) ++blocked; else if (passed_at < 0) passed_at = i;
    }
    check(blocked > 100 && passed_at > 80 && passed_at < 100, "blocked again and again, it may pass after about 3 seconds (no deadlock)");
    // slow: far away and behind
    reinit(L"standard");
    place(1, 12, 0, -4000, 1);
    g_anim_dx = 0; g_anim_dz = -100;
    anim(1, 0, 0);
    const int slowed = get<int32_t>(item(1), tr1::ITEM_POS_Z) + 4000;
    check(slowed == -80 || slowed == -81, "far away and fully behind: 20% less distance in the tick (x0.8)");
    place(1, 12, 0, 4000, 1);
    anim(1, 0, 0);
    check(get<int32_t>(item(1), tr1::ITEM_POS_Z) == 3900, "in view: the full step");

    printf("5. Grace (DamageLara)\n");
    reinit(L"standard");
    new_level();
    place(1, 12, 0, 3500, 1);                            // a lion arrives from in front of her...
    g_anim_dz = 0;
    anim(1, 0, 0);                                       // far: near_since stays 0
    place(2, 12, 0, -1500, 1);                           // ...another comes within 1500 behind her
    g_anim_dx = 0; g_anim_dz = 0;
    anim(2, 0, 0);
    g_hurt_calls = 0;
    check(hurt(100, 100, 0, 0, item(2)) == 0 && g_hurt_calls == 0, "a bite from behind right after arriving does no damage (the original is not called)");
    ticks(9);
    check(hurt(100, 100, 0, 0, item(2)) == 100 && g_hurt_calls == 1, "a few ticks later the bite lands");
    place(3, 12, 0, -1500, 1);
    anim(3, 0, 0);
    ticks(9);
    check(hurt(100, 100, 0, 0, item(3)) == 0, "while the first hit is fresh, another out-of-view enemy's hit does not stack");
    ticks(16);
    check(hurt(100, 100, 0, 0, item(3)) == 100, "after the grace it does");
    check(hurt(100, 100, 0, 0, item(1)) == 100, "an enemy in view is never spared");
    check(hurt(100, 100, 0, 0, nullptr) == 100 && hurt(50, 0, 0, 0, g_lara) == 50, "no attacker / not an enemy (a trap): untouched");
    check(hurt(-1, 0, 0, 0, item(3)) == -1, "a killing hit (negative) is never spared");

    printf("6. Switched off\n");
    new_level();
    auto fresh_unseen = [&](int n) {   // a new bored lion behind her: does the mod hide her from it?
        place(n, 12, 0, -3500, 0);
        memset(aibuf, 0, sizeof(aibuf));
        ai(item(n), aibuf);
        return unseen_state(aibuf);
    };
    check(fresh_unseen(10), "(baseline: with everything on, a fresh enemy behind her does not see her)");
    fair_mod.on = false;
    check(!fresh_unseen(11), "off in the menu: everything passes through");
    fair_mod.on = true;
    g_iface[tr1::IFACE_FLAGS] = 0;
    check(!fresh_unseen(12), "without Modern Controls (the game's own auto-aim): nothing is changed");
    g_iface[tr1::IFACE_FLAGS] = 2;
    aimfire_mod.available = false;   // [aimmode] modern_aim=0 or the hooks did not install (its `on` stays true then)
    check(!fresh_unseen(13), "without modern aiming: nothing is changed");
    aimfire_mod.available = true;
    camera_mod.on = false;
    check(!fresh_unseen(15), "Modern Camera off (no free aim): nothing is changed");
    camera_mod.on = true;
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 0);
    check(!fresh_unseen(14), "Lara dead: nothing is changed");
    put<int16_t>(g_lara, tr1::ITEM_HITPOINTS, 1000);
    check(reinit(L"off") && !fair_mod.on, "preset off: not on by default");
    reinit(L"standard");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

#include "stubs_fight.h"
