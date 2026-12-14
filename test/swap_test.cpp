// Offline test for swap_pick.h: which way the frames go to the screen on computers where the even way is as fast, where
// it misses every second picture, and where both are slow.
#include <cstdio>
#include <functional>

#include "../src/swap_pick.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

struct Run {
    SwapPick p;
    double clock = 0, even_time = 0;   // ms
    int changes = 0, n = 0;
    void go(double seconds, const std::function<double(bool even, int n)>& pc, double period = 1000 / 60.0) {
        for (const double end = clock + seconds * 1000; clock < end; ++n) {
            const double ms = pc(p.even(), n);
            if (p.even()) even_time += ms;
            clock += ms;
            changes += p.frame(ms, period);
        }
    }
};

int main() {
    const double T = 1000 / 60.0;
    {
        Run r;
        r.go(600, [&](bool, int n) { return n % 97 == 0 ? 90.0 : T; });
        check(r.p.state == SwapPick::EVEN && r.changes == 0, "60 frames a second with a hitch now and then: stays even");
    }
    {
        Run r;
        auto pc = [&](bool even, int) { return even ? 2.2 * T : T; };
        r.go(8, pc);
        check(r.p.state == SwapPick::OWN, "half the frames the even way: the game's own way within 8 seconds");
        check(r.p.even_ms > 36 && r.p.own_ms < 17, "both times are known");
        const double before = r.even_time;
        r.go(3600, pc);
        check(r.p.state == SwapPick::OWN, "and it stays so for an hour");
        printf("        %.1f s of that hour went to trying the even way again\n", (r.even_time - before) / 1000);
        check(r.even_time - before < 8000, "the other way is tried seldom and shortly");
    }
    {
        Run r;
        r.go(300, [&](bool even, int) { return even ? 2.2 * T : T; });
        r.go(1200, [&](bool, int) { return T; });
        check(r.p.state == SwapPick::EVEN, "the cause goes away: even again");
    }
    {
        Run r;
        r.go(900, [&](bool, int) { return 40.0; });
        check(r.p.state == SwapPick::EVEN && r.even_time > 0.97 * r.clock, "a slow computer, the same both ways: stays even");
    }
    {
        Run r;
        r.go(900, [&](bool, int) { return T; }, 1000 / 144.0);
        check(r.p.state == SwapPick::EVEN && r.even_time > 0.97 * r.clock, "60 frames a second on a 144 Hz screen: stays even");
    }
    {
        Run r;
        r.go(60, [&](bool even, int n) { return even ? (n % 3 ? T : 2 * T) : T; });
        check(r.p.state == SwapPick::OWN, "every third picture missed: the game's own way");
    }
    {
        Run r;
        r.go(8, [&](bool even, int) { return even ? 2.2 * T : T; });
        r.p.reset();
        check(r.p.even() && r.p.state == SwapPick::EVEN, "a new window or full screen starts over");
        for (int i = 0; i < 500; ++i) r.p.frame(i % 2 ? 900.0 : 0.0, T);
        check(r.p.state == SwapPick::EVEN, "loading and standing still do not count");
    }
    printf("RESULT: %s\n", g_fail ? "FAILED" : "ALL PASS");
    return g_fail != 0;
}
