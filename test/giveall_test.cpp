// Offline test for giveall.cpp (Give Everything) against a fake, executable game image: engine functions at their
// RVAs are "mov rax, imm64; jmp rax" stubs into fakes here.
// Level: rooms with item lists; Lara at the origin.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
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
void beep_async(int) {}
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static std::vector<int> g_added;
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

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x500000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    stub(tr1::RVA_INV_ADD_ITEM, reinterpret_cast<void*>(&fake_add));
    stub(tr1::RVA_INV_REQUEST, reinterpret_cast<void*>(&fake_request));
    stub(tr1::RVA_DISPLAY_PICKUP, reinterpret_cast<void*>(&fake_display));
    g_items = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ITEM_STRIDE * 40, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_rooms = static_cast<uint8_t*>(VirtualAlloc(nullptr, tr1::ROOM_STRIDE * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_ITEMS_PTR, g_items);
    put<uint8_t*>(g_base, tr1::RVA_ROOMS_PTR, g_rooms);
    put<int16_t>(g_base, tr1::RVA_ROOM_COUNT, 2);
    const int16_t kWolf = 7;   // an enemy object
    uint8_t* lara = item(0);
    place(0, 0, 0, 0, 0, 1000);
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    g_carried[tr1::O_PISTOLS] = 1;

    printf("== Give Everything ==\n");
    check(giveall_mod.init(), "init");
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
    giveall_mod.pre();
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

    printf("== Not now: no Lara / dead ==\n");
    g_added.clear();
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 0);
    giveall_mod.on = true;
    giveall_mod.on_toggle(true);
    giveall_mod.pre();
    check(g_added.empty() && !giveall_mod.on, "she is dead: nothing given, the action switches itself off");

    printf("== The weapon wheel's buttons: weapons only, items only ==\n");
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 1000);
    check(giveall_mod.label == nullptr, "not in the toggle menu (no label)");
    place(8, tr1::O_KEY1, 0, 0, 0, 0);
    room_list(2, {8});
    put<int16_t>(g_base, tr1::RVA_ROOM_COUNT, 3);
    g_added.clear();
    giveall_request(true, false);
    giveall_mod.pre();
    bool only_weapons = !g_added.empty();
    for (int o : g_added)
        only_weapons = only_weapons && (o == tr1::O_SHOTGUN || o == tr1::O_MAGNUMS || o == tr1::O_UZIS ||
                                        o == tr1::O_PISTOLS || o == tr1::O_SG_AMMO || o == tr1::O_MAG_AMMO ||
                                        o == tr1::O_UZI_AMMO);
    check(only_weapons && !invisible(8), "weapons: guns and ammo only; the key in the level stays");
    g_added.clear();
    giveall_request(false, true);
    giveall_mod.pre();
    int items_med = 0, items_key = 0, items_gun = 0;
    for (int o : g_added) {
        items_med += o == tr1::O_MEDI || o == tr1::O_BIGMEDI;
        items_key += o == tr1::O_KEY1;
        items_gun += o == tr1::O_SG_AMMO || o == tr1::O_MAG_AMMO;
    }
    check(items_med == 20 && items_key == 1 && items_gun == 0 && invisible(8),
          "items: 10+10 medipacks and the level's key; no ammo boxes");
    g_added.clear();
    giveall_mod.pre();
    check(g_added.empty(), "nothing more without a new request");

    printf(g_fail ? "\nRESULT: FAIL (%d)\n" : "\nRESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
