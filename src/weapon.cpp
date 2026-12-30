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

// The first game's LaraGun has no step for a shotgun that is told to go back while it is still coming out (left arm's frame
// 13..46, status 3): the frame stands still for ever, the arms stay up and no other gun can be drawn. Whoever asks for empty
// hands at that moment (an arrest, a film, a car) gets them: before the gun is in her hand the way back is over at once,
// after it the whole way back is played.
void shotgun_goes_back() {
    if (eng::two() || eng::three()) return;
    uint8_t* const info = tr1::lara_info();
    if (!info || *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS) != 3 ||
        *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) != 4) return;
    int16_t& left = *reinterpret_cast<int16_t*>(info + 0x118);
    int16_t& right = *reinterpret_cast<int16_t*>(info + 0x130);
    if (left < 13 || left > 46) return;
    log("weapon: the shotgun was stopped half drawn (frame %d): put back", left);
    left = right = left < 23 ? 0x66 : 0x50;
}

// Whoever had no gun at all (Lara's Home) and is given some has none chosen: the key that draws one did nothing until the wheel had been opened.
// With pistols on her it means them.
void draw_means_pistols() {
    uint8_t *const info = tr1::lara_info(), *const lara = tr1::lara_item();
    if (!info || !lara || *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) < 1) return;
    int16_t& asked = *reinterpret_cast<int16_t*>(info + tr1::INFO_REQUEST_GUN);
    if (asked || *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE) || *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS)) return;
    if (reinterpret_cast<int(__cdecl*)(int)>(g_base + tr1::RVA_INV_REQUEST)(tr1::O_PISTOLS) < 1) return;
    asked = 1;
    log("weapon: she has pistols and none was chosen: drawn");
}

// With the classic controls the exe changes her hands in every tick the key is down. She draws within four ticks here, so a key
// held a fifth of a second put the gun straight back: there one press changes them once. With the modern controls holding the
// key is what keeps the guns out, so it must reach the exe untouched.
bool g_down = false, g_spent = false;

void weapon_pre() {
    __try {
        uint32_t& keys = *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        const bool before = g_down;
        g_down = (keys & 0x20) != 0;
        if (!g_down) g_spent = false;
        else if (g_spent && !eng::draw_key_is_held()) keys &= ~0x20u;
        else if (!before) draw_means_pistols();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_down = g_spent = false;
    }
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
    __try {
        shotgun_goes_back();
        if (g_down && drawing_or_holstering()) g_spent = true;
        if (!weapon_mod.on) return;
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
Mod weapon_mod = {"weapon", "Fast Weapon Swap (3x draw / holster)", weapon_init, weapon_pre, weapon_post, nullptr, false, false, BOTH_ON_FOOT, true};

}  // namespace trmod
