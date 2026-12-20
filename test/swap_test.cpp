// Offline test for swap_pick.h: which way the frames go to the screen on computers where the even way is as fast, where
// it misses every second picture, and where both are slow.
#include <cstdio>
#include <functional>

#include "../src/swap_pick.h"
#include "../src/room_visibility.h"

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
    {
        PortalExpansion portal;
        check(!portal.visit(false,false,true) && portal.visit(true,false,false) &&
              !portal.visit(true,false,false), "shorter route expands a capped room exactly once");
        check(!portal.visit(true,false,true) && !portal.visit(true,false,false),
              "an unchanged cycle at the limit stays closed");
        check(!portal.visit(true,true,true) && !portal.visit(true,false,true) &&
              portal.visit(true,false,false), "retain growth across multiple capped routes");
        check(portal.visit(false,false,false) && !portal.visit(true,false,false),
              "normal room activation and cycle termination");
        HomePresent h;
        auto arm = [&]() { for (int i=0; i<4; ++i) h.hold(true,true,200,true); };
        check(!h.hold(true,false,0,false), "load does not retain a previous level");
        arm();
        check(h.hold(true,false,0,false), "one lost world keeps the last complete frame");
        check(!h.hold(true,false,0,false), "never block consecutive presents");
        arm();
        check(!h.hold(true,true,3,false), "legitimate camera cut into a small room");
        arm();
        check(h.hold(true,true,3,true), "abrupt loss of room draws in the same view");
        arm();
        check(!h.hold(false,false,0,false) && !h.hold(true,false,0,false), "menu and resume disarm");
        arm();
        check(!h.hold(true,true,31,true), "ordinary visibility changes present immediately");
    }
    const double T = 1000 / 60.0;
    {
        Run r;
        for (int i = 0; i < 60; ++i) {
            r.p.composition(i % 3 == 0 ? 3. : 170., T);
            r.p.frame(264., T);
        }
        check(r.p.even(), "two isolated compositor delays do not change presentation");
        r.p.reset();
        for (int i = 0; i < 3; ++i) {
            r.p.composition(175., T);
            r.p.frame(264., T);
        }
        check(r.p.state == SwapPick::OWN, "repeated compositor stalls bypass the level loading filter");
        r.go(110, [&](bool, int) { return T; });
        check(!r.p.even(), "no immediate retry during a stalled desktop");
        r.go(20, [&](bool, int) { return T; });
        check(r.p.state == SwapPick::EVEN, "composition recovers after the display wakes up");
    }
    {
        Run r;
        for (int i = 0; i < 3; ++i) r.p.composition(205., T);
        for (int i = 0; i < 13000 && !r.p.even(); ++i) r.p.frame(T, T);
        check(r.p.state == SwapPick::TRY_EVEN, "a delayed probe runs on the affected screen");
        check(r.p.composition(207., T) && !r.p.even(), "a blocked probe returns to driver pacing immediately");
        r.go(130, [&](bool, int) { return T; });
        check(!r.p.even(), "the next probe waits twice as long");
        r.go(120, [&](bool, int) { return T; });
        check(r.p.state == SwapPick::EVEN, "a later healthy probe restores composition");
    }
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
    {
        trmod::DriverWait wait;
        for (int i = 0; i < 500; ++i) wait.sample(i % 10 ? 16. : 150., T);
        check(!wait.timed(), "isolated slow presents do not change sync");
        for (int i = 0; i < 16; ++i) wait.sample(i % 4 ? 0. : 140., T);
        check(wait.timed(), "periodic driver stalls enable clock pacing");
        wait.elapsed(29999.);
        check(wait.timed(), "clock pacing does not oscillate");
        for (int i = 0; i < 300; ++i) wait.elapsed(T, true);
        wait.elapsed(499.);
        check(wait.timed(), "no sync probe during motion or the first half second at rest");
        wait.elapsed(2.);
        check(!wait.timed(), "driver sync is tried again");
        check(wait.sample(200., T), "a failed recovery probe needs only one missed frame");
        wait.elapsed(30001.);
        check(wait.timed(), "retry interval backs off if the display is still asleep");
        wait = {};
        for (int i = 0; i < 40; ++i) wait.sample(90., 33.33);
        check(!wait.timed(), "slower displays have a proportionate threshold");
    }
    printf("RESULT: %s\n", g_fail ? "FAILED" : "ALL PASS");
    return g_fail != 0;
}
