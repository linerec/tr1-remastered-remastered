// What the presenter says about the roads is so: which street stands still, where somebody has broken down, what the police
// have closed. Nothing but numbers in here; machines.cpp looks at the cars (test/citytape_test.cpp).
#pragma once
#include <cstdint>

#include "citytape.h"
#include "city_address.h"

namespace trmod { namespace roadnews {
constexpr int kCountry = 254;                              // no street: the A37
struct Car { float x, z, speed; };                         // blocks from the city's corner, z < 0 the country; units a second
struct Now { uint8_t road = 0, street = 0; };              // as in exchange::Air

class Watcher {
public:
    // About every second. Of the driving cars near her; broken, closed: a place, or null.
    Now step(const Car* cars, int n, const float* broken, const float* closed, bool ice) {
        uint8_t still[city::kStreets] = {};
        for (int i = 0; i < n; ++i) {
            if (cars[i].speed > 90 || cars[i].z < 0) continue;
            int own, cross;
            city::streets_at(cars[i].x, cars[i].z, own, cross);
            if (own >= 0 && still[own] < 200) ++still[own];
        }
        int best = -1;
        for (int i = 0; i < city::kStreets; ++i) {         // six who stand, for longer than any lamp is red
            if (still[i] >= 6) { if (long_[i] < 90) ++long_[i]; } else if (still[i] < 4) long_[i] = 0;
            if (long_[i] >= 45 && (best < 0 || still[i] > still[best])) best = i;
        }
        Now q;
        const auto at = [&](tape::Road r, const float* p) {
            int own, cross;
            city::streets_at(p[0], p[1], own, cross);
            q.road = uint8_t(r);
            q.street = uint8_t((p[1] < 0 || own < 0 ? kCountry : own) + 1);
        };
        if (closed) at(tape::Closed, closed);
        else if (broken) at(tape::Broken, broken);
        else if (best >= 0) { q.road = tape::Queue; q.street = uint8_t(best + 1); }
        else if (ice) q.road = tape::Ice;
        return q;
    }

private:
    uint8_t long_[city::kStreets] = {};
};
static_assert(city::kStreets < kCountry, "a street's number fits into a byte");
} }
