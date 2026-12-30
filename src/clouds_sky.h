// The clouds' light out of the sky's (sky_atmo.h): the game's (home_sky.inl) and the offline viewer's are one.
#pragma once
#include "clouds.h"
#include "sky_atmo.h"
namespace trmod { namespace clouds {
inline Air under(const sky::Sky& now, const sky::Look& l, const float u[21][4], float lying_snow, float wet, float wind) {
    Air a; const auto put = [](float* to, sky::V3 v) { to[0] = v.x; to[1] = v.y; to[2] = v.z; };
    const sky::V3 moon = l.moon.real ? l.moon.dir : sky::moon_dir(l.hour);
    put(a.sun, now.sun); put(a.moon, moon); put(a.moonc, now.moon_c); put(a.amb, now.amb);
    for (int i = 0; i < 4; ++i) { put(a.low[i], now.low[i]); put(a.high[i], now.high[i]); }
    const float up = (std::max)(0.f, -now.sun.y), up2 = (std::max)(0.f, -moon.y), ground = .13f + .55f * lying_snow;
    put(a.land, (now.amb + now.sun_c * (up / sky::kPi) + now.moon_c * (up2 / sky::kPi)) * ground);
    for (int i = 0; i < 3; ++i) a.deck[i] = u[10][i];
    a.cover = l.cloud; a.rain = l.rain; a.snow = l.snow; a.dull = (std::max)(sky::overcast(l.rain, l.snow), sky::smooth(.74f, .97f, l.cloud));      // up to there it still has gaps
    a.wet = wet; a.wind = wind; a.shower = sky::smooth(.36f, .58f, l.cloud) * (1 - a.dull) * (.25f + .75f * wet); a.storm = sky::smooth(.30f, .85f, l.rain) * sky::smooth(.34f, .66f, wind);
    a.haze = sky::haze_of(a.dull); a.lamps = l.lamps; a.hour = l.hour; a.seconds = l.seconds;
    return a;
}
}}
