// Dash: hold a key while running to sprint. Implemented as extra LaraControl steps (see
// lara_extra_steps), so every extra step is a full, collision-checked Lara tick and the run
// animation plays faster too. Run speed tops out at 47 units/tick; x1.6 gives ~75.
#include <cstdio>
#include <cstdlib>

#include "common.h"
#include "engine.h"
#include "dash_input.h"
#include "stride.h" // JOY stride
#include "keys.h"
#include "testctl.h"

namespace trmod {
namespace tr1 = both;
namespace {

UINT g_vk = VK_SHIFT;
float g_speed = 1.6f;
char g_label[80] = "Dash (hold Shift)";

struct DashTick {
    bool held = false, borrowed = false;
    float acc = 0.f;
};
DashTick& dash_tick() {
    static DashTick state[3];
    return state[eng::index()];
}

bool dash_init() {
    if (!cfg_int(L"dash", L"enabled", 1)) return false;
    wchar_t key[32];
    cfg_str(L"dash", L"key", L"Shift", key, 32);
    g_vk = cfg_vk(L"dash", L"key", L"Shift");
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

bool down(UINT vk) {
    if (testctl::background_window()) {
        using Key = testctl::DashKey;
        const Key key = testctl::dash_key();
        if (key == Key::Left) return vk == VK_SHIFT || vk == VK_LSHIFT;
        if (key == Key::Right) return vk == VK_SHIFT || vk == VK_RSHIFT;
        return key == Key::V && vk == 'V';
    }
    return (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
}

int ground_state() {
    uint8_t* item = tr1::lara_item();
    if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1 ||
        (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) || !tr1::on_land()) return -1;
    return *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
}

void dash_pre() {
    DashTick& tick = dash_tick();
    tick.held = tick.borrowed = false;
    if (!eng::three()) stride::link().dash = 1; // JOY stride
    if (!dash_mod.on || town_editing() || menu_is_open() || input_gate_active() ||
        (!testctl::background_window() && !game_focused()) || !down(g_vk)) return;
    __try {
        auto* flags = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        if (*flags & tr1::IN_SLOW) {
            if (!dash_input::borrow_walk(g_vk == VK_SHIFT, down(VK_LSHIFT), down(VK_RSHIFT),
                                         keys::binding_vk(keys::Walk) == VK_SHIFT, (*flags & 3u) == 1u)) return;
            const int s = ground_state();
            if (s != tr1::ST_STOP && s != tr1::ST_WALK && s != tr1::ST_RUN &&
                s != tr1::ST_TURN_LEFT && s != tr1::ST_TURN_RIGHT) return;
            *flags &= ~tr1::IN_SLOW;
            tick.borrowed = true;
        }
        tick.held = true;
        if (!eng::three()) stride::link().dash = g_speed; // JOY stride
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dash_mod.on = false;
        log("dash: access violation reading movement; disabling");
    }
}

void dash_post() {
    DashTick& tick = dash_tick();
    __try {
        if (tick.held && dash_mod.on && ground_state() == tr1::ST_RUN && (eng::three() || eng::two() || !stride::link().single)) { // JOY stride
            tick.acc += g_speed - 1.f;  // fractional factors alternate between 0 and 1 extra steps
            const int n = static_cast<int>(tick.acc);
            tick.acc -= static_cast<float>(n);
            lara_extra_steps(n);
        } else {
            tick.acc = 0.f;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dash_mod.on = false;
        log("dash: access violation while touching game memory; disabling");
    }
    // The next mod still sees the original Walk bit, even if Dash was switched off this tick.
    if (tick.borrowed) *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) |= tr1::IN_SLOW;
}

}  // namespace

Mod dash_mod = {"dash", "Dash (hold Shift)", dash_init, dash_pre, dash_post, nullptr, false, false, BOTH_ON_FOOT, true};

}  // namespace trmod
