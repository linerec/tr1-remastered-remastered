// Give everything: one-shot actions, on the weapon wheel's outer buttons (giveall_request; not in the toggle menu).
// On the next game tick:
//   * weapons: every gun (pistols, shotgun, magnums, uzis) and plenty of ammo;
//   * items: small and large medipacks, and every item still lying in this level, wherever it is: weapons, ammo,
//     medipacks, keys, puzzle items, lead bars and quest pickups. It does what the game's own pickup does (0x38D30):
//     count it in the level stats, Inv_AddItem, mark the item invisible and take it out of its room's item list. The
//     Scion pieces are left alone: picking those up runs level-ending / cut-scene logic.
// Inv_AddItem only gives what this level has a model for (the item or its inventory option); the log lists what
// was given. The achievement checks the game runs on a real pickup are not called.
#include <initializer_list>

#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

using AddItemFn = int(__fastcall*)(int);
using RequestFn = int(__fastcall*)(int);
using DisplayFn = void(__fastcall*)(int16_t, uint8_t*);

volatile bool g_want_weapons = false, g_want_items = false;
int g_sg_boxes = 20, g_mag_boxes = 10, g_uzi_boxes = 10, g_medi = 10, g_bigmedi = 10;
bool g_collect = true;

int add(int obj) { return reinterpret_cast<AddItemFn>(g_base + tr1::RVA_INV_ADD_ITEM)(obj); }
int carried(int obj) { return reinterpret_cast<RequestFn>(g_base + tr1::RVA_INV_REQUEST)(obj); }

bool collectable(int obj) {
    const auto in = [obj](int first, int last) { return obj >= first && obj <= last; };
    if (in(tr1::O_PUZZLE1, tr1::O_PUZZLE1 + 3) || in(tr1::O_KEY1, tr1::O_KEY1 + 3) || in(tr1::O_PICKUP1, tr1::O_PICKUP2)) return true;
    // Guns, ammunition, medipacks and, in the second game, flares lie in one row (its secrets are left alone).
    if (eng::two()) return in(::tr2::O_PISTOLS, ::tr2::O_FLARES);
    return in(::tr1::O_PISTOLS, ::tr1::O_UZIS) || in(::tr1::O_SG_AMMO, ::tr1::O_UZI_AMMO) || in(::tr1::O_MEDI, ::tr1::O_BIGMEDI) || obj == ::tr1::O_LEADBAR;
}

// Pick up every collectable item still in the level's rooms. Returns how many.
int collect_level() {
    uint8_t* rooms = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ROOMS_PTR);
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int nrooms = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!rooms || !items || nrooms <= 0) return 0;
    auto display = reinterpret_cast<DisplayFn>(g_base + tr1::RVA_DISPLAY_PICKUP);
    auto* stat = g_base + tr1::RVA_PICKUP_STAT;
    int got = 0, shown = 0;
    for (int r = 0; r < nrooms && r < 1024; ++r) {
        auto* head = reinterpret_cast<int16_t*>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE + tr1::ROOM_ITEM_LIST);
        int16_t prev = -1;
        int guard = 0;
        for (int16_t idx = *head; idx >= 0 && guard < 4096; ++guard) {
            uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
            const int16_t next = *reinterpret_cast<int16_t*>(it + tr1::ITEM_NEXT_ITEM);
            const int16_t obj = *reinterpret_cast<int16_t*>(it + tr1::ITEM_OBJECT);
            auto* flags = reinterpret_cast<uint16_t*>(it + tr1::ITEM_FLAGS);
            if (collectable(obj) && (*flags & tr1::ITEM_STATUS_MASK) != tr1::ITEM_STATUS_MASK) {
                if (shown < 6) { display(obj, it); ++shown; }   // the pickup sprites in the corner (the game shows up to 12)
                ++*stat;
                add(obj);   // may turn other shotgun items in the level into ammo: those are picked up as ammo
                *flags |= tr1::ITEM_STATUS_MASK;
                if (prev < 0) *head = next;   // out of the room's list, as the game's pickup does
                else *reinterpret_cast<int16_t*>(items + static_cast<size_t>(prev) * tr1::ITEM_STRIDE + tr1::ITEM_NEXT_ITEM) = next;
                *reinterpret_cast<int16_t*>(it + tr1::ITEM_NEXT_ITEM) = -1;
                ++got;
            } else {
                prev = idx;
            }
            idx = next;
        }
    }
    return got;
}

void give_weapons() {
    int guns = 0;
    const int first = tr1::O_PISTOLS, last = eng::two() ? int(::tr2::O_GRENADE) : int(::tr1::O_UZIS);   // (in one row in both games)
    for (int g = first; g <= last; ++g)
        if (carried(g) == 0) {
            add(g);
            if (carried(g) > 0) ++guns;   // counted by what she carries after: the game's add reports 0 for a gun
        }
    int boxes = 0;
    for (int i = 0; i < g_sg_boxes; ++i) boxes += add(tr1::O_SG_AMMO) ? 1 : 0;
    for (int i = 0; i < g_mag_boxes; ++i) boxes += add(tr1::O_MAG_AMMO) ? 1 : 0;
    for (int i = 0; i < g_uzi_boxes; ++i) boxes += add(tr1::O_UZI_AMMO) ? 1 : 0;
    if (eng::two())   // harpoons, M16 clips, grenades: ten boxes each; and flares
        for (int o : {int(::tr2::O_HARPOON_AMMO), int(::tr2::O_M16_AMMO), int(::tr2::O_GRENADE_AMMO), int(::tr2::O_FLARES)})
            for (int i = 0; i < 10; ++i) boxes += add(o) ? 1 : 0;
    // ammo for a gun she owns goes straight to the counter, and Inv_AddItem reports 0 for that: count by owned guns
    const uint8_t* info = tr1::lara_info();
    log("giveall: weapons: %d new gun(s); ammo now shotgun %d, magnums %d, uzis %d (%d boxes as items)", guns,
        *reinterpret_cast<const int32_t*>(info + tr1::INFO_SHOTGUN_AMMO),
        *reinterpret_cast<const int32_t*>(info + tr1::INFO_MAGNUM_AMMO),
        *reinterpret_cast<const int32_t*>(info + tr1::INFO_UZI_AMMO), boxes);
}

void give_items() {
    int medi = 0;
    for (int i = 0; i < g_medi; ++i) medi += add(tr1::O_MEDI);
    for (int i = 0; i < g_bigmedi; ++i) medi += add(tr1::O_BIGMEDI);
    const int level = g_collect ? collect_level() : 0;
    log("giveall: items: %d medipack(s); %d item(s) collected from this level", medi, level);
}

void giveall_toggle(bool on) {   // the old "everything" switch (the autopilot still uses it)
    if (on) { g_want_weapons = true; g_want_items = true; }
}

void giveall_pre() {
    if (!g_want_weapons && !g_want_items) return;
    const bool weapons = g_want_weapons, items = g_want_items;
    g_want_weapons = g_want_items = false;
    giveall_mod.on = false;
    __try {
        uint8_t* lara = tr1::lara_item();
        if (!lara || *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) <= 0) {
            log("giveall: not now (no Lara, or she is dead)");
            return;
        }
        if (weapons) give_weapons();
        if (items) give_items();
        beep_async(1500);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("giveall: access violation; stopped");
    }
}

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool giveall_init() {
    if (!cfg_int(L"giveall", L"enabled", 1)) return false;
    g_sg_boxes = clampi(cfg_int(L"giveall", L"shotgun_boxes", 20), 0, 200);
    g_mag_boxes = clampi(cfg_int(L"giveall", L"magnum_boxes", 10), 0, 200);
    g_uzi_boxes = clampi(cfg_int(L"giveall", L"uzi_boxes", 10), 0, 200);
    g_medi = clampi(cfg_int(L"giveall", L"medipacks", 10), 0, 100);
    g_bigmedi = clampi(cfg_int(L"giveall", L"large_medipacks", 10), 0, 100);
    g_collect = cfg_int(L"giveall", L"collect_level_items", 1) != 0;
    giveall_mod.on = false;
    log("giveall: one-shot actions ready on the weapon wheel (shotgun %d / magnum %d / uzi %d boxes, %d + %d medipacks, "
        "collect level items %d)", g_sg_boxes, g_mag_boxes, g_uzi_boxes, g_medi, g_bigmedi, (int)g_collect);
    return true;
}

}  // namespace

void giveall_request(bool weapons, bool items) {
    if (weapons) g_want_weapons = true;
    if (items) g_want_items = true;
}

// No menu label: these are one-shot actions on the weapon wheel, the toggle menu only has switches.
Mod giveall_mod = {"giveall", nullptr, giveall_init, giveall_pre, nullptr, giveall_toggle, false, false, BOTH_GAMES};

}  // namespace trmod
