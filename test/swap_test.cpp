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
        rooms::Eye e;   // at block 10,10, looking along +z, 90 degrees across
        e.at[0] = e.at[2] = 10240;
        for (int i = 0; i < 3; ++i) e.row[i][i] = 1;
        e.cx = 640; e.cy = 360; e.lens = 640; e.w = 1280; e.h = 720;
        check(rooms::in_view({9, 11, 20, 22}, e) && !rooms::in_view({9, 11, 0, 8}, e), "a stretch ahead, one behind");
        check(!rooms::in_view({40, 45, 12, 20}, e) && !rooms::in_view({-25, -20, 12, 20}, e), "one off to either side");
        check(rooms::in_view({0, 30, 0, 30}, e) && rooms::in_view({-90, 90, 30, 34}, e), "around the eye, across the picture");
        check(rooms::in_view({18, 40, 5, 20}, e), "reaching in from the side and from behind");
        rooms::Extents x;
        rooms::Box b{};
        const int16_t near_[] = {-1024, -2048, 0}, far_[] = {2048, 512, 30000};
        x.begin(); x.add(1, near_); x.add(1, far_); x.add(300, far_);
        check(!x.box(1, 0, 0, b), "extents say nothing while they are being read");
        x.done(3);
        check(x.box(1, 10240, 20480, b) && b.x0 == 9 && b.x1 == 12 && b.z0 == 20 && b.z1 > 49 && b.y0 == -2 && b.y1 == .5f,
              "a room reaches as far as its trees do");
        check(!x.box(2, 0, 0, b) && !x.box(3, 0, 0, b) && !x.box(-1, 0, 0, b), "no box for an empty room, or for none");
        check(rooms::away({0, 30, 0, 30}, e) == 0 && rooms::away({20, 30, 14, 15}, e) == 10, "how far on the ground plan");
    }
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
