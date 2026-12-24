// Where a place is, in words: the street it stands in, the nearest side street, the square of the street plan.
// city_names.h holds the streets (written by laras_home/city/names.py). Coordinates are blocks from the city's corner.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include "city_names.h"

namespace trmod { namespace city {
constexpr int kPlanSquares = 8;                            // the plan in the directory: A to H, 1 to 8
inline float street_distance(
    int i, float x, float z, float* ax = nullptr, float* az = nullptr, float* along = nullptr) {
    const StreetRow& s = kStreet[i];
    float best = 1e9f, run = 0;
    for (int k = 0; k + 1 < s.count; ++k) {
        const short* p = kStreetPoint[s.first + k];
        const short* q = kStreetPoint[s.first + k + 1];
        const float x0 = p[0] / 16.f, z0 = p[1] / 16.f, dx = q[0] / 16.f - x0, dz = q[1] / 16.f - z0,
                    l2 = dx * dx + dz * dz;
        float t = l2 > 0 ? ((x - x0) * dx + (z - z0) * dz) / l2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float d = std::hypot(x - x0 - dx * t, z - z0 - dz * t);
        if (d < best) {
            best = d;
            if (ax) *ax = x0 + dx * t;
            if (az) *az = z0 + dz * t;
            if (along) *along = run + std::sqrt(l2) * t;
        }
        run += std::sqrt(l2);
    }
    return best;
}
// The street of a spot, and the nearest other one. Edges count, not middles: a wide road reaches further.
inline void streets_at(float x, float z, int& own, int& cross) {
    own = cross = -1;
    float a = 1e9f, b = 1e9f;
    for (int i = 0; i < kStreets; ++i) {
        const float d = street_distance(i, x, z) - kStreet[i].width / 16.f;
        if (d < a) { cross = own; b = a; own = i; a = d; }
        else if (d < b) { cross = i; b = d; }
    }
}
inline int street_by_name(const char* name) {
    for (int i = 0; i < kStreets; ++i) if (!strcmp(kStreet[i].name, name)) return i;
    return -1;
}
inline std::string plan_square(float x, float z) {
    const auto n = [](float v) {
        const int i = int(v * kPlanSquares / 512.f);
        return i < 0 ? 0 : i >= kPlanSquares ? kPlanSquares - 1 : i;
    };
    char t[4];
    snprintf(t, sizeof t, "%c%d", 'A' + n(x), kPlanSquares - n(z));     // 1 at the top of the page
    return t;
}
} }
