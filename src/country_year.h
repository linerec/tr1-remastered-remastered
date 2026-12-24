// What the year does to the turf between Lara's gate and Kingsmere besides its pictures (country_season.inl): how far it has
// gone pale, how high its blades stand, and the hoar frost of a clear cold morning. Pure; test/country_floor_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>

#include "year_air.h"

namespace trmod { namespace country {
inline float eased(float a, float b, float x) {
    x = (std::min)(1.f, (std::max)(0.f, (x - a) / (b - a)));
    return x * x * (3.f - 2.f * x);
}
// 0 the green of June .. 1 January. city_shaders.h (turf_of_the_day) has the same two slopes for Kingsmere's lawns.
inline float pale(int day) { return 1.f - eased(62.f, 112.f, float(day)) + eased(282.f, 334.f, float(day)); }
// Against June: nothing grows from November to March, and the cattle have been over it.
inline float stands(int day) { return 1.f - .42f * pale(day); }
// White on the grass, 0..1: the calendar's hard frost, less of it on other clear still mornings about freezing. It comes in the
// evening before and goes two to four hours after the sun is up; under snow and in the wet there is none to see.
inline float frost(int day, float hour, float wet, float lying) {
    const bool evening = hour > 12.f;
    const int of = (day + (evening ? 1 : 0)) % year::kDays;
    const year::Word w = year::word_of(of);
    const float hard = w.mark == 'x' ? 1.f : (w.sky == 'c' || w.sky == 'f') && w.warm <= 3 && w.wind <= 3 && w.mark != 'F' ? .55f : 0.f;
    if (hard <= 0.f) return 0.f;
    const float summer_time = of >= 88 && of < 299 ? 1.f : 0.f;
    const float up = 6.f + 2.05f * std::cos(6.2831853f * float(of + 10) / 365.f) + summer_time;
    const float there = evening ? eased(18.5f, 23.5f, hour) : 1.f - eased(up + 1.6f, up + 4.2f, hour);
    return hard * there * (1.f - eased(.05f, .4f, wet)) * (1.f - eased(.1f, .5f, lying));
}
} }  // namespace trmod::country
