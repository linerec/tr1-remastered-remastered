#pragma once
#include "almanac.h"
#include "sky_atmo.h"
namespace trmod { namespace sky {
// The moon where it stood, as bright as it was lit; and the earth's shadow, when it went through it.
inline void moon(double jd, Moon& m, float* phase, float* shade) {
    const auto at = [](const almanac::Sight& s) { return from(static_cast<float>(s.az), static_cast<float>(s.el)); };
    const auto p = almanac::moon(jd);
    const V3 real = at(almanac::look(p, jd)), sun = at(almanac::look(almanac::sun(jd), jd));
    m.real = true;
    m.dir = at(almanac::moon_sight(jd));
    phase[0] = sun.x; phase[1] = sun.y; phase[2] = sun.z;
    const auto e = almanac::eclipse(jd);
    const float r = static_cast<float>(std::asin(.2725 / p.dist));
    const V3 off = (sun * -1.f - real) * (1.f / r);
    const bool near_ = e.off < 9.;
    shade[0] = near_ ? off.x : 99.f; shade[1] = near_ ? off.y : 0.f; shade[2] = near_ ? off.z : 0.f;
    shade[3] = near_ ? static_cast<float>(e.shadow) : 1.f;
    const float lit = static_cast<float>(almanac::moon_lit(jd)), dark = near_ ? (std::min)(1.f, (std::max)(0.f, static_cast<float>(e.shadow + 1. - e.off) * .5f)) : 0.f;
    m.light = std::pow(lit, 1.7f) * (1.f - .97f * dark) * smooth(-.02f, .10f, elevation(m.dir));
    // Without it there is the light of the stars and the town's own.
    if (m.light < .05f) { m.light = .05f; m.dir = elevation(m.dir) > .02f ? m.dir : V3{0.f, -1.f, 0.f}; }
}
}}
