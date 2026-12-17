// Dash: hold a key while running to sprint. Implemented as extra LaraControl steps (see
// lara_extra_steps), so every extra step is a full, collision-checked Lara tick and the run
// animation plays faster too. Run speed tops out at 47 units/tick; x1.6 gives ~75.
#include <cstdio>
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

UINT g_vk = 'V';
float g_speed = 1.6f;
float g_acc = 0.f;
char g_label[80] = "Dash (hold V)";

bool dash_init() {
    if (!cfg_int(L"dash", L"enabled", 1)) return false;
    wchar_t key[32];
    cfg_str(L"dash", L"key", L"V", key, 32);
    g_vk = cfg_vk(L"dash", L"key", L"V");
    wchar_t sp[16];
    cfg_str(L"dash", L"speed", L"1.6", sp, 16);
    g_speed = static_cast<float>(_wtof(sp));
    if (g_speed < 1.f) g_speed = 1.f;
    if (g_speed > 3.f) g_speed = 3.f;
    dash_mod.on = cfg_int(L"dash", L"default_on", 1) != 0;
    sprintf_s(g_label, "Dash (hold %ls)", key);
    dash_mod.label = g_label;
    log("dash: key vk=0x%02X speed x%.2f default_on=%d", g_vk, g_speed, (int)dash_mod.on);
    return true;
}

// True when Lara is running on the ground above water and alive.
bool running_on_ground() {
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) return false;
        if (*reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) return false;
        if (*reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE) != tr1::ST_RUN) return false;
        if (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) return false;
        return *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dash_mod.on = false;
        log("dash: access violation while touching game memory; disabling");
        return false;
    }
}

void dash_post() {
    if (!dash_mod.on || town_editing() || menu_is_open()) { g_acc = 0.f; return; }
    const bool held = (GetAsyncKeyState(static_cast<int>(g_vk)) & 0x8000) != 0 && game_focused();
    if (!held || !running_on_ground()) { g_acc = 0.f; return; }
    g_acc += g_speed - 1.f;  // fractional factors alternate between 0 and 1 extra steps
    const int n = static_cast<int>(g_acc);
    g_acc -= static_cast<float>(n);
    lara_extra_steps(n);
}

}  // namespace

Mod dash_mod = {"dash", "Dash (hold V)", dash_init, nullptr, dash_post, nullptr, false, false};

}  // namespace trmod
