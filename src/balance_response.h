// Body offsets from an outward pull, relative to the planned root path.
// Coordinates are in the support frame. +X out, +Z forward, +Y down.
#pragma once
#include <cmath>

namespace trmod { namespace motionkit {

struct Balance {
    float x, z, drop;    // TR world units
    float pitch, roll;   // radians of lean towards +Z and +X respectively
};

// Contact times from the pull at 30 Hz. Share these with the IK foot locks.
constexpr float leadPlant = 8.f;
constexpr float trailPlant = 17.f;
constexpr float balanceEnd = 29.f;

inline Balance recover(float ticksSincePull, float strength) {
    const float t = ticksSincePull;
    if (!(t > 0.f && t < balanceEnd && strength > 0.f) || !std::isfinite(strength))
        return {};

    // Closed-form critically damped spring driven by a short exponential
    // force. With damping rate 2/peak, t^2 exp(-2t/peak) peaks at 'peak'.
    // Normalize to unit amplitude. No derivative jump on a foot strike.
    auto spring = [](float age, float peak) {
        if (age <= 0.f) return 0.f;
        const float u = age / peak;
        return u * u * std::exp(2.f * (1.f - u));
    };
    const float pull = spring(t, 5.f);
    const float carry = spring(t, 10.f);
    const float load = spring(t - leadPlant, 4.f);
    const float brace = spring(t - trailPlant, 3.f);

    // Taper the remaining momentum to zero velocity on double support.
    const float u = std::fmin(1.f, (balanceEnd - t) / (balanceEnd - trailPlant));
    const float k = std::fmin(strength, 1.f) * u * u * (3.f - 2.f * u);
    return {k * 56.f * pull, k * 49.f * carry, k * (36.f * load + 10.f * brace),
            k * (.17f * carry + .11f * load), k * (.22f * pull - .07f * brace)};
}

}} // namespace trmod::motionkit
