// The land nobody walks in, in sectors; y increases downwards. Where the country's own height field reaches
// (country_floor.h, with the level) it is the ground; past its edge it rolls on into hills of the same kind, so that
// what lies behind the last hedge joins what lies before it. No renderer in here: the tests and tools sample it too.
#pragma once
#include "country_floor.h"
#include <cmath>
#include <vector>

namespace trmod { namespace land {
inline float high(float a, float b) { return a > b ? a : b; }
inline float low(float a, float b) { return a < b ? a : b; }
inline float ramp(float a, float b, float x) {
    float t = low(1.f, high(0.f, (x - a) / (b - a)));
    return t * t * (3.f - 2.f * t);
}
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float outside(float x, float z, float l, float b, float r, float t) {
    const float dx = high(0.f, high(l - x, x - r)), dz = high(0.f, high(b - z, z - t));
    return sqrtf(dx * dx + dz * dz);
}
struct Sample { float y, water; };
// Downs: long backs with a steeper side, 10 to 20 m high near the estate and Kingsmere, 40 m at the horizon.
inline float hills(float x, float z) {
    const float d = outside(x, z, -112, -56, 332, 1000);
    const float a = sinf(.031f * x + .013f * z + 1.1f * sinf(.011f * z + .4f)), b = cosf(.027f * z - .019f * x + .9f * sinf(.013f * x));
    const float c = sinf(.071f * x - .043f * z) * cosf(.053f * z + .029f * x + 1.7f);
    const float back = .5f + .5f * (.58f * a + .42f * b);
    return 900.f + (3800.f + 5200.f * ramp(40, 260, d) + 7000.f * ramp(260, 900, d)) * (back * back * (3.f - 2.f * back)) + 620.f * c;
}
// Where the sea begins, off the estate and further north. Kingsmere brings its own shore.
inline float shore(float z) {
    return mix(150.f, 158.f, ramp(128, 200, z)) - ramp(480, 620, z) * (4.f + 6.f * sinf(z * .039f)) + 5.f * sinf(z * .023f) * ramp(1000, 1100, z);
}
inline Sample sample(float x, float z, const country::Field* f = nullptr) {
    const float edge = shore(z);
    float y = country::STREET - hills(x, z);
    y = mix(y, 7700.f, ramp(edge - 6.f - 30.f * ramp(1000, 1100, z), edge + 2.f, x));
    if (!f || f->h.empty()) return {y, 0.f};
    const int x1 = f->x0 + (f->nx - 1) / f->sub, z1 = f->z0 + (f->nz - 1) / f->sub;
    const int i = int(floorf(low(high(x, float(f->x0)), float(x1)) + .5f)), j = int(floorf(low(high(z, float(f->z0)), float(z1)) + .5f));
    const float d = outside(x, z, float(f->x0), float(f->z0), float(x1), float(z1));
    float up;
    if (d >= 60.f || !country::ground(*f, i, j, up)) return {y, 0.f};
    const bool wet = f->kind[size_t((i - f->x0) * f->sub) * f->nz + (j - f->z0) * f->sub] == country::Water && up > -2500.f;
    // Under the rooms it lies a step lower than their own ground and comes up to it behind the last hedge.
    const float under = 200.f * (1.f - ramp(1, 7, outside(x, z, -48, 10, 206, 488)));
    return {mix(country::STREET - up + under, y, ramp(0, 60, d)), wet ? 1.f - ramp(0, 30, d) : 0.f};
}
// Unit spacing through the rooms, expanding out to distant ridges.
// Both sides of every cell use identical vertices, including LOD boundaries.
inline std::vector<int> axis(int first, int last) {
    std::vector<int> v;
    for (int i = 4096; i > 0; i /= 2)
        if (i >= 64) for (int j = 0; j < 12; ++j) v.push_back(first - i + i*j/24);
    for (int x = first - 32; x <= last + 32; ++x) v.push_back(x);
    for (int i = 64; i <= 4096; i *= 2)
        for (int j = 11; j >= 0; --j) v.push_back(last + i - i*j/24);
    return v;
}
}} // namespace trmod::land
