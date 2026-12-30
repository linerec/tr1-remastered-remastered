// Last line of defence for a turn, reversing out of a bay or a new arrival.
// A cyclist is already committed to this step when the driver starts his.
#pragma once
#include "city_traffic.h"

namespace trmod { namespace traffic {
constexpr uint8_t Rider = 2;
inline bool rider_space(const Scene& w, float x, float z, float yaw, int kind, float extra = 0) {
    const auto& b = shape(kind);
    for (int i = w.count - 1; i >= 0 && w.things[i].person == Rider; --i) {
        const auto& r = w.things[i];
        const float dx = r.x - x, dz = r.z - z;
        if (dx * dx + dz * dz > 144 * kMetre * kMetre) continue;
        const float sn = sinf(yaw), cs = cosf(yaw), a = fabsf(sinf(yaw - r.yaw)), c = fabsf(cosf(yaw - r.yaw));
        const float along = sn * dx + cs * dz;
        if (fabsf(cs * dx - sn * dz) < b.half + c * r.half + a * r.front + extra &&
            fabsf(along) < b.base * .5f + (along > 0 ? b.front : b.rear) + c * r.front + a * r.half + extra) return false;
    }
    return true;
}

inline bool foot_space(const Scene& w, float x, float z, float yaw, int kind, float extra = 0) {
    if (!w.feet || w.nfeet <= 0) return true;
    const auto& b = shape(kind);
    const float reach = b.base * .5f + (b.front > b.rear ? b.front : b.rear) + b.half + extra + 2 * kMetre;
    const float sn = sinf(yaw), cs = cosf(yaw);
    const float f_lim = b.base * .5f + b.front + extra;
    const float r_lim = b.base * .5f + b.rear + extra;
    const float h_lim = b.half + extra;
    for (int i = 0; i < w.nfeet; ++i) {
        const auto& f = w.feet[i];
        const float dx = f.x - x, dz = f.z - z;
        if (fabsf(dx) > reach || fabsf(dz) > reach) continue;
        const float along = dx * sn + dz * cs;
        const float side = fabsf(dx * cs - dz * sn);
        if (side < h_lim + f.r && along > -r_lim - f.r && along < f_lim + f.r) return false;
    }
    return true;
}

template<class Car> void keep_clear(Car& c, const Car& before, const Scene& w) {
    if (c.doing == Nothing) return;
    bool hit = !rider_space(w, c.x, c.z, c.yaw, c.kind);
    if (!hit && (before.v < 1.8f * kMetre || c.doing == Arriving || c.doing == Departing)) {
        if (!foot_space(w, c.x, c.z, c.yaw, c.kind, .10f * kMetre) &&
            foot_space(w, before.x, before.z, before.yaw, before.kind, .04f * kMetre))
            hit = true;
    }
    if (!hit) return;
    c = before;
    c.v = c.slide = 0;
    c.brake = true;
    c.lamps |= BrakeLamp;
    c.why = People;
}
} }
