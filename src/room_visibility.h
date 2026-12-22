#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace trmod {
// A depth-limited portal can enlarge a room's bounds without traversing
// its exits. A later, shorter path may see precisely that same rectangle.
// Consume the deferred traversal once, before entering any of its children.
struct PortalExpansion {
    bool pending = false;
    bool visit(bool active, bool grew, bool capped) {
        const bool need = !active || grew || pending;
        pending = capped && need;
        return !capped && need;
    }
};

// The game's draw list: int16[200], with the room count right behind it. A level may have more rooms than that.
constexpr int DRAW_LIST_MAX = 198;

namespace rooms {
constexpr float kBlock = 1024.f;

// What the camera sees: its place, the view's rows (any common scale), the picture (centre, lens, size in pixels).
struct Eye {
    double at[3]{};
    double row[3][3]{};
    double cx = 0, cy = 0, lens = 1, w = 0, h = 0;
};

// An axis-aligned box in blocks. y is left open: outdoor boxes reach from the sea to the tree tops.
struct Box { float x0, x1, z0, z1, y0 = -24.f, y1 = 8.f; };

inline double away(const Box& b, const Eye& e) {   // blocks from the eye to the box, on the ground plan
    const double x = e.at[0] / kBlock, z = e.at[2] / kBlock;
    const double dx = x < b.x0 ? b.x0 - x : x > b.x1 ? x - b.x1 : 0, dz = z < b.z0 ? b.z0 - z : z > b.z1 ? z - b.z1 : 0;
    return dx > dz ? dx : dz;
}

// False only when all eight corners lie outside one side of the picture (or behind it).
inline bool in_view(const Box& b, const Eye& e) {
    int out[5]{};
    for (int k = 0; k < 8; ++k) {
        const double p[3] = {(k & 1 ? b.x1 : b.x0) * kBlock - e.at[0], (k & 2 ? b.y1 : b.y0) * kBlock - e.at[1],
                             (k & 4 ? b.z1 : b.z0) * kBlock - e.at[2]};
        double v[3];
        for (int i = 0; i < 3; ++i) v[i] = e.row[i][0] * p[0] + e.row[i][1] * p[1] + e.row[i][2] * p[2];
        out[0] += v[2] <= 0;
        out[1] += v[0] * e.lens + e.cx * v[2] < 0;
        out[2] += v[0] * e.lens - (e.w - e.cx) * v[2] > 0;
        out[3] += v[1] * e.lens + e.cy * v[2] < 0;
        out[4] += v[1] * e.lens - (e.h - e.cy) * v[2] > 0;
    }
    for (int n : out)
        if (n == 8) return false;
    return true;
}

// How far each room's solid and leafy geometry really reaches, in its own coordinates (units). A field may carry the
// next thirty blocks of scenery, trees and all. Filled when a level's .TRG is read (rock.cpp); 0 rooms: not known.
struct Extents {
    static constexpr int MAX = 256;
    int16_t lo[MAX][3], hi[MAX][3];
    std::atomic<int> rooms{0};
    void begin() {
        rooms.store(0, std::memory_order_release);
        for (int i = 0; i < MAX; ++i)
            for (int k = 0; k < 3; ++k) { lo[i][k] = 32767; hi[i][k] = -32768; }
    }
    void add(int room, const int16_t* p) {
        if (room < 0 || room >= MAX) return;
        for (int k = 0; k < 3; ++k) {
            if (p[k] < lo[room][k]) lo[room][k] = p[k];
            if (p[k] > hi[room][k]) hi[room][k] = p[k];
        }
    }
    void done(int count) { rooms.store(count > MAX ? MAX : count, std::memory_order_release); }
    // The room's box in blocks, x and z its corner in the world. False: nothing known about it, or nothing in it.
    bool box(int room, int32_t x, int32_t z, Box& b) const {
        if (room < 0 || room >= rooms.load(std::memory_order_acquire) || lo[room][0] > hi[room][0]) return false;
        b = {(x + lo[room][0]) / kBlock, (x + hi[room][0]) / kBlock, (z + lo[room][2]) / kBlock,
             (z + hi[room][2]) / kBlock, lo[room][1] / kBlock, hi[room][1] / kBlock};
        return true;
    }
};
inline Extents& extents() { static Extents e; return e; }

// One stretch of ground has one owner. Where rooms look onto a stretch that is not theirs, the owner is drawn with
// them even when no portal of theirs shows it this frame. Without this the stretch came and went with the portals: a
// second copy, lit and textured differently, showed through in between, and the whole picture flashed while running.
struct Link {
    int16_t owner;
    int16_t users[8];   // -1 ends them
    Box where;          // the stretch
};
}  // namespace rooms
}  // namespace trmod
