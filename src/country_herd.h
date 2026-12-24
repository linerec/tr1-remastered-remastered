// Sheep and cows on their pastures: where each stands, whether it grazes, looks up, walks on or lies, and how its parts
// are turned. Their legs go by a captured walk and their heads by a captured wait (laras_home/shire/gait.json, in GYM.LND):
// nobody typed a key. Pure arithmetic, no engine, no card: test/country_life_test.cpp. Blocks for places, metres for bodies.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace country {
constexpr float kMetre = 434.f, kBlock = 1024.f, kTau = 6.2831853f;
struct P2 { float x, z; };

// One stride of thigh and knee, and a few seconds of a head that waits.
struct Gait {
    std::vector<float> thigh, knee, look, nod;
    float seconds = 6;
    static float round_(const std::vector<float>& v, float k) {           // k in turns of the stride
        if (v.empty()) return 0;
        k = (k - std::floor(k)) * float(v.size());
        const size_t i = size_t(k) % v.size(), j = (i + 1) % v.size();
        return v[i] + (v[j] - v[i]) * (k - std::floor(k));
    }
    float idle(const std::vector<float>& v, float t) const {              // there and back again, so that it has no seam
        if (v.size() < 2) return 0;
        const float n = float(v.size() - 1), q = std::fmod(std::fabs(t) / seconds * n, 2 * n), k = q > n ? 2 * n - q : q;
        const size_t i = (std::min)(size_t(k), v.size() - 2);
        return v[i] + (v[i + 1] - v[i]) * (k - float(i));
    }
};
struct Leg { float upper, lower; };
// Fore left, fore right, hind left, hind right: a quarter of a stride apart, as they go in a walk. size: 1 a full step.
inline Leg leg(const Gait& g, int i, float strides, float size) {
    static const float at[4] = {0.f, .5f, .75f, .25f};
    const float t = Gait::round_(g.thigh, strides + at[i]), k = Gait::round_(g.knee, strides + at[i]);
    return i < 2 ? Leg{(-.72f * t - .30f * k) * size, .85f * k * size} : Leg{(-.70f * t - .10f * k) * size, .60f * k * size};
}

// How a kind is put together: metres from the ground under its middle (laras_home/shire/beasts.py, JOINTS).
struct Frame { float neck[3], neck_lie[3], length, legs[4][3], knee, graze[2], up[2], stride; };
static_assert(sizeof(Frame) == 25 * 4, "BODY");

inline bool inside(const std::vector<P2>& p, float x, float z) {
    bool in = false;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].z > z) != (p[j].z > z) && x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x) in = !in;
    return in;
}
inline float to_edge(const std::vector<P2>& p, float x, float z) {
    float best = 1e9f;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
        const float dx = p[i].x - p[j].x, dz = p[i].z - p[j].z, l = dx * dx + dz * dz;
        const float k = l > 0 ? (std::max)(0.f, (std::min)(1.f, ((x - p[j].x) * dx + (z - p[j].z) * dz) / l)) : 0.f;
        best = (std::min)(best, std::hypot(x - p[j].x - dx * k, z - p[j].z - dz * k));
    }
    return best;
}

struct Habit { float roam, stroll, hurry, shy, apart, turn, stride, edge; };    // metres, metres a second; edge in blocks
inline const Habit& habits(bool cow) {
    static const Habit k[2] = {{1.0f, .55f, 1.9f, 5.5f, .95f, 2.2f, .62f, 1.5f}, {2.2f, .60f, 1.15f, 3.6f, 2.1f, 1.1f, 1.15f, 1.6f}};
    return k[cow];
}
enum Doing : uint8_t { Grazes, Steps, Looks, Walks, Lies };
struct Beast {
    float x = 0, z = 0, yaw = 0;            // blocks; 0 north, a quarter turn east
    float to_x = 0, to_z = 0, pace = 0;     // metres a second
    float walked = 0, left = 0;             // metres gone; seconds until it thinks again
    float head = 0;                         // 0 at the grass .. 1 up
    float go = 0;                           // 0 stands .. 1 its legs go
    Doing doing = Grazes;
    uint32_t seed = 1;
};
struct Herd {
    bool cow = false;
    std::vector<P2> field;
    std::vector<Beast> beast;
    uint32_t dice = 1;
    float roll() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8 & 0xFFFFFF) / 16777216.f; }

    void settle(uint32_t seed, float cx, float cz, float wide, int n, bool resting) {
        dice = seed * 2654435761u + 77u;
        beast.clear();
        const Habit& k = habits(cow);
        for (int tries = 0; tries < n * 60 && int(beast.size()) < n; ++tries) {
            Beast b;
            const float a = roll() * kTau, r = wide * std::sqrt(roll());
            b.x = cx + r * std::cos(a); b.z = cz + r * std::sin(a);
            if (!inside(field, b.x, b.z) || to_edge(field, b.x, b.z) < k.edge) continue;
            bool room = true;
            for (const Beast& o : beast) if (std::hypot(o.x - b.x, o.z - b.z) * kBlock < k.apart * 1.3f * kMetre) room = false;
            if (!room) continue;
            b.yaw = roll() < .6f ? 1.1f + roll() * .9f : roll() * kTau;        // most stand one way, by the wind
            b.seed = dice | 1;
            b.left = 2 + 9 * roll();
            b.doing = roll() < (resting ? .62f : .16f) ? Lies : Grazes;
            b.head = b.doing == Lies ? 1.f : 0.f;
            b.walked = roll() * 3;
            beast.push_back(b);
        }
    }
    void send(Beast& b, float far_, float yaw) {
        const Habit& k = habits(cow);
        for (int i = 0; i < 12; ++i) {
            const float a = yaw + (float(i & 1) * 2 - 1) * float((i + 1) / 2) * .5f, r = far_ * kMetre / kBlock;
            const float x = b.x + std::sin(a) * r, z = b.z + std::cos(a) * r;
            if (!inside(field, x, z) || to_edge(field, x, z) < k.edge) continue;
            b.to_x = x; b.to_z = z;
            return;
        }
        b.to_x = b.x; b.to_z = b.z;
    }
    // her: blocks; loud: how far off she is noticed, times the usual (a car: more). seen: somebody looks at the herd now.
    void step(float dt, float her_x, float her_z, float loud, bool resting, bool seen) {
        const Habit& k = habits(cow);
        dt = (std::min)(dt, .2f);
        for (Beast& b : beast) {
            const float before = b.walked;
            const float dx = b.x - her_x, dz = b.z - her_z, off = std::hypot(dx, dz) * kBlock / kMetre;
            const bool near_ = off < k.shy * loud;
            b.left -= dt;
            if (b.doing == Lies) {
                // It gets up and lies down when nobody watches; a dog's owner who walks up to it is watching.
                if (!seen && b.left < 0) { b.left = 40 + 60 * roll(); if (roll() > (resting ? .7f : .2f)) { b.doing = Grazes; b.head = 0; } }
                continue;
            }
            if (near_ && b.doing != Walks) {
                if (off < k.shy * loud * .55f) {
                    b.doing = Walks; b.pace = k.hurry * (.85f + .3f * roll()); b.left = 9;
                    send(b, k.shy * 1.6f, std::atan2(dx, dz) + (roll() - .5f) * .8f);
                } else if (b.doing != Looks) { b.doing = Looks; b.left = 3 + 3 * roll(); }
            }
            const float gx = b.to_x - b.x, gz = b.to_z - b.z, gap = std::hypot(gx, gz) * kBlock / kMetre;
            if (b.doing == Steps || b.doing == Walks) {
                float want = std::atan2(gx, gz), turn = std::remainder(want - b.yaw, kTau);
                const float most = k.turn * dt;
                b.yaw += (std::max)(-most, (std::min)(most, turn));
                const float go = (std::min)(gap, b.pace * dt * (std::max)(0.f, std::cos(turn)));
                const float nx = b.x + std::sin(b.yaw) * go * kMetre / kBlock, nz = b.z + std::cos(b.yaw) * go * kMetre / kBlock;
                bool room = inside(field, nx, nz);
                for (const Beast& o : beast)
                    if (&o != &b && std::hypot(o.x - nx, o.z - nz) * kBlock < k.apart * kMetre &&
                        std::hypot(o.x - nx, o.z - nz) < std::hypot(o.x - b.x, o.z - b.z)) room = false;
                if (room) { b.x = nx; b.z = nz; b.walked += go; }
                if (!room && b.left > 0 && roll() < .7f) {                   // somebody stands there: round him
                    send(b, k.roam * 1.5f, b.yaw + (roll() < .5f ? -1.3f : 1.3f));
                    b.left -= .4f;
                } else if (gap < .12f || b.left < 0 || !room) {
                    b.doing = b.doing == Walks && roll() < .6f ? Looks : Grazes;
                    b.left = b.doing == Looks ? 2 + 4 * roll() : 4 + 12 * roll();
                }
            } else if (b.left < 0) {
                const float q = roll();
                if (b.doing == Looks || q < .72f) {                          // a mouthful further on
                    b.doing = b.doing == Looks && q < .5f ? Grazes : Steps;
                    b.pace = k.stroll * (.7f + .5f * roll());
                    b.left = 3 + 5 * roll();
                    if (b.doing == Steps) send(b, k.roam * (.5f + 1.2f * roll()), b.yaw + (roll() - .5f) * 1.5f);
                } else if (q < .90f) { b.doing = Looks; b.left = 3 + 7 * roll(); }
                else if (q < .97f || seen) { b.doing = Walks; b.pace = k.stroll * 1.4f; b.left = 14; send(b, k.roam * (4 + 5 * roll()), b.yaw + (roll() - .5f) * 2.4f); }
                else { b.doing = Lies; b.head = 1; b.left = 60 + 90 * roll(); }
            }
            const float up = b.doing == Looks || b.doing == Walks ? 1.f : 0.f;
            b.head += (up - b.head) * (1 - std::exp(-dt * (cow ? 2.2f : 3.6f)));
            b.go += ((b.walked > before ? 1.f : 0.f) - b.go) * (1 - std::exp(-dt * 7));
        }
    }
};
} }  // namespace trmod::country
