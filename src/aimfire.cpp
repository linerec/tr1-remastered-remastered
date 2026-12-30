// Modern aiming for the aim mode ([aimmode] modern_aim=1): the crosshair decides where she aims and what she can
// hit, as in current third-person shooters. No lock-on pulls her arms to an enemy any more.
//
// How the engine shoots (tomb1_orig.dll, D; see game_tr1.h): each tick the pistol / shotgun code asks LaraTargetInfo
// (and LaraGetNewTarget when there is no target) for lara.target, the target angles and the arm locks, turns the arms
// toward the target angles, and FireWeapon casts a ray from her gun along the arm angles plus a random spread and
// tests it against lara.target's spheres only. So in aim mode both functions are replaced:
//   * target: every tick, the living enemy closest (by angle) to the crosshair ray, inside `pick_cone` degrees or
//     within `pick_radius` units of the ray, that her gun can see (the engine's own LOS test);
//   * aim point: the crosshair ray at that enemy's depth, pulled toward the enemy's centre by the aim assist
//     ("bullet magnetism", as console shooters do it): fully when the centre is within `assist` degrees of the
//     crosshair or the crosshair line passes within `assist_radius` units of it, fading out by `assist_fade` degrees
//     / twice the radius. Further off, the shot goes exactly along the crosshair and misses unless it is on the
//     enemy. With no enemy it is where the crosshair ray hits the level (engine LOS from the camera);
//   * the arms always lock onto that aim point, so they point at the crosshair and FireWeapon only hits when the
//     crosshair is really on the enemy.
//   * close range: an enemy right next to her sits well off the crosshair line (the camera is behind her shoulder),
//     so the assist radius and the pick radius grow with how close it is, up to x(1 + close_assist) at one floor
//     tile and less, back to normal from three tiles on.
// The crosshair ray comes from camera.cpp (aim_ray, last drawn frame). Outside aim mode the originals run.
// lara.target is only needed inside the tick (FireWeapon runs in LaraGun); post() clears it again, because the
// combat camera (0x7D880) turns the camera toward lara.target + target_angles whenever it is set, which would
// be a lock-on through the camera (and a slow drift by the convergence angle).
#include <cmath>
#include <cstdlib>

#include "city_gunplay.h" // GUNS
#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

struct GameVector {
    int32_t x, y, z;
    int16_t room;
    int16_t pad;
};
using WinfoFn = void(__fastcall*)(int16_t*);
using LosFn = int(__fastcall*)(GameVector*, GameVector*);
using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using TargetPosFn = void(__fastcall*)(uint8_t*, GameVector*);
using AnglesFn = void(__fastcall*)(int, int, int, int16_t*);

eng::Orig<WinfoFn> g_orig_info, g_orig_new;
bool g_cfg = true;
double g_assist = 0.0698;      // radians (4 degrees): full pull to the enemy's centre inside this
double g_assist_fade = 0.1396; // radians (8 degrees): no pull from here on
double g_assist_radius = 120.0;// world units: full pull when the crosshair line passes this close to the centre
double g_cone = 0.1745;        // radians (10 degrees)
double g_pick_radius = 320.0;  // world units from the ray (big enemies up close)
double g_conv_min = 2048.0;    // world units: nearest aim point along the crosshair ray when no enemy is under it
double g_close = 2.0;          // close range: radii grow by up to this much extra (x3 at one floor tile), 0 = off
int g_logged = 0;
uint8_t* g_last_target = nullptr;
bool g_ran = false;            // the modern aiming ran this tick: clear lara.target in post()

constexpr double kPi = 3.14159265358979323846;
constexpr double kFar = 20480.0;   // FireWeapon's own range for a miss

bool ray(double o[3], double d[3]) { return g_cfg && aim_mode_now() && aim_ray(o, d); }

// Engine line of sight, the way LaraTargetInfo does it. `to` is clipped to the first wall/floor hit. True when clear.
bool los(GameVector from, GameVector* to) {
    auto xlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_XLOS);
    auto zlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_ZLOS);
    auto clip = reinterpret_cast<LosFn>(g_base + tr1::RVA_CLIP_TARGET);
    auto get_floor = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR);
    int l1, l2;
    if (std::abs(to->x - from.x) < std::abs(to->z - from.z)) {
        l1 = xlos(&from, to);
        l2 = zlos(&from, to);
    } else {
        l1 = zlos(&from, to);
        l2 = xlos(&from, to);
    }
    if (l2 == 0) return false;
    get_floor(to->x, to->y, to->z, &to->room);
    return clip(&from, to) != 0 && l1 == 1 && l2 == 1;
}

GameVector gun_point(uint8_t* lara) {
    GameVector g;
    g.x = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
    g.y = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y) - tr1::GUN_HEIGHT;
    g.z = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
    g.room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
    g.pad = 0;
    return g;
}

struct OnRay { double along, perp, angle; };
OnRay relate(const double o[3], const double d[3], const GameVector& p) {
    const double vx = p.x - o[0], vy = p.y - o[1], vz = p.z - o[2];
    const double len = std::sqrt(vx * vx + vy * vy + vz * vz);
    const double along = vx * d[0] + vy * d[1] + vz * d[2];
    const double px = vx - d[0] * along, py = vy - d[1] * along, pz = vz - d[2] * along;
    OnRay r;
    r.along = along;
    r.perp = std::sqrt(px * px + py * py + pz * pz);
    r.angle = len > 1.0 ? std::acos(std::fmax(-1.0, std::fmin(1.0, along / len))) : kPi;
    return r;
}

// Close range: an enemy right next to her sits well off the crosshair line (the camera is behind her shoulder), so
// the radii grow with how close it is: x(1 + close_assist) at one floor tile or less, x1 from three tiles on.
double close_scale(double dist) {
    if (g_close <= 0.0) return 1.0;
    double f = (3072.0 - dist) / 2048.0;
    f = f < 0.0 ? 0.0 : (f > 1.0 ? 1.0 : f);
    return 1.0 + g_close * f;
}

// How strongly the aim is pulled to an enemy's centre: 1 inside `assist` degrees or `assist_radius` units of the
// crosshair line, fading to 0 at `assist_fade` degrees / twice the radius. `scale` widens the radius (close_scale).
double assist_pull(const OnRay& r, double scale) {
    double by_angle = r.angle <= g_assist ? 1.0 : 0.0;
    if (g_assist_fade > g_assist) by_angle = (g_assist_fade - r.angle) / (g_assist_fade - g_assist);
    double by_dist = 0.0;
    const double radius = g_assist_radius * scale;
    if (radius > 0.0) by_dist = (2.0 * radius - r.perp) / radius;
    const double p = by_angle > by_dist ? by_angle : by_dist;
    return p < 0.0 ? 0.0 : (p > 1.0 ? 1.0 : p);
}

// Calls f(item) for whoever may be aimed at: in the first game whatever is active, in the second whoever holds a creature's slot
// (game_tr2.h), as either game's own auto-aim does.
template <class F> void each_candidate(uint8_t* items, F f) {
    if (eng::two()) {
        const uint8_t* slot = *reinterpret_cast<uint8_t**>(eng::state().base + ::tr2::RVA_CREATURES_PTR);
        for (int i = 0; slot && i < ::tr2::CREATURE_SLOTS; ++i, slot += ::tr2::CREATURE_STRIDE) {
            const int16_t n = *reinterpret_cast<const int16_t*>(slot + ::tr2::CREATURE_ITEM);
            if (n >= 0) f(items + static_cast<size_t>(n) * tr1::ITEM_STRIDE);
        }
        return;
    }
    int guard = 0;
    for (int16_t n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_NEXT_ITEM_ACTIVE); n != -1 && guard < 1024; ++guard) {
        uint8_t* it = items + static_cast<size_t>(n) * tr1::ITEM_STRIDE;
        n = *reinterpret_cast<int16_t*>(it + tr1::ITEM_NEXT_ACTIVE);
        f(it);
    }
}

// lara.target = the enemy the crosshair is on (or nearest to), or none.
void pick_target(const int16_t* winfo, const double o[3], const double d[3]) {
    uint8_t* lara = tr1::lara_item();
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    auto target_pos = reinterpret_cast<TargetPosFn>(g_base + tr1::RVA_TARGET_POS);
    const int32_t range = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(winfo) + tr1::WI_TARGET_DIST);
    const GameVector gun = gun_point(lara);
    uint8_t* best = nullptr;
    double best_angle = 1e9;
    each_candidate(items, [&](uint8_t* it) {
        if (it == lara || *reinterpret_cast<int16_t*>(it + tr1::ITEM_HITPOINTS) <= 0) return;
        const double ex = static_cast<double>(*reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_X)) - gun.x;
        const double ey = static_cast<double>(*reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Y)) - gun.y;
        const double ez = static_cast<double>(*reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Z)) - gun.z;
        const double dist2 = ex * ex + ey * ey + ez * ez;
        if (dist2 > static_cast<double>(range) * range) return;
        GameVector tp;
        target_pos(it, &tp);
        const OnRay r = relate(o, d, tp);
        const double pick_radius = g_pick_radius * close_scale(std::sqrt(dist2));
        if (r.along <= 0.0 || !(r.angle <= g_cone || r.perp <= pick_radius) || r.angle >= best_angle) return;
        GameVector to = tp;
        if (!los(gun, &to)) return;
        best = it;
        best_angle = r.angle;
    });
    *reinterpret_cast<uint8_t**>(tr1::lara_info() + tr1::INFO_TARGET) = best;
    if (best != g_last_target) {
        g_last_target = best;
        if (g_logged++ < 200) {
            if (best) log("aimfire: target item %d, %.1f deg off the crosshair",
                          static_cast<int>((best - items) / tr1::ITEM_STRIDE), best_angle * 180.0 / kPi);
            else log("aimfire: no target under the crosshair");
        }
    }
}

void lock_arms(const int16_t*, double, double, double);
// Target angles and arm locks toward the crosshair aim point.
void aim_at_crosshair(const int16_t* winfo, const double o[3], const double d[3]) {
    uint8_t* lara = tr1::lara_item();
    uint8_t* info = tr1::lara_info();
    uint8_t* target = *reinterpret_cast<uint8_t**>(info + tr1::INFO_TARGET);
    const GameVector gun = gun_point(lara);
    double ax, ay, az;
    if (target) {
        GameVector tp;
        reinterpret_cast<TargetPosFn>(g_base + tr1::RVA_TARGET_POS)(target, &tp);
        const OnRay r = relate(o, d, tp);
        const double gx = tp.x - gun.x, gy = tp.y - gun.y, gz = tp.z - gun.z;
        const double pull = assist_pull(r, close_scale(std::sqrt(gx * gx + gy * gy + gz * gz)));
        // the crosshair line at the enemy's depth, pulled toward its centre by the assist
        const double px = o[0] + d[0] * r.along, py = o[1] + d[1] * r.along, pz = o[2] + d[2] * r.along;
        ax = px + (tp.x - px) * pull; ay = py + (tp.y - py) * pull; az = pz + (tp.z - pz) * pull;
    } else {                                 // where the crosshair meets the level
        GameVector from;
        from.x = static_cast<int32_t>(o[0]); from.y = static_cast<int32_t>(o[1]); from.z = static_cast<int32_t>(o[2]);
        from.room = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
        from.pad = 0;
        reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(from.x, from.y, from.z, &from.room);
        GameVector to = from;
        to.x = static_cast<int32_t>(o[0] + d[0] * kFar);
        to.y = static_cast<int32_t>(o[1] + d[1] * kFar);
        to.z = static_cast<int32_t>(o[2] + d[2] * kFar);
        los(from, &to);
        // Never converge on a point closer than converge_min to the camera (a wall right next to her, or one the
        // camera is pressed against): the arms would swing far to the side, or even backwards. Further away the
        // angle is only a few degrees and barely changes as the crosshair passes over things.
        double t = (to.x - o[0]) * d[0] + (to.y - o[1]) * d[1] + (to.z - o[2]) * d[2];
        if (t < g_conv_min) t = g_conv_min;
        ax = o[0] + d[0] * t; ay = o[1] + d[1] * t; az = o[2] + d[2] * t;
    }
    lock_arms(winfo, ax, ay, az);
}
void lock_arms(const int16_t* winfo, double ax, double ay, double az) { // GUNS
    auto* lara=tr1::lara_item();
    auto* info=tr1::lara_info();
    const auto gun=gun_point(lara);
    int16_t ang[2] = {0, 0};
    reinterpret_cast<AnglesFn>(g_base + tr1::RVA_VECTOR_ANGLES)(static_cast<int>(ax - gun.x), static_cast<int>(ay - gun.y),
                                                               static_cast<int>(az - gun.z), ang);
    const int16_t yaw = static_cast<int16_t>(ang[0] - *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y));
    const int16_t pitch = static_cast<int16_t>(ang[1] - *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_X));
    auto* ta = reinterpret_cast<int16_t*>(info + tr1::INFO_TARGET_ANGLES);
    ta[0] = yaw;
    ta[1] = pitch;
    // Lock an arm while the aim point is inside that arm's reach (left arm angles winfo[4..7], right [8..11]).
    const bool left = winfo[4] <= yaw && yaw <= winfo[5] && winfo[6] <= pitch && pitch <= winfo[7];
    const bool right = winfo[8] <= yaw && yaw <= winfo[9] && winfo[10] <= pitch && pitch <= winfo[11];
    *reinterpret_cast<int16_t*>(info + tr1::INFO_LEFT_ARM_LOCK) = left ? 1 : 0;
    *reinterpret_cast<int16_t*>(info + tr1::INFO_RIGHT_ARM_LOCK) = right ? 1 : 0;
}

bool modern(int16_t* winfo) {
    double o[3], d[3];
    __try {
        float p[3]; // GUNS: the town's people have no engine ITEM
        if (fight::aim(p)) {
            *reinterpret_cast<uint8_t**>(tr1::lara_info()+tr1::INFO_TARGET)=nullptr;
            lock_arms(winfo,p[0],p[1],p[2]);
            return true;
        }
        if (!ray(o,d)) return false;
        pick_target(winfo, o, d);
        aim_at_crosshair(winfo, o, d);
        g_ran = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_cfg = false;
        log("aimfire: access violation; modern aiming off, the game's own targeting is back");
        return false;
    }
}

void __fastcall target_info_hook(int16_t* winfo) {
    if (!modern(winfo)) g_orig_info(winfo);
}
void __fastcall new_target_hook(int16_t* winfo) {
    if (!modern(winfo)) g_orig_new(winfo);
}

double deg(const wchar_t* key, const wchar_t* def, double lo, double hi) {
    wchar_t buf[24];
    cfg_str(L"aimmode", key, def, buf, 24);
    double v = _wtof(buf);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

void aimfire_post() {
    if (!g_ran) return;
    g_ran = false;
    __try {
        *reinterpret_cast<uint8_t**>(tr1::lara_info() + tr1::INFO_TARGET) = nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

bool aimfire_init() {
    g_cfg = cfg_int(L"aimmode", L"enabled", 1) != 0 && cfg_int(L"aimmode", L"modern_aim", 1) != 0;
    const double assist = deg(L"assist", L"4", 0.0, 20.0);
    const double fade = deg(L"assist_fade", L"8", assist, 30.0);
    double cone = deg(L"pick_cone", L"10", 1.0, 45.0);
    if (cone < fade) cone = fade;   // an enemy the assist could pull to must be pickable
    g_assist = assist * kPi / 180.0;
    g_assist_fade = fade * kPi / 180.0;
    g_assist_radius = deg(L"assist_radius", L"120", 0.0, 1024.0);
    g_cone = cone * kPi / 180.0;
    g_pick_radius = deg(L"pick_radius", L"320", 0.0, 2048.0);
    if (g_pick_radius < 2.0 * g_assist_radius) g_pick_radius = 2.0 * g_assist_radius;
    g_conv_min = deg(L"converge_min", L"2048", 0.0, 8192.0);
    g_close = deg(L"close_assist", L"2", 0.0, 6.0);
    if (!g_orig_info) {
        static const uint8_t info_bytes[7] = {0x40, 0x55, 0x41, 0x55, 0x48, 0x8B, 0xEC};   // push rbp; push r13; mov rbp,rsp
        static const uint8_t new_bytes[5] = {0x48, 0x89, 0x4C, 0x24, 0x08};                // mov [rsp+8],rcx
        void* o1 = nullptr;
        void* o2 = nullptr;
        if (!install_entry_hook(g_base + tr1::RVA_TARGET_INFO, info_bytes, sizeof(info_bytes), 7,
                                reinterpret_cast<void*>(&target_info_hook), &o1)) {
            log("aimfire: TargetInfo hook not installed; modern aiming unavailable");
            return false;
        }
        g_orig_info = reinterpret_cast<WinfoFn>(o1);
        eng::also(tr1::RVA_TARGET_INFO, reinterpret_cast<void*>(&target_info_hook), g_orig_info, "LaraTargetInfo");
        if (!install_entry_hook(g_base + tr1::RVA_GET_NEW_TARGET, new_bytes, sizeof(new_bytes), 5,
                                reinterpret_cast<void*>(&new_target_hook), &o2)) {
            log("aimfire: GetNewTarget hook not installed; modern aiming unavailable");
            g_cfg = false;   // the TargetInfo hook stays in place but calls its original
            return false;
        }
        g_orig_new = reinterpret_cast<WinfoFn>(o2);
        eng::also(tr1::RVA_GET_NEW_TARGET, reinterpret_cast<void*>(&new_target_hook), g_orig_new, "LaraGetNewTarget");
    }
    aimfire_mod.on = true;
    log("aimfire: modern aiming in aim mode: assist full within %.1f deg / %.0f units, fading out by %.1f deg / %.0f units; "
        "pick cone %.0f deg / %.0f units; aim point at least %.0f units out; close range radii up to x%.1f",
        assist, g_assist_radius, fade, 2.0 * g_assist_radius, cone, g_pick_radius, g_conv_min, 1.0 + g_close);
    return true;
}

}  // namespace

// No menu entry (label nullptr): part of the aim mode, switched with [aimmode] modern_aim.
Mod aimfire_mod = {"aimfire", nullptr, aimfire_init, nullptr, aimfire_post, nullptr, true, false, BOTH_ON_FOOT};

}  // namespace trmod
