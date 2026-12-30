#pragma once
#include "street_day.h"
#include "year_air.h"

namespace trmod { namespace highstreet {
enum Job { Milk, Van, Open, Shut, Signs, Clean, Lunch, Tables, Music, Flyers, Friends, Family,
           Dog, Post, Pub, Pair, Keys, Jobs };
struct Hours {
    bool on[Jobs] = {};
    Hours(int day, float h, float rain, float wind) {
        const int week = almanac::date(day).weekday;
        const bool weekday = week<6 && !year::holiday(day);
        const auto between = [&](float a, float b) { return h>=a && h<b; };
        on[Milk] = weekday && between(7.42f,7.83f);
        on[Van] = weekday && between(9,12);
        on[Open] = weekday && between(8.4f,8.83f);
        on[Shut] = weekday && between(17.42f,17.82f);
        on[Signs] = weekday && between(8.4f,17.82f);
        on[Clean] = weekday && between(9.33f,11.8f) && rain<.16f;
        on[Lunch] = between(11.65f,13.45f) && !year::holiday(day);
        on[Tables] = between(11.4f,15.3f) && rain<.15f && wind<.8f;
        on[Music] = between(11.3f,week==5 ? 17.3f : 15.6f) && rain<.26f && wind<.85f;
        on[Flyers] = weekday && between(10,16.8f) && rain<.4f;
        on[Friends] = between(11,16.7f);
        on[Family] = between(year::school(day) ? 15.25f : 10.6f,17.3f);
        on[Dog] = between(9.7f,17);
        on[Post] = weekday && between(17.2f,17.34f);
        on[Pub] = between(18,23.2f);
        on[Pair] = between(18.3f,22.5f);
        on[Keys] = between(22.3f,23.96f);
    }
};
inline const V3 tables[] = {uv(196.22f,265.65f),uv(197.4f,265.75f)};
inline const V3 boards[] = {uv(197.54f,266.2f),uv(197.63f,271.87f)};
// Return a short distance travelled, a pause at each end and a turn before the way back.
struct Trip {
    float along, turn, gone;
    bool walking;
    Trip(float t, float seconds, float pause) {
        const float a = clip(t/seconds), b = clip((t-seconds-pause)/seconds);
        along = a-b;
        turn = ease((t-seconds-pause+.78f)/.78f)-ease((t-2*seconds-2*pause+.78f)/.78f);
        gone = a+b;
        walking = (a>0 && a<1) || (b>0 && b<1);
    }
};
} }
