// The short flights and errands of High Street. Time in seconds unless the argument is an hour.
#pragma once
#include "machine_kit.h"

namespace trmod { namespace highstreet {
using kit::V3;
constexpr float B = 1024, M = 434, pi = 3.14159265f;
inline float sq(float x) { return x * x; }
inline float flat(V3 a) { return sq(a.x) + sq(a.z); }
inline float clip(float a) { return std::clamp(a, 0.f, 1.f); }
inline float ease(float a) { a = clip(a); return sq(a) * (3 - 2 * a); }
inline float phase(double t, float period) { return float(t - period * std::floor(t / period)); }
inline V3 uv(float u, float v) { return {u * B, 0, v * B}; }
inline V3 forward(float a) { return {std::sin(a), 0, std::cos(a)}; }
inline float bearing(V3 p) { return std::atan2(p.x, p.z); }
inline float turn(float a, float b, float k) { return a + std::remainder(b - a, 2 * pi) * k; }
inline bool near_street(V3 p) {
    return sq(std::max(0.f, std::abs(p.x - 201.5f * B) - 7.5f * B)) +
           sq(std::max(0.f, std::abs(p.z - 265 * B) - 14 * B)) < sq(90 * M);
}
struct Patch { V3 a, b; int n; };
inline const Patch patches[] = {
    {uv(200.64f, 267.6f), uv(203.92f, 269.9f), 11},
    {uv(200.1f, 274.2f), uv(201.7f, 272.7f), 7},
    {uv(198.2f, 261.5f), uv(199.6f, 265.5f), 9}
};
struct Flight {
    double start = -1000;
    bool other = false;
    V3 perch(const Patch& p) const { return other ? p.b : p.a; }
    bool startle(double t, bool danger) {
        if (!danger || t - start < 8) return false;
        start = t;
        other = !other;
        return true;
    }
};
inline float spread(float k) { return ease(k*23)*ease((1-k)*19); }
inline float roll(float k) { return spread(k)*.41f*std::sin(2*pi*k); }
inline float flap(float k,float time,float seed,bool gull=false) {
    if (gull) return .18f+((k<.22f || k>.65f) ? .75f : .13f)*std::sin(time*19);
    return .17f+(k<.22f || k>.65f ? 1.14f : .42f)*std::sin(time*37+seed);
}
// One circuit, along the street, rolling in over the opposite patch. The endpoints are on the paving.
inline V3 circuit(V3 a, V3 b, float k, float seed) {
    const float f = std::sin(pi * k), angle = k * 2 * pi;
    return lerp(a, b, ease(k)) + V3{(2050 + 270 * std::cos(seed)) * f * std::sin(angle),
        (3000 + 530 * std::sin(seed)) * f * (1.45f - .6f * k),
        (3900 + 500 * std::sin(seed)) * f * std::cos(angle)};
}
} }
