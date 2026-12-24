// Fly Mode: swim anywhere, including dry rooms.
//
// How it works (see game_tr1.h): LaraControl keeps Lara in the swim state only while
// the room she is in has the "underwater" flag (room.flags bit 0); otherwise the
// underwater branch drops her back to the ground. While Fly Mode is on we set that
// flag on her current room for the duration of the original LaraControl call only,
// then restore it, so rendering/AI/sound outside LaraControl still see the real room.
// Oxygen is topped up so she never drowns. Turning it off simply stops flagging the
// room, and the engine's own logic makes her fall to the floor.
#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

uint16_t* g_flag_ptr = nullptr;  // room flags we modified this tick
uint16_t g_flag_saved = 0;

// All raw game-memory access lives here so an access violation (e.g. unexpected
// build) disables the mod instead of crashing the game.
bool apply_flag() {
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) return true;  // between levels: nothing to do
        if (*reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) {
            fly_mod.on = false;  // dead: engine must run normally
            log("fly OFF (lara died)");
            return true;
        }
        uint8_t* rooms = tr1::rooms();
        int room = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROOM);
        if (!rooms || room < 0 || room >= tr1::MAX_ROOMS_SANITY) return true;

        auto* flags = reinterpret_cast<uint16_t*>(rooms + (size_t)room * tr1::ROOM_SIZE + tr1::ROOM_FLAGS);
        g_flag_ptr = flags;
        g_flag_saved = *flags;
        *flags = static_cast<uint16_t>(*flags | 1);

        auto* air = reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_AIR);
        if (*air < 0x708) *air = 0x708;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_flag_ptr = nullptr;
        return false;
    }
}

bool restore_flag() {
    if (!g_flag_ptr) return true;
    __try {
        *g_flag_ptr = g_flag_saved;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_flag_ptr = nullptr;
        return false;
    }
    g_flag_ptr = nullptr;
    return true;
}

bool fly_init() {
    if (!cfg_int(L"fly", L"enabled", 1)) return false;
    fly_mod.on = cfg_int(L"fly", L"default_on", 0) != 0;
    return true;
}

void fly_pre() {
    if (!fly_mod.on) return;
    if (!apply_flag()) {
        log("fly: access violation while touching game memory; disabling");
        fly_mod.on = false;
    }
}

void fly_post() {
    // Always restore, even if the mod was switched off mid-tick from the menu thread.
    if (!restore_flag()) log("fly: failed to restore room flag");
}

}  // namespace

Mod fly_mod = {"fly", "Fly Mode (swim anywhere)", fly_init, fly_pre, fly_post, nullptr, false, false, BOTH_ON_FOOT};

}  // namespace trmod
