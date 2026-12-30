// Where the leaves of the lock stand, in the town's axes (y up, units), for the walls, the picture and the boat alike.
#pragma once
#include <atomic>

#include "city_walls.h"
#include "lock_core.h"

namespace trmod { namespace lock {
constexpr float kAt[2] = {464 * 1024.f, 333 * 1024.f};              // landmarks.py LOCK
constexpr float kSea[2] = {.98639f, .16440f}, kAcross[2] = {-.16440f, .98639f};
constexpr float kTop = .52f, kHalf = .74f;                         // metres: the boards of the way over, half its width
inline std::atomic<float> stands[2]{};                             // how far open: sea pair, dock pair
inline std::atomic<int> signal{0};

struct Way { float a[2], b[2], house[2]; };
inline Way way(int k, float open) {
    const float out = k < 2 ? kPair : -kPair, side = k & 1 ? 1.f : -1.f, t = angle(open), M = 434;
    const float in = -side * cosf(t) * kReach, back = -sinf(t) * kReach;
    Way w;
    for (int i = 0; i < 2; ++i) {
        const float post = kAt[i] + (kSea[i] * out + kAcross[i] * kWall * side) * M;
        w.a[i] = post;
        w.b[i] = post + (kAcross[i] * in + kSea[i] * back) * M;
        w.house[i] = kAt[i] + (kSea[i] * (out - 5) + kAcross[i] * (kWall + 5.1f) * side) * M;
    }
    return w;
}
// Outlines as the other working machinery has them (city_quay.h), seen from (x, z).
template<class F> inline void outlines(float x, float z, float low, float high, F add) {
    if (fabsf(x - kAt[0]) > 60 * 1024 || fabsf(z - kAt[1]) > 60 * 1024) return;
    if (low >= kTop * 434 || high <= -9 * 434) return;
    for (int k = 0; k < 4; ++k) {
        const Way w = way(k, stands[k >> 1].load(std::memory_order_relaxed));
        const float dx = (w.b[0] - w.a[0]) / kReach, dz = (w.b[1] - w.a[1]) / kReach;      // a metre along
        cityphys::walls::Outline o{};
        o.index = -19440 - k; o.kind = 2; o.matter = 10;
        o.low = -9 * 434; o.high = kTop * 434; o.n = 4;
        for (int i = 0; i < 4; ++i) {
            const float s = i == 0 || i == 3 ? kHalf : -kHalf;
            const float X = i < 2 ? w.a[0] : w.b[0], Z = i < 2 ? w.a[1] : w.b[1];
            o.x[i] = X - x - dz * s; o.z[i] = Z - z + dx * s; o.cover[i] = -1e9f;
        }
        cityphys::walls::normals(o);
        add(o);
    }
}
} }
