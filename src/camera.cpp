// Modern over-the-shoulder camera. Hooks LookAt (the single function every camera mode feeds the
// final view into) and, while the mod is on, adjusts what is drawn without touching the engine's
// own camera state (so collision/room/AI logic is unaffected):
//   * distance: the camera position is pulled toward the target along the camera->target line,
//     which was already collision-free, so it can't end up inside a wall;
//   * shoulder: the point the camera looks at is shifted sideways so Lara sits to one side of the
//     screen instead of in the middle. With [camera] center_unarmed (the default) only while her weapons are out:
//     with empty hands she stays in the middle, so the screen's forward is her forward for jumps and ledge grabs.
// Only applies to the normal chase/combat cameras while Lara exists and the camera target is near
// her; fixed, look, cinematic cameras and menus are left alone.
//
// Aim mode (aim_mode_now(): weapons out with Modern Controls) blends, over [aimmode] blend_ms, to a real
// over-the-shoulder camera, as third-person shooters do it. Her upper body (the engine's camera target) is placed at
// [aimmode] screen_x across the screen (0.22 = a little over a fifth from the left edge), the screen centre (the
// crosshair) lies clear of her:
//   * the camera moves `back` units behind the camera target along the engine's camera line, `up` higher, and to
//     the right by as much as that framing needs (at most `side`), looking parallel to the line;
//   * the sideways move is probed with the engine's own GetFloor/GetHeight/GetCeiling from the camera's room
//     (end point, a gap beyond it, and halfway). When the right side is cramped the camera comes in closer (down
//     to back_min) so the smaller shift still frames her the same; in very tight spots she slides toward the
//     middle and the camera rises to look over her shoulder. The view is never turned: it points where the mouse does;
//   * the framing uses the game's field of view (tan of half the vertical FOV at RVA_FOV_TAN) and the game window's
//     aspect ratio (menu.cpp).
// Published for the other mods: aim_view_offset() (yaw of the drawn view minus the camera->target line),
// aim_crosshair_wanted() (overlay thread) and aim_ray() (the crosshair ray, used by aimfire.cpp).
#include <intrin.h>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

#include "common.h"
#include "dagger_door.h" // DAGGER door
#include "city_bus.h"
#include "city_game.h"
#include "city_rooms.h"
#include "city_play.h"
#include "street_traffic.h"
#include "engine.h"
#include "gaze.h"
#include "hook.h"
#include "quest_logic.h"
#include "testctl.h"
#include "vehicle_render.h"
#include "home_stability.h"
#include "editor.h"
#include "film_home.h"
#include "machine_hooks.h"

namespace trmod {
namespace tr1 = both;
namespace {

using LookAtFn = void(__fastcall*)(int, int, int, int, int, int, int);
using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFn = int(__fastcall*)(void*, int, int, int);
eng::Orig<LookAtFn> g_orig_lookat;

quest::LookEase g_look_ease;
bool g_look_on = false;
double g_look_point[3] = {};
constexpr int kLookParts = 4;     // of a look's offsets: yaw of the view, pitch, sink, and how far the orbit lags behind the view
constexpr double kLookPoint = 12 * 3.14159265358979 / 180, kLookLara = 8 * 3.14159265358979 / 180;   // the point 12 degrees to one side of the middle, Lara 8 to the other
double g_look_start_off[kLookParts] = {}, g_look_last_off[kLookParts] = {}, g_look_release_off[kLookParts] = {};
double g_look_side = 1;           // 1: the point right of the middle and Lara left of it; -1: the other way round
double g_look_goal_yaw = 0, g_look_fraction = 1;
double g_look_strength = 0, g_look_start_strength = 0, g_look_release_strength = 0;
bool g_look_fallback = false, g_look_first = true, g_look_room_changed = false;
bool g_look_return_set = false;
double g_look_return_yaw = 0;
int16_t g_look_move_yaw = 0;
double g_look_test_dt = -1;       // offline camera test: one deterministic frame, otherwise the real clock
ULONGLONG g_look_last = 0;
bool g_look_pose = false;
int16_t g_pose_before[4] = {}, g_pose_written[4] = {};
const uint32_t kPoseOffsets[4] = {0x100, 0x102, tr1::INFO_TORSO_Y_ROT, tr1::INFO_TORSO_Y_ROT + 2};

double g_dist = 0.65;      // fraction of the original camera distance
double g_shoulder = 0.18;  // sideways shift of the look-at point, as a fraction of the distance
double g_height = 0.0;     // extra camera height in world units (positive = higher)
int g_sign = 1;            // +1: Lara on the left of the screen, -1: right
bool g_center_unarmed = true;   // [camera] center_unarmed: no shoulder shift while her hands are empty
double g_arm = 1.0;             // shoulder shift in use: 0 = she is in the middle, 1 = shifted (eased over blend_ms)
bool g_arm_init = false;
double g_aim_back = 400.0;      // aiming: camera this far behind the camera target (world units; Lara is 762 tall)
double g_aim_back_min = 200.0;  // ...but no closer than this when it comes in because the right side is cramped
double g_aim_side = 260.0;      // ...at most this far to the right
double g_aim_up = 64.0;         // ...and this much higher
double g_screen_x = 0.22;       // where her upper body sits across the screen (0 = left edge, 0.5 = middle)
double g_blend_ms = 250.0;      // time to move between the normal and the aiming camera
double g_blend = 0.0;           // 0 = normal, 1 = aiming
ULONGLONG g_last_ms = 0;
double g_dt = 0.0;              // ms since the previous drawn frame (capped)
gaze::Trail g_trail;            // where the close lens holds on to her
gaze::Spring g_back;            // how far behind her it stands, in shares of gaze::near_: farther in the water and on a ledge
double g_side_s = 0.0;          // sideways shift in use: shrinks at once near a wall, grows back smoothly
bool g_side_init = false;
int g_view_off = 0;             // yaw of the drawn view minus the camera->target line, last frame (65536 = 360 degrees)
volatile bool g_cross_want = false;   // read by the overlay thread
volatile ULONGLONG g_cross_ms = 0;
int g_render_eye[3]{};
bool g_ray_valid = false;       // crosshair ray of the last frame (aim_ray)
double g_ray_o[3] = {0, 0, 0};
double g_ray_d[3] = {0, 0, 1};
int g_diag_key = -1;            // what the last "aiming view" log line said (-1: not aiming)
ULONGLONG g_kick_ms = 0;        // camera_kick(): when, how strong (radians) and which way sideways
double g_kick_amp = 0.0;
double g_kick_side = 1.0;
ULONGLONG g_diag_ms = 0;

constexpr double kPi = 3.14159265358979323846;
constexpr double kWallGap = 96.0;   // the aiming camera stays this far from walls on its right
constexpr double kGrowMs = 300.0;   // time for the sideways shift to grow back to full after a wall
constexpr double kKickMs = 140.0;  // a hit's view kick fades out over this long

double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Move the aim blend toward where it should be; called once per drawn frame (LookAt).
double aim_blend() {
    const ULONGLONG now = GetTickCount64();
    double dt = g_last_ms ? static_cast<double>(now - g_last_ms) : 0.0;
    g_last_ms = now;
    if (dt > 100.0) dt = 100.0;   // after a pause (menu, loading) do not jump
    g_dt = dt;
    const double target = aim_mode_now() ? 1.0 : 0.0;
    const double step = g_blend_ms > 0.0 ? dt / g_blend_ms : 1.0;
    if (g_blend < target) g_blend = std::fmin(target, g_blend + step);
    else if (g_blend > target) g_blend = std::fmax(target, g_blend - step);
    return g_blend * g_blend * (3.0 - 2.0 * g_blend);   // smoothstep
}

// How much of the normal camera's shoulder shift to use (after aim_blend(), which measures the frame time). With
// center_unarmed she is in the middle of the screen while her weapons are away and moves to the side (over blend_ms)
// once they are drawn; with the Modern Controls drawing them starts the aiming camera anyway.
double shoulder_blend() {
    double target = 1.0;
    if (gaze::close_) target = 0.0;          // the close lens does not turn away from her: it stands beside her
    else if (g_center_unarmed) {
        target = tr1::armed() ? 1.0 : 0.0;   // drawing or ready, as aim_mode_now()
    }
    if (!g_arm_init) { g_arm = target; g_arm_init = true; }
    const double step = g_blend_ms > 0.0 ? g_dt / g_blend_ms : 1.0;
    if (g_arm < target) g_arm = std::fmin(target, g_arm + step);
    else if (g_arm > target) g_arm = std::fmax(target, g_arm - step);
    return g_arm * g_arm * (3.0 - 2.0 * g_arm);   // smoothstep
}

// On the motorbike; in the second game in its boat or on its skidoo.
bool riding() { return (eng::two() || eng::three()) ? tr1::in_vehicle() : bike_riding(); }

bool gate(int tx, int tz) {
    uint8_t* item = tr1::lara_item();
    if (!item) return false;
    const int type = *reinterpret_cast<int32_t*>(trmod::g_base + tr1::RVA_CAMERA_TYPE);
    if (type != 0 && type != 3) return false;
    if (*reinterpret_cast<int32_t*>(trmod::g_base + tr1::RVA_CAMERA_FIXED) != 0) return false;
    const double dx = static_cast<double>(tx) - *reinterpret_cast<int32_t*>(item + tr1::ITEM_POS_X);
    const double dz = static_cast<double>(tz) - *reinterpret_cast<int32_t*>(item + tr1::ITEM_POS_Z);
    return dx * dx + dz * dz < 2048.0 * 2048.0;
}

// Is (x, y, z) open space, at least `margin` from floor and ceiling? Searched from the engine camera's room
// (GetFloor follows doors and the rooms above/below). height_type / trigger_index are put back afterwards.
bool open_space_room(double x, double y, double z, int margin, int16_t& room, int* bottom=nullptr, int* top=nullptr) {
    auto get_floor = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR);
    auto get_height = reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT);
    auto get_ceiling = reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_CEILING);
    auto* height_type = reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    auto* trigger_index = reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t saved_type = *height_type;
    uint16_t* const saved_trigger = *trigger_index;
    int16_t next_room = room;
    const int ix = static_cast<int>(x), iy = static_cast<int>(y), iz = static_cast<int>(z);
    void* floor = get_floor(ix, iy, iz, &next_room);
    bool ok = false;
    if (floor) {
        const int h = get_height(floor, ix, iy, iz);
        const int c = get_ceiling(floor, ix, iy, iz);
        if (bottom) *bottom=h;
        if (top) *top=c;
        ok = h != tr1::NO_HEIGHT && c != tr1::NO_HEIGHT && iy < h - margin && iy > c + margin;
    }
    *height_type = saved_type;
    *trigger_index = saved_trigger;
    if (ok) room = next_room;
    return ok;
}

bool open_space(double x, double y, double z, int margin) {
    int16_t room = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
    return open_space_room(x, y, z, margin, room);
}

// Largest fraction (1, 3/4, 1/2, 1/4 or 0) of the move from `from` by `off` whose end and midpoint are open space.
double clear_fraction(const double from[3], const double off[3]) {
    static const double kSteps[4] = {1.0, 0.75, 0.5, 0.25};
    for (double k : kSteps) {
        const double ex = from[0] + off[0] * k, ey = from[1] + off[1] * k, ez = from[2] + off[2] * k;
        const double mx = from[0] + off[0] * k * 0.5, my = from[1] + off[1] * k * 0.5, mz = from[2] + off[2] * k * 0.5;
        if (open_space(ex, ey, ez, 48) && open_space(mx, my, mz, 48)) return k;
    }
    return 0.0;
}

// How far (len, 3/4, 1/2 or 1/4 of it, else 0) the camera can move from `from` along the horizontal unit vector
// (ux, uz): the end point, kWallGap beyond it and the halfway point must all be open space.
double clear_side(const double from[3], double ux, double uz, double len) {
    static const double kSteps[4] = {1.0, 0.75, 0.5, 0.25};
    if (len < 1.0) return 0.0;
    for (double k : kSteps) {
        const double d = len * k, beyond = d + kWallGap;
        if (open_space(from[0] + ux * beyond, from[1], from[2] + uz * beyond, 48) &&
            open_space(from[0] + ux * d, from[1], from[2] + uz * d, 48) &&
            open_space(from[0] + ux * d * 0.5, from[1], from[2] + uz * d * 0.5, 48))
            return d;
    }
    return 0.0;
}

// tan of half the horizontal field of view: the game's vertical FOV times the window's aspect ratio.
double tan_half_width() {
    double t = *reinterpret_cast<const float*>(g_base + tr1::RVA_FOV_TAN);
    if (!(t > 0.3 && t < 1.5)) t = 0.629;   // 80 degrees across at 4:3, the game's default
    double a = game_aspect();
    if (!(a > 0.9 && a < 4.0)) a = 16.0 / 9.0;
    return t * a;
}

double yaw_of(double dx, double dz) { return std::atan2(dx, dz); }   // TR yaw: 0 = +z, 0x4000 = +x

double wrap(double a) {
    while (a > kPi) a -= 2.0 * kPi;
    while (a < -kPi) a += 2.0 * kPi;
    return a;
}

// One log line when aiming starts and whenever the framing changes noticeably (cramped side).
void diag_aim(double screen_x, double tan_w, double back, double side, double want, double lift) {
    const int key = static_cast<int>(side / 40.0) * 10000 + static_cast<int>(back / 40.0) * 100;
    const ULONGLONG now = GetTickCount64();
    if (key == g_diag_key || (g_diag_key != -1 && now - g_diag_ms < 500)) return;
    g_diag_key = key;
    g_diag_ms = now;
    log("camera: aiming view: her upper body at %.2f of the screen width (view %.0f deg across); camera %.0f back, "
        "%.0f right (wanted %.0f), %.0f up",
        screen_x, 2.0 * std::atan(tan_w) * 180.0 / kPi, back, side, want, -lift);
}

void transform(int& x, int& y, int& z, int& tx, int& ty, int& tz) {
    const double b = aim_blend();
    g_view_off = 0;
    g_cross_want = false;
    g_ray_valid = false;
    if (b <= 0.0) { if (!gaze::close_) g_side_init = false; g_diag_key = -1; }
    if (!gate(tx, tz)) return;
    // The close lens (gaze.h) holds on to a point that comes after her: when she takes off she leaves it by a hand's breadth or two, when she
    // stops it settles. It only moves the picture, it never turns it.
    static int32_t g_tick_seen = 0;
    const int32_t clock = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_TIMER);
    const double ticks = clampd(double(clock) - g_tick_seen, 0.0, 4.0) / 30.0;   // the picture's points are the ticks': a real clock would tremble
    g_tick_seen = clock;
    double sx_ = 0, sy_ = 0, sz_ = 0;
    if (gaze::close_ && !riding()) {
        const double at[3] = {double(tx), double(ty), double(tz)}; double to[3];
        g_trail.step(at, (.10 * gaze::weight_ * .01 + .02) * (1 - .65 * b), 118 - 60 * b, ticks, to);
        const double moved[3] = {x + to[0] - at[0], y + to[1] - at[1], z + to[2] - at[2]};
        if (open_space(moved[0], moved[1], moved[2], 16)) sx_ = to[0] - at[0], sy_ = to[1] - at[1], sz_ = to[2] - at[2];
    } else g_trail.on = false;
    const double cx = x + sx_, cy = y + sy_, cz = z + sz_;      // engine camera
    const double gx = tx + sx_, gy = ty + sy_, gz = tz + sz_;   // engine camera target (her upper body)

    // Normal modern camera: pulled in, look-at shifted to the right (with center_unarmed only while armed).
    // On the motorbike it stays back where bike.cpp wants it: the bike has to be in the picture, and the road.
    static double ride = 0.0;
    ride = clampd(ride + (riding() ? g_dt : -g_dt) / 900.0, 0.0, 1.0);
    const double near_by = g_dist + (1.0 - g_dist) * ride * ride * (3.0 - 2.0 * ride);
    const double nx = gx + (cx - gx) * near_by, ny = gy + (cy - gy) * near_by - g_height, nz = gz + (cz - gz) * near_by;
    double lx = gx, ly = gy, lz = gz;
    const double arm = shoulder_blend();
    {
        const double vx = gx - nx, vz = gz - nz;
        const double hlen = std::sqrt(vx * vx + vz * vz);
        if (hlen >= 1.0) {
            const double dist3 = std::sqrt(vx * vx + (gy - ny) * (gy - ny) + vz * vz);
            const double s = g_sign * g_shoulder * dist3 * arm;
            lx += vz / hlen * s;   // right vector = (vz, -vx) / hlen
            lz += -vx / hlen * s;
        }
    }
    double fx = nx, fy = ny, fz = nz, fl_x = lx, fl_y = ly, fl_z = lz;
    // Look over the upper deck without lifting the chase view through a ceiling.
    if(!eng::two() && !eng::three() && street::state().ready && street::state().model==138 && b<=0.0){
        const double start[3]={fx,fy,fz},up[3]={0,-1520,0};
        const double raise=clear_fraction(start,up)*ride;
        fy-=1520*raise;
        fl_y-=935*raise;
    }   // final camera and look-at

    // Walking about the same lens stands close behind her shoulder, she a little left of the middle, and looks where the mouse looks.
    const double beside = gaze::close_ ? std::fmax(b, 1.0 - ride) : b;
    if (beside > 0.0) {
        // Over the shoulder, looking parallel to the engine's camera line. With a gun in her hand (b) as [aimmode] says.
        const uint8_t* const her = tr1::lara_item(); const uint8_t* const info = tr1::lara_info();
        const int state = her ? *reinterpret_cast<const int16_t*>(her + tr1::ITEM_STATE) : 2, water = her ? *reinterpret_cast<const int16_t*>(info + tr1::INFO_WATER_STATUS) : 0;
        const bool hangs = state == 10 || state == 30 || state == 31 || (state >= 56 && state <= 61);
        const double far_ = g_back.step(water == 1 || water == 2 ? 1.42 : hangs ? 1.32 : her && (*reinterpret_cast<const uint16_t*>(her + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) ? 1.10 : double(gaze::farther), 5.5, ticks);
        const auto mix = [b](double walk, double aim) { return walk + (aim - walk) * b; };
        const double t_back = mix(gaze::near_ * far_, g_aim_back), t_min = mix(230.0, g_aim_back_min), t_side = mix(420.0, g_aim_side), t_up = mix(46.0, g_aim_up), t_place = mix(gaze::place_ * .01, g_screen_x);
        double ux = gx - cx, uy = gy - cy, uz = gz - cz;
        const double len = std::sqrt(ux * ux + uy * uy + uz * uz);
        const double h = std::sqrt(ux * ux + uz * uz);
        if (len >= 1.0 && h >= 1.0) {
            ux /= len; uy /= len; uz /= len;                              // unit camera line
            const double hn = h / len;                                   // its horizontal part
            const double rx = uz / hn * g_sign, rz = -ux / hn * g_sign;  // horizontal unit vector to the right
            const double tan_w = tan_half_width();
            const double tan_a = std::fmax(0.0, (1.0 - 2.0 * t_place) * tan_w);   // her angle off the centre
            const double back_max = std::fmin(t_back, len * 0.9);
            const double back_min = std::fmin(t_min, back_max);
            double p[3] = {gx - ux * back_max, gy - uy * back_max, gz - uz * back_max};   // on the camera line
            const double up[3] = {0.0, -t_up, 0.0};                                   // engine y grows downward
            const double lift = up[1] * clear_fraction(p, up);
            p[1] += lift;
            // Looking parallel to the line from p, her upper body shows at side/depth across the screen, where depth
            // = back - lift*uy (the lift moves the camera along the view too when the line slopes).
            const double e = -lift * uy;
            const double depth_max = back_max + e;
            const double want = std::fmin(t_side, depth_max * tan_a);   // the shift that gives the framing
            const double ratio = depth_max > 1.0 ? want / depth_max : 0.0;  // side/depth that keeps it
            double avail = clear_side(p, rx, rz, want);
            if (avail < want && ratio > 0.0) {
                // Cramped on the right: closer in, a smaller shift frames her the same. Probe again from there.
                const double b2 = clampd(avail / ratio - e, back_min, back_max);
                const double q[3] = {gx - ux * b2, gy - uy * b2 + lift, gz - uz * b2};
                avail = clear_side(q, rx, rz, std::fmin(want, (b2 + e) * ratio));
            }
            const bool first = !g_side_init;   // first aiming frame: no easing
            if (first || (avail < g_side_s && b > 0.5)) g_side_s = avail;   // a wall: at once
            else if (avail < g_side_s) g_side_s = std::fmax(avail, std::fmin(g_side_s - 1500.0 * g_dt * .001, avail + kWallGap * .6));   // on a walk within a few pictures: the gap is there for that
            else g_side_s = std::fmin(avail, g_side_s + want * g_dt / kGrowMs);
            g_side_init = true;
            // Where there is no room beside her the lens rises instead and looks over her shoulder, and needs its distance for that. The view
            // itself stays parallel to the camera line, exactly where the mouse points: nothing here ever turns it.
            const double short_ = want > 1.0 ? 1.0 - clampd(g_side_s / want, 0.0, 1.0) : 0.0;
            const double back = ratio > 0.0 ? std::fmax(clampd(g_side_s / ratio - e, back_min, back_max), back_max * short_) : back_max;
            p[0] = gx - ux * back + rx * g_side_s;
            p[1] = gy - uy * back + lift;
            p[2] = gz - uz * back + rz * g_side_s;
            if (short_ > 0.0) { const double more[3] = {0.0, -170.0 * short_, 0.0}; p[1] += more[1] * clear_fraction(p, more); }
            const double yaw = yaw_of(ux, uz);
            const double dg[3] = {gx - p[0], gy - p[1], gz - p[2]};
            const double vx = std::sin(yaw) * hn, vz = std::cos(yaw) * hn;
            const double ax = p[0] + vx * 1024.0, ay = p[1] + uy * 1024.0, az = p[2] + vz * 1024.0;
            fx += (p[0] - fx) * beside; fy += (p[1] - fy) * beside; fz += (p[2] - fz) * beside;
            fl_x += (ax - fl_x) * beside; fl_y += (ay - fl_y) * beside; fl_z += (az - fl_z) * beside;
            if (b >= 1.0) {
                const double dr = dg[0] * std::cos(yaw) - dg[2] * std::sin(yaw);
                const double df = (dg[0] * std::sin(yaw) + dg[2] * std::cos(yaw)) * hn + dg[1] * uy;
                const double sx = df > 1.0 ? 0.5 + 0.5 * dr / df / tan_w : 0.5;
                diag_aim(sx, tan_w, back, g_side_s, want, lift);
            }
        }
    }

    x = static_cast<int>(fx);
    y = static_cast<int>(fy);
    z = static_cast<int>(fz);
    tx = static_cast<int>(fl_x);
    ty = static_cast<int>(fl_y);
    tz = static_cast<int>(fl_z);

    // How far the drawn view is turned from the engine's camera line.
    double d = yaw_of(fl_x - fx, fl_z - fz) - yaw_of(gx - cx, gz - cz);
    if (d > kPi) d -= 2.0 * kPi;
    if (d < -kPi) d += 2.0 * kPi;
    int off = static_cast<int>(std::lround(d * 32768.0 / kPi));
    if (off > 8192) off = 8192;     // a steep look down would turn it a lot; keep it sane
    if (off < -8192) off = -8192;
    g_view_off = off;

    const bool aiming = b >= 0.5 && aim_mode_now();
    g_cross_want = aiming;
    const double rx = fl_x - fx, ry = fl_y - fy, rz = fl_z - fz;
    const double rl = std::sqrt(rx * rx + ry * ry + rz * rz);
    if (aiming && rl > 1.0) {
        g_ray_o[0] = fx; g_ray_o[1] = fy; g_ray_o[2] = fz;
        g_ray_d[0] = rx / rl; g_ray_d[1] = ry / rl; g_ray_d[2] = rz / rl;
        g_ray_valid = true;
    }

    if (rl > 1.0) gaze::sight = float(std::atan2(-ry, std::sqrt(rx * rx + rz * rz)));

    // Hit kick (hitfx): the drawn view jolts, then settles. Only what is drawn moves; the aim ray and her facing
    // above come from the steady view.
    const ULONGLONG now = GetTickCount64();
    const double age = static_cast<double>(now - g_kick_ms);
    double up_off = 0.0, side_off = 0.0;
    if (g_kick_amp > 0.0 && age < kKickMs) {
        const double k = (1.0 - age / kKickMs) * (1.0 - age / kKickMs);
        up_off += g_kick_amp * k;
        side_off += g_kick_amp * 0.45 * g_kick_side * k;
    }
    if ((up_off != 0.0 || side_off != 0.0) && rl > 1.0) {
        const double hy = std::sqrt(rx * rx + rz * rz);
        const double yaw = yaw_of(rx, rz) + side_off;
        const double pitch = std::atan2(-ry, hy) + up_off;   // engine y grows downward: + = up
        tx = static_cast<int>(fx + std::sin(yaw) * std::cos(pitch) * rl);
        ty = static_cast<int>(fy - std::sin(pitch) * rl);
        tz = static_cast<int>(fz + std::cos(yaw) * std::cos(pitch) * rl);
    }
}

// A small camera volume, not just its centre, must fit. Each probe starts from the centre's room; portals are
// followed by GetFloor. These queries preserve height_type and trigger_index just like the aiming camera.
bool look_open(const double p[3], int16_t& room) {
    int16_t centre = room;
    if (!open_space_room(p[0], p[1], p[2], 48, centre)) return false;
    for (int dx : {-48, 0, 48}) for (int dz : {-48, 0, 48}) {
        if (!dx && !dz) continue;
        int16_t side = centre;
        if (!open_space_room(p[0] + dx, p[1], p[2] + dz, 48, side)) return false;
    }
    room = centre;
    return true;
}

// Walk the whole pivot-to-camera ray in <=48-unit steps, including 64 units beyond the requested endpoint.
// Retreat from the first obstruction; a wall between two otherwise open endpoints must never be skipped.
double look_reach(const double pivot[3], const double off[3], int16_t room) {
    if (!look_open(pivot, room)) return 0;
    const double length = std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
    if (length < 1) return 0;
    const int steps = static_cast<int>(std::ceil((length + 64) / 48));
    double clear = 0;
    for (int i = 1; i <= steps; ++i) {
        const double d = (length + 64) * i / steps;
        const double p[3] = {pivot[0] + off[0] * d / length, pivot[1] + off[1] * d / length,
                             pivot[2] + off[2] * d / length};
        if (!look_open(p, room)) return clampd((clear - 64) / length, 0, 1);
        clear = d;
    }
    return 1;
}

// The same angular ramp drives position and view. Unwrapped yaw keeps a target crossing +/-180 degrees, or a
// replacement on the other side, continuous. The return takes the nearest equivalent ordinary-camera yaw.
void look_offsets(double ahead, const double goal[kLookParts], double off[kLookParts], double& strength) {
    if (g_look_ease.release_age >= 0) {
        const double e = quest::smooth((g_look_ease.release_age + ahead) / 0.5);
        off[0] = g_look_release_off[0] + wrap(-g_look_release_off[0]) * e;
        for (int i = 1; i < kLookParts; ++i) off[i] = g_look_release_off[i] * (1 - e);
        strength = g_look_release_strength * (1 - e);
        return;
    }
    const double ramp = std::fmin(0.5, g_look_ease.duration / 2);
    const double age = g_look_ease.age + ahead;
    const double in = quest::smooth(age / ramp), out = quest::smooth((g_look_ease.duration - age) / ramp);
    const double hold = g_look_start_off[0] + (goal[0] - g_look_start_off[0]) * in;
    const double home = g_look_return_set ? g_look_return_yaw : hold + wrap(-hold);
    off[0] = hold * out + home * (1 - out);
    for (int i = 1; i < kLookParts; ++i) off[i] = (g_look_start_off[i] * (1 - in) + goal[i] * in) * out;
    strength = (g_look_start_strength * (1 - in) + in) * out;
}

void look_rotate(const double base[3], double yaw, double sink, double off[3]) {
    const double s = std::sin(yaw), c = std::cos(yaw);
    off[0] = base[0] * c + base[2] * s;
    off[1] = base[1] + sink;
    off[2] = base[2] * c - base[0] * s;
}

// Keep her head and feet inside the vertical frame. The point can sit above the centre: looking straight at a
// high landmark would otherwise crop her even after the orbit. When the point would leave the top of the picture (the
// close modern camera), she may be cut off below the knees for it. At very close wall distances prefer her head.
double look_pitch(double pitch, const double camera[3], double yaw, uint8_t* lara) {
    const double lx = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X) - camera[0];
    const double lz = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z) - camera[2];
    const double centre_depth = lx * std::sin(yaw) + lz * std::cos(yaw);
    if (centre_depth < 64) return pitch;
    const double depth = std::fmax(64.0, centre_depth - 180); // include the nearer edge of her body at side-on angles
    const double feet = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y) - camera[1];
    double tan_v = *reinterpret_cast<float*>(g_base + tr1::RVA_FOV_TAN);
    if (!(tan_v > 0.2 && tan_v < 2)) tan_v = 0.629;
    const double edge = std::atan(tan_v * 0.88);   // six percent of the image above the head/below the feet
    double low = std::atan2(feet, depth) - edge;
    const double point = pitch + std::atan(tan_v * 0.8);   // the point a tenth of the picture below its top
    if (point < low) low = std::fmax(point, std::atan2(feet - 300, depth) - edge);
    const double high = std::atan2(feet - 762, depth) + edge;
    return low <= high ? clampd(pitch, low, high) : high;
}

// Render-only orbit. Never write camera position, target or yaw back into the chase camera: doing so feeds the
// orbit into Modern Controls and makes holding forward curve around the landmark. Only the drawing room changes.
bool look_view(int& x, int& y, int& z, int& tx, int& ty, int& tz, const double pivot[3]) {
    if (!g_look_on) return false;
    uint8_t* lara = tr1::lara_item();
    if (!lara) { camera_look_reset(); return false; }
    const ULONGLONG now = GetTickCount64();
    // The inventory ring and Capture Mode aim the same camera at something other than Lara: leave them alone, and let
    // the look wait meanwhile.
    uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    const double ox = pivot[0] - *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
    const double oy = pivot[1] - *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y);
    const double oz = pivot[2] - *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
    if ((iface && *reinterpret_cast<int32_t*>(iface + tr1::IFACE_CAPTURE) != 0) || ox * ox + oy * oy + oz * oz > 2048.0 * 2048.0) {
        g_look_last = now;
        return false;
    }
    const double dt = g_look_test_dt >= 0 ? g_look_test_dt :
                      g_look_last ? std::fmin(0.1, (now - g_look_last) / 1000.0) : 0;
    g_look_test_dt = -1;
    g_look_last = now;
    g_look_ease.step(dt);
    if (!g_look_return_set && g_look_ease.age >= g_look_ease.duration - std::fmin(0.5, g_look_ease.duration / 2)) {
        g_look_return_yaw = g_look_last_off[0] + wrap(-g_look_last_off[0]);
        g_look_return_set = true; // a moving target crossing 180 degrees must not switch return arcs halfway out
    }
    const double dx = double(tx) - x, dy = double(ty) - y, dz = double(tz) - z;
    const double lx = g_look_point[0] - pivot[0], ly = g_look_point[1] - pivot[1], lz = g_look_point[2] - pivot[2];
    if (std::hypot(lx, lz) < 1 && std::fabs(ly) < 1) return false;
    const double yaw = std::atan2(dx, dz);
    const double pitch = std::atan2(dy, std::hypot(dx, dz));
    g_look_goal_yaw += wrap(std::atan2(lx, lz) - yaw - g_look_goal_yaw);
    const double elevation = -std::atan2(ly, std::hypot(lx, lz));
    if (g_look_first) {
        // Lara and the point side by side, never one behind the other: she stays on the side she is on already (the
        // shoulder camera), or else on the side the turn comes from, which also makes the turn shorter.
        const double her = wrap(std::atan2(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X) - double(x),
                                           *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z) - double(z)) - yaw);
        g_look_side = std::fabs(her) > kPi / 60 ? (her < 0 ? 1 : -1) : (g_look_goal_yaw >= 0 ? 1 : -1);
    }
    // A camera at its own height sees over walls best; it only sinks for a point that would leave the top of the picture.
    double goal[kLookParts] = {g_look_goal_yaw - g_look_side * kLookPoint, -elevation - pitch,
                               250 * clampd((elevation - kPi / 10) / (kPi / 15), 0, 1), -g_look_side * kLookLara};
    double off[kLookParts];
    look_offsets(0, goal, off, g_look_strength);
    const double base[3] = {x - pivot[0], y - pivot[1], z - pivot[2]};
    double orbit[3];
    look_rotate(base, off[0] + off[3], off[2], orbit);
    const int16_t room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
    const bool ordinary = g_look_ease.done();
    // Once the angular return is over, regain the engine's own safe chase position. Its clearance can be smaller
    // than our extra orbit margin; requiring that margin forever would leave the look/input hold stuck in a doorway.
    const double available = ordinary ? 1 : look_reach(pivot, orbit, room);
    const bool first = g_look_first;
    if (g_look_first) { g_look_fallback = available == 0; g_look_first = false; }
    if (!g_look_fallback) {
        double limit = available;
        // Anticipate the next part of the arc, so approaching a wall retracts before the ray hits it. Safety still
        // wins if Lara moves abruptly or a door closes; expanding out again is always smoothed.
        for (double ahead : {0.06, 0.12, 0.18}) {
            if (ordinary) break;
            double future[kLookParts], future_strength, ray[3];
            look_offsets(ahead, goal, future, future_strength);
            if (std::fabs(future[0] + future[3] - off[0] - off[3]) < 0.00001 && std::fabs(future[2] - off[2]) < 0.01) continue;
            look_rotate(base, future[0] + future[3], future[2], ray);
            limit = std::fmin(limit, look_reach(pivot, ray, room));
        }
        if (!first) {
            g_look_fraction += (limit - g_look_fraction) * (1 - std::exp(-dt / 0.10));
            g_look_fraction = std::fmin(g_look_fraction, available);
        }
        if (limit == 1 && g_look_fraction > 0.9995) g_look_fraction = 1;
        for (double& component : orbit) component *= g_look_fraction;
        const double camera[3] = {pivot[0] + orbit[0], pivot[1] + orbit[1], pivot[2] + orbit[2]};
        int16_t camera_room = room;
        if (ordinary ? open_space_room(camera[0], camera[1], camera[2], 0, camera_room) : look_open(camera, camera_room)) {
            x = static_cast<int>(std::lround(camera[0]));
            y = static_cast<int>(std::lround(camera[1]));
            z = static_cast<int>(std::lround(camera[2]));
            *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = camera_room;
            g_look_room_changed = true;
            goal[1] = look_pitch(pitch + goal[1], camera, yaw + off[0], lara) - pitch;
            // Frame the endpoint before interpolating. Clamping the interpolated pitch a second time would
            // change a captured replacement/release pose even with dt=0.
            look_offsets(0, goal, off, g_look_strength);
        }
    }
    for (int i = 0; i < kLookParts; ++i) g_look_last_off[i] = off[i];
    const double a = yaw + off[0], p = pitch + off[1];
    tx = x + static_cast<int>(std::sin(a) * std::cos(p) * 4096);
    ty = y + static_cast<int>(std::sin(p) * 4096);
    tz = z + static_cast<int>(std::cos(a) * std::cos(p) * 4096);
    if (g_look_ease.done() && (g_look_fallback || g_look_fraction == 1)) {
        camera_look_reset();
        log("quest: look finished");
    }
    return true;
}

// Test-only fixed orbit camera (`cam orbit <yaw> <pitch> <dist> [target lara|veh <inst>]` via testctl).
// test_orbit_active() is only ever set by testctl (which only runs when trr_test.ini is present).
bool apply_test_orbit_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (!veh_rt::test_orbit_active() || !g_base) return false;
    const auto st = veh_rt::snapshot_test_orbit();
    if (!st.active) return false;

    float tpx = 0.0f, tpy = 0.0f, tpz = 0.0f, base_yaw = 0.0f;
    int16_t base_room = -1;
    __try {
        if (st.target_veh) {
            if (!st.have_veh) return false;
            tpx = st.veh_x;
            tpy = st.veh_y - 260.0f;
            tpz = st.veh_z;
            base_yaw = st.veh_yaw;
            base_room = static_cast<int16_t>(st.veh_room);
        } else if (st.have_lara) {
            tpx = st.lara_x;
            tpy = st.lara_y - 40.0f;
            tpz = st.lara_z;
            base_yaw = st.lara_yaw;
            base_room = static_cast<int16_t>(st.lara_room);
        } else {
            uint8_t* lara = tr1::lara_item();
            if (!lara) return false;
            tpx = static_cast<float>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X));
            tpy = static_cast<float>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y)) - 385.0f;
            tpz = static_cast<float>(*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z));
            base_yaw = static_cast<float>(*reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y)) * static_cast<float>(kPi / 32768.0);
            base_room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
        }

        float ex = 0.0f, ey = 0.0f, ez = 0.0f;
        testctl::compute_orbit_eye(tpx, tpy, tpz, base_yaw, st.yaw_deg, st.pitch_deg, st.dist, ex, ey, ez);
        *tx = static_cast<int>(std::lround(tpx));
        *ty = static_cast<int>(std::lround(tpy));
        *tz = static_cast<int>(std::lround(tpz));
        *x  = static_cast<int>(std::lround(ex));
        *y  = static_cast<int>(std::lround(ey));
        *z  = static_cast<int>(std::lround(ez));

        const int16_t room_count = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
        if (base_room >= 0 && room_count > 0 && base_room < room_count) {
            int16_t room = base_room;
            auto get_floor = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR);
            auto* height_type = reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
            auto* trigger_index = reinterpret_cast<void**>(g_base + tr1::RVA_TRIGGER_INDEX);
            const int32_t saved_type = *height_type;
            void* const saved_trigger = *trigger_index;
            get_floor(*x, *y, *z, &room);
            *height_type = saved_type;
            *trigger_index = saved_trigger;
            if (room >= 0 && room < room_count) {
                *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = room;
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// A view is produced once per control tick, sometimes several ticks before a
// single swap. Keep the filter on that clock. Do not delay steering, shorten
// a collision correction or feed the smoothed position back to the engine.
struct ChaseHeight {
    bool valid = false, riding = false;
    int last_y = 0, last_ty = 0, last_x = 0, last_z = 0, last_ground = 0;
    double eye = 0, target = 0;

    void update(int x, int& y, int z, int& ty, int ground, bool ride) {
        const bool follow = valid && ride == riding && std::abs(x - last_x) < 600 &&
            std::abs(z - last_z) < 600 && std::abs(ground - last_ground) < 80 &&
            std::abs(y - last_y) < 80 && std::abs(ty - last_ty) < 80;
        last_x = x; last_z = z; last_y = y; last_ty = ty; last_ground = ground;
        valid = true;
        riding = ride;
        if (!follow) { eye = y; target = ty; return; }
        // Limit lag on slopes and while adjusting the pitch. Discontinuous
        // changes (teleport, landing, entering a vehicle) snap above.
        const double limit = ride ? 32.0 : 18.0;
        const double keep = ride ? 0.78 : 0.70;
        eye = y + clampd((eye - y) * keep, -limit, limit);
        target = ty + clampd((target - ty) * keep, -limit, limit);
        const int next_y = int(std::lround(eye));
        if (next_y != y && !open_space(x, next_y, z, 32)) {
            eye = y;
            target = ty;
            return;
        }
        y = next_y;
        ty = int(std::lround(target));
    }
} g_chase;

// The driving orbit may sink to 256 units above a road. The sector floor
// does not include the HD bench backs, planters and railings on its verge.
// Keep the eye clear without rotating the steering view or moving the car.
// Round off the bottom of the orbit instead of snapping on a speed threshold.
void road_eye(int x, int& y, int z, int ground) {
    if (ground-y>=1088) return;
    int16_t origin=*reinterpret_cast<int16_t*>(g_base+tr1::RVA_CAMERA_ROOM);
    int16_t room=origin;
    int floor_y=0, ceiling_y=0;
    if (!open_space_room(x,y,z,0,room,&floor_y,&ceiling_y) || room!=origin) return;
    // Follow the chassis over slopes. Don't pick a new height from each
    // stair tread, roof or the other side of a drop behind the vehicle.
    const int base=ground+int(clampd(double(floor_y)-ground,-64,64));
    const double h=double(base)-y;
    if (h>=1024.) return;
    const double t=clampd((h-768.)/256.,0.,1.);
    const int lifted=base-int(std::lround(896.+128.*t*t));
    const int safe=lifted>ceiling_y+96 ? lifted : ceiling_y+96;
    if (safe<y && open_space_room(x,safe,z,48,room) && room==origin) y=safe;
}

void __fastcall lookat_hook(int x, int y, int z, int tx, int ty, int tz, int roll) {
    if (eng::three() && !eng::active_three()) {
        g_orig_lookat.third(x, y, z, tx, ty, tz, roll);
        return;
    }
    // A cut scene's camera is the scene's own. Neither game says so in the camera's type (it stays at "chase"), but their loops
    // ask from a place of their own.
    if (eng::offset_of(reinterpret_cast<uintptr_t>(_ReturnAddress())) == tr1::RVA_SCENE_LOOKAT_RET.rva()) {
        g_cross_ms = GetTickCount64();
        g_view_off = 0;
        g_cross_want = false;
        g_ray_valid = false;
        g_chase.valid = false;
        g_render_eye[0] = x, g_render_eye[1] = y, g_render_eye[2] = z;
        g_orig_lookat(x, y, z, tx, ty, tz, roll);
        return;
    }
    const int engine_eye[] = {x, y, z};
    const bool first_game = !eng::two() && !eng::three();   // Home, its town, the talks, the editor: only there
    const double pivot[3] = {double(tx), double(ty), double(tz)}; // before the shoulder transform shifts the target
    // A reset may come from a reload, outside LookAt. Resolve the next ordinary view's room afresh instead of
    // leaving the last orbit's room attached to the engine's chase position.
    if (!eng::three() && g_look_room_changed && !g_look_on) {
        __try {
            uint8_t* lara = tr1::lara_item();
            if (lara) {
                int16_t room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
                if (open_space_room(x, y, z, 0, room)) *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = room;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        g_look_room_changed = false;
    }
    g_cross_ms = GetTickCount64();
    if (!camera_mod.on) {
        g_view_off = 0;
        g_cross_want = false;
        g_ray_valid = false;
    } else {
        __try {
            transform(x, y, z, tx, ty, tz);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            camera_mod.on = false;
            g_ray_valid = false;
            log("camera: access violation while reading game memory; disabling");
        }
    }
    if (eng::three()) {
        // The native mouse orbit feeds transform. No Home look, vehicle, line or editor camera.
        g_render_eye[0] = x, g_render_eye[1] = y, g_render_eye[2] = z;
        g_orig_lookat.third(x, y, z, tx, ty, tz, roll);
        return;
    }
    bool looking = false;
    __try { looking = look_view(x, y, z, tx, ty, tz, pivot); }
    __except (EXCEPTION_EXECUTE_HANDLER) { camera_look_reset(); }
    const bool editor_cam = first_game && editor_camera(&x, &y, &z, &tx, &ty, &tz);   // (the editor's free camera over all)
    const bool quest_cam = editor_cam || (first_game && (film_home::camera(&x, &y, &z, &tx, &ty, &tz) || machines::eye(&x, &y, &z, &tx, &ty, &tz) || city::rooms_camera(&x, &y, &z, &tx, &ty, &tz) || city::bus_camera(&x, &y, &z, &tx, &ty, &tz) || quest_camera(&x, &y, &z, &tx, &ty, &tz) || city::playground::camera(x, y, z, tx, ty, tz)));
    const bool test_cam  = first_game && !editor_cam && apply_test_orbit_camera(&x, &y, &z, &tx, &ty, &tz);
    if (quest_cam || looking || test_cam) {   // a talk's or test orbit camera over the free look
        g_view_off = 0;
        g_cross_want = false;
        g_ray_valid = false;
    }
    __try {
        if (first_game && camera_mod.on && !quest_cam && !looking && !test_cam && g_blend == 0 && g_arm == 0 &&
            *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0 &&
            *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE) == 0 &&
            !(g_kick_amp > 0 && g_cross_ms - g_kick_ms < kKickMs) && gate(tx, tz)) {
            const uint8_t* item = tr1::lara_item();
            const bool ride = bike_riding();
            if (!ride && (*reinterpret_cast<const uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE))
                g_chase.valid = false;
            else
                g_chase.update(x, y, z, ty, *reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_Y), ride);
        } else g_chase.valid = false;
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_chase.valid = false; }
    // Vehicle motion belongs to the chase view only. Keep AlterFOV and
    // its interpolated game matrices untouched, including during handovers.
    {
        static stable::Lens lens;
        static stable::Arm arm;
        const bool veh_active = first_game && veh_rt::active_in_level();
        const auto cfx = veh_active ? veh_rt::snapshot_camera_fx() : veh_rt::VehicleCameraFx{};
        bool chase = false;
        __try {
            // The original roadster, motorbike and older traffic carriers
            // have no car FX packet. They still need the clearance filter.
            const bool driving = first_game && (cfx.active || bike_riding()) && !quest_cam && !looking && !test_cam &&
                *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0 &&
                *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE) == 0;
            chase = driving && gate(tx,tz);
            if (chase) {
                const auto* pos = reinterpret_cast<const int32_t*>(tr1::lara_item() + tr1::ITEM_POS_X);
                const double dx = double(x)-tx, dy = double(y)-ty, dz = double(z)-tz;
                const double k = arm.sample(pos[0],pos[1],pos[2],dx,dy,dz);
                if (k < 1.) {
                    const int ax = int(std::lround(tx+dx*k)), ay = int(std::lround(ty+dy*k));
                    const int az = int(std::lround(tz+dz*k));
                    int16_t room = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
                    if (open_space_room(ax,ay,az,32,room) &&
                        room == *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM)) {
                        x=ax; y=ay; z=az;
                    } else arm.valid=false;
                }
                road_eye(x,y,z,pos[1]);
            } else arm.valid=false;
            const bool car_lens = driving && veh_active && (cfx.active || lens.degrees > 0.f);
            const int now = car_lens ? *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_TIMER) : 0;
            stable::drive_scale().store(lens.sample(now,
                chase && cfx.active && cfx.hd_fov_enabled ? cfx.fov_delta_deg : 0.f, car_lens),
                                        std::memory_order_relaxed);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            arm.valid=false;
            lens = {};
            stable::drive_scale()=1.f;
        }
        if (veh_active) {
            if (chase && cfx.active && cfx.shake_enabled &&
                (cfx.shake_amp > 0.005f || cfx.shudder_amp > 0.005f)) {
                // Keep tyre/fire feedback below the 30 Hz simulation's Nyquist
                // limit. A stalled present must not change the shake phase.
                const double t = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_TIMER) * (2.0 * kPi / 30.0);
                const double s = static_cast<double>(cfx.shake_amp) * 6.0;
                const double sh = static_cast<double>(cfx.shudder_amp) * 8.0;
                const int jx = static_cast<int>(std::sin(t * 3.1) * s + std::sin(t * 5.3) * sh);
                const int jy = static_cast<int>(std::cos(t * 3.7) * s + std::cos(t * 6.7) * sh);
                const int jz = static_cast<int>(std::sin(t * 2.1 + 1.0) * s);
                x += jx; y += jy; z += jz;
                tx += jx / 2; ty += jy / 2; tz += jz / 2;
            }
        }
    }
    if (first_game && !editor_active() && !quest_cam && !test_cam) {
        city::eye(pivot, x, y, z, tx, ty, tz);
        if(!looking && *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)==0)door::clearance(x,y,z,tx,ty,tz); // DAGGER door
        if (g_ray_valid) { g_ray_o[0] = x; g_ray_o[1] = y; g_ray_o[2] = z; }      // the shot leaves from where the crosshair is seen from
    }
    if (!quest_cam && !test_cam && hook::link().camera) hook::link().camera(x,y,z,tx,ty,tz);
    if (testctl::camera_samples().load(std::memory_order_relaxed) > 0) {
        --testctl::camera_samples();
        const uint8_t* item = tr1::lara_item();
        if (item) {
            const auto* pos = reinterpret_cast<const int32_t*>(item + tr1::ITEM_POS_X);
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            if (bike_riding()) {
                log("driveview %d %.7f", *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_TIMER),
                    stable::drive_scale().load(std::memory_order_relaxed));
            }
            log("camtrace %lld %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                t.QuadPart, pos[0], pos[1], pos[2], engine_eye[0], engine_eye[1], engine_eye[2],
                int(pivot[0]), int(pivot[1]), int(pivot[2]), x, y, z, tx, ty, tz, int(int16_t(roll)),
                *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE), int(bike_riding()),
                int(quest_cam || looking || test_cam));
        }
    }
    g_render_eye[0]=x;
    g_render_eye[1]=y;
    g_render_eye[2]=z;
    g_orig_lookat(x, y, z, tx, ty, tz, roll);
}

bool g_hooked = false;

bool lookat_install() {
    if (g_hooked) return true;
    static const uint8_t expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_LOOKAT, expect, sizeof(expect), 5,
                            reinterpret_cast<void*>(&lookat_hook), &orig))
        return false;
    g_orig_lookat = reinterpret_cast<LookAtFn>(orig);
    eng::also(tr1::RVA_LOOKAT, reinterpret_cast<void*>(&lookat_hook), g_orig_lookat, "LookAt");
    g_hooked = true;
    return true;
}

double cfg_double(const wchar_t* key, const wchar_t* def, const wchar_t* section = L"camera") {
    wchar_t buf[24];
    cfg_str(section, key, def, buf, 24);
    return _wtof(buf);
}

bool camera_init() {
    gaze::init();
    if (!cfg_int(L"camera", L"enabled", 1)) return false;
    g_dist = cfg_double(L"distance", L"0.65");
    g_shoulder = cfg_double(L"shoulder", L"0.18");
    g_height = cfg_double(L"height", L"0");
    if (g_dist < 0.3) g_dist = 0.3;
    if (g_dist > 1.5) g_dist = 1.5;
    if (g_shoulder < 0.0) g_shoulder = 0.0;
    if (g_shoulder > 0.5) g_shoulder = 0.5;
    g_aim_back = clampd(cfg_double(L"back", L"400", L"aimmode"), 150.0, 1500.0);
    g_aim_back_min = clampd(cfg_double(L"back_min", L"200", L"aimmode"), 100.0, g_aim_back);
    g_aim_side = clampd(cfg_double(L"side", L"260", L"aimmode"), 0.0, 800.0);
    g_aim_up = clampd(cfg_double(L"up", L"64", L"aimmode"), -300.0, 400.0);
    g_screen_x = clampd(cfg_double(L"screen_x", L"0.22", L"aimmode"), 0.05, 0.5);
    g_blend_ms = clampd(cfg_double(L"blend_ms", L"250", L"aimmode"), 0.0, 2000.0);
    g_center_unarmed = cfg_int(L"camera", L"center_unarmed", 1) != 0;
    g_chase.valid = false;
    g_arm_init = false;
    g_blend = 0.0;
    g_last_ms = 0;
    g_side_init = false;
    g_diag_key = -1;
    wchar_t side[16];
    cfg_str(L"camera", L"side", L"left", side, 16);
    g_sign = (_wcsicmp(side, L"right") == 0) ? -1 : 1;

    if (!lookat_install()) {
        log("camera: LookAt hook not installed; camera mod unavailable");
        return false;
    }
    camera_mod.on = cfg_int(L"camera", L"default_on", 1) != 0;
    log("camera: hooked LookAt at +0x%X; distance=%.2f shoulder=%.2f%s height=%.0f side=%ls default_on=%d",
        tr1::RVA_LOOKAT.one, g_dist, g_shoulder, g_center_unarmed ? " (weapons out only)" : "", g_height, side,
        (int)camera_mod.on);
    log("camera: aiming over the shoulder: her upper body at %.2f of the screen width; back %.0f (min %.0f), side up "
        "to %.0f, up %.0f, blend %.0f ms", g_screen_x, g_aim_back, g_aim_back_min,
        g_aim_side, g_aim_up, g_blend_ms);
    return true;
}

}  // namespace

int aim_view_offset() { return g_view_off; }
bool camera_at_shoulder() { return g_blend > 0.0; }
bool camera_look_on() { return g_look_on; }
bool camera_hook_install() { return lookat_install(); }

void camera_look_pre() {
    if (!g_base) return;
    if (g_look_on) {
        uint8_t* iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        if (iface && (iface[tr1::IFACE_FLAGS] & 2) &&
            *reinterpret_cast<int32_t*>(iface + tr1::IFACE_SCHEME) != 3)
            *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW) = g_look_move_yaw;
    }
    if (!g_look_pose) return;
    // Remove only our last contribution before LaraControl calculates her own pose again.
    for (int i = 0; i < 4; ++i) {
        auto* p = reinterpret_cast<int16_t*>(tr1::lara_info() + kPoseOffsets[i]);
        if (*p == g_pose_written[i]) *p = g_pose_before[i];
    }
    g_look_pose = false;
}

void camera_look_reset() {
    camera_look_pre();
    g_look_on = false;
    g_look_ease = quest::LookEase();
    g_look_last = 0;
    for (int i = 0; i < kLookParts; ++i) g_look_start_off[i] = g_look_last_off[i] = g_look_release_off[i] = 0;
    g_look_fraction = 1;
    g_look_strength = g_look_start_strength = g_look_release_strength = 0;
    g_look_goal_yaw = 0;
    g_look_fallback = false;
    g_look_first = true;
    g_look_return_set = false;
    g_look_return_yaw = 0;
    input_camera_hold(false);
    wheel_camera_mouse(false);
}

void camera_look(double x, double y, double z, double seconds) {
    // Replacing a live look starts from the view already drawn, without a one-frame snap back to Lara.
    double previous[kLookParts];
    for (int i = 0; i < kLookParts; ++i) previous[i] = g_look_last_off[i];
    const double fraction = g_look_fraction, strength = g_look_strength;
    const bool replacing = g_look_on, fallback = g_look_fallback;
    const int16_t move_yaw = replacing ? g_look_move_yaw : *reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    camera_look_reset();
    for (int i = 0; i < kLookParts; ++i) g_look_start_off[i] = g_look_last_off[i] = previous[i];
    g_look_goal_yaw = previous[0];
    g_look_fraction = fraction;
    g_look_start_strength = g_look_strength = strength;
    g_look_fallback = fallback;
    g_look_first = !replacing;
    g_look_move_yaw = move_yaw;
    if (!lookat_install()) { log("quest: look unavailable: no LookAt hook"); return; }
    g_look_point[0] = x; g_look_point[1] = y; g_look_point[2] = z;
    g_look_ease.duration = seconds;
    g_look_on = true;
    g_look_last = GetTickCount64();
    input_camera_hold(true);
    wheel_camera_mouse(true);
    log("quest: look at %.2f %.2f %.0f for %.2f s (Lara stays in control)", x / 1024, z / 1024, y, seconds);
}

void camera_look_cancel() {
    if (!g_look_on || g_look_ease.release_age >= 0) return;
    for (int i = 0; i < kLookParts; ++i) g_look_release_off[i] = g_look_last_off[i];
    g_look_release_strength = g_look_strength;
    g_look_ease.cancel();
    log("quest: look ending early (0.5 s ease)");
}

// Deterministic time for the offline hook test, consumed by one LookAt call. No game caller.
void camera_look_test_step(double seconds) { g_look_test_dt = clampd(seconds, 0, 0.1); }

void camera_look_tick(bool busy) {
    if (!g_look_on || !g_base) return;
    uint8_t* lara = tr1::lara_item();
    if (!lara) { camera_look_reset(); return; }
    uint8_t* info = tr1::lara_info();
    const int gun = *reinterpret_cast<int16_t*>(info + tr1::INFO_GUN_STATUS);
    const int type = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TYPE);
    if (busy || gun != 0 || *reinterpret_cast<int16_t*>(info + tr1::INFO_WATER_STATUS) != 0 ||
        *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) <= 0 || (type != 0 && type != 3)) camera_look_cancel();
    input_camera_hold(true);
    wheel_camera_mouse(true);
    camera_look_pre();
    const double dx = g_look_point[0] - *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
    const double dy = g_look_point[1] - (*reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y) - 660);
    const double dz = g_look_point[2] - *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
    const double facing = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y) * kPi / 32768;
    const double yaw = wrap(std::atan2(dx, dz) - facing);
    // Behind her: let the pose return to neutral. Torso 15 degrees, head 50; pitch 35 degrees.
    const double front = std::fmax(0.0, std::fmin(1.0, (kPi / 2 - std::fabs(yaw)) / (kPi / 6)));
    const double weight = g_look_ease.weight() * front;
    const double torso = clampd(yaw * 0.2, -kPi / 12, kPi / 12);
    const double pitch = clampd(-std::atan2(dy, std::hypot(dx, dz)), -kPi * 35 / 180, kPi * 35 / 180);
    const double pose[4] = {clampd(yaw - torso, -kPi * 50 / 180, kPi * 50 / 180), pitch, torso, pitch * 0.15};
    for (int i = 0; i < 4; ++i) {
        auto* p = reinterpret_cast<int16_t*>(info + kPoseOffsets[i]);
        g_pose_before[i] = *p;
        // Blend with the engine pose so drawing weapons during an early release retains its aim.
        *p = static_cast<int16_t>(std::lround(*p + (pose[i] * 32768 / kPi - *p) * weight));
        g_pose_written[i] = *p;
    }
    g_look_pose = true;
}
void camera_kick(double strength) {
    static unsigned seed = 0x1234567u;
    seed = seed * 1103515245u + 12345u;
    g_kick_ms = GetTickCount64();
    g_kick_amp = 0.0075 * strength;   // about 0.43 degrees for a normal hit
    g_kick_side = (seed >> 16) & 1 ? 1.0 : -1.0;
}
bool aim_crosshair_wanted() { return g_cross_want && GetTickCount64() - g_cross_ms < 250; }
const int* camera_render_eye() {
    return g_hooked && g_cross_ms ? g_render_eye : nullptr;
}
bool aim_ray(double origin[3], double dir[3]) {
    if (!g_ray_valid || GetTickCount64() - g_cross_ms > 250) return false;
    for (int i = 0; i < 3; ++i) { origin[i] = g_ray_o[i]; dir[i] = g_ray_d[i]; }
    return true;
}

Mod camera_mod = {"camera", "Modern Camera (close, over-shoulder)", camera_init, nullptr, gaze::after, nullptr, false, false, BOTH_GAMES, true};

}  // namespace trmod
