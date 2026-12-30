// Face Forward ("modern strafe-run"): keep Lara's body, aim and camera pointing straight ahead while she
// runs or jumps diagonally with W+A / W+D.
//
// What the engine does (REA/Ghidra on tomb1_orig.dll; see game_tr1.h):
//   * With Modern Controls LaraControl turns every move input into FORWARD plus an analog heading, and
//     lara_as_run / lara_as_forwardjump swing Lara's yaw toward (camera yaw + angle of the pushed direction).
//     So W+A makes her turn left, and her aim, auto-target direction and the chase camera drift with her.
//   * Moving is a separate thing from facing: every lara_col_* routine sets move_angle = rot_y + a per-state
//     offset (0 run/walk/jump, +-0x4000 side-step, 0x8000 back) and AnimateLara moves her along move_angle;
//     collision, wall grabs and landings use the same angle. In the air the horizontal speed keeps going along it.
//
// So we wrap LaraControl with a yaw swap:
//   pre():  give the engine a classic "forward only" input (no analog heading, no left/right bits, so it does not
//           turn her) and set her yaw to the direction she should MOVE in. She runs, jumps, collides and grabs
//           exactly as if she were facing that way.
//   post(): put her yaw back to where she should LOOK: eased toward the camera yaw, so body, aim and the chase
//           camera stay straight ahead.
// On the ground the move direction is camera yaw + the pushed angle (W+A = 45 degrees left). In the air it is the
// direction she took off in, steered toward the pushed direction by at most air_turn degrees per tick (the stock
// engine steers about as slowly). Pure A / D (90 degrees) and anything backwards keep the stock behaviour on the
// ground unless max_angle allows them.
// post() must run after the extra steps of dash/weapon, so this mod is listed before them in proxy.cpp.
//
// Split body ([facing] split=1): with the facing kept straight ahead she would run diagonally with her hips and legs
// pointing forward too, which looks like sliding. So only for drawing, DrawLara is wrapped: the item yaw is turned to
// where she is really going (eased, at most split_max), and the torso yaw - plus the arm yaws of the pistol-type guns,
// whose arms are built from the item matrix - is turned back by the same amount. Hips and legs follow the run, the
// upper body, head, arms and aim stay where they were. Everything is put back right after the draw, so the game logic
// (collision, aim, camera) never sees it.
//
// Aim mode ([aimmode], see aim_mode_now): Modern Camera on and weapons out. She always faces the camera yaw and moves
// camera-relative with the engine's own directional animations instead of turning around: forward = run/walk,
// sideways = STEP_LEFT/RIGHT, backwards = BACK (walk backwards), diagonals = the nearest of those with the yaw swap
// (the hips show the twist). Jump + direction = the forward/side/back jumps. For the tick RVA_MOVE_REF_YAW is set to
// the yaw the engine runs with, so the armed modern code (0x77E10 turn-to-camera, 0x77FF0 jump choice) does not
// fight the swap; it is put back in post(). Side steps and walking backwards get extra steps (strafe_speed).
// "Camera yaw" in aim mode is the yaw of the drawn view (RVA_MOVE_REF_YAW + aim_view_offset(), the turn the Modern
// Camera's shoulder shift adds), so she faces, aims and moves toward the screen centre where the crosshair is.
//
// Armed back ([facing] armed_back, see armed_back()): weapons out but no aim mode (Modern Camera off). A backward push
// walks her backwards with her facing kept, instead of the armed modern code turning her round.
//
// Turns the engine makes in the air (see engine_turn()): the Modern Controls turn-round ledge grab (run off an edge
// holding action: she spins round with an animation effect and grabs the edge behind her) and the mid-air rolls turn
// her yaw by 180 degrees themselves. The air rules above would put her yaw back to the take-off direction every tick,
// so the grab test kept looking away from the ledge and she never caught it. From such a turn until she lands or hangs
// this mod leaves her completely to the engine.
#include <cmath>
#include <cstdlib>

#include "lamp.h"
#include "common.h"
#include "engine.h"
#include "home_draw.h"
#include "gaze_pose.h"
#include "posture_play.h"
#include "stride.h" // JOY stride
#include "lara_moves.h"
#include "grace.h"
#include "lever_hand.h"
#include "spar_pose.h"
#include "city_bus.h"
namespace trmod { namespace city { bool rooms_hides_her(); } }      // city_rooms.h
namespace trmod { namespace filmplay { bool without_her(); bool live(); } }      // film_play.h

namespace trmod {
namespace tr1 = both;
namespace {

int g_max_angle = 10923;  // largest accepted deviation from straight ahead, in 1/65536 turns (60 degrees)
int g_turn = 2184;        // how fast the facing swings toward the camera yaw per tick (12 degrees)
int g_air_turn = 546;     // how fast the movement direction may change in the air per tick (3 degrees)
bool g_log = false;
bool g_armed_only = false;  // [facing] when=armed: only while she holds weapons

bool g_swapped = false;     // set by pre() when the yaw was swapped this tick
bool g_ground_tick = false; // the swap was a ground one
bool g_air_valid = false;   // g_air_dir holds the direction of the jump in progress
int16_t g_air_dir = 0;
int16_t g_face = 0;         // yaw to restore in post()
int16_t g_move = 0;         // yaw the engine ran with
bool g_last_valid = false;  // g_last_move is the direction of the ground tick just before (a jump may start from it)
int16_t g_last_move = 0;

// split body
using DrawLaraFn = void(__fastcall*)(uint8_t* item);
eng::Orig<DrawLaraFn> g_orig_draw;
bool g_split = true;        // [facing] split
int g_split_turn = 2731;    // how fast the hips swing to the run direction per tick (15 degrees)
int g_split_max = 10923;    // largest twist between hips and upper body (60 degrees)
bool g_hips_valid = false;
int16_t g_hips = 0;         // yaw the hips and legs are drawn with
uint8_t* g_hips_item = nullptr;
DWORD g_control_thread = 0; // thread that runs LaraControl (the draw must be on the same one)
bool g_thread_warned = false;

// aim mode
bool g_aim_cfg = true;        // [aimmode] enabled
int g_aim_turn = 8192;        // how fast she turns to the camera yaw in aim mode, per tick (45 degrees)
double g_strafe_speed = 1.5;  // side steps / walking backwards speed (extra Lara steps)
double g_strafe_acc = 0.0;
bool g_aim_tick = false;      // this tick ran with the aim-mode swap
bool g_ref_swapped = false;   // RVA_MOVE_REF_YAW holds the engine yaw until post()
int16_t g_ref_saved = 0;
bool g_prev_eng_valid = false;
int16_t g_prev_eng = 0;       // engine yaw of the previous aim tick (a motion that is running out keeps it)

bool g_armed_back = true;     // [facing] armed_back: weapons out without the aim mode, back walks backwards

bool g_engine_air = false;    // the engine turned her in the air itself: the rest of that fall is its own (engine_turn)

bool g_prev_locked = false;
int g_logged = 0;

bool ground_state(int16_t s) {
    return s == tr1::ST_WALK || s == tr1::ST_RUN || s == tr1::ST_STOP || s == tr1::ST_COMPRESS;
}
// Jumps and falls that keep their horizontal speed along move_angle. Back/side jumps and swan dives are left alone.
bool air_state(int16_t s) {
    return s == tr1::ST_FORWARD_JUMP || s == tr1::ST_FAST_FALL || s == tr1::ST_REACH;
}

// Aim mode: the states it drives on the ground, and the jumps it carries through the air besides air_state().
bool aim_ground_state(int16_t s) {
    return ground_state(s) || s == tr1::ST_BACK || s == tr1::ST_FAST_BACK || s == tr1::ST_STEP_LEFT ||
           s == tr1::ST_STEP_RIGHT || s == tr1::ST_TURN_LEFT || s == tr1::ST_TURN_RIGHT;
}
bool aim_jump_state(int16_t s) { return s == tr1::ST_BACK_JUMP || s == tr1::ST_LEFT_JUMP || s == tr1::ST_RIGHT_JUMP; }

// The Modern Controls turn-round ledge grab is under way (game_tr1.h): from its first tick to the spin.
bool stock_turn_grab(const uint8_t* item) {
    return *reinterpret_cast<const int16_t*>(item + tr1::ITEM_STATE) == tr1::ST_REACH &&
           (*reinterpret_cast<const int16_t*>(item + tr1::ITEM_ANIM) == tr1::ANIM_TURN_GRAB ||
            *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ANIM) == tr1::ANIM_TURN_GRAB_SPIN);
}

bool is_airborne(const uint8_t* item) {
    return (*reinterpret_cast<const uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0;
}

// After a tick that ran with the yaw swap: did the engine turn her in the air on its own? The turn-round grab has
// started, or an animation effect spun her (drift: her yaw is more than 22.5 degrees off the yaw it ran with) while she
// is still in the air. Then the rest of the fall is left to the engine (g_engine_air, see facing_pre).
bool engine_turn(const uint8_t* item, int drift) {
    return stock_turn_grab(item) || (drift > 0x1000 && is_airborne(item));
}

enum Act { ACT_NONE, ACT_FWD, ACT_LEFT, ACT_RIGHT, ACT_BACK };
// move_angle = yaw + this, for the animation that moves her that way (lara_col_*: run 0, step -+0x4000, back 0x8000)
int act_offset(Act a) { return a == ACT_LEFT ? -0x4000 : a == ACT_RIGHT ? 0x4000 : a == ACT_BACK ? 0x8000 : 0; }
Act state_act(int16_t s) {
    if (s == tr1::ST_RUN || s == tr1::ST_WALK) return ACT_FWD;
    if (s == tr1::ST_STEP_LEFT) return ACT_LEFT;
    if (s == tr1::ST_STEP_RIGHT) return ACT_RIGHT;
    if (s == tr1::ST_BACK || s == tr1::ST_FAST_BACK) return ACT_BACK;
    return ACT_NONE;
}
// Which animation to use for a push `theta` degrees off the camera direction (+ = right): forward within 67.5,
// sideways up to 112.5, backwards beyond.
Act sector(int theta) {
    const int a = std::abs(theta);
    if (a < 0x3000) return ACT_FWD;
    if (a <= 0x5000) return theta < 0 ? ACT_LEFT : ACT_RIGHT;
    return ACT_BACK;
}
uint32_t jump_bit(Act a) { return a == ACT_FWD ? 0x1u : a == ACT_LEFT ? 0x4u : a == ACT_RIGHT ? 0x8u : a == ACT_BACK ? 0x2u : 0u; }
uint32_t move_bits(Act a, uint32_t walk) {
    if (a == ACT_FWD) return 0x1u | walk;
    if (a == ACT_LEFT) return tr1::IN_STEP_LEFT;
    if (a == ACT_RIGHT) return tr1::IN_STEP_RIGHT;
    if (a == ACT_BACK) return 0x2u | tr1::IN_SLOW;   // BACK needs back + walk; back alone is the hop
    return 0u;
}

// Her aim lives in LARA_INFO as angles relative to her yaw: the arms (pistol-type guns: relative to the item; the
// shotgun's are its aim angle) and the torso (pistols: half the arm angle, shotgun: all of it). The engine computes them
// inside LaraControl, i.e. relative to the yaw it runs with. So every time this mod turns her yaw by `delta` outside the
// engine (the swap in pre(), the restore in post()), they are turned back by the same amount: her upper body and guns
// keep pointing the same way in the world. Without this, a diagonal run left the arms and torso 45 degrees off the
// crosshair once her yaw went back to the facing. Only while she holds a gun; empty hands are left alone.
void keep_aim(int delta) {
    delta = static_cast<int16_t>(delta);
    if (delta == 0) return;
    uint8_t* info = tr1::lara_info();
    const int16_t gs = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS);
    const int16_t gt = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE);
    if (gs < 2 || gs > 4 || gt < 1 || (gt > 3 && !tr1::two_handed(gt))) return;
    auto* l = reinterpret_cast<int16_t*>(info + tr1::INFO_LEFT_ARM_Y);
    auto* r = reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_ARM_Y);
    auto* t = reinterpret_cast<int16_t*>(info + tr1::INFO_TORSO_Y_ROT);
    *l = static_cast<int16_t>(*l - delta);
    *r = static_cast<int16_t>(*r - delta);
    *t = static_cast<int16_t>(*t - (tr1::two_handed(gt) ? delta : delta / 2));
}

// Set her yaw to `v` from inside a swap, keeping the aim (see keep_aim): post() uses it to go back to the facing.
void set_yaw(int16_t* yaw, int16_t v) {
    keep_aim(static_cast<int16_t>(v - *yaw));
    *yaw = v;
}

// pre(): her yaw becomes the engine yaw `v`. The aim is carried over from the facing she gets this tick (g_face, set
// just before), not from her yaw before the tick, so when the camera turns her the guns turn with her as in the stock
// game instead of trailing behind at the engine's aim speed; only the swap itself is taken out.
void swap_yaw(int16_t* yaw, int16_t v) {
    keep_aim(static_cast<int16_t>(v - g_face));
    *yaw = v;
}

bool modern_controls() {
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (!iface) return false;
    return (iface[tr1::IFACE_FLAGS] & 2) != 0 && *reinterpret_cast<int32_t*>(iface + tr1::IFACE_SCHEME) != 3;
}

int16_t approach(int16_t cur, int16_t target, int step) {
    int diff = static_cast<int16_t>(target - cur);
    if (diff > step) diff = step;
    if (diff < -step) diff = -step;
    return static_cast<int16_t>(cur + diff);
}

double read_num(const wchar_t* section, const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(section, key, def, buf, 24);
    double v = _wtof(buf);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}
double read_deg(const wchar_t* key, const wchar_t* def, double lo, double hi) { return read_num(L"facing", key, def, lo, hi); }

int clamp_angle(int v, int lim) { return v > lim ? lim : (v < -lim ? -lim : v); }

// Drawing wrapper (see the top of the file). Runs on the game thread right after the tick's LaraControl.
// Her fists up (spar_pose.h), while the fight says so and until she has put them down again; closed hands with it.
void fists(uint8_t* item) {
    static bool closed = false;
    spar::Shown& s = spar::shown();
    const bool here = !eng::two() && !eng::three() && !both::level();
    if (!here) s = {};
    else if (!s.told) spar::follow(s, spar::Rest, 0);
    s.told = false;
    posture::Joint j[posture::Pieces];
    const bool any = spar::any(s) && !filmplay::live() && !bike_riding() && both::on_land() && *reinterpret_cast<const int16_t*>(item + both::ITEM_HITPOINTS) > 0 && posture::read(item, j);
    if (any) {
        const float yaw = *reinterpret_cast<const int16_t*>(item + both::ITEM_ROT_Y) * street::pi / 32768;
        spar::lay(j, s, {std::sin(yaw), 0, std::cos(yaw)});
        posture::write(item, j, 0);
    }
    const bool fist = any && s.legs > .4f;
    if (here && (fist || closed)) lara_hd_hands(!fist ? 0 : spar::slap(s.move) ? 1 : 2);
    closed = fist;
}

void __fastcall draw_lara_hook(uint8_t* item) {
    if (!eng::two() && item == tr1::lara_item() && (city::bus_hides_her() || city::rooms_hides_her() || filmplay::without_her())) return;       // she sits in the bus (city_bus.h), or one sees with her eyes (city_rooms.h)
    int off = 0;
    if (eng::two() ? tr1::in_vehicle() : bike_riding()) g_hips_valid = false;      // her hips belong to the saddle
    // In a film she stands as the script has her: from one shot to the next is no turn of hers, for her hips to come after.
    if (!eng::two() && filmplay::live()) g_hips_valid = false;
    if (g_split && facing_mod.on && g_hips_valid && item && item == g_hips_item && item == tr1::lara_item()) {
        if (GetCurrentThreadId() == g_control_thread) {
            off = clamp_angle(static_cast<int16_t>(g_hips - *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y)), g_split_max);
        } else if (!g_thread_warned) {
            g_thread_warned = true;
            log("facing: DrawLara runs on thread %lu, LaraControl on %lu; split body skipped", GetCurrentThreadId(), g_control_thread);
        }
    }
    // (The second game draws her itself; the first one's Home does it with models of its own.)
    auto draw = [&] { if (eng::two()) g_orig_draw(item); else home_draw::render(home_draw::player,item,g_orig_draw.one); };
    const unsigned before_hd = home_draw::cache().heroDraws;
    auto note_player_draw = [&](int split_off) {
        if (eng::two()) return;
        auto& c = home_draw::cache();
        c.playerUsedHome = (c.heroDraws != before_hd);
        c.playerAnim = item ? *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ANIM) : static_cast<int16_t>(0);
        c.playerFrame = item ? *reinterpret_cast<const int16_t*>(item + tr1::ITEM_FRAME) : static_cast<int16_t>(0);
        c.playerSplit = static_cast<int16_t>(split_off);
        c.playerCalls.fetch_add(1u, std::memory_order_release);
    };
    const auto carry = [&] { posture::lay(item, !eng::two() && home_draw::cache().heroDraws != before_hd); moves::draw(item);
        if (item == both::lara_item()) fists(item);
        if (posture::Joint j[posture::Pieces]; gaze::turns && item == both::lara_item() && posture::read(item, j)) { gaze::lay(j, gaze::turned); posture::write(item, j); }     // she looks where the lens looks
        if (!eng::two() && stride::link().lay) stride::link().lay(item); // JOY stride
        palm::lay(item); if (lamp::link().pose) lamp::link().pose(item);
        grace::finish(item);
        if (item == both::lara_item()) grace::note("drawn"); };
    if (off == 0) { draw(); carry(); note_player_draw(0); return; }
    uint8_t* info = tr1::lara_info();
    auto* yaw = reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
    auto* torso = reinterpret_cast<int16_t*>(info + tr1::INFO_TORSO_Y_ROT);
    auto* larm = reinterpret_cast<int16_t*>(info + tr1::INFO_LEFT_ARM_Y);
    auto* rarm = reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_ARM_Y);
    const int16_t gun_status = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS);
    const int16_t gun_type = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_TYPE);
    const bool item_arms = gun_status >= 2 && gun_status <= 4 && gun_type >= 1 && gun_type <= 3;
    const int16_t s_yaw = *yaw, s_torso = *torso, s_l = *larm, s_r = *rarm;
    *yaw = static_cast<int16_t>(s_yaw + off);
    *torso = static_cast<int16_t>(s_torso - off);
    if (item_arms) {
        *larm = static_cast<int16_t>(s_l - off);
        *rarm = static_cast<int16_t>(s_r - off);
    }
    draw();
    carry();
    *yaw = s_yaw;
    *torso = s_torso;
    if (item_arms) { *larm = s_l; *rarm = s_r; }
    note_player_draw(off);
}

// Where the hips should point after this tick. `split_tick`: she ran/jumped with the yaw swap and her facing was
// restored, so g_move is where she really went.
void update_hips(uint8_t* item, bool split_tick) {
    if (!item || !g_split) { g_hips_valid = false; return; }
    const int16_t yaw = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
    const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
    if (!g_hips_valid || item != g_hips_item) { g_hips = yaw; g_hips_valid = true; g_hips_item = item; }
    if (!split_tick) {
        const int d = static_cast<int16_t>(g_hips - yaw);
        const bool alive_dry = *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) >= 1 &&
                               tr1::on_land();
        // Rolls, ledges, water, death, a reload...: no twist at all. Plain running/standing/jumping: ease back to straight.
        if (!facing_mod.on || !alive_dry || g_engine_air || !(ground_state(state) || air_state(state)) ||
            std::abs(d) > g_split_max) {
            g_hips = yaw;
            return;
        }
        g_hips = approach(g_hips, yaw, g_split_turn);
        return;
    }
    g_hips = approach(g_hips, g_move, g_split_turn);
    g_hips = static_cast<int16_t>(yaw + clamp_angle(static_cast<int16_t>(g_hips - yaw), g_split_max));
}

bool wrap_draw() {
    if (g_orig_draw) return true;
    static const uint8_t expect[8] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x8B, 0x05};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_DRAW_LARA, expect, sizeof(expect), 6, reinterpret_cast<void*>(&draw_lara_hook), &orig)) {
        log("facing: DrawLara hook not installed; split body unavailable, her carriage as the game has it");
        return false;
    }
    g_orig_draw = reinterpret_cast<DrawLaraFn>(orig);
    eng::also(tr1::RVA_DRAW_LARA, reinterpret_cast<void*>(&draw_lara_hook), g_orig_draw, "DrawLara");
    return true;
}

bool facing_init() {
    posture::begin(); wrap_draw();      // moves also needs the matrices when upright is off
    if (!cfg_int(L"facing", L"enabled", 1)) { g_split = false; return false; }
    const double max_angle = read_deg(L"max_angle", L"60", 0.0, 90.0);
    const double turn = read_deg(L"turn", L"12", 1.0, 90.0);
    const double air_turn = read_deg(L"air_turn", L"3", 0.0, 90.0);
    g_max_angle = static_cast<int>(max_angle / 360.0 * 65536.0 + 0.5);
    g_turn = static_cast<int>(turn / 360.0 * 65536.0);
    g_air_turn = static_cast<int>(air_turn / 360.0 * 65536.0);
    const double split_turn = read_deg(L"split_turn", L"15", 1.0, 90.0);
    const double split_max = read_deg(L"split_max", L"60", 0.0, 90.0);
    g_split_turn = static_cast<int>(split_turn / 360.0 * 65536.0 + 0.5);
    g_split_max = static_cast<int>(split_max / 360.0 * 65536.0 + 0.5);
    g_split = cfg_int(L"facing", L"split", 1) != 0 && g_split_max > 0;
    g_split = g_split && wrap_draw();
    g_hips_valid = false;
    g_air_valid = false;
    g_last_valid = false;
    g_engine_air = false;
    g_aim_cfg = cfg_int(L"aimmode", L"enabled", 1) != 0;
    const double aim_turn = read_num(L"aimmode", L"turn", L"45", 1.0, 180.0);
    g_aim_turn = static_cast<int>(aim_turn / 360.0 * 65536.0 + 0.5);
    g_strafe_speed = read_num(L"aimmode", L"strafe_speed", L"1.5", 1.0, 3.0);
    g_strafe_acc = 0.0;
    g_prev_eng_valid = false;
    g_armed_back = cfg_int(L"facing", L"armed_back", 1) != 0;
    g_log = cfg_int(L"facing", L"log", 0) != 0;
    wchar_t when[16];
    cfg_str(L"facing", L"when", L"always", when, 16);
    g_armed_only = _wcsicmp(when, L"armed") == 0;
    facing_mod.on = cfg_int(L"facing", L"default_on", 1) != 0;
    log("facing: when=%s, max_angle %.0f deg, turn %.0f deg/tick, air_turn %.1f deg/tick, split=%d (%.0f deg/tick, max %.0f deg), log=%d, default_on=%d",
        g_armed_only ? "armed" : "always", max_angle, turn, air_turn, (int)g_split, split_turn, split_max, (int)g_log,
        (int)facing_mod.on);
    log("facing: aim mode %s (with the Modern Camera and weapons out), turn %.0f deg/tick, strafe_speed %.2f; armed_back=%d",
        g_aim_cfg ? "on" : "off", aim_turn, g_strafe_speed, (int)g_armed_back);
    return true;
}

void note_lock(bool locked, uint32_t raw, int theta, bool air) {
    if (!g_log || locked == g_prev_locked) return;
    g_prev_locked = locked;
    if (g_logged++ < 300) {
        if (locked) log("facing: lock on  (%s) raw=%08X angle=%d deg", air ? "air" : "ground", raw, theta * 360 / 65536);
        else log("facing: lock off raw=%08X", raw);
    }
}

void note_engine_turn(const uint8_t* item, int drift) {
    if (!g_log || g_logged++ >= 300) return;
    log("facing: the engine turned her in the air (state %d, anim %d, %d deg off the yaw it ran with); left to it until "
        "she lands or hangs", *reinterpret_cast<const int16_t*>(item + tr1::ITEM_STATE),
        *reinterpret_cast<const int16_t*>(item + tr1::ITEM_ANIM), drift * 360 / 65536);
}

struct MoveInput {
    bool back;    // backwards involved: stock behaviour
    bool valid;   // a forward / diagonal / sideways push with a usable direction
    int theta;    // angle from straight ahead in 1/65536 turns, + = to the right
};

// Direction from the key bits (LEFT 0x4 / STEP_LEFT 0x400, RIGHT 0x8 / STEP_RIGHT 0x800). With the keyboard the
// axis is a positive magnitude for both directions (trr.log: axes=(256,..) for A and for D), so the axis sign
// only decides when no direction bit is set (analog stick).
MoveInput read_move(uint32_t raw, int16_t cc0, int16_t cc2) {
    MoveInput m = {false, false, 0};
    if ((raw & 0x2) != 0) { m.back = true; return m; }
    const bool bit_left = (raw & 0x404) != 0, bit_right = (raw & 0x808) != 0;
    if (bit_left && bit_right) return m;
    double x = 0.0;
    if (bit_left) x = -1.0;
    else if (bit_right) x = 1.0;
    else x = std::fmax(-1.0, std::fmin(1.0, cc0 / 256.0));
    double y = 0.0;
    if ((raw & 0x1) != 0) y = 1.0;
    else if (cc2 > 0) y = std::fmin(1.0, cc2 / 256.0);
    else if (cc2 < 0) { m.back = true; return m; }      // stick pulled back
    if (x == 0.0 && y == 0.0) return m;
    m.theta = static_cast<int>(std::lround(std::atan2(x, y) * 32768.0 / 3.14159265358979323846));
    m.valid = true;
    return m;
}

// Same, but backwards counts too (aim mode): theta over the whole circle, +-32768 = straight back.
MoveInput read_move_full(uint32_t raw, int16_t cc0, int16_t cc2) {
    MoveInput m = {false, false, 0};
    const bool bit_left = (raw & 0x404) != 0, bit_right = (raw & 0x808) != 0;
    const bool bit_fwd = (raw & 0x1) != 0, bit_back = (raw & 0x2) != 0;
    double x = 0.0, y = 0.0;
    if (bit_left != bit_right) x = bit_left ? -1.0 : 1.0;
    else if (!bit_left) x = std::fmax(-1.0, std::fmin(1.0, cc0 / 256.0));
    if (bit_fwd != bit_back) y = bit_fwd ? 1.0 : -1.0;
    else if (!bit_fwd) y = std::fmax(-1.0, std::fmin(1.0, cc2 / 256.0));
    if (x == 0.0 && y == 0.0) return m;
    m.theta = static_cast<int>(std::lround(std::atan2(x, y) * 32768.0 / 3.14159265358979323846));
    m.back = y < 0.0;
    m.valid = true;
    return m;
}

// Aim mode on the ground (see the top of the file).
void aim_ground(uint8_t* item, int16_t state, uint32_t raw, int16_t cc0, int16_t cc2, int16_t ref, uint32_t* in, int16_t* ax) {
    auto* yaw = reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
    g_face = approach(*yaw, ref, g_aim_turn);
    const MoveInput m = read_move_full(raw, cc0, cc2);
    const uint32_t keep = raw & ~(0xFu | 0xC00u | tr1::IN_SLOW | tr1::IN_JUMP);
    const bool jump = (raw & tr1::IN_JUMP) != 0;
    const Act cur = state_act(state);
    const int16_t prev = g_prev_eng_valid ? g_prev_eng : *yaw;
    int16_t eng = cur == ACT_NONE ? g_face : prev;   // no push: a running/stepping animation runs out the way it went
    uint32_t bits = jump && cur == ACT_NONE ? tr1::IN_JUMP : 0u;   // standing: jump straight up
    if (m.valid) {
        const Act act = sector(m.theta);
        if (cur != ACT_NONE && cur != act) {
            eng = prev;   // still in another motion: no keys, so the engine stops it; the new one starts from STOP
            bits = 0u;
        } else {
            eng = static_cast<int16_t>(ref + m.theta - act_offset(act));
            if (state == tr1::ST_COMPRESS) bits = jump_bit(act) | (jump ? tr1::IN_JUMP : 0u);   // which jump
            else if (jump) bits = (cur == ACT_NONE || act == ACT_FWD) ? (tr1::IN_JUMP | jump_bit(act)) : 0u;   // steps stop first
            else bits = move_bits(act, raw & tr1::IN_SLOW);
        }
    }
    swap_yaw(yaw, eng);
    g_move = eng;
    *in = keep | bits;
    ax[0] = 0;
    ax[1] = 0;
    auto* refp = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    g_ref_saved = *refp;
    *refp = eng;
    g_ref_swapped = true;
    g_ground_tick = true;
    g_swapped = true;
    g_aim_tick = true;
    note_lock(true, raw, m.theta, false);
}

// Weapons out without the aim mode (Modern Camera off): a backward push (S, the stick pulled back, S+A / S+D) walks her
// backwards. Stock, lara_as_stop's armed modern code (0x77E10) turns her toward RVA_MOVE_REF_YAW + the push direction,
// i.e. right round, and she runs toward the camera. Her yaw is kept, the engine reference is set to it for the tick
// (restored in post()), the axes are zeroed and the keys become back + walk: BACK, which stays while 0x82 is held. A run
// or step still going gets no keys first (the engine stops it); on COMPRESS, or with jump while standing, the back bit
// picks the back jump. Same speed as the aim mode's walk backwards (strafe_speed).
void armed_back(uint8_t* item, int16_t state, uint32_t raw, uint32_t* in, int16_t* ax) {
    const int16_t y = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
    g_face = y;
    g_move = y;
    const bool jump = (raw & tr1::IN_JUMP) != 0;
    const Act cur = state_act(state);
    uint32_t bits;
    if (cur != ACT_NONE && cur != ACT_BACK) bits = 0u;                                  // running / stepping: stop first
    else if (state == tr1::ST_COMPRESS) bits = 0x2u | (jump ? tr1::IN_JUMP : 0u);     // back jump
    else if (jump) bits = cur == ACT_NONE ? (tr1::IN_JUMP | 0x2u) : 0u;                // walking back: stop, then jump
    else bits = move_bits(ACT_BACK, 0u);
    *in = (raw & ~(0xFu | 0xC00u | tr1::IN_SLOW | tr1::IN_JUMP)) | bits;
    ax[0] = 0;
    ax[1] = 0;
    auto* refp = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    g_ref_saved = *refp;
    *refp = y;
    g_ref_swapped = true;
    g_ground_tick = true;
    g_swapped = true;
    g_aim_tick = true;   // post(): strafe_speed and the aim-mode state list (BACK counts as handled)
    note_lock(true, raw, 0x8000, false);
}

bool armed_now() { return tr1::armed(); }   // drawing or ready, as aim_mode_now() and the engine's own check (0x76EE0)

// Side steps and walking backwards are slow (anim speed 9); run them strafe_speed times as fast.
void aim_extra_steps(uint8_t* item) {
    const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
    if (g_strafe_speed <= 1.0 || !(state == tr1::ST_STEP_LEFT || state == tr1::ST_STEP_RIGHT || state == tr1::ST_BACK)) {
        g_strafe_acc = 0.0;
        return;
    }
    g_strafe_acc += g_strafe_speed - 1.0;
    const int n = static_cast<int>(g_strafe_acc);
    g_strafe_acc -= n;
    if (n > 0) lara_extra_steps(n);
}

void facing_pre() {
    g_swapped = false;
    g_aim_tick = false;
    g_control_thread = GetCurrentThreadId();
    const bool last_valid = g_last_valid;   // the previous tick was a ground swap: its direction
    g_last_valid = false;
    __try {
        auto* in = reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        auto* ax = reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES);
        const uint32_t raw = *in;
        const int16_t cc0 = ax[0], cc2 = ax[1];

        if (!facing_mod.on || !modern_controls()) { g_air_valid = false; g_engine_air = false; return; }
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1 ||
            !tr1::on_land()) {
            g_air_valid = false;
            g_engine_air = false;
            note_lock(false, raw, 0, false);
            return;
        }
        if (g_armed_only && *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_GUN_STATUS) == 0) {
            g_air_valid = false;                   // hands empty: stock behaviour
            g_engine_air = false;
            note_lock(false, raw, 0, false);
            return;
        }
        const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
        const bool airborne = is_airborne(item);
        // The engine turned her in the air (the turn-round ledge grab, a mid-air roll): leave her to it until she lands
        // or hangs, so its ledge test looks where she now faces.
        if (g_engine_air || stock_turn_grab(item)) {
            if (airborne || air_state(state) || aim_jump_state(state) || stock_turn_grab(item)) {
                g_engine_air = true;
                g_air_valid = false;
                note_lock(false, raw, 0, true);
                return;
            }
            g_engine_air = false;
        }
        const bool aim = aim_mode_now();
        const bool in_air = air_state(state) || (aim && aim_jump_state(state));
        if (!in_air) g_air_valid = false;
        if (!aim && !in_air && !airborne && g_armed_back && aim_ground_state(state) && armed_now()) {
            const MoveInput mb = read_move_full(raw, cc0, cc2);
            if (mb.valid && mb.back) { armed_back(item, state, raw, in, ax); return; }
        }
        const bool on_ground = !airborne && (aim ? aim_ground_state(state) : ground_state(state));
        if (!in_air && !on_ground) { note_lock(false, raw, 0, false); return; }

        const MoveInput m = read_move(raw, cc0, cc2);
        const int16_t ref0 = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);   // camera yaw the engine steers by
        const int16_t ref = aim ? static_cast<int16_t>(ref0 + aim_view_offset()) : ref0;     // aim mode: the screen centre
        auto* yaw = reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
        const bool in_range = m.valid && std::abs(m.theta) <= g_max_angle;

        if (in_air) {
            // Jump in progress: keep the direction she took off in, steer it slowly toward the pushed direction.
            // Taking off from a ground swap, that is the direction she was running in (her yaw was set back to the
            // facing after that tick); otherwise her yaw.
            // Side and back jumps (aim mode) fly straight and get no direction keys at all.
            if (!g_air_valid) { g_air_dir = last_valid ? g_last_move : *yaw; g_air_valid = true; }
            const bool steerable = air_state(state);
            const bool steer = in_range && steerable;
            if (steer && g_air_turn > 0) g_air_dir = approach(g_air_dir, static_cast<int16_t>(ref + m.theta), g_air_turn);
            g_face = approach(*yaw, ref, aim ? g_aim_turn : g_turn);
            g_move = g_air_dir;
            swap_yaw(yaw, g_move);
            if (steer) *in = (raw & ~(0xFu | 0xC00u)) | 0x1u;       // forward only: she lands running, as with W
            else if (steerable) *in = raw & ~0xC0Cu;               // just no left/right: the stock air steering must not turn her
            else *in = raw & ~(0xFu | 0xC00u);
            ax[0] = 0;
            ax[1] = 0;
            g_ground_tick = false;
            g_swapped = true;
            g_aim_tick = aim;
            note_lock(true, raw, m.theta, true);
            return;
        }

        if (aim) { aim_ground(item, state, raw, cc0, cc2, ref, in, ax); return; }
        if (!in_range) { note_lock(false, raw, m.theta, false); return; }   // no push, backwards or too sideways: stock behaviour
        g_face = approach(*yaw, ref, g_turn);
        g_move = static_cast<int16_t>(ref + m.theta);
        swap_yaw(yaw, g_move);
        *in = (raw & ~(0xFu | 0xC00u)) | 0x1u;     // classic input: forward only, no left/right/back/step bits
        ax[0] = 0;                                 // no analog heading, so the engine's modern code does not turn her
        ax[1] = 0;
        g_ground_tick = true;
        g_swapped = true;
        note_lock(true, raw, m.theta, false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        facing_mod.on = false;
        g_swapped = false;
        g_air_valid = false;
        if (g_ref_swapped) { *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW) = g_ref_saved; g_ref_swapped = false; }
        log("facing: access violation while touching game memory; disabling");
    }
}

void facing_post() {
    const bool swapped = g_swapped;
    const bool aim_tick = g_aim_tick;
    g_swapped = false;
    g_aim_tick = false;
    __try {
        uint8_t* item = tr1::lara_item();
        bool restored = false;
        if (swapped && item) {
            if (aim_tick) aim_extra_steps(item);   // still with the engine yaw and reference in place
            const int16_t state = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
            auto* yaw = reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
            const int drift = std::abs(static_cast<int>(static_cast<int16_t>(*yaw - g_move)));
            // Restore only while she is still just walking/running/standing/jumping and the engine did not turn her
            // itself (ledge alignment, roll, slide...): then its yaw is the right one. A ground tick that ended in a
            // jump (the take-off) is restored too; the next tick's jump starts from g_last_move.
            const bool handled = aim_tick ? (aim_ground_state(state) || air_state(state) || aim_jump_state(state))
                                          : (ground_state(state) || air_state(state));
            if (engine_turn(item, drift)) {
                // The turn-round ledge grab started this tick, or an animation spun her in the air: keep the yaw the
                // engine left (its ledge test needs it) and stay out of the way until she lands or hangs.
                if (!g_engine_air) note_engine_turn(item, drift);
                g_engine_air = true;
            } else if (drift <= 0x1000 && handled) {
                set_yaw(yaw, g_face);
                restored = true;
                if (g_ground_tick) { g_last_move = g_move; g_last_valid = true; }
            }
        }
        if (g_ref_swapped) { *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW) = g_ref_saved; g_ref_swapped = false; }
        g_prev_eng_valid = swapped && aim_tick;
        g_prev_eng = g_move;
        update_hips(item, restored);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        facing_mod.on = false;
        g_hips_valid = false;
        if (g_ref_swapped) { *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW) = g_ref_saved; g_ref_swapped = false; }
        log("facing: access violation while restoring yaw; disabling");
    }
}

}  // namespace

bool aim_mode_now() {
    if (!g_aim_cfg || !camera_mod.on || !camera_mod.available) return false;
    __try {
        if (!modern_controls()) return false;
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) return false;
        return tr1::on_land() && tr1::armed() && !tr1::in_vehicle();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool push_direction(uint32_t raw, int16_t ax0, int16_t ax1, int16_t* dir) {
    __try {
        const MoveInput m = read_move_full(raw, ax0, ax1);
        if (!m.valid) return false;
        int16_t base = 0;
        if (modern_controls()) {
            base = g_ref_swapped ? g_ref_saved : *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
            if (aim_mode_now()) base = static_cast<int16_t>(base + aim_view_offset());
        } else {
            uint8_t* item = tr1::lara_item();
            if (!item) return false;
            base = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);   // tank controls: relative to her own yaw
        }
        *dir = static_cast<int16_t>(base + m.theta);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool facing_air_redirect(int16_t dir) {
    g_air_dir = dir;
    g_air_valid = true;
    g_engine_air = false;   // an air jump with a new direction: the air rules take her over again
    if (!g_swapped || g_ground_tick) return false;   // facing is not steering her air yaw this tick
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item) return false;
        g_move = dir;
        set_yaw(reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y), dir);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// autopilot.cpp's trace: the hips' draw yaw and the yaw the engine last ran with.
void facing_debug(int16_t* hips, int16_t* move, bool* hips_valid) {
    *hips = g_hips;
    *move = g_move;
    *hips_valid = g_hips_valid;
}

Mod facing_mod = {"facing", "Face Forward (modern strafe-run)", facing_init, facing_pre, facing_post, nullptr, false, false, BOTH_ON_FOOT};

}  // namespace trmod
