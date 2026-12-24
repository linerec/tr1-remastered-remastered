// Offline test for almanac.h against dated facts of 1997. Exit code 0 when all hold.
#include "../src/almanac.h"
#include <cstdio>
using namespace trmod::almanac;
static int bad = 0;
static void expect(bool ok, const char* what, double got) { printf("%s %-64s %.3f\n", ok ? "ok  " : "BAD ", what, got); bad += !ok; }
// The moment within a span when f is least.
template <class F> static double least(double a, double b, F f) {
    double at = a, best = 1e30;
    for (double t = a; t <= b; t += 1. / 1440) { const double v = f(t); if (v < best) { best = v; at = t; } }
    return at;
}
static double ut(int month, int day, double hour) { return 2450449.5 + day_of(month, day) + hour / 24; }
int main() {
    expect(date(0).weekday == 2 && date(88).day == 30 && date(88).month == 3 && date(88).weekday == 6, "1 January a Wednesday, 30 March a Sunday", date(88).weekday);
    expect(date(day_of(12, 31)).day == 31 && date(365).month == 1, "the year has 365 days", 0);
    const auto from_new = [](double t) { return moon_lit(t); };
    const auto from_full = [](double t) { return -moon_lit(t); };
    // Full moons of 1997 (UT): 24 March 04:45, 16 September 18:50; new moon 7 April 11:02.
    expect(std::fabs(least(ut(3, 22, 0), ut(3, 26, 0), from_full) - ut(3, 24, 4.75)) < 3. / 24, "full moon 24 March 04:45", 0);
    expect(std::fabs(least(ut(4, 5, 0), ut(4, 9, 0), from_new) - ut(4, 7, 11.03)) < 3. / 24, "new moon 7 April 11:02", 0);
    // Total eclipse of 16 September: greatest at 18:46.6 UT, total from 18:15 to 19:18. Partial on 24 March, 92 % at 04:39.
    const double t = least(ut(9, 16, 15), ut(9, 16, 22), [](double x) { return eclipse(x).off; });
    expect(std::fabs(t - ut(9, 16, 18.777)) < 6. / 1440, "greatest eclipse 16 September 18:47 (hours)", (t - ut(9, 16, 0)) * 24);
    auto e = eclipse(ut(9, 16, 18.35)); expect(e.off < e.shadow - 1, "total at 18:21", e.off - e.shadow + 1);
    e = eclipse(ut(9, 16, 18.1)); expect(e.off > e.shadow - 1 && e.off < e.shadow + 1, "not yet total at 18:06", e.off - e.shadow + 1);
    e = eclipse(ut(3, 24, 4.65)); expect(std::fabs((e.shadow + 1 - e.off) / 2 - .92) < .04, "24 March: 92 % of the moon's width in shadow", (e.shadow + 1 - e.off) / 2);
    // Moonrise in the Channel that evening, about 18:20 UT, due east.
    double rise = 0; for (double x = ut(9, 16, 17); x < ut(9, 16, 20); x += 1. / 1440) if (moon_sight(x).el > -.0145) { rise = x; break; }
    expect(std::fabs(rise - ut(9, 16, 18.25)) < .25 / 24, "moonrise 16 September (hours UT)", (rise - ut(9, 16, 0)) * 24);
    expect(std::fabs(moon_sight(rise).az / kDeg - 92) < 4, "it rises in the east (degrees)", moon_sight(rise).az / kDeg);
    // The sun: solstice height at noon, sunset at midsummer about 21:20 BST.
    expect(std::fabs(look(sun(ut(6, 21, 12.08)), ut(6, 21, 12.08)).el / kDeg - (90 - kLatitude + 23.44)) < .1, "midsummer noon height", 0);
    // The comet: nearest the earth 22 March at 1.315 AU, nearest the sun 1 April at 0.914 AU.
    const double c = least(ut(3, 1, 0), ut(4, 20, 0), [](double x) { return comet(x).at.dist; });
    expect(std::fabs(c - ut(3, 22, 12)) < 1.5 && std::fabs(comet(c).at.dist - 1.315) < .004, "comet nearest 22 March, 1.315 AU", comet(c).at.dist);
    expect(std::fabs(comet(ut(4, 1, 3)).r - .914) < .001, "nearest the sun 1 April, 0.914 AU", comet(ut(4, 1, 3)).r);
    const Comet k = comet(ut(4, 1, 0));
    printf("     1 April: RA %.2f h  Dec %.1f\n", k.at.ra / kDeg / 15, k.at.dec / kDeg);
    for (int d : {day_of(3, 8), day_of(3, 23), day_of(3, 30), day_of(4, 10), day_of(4, 22)}) {
        const double jd = julian(d, summer(d, 21) ? 21. : 20.);
        const auto s = look(comet(jd).at, jd), u = look(sun(jd), jd);
        printf("     %2d.%d at 20:00 UT: azimuth %.0f height %.0f, magnitude %.1f, sun at %.0f\n", date(d).day, date(d).month, s.az / kDeg, s.el / kDeg, comet_magnitude(jd), u.el / kDeg);
    }
    printf(bad ? "%d wrong\n" : "all well\n", bad);
    return bad != 0;
}
