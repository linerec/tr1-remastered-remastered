// Double Jump: press jump again while airborne (once per jump) to get a second launch.
// Infinite Jump: press jump in the air as often as you like; each press launches her again, toward the direction you
// hold (camera-relative with Modern Controls; with nothing held she keeps flying the way she was going).
// Jump input is read from the game's own input of the tick before any mod changed it (bit 0x10), so it follows
// whatever key the player bound. A launch sets fall_speed to the measured jump velocity (-104 x power).
// From a falling pose (FAST_FALL / FALL_BACK), and whenever a direction is given from a back/side/up jump, the
// forward-fall animation is started with the same anim/frame the engine uses when Lara drops out of water, so the
// pose matches the motion and the engine moves her along her yaw (lara_col_forwardjump: move_angle = yaw).
// When infinite jump is on it replaces the double jump.
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

constexpr int kMinAirTicks = 3;  // ignore the key press that started the first jump
float g_power = 1.0f;
bool g_used = false;
bool g_prev_jump = false;
int g_air_ticks = 0;

float g_inf_power = 1.0f;
int g_inf_speed = 40;      // horizontal speed of a directional air jump (a running jump is about 47)
int g_inf_cooldown = 4;    // ticks between two air jumps
int g_inf_logged = 0;

bool jump_state(int16_t s) {
    return s == tr1::ST_FORWARD_JUMP || s == tr1::ST_FAST_FALL || s == tr1::ST_REACH || s == tr1::ST_BACK_JUMP ||
           s == tr1::ST_RIGHT_JUMP || s == tr1::ST_LEFT_JUMP || s == tr1::ST_UP_JUMP || s == tr1::ST_FALL_BACK;
}

float read_power(const wchar_t* section) {
    wchar_t p[16];
    cfg_str(section, L"power", L"1.0", p, 16);
    float v = static_cast<float>(_wtof(p));
    if (v < 0.3f) v = 0.3f;
    if (v > 2.f) v = 2.f;
    return v;
}

bool jump_init() {
    if (!cfg_int(L"jump", L"enabled", 1)) return false;
    g_power = read_power(L"jump");
    jump_mod.on = cfg_int(L"jump", L"default_on", 0) != 0;
    log("jump: power x%.2f default_on=%d", g_power, (int)jump_mod.on);
    return true;
}

bool infjump_init() {
    if (!cfg_int(L"infjump", L"enabled", 1)) return false;
    g_inf_power = read_power(L"infjump");
    g_inf_speed = cfg_int(L"infjump", L"air_speed", 40);
    g_inf_cooldown = cfg_int(L"infjump", L"cooldown", 4);
    if (g_inf_speed < 0) g_inf_speed = 0;
    if (g_inf_speed > 120) g_inf_speed = 120;
    if (g_inf_cooldown < 1) g_inf_cooldown = 1;
    infjump_mod.on = cfg_int(L"infjump", L"default_on", 0) != 0;
    log("infjump: power x%.2f air_speed %d cooldown %d default_on=%d", g_inf_power, g_inf_speed, g_inf_cooldown,
        (int)infjump_mod.on);
    return true;
}

// Restart the forward-fall animation (state FORWARD_JUMP), as the engine does when she drops out of water.
void forward_fall_pose(uint8_t* item) {
    uint8_t* anims = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR);
    if (!anims) return;
    const int16_t first = *reinterpret_cast<int16_t*>(anims + tr1::ANIM_FALL_FORWARD * tr1::ANIM_STRIDE + tr1::ANIM_FIRST_FRAME);
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_FRAME) = first;
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_ANIM) = tr1::ANIM_FALL_FORWARD;
    *reinterpret_cast<int32_t*>(item + tr1::ITEM_STATE) = (tr1::ST_FORWARD_JUMP << 16) | tr1::ST_FORWARD_JUMP;
}

void jump_pre() {
    __try {
        uint8_t* item = tr1::lara_item();
        const bool pressed = (raw_input_flags() & tr1::IN_JUMP) != 0;
        const bool edge = pressed && !g_prev_jump;
        g_prev_jump = pressed;

        if (!item || !(jump_mod.on || infjump_mod.on)) { g_used = false; g_air_ticks = 0; return; }
        const bool airborne = (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0;
        const int16_t ws = *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS);
        if (!airborne || ws != 0 || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) {
            g_used = false;  // landed / in water / dead: next jump is fresh
            g_air_ticks = 0;
            return;
        }
        ++g_air_ticks;
        const bool infinite = infjump_mod.on;
        if (!edge || g_air_ticks < (infinite ? g_inf_cooldown : kMinAirTicks)) return;
        if (!infinite && g_used) return;

        const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
        if (!jump_state(state)) return;  // e.g. swan dive, hanging

        g_used = true;
        g_air_ticks = 0;
        *reinterpret_cast<int16_t*>(item + tr1::ITEM_FALL_SPEED) =
            static_cast<int16_t>(-104.f * (infinite ? g_inf_power : g_power));
        int16_t dir = 0;
        const bool push = infinite && push_direction(raw_input_flags(), raw_input_axis(0), raw_input_axis(1), &dir);
        const bool forward_state = state == tr1::ST_FORWARD_JUMP || state == tr1::ST_REACH;
        if ((push && !forward_state) || state == tr1::ST_FAST_FALL || state == tr1::ST_FALL_BACK) forward_fall_pose(item);
        if (push) {
            auto* speed = reinterpret_cast<int16_t*>(item + tr1::ITEM_SPEED);
            if (*speed < g_inf_speed) *speed = static_cast<int16_t>(g_inf_speed);
            if (!facing_air_redirect(dir)) *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y) = dir;
        }
        if (!infinite) log("double jump from state %d", static_cast<int>(state));
        else if (g_inf_logged++ < 100) log("air jump from state %d%s", static_cast<int>(state), push ? " with a direction" : "");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        jump_mod.on = false;
        infjump_mod.on = false;
        log("jump: access violation while touching game memory; disabling");
    }
}

}  // namespace

Mod jump_mod = {"jump", "Double Jump", jump_init, jump_pre, nullptr, nullptr, false, false};
// Shares jump_pre (registered on jump_mod); this entry is the menu switch and the settings.
Mod infjump_mod = {"infjump", "Infinite Jump (any direction)", infjump_init, nullptr, nullptr, nullptr, false, false};

}  // namespace trmod
