// Skipping the drive (src/skip_drive.h): the road driven up and down in every way a player may, along the A37 as it was driven in
// the test logs. The first way there and the first way back are never offered; afterwards it is offered once a way, early, and in the
// right direction; whoever turns round, gets out or is set down somewhere has not driven it.
//   cl /EHsc /W4 test\skip_drive_test.cpp
#include <cstdio>
#include <set>
#include <vector>
#include "../src/skip_drive.h"
using namespace trmod::skipdrive;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad <= 20) { printf("FAIL line %d: %s   ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)
struct P { double x, z; };
static const std::vector<P> road = {{75, 46}, {84, 62}, {89.5, 76}, {88.79, 89.07}, {91.52, 109.36}, {89.15, 129.17}, {83.77, 149}, {77.66, 168.24}, {65.78, 184.4}, {50.9, 198.46}, {37.71, 214.35}, {29.38, 233.32}, {28.72, 254.05},
    {37.27, 272.97}, {53.27, 286.15}, {71.85, 294.94}, {89.49, 304.87}, {103.37, 319.25}, {109.85, 338}, {107.25, 357.69}, {96.87, 374.73}, {80.98, 387.05}, {63.05, 396.94}, {46.61, 409.47}, {33.83, 425.71}, {25.38, 444.57}, {21.59, 464.92},
    {21, 489}, {21.1, 497}, {23, 520}, {22, 556}};
static double whole() { double s = 0; for (size_t i = 1; i < road.size(); ++i) s += std::hypot(road[i].x - road[i - 1].x, road[i].z - road[i - 1].z); return s; }
static P at(double s) {
    for (size_t i = 1; i < road.size(); ++i) { const double l = std::hypot(road[i].x - road[i - 1].x, road[i].z - road[i - 1].z); if (s <= l) return {road[i - 1].x + (road[i].x - road[i - 1].x) * s / l, road[i - 1].z + (road[i].z - road[i - 1].z) * s / l}; s -= l; }
    return road.back();
}
struct Player {
    Driven way;
    bool out = false, home = false;
    int offers = 0, wrong = 0, ticks = 0;
    double first = -1;
    // From s to t along the road at blocks a second; on foot: without a car. What is offered on the way.
    End ride(double s, double t, double speed, bool car = true) {
        End got = Nowhere;
        const double step = (t > s ? 1 : -1) * speed / 30;
        double lz = at(s).z;
        int n = 0;
        for (double q = s; t > s ? q < t : q > t; q += step, ++n) {
            const P p = at(q);
            const bool known = way.known;
            const End came = way.step(car, p.x, p.z);
            out = out || came == Town; home = home || came == Manor;
            const End o = car && known && out && home ? offered(p.z, (p.z - lz) * 30) : Nowhere;
            lz = p.z;
            if (o == Nowhere) continue;
            ++offers; ++ticks;
            if (got == Nowhere) first = std::fabs(q - s);
            wrong += o != (t > s ? Town : Manor);
            got = o;
        }
        return got;
    }
};
int main() {
    const double l = whole();
    for (double speed : {2.9, 6., 9., 10., 13.4}) {          // a bicycle, a bus, a heavy car, a saloon, the fastest there is
        Player p;
        OK(p.ride(0, l, speed) == Nowhere && p.out && !p.home, "%.1f: the first way there", speed);
        OK(p.ride(l, 0, speed) == Nowhere && p.home, "%.1f: the first way back, in the evening with the mountain", speed);
        p.ticks = 0;
        OK(p.ride(0, l, speed) == Town && p.first < 120 && !p.wrong, "%.1f: not offered to the town (%.0f)", speed, p.first);
        OK(p.ticks > 30 * 6 && p.ticks < 30 * 40, "%.1f: offered for %.1f s", speed, p.ticks / 30.);
        OK(p.ride(l, 0, speed) == Manor && !p.wrong, "%.1f: not offered home", speed);
    }
    {   // She turns round half way, twice: neither way is driven.
        Player p;
        p.ride(0, l * .6, 5); p.ride(l * .6, 0, 5);
        OK(!p.out && !p.home, "half the way and back");
        p.ride(0, l * .97, 5);
        OK(p.out, "to the town at last");
    }
    {   // She gets out on the way and walks a little; she gets in again: the rest is not the whole.
        Player p;
        p.ride(0, l * .5, 5); p.ride(l * .5, l * .52, 1.4, false); p.ride(l * .52, l, 5);
        OK(!p.out, "with a walk between");
    }
    {   // Set down at the other end (the menu's road checks, a night at the station): not driven either.
        Player p;
        p.ride(0, 60, 5);
        OK(p.way.from == Manor, "she has begun at the manor");
        const End a = p.way.step(true, kTown.x, kTown.z), b = p.way.step(true, kTown.x, kTown.z + .1);
        OK(a == Nowhere && b == Nowhere, "set down there");
    }
    // Where she comes out: in the left lane, clear of the bus's turning place (x 83..89, z 81..99) and past the point of the offer, so that nothing is offered at once.
    OK(!(kManor.x < 90 && kManor.z < 100) && offered(kManor.z, -3) == Nowhere && offered(kTown.z, 3) == Nowhere, "the places");
    OK(at_manor(kManor.x, kManor.z) && at_town(kTown.x, kTown.z), "the places are the ends of the way");
    // The time, as TRAFFIC measured it from the gate to the town's edge, 507 blocks of road: a saloon 48 to 51 s, a heavy car 53 to 56.
    const double said = seconds(80, Town);
    OK(said > 48 && said < 60, "48 to 56 s driven, %.0f said", said);
    OK(seconds(80, Town, .58) > 84 && seconds(80, Town, .58) < 104, "at the old speed %.0f s", seconds(80, Town, .58));
    OK(minutes(130, Town, 1) > 12 && minutes(130, Town, 1) < 22 && minutes(130, Town, 3) > 2.8 * minutes(130, Town, 1) && minutes(130, Town, .05) < 3, "%d minutes", minutes(130, Town, 1));
    printf("the road is %.0f blocks; a skipped way takes %d minutes of the town\n", l, minutes(130, Town, 1));
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
