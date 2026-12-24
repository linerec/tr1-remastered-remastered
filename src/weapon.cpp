// Fast weapon draw/holster. LaraGun advances the draw/undraw animation exactly one frame per
// call (18 frames, ~0.6s, measured), and completion events (mesh swap, sound, ready state) fire
// from the frame counter, so calling it a few extra times speeds the whole sequence up without
// skipping any of them. Only runs while gun_status is 2 (drawing) or 3 (holstering).
// Switched on and off from the weapon wheel's outer button (wheel.cpp), not from the toggle menu. On by default.
#include <cstdlib>

#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

float g_speed = 3.f;
float g_acc = 0.f;

using LaraGunFn = void(__cdecl*)();

bool drawing_or_holstering() {
    return *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_STATUS) == 2 ||
           *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_STATUS) == 3;
}

bool weapon_init() {
    if (!cfg_int(L"weapon", L"enabled", 1)) return false;
    wchar_t sp[16];
    cfg_str(L"weapon", L"speed", L"3", sp, 16);
    g_speed = static_cast<float>(_wtof(sp));
    if (g_speed < 1.f) g_speed = 1.f;
    if (g_speed > 6.f) g_speed = 6.f;
    weapon_mod.on = cfg_int(L"weapon", L"default_on", 1) != 0;
    log("weapon: speed x%.1f default_on=%d", g_speed, (int)weapon_mod.on);
    return true;
}

void weapon_post() {
    if (!weapon_mod.on) return;
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1 || !drawing_or_holstering()) {
            g_acc = 0.f;
            return;
        }
        g_acc += g_speed - 1.f;
        int n = static_cast<int>(g_acc);
        g_acc -= static_cast<float>(n);
        auto gun = reinterpret_cast<LaraGunFn>(g_base + tr1::RVA_LARA_GUN);
        for (int i = 0; i < n && i < 5; ++i) {
            if (!drawing_or_holstering()) break;  // finished mid-way: don't run the normal logic extra
            gun();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        weapon_mod.on = false;
        log("weapon: access violation while touching game memory; disabling");
    }
}

}  // namespace

// In the Game Options menu; the weapon wheel's Fast Swap button also switches it while playing.
Mod weapon_mod = {"weapon", "Fast Weapon Swap (3x draw / holster)", weapon_init, nullptr, weapon_post, nullptr, false, false, BOTH_ON_FOOT};

}  // namespace trmod
