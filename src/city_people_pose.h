// The same rows, offsets and proportions as the card uses. Quaternions xyzw.
#pragma once
#include <cstdint>
#include <mutex>

namespace trmod { namespace city {
struct Person;
struct Four { float x, y, z, w; };
struct Take {
    Four turn[30], off[30], hips;
    float scale, lift, ahead, right, pace;
};
bool sample(const Person&, double seconds, const char* clip, float time, Take&, float& lasts);
struct Own {
    Four p[30], q[30];                  // city units, world turns with the mesh reflection taken out
    Four wound[4], face, across[4], down[4], wet;
};
struct Spot { Four at, normal, side; };
constexpr unsigned kOwnPoses = 64, kSpots = 440;
struct PublishedPoses {
    uint32_t id[kOwnPoses];
    Own was[kOwnPoses], now[kOwnPoses];
    Spot spot[kSpots];
    unsigned n = 0, spots = 0;
};
inline PublishedPoses poses_out;
inline std::mutex hurt_gate;
} }
