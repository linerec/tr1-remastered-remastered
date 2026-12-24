// Round every kind of vehicle, from every place within a metre of it and at both doors: is she offered it wherever the press
// works, does she get to a door, and does her way ever lead through it (src/boarding.h)?
//   cl /EHsc /W4 test\boarding_test.cpp
#include <cstdio>
#include "../src/boarding.h"
using namespace trmod::boarding;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad <= 20) { printf("FAIL line %d: %s   ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

struct Kind { const char* name; Body b; float entry_v; };
// Widths and lengths as they are in the town and at the manor, from the bubble car to the coach; the door ahead of the middle or behind it.
static const Kind kinds[] = {{"small", {330, 760, 700}, 45}, {"saloon", {400, 980, 960}, 45}, {"estate", {410, 1010, 1060}, 60}, {"sports", {395, 900, 880}, -40}, {"taxi", {405, 990, 970}, 120},
    {"van", {440, 1080, 1120}, 420}, {"lorry", {540, 1700, 1900}, 1150}, {"bus", {560, 2150, 2350}, 1500}, {"coach", {565, 2600, 2500}, 1900}, {"tractor", {430, 700, 640}, -150}};

// How deep a straight line gets into the body, less a hand's breadth: her shoulder may brush it.
static float into(const Body& b, float u0, float v0, float u1, float v1) {
    float deep = 0;
    const int n = 1 + int(std::hypot(u1 - u0, v1 - v0) / 10);
    for (int i = 0; i <= n; ++i) {
        const float u = u0 + (u1 - u0) * i / n, v = v0 + (v1 - v0) * i / n;
        deep = (std::max)(deep, (std::min)((std::min)(b.half - std::fabs(u), b.front - v), b.rear + v));
    }
    return deep;
}
int main() {
    int places = 0;
    float worst = 0, longest = 0;
    for (const Kind& k : kinds) {
        const Body& b = k.b;
        const float edge = 2 * (b.half + b.front + b.rear) * 1.2f + 4 * kReach;
        for (float away : {5.f, 60.f, 150.f, 300.f, 429.f}) {
            // Once round it at that distance: along its sides and round its corners.
            for (float t = 0; t < 360; t += .5f) {
                const float a = t * .0174533f, du = std::sin(a), dv = std::cos(a);
                float lo = 0, hi = 9000;
                for (int i = 0; i < 40; ++i) { const float m = (lo + hi) / 2; (gap(b, du * m, dv * m) < away ? lo : hi) = m; }
                const float u = du * hi, v = dv * hi;
                ++places;
                OK(in_reach(b, u, v, 0), "%s at %.0f %.0f, %.0f away", k.name, u, v, away);
                OK(!in_reach(b, u, v, 19), "%s rolls", k.name);
                const int own = side_of(b, u);
                for (int side : {own, -own}) {                  // her own door, or the other when a wall stands before it
                    const float eu = side * (b.half + 125), ev = k.entry_v;
                    const Way w = way_round(b, u, v, side, eu, ev);
                    float pu = u, pv = v, sum = 0, deep = 0;
                    for (int c = 0; c <= w.corners; ++c) {
                        const float nu = c < w.corners ? w.corner[c][0] : eu, nv = c < w.corners ? w.corner[c][1] : ev;
                        deep = (std::max)(deep, into(b, pu, pv, nu, nv));
                        sum += std::hypot(nu - pu, nv - pv);
                        pu = nu; pv = nv;
                    }
                    worst = (std::max)(worst, deep);
                    longest = (std::max)(longest, sum / edge);
                    OK(deep < 30, "%s: from %.0f %.0f to the %s door she walks %.0f through it", k.name, u, v, side < 0 ? "left" : "right", deep);
                    OK(std::fabs(sum - w.length) < 1 && w.corners <= 2, "%s length", k.name);
                    OK(sum < edge * .75f, "%s: a way of %.0f round a car of %.0f", k.name, sum, edge);
                }
                if (std::fabs(u) > b.half) OK(way_round(b, u, v, own, own * (b.half + 125), k.entry_v).corners == 0, "%s: beside its own door she needs no corner (%.0f %.0f)", k.name, u, v);
            }
        }
        for (float t = 0; t < 360; t += 5) { const float a = t * .0174533f; OK(!in_reach(b, std::sin(a) * 9000, std::cos(a) * 9000, 0), "%s from afar", k.name); }
    }
    printf("%d places round %d kinds, both doors: at the most %.0f units into the body, the longest way %.2f of once round\n", places, int(sizeof kinds / sizeof *kinds), worst, longest);
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
