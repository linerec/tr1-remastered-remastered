// How Lara and the people on foot get past each other. Two halves that know nothing of each other's inside:
//   a citizen   notices her or does not, and if he does, gives way as people do: a shoulder first, then a hand's breadth
//               of his path, half a step if he stands (sees, gives; used by city_walkers.cpp, once a step for each near her)
//   Lara        is slowed and led by a hand's breadth, turns a shoulder, lays a hand on whoever is in her way and moves
//               him gently (class Lara; used by city_crowd_play.cpp and the test)
// Bodies are seen from above: a line from shoulder to shoulder with a thickness round it, so that turning makes narrow.
// City units (434 to a metre), seconds, yaw 0 = +z, a quarter turn = +x. No game, no renderer, no memory.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "crowd_clips.h"

namespace trmod { namespace crowd {
constexpr int kStaggers = 22;           // frames from the bump of crowd.stagger until she is her own mistress again
constexpr float kM = 434.f, kPi = 3.14159265f;

struct V2 { float x = 0, z = 0; };
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.z + b.z}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.z - b.z}; }
inline V2 operator*(V2 a, float k) { return {a.x * k, a.z * k}; }
inline float dot(V2 a, V2 b) { return a.x * b.x + a.z * b.z; }
inline float size(V2 a) { return std::sqrt(dot(a, a)); }
inline V2 ahead_of(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
inline V2 right_of(V2 ahead) { return {ahead.z, -ahead.x}; }
inline float hold(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float near_to(float now, float want, float step) { return now < want ? (std::min)(now + step, want) : (std::max)(now - step, want); }

enum Trait : uint16_t {
    Young = 1,              // a child: she goes round it by herself
    Aged = 2,               // only ever a light touch
    Firm = 4,               // is not to be moved: on duty, behind a counter
    Sits = 8,               // on a bench, on the grass
    Wide = 16,              // a pram, a trolley, a dog on a lead
    Knows = 32,             // sees her
    Rude = 64,
    Tight = 128,            // the kerb, a wall or a stall at his back: he can be turned, hardly moved
    Walks = 256
};

struct Body {
    float x = 0, y = 0, z = 0;          // y: his soles, upwards
    float yaw = 0;                      // of his shoulders, as they are turned just now
    float vx = 0, vz = 0;               // a second
    float half = .11f * kM, deep = .12f * kM;       // half the line between his shoulders; the thickness round it
    float tall = 1.75f;                 // metres
    uint16_t trait = 0;
    int who = -1;                       // the caller's
};
inline Body grown(float x, float z, float yaw) { Body b; b.x = x; b.z = z; b.yaw = yaw; return b; }
inline void as_child(Body& b, float tall = 1.3f) { b.half = .08f * kM; b.deep = .10f * kM; b.tall = tall; b.trait |= Young; }
// Half of what he takes up along a direction of length one.
inline float reach_along(const Body& b, V2 to) { return b.half * std::fabs(dot(right_of(ahead_of(b.yaw)), to)) + b.deep; }

struct Gap { float d = 1e9f; V2 n; V2 on_a, on_b; };         // d: between the surfaces, below nought they overlap; n: from a to b
inline Gap gap(const Body& a, const Body& b) {
    const V2 ca{a.x, a.z}, cb{b.x, b.z}, ra = right_of(ahead_of(a.yaw)) * a.half, rb = right_of(ahead_of(b.yaw)) * b.half;
    const V2 a0 = ca - ra, a1 = ca + ra, b0 = cb - rb, b1 = cb + rb;
    Gap g;
    float least = 1e30f;
    const auto point = [&](V2 p, V2 s0, V2 s1, bool swapped) {
        const V2 s = s1 - s0;
        const float l = dot(s, s), t = l > 1e-6f ? hold(dot(p - s0, s) / l, 0.f, 1.f) : 0.f;
        const V2 q = s0 + s * t;
        const float d = dot(p - q, p - q);
        if (d >= least) return;
        least = d;
        g.on_a = swapped ? q : p;
        g.on_b = swapped ? p : q;
    };
    point(a0, b0, b1, false); point(a1, b0, b1, false); point(b0, a0, a1, true); point(b1, a0, a1, true);
    const V2 d = g.on_b - g.on_a, mid = cb - ca;
    const float cross0 = ra.x * (b0.z - ca.z) - ra.z * (b0.x - ca.x), cross1 = ra.x * (b1.z - ca.z) - ra.z * (b1.x - ca.x);
    const float cross2 = rb.x * (a0.z - cb.z) - rb.z * (a0.x - cb.x), cross3 = rb.x * (a1.z - cb.z) - rb.z * (a1.x - cb.x);
    const bool through = cross0 * cross1 < 0 && cross2 * cross3 < 0;                 // their shoulders cross
    const float l = std::sqrt(least), m = size(mid);
    if (through || l < 1e-3f) { g.d = -(a.deep + b.deep) - l; g.n = m > 1e-3f ? mid * (1 / m) : V2{0, 1}; }
    else { g.d = l - a.deep - b.deep; g.n = d * (1 / l); }
    return g;
}

// ------------------------------------------------------------------------------------------------ a citizen
// What somebody is like when it comes to giving way; from his number, the same all his life.
struct Manners {
    float delay = .4f;                  // seconds she has to be in his view until he has taken her in
    float most = .3f;                   // metres he gives of his path
    float early = 1.5f;                 // seconds ahead that he looks
    float share = .5f;                  // of what is missing between the two; the rest is hers
};
struct Nearby {                         // what he keeps from one step to the next while she is about
    float aware = 0;                    // 1: he has taken her in
    float side = 0, u = 0, given = 0;   // -1 he gives way to his left, 1 to his right; metres a second just now; metres so far
    float turned = 0, turn_v = 0;       // radians, + the right shoulder ahead
    float sway[2] = {}, sway_v[2] = {}; // right, ahead: -1..1
    float ex = 0, ez = 0;               // her hand's push, units a second
    float px = 0, pz = 0;               // what it is to be this step
    float rest = 0;                     // seconds until he goes back to where he stood
    float back = 0;                     // he glances over his shoulder
    float eyes = 0;                     // seconds he looks at her
    float smile = 0;
    float behind_ = 0;                  // seconds that he still means to
    float file = 0;                     // of two who go together: 1 this one has dropped back behind the other
    float after = 0;                    // seconds he looks after her; which way round: + his right
    float round_ = 1;
    float ax = 1, az = 0;               // the line he steps aside on, if he stands
    int hidden = 0;                     // steps until he is asked again whether somebody stands before her
    // A step with a motion of its own, if he stands: which act, seconds in it, how long it goes, the way of it, the share gone
    uint8_t step = 0xFF;
    float step_t = 0, step_last = 1, step_x = 0, step_z = 0, step_done = 0;
    bool live = false;                  // she is within eight metres
    uint8_t touch = 0, swaps = 0;
    bool hand = false, met = false, hit = false;
};

// Is she in his view? Six metres away half of it to each side is sixty degrees, beside him a hundred. 0 no .. 1 before his eyes.
inline float in_view(float dx, float dz, float yaw) {
    const float d = std::sqrt(dx * dx + dz * dz);
    if (d < 1) return 1;
    const float cs = (dx * std::sin(yaw) + dz * std::cos(yaw)) / d;
    const float wide = d < 1.5f * kM ? 1.f : hold(1 - (d / kM - 1.5f) / 4.5f, 0.f, 1.f);
    const float rim = std::cos((60 + 40 * wide) * kPi / 180);
    if (cs < rim) return 0;
    return cs > .5f ? 1.f : .45f;                          // from the corner of the eye it takes longer
}
// The way two paths pass each other. from: from him to her; rel: her velocity as he sees it, his own taken off.
struct Pass { float in = 1e9f; V2 miss; float off = 1e9f; };       // seconds; from him to her when they are nearest
inline Pass pass(V2 from, V2 rel) {
    Pass p;
    const float v2 = dot(rel, rel);
    if (v2 < 100.f) return p;                               // neither comes nearer
    p.in = -dot(from, rel) / v2;
    if (p.in <= 0) { p.in = 1e9f; return p; }
    p.miss = from + rel * p.in;
    p.off = size(p.miss);
    return p;
}

// What he does about her, once he has seen her: his wish of a velocity is changed in place, softly. room_left, room_right:
// units free beside him. go: where he wants to go, a second. Returns true while he gives way.
struct Her { float x = 0, z = 0, vx = 0, vz = 0; };
inline bool give(Nearby& s, const Manners& how, const Body& he, const Her& her, V2& go, float room_left, float room_right, float dt) {
    const float pace = size(go);
    const V2 f = pace > .2f * kM ? go * (1 / pace) : ahead_of(he.yaw), r = right_of(f);
    const V2 to{her.x - he.x, her.z - he.z}, hv{her.vx, her.vz};
    const float still = size(hv) < .35f * kM ? 1.f : 0.f;
    const Pass p = pass(to, hv - go);
    const float wide = .23f * kM + he.half + he.deep, need = wide + .05f * kM, d = size(to);
    const float early = how.early + 1.2f * still;           // whoever only stands there is seen from further off
    float want_u = 0, want_turn = 0, slower = 1;
    bool gives = false;
    if (s.aware >= 1 && p.in < early && p.off < need && dot(to, f) > -.1f * kM) {
        gives = true;
        const float lateral = dot(p.miss, r);
        if (s.side == 0) {
            // Away from where she will be; if that is right before him, where there is room, and in England rather left.
            const float room = (room_right - room_left) / kM;
            s.side = std::fabs(lateral) > .07f * kM ? (lateral > 0 ? -1.f : 1.f) : room > .35f ? 1.f : -1.f;
            s.given = 0;
        }
        const float lack = (need - p.off) / kM;
        // Shoulders first: they do it alone while the gap is not much too small.
        want_turn = hold(lack / .16f, 0.f, 1.f) * .85f * hold((1.0f - p.in) / .45f, 0.f, 1.f);
        const float share = still ? 1.f : how.share, most = still ? .55f : how.most;
        const float left = hold((lack - .06f) * share, 0.f, most - s.given) * (std::max)(0.f, 1.f);
        const float room = (s.side > 0 ? room_right : room_left) / kM;
        want_u = room < .12f ? 0.f : (std::min)(.5f, 2.2f * left);
        // Paths that cross: half a pace shorter lets her by.
        const float cross = pace > 1 && size(hv) > 1 ? std::fabs(f.x * hv.z - f.z * hv.x) / size(hv) : 0.f;
        if (cross > .5f) { slower = 1 - .28f * hold(lack / .3f, 0.f, 1.f); want_u *= .4f; }
        else if (lack > .25f && p.in < .8f) slower = .8f;
    } else if (s.aware < 1 || d > 2.6f * kM || dot(to, f) < 0) { s.side = 0; s.given = 0; s.swaps = 0; }
    s.u = near_to(s.u, want_u * s.side, .9f * dt);
    s.given += std::fabs(s.u) * dt;
    go = go * slower + r * (s.u * kM);
    // Turned so that he looks past her: the shoulder on her side goes back.
    const float past = s.side != 0 ? s.side : 1.f, aim = want_turn * past;
    s.turn_v += ((aim - s.turned) * 60.f - s.turn_v * 14.f) * dt;
    s.turned += s.turn_v * dt;
    return gives;
}
// The same for somebody who stands: half a step aside, a shoulder out of her way. most: metres; can(x, z): may he stand there?
// by: how far he moves in this step. Returns true while he makes way.
// whole: he has a motion for it: then `by` stays nought and `way` says once how far he goes, from where he stands.
template <class Can> bool aside(Nearby& s, const Manners& how, const Body& he, const Her& her, float most, bool coin, Can can, V2& by, float dt, V2* way = nullptr) {
    const V2 to{her.x - he.x, her.z - he.z}, hv{her.vx, her.vz};
    const Pass p = pass(to, hv);
    const float need = .50f * kM;
    float want = 0, turn = 0;
    bool makes = false;
    by = {};
    if (!(he.trait & Firm) && s.aware >= 1 && p.in < (std::min)(how.early, 1.4f) && p.off < need) {
        const V2 across = right_of(hv * (1 / (std::max)(size(hv), 1.f)));
        const V2 f = ahead_of(he.yaw), r = right_of(f);
        makes = true;
        if (s.side == 0) {
            const float on = dot(p.miss, across), try_ = .3f * kM;           // where she passes, seen from him
            s.side = on > .03f * kM ? -1.f : on < -.03f * kM ? 1.f : coin ? -1.f : 1.f;
            if (!can(he.x + across.x * s.side * try_, he.z + across.z * s.side * try_)) s.side = can(he.x - across.x * s.side * try_, he.z - across.z * s.side * try_) ? -s.side : s.side * .001f;
            s.given = 0;
            s.ax = across.x; s.az = across.z;
        }
        const float lack = (need - p.off) / kM, left = hold((lack - .05f) * (std::min)(1.f, how.share * 1.4f), 0.f, (std::max)(0.f, most - s.given));
        if (std::fabs(s.side) > .5f) want = s.side * (std::min)(.45f, 2.4f * left);
        if (way && left >= .10f && std::fabs(s.side) > .5f && s.given == 0 && s.u == 0) {
            const V2 to_ = across * (s.side * left * kM);
            // Only what is a step to the side for him; forwards or back his feet find their own way.
            if (std::fabs(dot(to_, r)) > 1.2f * std::fabs(dot(to_, f)) && can(he.x + to_.x * 1.3f, he.z + to_.z * 1.3f)) { *way = to_; s.given = left; want = 0; }
        }
        turn = -dot(to, r) / (std::max)(size(to), 1.f) * .7f * hold(lack / .2f, 0.f, 1.f);        // the shoulder on her side goes back
    } else if (p.in > 1.6f) { s.side = 0; s.given = 0; }
    s.u = near_to(s.u, want, .9f * dt);
    if (s.u != 0) {
        const V2 go = V2{s.ax, s.az} * (s.u * kM * dt);
        const float k = (s.u > 0 ? .1f : -.1f) * kM;
        if (can(he.x + go.x + s.ax * k, he.z + go.z + s.az * k)) by = go; else s.u = 0;
        s.given += std::fabs(s.u) * dt;
    }
    s.turn_v += ((turn - s.turned) * 45.f - s.turn_v * 12.f) * dt;
    s.turned += s.turn_v * dt;
    return makes;
}
// The body after a push: a damped swing, at its furthest after a sixth of a second.
inline void swing(Nearby& s, float dt) {
    for (int k = 0; k < 2; ++k) {
        s.sway_v[k] += (-s.sway[k] * 70.f - s.sway_v[k] * 9.f) * dt;
        s.sway[k] = hold(s.sway[k] + s.sway_v[k] * dt, -1.f, 1.f);
    }
}
inline void knock(Nearby& s, V2 way, float yaw, float hard) {           // way: of length one, where it sends him
    const V2 f = ahead_of(yaw), r = right_of(f);
    s.sway_v[0] += dot(way, r) * hard * 13.f;
    s.sway_v[1] += dot(way, f) * hard * 13.f;
}

// ------------------------------------------------------------------------------------------------ Lara
enum How : uint8_t { NoTouch, Brushed, RunInto };
struct Push {                           // what she does to one of them in a step
    int who = -1;
    float dx = 0, dz = 0;               // units a second he is moved by her hand or her shoulder
    float nx = 0, nz = 0, hard = 0;     // a knock: which way, how hard; hard 0: none
    uint8_t touch = 0;                  // How, in the step it begins
    bool hand = false, thick = false, behind = false;
    bool body = false;                  // shoulder against shoulder: he goes at once, not gently
};
struct Hand {                           // 0 her right one, 1 her left one
    int who = -1;
    float w = 0;                        // 0 at her side .. 1 on him
    float x = 0, y = 0, z = 0;          // on him: city units
    float for_ = 0;                     // seconds it has been out
    bool on = false;                    // the palm is really there: only now does it move him
    float rx = 0, rz = 0;               // from her middle: where it goes back from, when he is past
};
struct Shape {                          // how she bears herself; for home_motion.inl
    float turned = 0;                   // radians, + the right shoulder ahead
    float slip = 0;                     // 0..1 sideways through a gap; which: + the right shoulder leads
    float which = 1;
    float lean = 0;                     // into the crowd
    float stagger = 0;                  // seconds since she ran head on into somebody; 0 no
    float pace = 1;                     // share of her ordinary speed
    Hand hand[2];
};
struct Way {                            // may that one stand there? city units
    bool (*free)(void* own, int who, float x, float z) = nullptr;
    void* own = nullptr;
};
struct Going {
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;       // where she was, where her legs have taken her
    float yaw = 0;
    float left = 1e9f, right = 1e9f;    // units from her middle to the next wall or stall, at her sides and a little ahead
    bool armed = false;                 // her hands are not free
    float strength = 1;                 // trr.ini: 0..1.5
};
constexpr int kNear = 24, kPushes = 12;
struct Outcome { float x = 0, z = 0; int n = 0; Push push[kPushes]; bool stagger = false; int crowd = 0; };

class Lara {
public:
    const Shape& shape() const { return is_; }
    float held() const { return held_; }        // seconds she has wanted to go and hardly could
    void clear() { *this = Lara(); }
    // The caller has her stand somewhere else now, or she rides: nothing goes over from what was.
    void step(const Going& g, const Body* all, int n, const Way& way, float dt, Outcome& out) {
        out = Outcome();
        out.x = g.x1; out.z = g.z1;
        const V2 from{g.x0, g.z0}, done = V2{g.x1, g.z1} - from;
        const float len = size(done), speed = len / dt;
        const bool goes = speed > .25f * kM, runs = speed > 2.2f * kM, darts = speed > 4.2f * kM;
        const V2 d = goes ? done * (1 / len) : ahead_of(g.yaw), r = right_of(d);
        Body she = grown(g.x1, g.z1, std::atan2(d.x, d.z) + shoulders());
        she.half = .10f * kM; she.deep = .11f * kM;
        const float slim = she.deep + she.half * .42f, full = she.deep + she.half;

        // ---- who is in her way, and when
        struct Met { int i; float a, m, w, l, t, k, cap; bool fixed; } met[kNear];
        int c = 0;
        float thick = 0;
        const float ahead = runs ? .60f : .85f;
        for (int i = 0; i < n && c < kNear; ++i) {
            const Body& b = all[i];
            const V2 to{b.x - from.x, b.z - from.z}, v{b.vx, b.vz};
            const float a = dot(to, d), m = dot(to, r);
            if (a > 0 && a < 1.7f * kM && std::fabs(m) < 1.05f * kM) thick += 1 - .4f * a / (1.7f * kM);
            if (!goes) continue;
            const float w = reach_along(b, r) + (b.trait & Wide ? .25f * kM : 0.f), l = reach_along(b, d) + (b.trait & Wide ? .2f * kM : 0.f);
            if (a < -(l + full)) continue;
            const float closing = speed - dot(v, d), room = a - l - she.deep;
            float t = room <= 0 ? 0.f : closing > .15f * kM ? room / closing : 9.f;
            if (t > ahead) continue;
            Met& q = met[c++];
            q.i = i; q.a = a; q.w = w; q.l = l; q.t = t;
            q.m = m + dot(v, r) * (std::min)(t, .5f);
            const bool fixed = q.fixed = (b.trait & (Firm | Sits)) != 0;
            q.k = b.trait & Young ? 4.f : fixed || b.trait & Wide ? 3.f : b.trait & Aged ? 2.f : 1.f;
            q.cap = fixed ? 0.f : (b.trait & Young ? .35f : b.trait & Aged ? .5f : darts ? 2.2f : runs ? 1.5f : .8f) * (b.trait & Tight ? .5f : 1.f) * kM;
        }
        out.crowd = int(thick + .5f);
        calm_ = (std::max)(0.f, calm_ - dt);
        thick_ += (thick - thick_) * (std::min)(1.f, dt * 3.5f);
        // ---- a hand's breadth to one side
        float best = 0;
        bool heavy = false;
        for (int i = 0; i < c; ++i) heavy = heavy || met[i].k >= 3;
        const float most = (heavy ? .55f : .30f) * kM;
        const auto lack = [&](const Met& q, float at, float hers) { return q.w + hers + .012f * kM - std::fabs(q.m - at); };
        if (c) {
            float least = 1e30f;
            for (int k = -11; k <= 11; ++k) {
                const float at = k * .05f * kM;
                if (std::fabs(at) > most) continue;
                float cost = .10f * std::fabs(at) + .10f * std::fabs(at - led_);
                for (int i = 0; i < c; ++i) {
                    const Met& q = met[i];
                    const float soon = 1.25f - q.t / ahead;
                    cost += q.k * soon * ((std::max)(0.f, lack(q, at, slim)) + .35f * (std::max)(0.f, lack(q, at, full)));
                }
                if ((at > 0 && at + full > g.right) || (at < 0 && full - at > g.left)) cost += 1.f * kM;
                if (cost < least) { least = cost; best = at; }
            }
        }
        led_ = best;
        float first = ahead;
        for (int i = 0; i < c; ++i) if (lack(met[i], 0, full) > 0) first = (std::min)(first, met[i].t);
        const float quick = (runs ? 1.0f : .55f) * kM;
        u_ = near_to(u_, goes ? hold(best / (std::max)(first, .22f), -quick, quick) : 0.f, 5.f * kM * dt);

        // ---- shoulders, and what is still missing
        float turn = 0, slow = 1, left = 1e9f, right = 1e9f, gate = 9;
        for (int i = 0; i < c; ++i) {
            const Met& q = met[i];
            const float s = q.m - best > 0 ? 1.f : -1.f, space = std::fabs(q.m - best) - q.w, miss = lack(q, best, full);
            if (space > .75f * kM) continue;
            if (q.t < .5f) { if (s > 0) right = (std::min)(right, space); else left = (std::min)(left, space); gate = (std::min)(gate, q.t); }
            if (miss <= 0) continue;
            const float need = std::acos(hold((space - she.deep) / she.half, .30f, 1.f));
            const float beside = hold(1 - (q.a - .15f * kM) / (.35f * kM), 0.f, 1.f);        // 0 before her, 1 at her side
            const float mine = (-s * need) * beside + s * .33f * (1 - beside);
            if (std::fabs(mine) > std::fabs(turn)) turn = mine;
            const float still_ = (std::max)(0.f, lack(q, best, slim) - (q.fixed ? 0.f : q.cap * (std::max)(.1f, q.t) * .6f));
            slow = (std::min)(slow, 1 - hold(still_ / (.30f * kM), 0.f, 1.f) * (runs ? .5f : .45f));
        }
        const bool narrow = goes && left + right < 1.3f * 2 * full && left + right > 0 && gate < .35f;
        if (narrow) {
            if (is_.slip < .05f) is_.which = left < right ? 1.f : -1.f;                       // away from the nearer one
            turn = is_.which * hold(1.2f - .9f * ((left + right) / (2 * full) - .75f), .7f, 1.2f);
        }
        is_.slip = near_to(is_.slip, narrow ? 1.f : 0.f, dt * (narrow ? 5.f : 3.2f));
        turn_v_ += ((turn - is_.turned) * 90.f - turn_v_ * 17.f) * dt;
        is_.turned += turn_v_ * dt;

        // ---- speed
        const float dense = 1 - .36f * hold((thick_ - 1.4f) / 3.6f, 0.f, 1.f) * (std::min)(g.strength, 1.4f);
        float want = goes ? (std::max)((std::min)(dense, slow), runs ? .5f : .55f) : 1.f;
        if (is_.stagger > 0) want = .5f;
        is_.pace = near_to(is_.pace, want, dt * (want < is_.pace ? (runs ? 6.f : 3.5f) : 2.2f));
        is_.lean = near_to(is_.lean, goes ? hold(thick_ / 5, 0.f, 1.f) : 0.f, dt * 2);
        V2 p = goes ? from + d * (len * is_.pace) + r * (u_ * dt) : V2{g.x1, g.z1};
        if (is_.stagger > 0) {                              // a step back, by the way the take goes; for seven tenths of a second the steering is not hers
            const float a = is_.stagger * 30, b = (std::min)(a + dt * 30, float(kStaggers));
            p = from + back_ * (back_way(b) - back_way(a));
            if ((is_.stagger += dt) * 30 >= kStaggers) is_.stagger = 0;
        }

        // ---- bodies: he goes as far as he can be moved, she the rest
        she.x = p.x; she.z = p.z;
        she.yaw = std::atan2(d.x, d.z) + shoulders();
        const float press = 1 + 3 * hold(held_ - .35f, 0.f, 1.f);
        const float soft = (.012f + .10f * hold((held_ - .7f) / .8f, 0.f, 1.f)) * kM;
        struct Moved { V2 by; float near_; V2 n; bool on; } moved[kNear] = {};
        const int m = (std::min)(n, kNear);
        for (int i = 0; i < m; ++i) moved[i].near_ = 1e9f;
        for (int round = 0; round < 3; ++round)
            for (int i = 0; i < m; ++i) {
                Body b = all[i];
                b.x += b.vx * dt + moved[i].by.x; b.z += b.vz * dt + moved[i].by.z;
                const float ax = b.x - she.x, az = b.z - she.z;
                if (ax * ax + az * az > .9f * .9f * kM * kM) continue;
                const Gap q = gap(she, b);
                if (q.d < moved[i].near_) { moved[i].near_ = q.d; moved[i].n = q.n; }
                const float over = -q.d - soft;
                if (over <= 0) continue;
                const bool fixed = (b.trait & (Firm | Sits)) != 0;
                float his = 0;
                if (!fixed) {
                    const float cap = (b.trait & Young ? .5f : b.trait & Aged ? .6f : darts ? 2.4f : runs ? 1.7f : 1.0f) * (b.trait & Tight ? .5f : 1.f) * press * kM * dt;
                    his = (std::min)(over * (b.trait & Young ? .3f : goes ? .75f : 1.f), (std::max)(0.f, cap - size(moved[i].by)));
                    const V2 to = moved[i].by + q.n * his;
                    if (way.free && !way.free(way.own, b.who, all[i].x + to.x * 3, all[i].z + to.z * 3)) his = 0;
                    moved[i].by = moved[i].by + q.n * his;
                }
                moved[i].on = true;
                if (held_ > 1.7f) continue;                 // nobody keeps her for ever
                if (!goes) continue;                        // whoever stands, stands: a talk or a prompt goes by where she is
                V2 back = q.n * -(over - his);
                // Off him to the side rather than backwards.
                const float against = -dot(back, d);
                if (against > 0) {
                    const float keep = (std::min)(against, len * is_.pace * .8f), side = dot(back, r);
                    const float aside = (against - keep) * .5f + .25f * against;
                    back = d * -keep + r * (side + (side != 0 ? (side > 0 ? aside : -aside) : (best >= 0 ? aside : -aside)));
                }
                const float bl = size(back), top = (runs ? .11f : .07f) * kM;
                if (bl > top) back = back * (top / bl);
                const float off = dot(back, r);
                if ((off > 0 && full > g.right) || (off < 0 && full > g.left)) back = back - r * off;
                she.x += back.x; she.z += back.z;
            }
        if (goes && is_.stagger <= 0) {                     // a touch holds her up or leads her aside; it never carries her along
            const V2 gone = V2{she.x, she.z} - from;
            const float fast = dot(gone, d) - (std::max)(len * is_.pace, dot(p - from, d));
            if (fast > 0) { she.x -= d.x * fast; she.z -= d.z * fast; }
            const float off = dot(V2{she.x, she.z} - from, r), most_ = (runs ? 1.4f : .7f) * kM * dt;    // nor is she thrown aside, her own steering in it
            if (std::fabs(off) > most_) { const float k = off > 0 ? off - most_ : off + most_; she.x -= r.x * k; she.z -= r.z * k; }
        }
        out.x = she.x; out.z = she.z;
        const float on = dot(V2{she.x, she.z} - from, d);
        held_ = goes && on < .3f * len ? held_ + dt : (std::max)(0.f, held_ - 2 * dt);

        // ---- hands
        reach(g, all, met, c, best, d, r, she, runs, goes, dt);
        // ---- what they feel of it
        for (Touched& o : was_) if (o.who >= 0 && (o.ago += dt) > 1.2f) o.who = -1;
        for (int i = 0; i < m && out.n < kPushes; ++i) {
            const Body& b = all[i];
            const bool hand = (is_.hand[0].who == b.who && is_.hand[0].on) || (is_.hand[1].who == b.who && is_.hand[1].on);
            const bool body = moved[i].near_ < .012f * kM;
            if (!hand && !body) continue;
            Push& q = out.push[out.n++];
            q.who = b.who;
            q.hand = hand;
            q.body = moved[i].on;
            q.thick = thick_ > 2.6f;
            const V2 mine = V2{she.x, she.z} - from, v{b.vx, b.vz}, rel = mine * (1 / dt) - v;
            V2 to = moved[i].by * (1 / dt);
            const bool fixed = (b.trait & (Firm | Sits)) != 0;
            if (hand && goes && !fixed)
                for (int k = 0; k < c; ++k) {
                    if (met[k].i != i) continue;
                    // The palm leads him to the side, out of her way and never further.
                    const float s = met[k].m - best > 0 ? 1.f : -1.f, miss = lack(met[k], best, slim + .4f * (full - slim));
                    if (miss > 0) {
                        const float v_ = (std::min)(met[k].cap, miss / (std::max)(met[k].t, .2f));
                        const V2 lead = r * (s * v_) + d * (.25f * v_);
                        const V2 at = lead * .25f;
                        if (!way.free || way.free(way.own, b.who, b.x + at.x, b.z + at.z)) { if (size(lead) > size(to)) to = lead; }
                    }
                }
            q.dx = to.x; q.dz = to.z;
            q.behind = dot(ahead_of(b.yaw), V2{b.x - she.x, b.z - she.z}) > .3f * size(V2{b.x - she.x, b.z - she.z});
            Touched* old = nullptr;
            Touched* spare = &was_[0];
            for (Touched& o : was_) { if (o.who == b.who) old = &o; if (o.who < 0 || o.ago > spare->ago) spare = &o; }
            const float into = dot(rel, moved[i].n) / kM;   // metres a second, at the moment the bodies meet
            const bool hits = body && into > 2.1f && dot(moved[i].n, d) > .45f && !(b.trait & Young);
            if (!old) {
                spare->who = b.who; spare->ago = 0; spare->hit = hits;
                q.touch = hits ? RunInto : Brushed;
            } else {
                old->ago = 0;
                if (hits && !old->hit) { old->hit = true; q.touch = RunInto; }
            }
            if (q.touch) {
                const V2 n1 = body ? moved[i].n : size(to) > 1 ? to * (1 / size(to)) : d;
                q.nx = n1.x; q.nz = n1.z;
                q.hard = (q.touch == RunInto ? (darts ? 1.f : .8f) : runs ? .55f : .28f) * (b.trait & (Young | Aged) ? .4f : fixed ? .5f : 1.f);
                if (q.touch == RunInto && speed * is_.pace > 3.9f * kM && dot(n1, d) > .7f && is_.stagger <= 0 && calm_ <= 0) { is_.stagger = dt; back_ = d; calm_ = 4; out.stagger = true; }
            }
        }
    }

private:
    static float back_way(float frames) {                   // units along her way since the bump
        const float at = crowd_clips::kBump + frames;
        const int k = (std::min)(int(at), crowd_clips::kStaggerFrames - 2);
        return crowd_clips::kStagger[k] + (at - k) * float(crowd_clips::kStagger[k + 1] - crowd_clips::kStagger[k]);
    }
    float shoulders() const { return -is_.turned; }                         // the right shoulder ahead: her chest looks to the left
    struct Touched { int who = -1; float ago = 0; bool hit = false; };
    template <class M> void reach(const Going& g, const Body* all, const M* met, int c, float best, V2 d, V2 r, const Body& she, bool runs, bool goes, float dt) {
        // In a throng the hand goes out to those who only stand close, too; it moves nobody who is not in her way.
        const float wide = (.06f + .10f * hold((thick_ - 1) / 2, 0.f, 1.f)) * kM;
        for (int k = 0; k < 2; ++k) {
            Hand& h = is_.hand[k];
            const float s = k ? -1.f : 1.f;
            const V2 at{she.x, she.z}, joint = at + r * (s * .17f * kM);
            // near_: from her shoulder. Nearer than a forearm there is no hand between them any more, only the shoulder.
            const auto place = [&](const Body& b, V2& on, float& far_, float& near_) {
                Body dot_ = grown(joint.x, joint.z, 0);
                dot_.half = 0; dot_.deep = 0;
                const Gap q = gap(dot_, b);
                on = V2{joint.x, joint.z} + q.n * (q.d + .02f * kM);
                far_ = size(on - at);
                near_ = q.d;
            };
            // Still on him?
            int keep = -1;
            float least = 1e9f;
            int take = -1;
            for (int i = 0; goes && !g.armed && i < c; ++i) {
                const Body& b = all[met[i].i];
                const float side = met[i].m - best;
                if (side * s < -.06f * kM || (b.trait & (Sits | Wide)) || is_.hand[1 - k].who == b.who) continue;
                const float miss = met[i].w + she.half + she.deep + wide - std::fabs(side);
                V2 on; float far_, close_;
                place(b, on, far_, close_);
                const float along = dot(on - at, d);
                if (h.who == b.who) { if (along > (runs ? .04f : -.03f) * kM && close_ > (runs ? .16f : .10f) * kM && (far_ < .64f * kM || (h.for_ < .25f && far_ < .95f * kM))) keep = met[i].i; continue; }
                if (miss <= 0 || far_ > (runs ? .90f : .64f) * kM || along < .10f * kM || close_ < .26f * kM) continue;
                if (far_ < least) { least = far_; take = met[i].i; }
            }
            if (h.who >= 0 && keep < 0) { h.on = false; h.w = near_to(h.w, 0.f, dt / .22f); if (h.w <= 0) h = Hand(); else { h.x = she.x + h.rx; h.z = she.z + h.rz; } }
            if (h.who < 0 && take >= 0) { h.who = all[take].who; h.w = 0; h.for_ = 0; keep = take; }
            if (keep < 0) continue;
            const Body& b = all[keep];
            V2 on; float far_, close_;
            place(b, on, far_, close_);
            h.for_ += dt;
            h.w = near_to(h.w, 1.f, dt / (runs ? .15f : .22f));
            h.on = h.w > .7f && far_ < .62f * kM && dot(on - at, d) < .42f * kM;            // her arm is short: .58 m from her middle to the palm, and a little by the shoulder
            h.x = on.x; h.z = on.z;
            h.rx = on.x - she.x; h.rz = on.z - she.z;
            h.y = b.y + b.tall * kM * (b.trait & Young ? .80f : .72f);
        }
    }
    Shape is_;
    V2 back_;                           // the way she went when she ran into him
    Touched was_[12];
    float u_ = 0, led_ = 0, turn_v_ = 0, thick_ = 0, held_ = 0;
    float calm_ = 0;                    // seconds until she can stagger again
};
} }
