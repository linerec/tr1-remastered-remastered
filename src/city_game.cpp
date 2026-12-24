// See city_game.h.
#include "city_game.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

#include "city_bus.h"
#include "city_cars.h"
#include "city_crowd_play.h"
#include "city_gl.h"
#include "city_hurt.h"
#include "city_life.h"
#include "city_moves.h"
#include "city_mind_play.h"
#include "city_nods.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_sound.h"
#include "city_tops.h"
#include "city_twos.h"
#include "country_life.h"
#include "film_play.h"
#include "common.h"
#include "game_tr1.h"
#include "pace.h"
#include "shortage.h"
#include "vehicle_rt.h"
#include "city_market.h"
#include "country_floor.h"
#include "year.h"
#include "year_show.h"

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f;
constexpr int kNear = 24;               // blocks before the edge from which the city's walls count
constexpr int16_t STAND = 2;

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
bool here(float z) { return cityphys::ready() && z > (kZ - kNear) * 1024.f; }

int32_t g_eye[3] = {};                  // the camera as it was drawn last
struct Was { bool good = false; float x = 0, y = 0, z = 0; } was, stood;      // stood: the same wherever she is in this level, for who is near her

// States in which her animation carries her over an edge, or holds her to one: the wall is hers then.
bool holds(int state) {
    static const uint8_t list[] = {8 /*death*/, 10 /*hang*/, 19 /*pull up*/, 30, 31 /*shimmy*/, 54 /*handstand*/, 55 /*out of the water*/, 56};
    return state >= 57 || std::find(std::begin(list), std::end(list), state) != std::end(list);
}
// ---- what she can stand on besides the ground: city_tops.cpp
using tops::kLeap;
using tops::kStep;
bool her_turn = false;                              // the engine is moving her now
bool airborne(uint8_t* it) { return (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0; }
bool on_foot() { return !bus_aboard() && !bike_riding() && !veh_rt::is_riding() && !veh_rt::is_bailing(); }

void walk(uint8_t* it) {
    float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), y = float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    const float gone = std::hypot(x - was.x, z - was.z);
    if (!was.good || gone > 700.f || std::fabs(y - was.y) > 900.f || holds(at<int16_t>(it, tr1::ITEM_STATE))) return;
    cityphys::Walk w;
    w.from[0] = was.x - kX0; w.from[1] = kY0 - was.y; w.from[2] = was.z - kZ0;
    w.to[0] = x - kX0; w.to[1] = kY0 - y; w.to[2] = z - kZ0;
    w.who = 1;
    int slots[8], ns = 0;
    const float climb = airborne(it) ? kLeap : kStep;
    tops::passes(w.to[0], w.to[1], w.to[2], climb, w.pass, w.passes, slots, ns);
    city::Ground under;                                     // below the water and dry: the liner's stokehold
    const bool swims = city::kWater + 40.f > w.to[1] && (!city::ground(x, y - 200.f, z, under) || under.water);
    if (swims) { w.height = 260; w.from[1] -= 130; w.to[1] -= 130; w.climb = 0; }
    const auto s = cityphys::slide(w);
    float nx = s.stuck ? was.x : s.pos[0] + kX0, nz = s.stuck ? was.z : s.pos[2] + kZ0;
    if (!swims && s.over < w.to[1] + w.height) {            // her head has met an archway, a passage, the floor of a storey that juts out
        const float before = kY0 - was.y;
        if (airborne(it)) {
            at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - (std::max)((std::min)(before, w.to[1]), s.over - w.height - 4)));
            int16_t& fall = at<int16_t>(it, tr1::ITEM_FALL_SPEED);
            if (fall < 1) fall = 1;
        } else if (w.to[1] > before + 1) { nx = was.x; nz = was.z; at<int16_t>(it, tr1::ITEM_SPEED) = 0; }      // uphill it gets too low
    }
    if (s.on > w.to[1] && airborne(it) && at<int16_t>(it, tr1::ITEM_FALL_SPEED) >= 0) at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - s.on));      // a roof: the engine lands her
    if (std::fabs(nx - x) < .75f && std::fabs(nz - z) < .75f) return;
    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(nx));
    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(nz));
    // Head on, she stops as at one of the game's own walls; at a slant she goes along it.
    if (gone < 4.f || s.kind == cityphys::NOTHING) return;
    const float into = -((x - was.x) * s.normal[0] + (z - was.z) * s.normal[2]) / gone;
    if (into < .70f) return;
    if (airborne(it)) {
        // On her way up against something she will clear, she keeps her speed: she goes over its edge as soon as she can.
        const float fall = float(at<int16_t>(it, tr1::ITEM_FALL_SPEED)), peak = w.to[1] + (fall < 0 ? fall * fall / 12.f : 0.f) + kLeap;
        float top = s.top;
        if (s.kind == cityphys::PROP) top = tops::rim(s.index, w.to[0], w.to[2], top);
        if (fall >= 0 || top > peak) at<int16_t>(it, tr1::ITEM_SPEED) = int16_t(at<int16_t>(it, tr1::ITEM_SPEED) / 4);
    }
    else if (!swims) { at<int16_t>(it, tr1::ITEM_SPEED) = 0; at<int16_t>(it, tr1::ITEM_GOAL) = STAND; }
}
}

bool crowd_she_was(float p[3]) {
    uint8_t* const it = tr1::lara_item();
    if (!stood.good || !it || !on_foot() || holds(at<int16_t>(it, tr1::ITEM_STATE)) || std::fabs(float(at<int32_t>(it, tr1::ITEM_POS_Y)) - stood.y) > 300.f) return false;
    p[0] = stood.x; p[1] = stood.y; p[2] = stood.z;
    return true;
}
void before_lara() {
    bus_before();
    uint8_t* const it = tr1::lara_item();
    was.good = it && here(float(at<int32_t>(it, tr1::ITEM_POS_Z)));
    stood.good = it && *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0;
    if (stood.good) { stood.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); stood.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); stood.z = float(at<int32_t>(it, tr1::ITEM_POS_Z)); }
    if (was.good) { was.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); was.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); was.z = float(at<int32_t>(it, tr1::ITEM_POS_Z)); }
    her_turn = it && on_foot() && (was.good || *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0);
    if (her_turn) tops::look(it, was.good); else tops::nobody();
}
int her_floor(int x, int z, int floor) {
    if (!her_turn) return floor;
    uint8_t* const it = tr1::lara_item();
    if (!it || std::abs(x - at<int32_t>(it, tr1::ITEM_POS_X)) > 700 || std::abs(z - at<int32_t>(it, tr1::ITEM_POS_Z)) > 700) return floor;
    const float cx = float(x) - kX0, cz = float(z) - kZ0, feet = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y));
    float best = kY0 - float(floor);
    int things[32], n = 0;
    tops::floor(cx, cz, feet, airborne(it), best, things, n);
    if (was.good) {
        const auto u = cityphys::over(cx, feet, cz, airborne(it) ? kLeap : kStep, 40.f, things, n);
        if (u.kind != cityphys::NOTHING && u.y > best) best = u.y;
    }
    return int(std::lround(kY0 - best));
}
namespace {
std::atomic<float> roof{0.f};
// Five looks up from the camera, one a tick: what is over it keeps the rain off.
void look_up(float soles) {
    static bool hit[5] = {};
    static int turn = 0;
    static float x = 0, z = 0;
    const float at_[3] = {float(g_eye[0]) - kX0, kY0 - float(g_eye[1]), float(g_eye[2]) - kZ0};
    const bool cut = std::hypot(at_[0] - x, at_[2] - z) > 1400.f;
    x = at_[0]; z = at_[2];
    for (int k = cut ? 0 : turn; k < (cut ? 5 : turn + 1); ++k) {
        const float a = k * 1.5708f, r = k < 4 ? 190.f : 0.f;
        const float from[3] = {x + r * std::cos(a), at_[1], z + r * std::sin(a)}, to[3] = {from[0], at_[1] + 26000.f, from[2]};
        hit[k] = cityphys::ray(from, to, cityphys::SEE_FIXED).hit;
    }
    turn = (turn + 1) % 5;
    // Glass and iron over a station have nothing to stand on, but the sky's shape knows them.
    const float dim = 1.f - (sky_over(float(g_eye[0]), (std::max)(soles, float(g_eye[1])), float(g_eye[2])) - .22f) / .14f;
    const float want = sunk(float(g_eye[0]), float(g_eye[1]), float(g_eye[2])) ? 1.f : (std::min)(1.f, (std::max)(dim, (hit[0] + hit[1] + hit[2] + hit[3] + hit[4]) * .2f)), now = roof.load(std::memory_order_relaxed);
    roof.store(cut ? want : now + (std::max)(-.06f, (std::min)(.06f, want - now)), std::memory_order_relaxed);
}
}
float shelter() { return roof.load(std::memory_order_relaxed); }

namespace {
std::atomic<float> sunlit{1.f}, her_x{0.f}, her_y{0.f}, her_z{0.f};
std::atomic<RoomLight> rooms{nullptr};
float lit[4] = {1, 1, 1, 0};
// Is the sun on her? Two looks, at the hips and the head, one a tick.
void look_sun(uint8_t* it) {
    static bool hit[2] = {};
    static int turn = 0;
    static float sun[3];
    static int day = -1;
    if (const int now = year::today(); now != day) { day = now; sun_of(day, sun); sun[1] = -sun[1]; }
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), y = float(at<int32_t>(it, tr1::ITEM_POS_Y)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    turn ^= 1;
    const float from[3] = {x - kX0, kY0 - y + (turn ? 680.f : 380.f), z - kZ0};
    const float to[3] = {from[0] + sun[0] * 40000.f, from[1] + sun[1] * 40000.f, from[2] + sun[2] * 40000.f};
    hit[turn] = cityphys::ray(from, to, cityphys::SEE_FIXED).hit;
    const float want = hit[0] ? hit[1] ? 0.f : .5f : hit[1] ? .5f : 1.f, now = sunlit.load(std::memory_order_relaxed);
    sunlit.store(now + (std::max)(-.14f, (std::min)(.14f, want - now)), std::memory_order_relaxed);
    her_x.store(x, std::memory_order_relaxed); her_y.store(y, std::memory_order_relaxed); her_z.store(z, std::memory_order_relaxed);
}
}
// Her limbs as the last picture had them, from the joints the engine keeps of it.
void cast_her(bool there) {
    uint8_t* const it = there ? tr1::lara_item() : nullptr;
    if (!it) { figure(nullptr); return; }
    static const auto joint = reinterpret_cast<void(__fastcall*)(uint8_t*, int32_t*, int)>(g_base + tr1::RVA_JOINT_ABS_POS);
    struct Limb { int a, b; int16_t end[3]; float ra, rb; };        // b < 0: a point in a's own space
    static const Limb limb[15] = {
        {0, 7, {}, 104, 92}, {7, 14, {}, 96, 74}, {14, -1, {0, -96, 8}, 66, 70},
        {1, 2, {}, 70, 50}, {2, 3, {}, 50, 36}, {3, -1, {0, 52, 96}, 32, 26},
        {4, 5, {}, 70, 50}, {5, 6, {}, 50, 36}, {6, -1, {0, 52, 96}, 32, 26},
        {8, 9, {}, 40, 32}, {9, 10, {}, 31, 25}, {10, -1, {0, 74, 0}, 26, 18},
        {11, 12, {}, 40, 32}, {12, 13, {}, 31, 25}, {13, -1, {0, 74, 0}, 26, 18}};
    float rows[30][4];
    int32_t p[15][3];
    for (int i = 0; i < 15; ++i) { p[i][0] = p[i][1] = p[i][2] = 0; joint(it, p[i], i); }
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)), z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    if (std::hypot(float(p[0][0]) - x, float(p[0][2]) - z) > 1500.f) { figure(nullptr); return; }     // of another place
    for (int i = 0; i < 15; ++i) {
        const Limb& l = limb[i];
        int32_t e[3] = {l.end[0], l.end[1], l.end[2]};
        if (l.b < 0) joint(it, e, l.a); else for (int k = 0; k < 3; ++k) e[k] = p[l.b][k];
        for (int k = 0; k < 3; ++k) { rows[2 * i][k] = float(p[l.a][k]); rows[2 * i + 1][k] = float(e[k]); }
        rows[2 * i][3] = l.ra; rows[2 * i + 1][3] = l.rb;
    }
    const int lens = at<int32_t>(reinterpret_cast<uint8_t*>(g_base), tr1::RVA_CAMERA_TYPE);
    figure(rows, lens != 1 && lens != 4 && !quest_scene_on());
}
namespace {
void(__fastcall* g_show)(uint8_t*) = nullptr;
void __fastcall show_hook(uint8_t* it) {
    if (it == tr1::lara_item() && (bus_hides_her() || rooms_hides_her() || filmplay::without_her())) return;
    g_show(it);
}
}
void her_install() {
    static const uint8_t expect[] = {0x40, 0x55, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x48};
    void* orig = nullptr;
    if (!install_entry_hook(g_base + tr1::RVA_SHOW_LARA, expect, sizeof expect, sizeof expect, reinterpret_cast<void*>(&show_hook), &orig)) return;
    g_show = reinterpret_cast<void(__fastcall*)(uint8_t*)>(orig);
    log("city: her picture +0x%X hooked (she is left out where one sees with her eyes)", tr1::RVA_SHOW_LARA);
}
void room_light(RoomLight f) { rooms.store(f); }
const float* her_light() { return lit; }
void light_her(const View& v) {
    const float p[3] = {her_x.load(std::memory_order_relaxed), her_y.load(std::memory_order_relaxed) - 480.f, her_z.load(std::memory_order_relaxed)};
    cast_her(here(p[2]) && ready() && !bus_hides_her() && !rooms_hides_her() && !filmplay::without_her() && !(veh_rt::is_riding() && !veh_rt::is_bailing()));
    if (!here(p[2]) || !ready()) { lit[3] = 0; return; }
    float rgb[3];
    const RoomLight f = rooms.load();
    if (!f || !f(p, rgb)) glow(v, p, sunlit.load(std::memory_order_relaxed), rgb);
    for (int k = 0; k < 3; ++k) lit[k] = lit[3] > 0 ? lit[k] + (rgb[k] - lit[k]) * .15f : rgb[k];
    lit[3] = 1;
}

namespace {
// South of the city the A37 has its drivers, but no physics: the engine's own floor and walls hold her there.
void on_the_road(uint8_t* it) {
    static float px = 0, pz = 0;
    Watch w;
    w.x = float(at<int32_t>(it, tr1::ITEM_POS_X)); w.y = float(at<int32_t>(it, tr1::ITEM_POS_Y)); w.z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    const bool jump = std::hypot(w.x - px, w.z - pz) > 1500.f;
    w.vx = jump ? 0.f : w.x - px; w.vz = jump ? 0.f : w.z - pz;
    px = w.x; pz = w.z;
    w.yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (6.2831853f / 65536.f);
    w.ex = float(g_eye[0]); w.ey = float(g_eye[1]); w.ez = float(g_eye[2]);
    const float lx = w.x - w.ex, lz = w.z - w.ez, l = std::hypot(lx, lz);
    w.lx = l > 1 ? lx / l : 0.f; w.lz = l > 1 ? lz / l : 1.f;
    w.riding = bus_aboard() || bike_riding() || (veh_rt::is_riding() && !veh_rt::is_bailing());
    if (w.riding) { w.half = 370; w.front = w.rear = 860; }
    float slim, half_long;
    if (two_riding(&slim, &half_long)) { w.half = slim; w.front = w.rear = half_long; }
    w.bus = bus_slot();
    life_step(w);
    bus_after(it);
    if (w.riding || quest_staged()) return;
    float turned = 0;
    if (tops::carry(w.x, w.y, w.z, turned)) {               // what she stands on takes her along
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(w.x));
        at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(w.y));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(w.z));
        at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(it, tr1::ITEM_ROT_Y) + int(turned * (65536.f / 6.2831853f)));
        px = w.x; pz = w.z;
    }
    float x = w.x, z = w.z;
    Touch touch;
    int things[8], nt = 0, slots[8], ns = 0;
    tops::follow();
    tops::passes(x - kX0, kY0 - w.y, z - kZ0, airborne(it) ? kLeap : kStep, things, nt, slots, ns);
    if (!life_push(x, w.y, z, 105.f, touch, slots, ns)) return;
    // Out of its way, but never into a wall or down a bank.
    float was_ = 0, now = 0;
    const auto& f = country::field();
    const bool there = country::height(f, x, z, now);
    if (there && (!country::height(f, w.x, w.z, was_) || std::fabs(now - was_) < 220.f)) {
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(x));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(z));
    }
    const float v = std::hypot(touch.vx, touch.vz);
    if (!touch.ahead || v < 2.4f * 434.f) return;
    const float ax = touch.vx / v, az = touch.vz / v, off = (std::min)(60.f, 14.f + v / 120.f) * touch.side;
    if (veh_rt::knock_lara(it, touch.vx * .8f / 30.f + az * off, touch.vz * .8f / 30.f - ax * off, v / 30.f)) log("city: Lara hit on the road at %.1f m/s", v / 434.f);
}
}

void after_lara() {
    mindplay::episode_tick();
    if (!ready()) { roof.store(0.f, std::memory_order_relaxed); return; }
    if (!cityphys::ready()) {
        // Walls that do not hold are no town: without them all of it is left out (city_pass.inl), and it is asked for once.
        if (shortage::out(shortage::City)) return;
        std::string why;
        if (!shortage::open(shortage::Physics, 60, [&] { return cityphys::load(&section, why); }, [] { cityphys::close(); })) {
            shortage::leave(shortage::City, why.empty() || why == "no memory" ? shortage::NoMemory : shortage::BadFile, why.empty() ? "its walls" : why.c_str());
            return;
        }
        log("city: physics on");
    }
    uint8_t* const it = tr1::lara_item();
    if (!it) return;
    const float z = float(at<int32_t>(it, tr1::ITEM_POS_Z));
    crowd_missed(it);                                       // on the footpaths of the country, too
    if (!here(z)) {
        if (her_turn) tops::after(it);
        her_turn = false;
        roof.store(0.f, std::memory_order_relaxed);
        on_the_road(it);
        return;
    }
    look_up(float(at<int32_t>(it, tr1::ITEM_POS_Y)));
    look_sun(it);
    her_turn = false;
    const bool staged = quest_staged();                     // the scene has her on its marks, on a seat among them
    if (!staged && !bus_aboard() && !bike_riding() && (!veh_rt::is_riding() || veh_rt::is_bailing())) walk(it);
    rooms_lara(it);
    if (on_foot()) tops::after(it); else tops::nobody();
    const float focus[3] = {float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y)), float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0};
    {   // the town goes about its business round her, before anything is pushed
        static float px = 0, py = 0, pz = 0;
        Watch w;
        w.x = focus[0] + kX0; w.y = kY0 - focus[1]; w.z = focus[2] + kZ0;
        const bool jump = std::hypot(w.x - px, w.z - pz) > 1500.f;
        w.vx = jump ? 0.f : w.x - px; w.vz = jump ? 0.f : w.z - pz;
        px = w.x; py = w.y; pz = w.z;
        w.yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (6.2831853f / 65536.f);
        const int32_t* const eye_ = g_eye;
        w.ex = float(eye_[0]); w.ey = float(eye_[1]); w.ez = float(eye_[2]);
        const float lx = w.x - w.ex, lz = w.z - w.ez, l = std::hypot(lx, lz);
        w.lx = l > 1 ? lx / l : 0.f; w.lz = l > 1 ? lz / l : 1.f;
        w.riding = bus_aboard() || bike_riding() || (veh_rt::is_riding() && !veh_rt::is_bailing());
        if (w.riding) { w.half = 370; w.front = w.rear = 860; }
        float slim, half_long;
        if (two_riding(&slim, &half_long)) { w.half = slim; w.front = w.rear = half_long; }
        w.bus = bus_slot();
        life_step(w);
        bus_after(it);
        float turned = 0;
        if (tops::carry(w.x, w.y, w.z, turned)) {               // what she stands on takes her along
            at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(w.x));
            at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(w.y));
            at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(w.z));
            at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(at<int16_t>(it, tr1::ITEM_ROT_Y) + int(turned * (65536.f / 6.2831853f)));
            px = w.x; py = w.y; pz = w.z;
        }
        Walker her;
        her.x = w.x; her.y = w.y; her.z = w.z; her.vx = w.vx; her.vz = w.vz; her.ex = w.ex; her.ey = w.ey; her.ez = w.ez; her.lx = w.lx; her.lz = w.lz;
        her.riding = w.riding;
        nods_step(her, [](const float a[3], const float b[3]) { return cityphys::ray(a, b, cityphys::SEE_FIXED & ~(1u << cityphys::PROP)).hit; });
        if (!w.riding && !staged) {
            float x = w.x, z1 = w.z;
            Touch touch;
            float cx = x - kX0, cz = z1 - kZ0;
            const bool rail = moves_push(cx, kY0 - w.y, cz, 105.f, touch) | yearshow::push(cx, kY0 - w.y, cz, 105.f);
            if (rail) { x = cx + kX0; z1 = cz + kZ0; }
            int things[8], nt = 0, slots[8], ns = 0;
            tops::follow();
            tops::passes(cx, kY0 - w.y, cz, airborne(it) ? kLeap : kStep, things, nt, slots, ns);
            if (life_push(x, w.y, z1, 105.f, touch, slots, ns) || rail) {
                // Pushed as far as the walls let her, never through a parapet.
                cityphys::Walk k;
                k.from[0] = w.x - kX0; k.from[1] = k.to[1] = kY0 - w.y; k.from[2] = w.z - kZ0;
                k.to[0] = x - kX0; k.to[2] = z1 - kZ0;
                k.who = 1;
                std::copy(things, things + nt, k.pass); k.passes = nt;
                const auto s = cityphys::slide(k);
                if (!s.stuck) {
                    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(s.pos[0] + kX0));
                    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(s.pos[2] + kZ0));
                }
                // Faster than a jog it throws her, on the way it goes and out of its way.
                const float v = std::hypot(touch.vx, touch.vz);
                if (touch.ahead && v > 2.4f * 434.f && !veh_rt::is_riding()) {
                    const float ax = touch.vx / v, az = touch.vz / v, off = (std::min)(60.f, 14.f + v / 120.f) * touch.side;
                    if (veh_rt::knock_lara(it, touch.vx * .8f / 30.f + az * off, touch.vz * .8f / 30.f - ax * off, v / 30.f))
                        log("city: Lara hit at %.1f m/s", v / 434.f);
                }
            }
        }
    }
    cityphys::step(focus);
    {
        cityphys::Heard h[32];
        const int n = cityphys::struck(h, 32);
        for (int i = 0; i < n; ++i) if (h[i].thing >= 0 && h[i].mass > 400) car_struck(h[i].thing, h[i].at, nullptr, speeds::old(h[i].speed));
    }
    if (cfg_testing()) {
        static int n = 0;
        if (++n % 300 == 0) {
            const auto s = cityphys::stats();
            log("city: physics %.2f ms (calls %.2f), %d pieces of ground, %d bodies, %d awake, %d moved, %u lost", s.ms, s.calls_ms, s.chunks, s.bodies, s.awake, s.moved, s.lost);
            const Life l = life_stats();
            log("city: %d cars on the move, %d waiting, %d people, %.2f ms", l.cars, l.parked, l.people, l.ms);
            log("city: trains %s", moves_story());
            log("city: %s", life_near(focus[0] + kX0, kY0 - focus[1], focus[2] + kZ0).c_str());
        }
    }
}

Knock ride(const Ride& r) {
    Knock k;
    if (!here(*r.z)) return life_ride(r);
    cityphys::Box b;
    const float sn = std::sin(*r.yaw), cs = std::cos(*r.yaw), mid = (r.front - r.rear) * .5f, tall = (std::max)(120.f, (r.height - 70.f) * .5f);
    b.to[0] = *r.x + sn * mid - kX0; b.to[1] = kY0 - *r.y + 70.f + tall; b.to[2] = *r.z + cs * mid - kZ0;
    b.from[0] = r.x0 + std::sin(r.yaw0) * mid - kX0; b.from[1] = kY0 - r.y0 + 70.f + tall; b.from[2] = r.z0 + std::cos(r.yaw0) * mid - kZ0;
    b.turn[1] = std::sin(*r.yaw * .5f); b.turn[3] = std::cos(*r.yaw * .5f);
    b.half[0] = r.half_width; b.half[1] = tall; b.half[2] = (r.front + r.rear) * .5f;
    b.vel[0] = *r.vx; b.vel[1] = -(*r.y - r.y0); b.vel[2] = *r.vz;
    b.spin = *r.yaw_rate;
    b.mass = r.mass;
    b.who = r.who;
    if (life_hit(b.to, b.turn, b.half, b.vel, b.mass)) log("city: ran into somebody's car");
    const auto p = cityphys::push_box(b);
    if (!p.count && !p.stuck) return life_ride(r);
    const float vx = *r.vx, vz = *r.vz;
    if (p.stuck) { *r.x = r.x0; *r.z = r.z0; *r.yaw = r.yaw0; }
    else { *r.x += p.pos[0] - b.to[0]; *r.z += p.pos[2] - b.to[2]; }
    *r.vx = p.vel[0]; *r.vz = p.vel[2];
    *r.yaw_rate = p.stuck ? 0.f : p.spin;
    *r.speed = *r.vx * sn + *r.vz * cs;
    k.dv = std::hypot(*r.vx - vx, *r.vz - vz);
    float best = -1.f;
    for (int i = 0; i < p.count && i < 8; ++i) {
        const auto& t = p.touch[i];
        if (t.impulse > 400.f || t.gave) citysound::hit(t.at, t.matter, t.impulse, t.kind == cityphys::PROP ? 100.f : 2000.f, false, (1 << 20) + t.index);
        if (t.kind == cityphys::PROP && t.impulse > 1000.f) {
            // Two cars take the same blow: what the lighter one of them would lose by it.
            const float in[3] = {-t.normal[0], -t.normal[1], -t.normal[2]};
            car_struck(t.index, t.at, in, speeds::old(t.impulse / (std::min)(r.mass, 1500.f)));
        }
        if (t.impulse <= best) continue;
        best = t.impulse;
        k.nx = -t.normal[0]; k.nz = -t.normal[2];
        const float dx = t.at[0] + kX0 - *r.x, dz = t.at[2] + kZ0 - *r.z;
        k.lx = dx * cs - dz * sn; k.lz = dx * sn + dz * cs;
        k.solid = !t.gave;
    }
    // Those the drivers still have: a nudge, or no spare wreck left to make of them.
    const Knock soft = life_ride(r);
    return soft.dv > k.dv ? soft : k;
}

bool open_spot(float x, float y, float z) {
    if (!here(z)) return true;
    cityphys::Walk w;
    w.from[0] = w.to[0] = x - kX0; w.from[1] = w.to[1] = kY0 - y; w.from[2] = w.to[2] = z - kZ0;
    w.who = -1;
    const auto s = cityphys::slide(w);
    return !s.stuck && s.over >= w.to[1] + w.height && std::hypot(s.pos[0] - w.to[0], s.pos[2] - w.to[2]) < 2.f;
}
bool free_spot(float x, float y, float z) {
    if (!here(z)) return true;
    cityphys::Walk w;
    w.from[0] = w.to[0] = x - kX0; w.from[1] = w.to[1] = kY0 - y; w.from[2] = w.to[2] = z - kZ0;
    w.radius = 80;
    w.who = -1;
    return !cityphys::slide(w).stuck;
}

void seen_from(int x, int y, int z) { g_eye[0] = x; g_eye[1] = y; g_eye[2] = z; }
void eye(int tx, int ty, int tz, int& x, int& y, int& z) {
    struct Keep { int &x, &y, &z; ~Keep() { g_eye[0] = x; g_eye[1] = y; g_eye[2] = z; } } keep{x, y, z};
    static float held = 1.f;
    {   // A bus or a lorry beside her is a wall as well: else one looks out of its windows while she stands at its door.
        static float beside = 1.f;
        const float from[3] = {float(tx), float(ty), float(tz)}, to[3] = {float(x), float(y), float(z)}, d = std::hypot(std::hypot(to[0] - from[0], to[2] - from[2]), to[1] - from[1]);
        float open = d > 60.f ? life_sight(from, to) : 1.f;
        if (open < 1.f) open = (std::max)(.06f, open - 90.f / d);
        beside = open < beside ? open : (std::min)(open, beside + .035f);
        if (beside < 1.f) { x = tx + int(std::lround(float(x - tx) * beside)); y = ty + int(std::lround(float(y - ty) * beside)); z = tz + int(std::lround(float(z - tz) * beside)); }
    }
    if (!here(float(tz)) && !here(float(z))) {
        held = 1.f;
        if (ready()) {                                      // the engine stops at the sector's edge, behind all that hangs on the wall
            const float t[3] = {float(tx), float(ty), float(tz)};
            float e[3] = {float(x), float(y), float(z)};
            Shed().lens(t, e);
            x = int(e[0]); y = int(e[1]); z = int(e[2]);
        }
        return;
    }
    const float a[3] = {tx - kX0, kY0 - ty, tz - kZ0};
    static float within = 1.f;
    if (rooms_eye(tx, ty, tz, x, y, z)) {                   // its inner walls, tall shelves, a chimney breast: on her side of them
        const float b[3] = {x - kX0, kY0 - y, z - kZ0}, d = std::hypot(b[0] - a[0], b[2] - a[2]);
        float open = 1.f;
        if (d > 60.f) for (int k = -1; k < 2; ++k) {
            const float to[3] = {b[0] + (b[2] - a[2]) / d * 48.f * k, b[1], b[2] - (b[0] - a[0]) / d * 48.f * k};
            const auto r = cityphys::ray(a, to, cityphys::SEE_FIXED & ~(1u << cityphys::PROP));
            if (r.hit) open = (std::min)(open, r.t);
        }
        if (open < 1.f) open = (std::max)((std::min)(1.f, 150.f / d), open - 60.f / d);
        within = open < within ? open : (std::min)(open, within + .035f);
        if (within < 1.f) {
            x = tx + int(std::lround((x - tx) * within));
            y = ty + int(std::lround((y - ty) * within));
            z = tz + int(std::lround((z - tz) * within));
            rooms_eye(tx, ty, tz, x, y, z, true);           // so near her it looks over her shoulder
        }
        held = 1.f;
        return;
    }
    within = 1.f;
    const float b[3] = {x - kX0, kY0 - y, z - kZ0};
    const float far_ = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
    if (far_ < 60.f || far_ > 9000.f) { held = 1.f; return; }
    // Four rays round the middle one stand for the picture's corners near the eye.
    float open = 1.f;
    const float rx = (b[2] - a[2]) / far_, rz = -(b[0] - a[0]) / far_;
    static const float off[5][2] = {{0, 0}, {80, 30}, {-80, 30}, {80, -50}, {-80, -50}};
    for (const auto& o : off) {
        const float to[3] = {b[0] + rx * o[0], b[1] + o[1], b[2] + rz * o[0]};
        const auto r = cityphys::ray(a, to, cityphys::SEE_FIXED & ~(1u << cityphys::PROP));
        if (r.hit) open = (std::min)(open, r.t);
    }
    if (open < 1.f) open = (std::max)(.06f, open - 70.f / far_);
    held = open < held ? open : (std::min)(open, held + .035f);
    if (held < 1.f) {
        x = tx + int(std::lround((x - tx) * held));
        y = ty + int(std::lround((y - ty) * held));
        z = tz + int(std::lround((z - tz) * held));
    }
    // A car behind her does not shorten the view: the camera goes over its roof.
    static float lift = 0;
    const float p[3] = {x - kX0, kY0 - y, z - kZ0};
    float want = 0;
    for (const auto& o : off) {
        const float over[3] = {p[0] + rx * o[0], p[1] + 900.f, p[2] + rz * o[0]}, on[3] = {over[0], p[1] - 60.f, over[2]};
        const auto r = cityphys::ray(over, on);
        if (r.hit && r.kind == cityphys::PROP && r.t > .02f) want = (std::max)(want, r.at[1] + 80.f - p[1]);
    }
    lift += (std::max)(-24.f, (std::min)(60.f, want - lift));
    if (lift > 1.f) y -= int(std::lround(lift));
    // In a throng the lens goes up over the heads before it, and comes down again behind them.
    static float over_heads = 0;
    const float now_[3] = {p[0], p[1] + lift, p[2]};
    over_heads += (std::max)(-4.f, (std::min)(7.f, crowd_heads(now_, a) - over_heads));
    if (over_heads > 1.f) y -= int(std::lround(over_heads));
}

// At the manor there is nothing of the town but the cars she has there.
void draw_hers() {
    static std::vector<Moving> list;
    list.clear();
    hurt_rows_begin();
    cars_draw(list, (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)));
    move(list.data(), unsigned(list.size()));
}
void draw_loose(const View& view) {
    static std::vector<uint32_t> hidden;
    static std::vector<Moving> list;
    list.clear();
    hurt_rows_begin();
    if (!ready()) { hidden.clear(); return; }
    static const cityphys::Snapshot none{};
    const cityphys::Snapshot& s = cityphys::ready() ? cityphys::moved() : none;
    LARGE_INTEGER now, rate;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&rate);
    const float f = s.count ? (std::min)(1.f, (std::max)(0.f, float(double(now.QuadPart - s.when) / double(rate.QuadPart) * 30.))) : 1.f;
    static std::vector<uint32_t> still;
    still.clear();
    for (int i = 0; i < s.count; ++i) {
        const auto& m = s.item[i];
        Moving v;
        if (!thing(m.thing, v)) continue;
        still.push_back(m.thing);
        if (std::find(hidden.begin(), hidden.end(), m.thing) == hidden.end()) { hide(m.thing, true); hidden.push_back(m.thing); }
        if (m.state & cityphys::TAKEN) continue;
        float n = 0, d = 0;
        for (int k = 0; k < 4; ++k) d += m.q[k] * m.q0[k];
        for (int k = 0; k < 3; ++k) v.p[k] = m.p0[k] + (m.p[k] - m.p0[k]) * f;
        for (int k = 0; k < 4; ++k) { v.q[k] = m.q0[k] * (d < 0 ? -1.f : 1.f) * (1 - f) + m.q[k] * f; n += v.q[k] * v.q[k]; }
        n = 1.f / std::sqrt((std::max)(n, 1e-9f));
        for (float& q : v.q) q *= n;
        market::moved(m.thing, v);
        if (!car_worn(list, int(m.thing), v)) list.push_back(v);
    }
    for (size_t i = 0; i < hidden.size();) {
        if (std::find(still.begin(), still.end(), hidden[i]) != still.end()) { ++i; continue; }
        hide(hidden[i], false);
        hidden[i] = hidden.back();
        hidden.pop_back();
    }
    cars_give(list, still);
    const float share = (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f));
    static std::vector<Person> more;
    more.clear();
    yearshow::before(view, list, more);
    {   // the country before the town
        uint8_t* const it = tr1::lara_item();
        const float her[3] = {it ? float(at<int32_t>(it, tr1::ITEM_POS_X)) : 0.f, it ? float(at<int32_t>(it, tr1::ITEM_POS_Y)) : 0.f, it ? float(at<int32_t>(it, tr1::ITEM_POS_Z)) : 0.f};
        country::life_before(view, it ? her : nullptr, list);
    }
    market::draw(view, list);
    life_draw(list, share);
    nods_draw(list, share);
    story_draw(list);
    moves_draw(list, {view.seconds, view.hour, view.rain, view.rows[3] - kX0, view.rows[11] - kZ0, view.wind, view.lamps});
    twos_draw(list, share);
    cars_draw(list, (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f)));
    yearshow::halos(list);
    move(list.data(), unsigned(list.size()));
}
void shut() { hurt_clear(); citysound::close(); life_shut(); moves_shut(); nods_shut(); cityphys::close(); }
} }
