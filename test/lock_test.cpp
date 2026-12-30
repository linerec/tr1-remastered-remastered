// The gates of the lock: how they open for the boat, the bet's nineteen seconds, and that no hull is ever crushed.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>

#include "../src/lock_walls.h"

using namespace trmod::lock;

int main() {
    // The four leaves: shut they meet over the middle, open they lie along the walls towards the dock.
    for (int k = 0; k < 4; ++k) {
        const Way shut = way(k, 0), open = way(k, 1);
        const float x = shut.b[0] - kAt[0], z = shut.b[1] - kAt[1];
        assert(fabsf((x * kAcross[0] + z * kAcross[1]) / 434) < .02f);
        const float ox = open.b[0] - kAt[0], oz = open.b[1] - kAt[1];
        const float side = k & 1 ? 1.f : -1.f, along = (ox * kSea[0] + oz * kSea[1]) / 434;
        assert(fabsf((ox * kAcross[0] + oz * kAcross[1]) / 434 - side * kWall) < .02f);
        assert(fabsf(along - ((k < 2 ? kPair : -kPair) - kReach)) < .02f);
        float len = hypotf(shut.b[0] - shut.a[0], shut.b[1] - shut.a[1]) / 434;
        assert(fabsf(len - kReach) < .01f);
    }
    for (float s : {0.f, .4f, 1.f}) {
        stands[0] = stands[1] = s;
        int n = 0;
        outlines(kAt[0], kAt[1], 0, 100, [&](const trmod::cityphys::walls::Outline& o) {
            ++n;
            float cx = 0, cz = 0;
            for (int i = 0; i < 4; ++i) { cx += o.x[i] / 4; cz += o.z[i] / 4; }
            for (int i = 0; i < 4; ++i) assert((cx - o.x[i]) * o.nx[i] + (cz - o.z[i]) * o.nz[i] < 0);     // outward
            float d[3] = {0, -2000, 0}, a[3] = {cx, 1000, cz}, best = 1, normal[3] = {};
            assert(trmod::cityphys::walls::pierce(o, a, d, best, normal) && normal[1] > .9f);                          // one stands on it
        });
        assert(n == 4);
    }
    Gates g;
    const float dt = 1 / 30.f;
    int steps = 0;
    while (g.open[0] < 1 && steps < 900) { g.boat(400, 0, 20, true); g.step(dt); ++steps; }
    printf("open after %.1f s\n", steps * dt);
    assert(fabsf(steps * dt - kOpens) < .1f && g.open[1] >= 1);
    assert(g.bet() && !g.bet());
    float free_ = 0;
    for (steps = 0; g.clock >= 0 && steps < 900; ++steps) {
        g.boat(400, 0, 20, true); g.step(dt);
        if (gap(g.open[0]) > 2.8f) free_ = (steps + 1) * dt;
        assert(g.open[1] >= 1);
    }
    printf("shut after %.1f s, room for the boat until %.1f s\n", steps * dt, free_);
    assert(fabsf(steps * dt - kShuts) < .1f && free_ > 16.8f && free_ < 17.8f && !g.through);
    g.boat(400, 0, 0, false);
    // From the line 402 m before the gates: 24 m/s makes it, 21 does not; and with a boat in their way they wait.
    for (float speed : {24.f, 21.f}) {
        Gates t;
        for (int i = 0; i < 300; ++i) { t.boat(440, 0, speed, true); t.step(dt); }
        assert(t.bet());
        float at = 402 + kPair;
        bool passed = false;
        for (int i = 0; i < 700 && at > kPair - 40; ++i) {
            const float to = at - speed * dt;
            if (at > kPair - 2 && to <= kPair + 2 && gap(t.open[0]) < 2.6f) break;       // she stands before shut gates
            at = to;
            t.boat(at, 0, speed, true); t.step(dt);
            passed |= t.through;
        }
        printf("%.0f m/s: %s\n", speed, passed ? "through" : "too late");
        assert(passed == (speed > 22));
        for (int i = 0; i < 700 && t.clock >= 0; ++i) { t.boat(passed ? at : at + 30, 0, 0, true); t.step(dt); }
        assert(t.clock < 0 && t.missed != passed);             // the keeper has a word for those who are late, and only for them
    }
    Gates h;
    for (int i = 0; i < 300; ++i) { h.boat(100, 0, 0, true); h.step(dt); }
    assert(h.bet());
    for (int i = 0; i < 900; ++i) { h.boat(kPair - 3, 0, 0, true); h.step(dt); assert(gap(h.open[0]) >= 3.0f); }
    assert(h.held && h.through);
    bool closed = false;
    for (int i = 0; i < 300; ++i) {
        const float old = h.open[0];
        h.boat(-40, 0, 0, true); h.step(dt);
        assert(old - h.open[0] < .005f);                      // no jump
        closed |= h.open[0] <= 0 && h.clock < 0;
    }
    assert(closed);
    for (int i = 0; i < 600; ++i) { h.boat(-40, 0, 0, true); h.step(dt); }
    assert(h.open[0] >= 1);                                   // she is in the dock: they let her out again
    for (int i = 0; i < 900; ++i) { h.boat(900, 0, 0, true); h.step(dt); }
    assert(h.open[0] <= 0 && h.open[1] <= 0);
    puts("ALL PASS");
}
