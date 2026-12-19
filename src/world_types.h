// Shared 64-bit world coordinates, 16x16-block cell keys, stable IDs, generation handles,
// checked floating-origin rebasing, and deterministic 64-bit hashing (docs/ENGINE_SCALE.md Section 2.1).
//
// Pure header with zero Win32/game dependencies so both runtime modules and offline tests share it.
#pragma once
#include <climits>
#include <cstddef>
#include <cstdint>

namespace trmod {
namespace scale {

// Coordinate and window constants (1 block = 1024 TR units, +X east, +Z north, +Y downward).
constexpr int32_t BLOCK_UNITS       = 1024;
constexpr int32_t CELL_BLOCKS       = 16;
constexpr int32_t CELL_UNITS        = BLOCK_UNITS * CELL_BLOCKS;       // 16384
constexpr int32_t ROOM_BIN_BLOCKS   = 4;
constexpr int32_t ROOM_BIN_UNITS    = BLOCK_UNITS * ROOM_BIN_BLOCKS;   // 4096
constexpr int32_t WINDOW_CELLS      = 6;                               // 6x6 cells = 96x96 blocks
constexpr int32_t WINDOW_MIN_BLOCK  = 6;                               // [6, 102) blocks local
constexpr int32_t WINDOW_MAX_BLOCK  = 102;
constexpr int32_t WINDOW_MIN_UNITS  = WINDOW_MIN_BLOCK * BLOCK_UNITS;  // 6144
constexpr int32_t WINDOW_MAX_UNITS  = WINDOW_MAX_BLOCK * BLOCK_UNITS;  // 104448
constexpr int32_t WINDOW_CENTER_U   = 54 * BLOCK_UNITS;                // 55296
constexpr int32_t LEGACY_MAX_BLOCK  = 108;                             // 27x27 bins of 4 blocks
constexpr int32_t HEIGHT_BAND_UNITS = 16384;                           // 64 clicks vertical rebase step
constexpr int32_t CLICK_UNITS       = 256;
constexpr int32_t LOCAL_Y_MIN       = -126 * CLICK_UNITS;              // -32256 (-127 is NO_HEIGHT)
constexpr int32_t LOCAL_Y_MAX       =  126 * CLICK_UNITS;              // +32256
// World coordinate contract limit: +/- 2^44 TR units (~1.72e10 blocks, cells in [-2^30, +2^30]).
// Matches laras_home/scale_check.py WORLD_MAX_ABS_UNITS identically so cell indices never overflow
// int32_t and origin_for_world() / origin_rebase() arithmetic cannot overflow int64_t.
constexpr int64_t WORLD_MAX_ABS_UNITS = (1ll << 44);
constexpr int32_t WORLD_MAX_CELL      = static_cast<int32_t>(WORLD_MAX_ABS_UNITS / CELL_UNITS);  // 1 << 30

constexpr uint16_t INVALID_SLOT     = 0xFFFF;
constexpr uint64_t INVALID_ID       = 0;

// Immutable build-assigned 64-bit identities (never raw pointers or TR1 room/item indices).
using EntityId   = uint64_t;
using RoomId     = uint64_t;
using CellId     = uint64_t;
using MaterialId = uint64_t;

// Mathematical floor division (rounds toward -infinity, never C truncation toward zero).
// Returns 0 if b <= 0.
constexpr int64_t floor_div(int64_t a, int64_t b) {
    if (b <= 0) return 0;
    const int64_t q = a / b;
    const int64_t r = a % b;
    return (r < 0) ? (q - 1) : q;
}

// Mathematical floor modulo in [0, b) for b > 0.
constexpr int64_t floor_mod(int64_t a, int64_t b) {
    if (b <= 0) return 0;
    const int64_t r = a % b;
    return (r < 0) ? (r + b) : r;
}

// Signed 64-bit overflow-checked addition / subtraction.
constexpr bool checked_add_i64(int64_t a, int64_t b, int64_t* out) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return false;
    if (out) *out = a + b;
    return true;
}

constexpr bool checked_sub_i64(int64_t a, int64_t b, int64_t* out) {
    if ((b > 0 && a < INT64_MIN + b) || (b < 0 && a > INT64_MAX + b)) return false;
    if (out) *out = a - b;
    return true;
}

// Signed 64-bit global TR-unit position.
struct WorldPos {
    int64_t x = 0;
    int64_t y = 0;
    int64_t z = 0;

    constexpr bool operator==(const WorldPos& o) const { return x == o.x && y == o.y && z == o.z; }
    constexpr bool operator!=(const WorldPos& o) const { return !(*this == o); }
};

// 16x16-block spatial cell key plus vertical layer/height band.
struct CellKey {
    int32_t cx = 0;
    int32_t cz = 0;
    int16_t layer = 0;

    constexpr bool operator==(const CellKey& o) const {
        return cx == o.cx && cz == o.cz && layer == o.layer;
    }
    constexpr bool operator!=(const CellKey& o) const { return !(*this == o); }
    constexpr bool operator<(const CellKey& o) const {
        if (layer != o.layer) return layer < o.layer;
        if (cx != o.cx) return cx < o.cx;
        return cz < o.cz;
    }
};

// True when every axis of `p` lies inside the shared [-WORLD_MAX_ABS_UNITS, +WORLD_MAX_ABS_UNITS] contract.
constexpr bool in_world_bounds(WorldPos p) {
    return p.x >= -WORLD_MAX_ABS_UNITS && p.x <= WORLD_MAX_ABS_UNITS &&
           p.y >= -WORLD_MAX_ABS_UNITS && p.y <= WORLD_MAX_ABS_UNITS &&
           p.z >= -WORLD_MAX_ABS_UNITS && p.z <= WORLD_MAX_ABS_UNITS;
}

// Checked cell lookup: rejects X/Z outside [-WORLD_MAX_ABS_UNITS, +WORLD_MAX_ABS_UNITS] (matching
// Python scale_check.py) so distinct far coordinates never silently alias onto INT32_MAX/INT32_MIN.
// Leaves `out` untouched on failure.
inline bool try_cell_of(WorldPos p, CellKey* out, int16_t layer = 0) {
    if (p.x < -WORLD_MAX_ABS_UNITS || p.x > WORLD_MAX_ABS_UNITS ||
        p.z < -WORLD_MAX_ABS_UNITS || p.z > WORLD_MAX_ABS_UNITS) {
        return false;
    }
    const int64_t cx = floor_div(p.x, CELL_UNITS);
    const int64_t cz = floor_div(p.z, CELL_UNITS);
    if (out) *out = CellKey{static_cast<int32_t>(cx), static_cast<int32_t>(cz), layer};
    return true;
}

// Cell covering global position `p` via mathematical floor division by 16384.
// Half-open cell bounds: [cx * 16384, (cx + 1) * 16384) x [cz * 16384, (cz + 1) * 16384).
// For untrusted or unbounded coordinates prefer try_cell_of(); this helper clamps to [-WORLD_MAX_CELL, +WORLD_MAX_CELL].
inline CellKey cell_of(WorldPos p, int16_t layer = 0) {
    int64_t cx = floor_div(p.x, CELL_UNITS);
    int64_t cz = floor_div(p.z, CELL_UNITS);
    if (cx < -WORLD_MAX_CELL) cx = -WORLD_MAX_CELL;
    if (cx >  WORLD_MAX_CELL) cx =  WORLD_MAX_CELL;
    if (cz < -WORLD_MAX_CELL) cz = -WORLD_MAX_CELL;
    if (cz >  WORLD_MAX_CELL) cz =  WORLD_MAX_CELL;
    return CellKey{static_cast<int32_t>(cx), static_cast<int32_t>(cz), layer};
}

// World-space origin corner of a cell.
constexpr WorldPos cell_origin(CellKey k) {
    return WorldPos{
        static_cast<int64_t>(k.cx) * CELL_UNITS,
        static_cast<int64_t>(k.layer) * HEIGHT_BAND_UNITS,
        static_cast<int64_t>(k.cz) * CELL_UNITS,
    };
}

// Generation- and epoch-checked runtime handle into a pooled native slot.
// Note: qualify as trmod::scale::LocalHandle (or use the Win32-safe alias SlotHandle) when
// <windows.h> is included, because Win32 declares ::LocalHandle(LPCVOID).
struct LocalHandle {
    uint16_t slot = INVALID_SLOT;
    uint16_t gen = 0;
    uint32_t epoch = 0;

    constexpr bool valid() const { return slot != INVALID_SLOT; }
    constexpr bool matches(uint16_t s, uint16_t g, uint32_t ep) const {
        return valid() && slot == s && gen == g && epoch == ep;
    }
    constexpr bool operator==(const LocalHandle& o) const {
        return slot == o.slot && gen == o.gen && epoch == o.epoch;
    }
    constexpr bool operator!=(const LocalHandle& o) const { return !(*this == o); }
};

// Non-colliding alias for translation units that include <windows.h> with `using namespace trmod::scale;`.
using SlotHandle = LocalHandle;

// Checked global-to-local conversion: computes (world - origin) in int64_t and rejects overflow
// outside int32_t. Leaves output pointers untouched on failure.
inline bool to_local(WorldPos world, WorldPos origin, int32_t* lx, int32_t* ly, int32_t* lz) {
    int64_t dx = 0, dy = 0, dz = 0;
    if (!checked_sub_i64(world.x, origin.x, &dx) ||
        !checked_sub_i64(world.y, origin.y, &dy) ||
        !checked_sub_i64(world.z, origin.z, &dz)) {
        return false;
    }
    if (dx < INT32_MIN || dx > INT32_MAX ||
        dy < INT32_MIN || dy > INT32_MAX ||
        dz < INT32_MIN || dz > INT32_MAX) {
        return false;
    }
    if (lx) *lx = static_cast<int32_t>(dx);
    if (ly) *ly = static_cast<int32_t>(dy);
    if (lz) *lz = static_cast<int32_t>(dz);
    return true;
}

// Checked local-to-global inverse conversion: rejects int64_t addition overflow and leaves `out` untouched.
inline bool try_from_local(int32_t lx, int32_t ly, int32_t lz, WorldPos origin, WorldPos* out) {
    int64_t wx = 0, wy = 0, wz = 0;
    if (!checked_add_i64(origin.x, static_cast<int64_t>(lx), &wx) ||
        !checked_add_i64(origin.y, static_cast<int64_t>(ly), &wy) ||
        !checked_add_i64(origin.z, static_cast<int64_t>(lz), &wz)) {
        return false;
    }
    if (out) *out = WorldPos{wx, wy, wz};
    return true;
}

// Local-to-global inverse conversion (overflow-safe: saturates instead of signed int64_t UB;
// use try_from_local() when overflow detection is required).
inline WorldPos from_local(int32_t lx, int32_t ly, int32_t lz, WorldPos origin) {
    auto sat_add = [](int64_t a, int64_t b) -> int64_t {
        int64_t r = 0;
        if (checked_add_i64(a, b, &r)) return r;
        return (b > 0) ? INT64_MAX : INT64_MIN;
    };
    return WorldPos{
        sat_add(origin.x, static_cast<int64_t>(lx)),
        sat_add(origin.y, static_cast<int64_t>(ly)),
        sat_add(origin.z, static_cast<int64_t>(lz)),
    };
}

// True if local X/Z lie inside the [6, 102)-block floating-origin window.
constexpr bool in_local_window(int32_t lx, int32_t lz) {
    return lx >= WINDOW_MIN_UNITS && lx < WINDOW_MAX_UNITS &&
           lz >= WINDOW_MIN_UNITS && lz < WINDOW_MAX_UNITS;
}

// Checked initial floating-origin anchor placing `world` in the inner 2x2-cell core ([38, 70) blocks local)
// of the 6x6-cell ([6, 102) blocks local) native window. Rejects coordinates outside WORLD_MAX_ABS_UNITS.
inline bool try_origin_for_world(WorldPos world, WorldPos* out, int16_t layer = 0) {
    if (world.x < -WORLD_MAX_ABS_UNITS || world.x > WORLD_MAX_ABS_UNITS ||
        world.z < -WORLD_MAX_ABS_UNITS || world.z > WORLD_MAX_ABS_UNITS) {
        return false;
    }
    const int64_t cx = floor_div(world.x, CELL_UNITS);
    const int64_t cz = floor_div(world.z, CELL_UNITS);
    if (out) {
        *out = WorldPos{
            (cx - 2) * CELL_UNITS - WINDOW_MIN_UNITS,
            static_cast<int64_t>(layer) * HEIGHT_BAND_UNITS,
            (cz - 2) * CELL_UNITS - WINDOW_MIN_UNITS,
        };
    }
    return true;
}

// Initial floating-origin anchor placing `world` in the inner 2x2-cell core ([38, 70) blocks local).
// Overflow-safe even for extreme int64_t inputs; prefer try_origin_for_world() for untrusted inputs.
inline WorldPos origin_for_world(WorldPos world, int16_t layer = 0) {
    auto axis_origin = [](int64_t u) -> int64_t {
        constexpr int64_t kSafeCellBound = (INT64_MAX - WINDOW_MIN_UNITS) / CELL_UNITS - 2;
        int64_t c = floor_div(u, CELL_UNITS);
        if (c < -kSafeCellBound) c = -kSafeCellBound;
        if (c >  kSafeCellBound) c =  kSafeCellBound;
        return (c - 2) * CELL_UNITS - WINDOW_MIN_UNITS;
    };
    return WorldPos{
        axis_origin(world.x),
        static_cast<int64_t>(layer) * HEIGHT_BAND_UNITS,
        axis_origin(world.z),
    };
}

// Checked floating-origin rebase: when `focus_world` leaves the inner 2x2-cell core
// ([38, 70) blocks local), shifts `origin` in exact 16-block (CELL_UNITS) steps on X/Z so
// `focus_world` lands back inside the core with 1-cell hysteresis.
// Returns true iff a rebase is needed, overflow-free, and produces a valid int32_t local frame
// (including dy in [INT32_MIN, INT32_MAX] so subsequent to_local(focus_world, *new_origin, ...) succeeds).
inline bool origin_rebase(WorldPos cur_origin, WorldPos focus_world,
                          WorldPos* new_origin, WorldPos* delta_out = nullptr) {
    int64_t dx = 0, dy = 0, dz = 0;
    if (!checked_sub_i64(focus_world.x, cur_origin.x, &dx) ||
        !checked_sub_i64(focus_world.y, cur_origin.y, &dy) ||
        !checked_sub_i64(focus_world.z, cur_origin.z, &dz)) {
        return false;
    }
    if (dy < INT32_MIN || dy > INT32_MAX) return false;

    auto checked_cell_shift = [](int64_t local_u, int64_t* shift_out) -> bool {
        int64_t rel = 0;
        if (!checked_sub_i64(local_u, WINDOW_MIN_UNITS, &rel)) return false;
        const int64_t slot = floor_div(rel, CELL_UNITS);
        if (slot < 2) {
            if (!checked_sub_i64(slot, 2, shift_out)) return false;
        } else if (slot > 3) {
            if (!checked_sub_i64(slot, 3, shift_out)) return false;
        } else {
            *shift_out = 0;
        }
        return true;
    };
    int64_t sx = 0, sz = 0;
    if (!checked_cell_shift(dx, &sx) || !checked_cell_shift(dz, &sz)) return false;
    if (sx == 0 && sz == 0) return false;
    // Guard sx * CELL_UNITS and sz * CELL_UNITS against int64_t overflow.
    constexpr int64_t kMaxCells = INT64_MAX / CELL_UNITS;
    if (sx > kMaxCells || sx < -kMaxCells || sz > kMaxCells || sz < -kMaxCells) return false;
    const int64_t ox = sx * CELL_UNITS;
    const int64_t oz = sz * CELL_UNITS;
    int64_t nx = 0, nz = 0;
    if (!checked_add_i64(cur_origin.x, ox, &nx) || !checked_add_i64(cur_origin.z, oz, &nz)) {
        return false;
    }
    int64_t check_x = 0, check_z = 0;
    if (!checked_sub_i64(focus_world.x, nx, &check_x) ||
        !checked_sub_i64(focus_world.z, nz, &check_z) ||
        check_x < INT32_MIN || check_x > INT32_MAX ||
        check_z < INT32_MIN || check_z > INT32_MAX) {
        return false;
    }
    if (new_origin) *new_origin = WorldPos{nx, cur_origin.y, nz};
    if (delta_out) *delta_out = WorldPos{ox, 0, oz};
    return true;
}

// Deterministic FNV-1a 64-bit hash (matches laras_home/scale_check.py bit-for-bit).
inline uint64_t stable_hash64(const void* data, size_t len) {
    constexpr uint64_t kOffsetBasis = 0xCBF29CE484222325ull;
    constexpr uint64_t kPrime       = 0x00000100000001B3ull;
    uint64_t h = kOffsetBasis;
    if (!data || len == 0) return h;
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint64_t>(p[i]);
        h *= kPrime;
    }
    return h;
}

// Stable 64-bit CellId from little-endian (cx, cz, layer), matching Python scale_check.cell_id().
inline CellId cell_id(CellKey k) {
    uint8_t buf[10];
    const uint32_t ux = static_cast<uint32_t>(k.cx);
    const uint32_t uz = static_cast<uint32_t>(k.cz);
    const uint16_t ul = static_cast<uint16_t>(k.layer);
    buf[0] = static_cast<uint8_t>(ux & 0xFFu);
    buf[1] = static_cast<uint8_t>((ux >> 8) & 0xFFu);
    buf[2] = static_cast<uint8_t>((ux >> 16) & 0xFFu);
    buf[3] = static_cast<uint8_t>((ux >> 24) & 0xFFu);
    buf[4] = static_cast<uint8_t>(uz & 0xFFu);
    buf[5] = static_cast<uint8_t>((uz >> 8) & 0xFFu);
    buf[6] = static_cast<uint8_t>((uz >> 16) & 0xFFu);
    buf[7] = static_cast<uint8_t>((uz >> 24) & 0xFFu);
    buf[8] = static_cast<uint8_t>(ul & 0xFFu);
    buf[9] = static_cast<uint8_t>((ul >> 8) & 0xFFu);
    return stable_hash64(buf, sizeof(buf));
}

struct CellKeyHash {
    size_t operator()(CellKey k) const { return static_cast<size_t>(cell_id(k)); }
};

}  // namespace scale
}  // namespace trmod
