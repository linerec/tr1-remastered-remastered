// Who trades when in the square: no more than arithmetic, so that anybody can ask and a test can go through the year.
#pragma once
#include <cstdint>

#include "almanac.h"

namespace trmod { namespace market {
enum Trade : int8_t { Nobody = -1, Fruit, Veg, Fish, Bread, Cheese, Flowers, Cloth, Crockery, Books, Records, Tools, Trades };
// Folded: the frame. Canvas: the awning is up. Sheeted: the goods lie under a sheet. Late: about half of them are left.
enum Sight : uint8_t { Folded, Canvas, Sheeted, Open, Late };
// halfway: the awning goes up or comes down just now. packed: crates stand about, coming or going.
struct Pitch { Trade trade = Nobody; Sight sight = Folded; bool keeper = false, halfway = false, packed = false; };

inline uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
inline float roll(uint32_t x) { return float(mix(x) & 0xFFFFFF) / 16777216.f; }

// Everybody has a pitch of his own and keeps it. When they come: bit 0 is Monday.
constexpr uint8_t kPlan[] = {Fruit, Bread, Flowers, Veg, Cheese, Fish, Cloth, Fruit, Books, Veg, Crockery, Records, Bread, Fish, Veg, Tools, Flowers, Fruit, Cloth, Cheese, Veg, Books};
constexpr uint8_t kMon = 1, kTue = 2, kWed = 4, kThu = 8, kFri = 16, kSat = 32;
constexpr uint8_t kDays[Trades] = {
    kMon | kTue | kWed | kThu | kFri | kSat,               // fruit
    kMon | kTue | kWed | kThu | kFri | kSat,               // vegetables
    kTue | kWed | kFri | kSat,                             // fish
    kTue | kWed | kThu | kFri | kSat,                      // bread
    kWed | kFri | kSat,                                    // cheese
    kTue | kWed | kThu | kFri | kSat,                      // flowers
    kWed | kSat, kWed | kFri | kSat, kFri | kSat, kSat, kWed | kSat};
constexpr int kQuiet = 248;                                // 6 September: the town stood still
inline bool dark(int day) { return day < 45 || day > 304; }       // home before it is
inline bool paper(Trade t) { return t == Cloth || t == Books || t == Records; }

// Wednesday, Friday and Saturday; on the others a third of the pitches are taken.
inline bool market_day(int day) { const int w = almanac::date(day).weekday; return w == 2 || w == 4 || w == 5; }

// Whether the n-th pitch is taken today, and when its trader comes and starts to pack; Nobody: not today.
inline Trade booked(unsigned n, int day, bool holiday, float& come, float& go, uint32_t& today) {
    const int w = almanac::date(day).weekday;
    const Trade t = Trade(kPlan[n % (sizeof kPlan)]);
    const uint32_t own = mix(n * 7919u + 3);
    today = mix(own ^ uint32_t(day + 1) * 104729u);
    come = go = 0;
    if (holiday || day == kQuiet || w > 5 || !(kDays[t] >> w & 1)) return Nobody;
    if (!market_day(day) && roll(own) > .62f) return Nobody;    // too far to come for a Tuesday
    if (roll(today) < (w == 5 ? .02f : .07f) + (day < 60 ? .05f : 0)) return Nobody;      // ill, or the van
    // Those with the most to unpack come first; everyone is dressed by 08:30.
    come = 5.6f + 1.25f * roll(today + 1) + (market_day(day) ? 0.f : .55f);
    go = 16.0f + .8f * roll(today + 3) - (dark(day) ? .9f : 0.f) - (market_day(day) ? 0.f : 1.f);
    if (t == Fish) go -= 1.2f + .6f * roll(today + 4);     // it does not get better
    if (t == Bread) go -= .8f;
    return t;
}
// The bare frame: the market men put it up half an hour before its trader comes and have it down promptly after he has
// gone, its tubes in the barrow. A pitch nobody has taken today, a Sunday, a holiday and the night have none.
inline bool standing(unsigned n, int day, float hour, bool holiday) {
    float come, go;
    uint32_t today;
    return booked(n, day, holiday, come, go, today) != Nobody && hour > come - .45f && hour < go + .85f;
}
// The order of the pitches along the rows, whatever order the city file has the frames in (city units).
inline float along_rows(float x, float z) { return x * .83f + z * 2.9f; }

// The n-th stall at that hour. holiday: nobody comes. rain: 0..1
inline Pitch pitch(unsigned n, int day, float hour, float rain, bool holiday) {
    Pitch p;
    float come, go;
    uint32_t today;
    const Trade t = booked(n, day, holiday, come, go, today);
    if (t == Nobody) return p;
    p.trade = t;
    const float sold = 13.2f + 1.7f * roll(today + 2);
    if (hour < come || hour > go + .75f) { return p; }
    p.keeper = p.packed = true;
    p.halfway = (hour > come + .12f && hour < come + .2f) || (hour > go + .5f && hour < go + .6f);
    if (hour < come + .2f || hour > go + .5f) return p;
    p.sight = Canvas;
    if (hour < come + .4f || hour > go + .25f) return p;
    p.sight = Sheeted;
    p.packed = false;
    if (hour < come + .65f || hour > go) return p;
    if (paper(t) && rain > .34f + .3f * roll(today + 5)) return p;
    p.sight = hour < sold ? Open : Late;
    return p;
}
} }
