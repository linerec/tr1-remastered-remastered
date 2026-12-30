// Gallery furniture. The joinery in museum_room.cpp is widest at the upper moulding.
// Keep a solid middle for landings and narrow strips along the four square edges.
#pragma once
#include "museum.h"
#include "world_contacts.h"

namespace trmod { namespace museum {
inline void obstacles(contacts::Field& field, int room) {
    const auto put = [&](float x, float z, float w, float d, float high) {
        const auto rail = [&](float ax, float az, float bx, float bz, float radius) {
            field.add({int32_t(std::lround(x + ax)), int32_t(std::lround(z + az)), int32_t(std::lround(x + bx)), int32_t(std::lround(z + bz)),
                       int32_t(kFloor - high), int32_t(kFloor), int32_t(radius), room});
        };
        const float r = (std::min)(w, d);
        rail(r - w, r - d, w - r, d - r, r);
        constexpr float lip = 12;
        w -= lip; d -= lip;
        for (float side : {-1.f, 1.f}) {
            rail(-w, side * d, w, side * d, lip);
            rail(side * w, -d, side * w, d, lip);
        }
    };
    const auto stand = [&](Spot s, float high) {
        const bool along = s.side == South || s.side == North;
        put(s.x, s.z, along ? 224.f : 194.f, along ? 194.f : 224.f, high);
    };
    for (int k = 0; k < Regions; ++k) stand(region_spot(k), 760);
    put(39.5f * 1024, 42.02f * 1024, 195, 1.86f * 1024 + 9, kCounter);
    const Mat t = table();
    const bool along = std::abs(t.m[0][0]) > .5f;
    const float w = kGlassW * .5f + 24, d = kGlassD * .5f + 24;
    put(t.t.x, t.t.z, along ? w : d, along ? d : w, 392);
    for (int k = 0; k < kThings; ++k) {
        const Spot s = thing_spot(k);
        if (s.side != North) continue;
        const Thing& item = thing(k);
        if (s.top == kStand) stand(s, s.top + item.h);
        else put(s.x, s.z, (item.w + 90) * .5f, (item.d + 90) * .5f, s.top + item.h);
    }
}
} }
