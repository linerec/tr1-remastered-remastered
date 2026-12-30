// The sea sparkle: single cells that light up blue where the water is stirred. In 1997 it comes to the bay after some calm, bright, warm days,
// on nights without a moon; a few times in the year, and nobody can say when but the calendar.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "almanac.h"
#include "year_air.h"

namespace trmod { namespace seaglow {
inline float up(double value, double from, double to) { const double x = std::clamp((value - from) / (to - from), 0., 1.); return float(x * x * (3 - 2 * x)); }
// How thick the water of the bay is with them on the evening of that day, 0..1: what the days before have bred.
inline float bred(int evening) {
    const float warm = up(year::sea_degrees(evening), 11.6, 16.2);
    if (warm <= 0) return 0;
    float good = 0, all = 0, worst = 1;
    for (int back = 0; back < 5; ++back) {
        const int d = year::wrapped(evening - back); const float w = back < 3 ? 1.f : .5f;
        const auto a = year::air(d, 11.5f), b = year::air(d, 17.5f);
        const float calm = 1 - up(.5f * (a.wind + b.wind), .24, .52), bright = 1 - up(.5f * (a.cloud + b.cloud), .45, .95), dry = 1 - (std::min)(1.f, 1.6f * (a.rain + b.rain));
        const float day = calm * (.45f + .55f * bright) * (.35f + .65f * dry);
        good += w * day; all += w; if (back < 3) worst = (std::min)(worst, day);
    }
    // The current that brings them turns every few days: a run of nights, then for a week or two only sparks.
    const float t = float(evening) / 2.6f, k = std::floor(t), f = t - k;
    const float a = year::roll(int(k), 401), b = year::roll(int(k) + 1, 401), here = a + (b - a) * f * f * (3 - 2 * f);
    const float season = up(evening, 129., 150.) * (1 - up(evening, 274., 292.));
    return warm * season * up(.7f * good / all + .3f * worst, .30, .74) * (.14f + .86f * up(here, .50, .80));
}
// How dark the sky over the sea is for it: no dusk, no moon.
inline float dark(int day, double hour) {
    const double jd = almanac::julian(day, hour), r = almanac::kDeg;
    const auto s = almanac::look(almanac::sun(jd), jd); const auto m = almanac::moon_sight(jd);
    return up(-s.el / r, 4.5, 10.5) * (1 - up(almanac::moon_lit(jd), .06, .55) * up(m.el / r, -1., 9.));
}
inline int evening_of(int day, double hour) { return hour < 12 ? year::wrapped(day - 1) : day; }
// 0 nothing .. .15 a spark here and there .. 1 the night one tells of for years; before the wind and rain of the moment.
inline float shine(int day, double hour) {
    const double since = hour < 12 ? hour + 24 : hour;                       // fullest from eleven to three
    return bred(evening_of(day, hour)) * dark(day, hour) * (.45f + .55f * up(since, 21.5, 23.2)) * (1 - .35f * up(since, 27., 28.6));
}
// By day before such a night: a breath of rust pink along the water's edge.
inline float tinge(int day, double hour) { return hour > 7 && hour < 21 ? up(bred(day), .45, .9) : 0.f; }

inline std::atomic<float> forced{-1.f}, current{0.f};                         // a test or the cheat row; what the pictures take
inline std::atomic<float> hush{1.f};                                          // the great whale (whale.h) has it hold its breath
inline std::atomic<int> evening{0};
inline float now() { return current.load(std::memory_order_relaxed) * hush.load(std::memory_order_relaxed); }
// Once in a while, on the game's side. wind, rain: of this moment, 0..1.
inline void step(int day, double hour, float wind, float rain) {
    static int kept = -1; static float bloom = 0, night = 0; const int slot = day * 96 + int(hour * 4);
    evening = evening_of(day, hour); if (slot != kept) { kept = slot; night = shine(day, hour); bloom = night; }
    float want = bloom * (1 - .85f * up(wind, .34, .70)) * (1 - up(rain, .05, .45));
    const float f = forced.load(); if (f >= 0) want = f;
    const float c = current.load(); current = f >= 0 ? want : c + (want - c) * .02f;
}
} }
