// Offline test for stages.h: the sum of a walk from one stage into the next. The places are read off the game's files
// (docs/STAGES.md): the end trigger of a stage must lie at the start of the next.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../src/stages.h"

using namespace trmod;
using stages::Join;
using stages::Way;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

int main() {
    // a point in the end trigger's sector of the earlier stage -> its sector and floor in the later one
    struct End { int from, x, y, z, to_x, to_y, to_z; };
    static const End ends[] = {
        {1, 42, 28, 81, 76, -4, 12}, {2, 9, -4, 28, 26, -1, 75}, {3, 42, 26, 73, 47, 26, 62},
        {0, 149, -66, 19, 72, 12, 2}, {5, 27, 91, 37, 77, 0, 34}, {6, 34, -2, 85, 49, -2, 22}, {10, 39, 0, 48, 43, 0, 37},
        {11, 23, 1, 20, 9, -2, 48}, {7, 15, 6, 19, 45, -33, 74}, {8, 38, 4, 21, 56, 4, 2},
    };
    check(sizeof ends / sizeof ends[0] == static_cast<size_t>(stages::k_join_count), "every join has its end here");
    for (const End& e : ends) {
        const Join* j = stages::join_from(e.from);
        check(j && stages::join_to(j->to) == j, "the join is found from both sides");
        if (!j) continue;
        check(stages::at_end(*j, e.x * 1024 + 5, e.z * 1024 + 5) && !stages::at_end(*j, (e.x + 3) * 1024, e.z * 1024), "at its end");
        const Way on = Way::on(*j), back = Way::back(*j);
        int32_t p[3] = {e.x * 1024 + 300, e.y * 256, e.z * 1024 + 700};
        const int32_t was[3] = {p[0], p[1], p[2]};
        on.point(p);
        check((p[0] >> 10) == e.to_x && p[1] == e.to_y * 256 && (p[2] >> 10) == e.to_z, "the end lies at the next stage's start");
        back.point(p);
        check(!memcmp(p, was, 12), "and back to the same unit");
        // a step ahead stays a step ahead: heading and direction turn together
        for (int yaw = 0; yaw < 4; ++yaw) {
            static const int sx[4] = {0, 1, 0, -1}, sz[4] = {1, 0, -1, 0};
            int32_t a[3] = {was[0], was[1], was[2]}, b[3] = {was[0] + 100 * sx[yaw], was[1], was[2] + 100 * sz[yaw]};
            on.point(a);
            on.point(b);
            const int to = static_cast<uint16_t>(on.heading(static_cast<int16_t>(yaw * 0x4000))) >> 14;
            int32_t d[3] = {100 * sx[yaw], 0, 100 * sz[yaw]};
            on.direction(d);
            check(b[0] - a[0] == 100 * sx[to] && b[2] - a[2] == 100 * sz[to] && d[0] == 100 * sx[to] && d[2] == 100 * sz[to],
                  "a step ahead is a step ahead");
            check(back.heading(on.heading(static_cast<int16_t>(yaw * 0x4000))) == static_cast<int16_t>(yaw * 0x4000), "the heading back");
        }
    }
    // ways undone and joined
    for (const Join& j : stages::k_joins) {
        const Way on = Way::on(j), back = Way::back(j), inv = stages::inverse(on), none = stages::then(on, back);
        check(inv.k == back.k && inv.x == back.x && inv.y == back.y && inv.z == back.z, "the way undone is the way back");
        check(!none.k && !none.x && !none.y && !none.z, "there and back is nowhere");
        // the strips where she changes over: apart, so that she is not sent to and fro
        const stages::Rect &a = j.on, &b = j.back;
        check(a.x0 <= a.x1 && a.z0 <= a.z1 && b.x0 <= b.x1 && b.z0 <= b.z1, "strips the right way round");
        check(a.x1 < b.x0 || b.x1 < a.x0 || a.z1 < b.z0 || b.z1 < a.z0, "the two strips do not meet");
    }
    // along a chain: Home, Caves, City of Vilcabamba, Lost Valley, Tomb of Qualopec
    {
        Way w;
        for (int l = 0; l < 4; ++l) w = stages::then(w, Way::on(*stages::join_from(l)));
        int32_t p[3] = {149 * 1024 + 7, -66 * 256, 20 * 1024 + 9}, q[3] = {p[0], p[1], p[2]};
        w.point(p);
        for (int l = 0; l < 4; ++l) Way::on(*stages::join_from(l)).point(q);
        check(!memcmp(p, q, 12), "four ways in one are the four one after the other");
        stages::inverse(w).point(p);
        check(p[0] == 149 * 1024 + 7 && p[1] == -66 * 256 && p[2] == 20 * 1024 + 9, "and undone in one");
    }
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
