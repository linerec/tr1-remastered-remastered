// Auto Grab: ledge grabs, climb-ups and wall climbs without holding the grab key, so jumping and running keep flowing.
//
// What the engine does (REA/Ghidra on tomb1_orig.dll; see game_tr1.h): the "action" input (modern controls: bit
// 0x2000000, classic: 0x40) is read by only a handful of Lara routines:
//   * lara_as_forwardjump: with the hands empty it switches the jump to REACH (arms up). In REACH the engine then
//     catches a ledge by itself; with Modern Controls it keeps the grab alive after the first press (flag 0x4000).
//   * lara_col_upjump: an up-jump catches a ledge above her only while the key is held.
//   * lara_col_hang: hanging + FORWARD + room above the ledge = climb up (goal HANG_UP). With Modern Controls
//     lara_as_hang first turns the direction keys around by the camera angle (see hang_forward_bit).
//   * LaraTestClimb (called from lara_col_run and lara_col_walk): running or walking into a wall 2-3 clicks high,
//     squared up to it within +-30 degrees, starts the climb-up - but only while the action key is held.
//   * LaraGun: with weapons out the same key fires, so nothing is touched while she holds weapons.
// So the whole mod is: switch the action (and forward) input on at the right moments, in LaraControl's pre():
//   air:    a forward jump or an up-jump with empty hands, and only when there is a ledge ahead that her hands can
//           still reach in this jump (probed with the engine's own GetFloor/GetHeight); once she is reaching (REACH)
//           the key stays on. Without a ledge ahead she jumps normally, so no arms-up pose for nothing.
//   climb:  when such a grab ends in a hang, forward is pressed for her for a moment, so she pulls herself straight up
//           if the engine's own check finds room above the ledge (holding back keeps her hanging); the climb-up
//           animation can run a little faster.
//   mantle: she is running or walking forward on the ground, hands empty (never when standing still, where the same
//           key would start pushing blocks or flipping switches).
// Items, switches and blocks need her to stand still, so they are not affected.
#include <cmath>
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {

// Floor height (engine Y: smaller = higher; tr1::NO_HEIGHT for a wall) at a world point, looked up from `room`.
// nullptr = the engine's GetFloor/GetHeight. The offline test puts a fake level here.
int (*g_grab_floor_height)(int x, int y, int z, int16_t room) = nullptr;

namespace {

int g_air = 1;              // 0 = off, 1 = only with a reachable ledge ahead, 2 = every forward jump (arms always up)
bool g_mantle = true;
bool g_climb = true;
double g_climb_speed = 1.5;
bool g_log = false;
bool g_prev = false;
int g_logged = 0;

constexpr int kHandReach = 870;   // her hands above her feet when reaching up (the engine's up-jump collision height)
constexpr int kGravity = 6;       // fall speed gained per tick
constexpr int kMinStep = 128;     // a ledge must be at least half a click above her feet to be worth reaching for
constexpr int kMargin = 128;
constexpr int kClimbTicks = 30;   // how long forward is held for her after an automatic grab (1 s at 30 ticks/s)

bool g_injected_air = false;  // pre() switched the key on for a jump this tick
int g_climb_left = 0;         // ticks of automatic "forward" left while she hangs
bool g_climbing = false;      // the current hang / climb-up came from an automatic grab
double g_acc = 0.0;

bool modern_controls() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    return iface && (iface[tr1::IFACE_FLAGS] & 2) != 0 && *reinterpret_cast<int32_t*>(iface + tr1::IFACE_SCHEME) != 3;
}

// The action bit exactly as the engine picks it (see LaraTestClimb): modern controls use 0x2000000, classic 0x40
// (0x2000000 again for control scheme 6).
uint32_t action_bit() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (!iface) return 0;
    if (modern_controls()) return tr1::IN_ACTION_MODERN;
    return *reinterpret_cast<int32_t*>(iface + tr1::IFACE_PAD_SCHEME) == 6 ? tr1::IN_ACTION_MODERN : tr1::IN_ACTION_CLASSIC;
}

// The direction key that lara_as_hang turns into FORWARD. With Modern Controls it rotates the keys by
// d = rot_y - camera yaw: |d| <= 45 deg unchanged; d in (45,135] RIGHT->FORWARD; (135,225] BACK->FORWARD;
// (225,315) LEFT->FORWARD.
uint32_t hang_forward_bit(int16_t rot_y) {
    if (!modern_controls()) return 0x1;
    const uint16_t d = static_cast<uint16_t>(rot_y - *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW));
    if (static_cast<uint16_t>(d + 0xDFFF) >= 0xBFFF) return 0x1;
    if (d < 0x6001) return 0x8;
    if (d < 0xA001) return 0x2;
    return 0x4;
}

int engine_floor_height(int x, int y, int z, int16_t room) {
    using GetFloorFn = void* (*)(int, int, int, uint16_t*);
    using GetHeightFn = int (*)(void*, int, int, int);
    auto* height_type = reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    auto* trigger_index = reinterpret_cast<void**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t saved_type = *height_type;           // GetHeight leaves these for the collision code: put them back
    void* const saved_trigger = *trigger_index;
    uint16_t r = static_cast<uint16_t>(room);
    void* sector = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, &r);
    const int h = sector ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT)(sector, x, y, z) : tr1::NO_HEIGHT;
    *height_type = saved_type;
    *trigger_index = saved_trigger;
    return h;
}

int floor_height(int x, int y, int z, int16_t room) {
    return g_grab_floor_height ? g_grab_floor_height(x, y, z, room) : engine_floor_height(x, y, z, room);
}

// Is there a ledge along `dir` (up to max_dist units ahead) that her hands can still reach in this jump, but that she
// would not simply land on? Heights are relative to her feet (negative = above).
bool ledge_ahead(const uint8_t* item, int16_t dir, int max_dist, bool can_land) {
    const int x = *reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_X);
    const int y = *reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_Y);
    const int z = *reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_Z);
    const int16_t room = *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ROOM);
    const int v = *reinterpret_cast<const int16_t*>(item + tr1::ITEM_FALL_SPEED);
    const int rise = v < 0 ? v * v / (2 * kGravity) : 0;            // how much higher her feet still go
    const int highest = -(kHandReach + rise + kMargin);              // the hands reach this high at the top of the jump
    const int lowest = -(can_land && rise - kMargin > kMinStep ? rise - kMargin : kMinStep);   // below this she lands on it
    const double a = dir * (2.0 * 3.14159265358979323846 / 65536.0);
    const double sx = std::sin(a), cz = std::cos(a);
    for (int d = 64; d <= max_dist; d += 96) {
        const int px = x + static_cast<int>(std::lround(sx * d));
        const int pz = z + static_cast<int>(std::lround(cz * d));
        const int h = floor_height(px, y - kHandReach, pz, room);
        if (h == tr1::NO_HEIGHT) continue;
        const int rel = h - y;
        if (rel >= highest && rel <= lowest) return true;
    }
    return false;
}

double read_double(const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(L"grab", key, def, buf, 24);
    double v = _wtof(buf);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

bool grab_init() {
    if (!cfg_int(L"grab", L"enabled", 1)) return false;
    g_air = cfg_int(L"grab", L"air", 1);
    if (g_air < 0 || g_air > 2) g_air = 1;
    g_mantle = cfg_int(L"grab", L"mantle", 1) != 0;
    g_climb = cfg_int(L"grab", L"climb", 1) != 0;
    g_climb_speed = read_double(L"climb_speed", L"1.5", 1.0, 2.0);
    g_log = cfg_int(L"grab", L"log", 0) != 0;
    grab_mod.on = cfg_int(L"grab", L"default_on", 1) != 0;
    g_injected_air = false;
    g_climb_left = 0;
    g_climbing = false;
    log("grab: air=%d mantle=%d climb=%d climb_speed=%.2f log=%d default_on=%d", g_air, (int)g_mantle, (int)g_climb,
        g_climb_speed, (int)g_log, (int)grab_mod.on);
    return true;
}

void note(bool injecting, int16_t state, const char* why) {
    if (!g_log || injecting == g_prev) return;
    g_prev = injecting;
    if (g_logged++ < 300) log("grab: %s (%s, state %d)", injecting ? "action on" : "action off", why, (int)state);
}

void grab_pre() {
    g_injected_air = false;
    __try {
        if (!grab_mod.on) return;
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) return;
        if (*reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS) != 0) return;
        auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        const auto* ax = reinterpret_cast<const int16_t*>(g_base + tr1::RVA_INPUT_AXES);
        const uint32_t raw = *in;
        const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
        const bool airborne = (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0;
        const uint32_t bit = action_bit();
        if (bit == 0) return;

        // Hanging (gun_status is 1 = hands busy there, so this comes before the weapons check).
        if (state == tr1::ST_HANG) {
            // Just caught a ledge by itself: press forward (as lara_as_hang will read it) so she climbs straight up.
            if (g_climb_left > 0) {
                --g_climb_left;
                if ((raw & 0x2) != 0) { g_climb_left = 0; g_climbing = false; note(false, state, "back held: stay hanging"); return; }
                *in = (raw & ~0xC0Fu) | hang_forward_bit(*reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y)) | bit;
                note(true, state, "climb up");
            }
            return;
        }
        // Otherwise the hands must be empty: with weapons out this key is "fire".
        if (*reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_STATUS) != 0) { note(false, state, "hands busy / weapons"); return; }

        const char* why = nullptr;
        if (g_air && state == tr1::ST_REACH) {
            why = "reaching";
        } else if (g_air && state == tr1::ST_FORWARD_JUMP) {
            const int speed = std::abs(static_cast<int>(*reinterpret_cast<int16_t*>(item + tr1::ITEM_SPEED)));
            int reach = 100 + speed * 10;                                  // about a third of a second ahead
            if (reach < 320) reach = 320;
            if (reach > 1024) reach = 1024;
            const int16_t dir = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_ANGLE);
            if (g_air == 2 || ledge_ahead(item, dir, reach, true)) why = "jump, ledge ahead";
        } else if (g_air && state == tr1::ST_UP_JUMP) {
            if (ledge_ahead(item, *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y), 384, false)) why = "up-jump, ledge ahead";
        } else if (g_mantle && !airborne && (state == tr1::ST_RUN || state == tr1::ST_WALK)) {
            const bool back = (raw & 0x2) != 0;
            const bool forward = (raw & 0x1) != 0 || ax[1] > 0;      // W, or an analog stick pushed forward
            if (forward && !back) why = "run/walk";
        }
        if (!why) { note(false, state, "-"); return; }
        *in = raw | bit;
        g_injected_air = state != tr1::ST_RUN && state != tr1::ST_WALK;
        note(true, state, why);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        grab_mod.on = false;
        g_injected_air = false;
        log("grab: access violation while touching game memory; disabling");
    }
}

void grab_post() {
    int extra = 0;
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) { g_climb_left = 0; g_climbing = false; return; }
        const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
        if (state == tr1::ST_HANG) {
            if (g_injected_air && g_climb && grab_mod.on) {                // the automatic grab caught a ledge this tick
                g_climb_left = kClimbTicks;
                g_climbing = true;
                if (g_log && g_logged++ < 300) log("grab: caught a ledge; climbing up");
            }
        } else if (state == tr1::ST_HANG_UP) {
            if (g_climbing && g_climb_speed > 1.0) {
                g_acc += g_climb_speed - 1.0;
                extra = static_cast<int>(g_acc);
                g_acc -= extra;
            }
        } else {
            g_climb_left = 0;
            g_climbing = false;
            g_acc = 0.0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        grab_mod.on = false;
        log("grab: access violation while touching game memory; disabling");
        return;
    }
    g_injected_air = false;
    lara_extra_steps(extra);
}

}  // namespace

Mod grab_mod = {"grab", "Auto Grab (ledges, climb-ups)", grab_init, grab_pre, grab_post, nullptr, false, false};

}  // namespace trmod
