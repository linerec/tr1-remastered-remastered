// Solid outlines for Home furniture added outside the native static-mesh list.
// TR world coordinates, Y down. The same outlines are shown by the editor.
#pragma once
#include <atomic>
#include <cmath>

namespace trmod { namespace furniture {

constexpr int kDeskX = 38912, kDeskZ = 48720, kDeskTop = -1705;
constexpr int kHallX = 58366, kHallZ0 = 42440, kHallZ1 = 42960, kHallDepth = 196, kHallTop = 2212;
constexpr int kRadius = 128;
enum Part : unsigned { Desk = 1, Hall = 2, Bench = 4, Coats = 8 };
enum Front { South, West };
struct Box {
    unsigned part;
    int room, x0, x1, z0, z1, top, floor;
    Front front; // the safe side when an old save or a landing puts feet inside
};
constexpr Box kBoxes[] = {
    // Carlton desk including the lip, in cinema_props.py. The adjacent chair is a native static.
    {Desk, 7, kDeskX-352, kDeskX+352, kDeskZ-176, kDeskZ+176, kDeskTop, -1280, South},
    // The moulding on the shared telephone and post table projects 12 units.
    {Hall, 11, kHallX-kHallDepth-12, kHallX, kHallZ0-12, kHallZ1+12, kHallTop, 2560, West},
    // The boot bench and the clothes below the rail, from closet.py. Leave the centre and doorway clear.
    // Close the narrow gaps at the corners (less than the player diameter).
    {Bench, 100, 45*1024, 47*1024, 47*1024, 47*1024+380, -1710, -1280, South},
    {Coats, 100, 47*1024-490, 47*1024, 47*1024, 49*1024, -2605, -1280, West},
};

// Classic rooms still have the clothes and bench. The HD room owns its
// hall table even with the optional props turned off. Other rooms can
// show the same table mesh in the prop pass along with the telephone.
inline unsigned visible(bool home, bool graphics, bool models, bool roomTable) {
    if (!home) return 0;
    return unsigned(Bench | Coats) | (graphics && models ? unsigned(Desk) : 0u)
                                  | (roomTable || (graphics && models) ? unsigned(Hall) : 0u);
}
inline std::atomic<unsigned>& shown() { static std::atomic<unsigned> mask{0}; return mask; }
inline std::atomic<bool>& hallReady() { static std::atomic<bool> ready{false}; return ready; }

struct Point { int x, z; };
inline bool nearBox(const Box& b, int x, int z, int padding) {
    return x >= b.x0-padding && x <= b.x1+padding && z >= b.z0-padding && z <= b.z1+padding;
}

// Circle against a tabletop footprint. Only the inward part of the step is
// lost. Round corners allow a diagonal run to skim past without catching.
inline bool separate(const Box& b, Point& p) {
    if (!nearBox(b,p.x,p.z,kRadius)) return false;
    const int x = p.x < b.x0 ? b.x0 : p.x > b.x1 ? b.x1 : p.x;
    const int z = p.z < b.z0 ? b.z0 : p.z > b.z1 ? b.z1 : p.z;
    const int dx = p.x-x, dz = p.z-z, d2 = dx*dx+dz*dz;
    if (d2 >= kRadius*kRadius) return false;
    if (!d2) {
        if (b.front == West) p.x = b.x0-kRadius;
        else p.z = b.z1+kRadius;
    } else {
        const double scale = kRadius / std::sqrt(double(d2));
        // Round away from the edge so an idle body does not drift one unit per tick.
        p.x = x + int(dx < 0 ? std::floor(dx*scale) : std::ceil(dx*scale));
        p.z = z + int(dz < 0 ? std::floor(dz*scale) : std::ceil(dz*scale));
    }
    return true;
}

// Probe a short stride on the ground. A glancing push must still slide.
// Stop asking for a run only if there is no useful travel left, including
// when two adjacent pieces close a corner. Keep turns and actions available.
inline bool blocked(unsigned mask, int room, int feet, Point p, int dx, int dz) {
    Point trial{p.x+dx,p.z+dz};
    bool hit = false;
    for (const auto& b : kBoxes) {
        if (room != b.room || !(mask & b.part) || feet != b.floor) continue;
        if (!nearBox(b,p.x,p.z,kRadius+4)) continue;
        if (separate(b,trial)) hit = true;
    }
    if (!hit) return false;
    const int x = trial.x-p.x, z = trial.z-p.z;
    return x*x + z*z <= 36;
}

struct Track {
    Point last{};
    int room = -1, y = 0;
    // Only nearby, continuous strides are swept. Do not drag a respawn,
    // teleport, staircase transition or a cut back along a previous path.
    Point move(unsigned mask, int here, int feet, Point goal) {
        Point p = goal;
        const double dx = double(goal.x)-last.x, dz = double(goal.z)-last.z;
        const bool follow = room == here && std::fabs(dx) <= 512 && std::fabs(dz) <= 512;
        unsigned active = 0;
        for (const Box& b : kBoxes) {
            if (b.room != here || !(mask & b.part) || feet <= b.top || feet >= b.floor+760) continue;
            if (nearBox(b,goal.x,goal.z,kRadius+(follow ? 512 : 0))) active |= b.part;
        }
        if (active) {
            const bool sweep = follow && y == feet;
            const int n = sweep ? 1 + int((std::fabs(dx)+std::fabs(dz))/64) : 1;
            Point prev = last;
            if (n > 1) p = last;
            for (int i=1;i<=n;++i) {
                const Point next = i==n ? goal : Point{last.x+int(dx*i/n),last.z+int(dz*i/n)};
                if (n > 1) p = {p.x+(next.x-prev.x),p.z+(next.z-prev.z)};
                prev = next;
                for (const Box& b : kBoxes) if (active & b.part) separate(b,p);
            }
        }
        room = here;
        y = feet;
        last = p;
        return p;
    }
};

}} // namespace trmod::furniture
