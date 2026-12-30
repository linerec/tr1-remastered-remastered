// Offline test for noslide.cpp (Sure Footing) and hitfx.cpp (Hit Feedback) against a fake game image.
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
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static int g_walk_cfg = 1;
int cfg_int(const wchar_t* sec, const wchar_t* key, int def) {
    if (wcscmp(sec, L"hitfx") == 0 && wcscmp(key, L"sound") == 0) return 0;   // keep the test quiet
    if (wcscmp(sec, L"noslide") == 0 && wcscmp(key, L"walk_slopes") == 0) return g_walk_cfg;
    return def;
}
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
static double g_kick = 0.0;
static int g_kicks = 0;
void camera_kick(double s) { g_kick = s; ++g_kicks; }
bool aim_ray(double*, double*) { return false; }
bool gunfire_air_wanted() { return false; }
void gunfire_air(int, const float*, const float*, float) {}
static void* g_slide_hook = nullptr;
static void* g_coll_hook = nullptr;
static int g_orig_slide_calls = 0;
static uint16_t g_flags_seen = 0;
static int __fastcall orig_slide(uint8_t*, uint8_t*) { ++g_orig_slide_calls; return 1; }
static void __fastcall orig_coll(uint8_t* coll, int, int, int, int16_t, int) {
    g_flags_seen = *reinterpret_cast<uint16_t*>(coll + tr1::COLL_FLAGS);
}
bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t, size_t stolen, void* hook, void** orig_out) {
    const uint32_t rva = static_cast<uint32_t>(fn - g_base);
    if (rva == tr1::RVA_TEST_SLIDE && stolen == 10 && expect[0] == 0x40 && expect[2] == 0x44) {
        g_slide_hook = hook; *orig_out = reinterpret_cast<void*>(&orig_slide); return true;
    }
    if (rva == tr1::RVA_COLL_INFO && stolen == 5 && expect[4] == 0x57) {
        g_coll_hook = hook; *orig_out = reinterpret_cast<void*>(&orig_coll); return true;
    }
    return false;
}
namespace city { namespace tops { bool lean(int, int, int8_t&, int8_t&) { return false; } } }      // nothing to stand on but the level here
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_items = nullptr;
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; }

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    uint8_t* anims = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ANIM_STRIDE * 200, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<int16_t>(anims, tr1::ANIM_STOP * tr1::ANIM_STRIDE + tr1::ANIM_FIRST_FRAME, 185);
    put<uint8_t*>(g_base, tr1::RVA_ANIMS_PTR, anims);
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    uint8_t* lara = item(0);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 1000);

    printf("== Sure Footing (noslide) ==\n");
    check(noslide_mod.init() && g_slide_hook && g_coll_hook, "init: TestLaraSlide and GetCollisionInfo hooked");
    auto slide = reinterpret_cast<int(__fastcall*)(uint8_t*, uint8_t*)>(g_slide_hook);
    auto coll = reinterpret_cast<void(__fastcall*)(uint8_t*, int, int, int, int16_t, int)>(g_coll_hook);
    uint8_t ci[0x100] = {};
    ci[tr1::COLL_TILT_X] = 4;   // a steep slope

    printf("1. Off: the game slides as usual\n");
    noslide_mod.on = false;
    check(slide(lara, ci) == 1 && g_orig_slide_calls == 1, "TestLaraSlide runs and starts the slide");
    put<uint16_t>(ci, tr1::COLL_FLAGS, 0x7);
    noslide_mod.pre();
    coll(ci, 0, 0, 0, 0, 762);
    noslide_mod.post();
    check(g_flags_seen == 0x7, "steep slopes still count as walls / drops");

    printf("2. On: no slide, she stands and can walk on the slope\n");
    noslide_mod.on = true;
    check(slide(lara, ci) == 0 && g_orig_slide_calls == 1, "TestLaraSlide answers 'not steep' without running");
    put<uint16_t>(ci, tr1::COLL_FLAGS, 0x7);
    noslide_mod.pre();
    coll(ci, 0, 0, 0, 0, 762);
    check(g_flags_seen == 0x2, "inside LaraControl: slopes_are_walls / slopes_are_pits cleared, lava_is_pit kept");
    noslide_mod.post();
    put<uint16_t>(ci, tr1::COLL_FLAGS, 0x7);
    coll(ci, 0, 0, 0, 0, 762);
    check(g_flags_seen == 0x7, "outside LaraControl (anything else's collision): untouched");

    printf("3. A slide already under way becomes standing\n");
    put<int32_t>(lara, tr1::ITEM_STATE, (tr1::ST_SLIDE << 16) | tr1::ST_SLIDE);
    put<int16_t>(lara, tr1::ITEM_ANIM, 70);
    put<int16_t>(lara, tr1::ITEM_SPEED, 30);
    noslide_mod.pre();
    noslide_mod.post();
    check(get<int16_t>(lara, tr1::ITEM_ANIM) == tr1::ANIM_STOP && get<int16_t>(lara, tr1::ITEM_FRAME) == 185 &&
              get<int16_t>(lara, tr1::ITEM_STATE) == tr1::ST_STOP && get<int16_t>(lara, tr1::ITEM_GOAL) == tr1::ST_STOP &&
              get<int16_t>(lara, tr1::ITEM_SPEED) == 0,
          "slide -> standing animation (anim 11 from its first frame, state 2/2, speed 0)");
    put<int32_t>(lara, tr1::ITEM_STATE, (tr1::ST_SLIDE_BACK << 16) | tr1::ST_SLIDE_BACK);
    put<uint16_t>(lara, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    noslide_mod.pre();
    noslide_mod.post();
    check(get<int16_t>(lara, tr1::ITEM_STATE) == tr1::ST_SLIDE_BACK, "not while airborne");
    put<uint16_t>(lara, tr1::ITEM_FLAGS, 0);
    noslide_mod.pre();
    noslide_mod.post();
    check(get<int16_t>(lara, tr1::ITEM_STATE) == tr1::ST_STOP, "slide back too");

    printf("4. walk_slopes=0: no slide, but slopes keep blocking walks\n");
    g_walk_cfg = 0;
    noslide_mod.init();
    noslide_mod.on = true;
    put<uint16_t>(ci, tr1::COLL_FLAGS, 0x7);
    noslide_mod.pre();
    coll(ci, 0, 0, 0, 0, 762);
    noslide_mod.post();
    check(g_flags_seen == 0x7 && slide(lara, ci) == 0, "flags untouched, still no slide");

    printf("== Hit Feedback (hitfx) ==\n");
    check(hitfx_mod.init() && hitfx_mod.on, "init, on by default");
    // enemies 1 and 2 active
    put<int16_t>(item(1), tr1::ITEM_NEXT_ACTIVE, 2);
    put<int16_t>(item(2), tr1::ITEM_NEXT_ACTIVE, -1);
    put<int16_t>(g_base, tr1::RVA_NEXT_ITEM_ACTIVE, 1);
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 20);
    put<int16_t>(item(2), tr1::ITEM_HITPOINTS, 6);
    uint8_t* info = tr1::lara_info();
    auto flash = [&](int16_t l, int16_t r) { put<int16_t>(info, 0x124, l); put<int16_t>(info, 0x13C, r); };
    flash(0, 0);
    put<int16_t>(info, tr1::INFO_GUN_TYPE, 1);   // pistols
    hitfx_mod.post();   // first tick: just remembers hit points
    check(hit_marker() == 0 && g_kicks == 0, "nothing on the first tick");

    printf("5. Hit points drop without her firing: not hers\n");
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 18);
    hitfx_mod.post();
    check(hit_marker() == 0 && g_kicks == 0, "no feedback");

    printf("6. She fires and it loses hit points: a hit\n");
    flash(3, 0);
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 12);
    hitfx_mod.post();
    check(hit_marker() == 1, "hit marker (white)");
    check(g_kicks == 0, "an ordinary hit does not move the camera");

    printf("7. A shot that kills it: kill marker\n");
    flash(0, 3);
    put<int16_t>(info, tr1::INFO_GUN_TYPE, 4);   // shotgun
    put<int16_t>(item(2), tr1::ITEM_HITPOINTS, -2);
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 9);
    hitfx_mod.post();
    check(hit_marker() == 2, "kill marker wins over a hit in the same tick (shotgun)");
    check(g_kicks == 1 && g_kick > 0.89 && g_kick < 0.91, "a shotgun kill: one small kick, once per tick");

    printf("7b. A kill with the pistols: marker, but no kick\n");
    flash(3, 0);
    put<int16_t>(info, tr1::INFO_GUN_TYPE, 1);
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, -1);
    hitfx_mod.post();
    check(hit_marker() == 2 && g_kicks == 1, "kill marker, the camera stays still");

    printf("8. Firing again at nothing: no feedback; markers fade\n");
    hitfx_mod.post();
    check(g_kicks == 1, "no new feedback");
    Sleep(180);
    check(hit_marker() == 2, "kill marker still up after 180 ms (it stays 260)");
    Sleep(140);
    check(hit_marker() == 0, "gone after 320 ms");

    printf("9. New level (another Lara item): old hit points are forgotten\n");
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, item(3));
    put<int16_t>(item(3), tr1::ITEM_HITPOINTS, 1000);
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 2);
    hitfx_mod.post();
    check(g_kicks == 1, "no feedback for a drop measured across levels");

    printf("10. Off: no feedback\n");
    hitfx_mod.on = false;
    put<int16_t>(item(1), tr1::ITEM_HITPOINTS, 1);
    hitfx_mod.post();
    check(g_kicks == 1 && hit_marker() == 0, "nothing while off");

    printf("== God Mode: cannot be crushed ==\n");
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, item(3));
    uint8_t* lara2 = item(3);
    put<int16_t>(lara2, tr1::ITEM_HITPOINTS, 1000);
    put<uint16_t>(lara2, tr1::ITEM_FLAGS, 0);
    check(god_mod.init(), "init");
    god_mod.on = true;
    god_mod.pre();
    put<int16_t>(lara2, tr1::ITEM_HITPOINTS, 400);
    god_mod.post();
    check(get<int16_t>(lara2, tr1::ITEM_HITPOINTS) == 1000, "damage healed");
    // a crushing block: hit points -1, death animation, hands busy
    put<int16_t>(lara2, tr1::ITEM_HITPOINTS, -1);
    put<int16_t>(lara2, tr1::ITEM_ANIM, 139);
    put<int32_t>(lara2, tr1::ITEM_STATE, (8 << 16) | 8);
    put<int16_t>(lara2, tr1::ITEM_SPEED, 20);
    put<int16_t>(info, tr1::INFO_GUN_STATUS, 1);
    god_mod.pre();
    check(get<int16_t>(lara2, tr1::ITEM_HITPOINTS) == 1000 && get<int16_t>(lara2, tr1::ITEM_ANIM) == tr1::ANIM_STOP &&
              get<int16_t>(lara2, tr1::ITEM_FRAME) == 185 && get<int16_t>(lara2, tr1::ITEM_STATE) == tr1::ST_STOP &&
              get<int16_t>(lara2, tr1::ITEM_GOAL) == tr1::ST_STOP && get<int16_t>(lara2, tr1::ITEM_SPEED) == 0,
          "crushed: hit points back, standing again (anim 11, state 2/2, speed 0)");
    check(get<int16_t>(info, tr1::INFO_GUN_STATUS) == 0, "her hands are free again");
    // killed in the air (inside LaraControl: post)
    put<uint16_t>(lara2, tr1::ITEM_FLAGS, tr1::ITEM_AIRBORNE);
    put<int16_t>(lara2, tr1::ITEM_HITPOINTS, 0);
    god_mod.post();
    check(get<int16_t>(lara2, tr1::ITEM_HITPOINTS) == 1000 && get<int16_t>(lara2, tr1::ITEM_STATE) == tr1::ST_FORWARD_JUMP,
          "killed in the air: falling pose, alive");
    put<uint16_t>(lara2, tr1::ITEM_FLAGS, 0);
    // God Mode off: she can die; switching it on afterwards does not bring her back
    god_mod.on = false;
    put<int16_t>(lara2, tr1::ITEM_HITPOINTS, -1);
    god_mod.pre();
    god_mod.on = true;
    god_mod.post();
    check(get<int16_t>(lara2, tr1::ITEM_HITPOINTS) == -1, "dead before God Mode came on: left dead");

    printf(g_fail ? "\nRESULT: FAIL (%d)\n" : "\nRESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}

#include "stubs_fight.h"
