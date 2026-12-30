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
#include "engine.h"
#include "hand_contact.h"
#include "posture_skin.h"
#include "wide_tex.h"

namespace trmod {
namespace {

using SlotFn = void(__fastcall*)(uint8_t* slot);
using VoidFn = void(__fastcall*)();
using GetGameFn = int(__fastcall*)();
using SetGameFn = void(__fastcall*)(int);
using PathFn = void(__fastcall*)(const char* name, char* out);
using LoadTexFn = void(__fastcall*)(const char* path, uint16_t* ids, int first, int count);

std::set<uint8_t*> g_mine;     // slots loaded here this session
std::set<uint8_t*> g_mine_home;   // the same of Home, while she is away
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
    fn<LoadTexFn>(ifc, tr1::IFACE_CB_LOAD_TEX)(path, wide::list(), before,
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

struct Held { const char* name; int hand, bare, holster; };
const Held kHeld[] = {{"pistol", 11, 28, 1}, {"uzi", 12, 29, 2}, {"shotgun", 13, 26, 3}, {"magnum", 14, 30, 4}, {"flare", 22, 27, 0}};
uint8_t g_gear_was[5] = {};
bool g_gear_lent = false;
std::set<uint8_t*> g_asked;                                               // slots a film has asked for: each once
const Held* held(const char* name) {
    for (const Held& h : kHeld) if (name && !strcmp(name, h.name)) return &h;
    return nullptr;
}
void there(uint8_t* slot, const char* name) {
    if (!*reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) && g_asked.insert(slot).second) load_slot(slot, name);
}
void there(const Held& h) {
    there(hand_slot(h.hand), hand_name(h.hand));
    there(hand_slot(h.bare), hand_name(h.bare));
    if (h.holster) there(holster_slot(h.holster), holster_name(h.holster));
}

}  // namespace

// The braid's model lies in the outfits' first slot, and without one the game draws none (0x55C90).
namespace { void* g_braid = nullptr; }
void lara_hd_braid(bool there_) {
    void*& data = *reinterpret_cast<void**>(g_base + tr1::RVA_HD_OUTFITS + tr1::HD_SLOT_DATA);
    if (!there_ && data) { g_braid = data; data = nullptr; }
    else if (there_ && g_braid) { if (!data) data = g_braid; g_braid = nullptr; }
}
void lara_hd_pack(bool there_) { posture::packed() = there_; }
void lara_hd_holds(const char* right, const char* left, bool armed) {
    uint8_t* const ifc = iface();
    if (!ifc) return;
    uint8_t* const g = ifc + tr1::IFACE_HANDS;                             // left hand, right hand, left thigh, right thigh, back
    if (!g_gear_lent) { memcpy(g_gear_was, g, sizeof g_gear_was); g_gear_lent = true; }
    const Held *const r = held(right), *const l = held(left);
    if (armed) there(kHeld[0]);
    if (r) there(*r);
    if (l) there(*l);
    int own = g_gear_was[2] ? g_gear_was[2] : g_gear_was[3];               // drawn when the film began: they were in her hands
    for (const Held& h : kHeld) if (!own && g_gear_was[1] == h.hand) own = h.holster;
    if (!own && armed) own = 1;
    g[0] = uint8_t(l ? l->hand : 0); g[1] = uint8_t(r ? r->hand : 0);
    g[2] = uint8_t(l && l->holster == own ? 0 : own); g[3] = uint8_t(r && r->holster == own ? 0 : own);
}
void lara_hd_holds_over(bool armed) {
    uint8_t* const ifc = iface();
    if (!g_gear_lent || !ifc) return;
    g_gear_lent = false;
    memcpy(ifc + tr1::IFACE_HANDS, g_gear_was, sizeof g_gear_was);
    if (armed && !g_gear_was[0] && !g_gear_was[1] && !g_gear_was[2]) ifc[tr1::IFACE_HANDS + 2] = ifc[tr1::IFACE_HANDS + 3] = 1;
}

void lara_hd_hands(int shape) {
    static uint8_t mine[2] = {};
    uint8_t* const ifc = iface();
    if (!ifc) return;
    const int outfit = *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_OUTFIT);
    if (shape == 1 && both::level()) shape = 2;                           // only the Home and the town have the closing hands
    int slot = shape ? shape + (outfit >= 0 && outfit <= 32 && (0x1F8FFC084ull >> outfit & 1) ? 0 : 5) : 0;     // without gloves, with
    if (slot && !*reinterpret_cast<void**>(hand_slot(slot) + tr1::HD_SLOT_DATA)) slot = 0;
    uint8_t* const g = ifc + tr1::IFACE_HANDS;
    bool lent = false;
    for (int i = 0; i < 2; ++i) {
        if (g_gear_lent || (g[i] && g[i] != mine[i])) { mine[i] = 0; continue; }     // a film's, or a gun
        if (g[i] != slot) g[i] = uint8_t(slot);
        mine[i] = uint8_t(slot);
        lent |= slot != 0;
    }
    contactpose::lent() = lent ? shape : 0;
}

// A new level session: forget what was loaded (the level loaded its own models).
void lara_hd_session() {
    g_asked.clear();
    g_gear_lent = false;                                                   // the level has written them anew
    g_braid = nullptr;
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

// ---- several stages in memory (stages.cpp): each has slots of its own ----
// Before a stage is loaded beside the live one (`all`: its slots are still copies of the live one's), or once the live
// one has started (`all` false: the outfit it loaded is good, what the others hold is from an earlier level): empty.
void lara_hd_tidy(bool all) {
    uint8_t* ifc = iface();
    const int own = ifc && !all ? *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_OUTFIT) : -1;
    auto empty = [](uint8_t* slot) { *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) = nullptr; };
    for (int i = all ? 0 : 1; i < 45; ++i)                                 // (slot 0 is the braid: every level has it)
        if (i != own) empty(g_base + tr1::RVA_HD_OUTFITS + static_cast<size_t>(i) * tr1::HD_SLOT_STRIDE);
    for (int i = 0; all && i < 41; ++i) empty(hand_slot(i));
    for (int i = 0; all && i < 13; ++i) empty(holster_slot(i));
}
// She wears `outfit` in the live stage, whose slots are tidy: loaded if it is not there yet.
bool lara_hd_wear(int outfit) {
    uint8_t* ifc = iface();
    if (!ifc || outfit < 1 || outfit > 14) return false;
    uint8_t* slot = g_base + tr1::RVA_HD_OUTFITS + static_cast<size_t>(outfit) * tr1::HD_SLOT_STRIDE;
    if (!*reinterpret_cast<const char**>(slot)) return false;
    *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_OUTFIT) = outfit;
    reinterpret_cast<VoidFn>(g_base + tr1::RVA_HD_SET_OUTFIT)();           // (loads only an empty slot)
    return *reinterpret_cast<void**>(slot + tr1::HD_SLOT_DATA) != nullptr;
}
std::string lara_hd_file(int outfit) {
    const int o = outfit > 0 ? outfit : lara_hd_wears();
    if (!g_base || o < 1 || o > 44) return "";
    const char* const n = *reinterpret_cast<const char**>(g_base + tr1::RVA_HD_OUTFITS + static_cast<size_t>(o) * tr1::HD_SLOT_STRIDE);
    return n ? n : "";
}
int lara_hd_number(const char* name) {                                     // of an outfit by its name without OUTFIT_, or by its number; 0: none
    if (!g_base || !name || !*name) return 0;
    if (const int n = atoi(name)) return n >= 1 && n <= 14 ? n : 0;
    for (int i = 1; i <= 14; ++i) {
        const char* const n = *reinterpret_cast<const char**>(g_base + tr1::RVA_HD_OUTFITS + static_cast<size_t>(i) * tr1::HD_SLOT_STRIDE);
        if (n && !_strnicmp(n, "OUTFIT_", 7) && !_stricmp(n + 7, name)) return i;
    }
    return 0;
}
int lara_hd_wears() { return iface() ? *reinterpret_cast<int32_t*>(iface() + tr1::IFACE_OUTFIT) : -1; }
// Home is laid aside, and live again: which slots were loaded here goes on being known.
void lara_hd_leaves() { g_mine_home = g_mine; }
void lara_hd_returns() {
    g_mine = g_mine_home;
    g_logged_gear = true;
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
