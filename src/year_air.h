// The weather of 1997 on an English Channel coast, in our own coarse words, one word a day, and what hour follows from
// what word: rain, snow, wet ground, cloud, fog, wind and warmth. Pure, no state: the sky, the street, the sound, the
// television page and the voice on the telephone all ask here, so they agree. test/year_test.cpp.
//
// A word has four letters. The sky: c clear, f fair, o dull, d drizzle, s showers, r rain, R rain all day, m rain in the
// morning, e in the evening, t hot and then a thunderstorm, h hail and thunder, w snow showers, S snow, L snow lying.
// Then F fog in the morning, x a hard frost, or nothing. Then how warm the day gets (0 frost all day .. 9 thirty
// degrees), then the wind (Beaufort's numbers).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "almanac.h"

namespace trmod { namespace year {
constexpr int kDays = almanac::kDays;
inline const char* word(int day) {
    static const char* const month[12] = {
        "o.05 S.06 L.03 L.03 L.13 o.13 L.02 LF02 w.04 L.13 d.34 o.34 f.34 c.32 cF12 oF22 r.34 r.35 m.23 o.23 r.24 s.24 o.23 f.33 f.33 o.32 oF31 "
        "cF21 o.22 cx12 cF21",
        "o.23 f.33 ex34 r.35 f.33 o.34 r.35 cx34 r.35 r.46 R.46 r.47 s.28 cx23 o.33 r.36 R.47 s.36 r.46 s.46 f.45 o.44 r.46 R.47 s.47 f.35 m.35 "
        "f.44",
        "m.45 f.44 R.36 s.35 r.45 f.44 cF42 cF42 oF42 oF41 cF51 cF52 d.43 s.43 f.52 f.43 m.43 r.44 f.43 cx42 cx42 r.43 s.43 s.43 m.43 f.53 s.54 "
        "f.44 c.42 cx42 c.52",
        "c.52 c.52 f.43 cx43 f.42 o.52 f.52 c.51 c.61 c.62 c.52 cx52 f.52 f.53 o.42 c.52 cx42 f.43 f.34 cx34 cx43 cx42 f.53 e.53 R.35 s.44 s.64 "
        "m.54 f.53 c.62",
        "c.72 c.82 e.73 h.64 R.45 w.36 s.35 r.35 s.44 r.55 s.54 s.54 s.53 f.63 s.63 s.64 t.83 s.73 h.64 r.64 s.44 f.44 c.54 c.54 c.63 c.73 c.64 "
        "f.54 c.73 c.73 c.73",
        "c.63 f.73 f.73 c.72 t.83 h.73 s.73 d.72 o.72 r.73 R.73 s.64 s.64 s.54 o.53 f.53 s.63 r.64 r.55 R.56 r.56 s.65 s.64 r.54 R.56 R.46 r.55 "
        "s.55 s.54 r.54",
        "s.54 r.54 s.54 d.53 f.73 f.72 c.82 c.82 c.82 f.73 f.72 e.73 s.73 d.72 f.72 r.74 s.64 s.73 f.82 c.82 c.82 d.82 e.83 r.74 s.73 r.74 f.73 "
        "f.72 t.83 s.73 r.64",
        "f.73 o.73 r.64 r.73 s.73 t.82 cF91 c.91 c.91 c.91 f.82 t.92 s.82 f.82 c.82 c.92 e.83 f.82 c.92 h.83 s.73 d.82 s.73 R.74 r.74 s.74 r.75 "
        "s.75 R.65 r.74 s.73",
        "o.73 e.73 r.65 f.73 d.63 f.62 f.62 c.72 f.72 c.72 r.64 s.64 cx53 cx52 f.63 m.62 c.62 e.83 r.54 f.63 c.62 c.62 cF61 cF61 oF62 c.62 cF61 "
        "cF61 c.72 f.62",
        "c.72 f.62 cF52 f.62 o.62 R.65 s.55 R.65 r.64 s.54 r.45 s.44 f.43 R.45 s.44 f.53 c.52 cF72 c.72 f.44 c.44 cx43 cx42 cx42 cx42 oF42 cx42 "
        "cx33 cx32 cx32 o.42",
        "o.42 cF42 oF42 r.44 m.53 s.45 R.45 r.45 s.34 r.45 d.43 f.43 cF41 dF42 d.54 d.54 r.55 r.55 R.46 s.45 s.34 cF32 r.34 d.33 dF32 r.35 R.36 "
        "R.46 s.45 s.34",
        "r.24 w.14 o.13 f.23 r.35 f.34 r.45 d.45 r.46 r.56 s.45 f.34 o.33 o.33 ox24 wx15 r.36 R.35 r.35 o.34 o.33 r.35 r.47 r.59 s.56 f.35 s.25 "
        "r.36 s.35 r.46 f.35"};
    const auto d = almanac::date(day);
    return month[d.month - 1] + 5 * (d.day - 1);
}
// The bank holidays of England that year; the days the schools are open.
inline bool holiday(int day) {
    const auto d = almanac::date(day);
    const int k = d.month * 100 + d.day;
    return k == 101 || k == 328 || k == 331 || k == 505 || k == 526 || k == 825 || k == 1225 || k == 1226;
}
inline bool school(int day) {
    const auto d = almanac::date(day);
    const int k = d.month * 100 + d.day;
    if (d.weekday > 4 || holiday(day) || k < 106 || (k >= 217 && k <= 221) || (k >= 327 && k <= 411) || (k >= 526 && k <= 530)) return false;
    return !((k > 723 && k < 903) || (k >= 1027 && k <= 1031) || k > 1219);
}
struct Word { char sky, mark; int warm, wind; };
inline Word word_of(int day) { const char* w = word(day); return {w[0], w[1], w[2] - '0', w[3] - '0'}; }

inline float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
inline uint32_t dice(int day, uint32_t k) {
    uint32_t n = uint32_t(((day % kDays) + kDays) % kDays) * 2654435761u ^ (k + 1) * 40503u * 65537u;
    n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u;
    return n ^ n >> 16;
}
inline float roll(int day, uint32_t k) { return float(dice(day, k) & 0xFFFFu) / 65535.f; }

// What falls in a day: hours of the wall clock, on past midnight where it must.
struct Fall_ { float from, to, rate; uint8_t snow, thunder; };
inline int falls(int day, Fall_* out) {
    const Word w = word_of(day);
    int n = 0;
    const auto add = [&](float from, float to, float rate, bool snow = false, bool thunder = false) {
        if (n < 10) out[n++] = {from, to, rate, uint8_t(snow), uint8_t(thunder)};
    };
    // The days whose hour is known.
    switch (day) {
    case 125: for (float at : {7.6f, 9.9f, 12.4f, 14.1f, 16.8f}) add(at, at + .55f, .55f, true); return n;     // 6 May: snow
    case 136: add(16.4f, 18.1f, 1.f, false, true); add(20.6f, 21.4f, .7f, false, true); return n;              // 17 May: hail
    case 180: add(10.5f, 23.5f, .5f); return n;                                                              // 30 June
    case 258: add(4.5f, 11.f, .45f); return n;                                                               // 16 September: it clears
    case 308: add(2.f, 11.5f, .55f); return n;                                                               // 5 November: a dry evening
    case 311: add(12.f, 25.5f, .55f); return n;                                                              // 8 November
    case 357: add(9.f, 15.5f, .55f); add(16.2f, 25.f, .85f); return n;                                       // Christmas Eve
    default: break;
    }
    const float a = roll(day, 1), b = roll(day, 2);
    switch (w.sky) {
    case 'd': add(5 + 2 * a, 12 + 2 * b, .11f); add(14.5f + a, 20.5f + b, .13f); break;
    case 's': case 'h': case 'w': {
        const int k = w.sky == 's' ? 3 + int(dice(day, 3) % 3) : 4;
        for (int i = 0; i < k; ++i) {
            const float at = 7.2f + (13.5f * (float(i) + .15f + .6f * roll(day, 10 + uint32_t(i)))) / float(k), size = roll(day, 30 + uint32_t(i));
            add(at, at + .35f + .65f * size, w.sky == 'w' ? .4f : .40f + .5f * size, w.sky == 'w', w.sky == 'h');
        }
        break;
    }
    case 'r': { const float at = 3 + 11 * a; add(at, at + 6.5f + 3 * b, .36f + .16f * b); break; }
    case 'R': add(2 + 3 * a, 11 + 2 * a, .62f + .2f * b); add(11.6f + 2 * a, 21 + 3 * b, .8f); break;
    case 'm': add(1 + a, 8.6f + 1.6f * b, .45f); break;
    case 'e': add(17.4f + 1.6f * a, 24.5f, .42f); break;
    case 't': add(17 + 1.6f * a, 18.6f + 2 * a, 1.f, false, true); add(21.2f + a, 22.2f + a, .6f, false, true); break;
    case 'S': add(1.5f, 17.f, .75f, true); break;
    default: break;
    }
    return n;
}
struct Air {
    float rain = 0, snow = 0, wet = 0, cover = 0;         // falling, lying: 0..1
    float cloud = 0, fog = 0, thunder = 0;
    float low = 0;                                        // mist that lies on the water at dawn
    float fret = 1;                                       // fog that comes in from the sea: how far inland its edge is, 0 out at sea .. 1 everywhere
    float wind = .2f, from[2] = {-.8f, -.6f};             // 0 calm .. 1 storm; where it comes from (east, north)
    float warm = 12;                                      // degrees
    float dew = 8;                                        // at how many its water would settle
    float top = 40;                                       // how high the fog reaches, metres over the water
    float creep = 0;                                      // what hangs over the ground to one's knees: mist of a still night, steam off a wet street
    uint8_t kind = 0;                                     // of the fog: Fogs
    float damp() const { return (std::min)(1.f, std::exp(17.63f * dew / (243.f + dew) - 17.63f * warm / (243.f + warm))); }       // relative, 0..1 (Magnus)
};

// ---- how warm it is, how damp, and the fog that comes of the two.
// A day's highest and lowest are in its word. The air keeps the water the day has put into it; once the ground has cooled it to its dew point,
// what it can hold no longer hangs in it. That wants a long night, no cloud, no wind and wet ground: autumn and winter, from the late evening
// until the sun has warmed the ground again, which is soon in September and not before dinner in December. The other fog is the sea's: mild
// damp air over water that is still cold, from March to August; it stands off the shore and comes in with the morning.
struct Sun { float rise, noon, set; };                    // of the wall clock
inline Sun sun_hours(int day);
inline float noon_height(int day);
inline int wrapped(int day) { return ((day % kDays) + kDays) % kDays; }
inline float high_of(const Word& w) { static const float top[10] = {0, 3, 6, 9, 12, 15, 18.5f, 21.5f, 25, 30}; return top[w.warm]; }
inline float low_of(const Word& w) { return high_of(w) - (w.mark == 'x' ? 11.f : w.sky == 'c' ? 10.f : w.sky == 'f' ? 8.f : 5.5f); }
inline float degrees(int day, float hour) {
    const Word w = word_of(wrapped(day)), next = word_of(wrapped(day + 1)), last = word_of(wrapped(day - 1));
    // Coldest at six, warmest at three.
    const float up = hour < 6 ? 0.f : hour < 15 ? ease((hour - 6) / 9) : ease((30 - hour) / 15);
    return hour >= 15 ? low_of(next) + (high_of(w) - low_of(next)) * up : low_of(w) + ((hour < 6 ? high_of(last) : high_of(w)) - low_of(w)) * (hour < 6 ? .25f * ease((6 - hour) / 6) : up);
}
// The Channel off the harbour: seven degrees at the end of February, seventeen at the end of August.
inline float sea_degrees(int day) { return 12.3f - 4.9f * std::cos(6.2831853f * float(day - 58) / 365.f); }
struct Fogs {
    enum Kind : uint8_t { None, Ground, Sea, Frost, Smoke, Murk };
    float thick = 0;                                      // at its thickest, 0..1
    float on = 0, gone = 0;                               // from when to when, hours of the day whose morning it is: the evening before is below 0
    float top = 30;                                       // metres
    float dew = 8;                                        // the dew point of that day
    float in = 1;                                         // the sea's: how far it comes
    uint8_t kind = None;
};
inline Fogs fogs_made(int day) {
    const Word w = word_of(day), last = word_of(wrapped(day - 1));
    const auto closed = [](char s) { return s == 'c' || s == 't' ? .05f : s == 'f' ? .30f : s == 's' || s == 'h' || s == 'w' || s == 'L' || s == 'm' ? .50f : .90f; };
    const auto rained = [](char s) { return s == 'r' || s == 'R' || s == 'e' || s == 'd' ? 1.7f : s == 's' || s == 'h' || s == 'm' || s == 't' || s == 'S' || s == 'w' ? 1.1f : s == 'L' ? .6f : 0.f; };
    const auto d = almanac::date(day);
    const float rise = sun_hours(day).rise, set = sun_hours(wrapped(day - 1)).set - 24, night = rise - set;      // hours of dark
    const float wind = .35f * float(last.wind) + .65f * float(w.wind), calm = 1 - ease((wind - 1.5f) / 2.6f);
    const bool known = w.mark == 'F';                                                                            // it was in the papers
    const float cloud = known ? .12f : .5f * (closed(last.sky) + closed(w.sky)), low = low_of(w), sea = sea_degrees(day);
    const float cooled = .42f * night * (1 - .72f * cloud) * calm;                                               // degrees the ground has lost by the morning
    const float damp = rained(last.sky) + 1.4f * ease((sea - low - 1) / 9);                                      // wet ground; and warm water near by
    float over = cooled + damp - 4.2f;                                                                           // the degrees below its dew point
    Fogs o;
    o.dew = low + (known ? .9f : -.6f + .45f * damp) - (w.sky == 'c' && !known ? .9f : 0.f);
    const float high_sun = ease((noon_height(day) - .27f) / .85f);                                               // 0 at Christmas .. 1 at midsummer
    const bool falls_then = w.sky == 'r' || w.sky == 'R' || w.sky == 'm' || w.sky == 'S';
    if ((known && (d.month == 3 || d.month == 8)) || (!known && d.month >= 4 && d.month <= 8 && (w.sky == 'c' || w.sky == 'f' || w.sky == 't') && w.wind <= 3 && high_of(w) - sea > 4 && roll(day, 73) < .20f)) {
        o.kind = Fogs::Sea;
        o.thick = known ? .86f + .14f * roll(day, 71) : .58f + .34f * roll(day, 71);
        o.on = -1.5f; o.gone = known ? 11.6f : 13.f;
        o.top = 34 + 26 * roll(day, 74);
        o.in = known ? 1.f : .22f + .20f * roll(day, 75);                                                        // most only look at the town
        return o;
    }
    if (known) over = (std::max)(over, 1.f) + 1.6f;
    else if (falls_then) over = 0;
    if (over <= 0) return o;
    o.kind = low < 0 ? Fogs::Frost : Fogs::Ground;
    // Of the days nobody wrote down only a mist.
    o.thick = known ? (std::min)(1.f, .58f + .22f * ease((over - 2.4f) / 3.4f) + .12f * ease((night - 11) / 4) + .10f * roll(day, 71)) : .36f * ease(over / 2.6f) * (.55f + .45f * roll(day, 71));
    o.on = set + 1.5f + (night - 5) * (1 - ease(over / 5.5f));
    o.gone = rise + 1.5f + (known ? 6.2f : 2.4f) * o.thick * (1 - high_sun) + .9f * cloud;
    // Now and then a winter's day does not get rid of it.
    if (known && high_sun < .12f && w.wind <= 2 && roll(day, 76) > .55f) o.gone = 25;
    o.top = 13 + 25 * o.thick + 12 * roll(day, 74);
    return o;
}
inline const Fogs& fogs(int day) {
    static const struct All { Fogs of[kDays]; All() { for (int i = 0; i < kDays; ++i) of[i] = fogs_made(i); } } all;
    return all.of[wrapped(day)];
}
inline float fog_at(int day, float h) {                   // the fog of one morning; h from the evening before on
    const Fogs& f = fogs(day);
    if (f.thick <= 0) return 0;
    return f.thick * ease((h - f.on) / 3) * ease((f.gone - h) / 2.6f) * (.93f + .07f * std::sin(h * 1.3f + 6 * roll(wrapped(day), 77)));
}
struct FogNow { float thick = 0, top = 40; uint8_t kind = 0; int day = 0; };
inline FogNow fog_now(int day, float hour) {
    FogNow o;
    day = wrapped(day);
    for (int i = -1; i < 2; ++i) {
        const float h = hour - 24 * float(i), t = fog_at(day + i, h);
        if (t <= o.thick) continue;
        const Fogs& f = fogs(day + i);
        // It grows from the ground, and lifts when it goes.
        const float grown = f.top * (.5f + .5f * ease((h - f.on) / 8)) + 24 * ease((h - f.gone + 3) / 3);
        o = {t, grown + (150 - grown) * (1 - ease(t / .30f)), f.kind, wrapped(day + i)};                             // a thin one has no top to be seen
    }
    // On the fifth of November the town makes its own.
    const float smoke = day == 308 ? .42f * ease((hour - 19.2f) / 2) : day == 309 ? .42f * ease((7 - hour) / 5) : 0.f;
    if (smoke > o.thick) o = {smoke, 48, Fogs::Smoke, day};
    return o;
}
inline float fog(int day, float hour) { return fog_now(day, hour).thick; }
// How far one sees in it, metres.
inline float sees(float fog) { return fog < .004f ? 1e6f : 42.f * std::pow(fog, -2.2f); }
// Sea fret: it stands off the shore, comes in with the morning and goes out again.
inline bool sea_fog(int day) { return fogs(day).kind == Fogs::Sea; }
inline float fret(int day, float hour) {
    if (!sea_fog(day)) return 1;
    return (std::min)(1.f, .10f + .95f * fogs(day).in * ease((hour - 4.6f) / 2.2f) * ease((11.2f - hour) / 3.4f) + .10f * std::sin(hour * 2.1f) * std::sin(hour * .7f));
}
// Its edge, in blocks from the city's western side: what lies east of it is in it.
inline float fret_edge(float in) { return 500.f - 560.f * in; }
inline float in_fret(float in, float u) { return in >= 1 ? 1.f : .10f + .90f * ease((u - fret_edge(in)) / 60 + .5f); }
// Mist on the water: after a clear still night, until the sun has looked at it.
inline float low_mist(int day, float hour) {
    const Word w = word_of(((day % kDays) + kDays) % kDays);
    if (hour > 14 && w.sky == 'c' && w.wind <= 2) { // JOY mist: cold air settles in the hollows as the sun goes down
        const float dusk = sun_hours(day).set;
        return (.28f + .32f * roll(day, 72)) * ease((hour - dusk + 1.1f) / 1.4f) * ease((24 - hour) / 2);
    }
    const bool still = w.wind <= 3 && (w.sky == 'c' || w.sky == 'f' || w.sky == 't' || w.mark);
    return still ? (.55f + .45f * roll(day, 72)) * ease((hour - 2.5f) / 2.5f) * ease((9.4f - hour) / 2.6f) : 0.f;
}
inline float breeze(int day, float hour, float rain = 0) {
    const auto b = [](int d) { return (std::max)(.03f, float(word_of(d).wind) * .106f - .04f); };
    const float t = (hour - 12) / 24, k = std::fabs(t), w = b(day) * (1 - k) + b(day + (t < 0 ? -1 : 1)) * k;
    const auto noise = [&](int q) { return roll(q / 6, 50 + uint32_t(q % 6)); };
    const float h = float(day) * 6 + hour / 4;
    const int i = int(std::floor(h));
    const float f = ease(h - float(i)), n = noise(i) * (1 - f) + noise(i + 1) * f;
    float r = w * (.86f + .28f * n) + .05f * ease((hour - 9) / 3) * ease((19 - hour) / 3) + .06f * rain;
    if (day == 357) r = (std::max)(r, .60f + .42f * std::exp(-(hour - 18) * (hour - 18) / 30));      // 111 miles an hour in Wales
    if (day != 308 && day != 309) r *= 1 - .5f * ease((fog(day, hour) - .1f) / .4f);
    return (std::min)(1.f, r);
}
// Where it comes from, radians from north by east. South-west, but in the cold spells.
inline float wind_from(int day) {
    const int d = ((day % kDays) + kDays) % kDays;
    if (d <= 9 || (d >= 348 && d <= 350)) return 1.35f;                                        // off the Continent
    if ((d >= 123 && d <= 127) || (d >= 107 && d <= 112) || (d >= 299 && d <= 303)) return .15f;    // down from the Arctic
    return 3.93f + 1.1f * (roll(d, 60) - .5f);
}
inline float cover(int day, float hour) {
    // Snow as it lies at the end of a day. It only lay in the first days of the year.
    const auto end = [](int d) {
        if (d < 0 || d > 14) return 0.f;
        float c = 0;
        for (int i = 0; i <= d; ++i) { const Word w = word_of(i); c = w.sky == 'S' ? .9f : w.warm <= 1 ? c * (w.sky == 'L' ? .97f : .86f) : c * .1f; }
        return c < .05f ? 0.f : c;
    };
    if (day > 15) return 0;
    const float a = end(day - 1), b = end(day);
    return a + (b - a) * (b > a ? ease((hour - 2) / 12) : ease(hour / 18));
}
inline Air air(int day, float hour) {
    day = ((day % kDays) + kDays) % kDays;
    Air o;
    const Word w = word_of(day), next = word_of(day + 1), last = word_of(day - 1);
    const float dry = .30f + .055f * float(w.warm);                         // of the wet, gone in an hour
    float near_ = 0, steam = 0;                                             // a shower's cloud comes before it, and after it a warm street steams
    for (int back = -1; back < 2; ++back) {
        Fall_ f[10];
        const int n = falls(day - back, f);
        const float h = hour + 24.f * float(back);
        for (int i = 0; i < n; ++i) {
            const Fall_& q = f[i];
            const float in = (h - q.from) * 60, left = (q.to - h) * 60;       // minutes
            near_ = (std::max)(near_, ease((h - q.from + 1.1f) / .9f) * ease((q.to + .8f - h) / .9f));
            if (in > 0 && left > 0) {
                const float gust = .84f + .10f * std::sin(.19f * in) + .06f * std::sin(.47f * in), k = q.rate * gust * ease(in / 7) * ease(left / 9);
                (q.snow ? o.snow : o.rain) = (std::max)(q.snow ? o.snow : o.rain, k);
                if (q.thunder) o.thunder = (std::max)(o.thunder, k);
            }
            if (in > 0) {
                const float soaked = ease(in / 16) * (std::min)(1.f, q.rate * 2.4f) * (q.snow ? .5f : 1.f);
                o.wet = (std::max)(o.wet, left > 0 ? soaked : soaked * ease(1 + left / 60 * dry * .5f));
                if (left <= 0 && !q.snow) steam = (std::max)(steam, soaked * ease(-left / 8) * ease((95 + left) / 70));
            }
        }
    }
    // From November to February a fair day is a pale one; what is clear and frosty stays clear.
    const float grey = day < 180 ? ease((74.f - float(day)) / 34) : ease((float(day) - 284) / 34);
    const auto sky = [grey](char s) {
        switch (s) {
        case 'c': return .02f; case 'f': return .24f + .32f * grey; case 'o': return .88f; case 'd': return .95f; case 's': return .42f + .16f * grey; case 'r': return .72f;
        case 'R': return 1.f; case 'h': return .45f; case 'w': return .55f + .10f * grey; case 'S': return 1.f; case 'L': return .35f + .15f * grey; default: return .08f;
        }
    };
    const float t = (hour - 12) / 24, k = ease((std::fabs(t) - .34f) / .32f);
    o.cloud = sky(w.sky) * (1 - k) + sky(t < 0 ? last.sky : next.sky) * k;
    o.cloud = (std::max)(o.cloud, near_);
    o.warm = degrees(day, hour);
    {
        const FogNow f = fog_now(day, hour);
        o.kind = f.kind; o.top = f.top;
        o.fog = f.thick * (1 - .8f * ease(o.rain / .35f));                      // rain washes it out
        const float murk = .15f * ease((o.rain - .30f) / .6f) + .24f * ease((o.snow - .12f) / .6f);              // and hangs a curtain of its own
        if (murk > o.fog) { o.fog = murk; o.top = 220; o.kind = Fogs::Murk; }
        // Under it the sun does not warm the day.
        const float cold = low_of(word_of(f.day)) + 1.6f;
        if (o.warm > cold && (o.kind == Fogs::Ground || o.kind == Fogs::Frost)) o.warm += (cold - o.warm) * .72f * ease(f.thick / .55f);
        const float b = fogs(day + (t < 0 ? -1 : 1)).dew, there = fogs(day).dew;
        o.dew = there + (b - there) * std::fabs(t);
        o.dew = (std::max)(o.dew, o.warm - 14 * (1 - .75f * ease((std::max)(o.wet, o.rain * 2)))); // no desert, and a wet street gives its water back
        if (o.kind != Fogs::Smoke) o.dew += (o.warm - o.dew) * ease(o.fog / .12f);
        o.dew = (std::min)(o.dew, o.warm);
        const float still = 1 - ease((float(w.wind) - 1.5f) / 2.6f);
        const float knee = still * ease(f.thick / .10f) * (1 - .6f * ease((f.thick - .5f) / .3f));
        o.creep = (std::max)(f.kind == Fogs::Smoke ? 0.f : knee * .8f, steam * (.35f + .65f * still) * ease((o.warm - 12) / 9));
    }
    o.fret = fret(day, hour);
    o.low = low_mist(day, hour);
    o.cloud = (std::max)(o.cloud, .8f * ease(o.fog * 1.3f));
    o.cover = cover(day, hour);
    if (o.cover < .02f && day != 308 && day != 309) o.wet = (std::max)(o.wet, .42f * ease(o.fog * 1.5f));      // it settles on everything
    if (o.cover > .02f) o.wet = (std::max)(o.wet, .25f * (1 - o.cover));
    o.wind = breeze(day, hour, (std::max)(o.rain, o.snow));
    const float az = wind_from(day);
    o.from[0] = std::sin(az); o.from[1] = std::cos(az);
    return o;
}

// How many of the photographed clouds are up there that day, 0..1. They go and others come in the hour round midnight.
inline float clouds_there(int day, float hour) {
    const Word w = word_of(day);
    const float r = roll(day, 90) - .5f, k = w.sky == 'c' ? (w.mark == 'x' ? .16f : .34f) + .22f * r : w.sky == 'f' ? .62f + .30f * r : w.sky == 'L' ? .45f : w.sky == 't' ? .55f : w.sky == 's' || w.sky == 'h' ? .88f + .2f * r : .8f;
    const float off = (std::min)(hour, 24 - hour);
    return (std::max)(0.f, (std::min)(1.f, k)) * ease(off / .6f);
}

// ---- light. The painted day (home_daylight.h, sky_atmo.h) has its sun up at ten past six and down at five past seven, every
// day. The year's has its own: the clock is stretched so that the painted sun keeps the real one's hours.
inline Sun sun_hours(int day) {
    day = ((day % kDays) + kDays) % kDays;
    const double jd = almanac::julian(day, 12.);
    const auto s = almanac::sun(jd);
    const double f = almanac::kLatitude * almanac::kDeg;
    const double c = (std::sin(-.833 * almanac::kDeg) - std::sin(f) * std::sin(s.dec)) / (std::cos(f) * std::cos(s.dec));
    // Noon: where the hour angle is nothing.
    double noon = almanac::summer(day, 12.) ? 13.08 : 12.08;
    for (int i = 0; i < 3; ++i) {
        const double j = almanac::julian(day, noon), d = j - 2451545.;
        const double h = std::remainder((280.46061837 + 360.98564736629 * d + almanac::kLongitude) * almanac::kDeg - almanac::sun(j).ra, 2 * almanac::kPi);
        noon -= h / almanac::kPi * 12;
    }
    const double half = std::acos((std::max)(-1., (std::min)(1., c))) / almanac::kPi * 12;
    return {float(noon - half), float(noon), float(noon + half)};
}
// How high it gets that day, radians: 16 degrees at Christmas, 63 at midsummer.
inline float noon_height(int day) {
    const auto s = almanac::sun(almanac::julian(((day % kDays) + kDays) % kDays, 12.));
    return float(almanac::kPi / 2 - almanac::kLatitude * almanac::kDeg + s.dec);
}
inline float painted_hour(int day, float hour) {
    constexpr float R = 6.17f, N = 12.625f, S = 19.08f;
    const Sun s = sun_hours(day);
    if (hour >= s.rise && hour <= s.noon) return R + (N - R) * (hour - s.rise) / (s.noon - s.rise);
    if (hour >= s.noon && hour <= s.set) return N + (S - N) * (hour - s.noon) / (s.set - s.noon);
    const bool eve = hour > s.set;
    const float down = eve ? s.set : sun_hours(day - 1).set - 24, up = eve ? sun_hours(day + 1).rise + 24 : s.rise;
    float h = S + (24 + R - S) * (hour - down) / (up - down);
    // Dusk lasts as long as dusk lasts: near the sun's hours the clock runs at its own pace.
    const float after = hour - down, before = up - hour;
    if (after < 2) h += (S + after - h) * ease(1 - after / 2);
    else if (before < 2) h += (24 + R - before - h) * ease(1 - before / 2);
    return h >= 24 ? h - 24 : h;
}

// ---- what a year does to a tree: how many of its leaves are there, and their colour over the summer's.
struct Leaves { float many, rgb[3]; };
inline Leaves leaves(int day) {
    static const struct { int day; float many, r, g, b; } key[] = {
        {0, .0f, 1.f, 1.f, 1.f}, {78, .0f, 1.f, 1.f, 1.f}, {100, .28f, 1.25f, 1.45f, .8f}, {124, .82f, 1.18f, 1.32f, .75f}, {152, 1.f, 1.f, 1.05f, .9f},
        {212, 1.f, .86f, .88f, .85f}, {262, 1.f, 1.f, .92f, .7f}, {284, .96f, 1.75f, 1.05f, .45f}, {304, .78f, 2.3f, 1.05f, .32f}, {322, .34f, 2.1f, .85f, .30f},
        {338, .03f, 1.7f, .75f, .35f}, {345, 0.f, 1.f, 1.f, 1.f}, {365, .0f, 1.f, 1.f, 1.f}};
    day = ((day % kDays) + kDays) % kDays;
    int i = 0;
    while (key[i + 1].day < day) ++i;
    const auto &a = key[i], &b = key[i + 1];
    const float f = float(day - a.day) / float(b.day - a.day);
    return {a.many + (b.many - a.many) * f, {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f}};
}
} }
