// The calendar of Kingsmere: which day of 1997 it is, how long a day lasts, and how one gets to another. The town's own
// clock (town_day.inl) runs on and is never put back, because people remember by it; what is shown is that clock and a
// shift of whole days, and of the hour that was given in March and taken back in October. Everything that wants to know
// the date asks today(). year_air.h has the weather that goes with it, year_days.txt the days somebody marked.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

#include "home_daylight.h"
#include "year_air.h"

namespace trmod { namespace year {
// ---- any thread
int today();                                               // 0..364, 0 is Wednesday, 1 January 1997
int count();                                               // the same going on past the year's end: for the date on a letter
float hour();                                              // of the wall clock, 0..24
Air now();                                                 // the air at this minute
inline int weekday(int day) { return almanac::date(day).weekday; }          // 0 Monday
daylight::Light light(int ticks);                          // what home_daylight.h gives, at the hours of this day's own sun; .hour is the wall clock's
float sun_at_noon();                                       // how high the painted sun may climb today, radians; 0: a scene holds the hour, and its light
float sky_hour(int ticks);                                 // the painted sun's hour for it

struct Marked { int first, last; const wchar_t* name; const wchar_t *en, *ko; };
int marked(const Marked** list);                           // in order
int marked_on(int day);                                    // the row that begins or lasts on that day, -1 none
int next_marked(int day);                                  // the first row that begins after it (round the year)

// ---- the panel and the page (any thread)
void go(int day);                                          // to the next time that date comes round, at this hour
void go_at(int day,float hour);                            // Places and the test clock
void sleep_until(float hour);                              // time goes by
void pass(int minutes);                                    // so much of it
constexpr int kPaces = 4;                                  // a day in 24 minutes, 72, three hours, a day
int pace();
void set_pace(int i);

// ---- the town's clock (control thread, town_day.inl)
double rate();                                             // of its ticks in one of ours, by the day's length chosen
int step();                                                // how many of its ticks go by in one of ours
int leap();                                                // ticks slept through, once
void tick(int raw);                                        // before show()
int show(int raw);                                         // that clock as it is shown
int passing();                                             // counts up whenever the date or the hour was moved by hand

// ---- what is kept of the year, in a file of its own beside Kingsmere.bin, and a copy beside every save of the home
struct Kept {
    uint32_t magic = 0, bytes = 0, version = 0;
    int32_t shift = 0;                                     // minutes
    int32_t turned = -1;                                   // count() of the day whose clocks were changed last
    uint32_t tags[2] = {};                                 // tagged things she has touched
    int32_t words[4] = {-1, -1, -1, -1};                   // how she put the moon into words
    int32_t brought = -1, brought_day = -1;                // what she brought from a Tuesday
    int32_t seen[4] = {};                                  // marked days she was out in: bits
    int32_t reserve[40] = {};
    // ---- version 2
    int32_t news[16] = {};                                 // 0..5 city_press.cpp, 6..11 city_fame.cpp
    uint32_t post[4] = {};                                 // year_post.cpp: letters that have come, letters she has read
    uint8_t card[8][96] = {};                              // cards she has sent herself
    uint32_t checksum = 0;
};
Kept& kept();                                              // control thread
void keep();                                               // write soon
void keep_beside(const std::wstring& folder, unsigned long long save);
void recall_from(const std::wstring& folder, unsigned long long save);

// ---- for files that also stand alone in tests
struct Hooks {
    std::atomic<void (*)(const char*)> test{nullptr};      // the test channel: year <...>
    std::atomic<bool (*)(const char*)> more{nullptr};      // and what the year's other files make of it: year post .., year press .., year fame ..
};
inline Hooks& hooks() { static Hooks h; return h; }
} }
