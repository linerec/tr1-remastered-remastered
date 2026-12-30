// See city_crowd_play.h.
#include "city_crowd_play.h"
#include "stride.h" // JOY stride

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "city_bus.h"
#include "city_game.h"
#include "city_life.h"
#include "city_market.h"
#include "city_beach.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "country_life.h"
#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, M = crowd::kM, kDt = 1 / 30.f;
constexpr int kRooms = 1 << 20, kKeepers = 2 << 20, kPaths = 3 << 20;       // whose number that is: a walker's slot, a guest, a keeper of the market, somebody on a footpath
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

crowd::Lara her;
CrowdPose shown;
bool done = false;
unsigned steps = 0;
float longest = 0;                                          // for a test: her longest standstill among them, seconds; the time this takes, ms
double spent = 0, dearest = 0;
struct { float x, z, y; } where;                            // for the question whether somebody may be moved there

bool solid(float x0, float z0, float x1, float z1) {        // knee and chest: a stall, a bench, a wall
    for (const float up : {200.f, 480.f}) {
        const float a[3] = {x0, where.y + up, z0}, b[3] = {x1, where.y + up, z1};
        if (cityphys::ray(a, b).hit) return true;
    }
    return false;
}
float side_room(float x, float z, crowd::V2 r) {
    const float far_ = .95f * M;
    float least = 1e9f;
    for (const float up : {200.f, 480.f}) {
        const float a[3] = {x, where.y + up, z}, b[3] = {x + r.x * far_, where.y + up, z + r.z * far_};
        const auto q = cityphys::ray(a, b);
        if (q.hit) least = (std::min)(least, q.t * far_);
    }
    return least;
}
void rest() { her.clear(); shown = CrowdPose(); }
}

float crowd_strength() {
    static const float much = [] { wchar_t s[16] = {}; cfg_str(L"city", L"crowd", L"1", s, 16); return (std::min)(1.5f, (std::max)(0.f, float(_wtof(s)))); }();
    return much;
}
static Pressing pressing;
const Pressing& crowd_guard() { return pressing; }
void crowd_release() { pressing=Pressing{}; }
void crowd_press(int kind, int age, bool held) { pressing = {kind,age,held}; }
const CrowdPose& crowd_pose() { return shown; }
bool crowd_solid(float x0, float z0, float x1, float z1) { return solid(x0, z0, x1, z1); }

float crowd_heads(const float eye[3], const float at_her[3]) {
    const float dx = at_her[0] - eye[0], dz = at_her[2] - eye[2], l = std::hypot(dx, dz);
    if (crowd_strength() <= 0 || l < .8f * M) return 0;
    crowd::Body all[20];
    const int n = life_bodies(eye[0] + dx / l * .6f * M, eye[1] - 1.5f * M, eye[2] + dz / l * .6f * M, 1.6f * M, all, 20);
    float want = 0;
    for (int i = 0; i < n; ++i) {
        const float bx = all[i].x - eye[0], bz = all[i].z - eye[2], along = (bx * dx + bz * dz) / l, side = std::fabs(bx * dz - bz * dx) / l;
        if (along < -.2f * M || along > (std::min)(1.6f * M, l - .5f * M) || side > .8f * M) continue;       // behind the lens; beside her
        const float near_ = crowd::hold((1.6f * M - along) / (.9f * M), 0.f, 1.f) * crowd::hold((.8f * M - side) / (.35f * M), 0.f, 1.f);
        want = (std::max)(want, near_ * (all[i].y + (all[i].tall + .2f) * M - eye[1]));
    }
    return (std::min)(want, .5f * M);
}
void crowd_missed(uint8_t* item) {
    if (!done) crowd_lara(item);
    done = false;
}
void crowd_lara(uint8_t* it, bool led) {
    done = true;
    LARGE_INTEGER t0;
    QueryPerformanceCounter(&t0);
    float was[3];
    if (led || crowd_strength() <= 0 || !it || bus_aboard() || !ready() || !cityphys::ready() || quest_staged() || !crowd_she_was(was) || at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0 ||
        (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0) { rest(); return; }
    int32_t &px = at<int32_t>(it, tr1::ITEM_POS_X), &pz = at<int32_t>(it, tr1::ITEM_POS_Z);
    crowd::Going g;
    g.x0 = was[0] - kX0; g.z0 = was[2] - kZ0; g.x1 = float(px) - kX0; g.z1 = float(pz) - kZ0;
    if (std::hypot(g.x1 - g.x0, g.z1 - g.z0) > 500.f) { rest(); return; }
    g.yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (2 * crowd::kPi / 65536);
    g.armed = at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) != 0;
    g.strength = crowd_strength();
    const float soles = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y));
    where = {g.x0, g.z0, soles};

    crowd::Body all[crowd::kNear + 24];
    const float reach = 2.2f * M;
    int n = life_bodies(g.x0, soles, g.z0, reach, all, crowd::kNear);
    const int inside = rooms_bodies(g.x0, soles, g.z0, reach, all + n, crowd::kNear + 24 - n);
    for (int i = n; i < n + inside; ++i) all[i].who += kRooms;
    n += inside;
    {
        market::Stand s[8];
        const int m = market::stands(s, 8, g.x0, g.z0, reach);
        for (int i = 0; i < m && n < crowd::kNear + 24; ++i) {
            crowd::Body& b = all[n++];
            b = crowd::grown(s[i].p[0], s[i].p[2], s[i].yaw);
            b.y = s[i].p[1];
            b.trait = crowd::Firm;
            b.who = kKeepers + i;
        }
    }
    if (g.x0>300*1024 && g.z0<105*1024) {
        beach::Neighbours group;
        beach::nearby(g.x0,soles,g.z0,reach,group);
        for (int i=0;i<group.n && n<crowd::kNear+24;++i) {
            const auto& f=group.body[i];
            auto& body=all[n++];
            body=crowd::grown(f.x,f.z,f.yaw);
            body.y=f.y; body.who=kKeepers+64+i; body.trait=crowd::Firm;
            if (f.small) crowd::as_child(body);
            if (f.sits) body.trait|=crowd::Sits;
        }
        for (int i=0;i<group.m && n<crowd::kNear+24;++i) {
            const auto& f=group.fence[i];
            auto& body=all[n++];
            body=crowd::grown(f.x,f.z,f.yaw);
            body.y=f.y; body.who=kKeepers+80+i; body.trait=crowd::Firm;
            body.deep=f.deep; body.half=f.half;
        }
    }
    if (const int m = country::passers(g.x0, soles, g.z0, reach, all + n, crowd::kNear + 24 - n)) {
        for (int i = n; i < n + m; ++i) all[i].who += kPaths;
        n += m;
    }
    country::pass_step({g.x1, g.z1, (g.x1 - g.x0) / kDt, (g.z1 - g.z0) / kDt}, kDt);
    if (n > crowd::kNear) {                                 // the nearest ones
        std::partial_sort(all, all + crowd::kNear, all + n, [&](const crowd::Body& a, const crowd::Body& b) { return std::hypot(a.x - g.x0, a.z - g.z0) < std::hypot(b.x - g.x0, b.z - g.z0); });
        n = crowd::kNear;
    }
    const crowd::Shape before = her.shape();
    if (n) {
        const float l = std::hypot(g.x1 - g.x0, g.z1 - g.z0);
        const crowd::V2 d = l > 4 ? crowd::V2{(g.x1 - g.x0) / l, (g.z1 - g.z0) / l} : crowd::ahead_of(g.yaw), r = crowd::right_of(d);
        if (l > 2) {
            const float on = solid(g.x0, g.z0, g.x0 + d.x * .35f * M, g.z0 + d.z * .35f * M) ? 0.f : .35f * M;        // a little ahead, unless something stands there
            g.right = side_room(g.x0 + d.x * on, g.z0 + d.z * on, r); g.left = side_room(g.x0 + d.x * on, g.z0 + d.z * on, r * -1.f);
        }
    }
    crowd::Way way;
    way.free = [](void*, int who, float x, float z) { return who >= kPaths ? true : who >= kKeepers ? false : who >= kRooms ? rooms_can(who - kRooms, x, z) : life_can(who, x, z); };
    crowd::Outcome o;
    stride::pass(g,all,n); // JOY stride
    her.step(g, all, n, way, kDt, o);
    if (n || before.pace < .999f) {
        // Held back or led aside by less than a unit she is where her legs have taken her.
        if (std::fabs(o.x + kX0 - float(px)) > .5f || std::fabs(o.z + kZ0 - float(pz)) > .5f /* JOY stride */) { px = int32_t(std::lround(o.x + kX0)); pz = int32_t(std::lround(o.z + kZ0)); }
    }
    for (int i = 0; i < o.n; ++i) {
        const crowd::Push& q = o.push[i];
        if (q.who >= kPaths) { crowd::Push k = q; k.who -= kPaths; country::pass_nudge(k); }
        else if (q.who < kRooms) life_nudge(q); else if (q.who < kKeepers) { crowd::Push k = q; k.who -= kRooms; rooms_nudge(k); }
    }

    // ---- her legs. They go as much slower as she does: now and then the engine plays a frame again, and the picture
    // (home_motion.inl) shows her between two frames, so that nothing is seen of it.
    const crowd::Shape& s = her.shape();
    static unsigned heard = 0;
    const bool stepped = heard != ears_soles();             // a sole has just come down: played again it would be heard twice
    heard = ears_soles();
    const int anim = at<int16_t>(it, tr1::ITEM_ANIM);
    static int last = -1;
    if (anim != last) { shown.lag = 0; last = anim; }
    const bool gait = anim == 0 || anim == 1;               // her run, her walk: these go round
    if (gait && s.pace < .995f) shown.lag += 1 - s.pace;
    else if (shown.lag > 0) shown.lag = (std::max)(0.f, shown.lag - .06f);
    if (gait && shown.lag >= 1 && !stepped) {
        int16_t& frame = at<int16_t>(it, tr1::ITEM_FRAME);
        uint8_t* const a = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR) + anim * tr1::ANIM_STRIDE;
        if (frame > at<int16_t>(a, tr1::ANIM_FIRST_FRAME) + 1) { --frame; shown.lag -= 1; }
    }
    shown.lag = (std::min)(shown.lag, 1.9f);

    shown.shape = s;
    for (crowd::Hand& h : shown.shape.hand) { h.x += kX0; h.y = kY0 - h.y; h.z += kZ0; }
    shown.gone = s.slip > 0 ? shown.gone + std::hypot(o.x - g.x0, o.z - g.z0) : 0.f;
    shown.on = std::fabs(s.turned) > .02f || s.slip > 0 || s.stagger > 0 || s.hand[0].w > 0 || s.hand[1].w > 0 || shown.lag > 0;
    if (cfg_testing()) {
        LARGE_INTEGER t1, per;
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&per);
        const double ms = double(t1.QuadPart - t0.QuadPart) * 1000 / double(per.QuadPart);
        spent += ms; dearest = (std::max)(dearest, ms);
        longest = (std::max)(longest, her.held());
        for (int i = 0; i < o.n; ++i) {
            const crowd::Push& q = o.push[i];
            if (!q.touch) continue;
            char who[40];
            if (q.who < kRooms) snprintf(who, sizeof who, "k%05u", life_citizen(q.who)); else snprintf(who, sizeof who, "%s", q.who >= kPaths ? "a rambler" : q.who >= kKeepers ? "a keeper" : "a guest");
            log("crowd: %s %s%s with her %s, pace %.2f", q.touch == crowd::RunInto ? "runs into" : std::hypot(g.x1 - g.x0, g.z1 - g.z0) > 4 ? "brushes" : "is brushed by", who, q.behind ? " from behind" : "", q.hand ? "hand" : "shoulder", s.pace);
        }
        if (++steps % 90 == 0) {
            if (n) log("crowd: %d near, thick %d, pace %.2f, turned %.0f, sideways %.2f, hands %.1f %.1f; longest standstill %.1f s; %.3f ms a step, most %.3f", n, o.crowd, s.pace, s.turned * 57.3f, s.slip, s.hand[0].w, s.hand[1].w, longest, spent / 90, dearest);
            spent = dearest = 0;
        }
    }
}
bool crowd_test(const char* line, int to[4]) {
    uint8_t* const it = tr1::lara_item();
    if (!it) return false;
    char what[16] = {};
    float a = 0, b = 0;
    const int n = sscanf_s(line, "%15s %f %f", what, unsigned(sizeof what), &a, &b);
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0, yaw = float(at<int16_t>(it, tr1::ITEM_ROT_Y)) * (2 * crowd::kPi / 65536);
    const crowd::V2 f = crowd::ahead_of(yaw), r = crowd::right_of(f);
    int put = 0;
    const auto stand = [&](bool child, float ahead, float aside, float turn) { put += life_put(child, x + (f.x * ahead + r.x * aside) * M, z + (f.z * ahead + r.z * aside) * M, yaw + turn); };
    const std::string op = n > 0 ? what : "";
    if (op == "meet") {
        crowd::Body q;
        if (!country::pass_meet(q)) { log("crowd: nobody is on a footpath now"); return false; }
        const crowd::V2 g = crowd::ahead_of(q.yaw);
        const float d = (n > 1 ? a : 8) * M;
        to[0] = int(q.x + g.x * d + kX0); to[1] = int(kY0 - q.y) - 60; to[2] = int(q.z + g.z * d + kZ0);
        to[3] = int(std::fmod(q.yaw * 57.29578f + 180 + 720, 360.f));
        log("crowd: number %d of the footpaths, she stands %.0f m before him", q.who, d / M);
        return true;
    }
    if (op == "off") life_put_back();
    else if (op == "pair") { const float ahead = n > 2 ? b : 3; stand(false, ahead, .23f + a / 2, .3f); stand(false, ahead, -.23f - a / 2, -.3f); }
    else if (op == "back") stand(false, n > 1 ? a : 3, b, 0);
    else if (op == "child") stand(true, n > 1 ? a : 3, .05f, 0);
    else if (op == "group") for (int k = 0; k < 4; ++k) { const float t = 1.5708f * k + .4f; stand(false, (n > 1 ? a : 4) + .55f * std::cos(t), .55f * std::sin(t), t + crowd::kPi); }
    else if (op == "throng") {
        unsigned s = 97;
        const auto dice = [&] { s = s * 1664525u + 1013904223u; return float(s >> 8) / 16777216.f; };
        crowd::Body all[64];
        int m = 0;
        for (int tries = 0; m < (std::min)(int(a), 64) && tries < 4000; ++tries) {
            const float ahead = 2 + 8 * dice(), aside = 4 * dice() - 2, turn = 6.283f * dice();
            crowd::Body q = crowd::grown(aside * M, ahead * M, turn);
            bool free = true;
            for (int k = 0; k < m; ++k) free = free && crowd::gap(all[k], q).d > .1f * M;
            if (free) { all[m++] = q; stand(m % 9 == 8, ahead, aside, turn); }
        }
    } else {
        const auto& p = shown.shape;
        log("crowd: pace %.2f turned %.0f sideways %.2f hands %.2f %.2f lag %.2f%s", p.pace, p.turned * 57.3f, p.slip, p.hand[0].w, p.hand[1].w, shown.lag, p.stagger > 0 ? ", staggers" : "");
        return false;
    }
    log("crowd: %s, %d put there", line, put);
    return false;
}
} }
