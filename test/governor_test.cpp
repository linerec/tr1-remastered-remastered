// Offline test for governor.h: a card that has time enough, one that has not, one at the edge, one that clocks itself down.
#include "../src/governor.h"
#include <cstdio>
#include <functional>
using trmod::Governor;
static int bad = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
struct Run { int changes = 0, late = 0, step = 0; };
static Run run(Governor& g, int frames, double period, const std::function<double(int, int)>& cost) {
    Run r;
    for (int i = 0; i < frames; ++i) { const double ms = cost(i, g.step); r.late += ms > period; r.changes += g.frame(ms, period); }
    r.step = g.step;
    return r;
}
int main() {
    const double T = 1000. / 60.;
    const double k[] = {1, .85, .74, .66, .6};
    { Governor g; const Run r = run(g, 20000, T, [](int i, int) { return 9. + (i % 7) * .3; }); check(!r.changes && !r.step, "time enough: nothing gives way"); }
    { Governor g; const Run r = run(g, 6000, T, [&](int i, int s) { return i % 200 == 0 ? 60. : 10. * k[s]; }); check(!r.changes, "a hitch now and then changes nothing"); }
    { Governor g; const Run r = run(g, 600, T, [&](int, int s) { return 20. * k[s]; }); check(r.step == 2 && r.late < 140, "20 ms: two steps, within two seconds"); }
    { Governor g; const Run r = run(g, 36000, T, [&](int, int s) { return 18. * k[s]; });
      printf("     18 ms for ten minutes: %d changes, %d late\n", r.changes, r.late); check(r.changes <= 16 && r.late < 36000 / 50, "at the edge: no swinging to and fro"); }
    { Governor g; run(g, 1200, T, [&](int, int s) { return 24. * k[s]; }); const int deep = g.step; const Run r = run(g, 6000, T, [&](int, int s) { return 9. * k[s]; });
      check(deep >= 3 && r.step == 0, "the square is behind her: everything is back"); }
    { Governor g; run(g, 1200, T, [&](int, int s) { return 40. * k[s]; }); check(g.step == Governor::kSteps, "far too slow: all it has, and no further"); }
    { Governor g; run(g, 900, T, [&](int, int s) { return 20. * k[s]; });       // then little to do, but the card clocks down until it takes 14.5 ms whatever it is asked
      const Run r = run(g, 12000, T, [](int, int) { return 14.5; }); check(r.step == 0, "a card that saves power: tried again after a while"); }
    { Governor g; int changes = 0; for (int i = 0; i < 3000; ++i) changes += g.frame(20. + i % 5, T, 70. + i % 40);
      check(!changes && !g.step, "the processor is the brake, the card sleeps and looks slow: hands off"); }
    { Governor g; for (int i = 0; i < 1200; ++i) g.frame(24. * k[g.step], T, 33.3); const int deep = g.step; for (int i = 0; i < 1500; ++i) g.frame(18., T, 90.);
      check(deep >= 3 && !g.step, "what was given up for the card comes back when the processor is the brake"); }
    { Governor g; for (int i = 0; i < 300; ++i) g.frame(17.2 * k[g.step], T, 33.3); check(g.step == 1, "just too slow with V-sync, half of the time waiting: a step"); }
    { Governor g; const Run r = run(g, 1200, 1000. / 120., [&](int, int s) { return 10. * k[s]; }); check(r.step == 2, "a monitor of 120 pictures asks for more"); }
    { Governor g; bool any = false; for (double v : {-1., 0., 9999.}) any |= g.frame(v, T); for (int i = 0; i < 300; ++i) any |= g.frame(10, 0); check(!any && !g.step, "no times, no period: hands off"); }
    printf(bad ? "%d FAILED\n" : "governor: all right\n", bad);
    return bad;
}
