// Skipping the drive between the manor and Kingsmere: once she has driven the A37 whole in both directions, and only as an
// offer in the first seconds of the way. What she has driven, when it is offered, where she comes out and how much time that
// takes. No game in it: test/skip_drive_test.cpp drives it up and down; skip_drive.inl does the rest.
#pragma once
#include <cmath>

namespace trmod { namespace skipdrive {
enum End { Nowhere, Manor, Town };
struct Place { double x, z, yaw; };                         // level blocks, degrees; in the left lane, well clear of the bus's turning place and of the first crossing
constexpr Place kManor{93.38, 111, 179}, kTown{19.08, 494.6, 1};
inline bool at_manor(double x, double z) { return z >= 84 && z <= 114 && std::fabs(x - 91) < 8; }
inline bool at_town(double x, double z) { return z >= 486 && z <= 504 && std::fabs(x - 21) < 9; }

// Which ways she has driven whole: from one end to the other without getting out and without being set down anywhere.
struct Driven {
    End from = Nowhere;
    double x = 0, z = 0;
    bool known = false;
    // The end she has just come to from the other one, else Nowhere.
    End step(bool rides, double nx, double nz) {
        if (!rides || (known && std::hypot(nx - x, nz - z) > 4)) from = Nowhere;
        x = nx; z = nz; known = rides;
        if (!rides) return Nowhere;
        const End here = at_manor(x, z) ? Manor : at_town(x, z) ? Town : Nowhere;
        if (here == Nowhere || here == from) return Nowhere;
        const End was = from;
        from = here;
        return was == Nowhere ? Nowhere : here;
    }
};
// Where the rest of the way would take her, offered for the first six to ten seconds in a car behind either end; vz: blocks a second.
inline End offered(double z, double vz) {
    if (z > 116 && z < 204 && vz > .8) return Town;
    if (z > 374 && z < 462 && vz < -.8) return Manor;
    return Nowhere;
}
// The road winds: 542 blocks of it for 443 on the map. A saloon does ten blocks a second on it, a heavy car nine, a bus six (TRAFFIC,
// measured from the gate to the town's edge); one number for all of them. share: vehicle_speed of trr.ini, 1 as it comes.
constexpr double kPace = 9;
inline double seconds(double z, End to, double share = 1) { return std::fabs((to == Town ? kTown.z : kManor.z) - z) * (542. / 443.) / (kPace * share); }
// rate: ticks of the town's clock in one of ours; it takes ninety for a minute.
inline int minutes(double z, End to, double rate, double share = 1) { return int(std::lround(seconds(z, to, share) * 30 * rate / 90)); }
} }
