// Offline test for giveall.cpp (Give Everything) and superweapon.cpp (plasma cannon / nuke launcher) against a fake, executable
// game image: engine functions at their RVAs are "mov rax, imm64; jmp rax" stubs into fakes here.
// Level: rooms with item lists; Lara at the origin facing +z; an optional wall across the level at z = g_wall_z.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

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
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return 0x87; }   // F24: never pressed
bool game_focused() { return false; }
bool menu_is_open() { return false; }
void beep_async(int) {}
static wchar_t g_dir[MAX_PATH];
const wchar_t* module_dir() { return g_dir; }
bool aim_mode_now() { return false; }
bool aim_ray(double*, double*) { return false; }
bool last_view(double*, double*) { return false; }
static int g_kicks = 0, g_shakes = 0, g_hits = 0;
void camera_kick(double) { ++g_kicks; }
void camera_shake(double, int) { ++g_shakes; }
void hit_feedback(bool) { ++g_hits; }
int sfx_add(const int16_t*, int) { return -1; }
void sfx_play(int) {}
int16_t* sfx_buffer(int, int* n) { *n = 0; return nullptr; }
void sfx_mix(int16_t*, int, const float*, double) {}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

struct GV { int32_t x, y, z; int16_t room, pad; };
static double g_wall_z = 1e9;
static int __fastcall fake_los(GV* from, GV* to) {
    if ((from->z < g_wall_z) == (to->z < g_wall_z)) return 1;
    const double t = (g_wall_z - from->z) / static_cast<double>(to->z - from->z);
    to->x = from->x + static_cast<int32_t>((to->x - from->x) * t);
    to->y = from->y + static_cast<int32_t>((to->y - from->y) * t);
    to->z = static_cast<int32_t>(g_wall_z) - (to->z > from->z ? 1 : -1);
    return 0;
}
static int __fastcall fake_clip(GV*, GV*) { return 1; }
static uint8_t g_floor_dummy[16];
static void* __fastcall fake_get_floor(int, int, int, int16_t*) { return g_floor_dummy; }
static void __fastcall fake_target_pos(uint8_t* item, GV* out) {
    out->x = get<int32_t>(item, tr1::ITEM_POS_X);
    out->y = get<int32_t>(item, tr1::ITEM_POS_Y) - 400;
    out->z = get<int32_t>(item, tr1::ITEM_POS_Z);
    out->room = 0;
    out->pad = 0;
}
static std::vector<int> g_exploded, g_added;
static int __fastcall fake_explode(int16_t idx, uint32_t, int16_t) { g_exploded.push_back(idx); return 1; }
static int g_carried[256];
static int __fastcall fake_add(int obj) { g_added.push_back(obj); if (obj >= 0 && obj < 256) ++g_carried[obj]; return 1; }
static int __fastcall fake_request(int obj) { return obj >= 0 && obj < 256 ? g_carried[obj] : 0; }
static int g_displayed = 0;
static void __fastcall fake_display(int16_t, uint8_t*) { ++g_displayed; }
static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}

static uint8_t* g_items = nullptr;
static uint8_t* g_rooms = nullptr;
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tr1::ITEM_STRIDE; }
static void place(int n, int16_t obj, int x, int y, int z, int16_t hp) {
    put<int16_t>(item(n), tr1::ITEM_OBJECT, obj);
    put<int32_t>(item(n), tr1::ITEM_POS_X, x);
    put<int32_t>(item(n), tr1::ITEM_POS_Y, y);
    put<int32_t>(item(n), tr1::ITEM_POS_Z, z);
    put<int16_t>(item(n), tr1::ITEM_HITPOINTS, hp);
    put<uint16_t>(item(n), tr1::ITEM_FLAGS, 0);
}
static void room_list(int r, std::initializer_list<int> ns) {
    int16_t prev = -1;
    std::vector<int> v(ns);
    for (int i = static_cast<int>(v.size()) - 1; i >= 0; --i) { put<int16_t>(item(v[i]), tr1::ITEM_NEXT_ITEM, prev); prev = static_cast<int16_t>(v[i]); }
    put<int16_t>(g_rooms + r * tr1::ROOM_STRIDE, tr1::ROOM_ITEM_LIST, prev);
}
static std::vector<int> list_of(int r) {
    std::vector<int> out;
    for (int16_t i = get<int16_t>(g_rooms + r * tr1::ROOM_STRIDE, tr1::ROOM_ITEM_LIST); i >= 0 && out.size() < 50;
         i = get<int16_t>(item(i), tr1::ITEM_NEXT_ITEM))
        out.push_back(i);
    return out;
}
static bool invisible(int n) { return (get<uint16_t>(item(n), tr1::ITEM_FLAGS) & 6) == 6; }
static int32_t& sg_ammo() { return *reinterpret_cast<int32_t*>(tr1::lara_info() + tr1::INFO_SHOTGUN_AMMO); }

// One game tick in which the shotgun fires (the engine takes 6 shells and sets the flash), or not.
static void tick(bool fire) {
    for (Mod* m : {&giveall_mod, &superweapon_mod}) if (m->pre) m->pre();
    if (fire) {
        sg_ammo() -= 6;
        put<int16_t>(tr1::lara_info(), tr1::INFO_RIGHT_FLASH, 3);
    } else {
        put<int16_t>(tr1::lara_info(), tr1::INFO_RIGHT_FLASH, 0);
    }
    superweapon_mod.post();
}

int main() {
    GetTempPathW(MAX_PATH, g_dir);
    wcscat_s(g_dir, L"trmod_weapons_test");
    CreateDirectoryW(g_dir, nullptr);
    wchar_t state[MAX_PATH];
    swprintf_s(state, L"%s\\trmod_state.ini", g_dir);
    DeleteFileW(state);

    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    stub(tr1::RVA_XLOS, reinterpret_cast<void*>(&fake_los));
    stub(tr1::RVA_ZLOS, reinterpret_cast<void*>(&fake_los));
    stub(tr1::RVA_CLIP_TARGET, reinterpret_cast<void*>(&fake_clip));
    stub(tr1::RVA_GET_FLOOR, reinterpret_cast<void*>(&fake_get_floor));
    stub(tr1::RVA_TARGET_POS, reinterpret_cast<void*>(&fake_target_pos));
    stub(tr1::RVA_EXPLODING_DEATH, reinterpret_cast<void*>(&fake_explode));
    stub(tr1::RVA_INV_ADD_ITEM, reinterpret_cast<void*>(&fake_add));
    stub(tr1::RVA_INV_REQUEST, reinterpret_cast<void*>(&fake_request));
    stub(tr1::RVA_DISPLAY_PICKUP, reinterpret_cast<void*>(&fake_display));
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 40, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_rooms = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ROOM_STRIDE * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    put<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_rooms);
    put<int16_t>(g_base, tr1::RVA_ROOM_COUNT, 2);
    const int16_t kWolf = 7;   // an enemy object: "intelligent"
    put<uint16_t>(g_base, tr1::RVA_OBJECTS + kWolf * tr1::OBJECT_STRIDE + tr1::OBJECT_FLAGS, 3);
    uint8_t* lara = item(0);
    place(0, 0, 0, 0, 0, 1000);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    g_carried[tr1::O_PISTOLS] = 1;

    printf("== Give Everything ==\n");
    check(giveall_mod.init() && superweapon_mod.init(), "init");
    // room 0: Lara, a shotgun, a key, an enemy, a scion; room 1: a picked-up medipack, uzi ammo, a puzzle item
    place(1, tr1::O_SHOTGUN, 100, 0, 100, 0);
    place(2, tr1::O_KEY1, 200, 0, 0, 0);
    place(3, kWolf, 0, 0, 5000, 10);
    place(4, tr1::O_SCION1, 300, 0, 0, 0);
    place(5, tr1::O_MEDI, 0, 0, 0, 0);
    put<uint16_t>(item(5), tr1::ITEM_FLAGS, 6);   // already picked up
    place(6, tr1::O_UZI_AMMO, 0, 0, 0, 0);
    place(7, tr1::O_PUZZLE1, 0, 0, 0, 0);
    room_list(0, {0, 1, 2, 3, 4});
    room_list(1, {5, 6, 7});
    giveall_mod.on = true;
    giveall_mod.on_toggle(true);
    tick(false);
    check(!giveall_mod.on, "one shot: it switched itself off");
    int guns = 0, sg = 0, med = 0, key = 0, puzzle = 0, uziammo = 0, scion = 0;
    for (int o : g_added) {
        guns += (o == tr1::O_SHOTGUN || o == tr1::O_MAGNUMS || o == tr1::O_UZIS || o == tr1::O_PISTOLS);
        sg += o == tr1::O_SG_AMMO; med += o == tr1::O_MEDI || o == tr1::O_BIGMEDI; key += o == tr1::O_KEY1;
        puzzle += o == tr1::O_PUZZLE1; uziammo += o == tr1::O_UZI_AMMO; scion += o == tr1::O_SCION1;
    }
    printf("    Inv_AddItem calls: guns %d, shotgun ammo %d, medipacks %d, key %d, puzzle %d, uzi ammo %d, scion %d\n",
           guns, sg, med, key, puzzle, uziammo, scion);
    check(guns == 4, "shotgun, magnums and uzis given (pistols already carried), plus the shotgun lying in the level");
    check(sg == 20 && med == 20 && uziammo == 11, "20 shotgun boxes, 10+10 medipacks, 10 uzi boxes + the one in the level");
    check(key == 1 && puzzle == 1, "the level's key and puzzle item collected");
    check(scion == 0 && !invisible(4), "the Scion is left alone");
    check(invisible(1) && invisible(2) && invisible(6) && invisible(7), "collected items are invisible");
    check(list_of(0) == std::vector<int>({0, 3, 4}) && list_of(1) == std::vector<int>({5}),
          "and gone from their rooms' item lists (Lara, the enemy and the Scion stay)");
    check(get<uint8_t>(g_base, tr1::RVA_PICKUP_STAT) == 4 && g_displayed == 4, "pickup stat +4, 4 pickup sprites");

    printf("== Super weapons ==\n");
    FxState st;
    superweapon_state(&st);
    check(st.sel == 0 && !st.hud, "starts on the shotgun, no panel");
    // Give Everything gave 10 plasma cells and 3 nukes
    put<int16_t>(tr1::lara_info(), tr1::INFO_GUN_TYPE, 4);
    sg_ammo() = 0;
    superweapon_cycle();
    superweapon_state(&st);
    check(st.sel == 1 && st.ammo == 10 && st.hud, "B: the plasma cannon, 10 cells, panel shown");
    check(get<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN) == 4, "she is asked to switch to the shotgun");

    printf("1. plasma shot without any shells\n");
    place(10, kWolf, 0, 0, 3000, 20);        // straight ahead
    place(11, kWolf, -2000, 0, -1000, 20);   // behind her to the left, out of every burst and cone
    place(12, kWolf, 300, 0, 7000, 20);      // ahead, but behind a wall
    room_list(0, {0, 3, 4, 10, 11, 12});
    put<int16_t>(item(3), tr1::ITEM_HITPOINTS, 0);   // the earlier enemy is out of the way
    g_wall_z = 6000.0;
    for (Mod* m : {&superweapon_mod}) m->pre();
    check(sg_ammo() == 60, "the shotgun gets enough shells to fire (no shells of her own)");
    superweapon_mod.post();
    check(sg_ammo() == 0, "and they are taken away again when it does not fire");
    tick(true);
    superweapon_state(&st);
    check(st.nproj == 1 && st.ammo == 9 && sg_ammo() == 0, "fired: a ball in flight, 9 cells, no shells used");
    int t = 0;
    while (st.nproj > 0 && t < 100) { tick(false); superweapon_state(&st); ++t; }
    printf("    burst after %d ticks; destroyed:", t);
    for (int i : g_exploded) printf(" %d", i);
    printf("\n");
    check(t > 15 && t < 30, "it flies (110 units a tick) to the enemy ahead");
    check(get<int16_t>(item(10), tr1::ITEM_HITPOINTS) == 0 && g_exploded.size() == 1 && g_exploded[0] == 10,
          "the enemy ahead is blown apart (ExplodingDeath), hit points 0");
    check(get<int16_t>(item(11), tr1::ITEM_HITPOINTS) == 20, "the one behind her survives");
    check(get<int16_t>(item(12), tr1::ITEM_HITPOINTS) == 20, "the one behind the wall survives (no line of sight)");
    check(st.nblast == 1 && st.blast[0].kind == 1 && st.blast[0].ntracer == 1, "a plasma blast with one tracer for the overlay");
    check(g_hits == 1 && g_shakes >= 1, "kill feedback and a shake");

    printf("2. plasma cone: enemies ahead of her are hit by the tracers even out of the burst\n");
    g_exploded.clear();
    place(13, kWolf, 1500, 0, 5000, 20);     // 17 degrees off her aim, 2500 from where the ball bursts
    place(14, kWolf, 0, 0, 2000, 20);        // the ball bursts on this one
    room_list(0, {0, 13, 14, 11, 12});
    g_wall_z = 1e9;
    tick(true);
    for (t = 0; t < 100; ++t) { tick(false); superweapon_state(&st); if (st.nproj == 0) break; }
    check(get<int16_t>(item(13), tr1::ITEM_HITPOINTS) == 0 && get<int16_t>(item(14), tr1::ITEM_HITPOINTS) == 0,
          "both destroyed");
    check(get<int16_t>(item(12), tr1::ITEM_HITPOINTS) == 0, "and the one far ahead (7000, inside the cone, now in sight)");
    check(get<int16_t>(item(11), tr1::ITEM_HITPOINTS) == 20, "the one behind her is not");

    printf("3. Nuke: through walls\n");
    superweapon_cycle();
    superweapon_state(&st);
    check(st.sel == 2 && st.ammo == 3, "B again: nuke launcher, 3 nukes");
    g_exploded.clear();
    place(15, kWolf, 0, 0, 9000, 20);        // behind the wall the nuke hits
    place(16, kWolf, -8000, 0, 8000, 20);    // far to the side, 8000 from the blast at z 6000
    room_list(0, {0, 15, 16, 11});
    g_wall_z = 6000.0;
    tick(true);
    for (t = 0; t < 200; ++t) { tick(false); superweapon_state(&st); if (st.nproj == 0) break; }
    printf("    blast after %d ticks\n", t);
    check(get<int16_t>(item(15), tr1::ITEM_HITPOINTS) == 0 && get<int16_t>(item(16), tr1::ITEM_HITPOINTS) == 0 &&
              get<int16_t>(item(11), tr1::ITEM_HITPOINTS) == 0,
          "everything within 12288 destroyed, walls or not");
    check(get<int16_t>(lara, tr1::ITEM_HITPOINTS) == 1000, "she is 6000 away: unhurt");
    check(st.nblast >= 1 && st.ammo == 2, "a nuke blast for the overlay; 2 nukes left");

    printf("4. Nuke too close\n");
    g_wall_z = 1000.0;
    tick(true);
    for (t = 0; t < 50; ++t) { tick(false); superweapon_state(&st); if (st.nproj == 0) break; }
    const int hp = get<int16_t>(lara, tr1::ITEM_HITPOINTS);
    printf("    her health after a nuke on a wall 1000 ahead: %d\n", hp);
    check(hp < 1000 && hp > 500, "she is hurt (and survives at this distance)");

    printf("5. Out of nukes: the shotgun is a shotgun again\n");
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 1000);
    tick(true);   // the last nuke
    for (t = 0; t < 50; ++t) { tick(false); superweapon_state(&st); if (st.nproj == 0) break; }
    check(st.ammo == 0, "no nukes left");
    sg_ammo() = 30;
    tick(true);
    superweapon_state(&st);
    check(st.nproj == 0 && sg_ammo() == 24, "an ordinary shot: no projectile, the shells are used");

    printf("6. Ammo is kept in trmod_state.ini\n");
    superweapon_give(5, 1);
    superweapon_mod.init();
    superweapon_cycle();   // -> shotgun
    superweapon_cycle();   // -> plasma cannon
    superweapon_state(&st);
    check(st.sel == 1 && st.ammo == 8 + 5, "after a restart: 8 + 5 plasma cells");

    printf("7. No shotgun (a new game, Natla's Mines): B gives her one when there is special ammo\n");
    g_carried[tr1::O_SHOTGUN] = 0;
    g_added.clear();
    put<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN, 1);
    superweapon_cycle();   // -> nuke launcher, 1 nuke (superweapon_give(5, 1) above)
    superweapon_state(&st);
    check(st.sel == 2 && st.ammo == 1, "the nuke launcher, 1 nuke");
    check(g_added == std::vector<int>({tr1::O_SHOTGUN}) && g_carried[tr1::O_SHOTGUN] == 1, "she is given the shotgun");
    check(get<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN) == 4, "and switches to it");
    g_carried[tr1::O_SHOTGUN] = 0;
    g_added.clear();
    put<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN, 1);
    superweapon_cycle();   // -> shotgun
    check(g_added.empty() && get<int16_t>(tr1::lara_info(), tr1::INFO_REQUEST_GUN) == 1,
          "back on the plain shotgun: none given, her gun is left alone");

    printf("8. A 1.0.0 state file (the old \"bfg\" key) is still read, then saved under the new name\n");
    DeleteFileW(state);
    WritePrivateProfileStringW(L"superweapon", L"bfg", L"7", state);
    WritePrivateProfileStringW(L"superweapon", L"nukes", L"2", state);
    superweapon_mod.init();
    superweapon_cycle();   // shotgun -> plasma cannon
    superweapon_state(&st);
    check(st.sel == 1 && st.ammo == 7, "the plasma cannon has the 7 cells saved as \"bfg\"");
    superweapon_give(1, 0);   // saves the state
    check(GetPrivateProfileIntW(L"superweapon", L"plasma", -1, state) == 8 &&
              GetPrivateProfileIntW(L"superweapon", L"bfg", -1, state) == -1,
          "saved as plasma=8; the old key is gone");

    printf(g_fail ? "\nRESULT: FAIL (%d)\n" : "\nRESULT: ALL PASS\n", g_fail);
    DeleteFileW(state);
    return g_fail ? 1 : 0;
}
