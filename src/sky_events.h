// What stood in the sky on one day of 1997 and no other: comet Hale-Bopp, January to May (almanac.h has the facts, home_sky_glsl.h
// paints it). uAtm[15..17] for a day of the year and a wall clock's hour; stars: how well stars show, 0..1.
#pragma once
#include "almanac.h"
#include "sky_atmo.h"

namespace trmod { namespace sky {
inline void events(int day, float hour, float stars, float u[3][4]) {
    const double jd = almanac::julian(day % almanac::kDays, hour), m = almanac::comet_magnitude(jd);
    u[0][3] = u[1][3] = u[2][3] = 0.f;
    if (m > 3.) return;
    const auto put = [&](int i, const almanac::Place& p) {
        const auto s = almanac::look(p, jd);
        const V3 v = from(static_cast<float>(s.az), static_cast<float>(s.el));
        u[i][0] = v.x; u[i][1] = v.y; u[i][2] = v.z;
    };
    const auto c = almanac::comet(jd);
    put(0, c.at);
    put(1, almanac::tail(c, .64, 0.));
    put(2, almanac::tail(c, .58, .56));                      // dust seven weeks old
    u[0][3] = stars * static_cast<float>((std::min)(1.15, std::pow(10., -.3 * m)));
    u[2][3] = .30f;
}
} }
