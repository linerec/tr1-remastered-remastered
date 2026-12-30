// What the people by the water call the Landlord: where every part of it is at a given second of its visit, and what sky and sea do with it
// (SEA.md). Pure arithmetic: no game, no renderer, the same for the same second and lot. Metres; x east, y up from the water, z north.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trmod { namespace seaevent {
struct P3 { float x = 0, y = 0, z = 0; };
inline P3 operator+(P3 a, P3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P3 operator-(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P3 operator*(P3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(P3 a) { return std::sqrt(dot(a, a)); }
inline P3 unit(P3 a) { const float l = length(a); return l > 1e-6f ? a * (1 / l) : P3{0, 1, 0}; }
inline P3 mix(P3 a, P3 b, float k) { return a + (b - a) * k; }
inline float mix(float a, float b, float k) { return a + (b - a) * k; }
inline float ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
inline float ramp(float t, float a, float b) { return ease((t - a) / (b - a)); }
inline float lot(uint32_t n) { n ^= n >> 15; n *= 0x2c1b3c6du; n ^= n >> 12; n *= 0x297a2d39u; n ^= n >> 15; return float(n & 0xFFFFu) / 65535.f; }

enum : int { kLegs = 6, kLegBones = 8, kBody = 9, kNeck = 6, kVanes = 19, kBones = kLegs * kLegBones + kBody + kNeck + kVanes * 3 + 1 };
enum Sort : uint8_t { Leg, Trunk, Neck, Vane, Head };
struct Bone { P3 a, b; float ra = 0, rb = 0; Sort sort = Leg; };
struct Foot { P3 at, knee; float lifted = 0, since = 99; };      // where it meets the water, the knee over it; 1: high out of it; seconds since it came down
struct Giant {
    Bone bone[kBones];
    Foot foot[kLegs];
    P3 eye, looks;                                               // its middle, whither it is turned
    float eye_r = 118, lid = 0, glow = 0;                         // 0 open .. 1 shut; the light in it
};
struct Weather {                                                 // over the town's own
    float fog = 0, rain = 0, wind = 0, storm = 0, ebb = 0;       // ebb: how far the sea has drawn back, 0..1
    float seen = 0;                                              // how dark it stands in the fog
    float flash = 0; P3 flash_from;                              // lightning now, and the way to it
    float gloom = 0;                                             // the day goes out of the fog
    float hush = 0;                                              // gulls and small sounds gone
};
constexpr float kLength = 110;                                   // seconds
constexpr float kDeep = 60, kStride = 700, kStand = 2 / 3.f, kUnder = 600;      // the sea's depth out there; a step; share of it a foot stands; the belly's height
struct Place { float x = 0, z = 0, out = 100; int course = 0; };      // course: 0 it comes and passes, 1 it has stood there all along, 2 it rises out of the sea
// the place she looks from; out: the bearing of the open sea, degrees from north by east

// Whither it has walked (metres) after so many seconds: it stands, sets off, stops before her, goes.
inline float walked(float t) {
    const float v = 14.6f;                                       // a pendulum of that length swings no faster
    const auto run = [v](float s, float on, float off) {         // speed grows for six seconds, and falls for eight
        const auto part = [](float x, float d) { x = x < 0 ? 0 : x; return x < d ? x * x * x / (d * d) - x * x * x * x / (2 * d * d * d) : x - d / 2; };
        return v * (part(s - on, 6) - part(s - off, 8));
    };
    return run(t, 25, 63) + run(t, 81, 400);
}
struct Path { P3 from, along, out; };
inline Path path(const Place& at) {
    const float b = at.out * 3.14159265f / 180, h = b - 1.5708f;                 // it goes from the right to the left of who looks out
    Path p;
    p.out = {std::sin(b), 0, std::cos(b)}; p.along = {std::sin(h), 0, std::cos(h)};
    p.from = P3{at.x, 0, at.z} + p.out * 545 + p.along * -700;
    return p;
}
// Two knees: the upper to the front, the lower a little back, so that the three lengths meet both ends.
inline void leg(P3 hip, P3 foot, P3 front, Bone* out) {
    const float l1 = 315, l2 = 275, l3 = 225;
    const P3 d = foot - hip, u = unit(d);
    P3 f = front - u * dot(front, u); f = unit(f);
    const float far_ = length(d);
    P3 k1, k2;
    const auto knees = [&](float a) {
        k1 = hip + (u * std::cos(a) + f * std::sin(a)) * l1;
        k2 = foot - (u * std::cos(a * .55f) + f * std::sin(a * .55f)) * l3;      // seen from the foot it leans the other way
        return length(k2 - k1);
    };
    float lo = 0, hi = 1.45f;
    if (far_ >= l1 + l2 + l3 - 1) knees(0);
    else { for (int i = 0; i < 18; ++i) { const float m = .5f * (lo + hi); (knees(m) < l2 ? lo : hi) = m; } }
    // Grown, not jointed: each knee is a bow between the middles of the two bones beside it, a little thicker where it bends.
    const P3 m0 = mix(hip, k1, .52f), m1 = mix(k1, k2, .5f), m2 = mix(k2, foot, .46f);
    int n = 0; P3 was = m0; float fat = 38;
    out[n++] = {hip, m0, 48, fat, Leg};
    const auto bow = [&](P3 a, P3 knee, P3 b, float ra, float rk, float rb) {
        for (int k = 1; k <= 3; ++k) {
            const float q = float(k) / 3; const P3 p = mix(mix(a, knee, q), mix(knee, b, q), q);
            const float r = ra + (rb - ra) * q + (rk - .5f * (ra + rb)) * 4 * q * (1 - q);
            out[n++] = {was, p, fat, r, Leg}; was = p; fat = r;
        }
    };
    bow(m0, k1, m1, 38, 35, 27); bow(m1, k2, m2, 27, 29, 27);
    out[n++] = {was, foot, fat, 47, Leg};
}
inline Giant giant(float t, const Place& at) {
    static const float hips[3] = {700, -20, -780};
    Giant g;
    const Path way = path(at);
    const bool stands = at.course != 0, rises = at.course == 2;
    const float s = stands && t < 81 ? walked(76) : walked(t), cycle = s / kStride, gone = ramp(t, 82, 107);
    const float sinks = (std::max)(ramp(t, 80, 97), rises ? 1 - ramp(t, 20, 55) : 0.f), under = (std::max)(ramp(t, 96, 108), rises ? 1 - ramp(t, 11, 28) : 0.f);
    const float sway = std::sin(6.2831853f * cycle), breath = std::sin(t * .42f);
    const float up = kUnder + 95 + 9 * std::sin(12.566f * cycle) + 5 * breath - 720 * sinks - 330 * under;       // the sea bed falls away under it: at last only its back is over the water
    // It turns out to sea when it goes.
    const float turn = -.95f * gone;
    const P3 along = way.along * std::cos(turn) + way.out * -std::sin(turn), out = way.out * std::cos(turn) + way.along * std::sin(turn);
    const P3 mid = way.from + way.along * s + way.out * (330 * gone) + out * (14 * sway) + P3{0, up, 0};
    const auto spot = [&](float a, float o, float h) { return mid + along * a + out * o + P3{0, h, 0}; };
    int n = 0;
    for (int i = 0; i < kLegs; ++i) {
        const float side = i & 1 ? 1.f : -1.f, off = float(i / 2) / 3 + (i & 1 ? .5f : 0.f), c = cycle + off, round_ = std::floor(c), k = c - round_;
        const float land = (round_ - off + kStand / 2) * kStride, next = land + kStride;                // where the body's middle is when the foot stands under its hip
        const float w = ease((k - kStand) / (1 - kStand)), high = k > kStand ? std::sin(3.14159265f * std::pow((k - kStand) / (1 - kStand), .8f)) : 0.f;
        const float x = land + (next - land) * w;
        const P3 base = way.from + way.along * (x + hips[i / 2]) + way.out * (side * 255);
        const P3 foot = base * 1.f + P3{0, -kDeep - 760 * sinks - 330 * under + 165 * high, 0} + way.out * (330 * gone);
        const P3 hip = spot(hips[i / 2], side * 120, -20);
        leg(hip, foot, along, g.bone + n); n += kLegBones;
        g.foot[i] = {{foot.x, 0, foot.z}, g.bone[n - 1].a, sinks > 0 ? 0.f : high, t > (stands ? 81 : 25) ? k * kStride / 14.6f : 99.f};
    }
    // The trunk: the underside of a storm cloud.
    static const float wide[kBody + 1] = {40, 88, 128, 150, 142, 158, 149, 132, 104, 66};
    const auto spine = [&](float q) {                                            // q 0 tail .. 1 front
        const float a = -1120 + 2000 * q;
        return spot(a, 34 * std::sin(q * 5.1f + 1 + .5f * sway), 105 * std::sin(q * 3.05f) - 60 + 10 * std::sin(q * 7 - 6.28f * cycle));
    };
    for (int i = 0; i < kBody; ++i) g.bone[n++] = {spine(float(i) / kBody), spine(float(i + 1) / kBody), wide[i], wide[i + 1], Trunk};
    // The neck droops; the eye hangs before the body, and comes down to look.
    const float look = ramp(t, 60, 74) * (1 - ramp(t, 80, 92));
    const P3 root = spine(1);
    const float az = (at.out - 45) * 3.14159265f / 180;
    const P3 rest = root + along * 215 + out * -40 + P3{0, -330 + 12 * breath, 0};
    const P3 near_ = P3{at.x, 0, at.z} + P3{std::sin(az), 0, std::cos(az)} * 470 + P3{0, 150 + 5 * breath, 0};
    g.eye = mix(rest, near_, look) + P3{0, 90 * std::sin(3.14159265f * look), 0};
    float lift = 0;
    {   // as long as it is, whatever it does
        float lo = 0, hi = 700;
        for (int i = 0; i < 14; ++i) {
            const float m = .5f * (lo + hi); const P3 c = mix(root, g.eye, .5f) + P3{0, m, 0} + along * (m * .5f);
            float l = 0; P3 was = root;
            for (int k = 1; k <= 8; ++k) { const float q = k / 8.f; const P3 p = mix(mix(root, c, q), mix(c, g.eye, q), q); l += length(p - was); was = p; }
            (l < 760 ? lo : hi) = m;
        }
        lift = lo;
    }
    const P3 c = mix(root, g.eye, .5f) + P3{0, lift, 0} + along * (lift * .5f);
    for (int k = 0; k < kNeck; ++k) {
        const auto on = [&](float q) { return mix(mix(root, c, q), mix(c, g.eye, q), q); };
        const float a = float(k) / kNeck, b = float(k + 1) / kNeck;
        g.bone[n++] = {on(a), on(b), mix(62, 34, a), mix(62, 34, b), Neck};
    }
    // The vanes of the back, no two alike.
    for (int i = 0; i < kVanes; ++i) {
        const float q = .05f + .86f * (float(i) + .5f * lot(i * 7 + 1)) / kVanes, h = (90 + 160 * lot(i * 7 + 2)) * (i % 7 == 3 ? .45f : 1.f) * (.55f + .45f * std::sin(3.1416f * q));
        const int j = (std::min)(kBody - 1, int(q * kBody));
        const float r = mix(wide[j], wide[j + 1], q * kBody - float(j));
        const P3 foot = spine(q) + P3{0, r * .8f, 0} + out * (60 * (lot(i * 7 + 3) - .5f));
        const P3 tip = foot + P3{0, h, 0} + along * (-h * (.25f + .45f * lot(i * 7 + 4)) - 6 * std::sin(6.28f * cycle + float(i) * .4f)) + out * (h * .5f * (lot(i * 7 + 5) - .5f));
        // Bent like a horn; what has broken off ends blunt.
        const float thick = 13 + 7 * lot(i * 7 + 6); const bool stump = i % 7 == 3;
        const P3 bend = mix(foot, tip, .5f) + along * (h * .22f) + P3{0, h * .09f, 0};
        P3 was = foot; float fat = thick;
        for (int k = 1; k <= 3; ++k) {
            const float u = float(k) / 3; const P3 p = mix(mix(foot, bend, u), mix(bend, tip, u), u); const float f = stump ? thick * (1 - .35f * u) : (std::max)(1.4f, thick * (1 - u * u));
            g.bone[n++] = {was, p, fat, f, Vane}; was = p; fat = f;
        }
    }
    // First the moon; it shuts, and one knows. Half open when it looks.
    g.looks = unit(mix(along + P3{0, -.25f, 0}, unit(P3{at.x, 4, at.z} - g.eye), .55f + .45f * look));
    g.bone[n++] = {g.eye - g.looks * 30, g.eye - g.looks * 8, g.eye_r * .90f, g.eye_r * .97f, Head};
    g.lid = ramp(t, 22.5f, 27.5f) * (1 - ramp(t, 33, 36.5f));
    g.lid = (std::max)(g.lid, ramp(t, 57, 60) * (1 - .62f * ramp(t, 69, 73.5f) + .62f * ramp(t, 77.6f, 78.3f) * (1 - ramp(t, 78.9f, 79.9f))));
    g.lid = (std::max)(g.lid, ramp(t, 84, 88));
    if (stands && t < 62) g.lid = 1;                              // no moon beforehand: nothing says that it is there
    g.glow = (stands ? ramp(t, 58, 64) : ramp(t, 3, 12)) * (1 - ramp(t, 92, 98));
    return g;
}
// Lightning: strokes that flicker two or three times, each a tenth of a second.
struct Stroke { float at, power, az; };
inline const Stroke* strokes(int& n) {
    static const Stroke all[] = {{19.4f, .34f, 12}, {29.3f, .28f, 62}, {36.2f, 1.f, -6}, {36.75f, .8f, -14}, {47.5f, .34f, 40}, {55.2f, .42f, -30}, {86.5f, .55f, 8}, {93.2f, .85f, 24}, {99.5f, .3f, 40}};
    n = int(sizeof all / sizeof *all);
    return all;
}
inline Weather weather(float t, const Place& at) {
    Weather w;
    const float on = ramp(t, 0, 9), off = 1 - ramp(t, 96, kLength);
    w.fog = .70f * on * off + .22f * ramp(t, 24, 40) * off;
    w.rain = (.18f * ramp(t, 9, 14) + .62f * ramp(t, 30, 38)) * (1 - .55f * ramp(t, 68, 74) * (1 - ramp(t, 80, 84))) * off;
    w.wind = .12f * off + .75f * ramp(t, 32, 44) * (1 - .8f * ramp(t, 68, 73) * (1 - ramp(t, 80, 85))) * off;
    w.storm = (.08f + .80f * ramp(t, 38, 50) + .12f * ramp(t, 82, 90)) * (1 - .55f * ramp(t, 67, 73) * (1 - ramp(t, 81, 86))) * off;
    w.ebb = ramp(t, 1, 11) * (1 - ramp(t, 39, 47));
    w.gloom = (.42f * ramp(t, 3, 14) + .30f * ramp(t, 28, 38)) * off;
    w.hush = ramp(t, 0, 2) * (1 - ramp(t, 100, kLength));
    w.seen = .11f * ramp(t, 8, 18) + .20f * ramp(t, 38, 46) + .04f * ramp(t, 62, 72);
    w.seen *= 1 - ramp(t, 100, 108);
    if (at.course == 1) w.seen *= .35f + .65f * ramp(t, 36, 44);     // the great lightning shows it
    int n; const Stroke* s = strokes(n);
    for (int i = 0; i < n; ++i) {
        const float d = t - s[i].at;
        if (d < 0 || d > .75f) continue;
        const float f = s[i].power * (std::exp(-d / .07f) + .75f * (d > .16f) * std::exp(-(d - .16f) / .05f) + .45f * (d > .31f) * std::exp(-(d - .31f) / .12f));
        if (f > w.flash) { const float a = (at.out + s[i].az) * 3.14159265f / 180; w.flash = f; w.flash_from = {std::sin(a) * .94f, .34f, std::cos(a) * .94f}; }
    }
    return w;
}
} }
