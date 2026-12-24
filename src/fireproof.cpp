// Fireproof: Lara does not catch fire, flames and lava do not hurt her, and lava floors no longer kill her.
//
// Engine (tomb1_orig.dll, D):
//   LavaBurn 0x48120 - called by the trigger code for lava floors (0xA100) and by the lava wedge (0x48640). When her
//       feet are on the floor it sets her hit points to -1, sets the burning flag (LARA_INFO+0x3C bit 0x10, 0x33E91C)
//       and creates 10 flame effects (object 0xB2) stuck to her (effect counter < 0). Skipped while the mod is on.
//   Flame control 0x47B60 (effect object 0xB2): a flame stuck to Lara hurts her every tick; a flame emitter's flame
//       hurts her when she is near and sets her on fire when she is very close. Both use the damage function 0x5AEF0.
//       Its own exception is water_status 3 (the old "cheat" fly mode): stuck flames are put out (burning flag
//       cleared) and nothing is set alight. So while the mod is on, the call runs with water_status 3 and any hit
//       points it still takes are given back.
//   Lava particle control 0x48470 (lava emitter, object 0xB0): hurts her when a particle lands on her; the hit points
//       are given back.
// The hit flag (ITEM_FLAGS bit 0x10) those calls set is put back as well, so she does not flinch.
#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

using LavaBurnFn = void(__fastcall*)(uint64_t);
using FxControlFn = void(__fastcall*)(int16_t);
LavaBurnFn g_orig_lava_burn = nullptr;
eng::Orig<FxControlFn> g_orig_flame, g_orig_lava_fx, g_orig_jet;
int g_logged = 0;

constexpr uint16_t kHitFlag = 0x10;   // ITEM_FLAGS: hit this frame

struct Saved {
    uint8_t* item = nullptr;
    int16_t hp = 0;
    uint16_t hit = 0;
};

Saved save_lara() {
    Saved s;
    __try {
        s.item = tr1::lara_item();
        if (s.item) {
            s.hp = *reinterpret_cast<int16_t*>(s.item + tr1::ITEM_HITPOINTS);
            s.hit = *reinterpret_cast<uint16_t*>(s.item + tr1::ITEM_FLAGS) & kHitFlag;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s.item = nullptr;
    }
    return s;
}

void give_back(const Saved& s, const char* what) {
    if (!s.item || s.hp < 1) return;   // never revive her
    __try {
        if (tr1::lara_item() != s.item) return;
        auto* hp = reinterpret_cast<int16_t*>(s.item + tr1::ITEM_HITPOINTS);
        auto* flags = reinterpret_cast<uint16_t*>(s.item + tr1::ITEM_FLAGS);
        if (*hp < s.hp) {
            if (g_logged++ < 50) log("fireproof: %s took %d hit points; given back", what, s.hp - *hp);
            *hp = s.hp;
            *flags = static_cast<uint16_t>((*flags & ~kHitFlag) | s.hit);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void __fastcall lava_burn_hook(uint64_t a) {
    if (fireproof_mod.on) return;
    g_orig_lava_burn(a);
}

void no_flame(const eng::Orig<FxControlFn>& control, int16_t fx, const char* what) {
    if (!fireproof_mod.on) { control(fx); return; }
    const Saved s = save_lara();
    auto* ws = reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS);
    const int16_t ws_saved = *ws;
    *ws = 3;   // the engine's own "cannot burn" case
    control(fx);
    if (*ws == 3) *ws = ws_saved;
    give_back(s, what);
}
void __fastcall flame_hook(int16_t fx) { no_flame(g_orig_flame, fx, "a flame"); }
void __fastcall jet_hook(int16_t fx) { no_flame(g_orig_jet, fx, "a flame-thrower"); }   // (the second game's men)

void __fastcall lava_fx_hook(int16_t fx) {
    if (!fireproof_mod.on) { g_orig_lava_fx(fx); return; }
    const Saved s = save_lara();
    g_orig_lava_fx(fx);
    give_back(s, "a lava drop");
}

bool fireproof_init() {
    if (!cfg_int(L"fireproof", L"enabled", 1)) return false;
    if (!g_orig_lava_burn) {
        static const uint8_t lava[6] = {0x48, 0x89, 0x4C, 0x24, 0x08, 0x53};         // mov [rsp+8],rcx; push rbx
        static const uint8_t flame[8] = {0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30};  // push rbp/rsi/rdi; sub rsp,30h
        static const uint8_t drop[6] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48};         // mov [rsp+10h],rbx
        void* o1 = nullptr;
        void* o2 = nullptr;
        void* o3 = nullptr;
        const bool ok1 = install_entry_hook(g_base + ::tr1::RVA_LAVA_BURN, lava, sizeof(lava), 5,
                                            reinterpret_cast<void*>(&lava_burn_hook), &o1);
        const bool ok2 = ok1 && install_entry_hook(g_base + tr1::RVA_FLAME_CONTROL, flame, sizeof(flame), 8,
                                                   reinterpret_cast<void*>(&flame_hook), &o2);
        const bool ok3 = ok2 && install_entry_hook(g_base + tr1::RVA_LAVA_FX_CONTROL, drop, sizeof(drop), 5,
                                                   reinterpret_cast<void*>(&lava_fx_hook), &o3);
        // Each original is usable as soon as its own hook is in, even if a later one failed.
        if (ok1) g_orig_lava_burn = reinterpret_cast<LavaBurnFn>(o1);
        if (ok2) g_orig_flame = reinterpret_cast<FxControlFn>(o2);
        if (ok3) g_orig_lava_fx = reinterpret_cast<FxControlFn>(o3);
        // The second game's lava floor burns her in its trigger code itself, where nothing can be hooked: that stays deadly.
        if (ok2) eng::also(tr1::RVA_FLAME_CONTROL, reinterpret_cast<void*>(&flame_hook), g_orig_flame, "FlameControl"),
                 eng::also(eng::Rva{0, ::tr2::RVA_FLAME_JET_CONTROL}, reinterpret_cast<void*>(&jet_hook), g_orig_jet, "the flame-throwers");
        if (ok3) eng::also(tr1::RVA_LAVA_FX_CONTROL, reinterpret_cast<void*>(&lava_fx_hook), g_orig_lava_fx, "LavaControl");
        if (!ok3) {
            log("fireproof: hooks not all installed (lava %d, flame %d, lava drops %d); fireproof unavailable", (int)ok1,
                (int)ok2, (int)ok3);
            // Hooks already in place keep calling their originals (the mod stays off), so the game is unchanged.
            return false;
        }
    }
    fireproof_mod.on = cfg_int(L"fireproof", L"default_on", 0) != 0;
    log("fireproof: hooked LavaBurn +0x%X, flame +0x%X, lava drops +0x%X; default_on=%d", ::tr1::RVA_LAVA_BURN,
        ::tr1::RVA_FLAME_CONTROL, ::tr1::RVA_LAVA_FX_CONTROL, (int)fireproof_mod.on);
    return true;
}

}  // namespace

Mod fireproof_mod = {"fireproof", "Fireproof (no burning, lava safe)", fireproof_init, nullptr, nullptr, nullptr, false, false, BOTH_GAMES};

}  // namespace trmod
