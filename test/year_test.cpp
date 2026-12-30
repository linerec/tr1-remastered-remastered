// The calendar, the weather and the light of 1997 against what is known of that year (sources: docs in the job's notes).
#include <cstdio>
#include <cstring>

#include "../src/year_air.h"
using namespace trmod;
namespace {
int bad = 0;
void check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    bad += !ok;
}
int at(int month, int day) { return almanac::day_of(month, day); }
struct Marked { int first, last; const wchar_t* name; const wchar_t *en, *ko; };
const Marked kMarked[] = {
#include "../src/year_days.inl"
};
}
int main() {
    // ---- the words
    bool whole = true;
    for (int d = 0; d < year::kDays; ++d) {
        const char* w = year::word(d);
        const auto date = almanac::date(d), next = almanac::date(d + 1);
        const char end = date.month == next.month ? ' ' : 0;
        if (!strchr("cfodsrRmethwSL", w[0]) || !strchr(".Fx", w[1]) || w[2] < '0' || w[2] > '9' || w[3] < '1' || w[3] > '9' || w[4] != end) {
            printf("  %d/%d '%.5s'\n", date.month, date.day, w);
            whole = false;
        }
    }
    check(whole, "365 words of four letters, a month a line");
    int wet[12] = {}, warm[12] = {}, n[12] = {};
    for (int d = 0; d < year::kDays; ++d) {
        const auto w = year::word_of(d);
        const int m = almanac::date(d).month - 1;
        wet[m] += strchr("sdrRmethw", w.sky) != nullptr;
        warm[m] += w.warm;
        ++n[m];
    }
    printf("wet days");
    for (int m = 0; m < 12; ++m) printf(" %d", wet[m]);
    printf("; warmth");
    for (int m = 0; m < 12; ++m) printf(" %.1f", float(warm[m]) / float(n[m]));
    printf("\n");
    check(wet[5] >= 20 && wet[3] <= 7 && wet[0] <= 11, "a wet June, a dry April, a dry January");
    check(warm[7] * 31 >= warm[6] * 31 && float(warm[7]) / 31 > 7.f && float(warm[0]) / 31 < 2.5f, "August the hottest month, January the coldest");
    // ---- hours of it
    check(year::air(at(5, 6), 10.1f).snow > .3f && year::air(at(5, 6), 10.1f).rain == 0, "snow on the morning of 6 May");
    check(year::air(at(5, 1), 12).rain == 0 && year::air(at(5, 1), 12).warm > 18, "polling day dry and warm");
    check(year::air(at(6, 30), 17).rain > .3f, "rain at five on 30 June");
    check(year::air(at(9, 16), 19.5f).cloud < .1f && year::air(at(9, 16), 19.5f).rain == 0, "a clear evening for the eclipse");
    check(year::air(at(8, 10), 15).warm > 28 && year::air(at(8, 10), 15).cloud < .1f, "thirty degrees on 10 August");
    check(year::air(at(1, 3), 12).cover > .7f && year::air(at(1, 14), 12).cover == 0, "snow lies in the first days and is gone by the middle of January");
    check(year::air(at(12, 24), 18).wind > .95f && year::air(at(8, 9), 5).wind < .15f, "Christmas Eve blows, an August dawn does not");
    check(year::fog(at(3, 10), 6) > .5f && year::fog(at(3, 10), 14) == 0, "fog on the morning of 10 March");
    check(year::sees(1) > 35 && year::sees(1) < 60 && year::sees(.3f) > 400 && year::sees(0) > 1e5f, "how far one sees in it");
    check(year::fret(at(8, 7), 2) < .3f && year::fret(at(8, 7), 8) > .9f && year::fret(at(8, 7), 15) < .3f && year::fret(at(11, 22), 2) == 1, "the sea's fog comes in and goes out");
    check(year::in_fret(.4f, 480) > .9f && year::in_fret(.4f, 60) < .2f, "it has an edge");
    check(year::low_mist(at(9, 20), 6.5f) > .4f && year::low_mist(at(9, 20), 12) == 0 && year::low_mist(at(12, 24), 6.5f) == 0, "mist on the river after a still night");
    check(year::low_mist(at(10, 3), 19) > .2f && year::low_mist(at(10, 3), 12) == 0 && year::low_mist(at(10, 6), 19) == 0, "mist settles on a clear calm evening"); // JOY mist
    check(year::air(at(11, 5), 20).rain == 0 && year::air(at(11, 5), 21.5f).fog > .2f, "bonfire night dry, and smoky by half past nine");
    check(year::air(at(12, 31), 23.9f).rain == 0, "a dry midnight on the last day");
    float jump = 0;
    int where = 0;
    for (int d = 0; d < year::kDays; ++d) {
        const auto a = year::air(d, 23.999f), b = year::air(d + 1, 0);
        const float j = (std::max)((std::max)(std::fabs(a.rain - b.rain), std::fabs(a.wet - b.wet)), (std::max)(std::fabs(a.fog - b.fog), (std::max)(std::fabs(a.cloud - b.cloud), std::fabs(a.wind - b.wind))));
        const float k = (std::max)((std::max)(j, std::fabs(a.warm - b.warm) / 20), std::fabs(a.cover - b.cover));
        if (k > jump) { jump = k; where = d; }
    }
    printf("largest step at a midnight %.3f after day %d\n", jump, where);
    check(jump < .1f, "nothing jumps at midnight");
    // ---- light
    const auto june = year::sun_hours(at(6, 21)), december = year::sun_hours(at(12, 21));
    printf("sun: 21 June %.2f to %.2f, 21 December %.2f to %.2f\n", june.rise, june.set, december.rise, december.set);
    check(std::fabs(june.rise - 4.87f) < .12f && std::fabs(june.set - 21.35f) < .12f, "the longest day, by British Summer Time");
    check(std::fabs(december.rise - 8.08f) < .12f && std::fabs(december.set - 16.02f) < .12f, "the shortest");
    bool on = true;
    for (int d = 0; d < year::kDays; d += 3)
        for (float h = 0; h < 23.9f; h += .1f) {
            float a = year::painted_hour(d, h), b = year::painted_hour(d, h + .1f);
            if (b < a) b += 24;
            if (b - a < .02f || b - a > .4f) { on = false; printf("  day %d %.1f: %.3f %.3f\n", d, h, a, b); break; }
        }
    check(on, "the painted day goes on and never back");
    // ---- the marked days
    const auto week = [](int m, int d) { return almanac::date(at(m, d)).weekday; };
    check(week(1, 1) == 2 && week(2, 14) == 4 && week(3, 9) == 6 && week(3, 30) == 6 && week(5, 1) == 3 && week(5, 5) == 0 && week(5, 17) == 5 && week(6, 30) == 0 &&
              week(8, 25) == 0 && week(9, 6) == 5 && week(9, 16) == 1 && week(10, 26) == 6 && week(11, 5) == 2 && week(11, 8) == 5 && week(11, 9) == 6 && week(12, 24) == 2 && week(12, 31) == 2,
          "weekdays of the year");
    bool order = true;
    int last = -1;
    for (const auto& m : kMarked) { order = order && m.first >= last && m.last >= m.first && m.last < year::kDays && m.name[0] && m.en[0] && m.ko[0]; last = m.first; }
    printf("%d marked days\n", int(sizeof kMarked / sizeof *kMarked));
    check(order, "the marked days are in order");
    const auto e = almanac::eclipse(almanac::julian(at(9, 16), 19.8));
    check(e.off < e.shadow - 1 && almanac::moon_sight(almanac::julian(at(9, 16), 19.8)).el > 0, "16 September: the moon up and wholly in the shadow at ten to eight");
    const auto up = [](int m, int d) { return year::noon_height(at(m, d)) * 57.29578f; };
    check(std::fabs(up(12, 21) - 15.8f) < .8f && std::fabs(up(3, 20) - 39.2f) < 1.f && std::fabs(up(6, 21) - 62.6f) < .8f, "the sun at noon: 16 degrees at Christmas, 39 in March, 63 at midsummer");
    const auto cloud = [](int m, int d) { return year::air(at(m, d), 12.f).cloud; };
    check(cloud(1, 13) > .45f && cloud(6, 2) < .30f && cloud(1, 14) < .10f, "a fair day in January is a pale one, in June it is blue; a clear frost stays clear");
    printf(bad ? "RESULT FAIL %d\n" : "RESULT ALL PASS\n", bad);
    return bad != 0;
}
