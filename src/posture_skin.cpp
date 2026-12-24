// Her collarbones in the engine's own drawing (posture_skin.h), in both games. An outfit's file goes through RVA_HD_LOAD_SLOT into a buffer
// and from there to the graphics card (interface +0x180): on that way, in the buffer, the corners near her shoulders get their two bones,
// and her rucksack its own. Whenever the engine hands its bones to the shader (interface +0x220, always thirty-two) the three are reckoned beside them. No file is
// changed, and nothing is done to any other model; one that has bones there itself (a car's) keeps them. [lara] skin in trr.ini.
#include <cstring>

#include "common.h"
#include "engine.h"
#include "posture.h"
#include "posture_skin.h"

namespace trmod { namespace posture {
namespace {
using SlotFn = void(__fastcall*)(uint8_t* slot);
using MeshFn = void*(__fastcall*)(int32_t* data, int kind, int index);
using BonesFn = void(__fastcall*)(float* bones);
constexpr uint32_t kMesh = 0x180, kBones = 0x220;          // of the interface: the program's, the same table for both games
constexpr int kMoves = 2, kFineMoves = 4;                  // the kinds of model that have bones

eng::Orig<SlotFn> g_load;
MeshFn g_mesh = nullptr;
BonesFn g_bones = nullptr;
bool g_outfit = false;                                     // the slot that is being loaded is one of her outfits
int g_own = 0;                                             // how many bones the body has itself whose bones come next; 0: it is none (her face, her braid, what she holds)
int g_said = 0;

void* __fastcall mesh(int32_t* data, int kind, int index) {
    if (g_outfit && (kind == kMoves || kind == kFineMoves) && index == 2 && data && data[0] > 0 && data[1] > 0) {
        auto* const corners = reinterpret_cast<Corner*>(data + 2 + ((data[0] * 2 + 2) >> 2));
        const int size = kind == kMoves ? kCorner : kFine;
        const bool ok = hers(corners, data[1], size);
        const int n = ok ? sew(corners, data[1], kCollar30, size) : 0, bag = ok ? strap_on(corners, data[1], reinterpret_cast<const uint16_t*>(data + 2), data[0], size) : 0;
        if (n > 0) sewn() = true;
        if (g_said++ < 4) log("lara: her shoulders have their skin (%d of %d corners), %d are her rucksack", n, data[1], bag);
    }
    return g_mesh(data, kind, index);
}
void __fastcall bones(float* m) {
    if (m && reinterpret_cast<uint8_t*>(m) == both::RVA_SKIN_MATRICES.at() && g_own <= kCollar30) {
        const float* const arm[2] = {m + 12 * ArmR, m + 12 * ArmL};
        float* const out[2] = {m + 12 * kCollar30, m + 12 * (kCollar30 + 1)};
        collars(m + 12 * Chest, arm, out);
        if (room_for_pack(g_own)) pack(m + 12 * Chest, packed(), m + 12 * kPack);
    }
    g_own = 0;
    g_bones(m);
}
void many(uint8_t* item) {                                 // before an item's own bones are handed over
    const int o = item ? *reinterpret_cast<const int16_t*>(item + both::ITEM_OBJECT) : -1;
    if (o < 0) return;
    const uint8_t* const object = both::RVA_OBJECTS.at() + size_t(o) * both::OBJECT_STRIDE;
    const int own = *reinterpret_cast<const int32_t*>(object + both::OBJECT_SKIN_BONES);
    g_own = own ? own : *reinterpret_cast<const int16_t*>(object + both::OBJECT_NMESHES);
}
eng::Orig<SlotFn> g_items;                                 // (in the second game; in the first headshot.cpp has the hook and tells)
void __fastcall item_bones(uint8_t* item) { g_items(item); many(item); }
// The table is filled when the program calls the DLL, long after ours has begun: at the first outfit it is there.
bool table() {
    if (g_mesh) return true;
    uint8_t* const face = *reinterpret_cast<uint8_t**>(both::RVA_IFACE_PTR.at());
    if (!face) return false;
    auto* const mesh_ = reinterpret_cast<MeshFn*>(face + kMesh);
    auto* const bones_ = reinterpret_cast<BonesFn*>(face + kBones);
    if (!*mesh_ || !*bones_) return false;
    g_mesh = *mesh_;
    g_bones = *bones_;
    *bones_ = &bones;
    *mesh_ = &mesh;
    return true;
}
void __fastcall load(uint8_t* slot) {
    const char* const name = slot ? *reinterpret_cast<const char* const*>(slot) : nullptr;
    g_outfit = name && !strncmp(name, "OUTFIT_TR", 9) && table();
    g_load(slot);
    g_outfit = false;
}
}  // namespace

bool skin_begin() {
    skins() = cfg_int(L"lara", L"skin", 1) != 0;
    if (much() <= 0 || !skins() || !shared_anim_hooks_install()) return false;
    static const uint8_t expect[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0, 0, 0, 0x48, 0x8B, 0x05};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + ::tr1::RVA_HD_LOAD_SLOT, expect, sizeof expect, 5, reinterpret_cast<void*>(&load), &orig)) {
        log("lara: the loading of outfits is not where it should be; her shoulders keep the game's skin");
        return false;
    }
    g_load = reinterpret_cast<SlotFn>(orig);
    eng::also(both::RVA_HD_LOAD_SLOT, reinterpret_cast<void*>(&load), g_load, "HD slot");
    eng::also(both::RVA_SKIN_BONES, reinterpret_cast<void*>(&item_bones), g_items, "item bones");
    skin_bones_register(&many);
    return true;
}
} }  // namespace trmod::posture
