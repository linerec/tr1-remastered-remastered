// The town's clock put on by so many minutes (year::pass, for "Wait until ...") against the same time lived tick by tick:
// the same date, the same hour, the same air, over midnight, the year's end and the two nights in which the clocks are changed.
//   cl /EHsc /W4 test\year_leap_test.cpp src\year.cpp user32.lib
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include "../src/common.h"
#include "../src/year.h"
#include "../src/town_day.h"
#include "../src/weather.h"
namespace trmod {
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
bool cfg_testing() { return true; }                         // no file is read or written
}
using namespace trmod;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad <= 20) { printf("FAIL line %d: %s   ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static int ticks = 0;                                       // town_day.inl, begin(): its own clock
static void tick(bool runs = true) {
    if (runs) ticks += year::step();
    ticks += year::leap();
    year::tick(ticks);
    daylight::clock_ticks() = year::show(ticks);
}
struct Now { int count, day; float hour; };
static Now now() { return {year::count(), year::today(), year::hour()}; }
static void to(int month, int day, float hour) {            // that day at that hour
    year::go(almanac::day_of(month, day)); tick(false);
    const int on = (int(hour * 60) - int(year::hour() * 60 + .5f) + 1440) % 1440;
    if (on) { year::pass(on); tick(false); }
    if (year::today() != almanac::day_of(month, day)) { year::go(almanac::day_of(month, day)); tick(false); }
}
int main() {
    tick();
    struct { int month, day; float hour; int minutes; const char* what; } const list[] = {
        {6, 10, 12.f, 645, "noon to a quarter to eleven at night"}, {6, 10, 23.25f, 465, "over midnight"}, {6, 10, 9.f, 14, "a quarter of an hour"},
        {12, 31, 22.f, 600, "into the new year"}, {6, 10, 12.f, 9 * 1440 + 95, "nine days"}, {2, 28, 20.f, 720, "the end of February"},
        {3, 29, 22.f, 540, "the night the clocks go on"}, {10, 25, 22.f, 540, "the night they go back"}};
    for (const auto& q : list) {
        to(q.month, q.day, q.hour);
        const Now from = now();
        OK(from.day == almanac::day_of(q.month, q.day) && std::fabs(from.hour - q.hour) < .02f, "%s: begins on %d at %.2f", q.what, from.day, from.hour);
        year::pass(q.minutes);
        tick(false);
        const Now leapt = now();
        const auto air = year::now();
        to(q.month, q.day, q.hour);
        const Now again = now();
        // Lived until the wall clock says the same: in the two nights that takes an hour less or more, as it does for everybody.
        int n = 0;
        const double want = (leapt.count - from.count) * 24. + leapt.hour;
        while ((year::count() - again.count) * 24. + year::hour() < want - 1e-4 && n < 90 * 1440 * 12) { tick(); ++n; }
        const Now lived = now();
        const auto air2 = year::now();
        OK(lived.day == leapt.day && std::fabs(lived.hour - leapt.hour) < .02f, "%s: %d %.2f, lived %d %.2f", q.what, leapt.day, leapt.hour, lived.day, lived.hour);
        OK(std::fabs(air.rain - air2.rain) < .03f && std::fabs(air.fog - air2.fog) < .03f && std::fabs(air.warm - air2.warm) < .3f, "%s: another weather", q.what);
        const int most = q.minutes * 90;
        OK(std::abs(n - most) <= 90 || (std::abs(std::abs(n - most) - 5400) <= 90 && (q.month == 3 || q.month == 10)), "%s: %d ticks lived for %d", q.what, n, most);
        printf("%-42s %d/%.2f to %d/%.2f, %d s at the desk saved\n", q.what, from.day, from.hour, leapt.day, leapt.hour, n / 30);
    }
    const int before = year::passing();
    year::pass(0); tick(false);
    OK(year::passing() == before, "nothing to pass, and the town moves on");
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
