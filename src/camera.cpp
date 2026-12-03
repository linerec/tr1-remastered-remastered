// Modern over-the-shoulder camera. Hooks LookAt (the single function every camera mode feeds the
// final view into) and, while the mod is on, adjusts what is drawn without touching the engine's
// own camera state (so collision/room/AI logic is unaffected):
//   * distance: the camera position is pulled toward the target along the camera->target line,
//     which was already collision-free, so it can't end up inside a wall;
//   * shoulder: the point the camera looks at is shifted sideways so Lara sits to one side of the
//     screen instead of in the middle.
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
//     to back_min) so the smaller shift still frames her the same; only in very tight spots is the view turned
//     for the rest (at most max_turn degrees, eased; past that she slides toward the middle);
//   * the framing uses the game's field of view (tan of half the vertical FOV at RVA_FOV_TAN) and the game window's
//     aspect ratio (menu.cpp).
// Published for the other mods: aim_view_offset() (yaw of the drawn view minus the camera->target line),
// aim_crosshair_wanted() (overlay thread) and aim_ray() (the crosshair ray, used by aimfire.cpp).
#include <cmath>
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

using LookAtFn = void(__fastcall*)(int, int, int, int, int, int, int);
using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFn = int(__fastcall*)(void*, int, int, int);
LookAtFn g_orig_lookat = nullptr;

double g_dist = 0.65;      // fraction of the original camera distance
double g_shoulder = 0.18;  // sideways shift of the look-at point, as a fraction of the distance
double g_height = 0.0;     // extra camera height in world units (positive = higher)
int g_sign = 1;            // +1: Lara on the left of the screen, -1: right
double g_aim_back = 400.0;      // aiming: camera this far behind the camera target (world units; Lara is 762 tall)
double g_aim_back_min = 200.0;  // ...but no closer than this when it comes in because the right side is cramped
double g_aim_side = 260.0;      // ...at most this far to the right
double g_aim_up = 64.0;         // ...and this much higher
double g_screen_x = 0.22;       // where her upper body sits across the screen (0 = left edge, 0.5 = middle)
double g_max_turn = 15.0 * 3.14159265358979323846 / 180.0;   // most the view may turn away from the mouse (rad)
double g_blend_ms = 250.0;      // time to move between the normal and the aiming camera
double g_blend = 0.0;           // 0 = normal, 1 = aiming
ULONGLONG g_last_ms = 0;
double g_dt = 0.0;              // ms since the previous drawn frame (capped)
double g_side_s = 0.0;          // sideways shift in use: shrinks at once near a wall, grows back smoothly
bool g_side_init = false;
double g_turn_s = 0.0;          // view turn in use (eased, so the aim never jumps)
int g_view_off = 0;             // yaw of the drawn view minus the camera->target line, last frame (65536 = 360 degrees)
volatile bool g_cross_want = false;   // read by the overlay thread
volatile ULONGLONG g_cross_ms = 0;
bool g_ray_valid = false;       // crosshair ray of the last frame (aim_ray)
double g_ray_o[3] = {0, 0, 0};
double g_ray_d[3] = {0, 0, 1};
int g_diag_key = -1;            // what the last "aiming view" log line said (-1: not aiming)
ULONGLONG g_kick_ms = 0;        // camera_kick(): when, how strong (radians) and which way sideways
double g_kick_amp = 0.0;
double g_kick_side = 1.0;
ULONGLONG g_shake_ms = 0;       // camera_shake(): start, length and strength (radians)
int g_shake_len = 0;
double g_shake_amp = 0.0;
unsigned g_shake_seed = 0x2468ACEu;
SRWLOCK g_view_lock = SRWLOCK_INIT;   // last_view(): the view handed to the game's LookAt last frame
double g_view_eye[3] = {0, 0, 0}, g_view_at[3] = {0, 0, 1};
ULONGLONG g_view_ms = 0;
ULONGLONG g_diag_ms = 0;

constexpr double kPi = 3.14159265358979323846;
constexpr double kWallGap = 96.0;   // the aiming camera stays this far from walls on its right
constexpr double kGrowMs = 300.0;   // time for the sideways shift to grow back to full after a wall
constexpr double kTurnRate = 90.0 * kPi / 180.0 / 1000.0;   // how fast that view turn may change (rad per ms)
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
bool open_space(double x, double y, double z, int margin) {
    auto get_floor = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR);
    auto get_height = reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT);
    auto get_ceiling = reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_CEILING);
    auto* height_type = reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    auto* trigger_index = reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t saved_type = *height_type;
    uint16_t* const saved_trigger = *trigger_index;
    int16_t room = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
    const int ix = static_cast<int>(x), iy = static_cast<int>(y), iz = static_cast<int>(z);
    void* floor = get_floor(ix, iy, iz, &room);
    bool ok = false;
    if (floor) {
        const int h = get_height(floor, ix, iy, iz);
        const int c = get_ceiling(floor, ix, iy, iz);
        ok = h != tr1::NO_HEIGHT && iy < h - margin && iy > c + margin;
    }
    *height_type = saved_type;
    *trigger_index = saved_trigger;
    return ok;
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

// Yaw for a view pitched like the camera line (horizontal part hn, vertical part uy, no roll) that shows the point
// at d (from the camera) at -sign*tan_a across the screen (in tan units: 0 = centre, +-tan_w = the edges). The
// screen x of a point is (d.R)/(d.F) with F = (sin(yaw) hn, uy, cos(yaw) hn) and R = (cos(yaw), 0, -sin(yaw)); with
// th = (yaw of d) - yaw that is  rho sin(th) = -sign tan_a (hn rho cos(th) + uy dy). Of the two solutions the one
// in front of the camera and nearest `hint` is used; `hint` is also the answer when there is none.
double frame_yaw(const double d[3], double hn, double uy, double tan_a, double hint) {
    const double rho = std::sqrt(d[0] * d[0] + d[2] * d[2]);
    if (rho < 1.0) return hint;
    const double phi = std::atan2(d[0], d[2]);
    const double A = rho, B = g_sign * tan_a * hn * rho, C = -g_sign * tan_a * uy * d[1];
    const double M = std::sqrt(A * A + B * B);
    if (std::fabs(C) > M) return hint;
    const double beta = std::atan2(B, A), r = std::asin(C / M);
    const double cands[2] = {r - beta, kPi - r - beta};
    double best = hint, best_err = 1e9;
    for (double th : cands) {
        th = wrap(th);
        if (std::cos(th) <= 0.0) continue;   // behind the camera
        const double yaw = wrap(phi - th);
        const double err = std::fabs(wrap(yaw - hint));
        if (err < best_err) { best_err = err; best = yaw; }
    }
    return best;
}

// One log line when aiming starts and whenever the framing changes noticeably (cramped side, turned view).
void diag_aim(double screen_x, double tan_w, double back, double side, double want, double lift, double turn) {
    const int key = static_cast<int>(side / 40.0) * 10000 + static_cast<int>(back / 40.0) * 100 +
                    static_cast<int>(std::fabs(turn) * 180.0 / kPi / 3.0);
    const ULONGLONG now = GetTickCount64();
    if (key == g_diag_key || (g_diag_key != -1 && now - g_diag_ms < 500)) return;
    g_diag_key = key;
    g_diag_ms = now;
    log("camera: aiming view: her upper body at %.2f of the screen width (view %.0f deg across); camera %.0f back, "
        "%.0f right (wanted %.0f), %.0f up, view turned %.1f deg",
        screen_x, 2.0 * std::atan(tan_w) * 180.0 / kPi, back, side, want, -lift, turn * 180.0 / kPi);
}

void transform(int& x, int& y, int& z, int& tx, int& ty, int& tz) {
    const double b = aim_blend();
    g_view_off = 0;
    g_cross_want = false;
    g_ray_valid = false;
    if (b <= 0.0) { g_side_init = false; g_diag_key = -1; }
    if (!gate(tx, tz)) return;
    const double cx = x, cy = y, cz = z;      // engine camera
    const double gx = tx, gy = ty, gz = tz;   // engine camera target (her upper body)

    // Normal modern camera: pulled in, look-at shifted to the right.
    const double nx = gx + (cx - gx) * g_dist, ny = gy + (cy - gy) * g_dist - g_height, nz = gz + (cz - gz) * g_dist;
    double lx = gx, ly = gy, lz = gz;
    {
        const double vx = gx - nx, vz = gz - nz;
        const double hlen = std::sqrt(vx * vx + vz * vz);
        if (hlen >= 1.0) {
            const double dist3 = std::sqrt(vx * vx + (gy - ny) * (gy - ny) + vz * vz);
            const double s = g_sign * g_shoulder * dist3;
            lx += vz / hlen * s;   // right vector = (vz, -vx) / hlen
            lz += -vx / hlen * s;
        }
    }
    double fx = nx, fy = ny, fz = nz, fl_x = lx, fl_y = ly, fl_z = lz;   // final camera and look-at

    if (b > 0.0) {
        // Aiming: over the shoulder, looking parallel to the engine's camera line.
        double ux = gx - cx, uy = gy - cy, uz = gz - cz;
        const double len = std::sqrt(ux * ux + uy * uy + uz * uz);
        const double h = std::sqrt(ux * ux + uz * uz);
        if (len >= 1.0 && h >= 1.0) {
            ux /= len; uy /= len; uz /= len;                              // unit camera line
            const double hn = h / len;                                   // its horizontal part
            const double rx = uz / hn * g_sign, rz = -ux / hn * g_sign;  // horizontal unit vector to the right
            const double tan_w = tan_half_width();
            const double tan_a = std::fmax(0.0, (1.0 - 2.0 * g_screen_x) * tan_w);   // her angle off the centre
            const double back_max = std::fmin(g_aim_back, len * 0.9);
            const double back_min = std::fmin(g_aim_back_min, back_max);
            double p[3] = {gx - ux * back_max, gy - uy * back_max, gz - uz * back_max};   // on the camera line
            const double up[3] = {0.0, -g_aim_up, 0.0};                                   // engine y grows downward
            const double lift = up[1] * clear_fraction(p, up);
            p[1] += lift;
            // Looking parallel to the line from p, her upper body shows at side/depth across the screen, where depth
            // = back - lift*uy (the lift moves the camera along the view too when the line slopes).
            const double e = -lift * uy;
            const double depth_max = back_max + e;
            const double want = std::fmin(g_aim_side, depth_max * tan_a);   // the shift that gives the framing
            const double ratio = depth_max > 1.0 ? want / depth_max : 0.0;  // side/depth that keeps it
            double avail = clear_side(p, rx, rz, want);
            if (avail < want && ratio > 0.0) {
                // Cramped on the right: closer in, a smaller shift frames her the same. Probe again from there.
                const double b2 = clampd(avail / ratio - e, back_min, back_max);
                const double q[3] = {gx - ux * b2, gy - uy * b2 + lift, gz - uz * b2};
                avail = clear_side(q, rx, rz, std::fmin(want, (b2 + e) * ratio));
            }
            const bool first = !g_side_init;   // first aiming frame: no easing
            if (first || avail < g_side_s) g_side_s = avail;   // a wall: at once
            else g_side_s = std::fmin(avail, g_side_s + want * g_dt / kGrowMs);
            g_side_init = true;
            const double back = ratio > 0.0 ? clampd(g_side_s / ratio - e, back_min, back_max) : back_max;
            p[0] = gx - ux * back + rx * g_side_s;
            p[1] = gy - uy * back + lift;
            p[2] = gz - uz * back + rz * g_side_s;
            // Turn the view for whatever framing the shift could not give (very tight spots, or `side` set small).
            // In the open this is 0: the view stays parallel to the camera line, i.e. exactly where the mouse points.
            const double line_yaw = yaw_of(ux, uz);
            const double dg[3] = {gx - p[0], gy - p[1], gz - p[2]};
            // Capped at max_turn (past that she slides toward the middle instead) and eased.
            const double turn_want = clampd(wrap(frame_yaw(dg, hn, uy, tan_a, line_yaw) - line_yaw), -g_max_turn,
                                            g_max_turn);
            if (first) g_turn_s = turn_want;
            else g_turn_s += clampd(turn_want - g_turn_s, -kTurnRate * g_dt, kTurnRate * g_dt);
            const double turn = g_turn_s;
            const double yaw = line_yaw + turn;
            const double vx = std::sin(yaw) * hn, vz = std::cos(yaw) * hn;
            const double ax = p[0] + vx * 1024.0, ay = p[1] + uy * 1024.0, az = p[2] + vz * 1024.0;
            fx += (p[0] - fx) * b; fy += (p[1] - fy) * b; fz += (p[2] - fz) * b;
            fl_x += (ax - fl_x) * b; fl_y += (ay - fl_y) * b; fl_z += (az - fl_z) * b;
            if (b >= 1.0) {
                const double dr = dg[0] * std::cos(yaw) - dg[2] * std::sin(yaw);
                const double df = (dg[0] * std::sin(yaw) + dg[2] * std::cos(yaw)) * hn + dg[1] * uy;
                const double sx = df > 1.0 ? 0.5 + 0.5 * dr / df / tan_w : 0.5;
                diag_aim(sx, tan_w, back, g_side_s, want, lift, turn);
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

    // Hit kick (hitfx) and explosion shake (superweapon): the drawn view jolts / trembles, then settles. Only what is
    // drawn moves; the aim ray and her facing above come from the steady view.
    const ULONGLONG now = GetTickCount64();
    const double age = static_cast<double>(now - g_kick_ms);
    double up_off = 0.0, side_off = 0.0;
    if (g_kick_amp > 0.0 && age < kKickMs) {
        const double k = (1.0 - age / kKickMs) * (1.0 - age / kKickMs);
        up_off += g_kick_amp * k;
        side_off += g_kick_amp * 0.45 * g_kick_side * k;
    }
    const double sage = static_cast<double>(now - g_shake_ms);
    if (g_shake_amp > 0.0 && g_shake_len > 0 && sage < g_shake_len) {
        const double k = 1.0 - sage / g_shake_len;
        g_shake_seed = g_shake_seed * 1103515245u + 12345u;
        const double r1 = ((g_shake_seed >> 16) & 0x7FFF) / 16383.5 - 1.0;
        g_shake_seed = g_shake_seed * 1103515245u + 12345u;
        const double r2 = ((g_shake_seed >> 16) & 0x7FFF) / 16383.5 - 1.0;
        up_off += g_shake_amp * k * r1;
        side_off += g_shake_amp * k * r2;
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

void __fastcall lookat_hook(int x, int y, int z, int tx, int ty, int tz, int roll) {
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
    AcquireSRWLockExclusive(&g_view_lock);
    g_view_eye[0] = x; g_view_eye[1] = y; g_view_eye[2] = z;
    g_view_at[0] = tx; g_view_at[1] = ty; g_view_at[2] = tz;
    g_view_ms = GetTickCount64();
    ReleaseSRWLockExclusive(&g_view_lock);
    superweapon_capture();   // her hands, for the super weapon model
    g_orig_lookat(x, y, z, tx, ty, tz, roll);
}

double cfg_double(const wchar_t* key, const wchar_t* def, const wchar_t* section = L"camera") {
    wchar_t buf[24];
    cfg_str(section, key, def, buf, 24);
    return _wtof(buf);
}

bool camera_init() {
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
    g_max_turn = clampd(cfg_double(L"max_turn", L"15", L"aimmode"), 0.0, 45.0) * kPi / 180.0;
    g_blend_ms = clampd(cfg_double(L"blend_ms", L"250", L"aimmode"), 0.0, 2000.0);
    g_blend = 0.0;
    g_last_ms = 0;
    g_side_init = false;
    g_diag_key = -1;
    wchar_t side[16];
    cfg_str(L"camera", L"side", L"left", side, 16);
    g_sign = (_wcsicmp(side, L"right") == 0) ? -1 : 1;

    static const uint8_t expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_LOOKAT, expect, sizeof(expect), 5,
                            reinterpret_cast<void*>(&lookat_hook), &orig)) {
        log("camera: LookAt hook not installed; camera mod unavailable");
        return false;
    }
    g_orig_lookat = reinterpret_cast<LookAtFn>(orig);
    camera_mod.on = cfg_int(L"camera", L"default_on", 0) != 0;
    log("camera: hooked LookAt at +0x%X; distance=%.2f shoulder=%.2f height=%.0f side=%ls default_on=%d",
        tr1::RVA_LOOKAT, g_dist, g_shoulder, g_height, side, (int)camera_mod.on);
    log("camera: aiming over the shoulder: her upper body at %.2f of the screen width; back %.0f (min %.0f), side up "
        "to %.0f, up %.0f, view turn up to %.0f deg near walls, blend %.0f ms", g_screen_x, g_aim_back, g_aim_back_min,
        g_aim_side, g_aim_up, g_max_turn * 180.0 / kPi, g_blend_ms);
    return true;
}

}  // namespace

int aim_view_offset() { return g_view_off; }
void camera_shake(double strength, int ms) {
    const ULONGLONG now = GetTickCount64();
    // a stronger shake replaces a weaker one still running
    const double left = g_shake_len > 0 && now - g_shake_ms < static_cast<ULONGLONG>(g_shake_len)
                            ? g_shake_amp * (1.0 - static_cast<double>(now - g_shake_ms) / g_shake_len) : 0.0;
    const double amp = 0.006 * strength;
    if (amp < left) return;
    g_shake_ms = now;
    g_shake_len = ms;
    g_shake_amp = amp;
}
bool last_view(double eye[3], double at[3]) {
    AcquireSRWLockShared(&g_view_lock);
    const bool ok = g_view_ms != 0 && GetTickCount64() - g_view_ms < 500;
    for (int i = 0; i < 3; ++i) { eye[i] = g_view_eye[i]; at[i] = g_view_at[i]; }
    ReleaseSRWLockShared(&g_view_lock);
    return ok;
}
void camera_kick(double strength) {
    static unsigned seed = 0x1234567u;
    seed = seed * 1103515245u + 12345u;
    g_kick_ms = GetTickCount64();
    g_kick_amp = 0.0075 * strength;   // about 0.43 degrees for a normal hit
    g_kick_side = (seed >> 16) & 1 ? 1.0 : -1.0;
}
bool aim_crosshair_wanted() { return g_cross_want && GetTickCount64() - g_cross_ms < 250; }
bool aim_ray(double origin[3], double dir[3]) {
    if (!g_ray_valid || GetTickCount64() - g_cross_ms > 250) return false;
    for (int i = 0; i < 3; ++i) { origin[i] = g_ray_o[i]; dir[i] = g_ray_d[i]; }
    return true;
}

Mod camera_mod = {"camera", "Modern Camera (close, over-shoulder)", camera_init, nullptr, nullptr, nullptr, false, false};

}  // namespace trmod
