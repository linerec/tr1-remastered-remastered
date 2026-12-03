// God Mode: keep Lara's hit points full. Applied before and after LaraControl so damage taken inside the tick is
// healed before anything else (HUD, camera, AI) looks at it.
// Instant kills too ([god] revive=1): crushing blocks, boulders, spikes, a fatal fall and the like set her hit points
// to -1 (or 0) and start a death animation, either in the trap's own control (before LaraControl: caught by pre)
// or in her collision / landing code (inside LaraControl: caught by post). In that same tick she gets her hit points
// back and is put back on her feet (standing animation on the ground, falling pose in the air), so the death
// sequence never starts. A trap that keeps touching her may "kill" her again each tick; she is revived each time and
// can walk out. A Lara who was already dead before (God Mode switched on afterwards) is left alone.
#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

bool g_revive = true;
bool g_alive = false;             // she was alive at the last check
uint8_t* g_last_item = nullptr;
int g_logged = 0;
ULONGLONG g_last_log = 0;

void set_anim(uint8_t* item, int16_t anim, int16_t state) {
    uint8_t* anims = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR);
    if (!anims) return;
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_ANIM) = anim;
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_FRAME) =
        *reinterpret_cast<int16_t*>(anims + anim * tr1::ANIM_STRIDE + tr1::ANIM_FIRST_FRAME);
    *reinterpret_cast<int32_t*>(item + tr1::ITEM_STATE) = (static_cast<int32_t>(state) << 16) | static_cast<uint16_t>(state);
}

void revive(uint8_t* item) {
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) = tr1::LARA_MAX_HITPOINTS;
    uint8_t* info = tr1::lara_info();
    const int16_t water = *reinterpret_cast<int16_t*>(info + tr1::INFO_WATER_STATUS);
    const int16_t anim = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ANIM);
    if (water == 0) {   // on land: back on her feet (or falling, in the air); in water the swim code copes
        if (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) {
            set_anim(item, tr1::ANIM_FALL_FORWARD, tr1::ST_FORWARD_JUMP);
        } else {
            set_anim(item, tr1::ANIM_STOP, tr1::ST_STOP);
            *reinterpret_cast<int16_t*>(item + tr1::ITEM_SPEED) = 0;
            *reinterpret_cast<int16_t*>(item + tr1::ITEM_FALL_SPEED) = 0;
        }
    }
    auto* gun_status = reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS);
    if (*gun_status == 1) *gun_status = 0;   // a death animation leaves her hands "busy"
    const ULONGLONG now = GetTickCount64();
    if (g_logged < 40 && now - g_last_log > 1000) {   // a trap that keeps hitting her would flood the log
        ++g_logged;
        g_last_log = now;
        log("god: an instant kill (death animation %d) was undone; she is back on her feet", anim);
    }
}

void god_tick() {
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) { g_alive = false; g_last_item = nullptr; return; }
        auto* hp = reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS);
        if (item != g_last_item) { g_last_item = item; g_alive = *hp > 0; }   // new level
        if (!god_mod.on) { g_alive = *hp > 0; return; }
        if (*hp <= 0) {
            if (!g_alive || !g_revive) return;   // dead before God Mode came on: leave the game over alone
            revive(item);
        } else if (*hp < tr1::LARA_MAX_HITPOINTS) {
            *hp = tr1::LARA_MAX_HITPOINTS;
        }
        g_alive = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        god_mod.on = false;
        log("god: access violation while touching game memory; disabling");
    }
}

bool god_init() {
    if (!cfg_int(L"god", L"enabled", 1)) return false;
    g_revive = cfg_int(L"god", L"revive", 1) != 0;
    god_mod.on = cfg_int(L"god", L"default_on", 0) != 0;
    log("god: revive from instant kills=%d default_on=%d", (int)g_revive, (int)god_mod.on);
    return true;
}

}  // namespace

Mod god_mod = {"god", "God Mode (infinite health, cannot be crushed)", god_init, god_tick, god_tick, nullptr, false,
               false};

}  // namespace trmod
