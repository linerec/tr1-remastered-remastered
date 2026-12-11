// Lara's HD (remastered) model, for the quests: her outfit ("do = outfit classic"), and the weapon hands and holsters
// a level did not load (game_tr1.h, "Lara's HD model").
//
//   * outfit: the interface's outfit field, then the game's own outfit switch (0x76040, what InitialiseLara and photo
//     mode call), which loads the outfit's model and textures when its slot is empty;
//   * gear: Lara's Home loads no gun hands (she has no guns there in the original game). Once she carries a gun there,
//     its hands (gloved and bare) and holster are loaded the same way, so drawn guns are not missing their hands.
//
// A slot can still hold a model from an earlier level (the pointers are not ours to trust), so the first time this
// session a slot that this level did not load is wanted, it is emptied and loaded again. Game thread only.
#include <set>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

using SlotFn = void(__fastcall*)(uint8_t* slot);
using VoidFn = void(__fastcall*)();
using GetGameFn = int(__fastcall*)();
using SetGameFn = void(__fastcall*)(int);
using PathFn = void(__fastcall*)(const char* name, char* out);
using LoadTexFn = void(__fastcall*)(const char* path, uint16_t* ids, int first, int count);

std::set<uint8_t*> g_mine;     // slots loaded here this session
int g_level_outfit = -1;       // the outfit the level loaded (its slot is good)
bool g_logged_gear = false;

uint8_t* iface() { return *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR); }

template <class T>
T fn(uint8_t* ifc, uint32_t off) {
    return *reinterpret_cast<T*>(ifc + off);
}

uint16_t tex_count() { return *reinterpret_cast<uint16_t*>(g_base + tr1::RVA_TEX_COUNT); }

// The textures added to the level's list since `before`, loaded as 0x76040 does.
void load_new_textures(uint8_t* ifc, uint16_t before) {
    const uint16_t after = tex_count();
    if (after <= before) return;
    const int level = *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_LEVEL);
    if (level < 0 || level >= 0x1A) {
        log("lara_hd: %d new textures, but level %d has no path; not loaded", after - before, level);
        return;
    }
    const char* name = reinterpret_cast<const char* const*>(g_base + tr1::RVA_LEVEL_PATHS)[level];
    char path[0x200] = {};
    fn<PathFn>(ifc, tr1::IFACE_CB_PATH)(name, path);
    fn<LoadTexFn>(ifc, tr1::IFACE_CB_LOAD_TEX)(path, reinterpret_cast<uint16_t*>(g_base + tr1::RVA_TEX_IDS), before,
                                               after - before);
    log("lara_hd: %d new textures loaded (%s)", after - before, name);
}

// Loads one hand or holster slot from ITEM\<name>.TRM. True when it holds a model now.
bool load_slot(uint8_t* slot, const char* name) {
    uint8_t* ifc = iface();
    if (!ifc || !name) return false;
    *reinterpret_cast<const char**>(slot) = name;
    *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) = nullptr;
    const uint16_t before = tex_count();
    const int game = fn<GetGameFn>(ifc, tr1::IFACE_CB_GET_GAME)();
    fn<SetGameFn>(ifc, tr1::IFACE_CB_SET_GAME)(0);
    *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_DLC_LOAD) = 0;
    reinterpret_cast<SlotFn>(g_base + tr1::RVA_HD_LOAD_SLOT)(slot);
    fn<SetGameFn>(ifc, tr1::IFACE_CB_SET_GAME)(game);
    load_new_textures(ifc, before);
    g_mine.insert(slot);
    const bool ok = *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) != nullptr;
    log("lara_hd: %s %s", name, ok ? "loaded" : "NOT loaded (no ITEM file?)");
    return ok;
}

uint8_t* hand_slot(int i) { return g_base + tr1::RVA_HD_HANDS + static_cast<size_t>(i) * tr1::HD_SLOT_STRIDE; }
uint8_t* holster_slot(int i) { return g_base + tr1::RVA_HD_HOLSTERS + static_cast<size_t>(i) * tr1::HD_SLOT_STRIDE; }
const char* hand_name(int i) { return reinterpret_cast<const char* const*>(g_base + tr1::RVA_HD_HAND_NAMES)[i]; }
const char* holster_name(int i) { return reinterpret_cast<const char* const*>(g_base + tr1::RVA_HD_HOLSTER_NAMES)[i]; }

struct Gear { int object, hand, bare, holster; };
const Gear kGear[] = {
    {tr1::O_PISTOLS, 11, 28, 1}, {tr1::O_UZIS, 12, 29, 2}, {tr1::O_SHOTGUN, 13, 26, 3}, {tr1::O_MAGNUMS, 14, 30, 4},
};

}  // namespace

// A new level session: forget what was loaded (the level loaded its own models).
void lara_hd_session() {
    g_mine.clear();
    g_logged_gear = false;
    uint8_t* ifc = iface();
    g_level_outfit = ifc ? *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_OUTFIT) : -1;
}

// Makes `outfit` (1..14, game_tr1.h) Lara's HD outfit. False when it cannot be.
bool lara_hd_outfit(int outfit) {
    uint8_t* ifc = iface();
    if (!ifc || outfit < 1 || outfit > 14) return false;
    uint8_t* slot = g_base + tr1::RVA_HD_OUTFITS + static_cast<size_t>(outfit) * tr1::HD_SLOT_STRIDE;
    if (!*reinterpret_cast<const char**>(slot)) {
        log("lara_hd: outfit %d has no slot name; not changed", outfit);
        return false;
    }
    if (outfit != g_level_outfit && !g_mine.count(slot)) *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) = nullptr;
    *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_OUTFIT) = outfit;
    reinterpret_cast<VoidFn>(g_base + tr1::RVA_HD_SET_OUTFIT)();
    g_mine.insert(slot);
    const bool ok = *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) != nullptr;
    log("lara_hd: outfit %d (%s)%s", outfit, *reinterpret_cast<const char**>(slot), ok ? "" : ": NO model loaded");
    return ok;
}

// Every tick: in Lara's Home, the hands and holster of each gun she carries (once a session).
void lara_hd_tick(int level, int (*carried)(int object)) {
    if (level != 0) return;
    for (const Gear& g : kGear) {
        if (g_mine.count(hand_slot(g.hand)) || carried(g.object) <= 0) continue;
        if (!g_logged_gear) {
            g_logged_gear = true;
            log("lara_hd: Lara's Home loads no gun hands; loading those of the guns she carries");
        }
        load_slot(hand_slot(g.hand), hand_name(g.hand));
        load_slot(hand_slot(g.bare), hand_name(g.bare));
        if (!g_mine.count(holster_slot(g.holster))) load_slot(holster_slot(g.holster), holster_name(g.holster));
    }
}

}  // namespace trmod
