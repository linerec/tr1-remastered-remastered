// Pure helpers of Fair Combat (fair.cpp): angles and ramps, no game memory. Header-only so the offline test can use them.
#pragma once
#include <cmath>

namespace trmod {
namespace fairmath {

constexpr double kPi = 3.14159265358979323846;

// Angle wrapped to (-pi, pi].
inline double wrap(double a) {
    while (a > kPi) a -= 2.0 * kPi;
    while (a <= -kPi) a += 2.0 * kPi;
    return a;
}

inline double clamp01(double x) { return x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }

// 0 at or below `lo`, 1 at or above `hi`, linear in between.
inline double ramp(double x, double lo, double hi) { return hi > lo ? clamp01((x - lo) / (hi - lo)) : (x >= hi ? 1.0 : 0.0); }

// How far "out of view" something is, from its bearing off the view direction (either side): 0 up to `front`
// (the part of the world she is looking at), 1 from `back` on (behind her), linear in between.
inline double zone(double theta, double front, double back) { return ramp(std::fabs(wrap(theta)), front, back); }

}  // namespace fairmath
}  // namespace trmod
