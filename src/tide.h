// Ebb and flood of 1997. The five waves that make nearly all of the tide on this coast (moon, sun, the moon's distance and their two
// daily ones), with the height and the lag they have in the middle of the Channel, reckoned from where moon and sun really stood.
// Metres over the water the town was built with (city y -2560); hours of the town's own clock, summer time in summer.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "almanac.h"

namespace trmod { namespace tide {
constexpr double kScale = .408;                                 // the bay is shallow and wide: two metres and a third at springs
constexpr double kMean = -.72, kDatum = -2.20;                  // half tide; the brass bolt in the harbour wall that the tables count from
struct Wave { double metres, lag; };
constexpr Wave kM2 = {1.960, 321.}, kS2 = {.629, 10.}, kN2 = {.374, 300.}, kK1 = {.081, 107.}, kO1 = {.017, 342.};

// about half tide, as the open coast has it; jd: universal time
inline double coast(double jd) {
    const double t = (jd - 2451545.) / 36525., r = almanac::kDeg, day = jd - .5 - std::floor(jd - .5);
    const double s = 218.3164477 + 481267.88123421 * t, h = 280.46646 + 36000.76983 * t, p = 83.3532465 + 4069.0137287 * t, n = (125.04452 - 1934.136261 * t) * r;
    const double sun = 360. * day;                              // round the earth since midnight at Greenwich
    const double big = 1. - .037 * std::cos(n), slip = -2.14 * std::sin(n);
    const auto wave = [&](const Wave& w, double f, double at) { return f * w.metres * std::cos((at - w.lag) * r); };
    return wave(kM2, big, 2 * sun - 2 * s + 2 * h + slip) + wave(kS2, 1, 2 * sun) + wave(kN2, big, 2 * sun - 3 * s + 2 * h + p + slip) +
           wave(kK1, 1.006 + .115 * std::cos(n), sun + h + 90. - 8.86 * std::sin(n)) + wave(kO1, 1.009 + .187 * std::cos(n), sun - 2 * s + h + 270. + 10.8 * std::sin(n));
}
// the still sea off the beach on day 0..364 of 1997
inline float level(int day, double hour) { return float(kMean + kScale * coast(almanac::julian(day, hour))); }
inline float printed(float level_) { return float(level_ - kDatum); }          // as in the booklet, on the board and in the paper
// Metres an hour, up positive.
inline float running(int day, double hour) { return (level(day, hour + .05) - level(day, hour - .05)) * 10.f; }

struct Turn { double hour; float level; bool high; };
// High and low waters of a day of the town's clock, at most five.
inline int turns(int day, Turn (&out)[5]) {
    int n = 0;
    double a = coast(almanac::julian(day, -.1)), b = coast(almanac::julian(day, 0.));
    for (int i = 1; i <= 240 && n < 5; ++i) {
        const double c = coast(almanac::julian(day, i * .1));
        if ((b >= a && b > c) || (b <= a && b < c)) {           // the top of the parabola through three
            const double off = .5 * (a - c) / (a - 2 * b + c), at = (i - 1 + std::clamp(off, -1., 1.)) * .1;
            if (at >= 0 && at < 24) out[n++] = {at, level(day, at), b > a || (b == a && b > c)};
        }
        a = b; b = c;
    }
    return n;
}
// 0 quarter moon .. 1 the largest springs of the year: half the day's range against the year's.
inline float springs(int day) {
    Turn t[5]; const int n = turns(day, t); float low = 9, high = -9;
    for (int i = 0; i < n; ++i) { low = (std::min)(low, t[i].level); high = (std::max)(high, t[i].level); }
    return std::clamp((high - low - .75f) / 1.75f, 0.f, 1.f);
}
// How much of it there is at a place of the plan (blocks). The docks are kept at one height behind their sills, and the water between
// them and the bay leans so little that nobody sees it: all of it off the strand and the pier, none at the harbour's mouth.
inline float share(float u, float v) {
    const float n = std::clamp((v - 112.f) / 46.f, 0.f, 1.f), s = std::clamp((-34.f - v) / 46.f, 0.f, 1.f), k = (std::max)(n, s), f = k * k * (3 - 2 * k);
    (void)u; return 1.f - f;
}
// The still sea of this moment, set once a tick by whoever keeps the town's clock ([weather] tide=0 leaves it at 0, as the town was built).
inline std::atomic<float> current{0.f};
inline float now() { return current.load(std::memory_order_relaxed); }
inline float water(float u, float v) { return -2560.f + 434.f * share(u, v) * now(); }     // city y of the still water at a place of the plan
} }
