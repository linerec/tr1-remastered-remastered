// Uniform tiled spatial grid covering the 96x96-block active window as a fixed 24x24 array of
// 4x4-block buckets, with automatic 4x4 (1x1-block) hot-bucket subdivision, generation-checked
// node handles, exact rounded-AABB swept-corridor contacts, O(1)-in-distant-nodes window shifts,
// and an out-of-window pinned hazard list (docs/ENGINE_SCALE.md Section 3.1).
//
// Pure C++ header with zero Win32/game dependencies; safe to include alongside <windows.h>.
#pragma once
#include "world_types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod {
namespace scale {

constexpr int32_t  GRID_BUCKET_BLOCKS     = ROOM_BIN_BLOCKS;                     // 4 blocks
constexpr int32_t  GRID_BUCKET_UNITS      = ROOM_BIN_UNITS;                      // 4096 units
constexpr int32_t  GRID_SUB_DIM           = 16;                                  // 16x16 sub-buckets of 0.25x0.25 block
constexpr int32_t  GRID_SUB_UNITS         = BLOCK_UNITS / 4;                     // 256 units
constexpr int32_t  GRID_SUB_COUNT         = GRID_SUB_DIM * GRID_SUB_DIM;         // 256 sub-buckets
constexpr uint16_t GRID_SUB_NONE          = 0xFFFFu;
constexpr int32_t  GRID_DIM               = 24;                                  // 24x24 = 96x96 blocks
constexpr int32_t  GRID_BUCKET_COUNT      = GRID_DIM * GRID_DIM;                 // 576 buckets
constexpr int64_t  GRID_SPAN_UNITS        = static_cast<int64_t>(GRID_DIM) * GRID_BUCKET_UNITS;  // 98304

using GridNodeId = uint64_t;
constexpr GridNodeId GRID_INVALID_NODE    = 0xFFFFFFFFFFFFFFFFull;
constexpr uint32_t   GRID_INVALID_IDX     = 0xFFFFFFFFu;
constexpr uint16_t   GRID_BUCKET_OVERSIZED = static_cast<uint16_t>(GRID_BUCKET_COUNT);       // 576
constexpr uint16_t   GRID_BUCKET_PINNED_OOB = static_cast<uint16_t>(GRID_BUCKET_COUNT + 1);  // 577
constexpr uint16_t   GRID_BUCKET_NONE     = 0xFFFFu;

constexpr uint32_t   GRID_MAX_HOT_SUBGRIDS  = 16;
constexpr uint16_t   GRID_SUBDIVIDE_AT      = 24;
constexpr int32_t    GRID_MACRO_UNITS       = 64 * BLOCK_UNITS;   // 65536 (64-block OOB macro-cell)
constexpr int32_t    GRID_MACRO_MAX_EXTENT  = 256 * BLOCK_UNITS;  // 262144 (max half-extent in macro-cells)

enum class GridCategory : uint8_t {
    Pedestrians      = 0,
    Vehicles         = 1,
    HostileCreatures = 2,
    StaticProxies    = 3,
    Lamps            = 4,
    Zones            = 5,
    SoundSpaces      = 6,
    Count            = 7,
};

constexpr size_t GRID_CATEGORY_COUNT = static_cast<size_t>(GridCategory::Count);

// Cache-resident bucket table (~16.4 KiB): 576 buckets x 7 categories + occupancy bitmasks.
struct SpatialGridBuckets {
    uint32_t heads[GRID_CATEGORY_COUNT][GRID_BUCKET_COUNT];
    uint32_t oversized[GRID_CATEGORY_COUNT];
    uint32_t pinned_oob[GRID_CATEGORY_COUNT];
    uint8_t  cat_mask[GRID_BUCKET_COUNT];
    int32_t  max_extent_xz[GRID_CATEGORY_COUNT];
};

static_assert(sizeof(SpatialGridBuckets) <= 18432, "SpatialGrid bucket table must stay within ~18 KiB");

struct GridNode {
    // Hot query fields packed contiguously in bytes 0..55 (single 64-byte cache line).
    uint32_t next             = GRID_INVALID_IDX;
    uint32_t gen              = 1;
    WorldPos pos{};
    int32_t  half_x           = 0;
    int32_t  half_y           = 0;
    int32_t  half_z           = 0;
    uint32_t user_index       = 0;
    EntityId stable_id        = INVALID_ID;
    // Cold mutation / unlink / OOB metadata.
    uint32_t prev             = GRID_INVALID_IDX;
    uint32_t indexed_pos      = GRID_INVALID_IDX;  // dense position in indexed_nodes_
    CellKey  oob_cell{};                           // valid when bucket == GRID_BUCKET_NONE
    uint16_t bucket           = GRID_BUCKET_NONE;
    uint16_t sub_bucket       = GRID_SUB_NONE;     // 0..255 when bucket is subdivided
    uint8_t  category         = 0;
    uint8_t  alive            = 0;
    uint8_t  always_queryable = 0;                 // 1 = hazard stays queryable even outside 96x96 window
};

struct GridHit {
    GridNodeId node_id    = GRID_INVALID_NODE;
    EntityId   stable_id  = INVALID_ID;
    uint32_t   user_index = 0;
    double     metric     = 0.0;  // squared XZ dist (radius), earliest common t in [0,1] (swept), 0 (AABB)
};

struct GridQueryStats {
    uint32_t buckets_tested     = 0;
    uint32_t buckets_nonempty   = 0;
    uint32_t candidates_visited = 0;
    uint32_t results_matched    = 0;
};

namespace detail {

inline GridNodeId make_grid_id(uint32_t idx, uint32_t gen) {
    return (static_cast<uint64_t>(gen) << 32) | static_cast<uint64_t>(idx);
}
inline uint32_t grid_id_index(GridNodeId id) {
    return static_cast<uint32_t>(id & 0xFFFFFFFFull);
}
inline uint32_t grid_id_gen(GridNodeId id) {
    return static_cast<uint32_t>(id >> 32);
}

inline int64_t sat_add_i64(int64_t a, int64_t b) {
    int64_t r = 0;
    if (checked_add_i64(a, b, &r)) return r;
    return (b > 0) ? INT64_MAX : INT64_MIN;
}

inline int64_t sat_sub_i64(int64_t a, int64_t b) {
    int64_t r = 0;
    if (checked_sub_i64(a, b, &r)) return r;
    return (b > 0) ? INT64_MIN : INT64_MAX;
}

inline double delta_d(int64_t a, int64_t b) {
    int64_t d = 0;
    if (checked_sub_i64(a, b, &d)) return static_cast<double>(d);
    return static_cast<double>(a) - static_cast<double>(b);
}

inline bool coord_safe_i64(int64_t v) {
    constexpr int64_t kSafeLim = (INT64_MAX >> 2);
    return v >= -kSafeLim && v <= kSafeLim;
}

inline bool pos_safe_i64(WorldPos p) {
    return coord_safe_i64(p.x) && coord_safe_i64(p.y) && coord_safe_i64(p.z);
}

inline uint32_t ctz16(uint32_t x) {
    uint32_t c = 0;
    if ((x & 0x00FFu) == 0u) { x >>= 8; c += 8; }
    if ((x & 0x000Fu) == 0u) { x >>= 4; c += 4; }
    if ((x & 0x0003u) == 0u) { x >>= 2; c += 2; }
    if ((x & 0x0001u) == 0u) { c += 1; }
    return c;
}

inline bool hit_less_metric(const GridHit& a, const GridHit& b) {
    if (a.metric != b.metric) return a.metric < b.metric;
    if (a.stable_id != b.stable_id) return a.stable_id < b.stable_id;
    return a.node_id < b.node_id;
}

inline bool hit_less_id(const GridHit& a, const GridHit& b) {
    if (a.stable_id != b.stable_id) return a.stable_id < b.stable_id;
    return a.node_id < b.node_id;
}

template <typename LessFn>
inline void bounded_hit_push(GridHit* out, uint32_t out_cap, uint32_t& count,
                             const GridHit& h, LessFn less_fn) {
    if (!out || out_cap == 0) return;
    if (count < out_cap) {
        out[count++] = h;
        if (count == out_cap) {
            std::make_heap(out, out + count, less_fn);
        }
        return;
    }
    if (less_fn(h, out[0])) {
        // Direct max-heap root replace + single sift-down (half the swaps of pop_heap + push_heap).
        out[0] = h;
        uint32_t pos = 0;
        for (;;) {
            const uint32_t l = (pos << 1u) + 1u;
            if (l >= out_cap) break;
            const uint32_t r = l + 1u;
            uint32_t best = (r < out_cap && less_fn(out[l], out[r])) ? r : l;
            if (!less_fn(out[pos], out[best])) break;
            std::swap(out[pos], out[best]);
            pos = best;
        }
    }
}

template <typename LessFn>
inline void bounded_hit_finish(GridHit* out, uint32_t count, LessFn less_fn) {
    if (!out || count <= 1) return;
    std::sort(out, out + count, less_fn);
}

// Exact 2D segment [a, b] vs AABB [min_x, max_x] x [min_z, max_z] slab intersection.
inline bool segment_intersects_aabb_2d(double ax, double az, double bx, double bz,
                                       double min_x, double max_x, double min_z, double max_z,
                                       double* out_t0 = nullptr, double* out_t1 = nullptr) {
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = bx - ax;
    const double dz = bz - az;

    auto slab = [&](double start, double delta, double lo, double hi) -> bool {
        if (delta == 0.0) {
            return start >= lo && start <= hi;
        }
        const double inv = 1.0 / delta;
        double p = (lo - start) * inv;
        double q = (hi - start) * inv;
        if (p > q) {
            const double tmp = p;
            p = q;
            q = tmp;
        }
        if (p > t0) t0 = p;
        if (q < t1) t1 = q;
        return t0 <= t1;
    };

    if (!slab(ax, dx, min_x, max_x) || !slab(az, dz, min_z, max_z)) {
        return false;
    }
    if (out_t0) *out_t0 = t0;
    if (out_t1) *out_t1 = t1;
    return true;
}

// Exact parameter interval [t0, t1] subset of [0, 1] where segment P(t) = (t*dx, t*dz)
// lies within Euclidean distance R (r2 = R*R) of disk center (cx, cz).
inline bool segment_disk_interval_2d(double dx, double dz, double len_sq,
                                     double cx, double cz, double r2,
                                     double& out_t0, double& out_t1) {
    const double c = cx * cx + cz * cz - r2;
    if (len_sq <= 0.0) {
        if (c <= 1e-9) {
            out_t0 = 0.0;
            out_t1 = 1.0;
            return true;
        }
        return false;
    }
    // |t*D - C|^2 <= r2  <=>  len_sq*t^2 - 2*(D.C)*t + (|C|^2 - r2) <= 0
    const double half_b = -(dx * cx + dz * cz);
    const double disc = half_b * half_b - len_sq * c;
    const double eps = 1e-9 * len_sq + 1e-9;
    if (disc < -eps) return false;
    const double s = (disc > 0.0) ? std::sqrt(disc) : 0.0;
    double t0 = (-half_b - s) / len_sq;
    double t1 = (-half_b + s) / len_sq;
    if (t0 < 0.0) t0 = 0.0;
    if (t1 > 1.0) t1 = 1.0;
    if (t0 > t1 + 1e-12) return false;
    if (t0 > t1) t0 = t1;
    out_t0 = t0;
    out_t1 = t1;
    return true;
}

struct SweptSegmentPrecomp {
    double seg_dx = 0.0;
    double seg_dy = 0.0;
    double seg_dz = 0.0;
    double inv_dx = 0.0;
    double inv_dy = 0.0;
    double inv_dz = 0.0;
    double len_sq = 0.0;
    double inv_len_sq = 0.0;
    double ay = 0.0;
    double radius = 0.0;
    double r2 = 0.0;
    double y_half_height = -1.0;
    bool   has_dx = false;
    bool   has_dy = false;
    bool   has_dz = false;
};

inline SweptSegmentPrecomp make_swept_precomp(double seg_dx, double seg_dy, double seg_dz,
                                              double ay, double radius, double y_half_height) {
    SweptSegmentPrecomp sp{};
    sp.seg_dx = seg_dx;
    sp.seg_dy = seg_dy;
    sp.seg_dz = seg_dz;
    sp.has_dx = (seg_dx != 0.0);
    sp.has_dy = (seg_dy != 0.0);
    sp.has_dz = (seg_dz != 0.0);
    if (sp.has_dx) sp.inv_dx = 1.0 / seg_dx;
    if (sp.has_dy) sp.inv_dy = 1.0 / seg_dy;
    if (sp.has_dz) sp.inv_dz = 1.0 / seg_dz;
    sp.len_sq = seg_dx * seg_dx + seg_dz * seg_dz;
    if (sp.len_sq > 0.0) sp.inv_len_sq = 1.0 / sp.len_sq;
    sp.ay = ay;
    sp.radius = radius;
    sp.r2 = radius * radius;
    sp.y_half_height = y_half_height;
    return sp;
}

inline bool segment_intersects_aabb_2d_fast(const SweptSegmentPrecomp& sp,
                                            double min_x, double max_x,
                                            double min_z, double max_z,
                                            double* out_t0 = nullptr, double* out_t1 = nullptr) {
    double t0 = 0.0;
    double t1 = 1.0;
    if (!sp.has_dx) {
        if (0.0 < min_x || 0.0 > max_x) return false;
    } else {
        double p = min_x * sp.inv_dx;
        double q = max_x * sp.inv_dx;
        if (p > q) { const double tmp = p; p = q; q = tmp; }
        if (p > t0) t0 = p;
        if (q < t1) t1 = q;
        if (t0 > t1) return false;
    }
    if (!sp.has_dz) {
        if (0.0 < min_z || 0.0 > max_z) return false;
    } else {
        double p = min_z * sp.inv_dz;
        double q = max_z * sp.inv_dz;
        if (p > q) { const double tmp = p; p = q; q = tmp; }
        if (p > t0) t0 = p;
        if (q < t1) t1 = q;
        if (t0 > t1) return false;
    }
    if (out_t0) *out_t0 = t0;
    if (out_t1) *out_t1 = t1;
    return true;
}

inline bool segment_disk_interval_2d_fast(const SweptSegmentPrecomp& sp,
                                          double cx, double cz,
                                          double& out_t0, double& out_t1) {
    const double c = cx * cx + cz * cz - sp.r2;
    if (sp.len_sq <= 0.0) {
        if (c <= 1e-9) {
            out_t0 = 0.0;
            out_t1 = 1.0;
            return true;
        }
        return false;
    }
    const double half_b = -(sp.seg_dx * cx + sp.seg_dz * cz);
    const double disc = half_b * half_b - sp.len_sq * c;
    const double eps = 1e-9 * sp.len_sq + 1e-9;
    if (disc < -eps) return false;
    const double s = (disc > 0.0) ? std::sqrt(disc) : 0.0;
    double t0 = (-half_b - s) * sp.inv_len_sq;
    double t1 = (-half_b + s) * sp.inv_len_sq;
    if (t0 < 0.0) t0 = 0.0;
    if (t1 > 1.0) t1 = 1.0;
    if (t0 > t1 + 1e-12) return false;
    if (t0 > t1) t0 = t1;
    out_t0 = t0;
    out_t1 = t1;
    return true;
}

inline bool swept_segment_aabb_hit_fast(const SweptSegmentPrecomp& sp,
                                        double ex, double ey, double ez,
                                        double hx, double hy, double hz,
                                        double& out_t_enter) {
    // 1. Exact Y-valid interval [ty0, ty1] subset of [0, 1].
    double ty0 = 0.0;
    double ty1 = 1.0;
    if (sp.y_half_height >= 0.0) {
        const double tol = sp.y_half_height + hy;
        const double y_lo = ey - tol;
        const double y_hi = ey + tol;
        if (!sp.has_dy) {
            if (sp.ay < y_lo || sp.ay > y_hi) return false;
        } else {
            double p = (y_lo - sp.ay) * sp.inv_dy;
            double q = (y_hi - sp.ay) * sp.inv_dy;
            if (p > q) { const double tmp = p; p = q; q = tmp; }
            if (p > ty0) ty0 = p;
            if (q < ty1) ty1 = q;
            if (ty0 > ty1) return false;
        }
    }

    // 2. Zero-division fast-path: if already inside the rounded AABB at t = ty0, earliest contact is ty0!
    {
        const double px0 = ty0 * sp.seg_dx;
        const double pz0 = ty0 * sp.seg_dz;
        double clx0 = std::fabs(ex - px0) - hx;
        if (clx0 < 0.0) clx0 = 0.0;
        double clz0 = std::fabs(ez - pz0) - hz;
        if (clz0 < 0.0) clz0 = 0.0;
        if (clx0 * clx0 + clz0 * clz0 <= sp.r2) {
            out_t_enter = ty0;
            return true;
        }
    }

    // 3. Exact XZ rounded-rectangle interval [txz0, txz1] subset of [0, 1].
    double txz0 = 1.0;
    double txz1 = 0.0;
    bool has_xz = false;

    auto merge_interval = [&](double a, double b) {
        if (!has_xz) {
            txz0 = a;
            txz1 = b;
            has_xz = true;
        } else {
            if (a < txz0) txz0 = a;
            if (b > txz1) txz1 = b;
        }
    };

    if (hx <= 0.0 && hz <= 0.0) {
        double d0 = 0.0, d1 = 0.0;
        if (!segment_disk_interval_2d_fast(sp, ex, ez, d0, d1)) return false;
        merge_interval(d0, d1);
    } else {
        double s0 = 0.0, s1 = 0.0;
        if (segment_intersects_aabb_2d_fast(sp,
                                            ex - hx - sp.radius, ex + hx + sp.radius,
                                            ez - hz, ez + hz, &s0, &s1)) {
            if (s0 <= ty0 && ty0 <= s1) {
                out_t_enter = ty0;
                return true;
            }
            merge_interval(s0, s1);
        }
        if (segment_intersects_aabb_2d_fast(sp,
                                            ex - hx, ex + hx,
                                            ez - hz - sp.radius, ez + hz + sp.radius, &s0, &s1)) {
            if (s0 <= ty0 && ty0 <= s1) {
                out_t_enter = ty0;
                return true;
            }
            merge_interval(s0, s1);
        }
        if (sp.radius > 0.0) {
            const double cx[4] = {ex - hx, ex + hx, ex - hx, ex + hx};
            const double cz[4] = {ez - hz, ez - hz, ez + hz, ez + hz};
            for (int i = 0; i < 4; ++i) {
                if (segment_disk_interval_2d_fast(sp, cx[i], cz[i], s0, s1)) {
                    if (s0 <= ty0 && ty0 <= s1) {
                        out_t_enter = ty0;
                        return true;
                    }
                    merge_interval(s0, s1);
                }
            }
        }
        if (!has_xz) return false;
    }

    // 4. Common parameter interval [t_enter, t_exit] = [ty0, ty1] intersect [txz0, txz1].
    double t_enter = (ty0 > txz0) ? ty0 : txz0;
    const double t_exit = (ty1 < txz1) ? ty1 : txz1;
    if (t_enter > t_exit + 1e-12) return false;
    if (t_enter < 0.0) t_enter = 0.0;
    if (t_enter > 1.0) t_enter = 1.0;
    out_t_enter = t_enter;
    return true;
}

// Exact 3D swept capsule-corridor vs AABB intersection:
// Finds the exact intersection of the Y-valid interval [ty0, ty1] with the rounded-rectangle
// XZ interval [txz0, txz1] where 2D Euclidean distance to [ex-hx,ex+hx]x[ez-hz,ez+hz] <= R,
// returning the earliest common contact parameter `out_t_enter` in [0, 1].
inline bool swept_segment_aabb_hit(double seg_dx, double seg_dy, double seg_dz,
                                   double ay, double ex, double ey, double ez,
                                   double hx, double hy, double hz,
                                   double radius, double y_half_height,
                                   double& out_t_enter) {
    const SweptSegmentPrecomp sp = make_swept_precomp(seg_dx, seg_dy, seg_dz, ay, radius, y_half_height);
    return swept_segment_aabb_hit_fast(sp, ex, ey, ez, hx, hy, hz, out_t_enter);
}

}  // namespace detail

class SpatialGrid {
public:
    SpatialGrid() {
        reset_buckets();
        oob_cells_.resize(64);
    }

    // Pre-allocate node and active storage once at startup so runtime ticks never allocate.
    void reserve(size_t max_nodes, size_t max_indexed = 2048) {
        nodes_.reserve(max_nodes);
        free_list_.reserve(max_nodes);
        indexed_nodes_.reserve(max_indexed);
        pinned_oob_nodes_.reserve(32);
        rebalance_scratch_.reserve(max_indexed + 64);
        oob_grow(next_pow2(max_nodes / 8 + 64));
    }

    // Clear all nodes and bucket lists, keeping reserved storage intact.
    void clear() {
        nodes_.clear();
        free_list_.clear();
        indexed_nodes_.clear();
        pinned_oob_nodes_.clear();
        oob_oversized_nodes_.clear();
        for (auto& c : oob_cells_) c = OobCell{};
        oob_cell_count_ = 0;
        oob_normal_nodes_ = 0;
        oob_macro_nodes_ = 0;
        max_oob_macro_ext_ = 0;
        alive_count_ = 0;
        indexed_count_ = 0;
        reset_buckets();
    }

    // Release excess node/index capacity at level transitions (explicit level-lifetime reset).
    void release_storage() {
        clear();
        std::vector<GridNode>().swap(nodes_);
        std::vector<uint32_t>().swap(free_list_);
        std::vector<uint32_t>().swap(indexed_nodes_);
        std::vector<uint32_t>().swap(pinned_oob_nodes_);
        std::vector<uint32_t>().swap(oob_oversized_nodes_);
        std::vector<uint32_t>().swap(rebalance_scratch_);
        std::vector<OobCell>(64).swap(oob_cells_);
        oob_cell_count_ = 0;
        oob_normal_nodes_ = 0;
        oob_macro_nodes_ = 0;
        max_oob_macro_ext_ = 0;
    }

    // Anchor the 24x24 grid directly to its minimum world corner [grid_min, grid_min + 96 blocks).
    // Strictly O(indexed_count + active_window_cells): never scans distant unindexed nodes!
    void set_grid_min(WorldPos grid_min) {
        if (grid_min.x == grid_min_.x && grid_min.z == grid_min_.z && grid_min.y == grid_min_.y) {
            return;
        }
        grid_min_ = grid_min;
        rebalance_window();
    }

    // Anchor the 24x24 grid to the exact [6, 102)-block floating-origin native window (world_types.h).
    void set_window_origin(WorldPos window_origin) {
        int64_t gx = 0, gz = 0;
        if (!checked_add_i64(window_origin.x, WINDOW_MIN_UNITS, &gx) ||
            !checked_add_i64(window_origin.z, WINDOW_MIN_UNITS, &gz)) {
            return;
        }
        set_grid_min(WorldPos{gx, window_origin.y, gz});
    }

    // Center the 24x24 grid around `center` snapped to 4-block bucket alignment.
    void set_center(WorldPos center) {
        const int64_t bx = floor_div(center.x, GRID_BUCKET_UNITS) - (GRID_DIM / 2);
        const int64_t bz = floor_div(center.z, GRID_BUCKET_UNITS) - (GRID_DIM / 2);
        set_grid_min(WorldPos{bx * GRID_BUCKET_UNITS, center.y, bz * GRID_BUCKET_UNITS});
    }

    WorldPos grid_min() const { return grid_min_; }
    WorldPos grid_max() const {
        return WorldPos{detail::sat_add_i64(grid_min_.x, GRID_SPAN_UNITS),
                        grid_min_.y,
                        detail::sat_add_i64(grid_min_.z, GRID_SPAN_UNITS)};
    }

    // True iff the entire XZ query box [x0, x1] x [z0, z1] lies strictly inside the indexed window.
    bool covers_box(int64_t x0, int64_t x1, int64_t z0, int64_t z1) const {
        const WorldPos hi = grid_max();
        return x0 >= grid_min_.x && x1 < hi.x && z0 >= grid_min_.z && z1 < hi.z;
    }

    uint32_t alive_count() const { return alive_count_; }
    uint32_t indexed_count() const { return indexed_count_; }
    uint32_t pinned_oob_count() const { return static_cast<uint32_t>(pinned_oob_nodes_.size()); }
    size_t   node_capacity() const { return nodes_.capacity(); }
    static constexpr size_t bucket_table_bytes() { return sizeof(SpatialGridBuckets); }

    const GridNode* get(GridNodeId node_id) const {
        const uint32_t idx = validate_id(node_id);
        return (idx != GRID_INVALID_IDX) ? &nodes_[idx] : nullptr;
    }

    // O(1) insert; returns generation-checked GridNodeId (GRID_INVALID_NODE on invalid category).
    GridNodeId insert(GridCategory category, EntityId stable_id, uint32_t user_index,
                      WorldPos pos, int32_t half_x = 0, int32_t half_y = 0, int32_t half_z = 0,
                      bool always_queryable = false) {
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT) return GRID_INVALID_NODE;
        if (half_x < 0) half_x = 0;
        if (half_y < 0) half_y = 0;
        if (half_z < 0) half_z = 0;

        uint32_t idx = GRID_INVALID_IDX;
        uint32_t gen = alloc_gen();
        if (!free_list_.empty()) {
            idx = free_list_.back();
            free_list_.pop_back();
            if (gen == nodes_[idx].gen) gen = alloc_gen();
        } else {
            idx = static_cast<uint32_t>(nodes_.size());
            nodes_.emplace_back();
        }

        GridNode& n = nodes_[idx];
        n.stable_id        = stable_id;
        n.user_index       = user_index;
        n.gen              = gen;
        n.pos              = pos;
        n.half_x           = half_x;
        n.half_y           = half_y;
        n.half_z           = half_z;
        n.prev             = GRID_INVALID_IDX;
        n.next             = GRID_INVALID_IDX;
        n.indexed_pos      = GRID_INVALID_IDX;
        n.bucket           = GRID_BUCKET_NONE;
        n.sub_bucket       = GRID_SUB_NONE;
        n.category         = cat;
        n.alive            = 1;
        n.always_queryable = always_queryable ? 1u : 0u;
        ++alive_count_;

        place_node(idx);
        return detail::make_grid_id(idx, gen);
    }

    // O(1) generation-checked remove; rejects stale handles from previously removed nodes.
    bool remove(GridNodeId node_id) {
        const uint32_t idx = validate_id(node_id);
        if (idx == GRID_INVALID_IDX) return false;
        GridNode& n = nodes_[idx];
        unplace_node(idx);
        n.alive = 0;
        n.stable_id = INVALID_ID;
        n.always_queryable = 0;
        --alive_count_;

        // Generation monotonicity is enforced globally by next_gen_ (never reset by clear/release).
        free_list_.push_back(idx);
        return true;
    }

    // O(1) generation-checked move; skips relinking when staying in the same bucket/sub-bucket.
    bool move(GridNodeId node_id, WorldPos new_pos) {
        const uint32_t idx = validate_id(node_id);
        if (idx == GRID_INVALID_IDX) return false;
        GridNode& n = nodes_[idx];
        n.pos = new_pos;
        const uint16_t cur_b = n.bucket;
        if (cur_b < GRID_BUCKET_COUNT) {
            int64_t rx = 0, rz = 0;
            if (checked_sub_i64(new_pos.x, grid_min_.x, &rx) &&
                checked_sub_i64(new_pos.z, grid_min_.z, &rz) &&
                rx >= 0 && rx < GRID_SPAN_UNITS &&
                rz >= 0 && rz < GRID_SPAN_UNITS) {
                const uint16_t nb = static_cast<uint16_t>((rz >> 12) * GRID_DIM + (rx >> 12));
                if (nb == cur_b) {
                    const int8_t sg = bucket_subgrid_[n.category][nb];
                    if (sg >= 0) {
                        const uint16_t nsb = static_cast<uint16_t>((((rz >> 8) & 15) << 4) | ((rx >> 8) & 15));
                        if (nsb != n.sub_bucket) {
                            unlink_from_subgrid(idx, static_cast<uint8_t>(sg));
                            link_to_subgrid(idx, static_cast<uint8_t>(sg), nsb);
                        }
                    }
                    return true;
                }
            }
        }
        const uint16_t nb = classify_bucket(new_pos, n.half_x, n.half_z, n.always_queryable != 0);
        if (nb == cur_b) {
            if (nb < GRID_BUCKET_COUNT) {
                const int8_t sg = bucket_subgrid_[n.category][nb];
                if (sg >= 0) {
                    const uint16_t nsb = compute_sub_bucket(new_pos, nb);
                    if (nsb != n.sub_bucket) {
                        unlink_from_subgrid(idx, static_cast<uint8_t>(sg));
                        link_to_subgrid(idx, static_cast<uint8_t>(sg), nsb);
                    }
                }
            } else if (nb == GRID_BUCKET_NONE && n.indexed_pos == GRID_INVALID_IDX) {
                const CellKey nck = oob_key_for_node(new_pos, n.half_x, n.half_z);
                if (nck != n.oob_cell) {
                    oob_unlink(idx);
                    oob_link(idx, nck);
                }
            }
            return true;
        }
        unplace_node(idx);
        place_node(idx);
        return true;
    }

    // O(1) generation-checked update of position and half-extents.
    bool update(GridNodeId node_id, WorldPos new_pos, int32_t half_x, int32_t half_y, int32_t half_z) {
        const uint32_t idx = validate_id(node_id);
        if (idx == GRID_INVALID_IDX) return false;
        if (half_x < 0) half_x = 0;
        if (half_y < 0) half_y = 0;
        if (half_z < 0) half_z = 0;
        GridNode& n = nodes_[idx];
        n.pos = new_pos;
        n.half_x = half_x;
        n.half_y = half_y;
        n.half_z = half_z;
        const uint16_t nb = classify_bucket(new_pos, half_x, half_z, n.always_queryable != 0);
        if (nb != n.bucket || nb == GRID_BUCKET_NONE) {
            unplace_node(idx);
            place_node(idx);
        } else if (nb < GRID_BUCKET_COUNT) {
            const int32_t ext = (half_x > half_z) ? half_x : half_z;
            if (ext > buckets_.max_extent_xz[n.category]) {
                buckets_.max_extent_xz[n.category] = ext;
            }
            const int8_t sg = bucket_subgrid_[n.category][nb];
            if (sg >= 0) {
                const uint16_t nsb = compute_sub_bucket(new_pos, nb);
                if (nsb != n.sub_bucket) {
                    unlink_from_subgrid(idx, static_cast<uint8_t>(sg));
                    link_to_subgrid(idx, static_cast<uint8_t>(sg), nsb);
                }
            }
        }
        return true;
    }

    // Toggle whether an entity remains queryable via pinned_oob when outside the 96x96 window
    // (used for active fire/coasting/explosion vehicle hazards).
    bool set_always_queryable(GridNodeId node_id, bool on) {
        const uint32_t idx = validate_id(node_id);
        if (idx == GRID_INVALID_IDX) return false;
        GridNode& n = nodes_[idx];
        const uint8_t want = on ? 1u : 0u;
        if (n.always_queryable == want) return true;
        unplace_node(idx);
        n.always_queryable = want;
        place_node(idx);
        return true;
    }

    // Exact cylinder/radius query around `center`:
    //   * `radius_xz` >= 0 horizontal search radius in TR units
    //   * `y_half_height` >= 0 vertical tolerance in TR units (< 0 disables vertical filtering)
    // Returns hits ordered deterministically by (dist_sq, stable_id).
    uint32_t query_radius(GridCategory category, WorldPos center,
                          int32_t radius_xz, int32_t y_half_height,
                          GridHit* out, uint32_t out_cap,
                          GridQueryStats* stats = nullptr) const {
        if (stats) *stats = GridQueryStats{};
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT || radius_xz < 0) return 0;

        const double r = static_cast<double>(radius_xz);
        const double r2 = r * r;
        const double y_lim = static_cast<double>(y_half_height);
        const bool fast_sub = detail::pos_safe_i64(center) && detail::pos_safe_i64(grid_min_);
        const bool can_prune = (out != nullptr && out_cap > 0);
        uint32_t count = 0;
        const GridNode* const nodes_ptr = nodes_.data();

        auto test_list = [&](uint32_t head, bool list_in_window) {
            const bool use_fast = fast_sub && list_in_window;
            for (uint32_t idx = head; idx != GRID_INVALID_IDX;) {
                const GridNode& n = nodes_ptr[idx];
                if (stats) ++stats->candidates_visited;
                const uint32_t next_idx = n.next;

                const double dx = use_fast ? static_cast<double>(n.pos.x - center.x) : detail::delta_d(n.pos.x, center.x);
                const double dz = use_fast ? static_cast<double>(n.pos.z - center.z) : detail::delta_d(n.pos.z, center.z);
                const double d2 = dx * dx + dz * dz;
                if (can_prune && count == out_cap && d2 > out[0].metric) {
                    idx = next_idx;
                    continue;
                }
                bool y_ok = true;
                if (y_half_height >= 0) {
                    const double dy = std::fabs(use_fast ? static_cast<double>(n.pos.y - center.y)
                                                         : detail::delta_d(n.pos.y, center.y));
                    y_ok = (dy <= y_lim + static_cast<double>(n.half_y));
                }
                if (y_ok) {
                    double clx = std::fabs(dx) - static_cast<double>(n.half_x);
                    if (clx < 0.0) clx = 0.0;
                    double clz = std::fabs(dz) - static_cast<double>(n.half_z);
                    if (clz < 0.0) clz = 0.0;
                    if (clx * clx + clz * clz <= r2) {
                        if (stats) ++stats->results_matched;
                        const GridHit hit{detail::make_grid_id(idx, n.gen),
                                          n.stable_id, n.user_index, d2};
                        detail::bounded_hit_push(out, out_cap, count, hit, detail::hit_less_metric);
                    }
                }
                idx = next_idx;
            }
        };

        auto test_list_win = [&](uint32_t head) { test_list(head, true); };

        const int64_t pad = static_cast<int64_t>(radius_xz) +
                            static_cast<int64_t>(buckets_.max_extent_xz[cat]);
        const int64_t qx0 = detail::sat_sub_i64(center.x, pad);
        const int64_t qx1 = detail::sat_add_i64(center.x, pad);
        const int64_t qz0 = detail::sat_sub_i64(center.z, pad);
        const int64_t qz1 = detail::sat_add_i64(center.z, pad);

        int32_t bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;
        if (bucket_range_for_box(qx0, qx1, qz0, qz1, bx0, bx1, bz0, bz1)) {
            const uint8_t bit = static_cast<uint8_t>(1u << cat);
            const double max_ext_d = static_cast<double>(buckets_.max_extent_xz[cat]);
            auto visit_bucket = [&](int32_t bx, int32_t bz) {
                const int32_t b = bz * GRID_DIM + bx;
                if (stats) ++stats->buckets_tested;
                if ((buckets_.cat_mask[b] & bit) == 0u) return;
                if (can_prune && count == out_cap) {
                    const int64_t b0x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
                    const int64_t b0z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
                    const double rcx = fast_sub ? static_cast<double>(center.x - b0x) : detail::delta_d(center.x, b0x);
                    const double rcz = fast_sub ? static_cast<double>(center.z - b0z) : detail::delta_d(center.z, b0z);
                    const double cdx = (rcx < 0.0) ? (-rcx) : ((rcx > GRID_BUCKET_UNITS) ? (rcx - GRID_BUCKET_UNITS) : 0.0);
                    const double cdz = (rcz < 0.0) ? (-rcz) : ((rcz > GRID_BUCKET_UNITS) ? (rcz - GRID_BUCKET_UNITS) : 0.0);
                    if (cdx * cdx + cdz * cdz > out[0].metric) return;
                }
                if (stats) ++stats->buckets_nonempty;
                const int8_t sg = bucket_subgrid_[cat][b];
                if (sg < 0) {
                    test_list_win(buckets_.heads[cat][b]);
                } else {
                    visit_subgrid_radius_rings(static_cast<uint8_t>(sg), bx, bz,
                                               center.x, center.z, r2, max_ext_d,
                                               qx0, qx1, qz0, qz1, fast_sub,
                                               can_prune, out, out_cap, count, test_list_win);
                }
            };

            // Visit the query's center bucket first so top-K heap fills immediately.
            int32_t cbx = -1, cbz = -1;
            {
                int64_t crx = 0, crz = 0;
                if (checked_sub_i64(center.x, grid_min_.x, &crx) &&
                    checked_sub_i64(center.z, grid_min_.z, &crz)) {
                    const int64_t tbx = floor_div(crx, GRID_BUCKET_UNITS);
                    const int64_t tbz = floor_div(crz, GRID_BUCKET_UNITS);
                    if (tbx >= bx0 && tbx <= bx1 && tbz >= bz0 && tbz <= bz1) {
                        cbx = static_cast<int32_t>(tbx);
                        cbz = static_cast<int32_t>(tbz);
                        visit_bucket(cbx, cbz);
                    }
                }
            }
            for (int32_t bz = bz0; bz <= bz1; ++bz) {
                for (int32_t bx = bx0; bx <= bx1; ++bx) {
                    if (bx == cbx && bz == cbz) continue;
                    visit_bucket(bx, bz);
                }
            }
        }
        if (buckets_.oversized[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.oversized[cat], false);
        }
        if (buckets_.pinned_oob[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.pinned_oob[cat], false);
        }

        detail::bounded_hit_finish(out, count, detail::hit_less_metric);
        return count;
    }

    // Exact 3D AABB overlap query against inclusive box [min_p, max_p].
    // Returns hits ordered deterministically by stable_id.
    uint32_t query_aabb(GridCategory category, WorldPos min_p, WorldPos max_p,
                        GridHit* out, uint32_t out_cap,
                        GridQueryStats* stats = nullptr) const {
        if (stats) *stats = GridQueryStats{};
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT) return 0;
        if (min_p.x > max_p.x || min_p.y > max_p.y || min_p.z > max_p.z) return 0;

        uint32_t count = 0;

        auto test_list = [&](uint32_t head) {
            for (uint32_t idx = head; idx != GRID_INVALID_IDX;) {
                const GridNode& n = nodes_[idx];
                if (stats) ++stats->candidates_visited;
                const uint32_t next_idx = n.next;

                const int64_t nx0 = detail::sat_sub_i64(n.pos.x, static_cast<int64_t>(n.half_x));
                const int64_t nx1 = detail::sat_add_i64(n.pos.x, static_cast<int64_t>(n.half_x));
                const int64_t ny0 = detail::sat_sub_i64(n.pos.y, static_cast<int64_t>(n.half_y));
                const int64_t ny1 = detail::sat_add_i64(n.pos.y, static_cast<int64_t>(n.half_y));
                const int64_t nz0 = detail::sat_sub_i64(n.pos.z, static_cast<int64_t>(n.half_z));
                const int64_t nz1 = detail::sat_add_i64(n.pos.z, static_cast<int64_t>(n.half_z));
                if (nx1 >= min_p.x && nx0 <= max_p.x &&
                    ny1 >= min_p.y && ny0 <= max_p.y &&
                    nz1 >= min_p.z && nz0 <= max_p.z) {
                    if (stats) ++stats->results_matched;
                    const GridHit hit{detail::make_grid_id(idx, n.gen),
                                      n.stable_id, n.user_index, 0.0};
                    detail::bounded_hit_push(out, out_cap, count, hit, detail::hit_less_id);
                }
                idx = next_idx;
            }
        };

        const int64_t pad = static_cast<int64_t>(buckets_.max_extent_xz[cat]);
        const int64_t qx0 = detail::sat_sub_i64(min_p.x, pad);
        const int64_t qx1 = detail::sat_add_i64(max_p.x, pad);
        const int64_t qz0 = detail::sat_sub_i64(min_p.z, pad);
        const int64_t qz1 = detail::sat_add_i64(max_p.z, pad);

        int32_t bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;
        if (bucket_range_for_box(qx0, qx1, qz0, qz1, bx0, bx1, bz0, bz1)) {
            const uint8_t bit = static_cast<uint8_t>(1u << cat);
            for (int32_t bz = bz0; bz <= bz1; ++bz) {
                const int32_t row = bz * GRID_DIM;
                for (int32_t bx = bx0; bx <= bx1; ++bx) {
                    if (stats) ++stats->buckets_tested;
                    const int32_t b = row + bx;
                    if ((buckets_.cat_mask[b] & bit) == 0u) continue;
                    if (stats) ++stats->buckets_nonempty;
                    const int8_t sg = bucket_subgrid_[cat][b];
                    if (sg < 0) {
                        test_list(buckets_.heads[cat][b]);
                    } else {
                        visit_subgrid_box(static_cast<uint8_t>(sg), bx, bz, qx0, qx1, qz0, qz1, test_list);
                    }
                }
            }
        }
        if (buckets_.oversized[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.oversized[cat]);
        }
        if (buckets_.pinned_oob[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.pinned_oob[cat]);
        }

        detail::bounded_hit_finish(out, count, detail::hit_less_id);
        return count;
    }

    // Exact swept-corridor query along segment a -> b with XZ radius `corridor_radius` and
    // vertical half-height tolerance `y_half_height` (< 0 disables Y check).
    // Returns hits ordered deterministically by earliest common contact parameter (t in [0, 1], stable_id).
    uint32_t query_swept_segment(GridCategory category, WorldPos a, WorldPos b,
                                 int32_t corridor_radius, int32_t y_half_height,
                                 GridHit* out, uint32_t out_cap,
                                 GridQueryStats* stats = nullptr) const {
        if (stats) *stats = GridQueryStats{};
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT || corridor_radius < 0) return 0;

        const double seg_dx = detail::delta_d(b.x, a.x);
        const double seg_dy = detail::delta_d(b.y, a.y);
        const double seg_dz = detail::delta_d(b.z, a.z);
        const double ay_d   = static_cast<double>(a.y);
        const double r_d    = static_cast<double>(corridor_radius);
        const double y_lim  = static_cast<double>(y_half_height);
        const detail::SweptSegmentPrecomp sp =
            detail::make_swept_precomp(seg_dx, seg_dy, seg_dz, ay_d, r_d, y_lim);
        const double seg_min_x = (seg_dx < 0.0) ? seg_dx : 0.0;
        const double seg_max_x = (seg_dx > 0.0) ? seg_dx : 0.0;
        const double seg_min_z = (seg_dz < 0.0) ? seg_dz : 0.0;
        const double seg_max_z = (seg_dz > 0.0) ? seg_dz : 0.0;
        const bool fast_sub = detail::pos_safe_i64(a) && detail::pos_safe_i64(grid_min_);
        const bool can_prune = (out != nullptr && out_cap > 0);
        uint32_t count = 0;
        const GridNode* const nodes_ptr = nodes_.data();

        auto test_list = [&](uint32_t head, bool list_in_window) {
            const bool use_fast = fast_sub && list_in_window;
            for (uint32_t idx = head; idx != GRID_INVALID_IDX;) {
                const GridNode& n = nodes_ptr[idx];
                if (stats) ++stats->candidates_visited;
                const uint32_t next_idx = n.next;

                const double ex = use_fast ? static_cast<double>(n.pos.x - a.x) : detail::delta_d(n.pos.x, a.x);
                const double pad_x = r_d + static_cast<double>(n.half_x);
                if (ex >= seg_min_x - pad_x && ex <= seg_max_x + pad_x) {
                    const double ez = use_fast ? static_cast<double>(n.pos.z - a.z) : detail::delta_d(n.pos.z, a.z);
                    const double pad_z = r_d + static_cast<double>(n.half_z);
                    if (ez >= seg_min_z - pad_z && ez <= seg_max_z + pad_z) {
                        double t_enter = 0.0;
                        if (detail::swept_segment_aabb_hit_fast(
                                sp, ex, static_cast<double>(n.pos.y), ez,
                                static_cast<double>(n.half_x), static_cast<double>(n.half_y), static_cast<double>(n.half_z),
                                t_enter)) {
                            if (stats) ++stats->results_matched;
                            const GridHit hit{detail::make_grid_id(idx, n.gen),
                                              n.stable_id, n.user_index, t_enter};
                            detail::bounded_hit_push(out, out_cap, count, hit, detail::hit_less_metric);
                        }
                    }
                }
                idx = next_idx;
            }
        };

        auto test_list_win = [&](uint32_t head) { test_list(head, true); };

        const int64_t pad = static_cast<int64_t>(corridor_radius) +
                            static_cast<int64_t>(buckets_.max_extent_xz[cat]);
        const int64_t min_x = (a.x < b.x) ? a.x : b.x;
        const int64_t max_x = (a.x > b.x) ? a.x : b.x;
        const int64_t min_z = (a.z < b.z) ? a.z : b.z;
        const int64_t max_z = (a.z > b.z) ? a.z : b.z;
        const int64_t qx0 = detail::sat_sub_i64(min_x, pad);
        const int64_t qx1 = detail::sat_add_i64(max_x, pad);
        const int64_t qz0 = detail::sat_sub_i64(min_z, pad);
        const int64_t qz1 = detail::sat_add_i64(max_z, pad);

        int32_t bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;
        if (bucket_range_for_box(qx0, qx1, qz0, qz1, bx0, bx1, bz0, bz1)) {
            const uint8_t bit = static_cast<uint8_t>(1u << cat);
            const double pad_d = static_cast<double>(pad) + 1e-3;
            const int32_t z_step = (seg_dz < 0.0) ? -1 : 1;
            const int32_t x_step = (seg_dx < 0.0) ? -1 : 1;
            const int32_t z_start = (z_step > 0) ? bz0 : bz1;
            const int32_t z_end   = (z_step > 0) ? (bz1 + 1) : (bz0 - 1);
            const int32_t x_start = (x_step > 0) ? bx0 : bx1;
            const int32_t x_end   = (x_step > 0) ? (bx1 + 1) : (bx0 - 1);
            for (int32_t bz = z_start; bz != z_end; bz += z_step) {
                const int64_t b_world_z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
                const double bmin_z = (fast_sub ? static_cast<double>(b_world_z - a.z) : detail::delta_d(b_world_z, a.z)) - pad_d;
                const double bmax_z = bmin_z + static_cast<double>(GRID_BUCKET_UNITS) + 2.0 * pad_d;
                const int32_t row = bz * GRID_DIM;
                for (int32_t bx = x_start; bx != x_end; bx += x_step) {
                    const int32_t b_idx = row + bx;
                    if ((buckets_.cat_mask[b_idx] & bit) == 0u) continue;
                    if (stats) ++stats->buckets_tested;
                    const int64_t b_world_x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
                    const double bmin_x = (fast_sub ? static_cast<double>(b_world_x - a.x) : detail::delta_d(b_world_x, a.x)) - pad_d;
                    const double bmax_x = bmin_x + static_cast<double>(GRID_BUCKET_UNITS) + 2.0 * pad_d;
                    double bt0 = 0.0;
                    if (!detail::segment_intersects_aabb_2d_fast(sp, bmin_x, bmax_x, bmin_z, bmax_z, &bt0)) {
                        continue;
                    }
                    if (can_prune && count == out_cap && bt0 > out[0].metric + 1e-9) {
                        continue;
                    }
                    if (stats) ++stats->buckets_nonempty;
                    const int8_t sg = bucket_subgrid_[cat][b_idx];
                    if (sg < 0) {
                        test_list_win(buckets_.heads[cat][b_idx]);
                    } else {
                        visit_subgrid_swept(static_cast<uint8_t>(sg), bx, bz,
                                            a.x, a.z, sp, pad_d, fast_sub,
                                            qx0, qx1, qz0, qz1,
                                            can_prune, out, out_cap, count, test_list_win);
                    }
                }
            }
        }
        if (buckets_.oversized[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.oversized[cat], false);
        }
        if (buckets_.pinned_oob[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.pinned_oob[cat], false);
        }

        detail::bounded_hit_finish(out, count, detail::hit_less_metric);
        return count;
    }

    // Zero-truncation predicate radius test: returns true on the first matching candidate for which
    // `pred(const GridHit&)` returns true. Never drops candidates due to a fixed output cap.
    template <typename Pred>
    bool any_in_radius(GridCategory category, WorldPos center,
                       int32_t radius_xz, int32_t y_half_height,
                       Pred&& pred, GridQueryStats* stats = nullptr) const {
        if (stats) *stats = GridQueryStats{};
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT || radius_xz < 0) return false;

        const double r = static_cast<double>(radius_xz);
        const double r2 = r * r;
        const double y_lim = static_cast<double>(y_half_height);
        bool found = false;

        auto test_list = [&](uint32_t head) {
            if (found) return;
            for (uint32_t idx = head; idx != GRID_INVALID_IDX;) {
                const GridNode& n = nodes_[idx];
                if (stats) ++stats->candidates_visited;
                const uint32_t next_idx = n.next;

                bool y_ok = true;
                if (y_half_height >= 0) {
                    const double dy = std::fabs(detail::delta_d(n.pos.y, center.y));
                    y_ok = (dy <= y_lim + static_cast<double>(n.half_y));
                }
                if (y_ok) {
                    const double dx = detail::delta_d(n.pos.x, center.x);
                    const double dz = detail::delta_d(n.pos.z, center.z);
                    double clx = std::fabs(dx) - static_cast<double>(n.half_x);
                    if (clx < 0.0) clx = 0.0;
                    double clz = std::fabs(dz) - static_cast<double>(n.half_z);
                    if (clz < 0.0) clz = 0.0;
                    if (clx * clx + clz * clz <= r2) {
                        if (stats) ++stats->results_matched;
                        const GridHit hit{detail::make_grid_id(idx, n.gen),
                                          n.stable_id, n.user_index, dx * dx + dz * dz};
                        if (pred(hit)) {
                            found = true;
                            return;
                        }
                    }
                }
                idx = next_idx;
            }
        };

        const int64_t pad = static_cast<int64_t>(radius_xz) +
                            static_cast<int64_t>(buckets_.max_extent_xz[cat]);
        const int64_t qx0 = detail::sat_sub_i64(center.x, pad);
        const int64_t qx1 = detail::sat_add_i64(center.x, pad);
        const int64_t qz0 = detail::sat_sub_i64(center.z, pad);
        const int64_t qz1 = detail::sat_add_i64(center.z, pad);

        int32_t bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;
        if (bucket_range_for_box(qx0, qx1, qz0, qz1, bx0, bx1, bz0, bz1)) {
            const uint8_t bit = static_cast<uint8_t>(1u << cat);
            for (int32_t bz = bz0; bz <= bz1 && !found; ++bz) {
                const int32_t row = bz * GRID_DIM;
                for (int32_t bx = bx0; bx <= bx1 && !found; ++bx) {
                    if (stats) ++stats->buckets_tested;
                    const int32_t b = row + bx;
                    if ((buckets_.cat_mask[b] & bit) == 0u) continue;
                    if (stats) ++stats->buckets_nonempty;
                    const int8_t sg = bucket_subgrid_[cat][b];
                    if (sg < 0) {
                        test_list(buckets_.heads[cat][b]);
                    } else {
                        visit_subgrid_radius(static_cast<uint8_t>(sg), bx, bz,
                                             center.x, center.z,
                                             r2, static_cast<double>(buckets_.max_extent_xz[cat]),
                                             qx0, qx1, qz0, qz1, test_list);
                    }
                }
            }
        }
        if (!found && buckets_.oversized[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.oversized[cat]);
        }
        if (!found && buckets_.pinned_oob[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.pinned_oob[cat]);
        }
        return found;
    }

    // Zero-truncation predicate swept-corridor test: returns true on the first matching candidate for
    // which `pred(const GridHit&)` returns true. Never drops candidates due to a fixed output cap.
    template <typename Pred>
    bool any_in_swept_segment(GridCategory category, WorldPos a, WorldPos b,
                              int32_t corridor_radius, int32_t y_half_height,
                              Pred&& pred, GridQueryStats* stats = nullptr) const {
        if (stats) *stats = GridQueryStats{};
        const uint8_t cat = static_cast<uint8_t>(category);
        if (cat >= GRID_CATEGORY_COUNT || corridor_radius < 0) return false;

        const double seg_dx = detail::delta_d(b.x, a.x);
        const double seg_dy = detail::delta_d(b.y, a.y);
        const double seg_dz = detail::delta_d(b.z, a.z);
        const double ay_d   = static_cast<double>(a.y);
        const double r_d    = static_cast<double>(corridor_radius);
        const double y_lim  = static_cast<double>(y_half_height);
        bool found = false;

        auto test_list = [&](uint32_t head) {
            if (found) return;
            for (uint32_t idx = head; idx != GRID_INVALID_IDX;) {
                const GridNode& n = nodes_[idx];
                if (stats) ++stats->candidates_visited;
                const uint32_t next_idx = n.next;

                const double ex = detail::delta_d(n.pos.x, a.x);
                const double ez = detail::delta_d(n.pos.z, a.z);
                double t_enter = 0.0;
                if (detail::swept_segment_aabb_hit(
                        seg_dx, seg_dy, seg_dz, ay_d,
                        ex, static_cast<double>(n.pos.y), ez,
                        static_cast<double>(n.half_x), static_cast<double>(n.half_y), static_cast<double>(n.half_z),
                        r_d, y_lim, t_enter)) {
                    if (stats) ++stats->results_matched;
                    const GridHit hit{detail::make_grid_id(idx, n.gen),
                                      n.stable_id, n.user_index, t_enter};
                    if (pred(hit)) {
                        found = true;
                        return;
                    }
                }
                idx = next_idx;
            }
        };

        const int64_t pad = static_cast<int64_t>(corridor_radius) +
                            static_cast<int64_t>(buckets_.max_extent_xz[cat]);
        const int64_t min_x = (a.x < b.x) ? a.x : b.x;
        const int64_t max_x = (a.x > b.x) ? a.x : b.x;
        const int64_t min_z = (a.z < b.z) ? a.z : b.z;
        const int64_t max_z = (a.z > b.z) ? a.z : b.z;
        const int64_t qx0 = detail::sat_sub_i64(min_x, pad);
        const int64_t qx1 = detail::sat_add_i64(max_x, pad);
        const int64_t qz0 = detail::sat_sub_i64(min_z, pad);
        const int64_t qz1 = detail::sat_add_i64(max_z, pad);

        int32_t bx0 = 0, bx1 = -1, bz0 = 0, bz1 = -1;
        if (bucket_range_for_box(qx0, qx1, qz0, qz1, bx0, bx1, bz0, bz1)) {
            const uint8_t bit = static_cast<uint8_t>(1u << cat);
            const double pad_d = static_cast<double>(pad) + 1e-3;
            for (int32_t bz = bz0; bz <= bz1 && !found; ++bz) {
                const int64_t b_world_z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
                const double bmin_z = detail::delta_d(b_world_z, a.z) - pad_d;
                const double bmax_z = bmin_z + static_cast<double>(GRID_BUCKET_UNITS) + 2.0 * pad_d;
                const int32_t row = bz * GRID_DIM;
                for (int32_t bx = bx0; bx <= bx1 && !found; ++bx) {
                    const int32_t b_idx = row + bx;
                    if ((buckets_.cat_mask[b_idx] & bit) == 0u) continue;
                    if (stats) ++stats->buckets_tested;
                    const int64_t b_world_x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
                    const double bmin_x = detail::delta_d(b_world_x, a.x) - pad_d;
                    const double bmax_x = bmin_x + static_cast<double>(GRID_BUCKET_UNITS) + 2.0 * pad_d;
                    if (!detail::segment_intersects_aabb_2d(0.0, 0.0, seg_dx, seg_dz,
                                                            bmin_x, bmax_x, bmin_z, bmax_z)) {
                        continue;
                    }
                    if (stats) ++stats->buckets_nonempty;
                    const int8_t sg = bucket_subgrid_[cat][b_idx];
                    if (sg < 0) {
                        test_list(buckets_.heads[cat][b_idx]);
                    } else {
                        const detail::SweptSegmentPrecomp sp =
                            detail::make_swept_precomp(seg_dx, seg_dy, seg_dz, ay_d, r_d, y_lim);
                        const bool fast_sub = detail::pos_safe_i64(a) && detail::pos_safe_i64(grid_min_);
                        uint32_t dummy_cnt = 0;
                        visit_subgrid_swept(static_cast<uint8_t>(sg), bx, bz,
                                            a.x, a.z, sp, pad_d, fast_sub,
                                            qx0, qx1, qz0, qz1,
                                            false, nullptr, 0, dummy_cnt, test_list);
                    }
                }
            }
        }
        if (!found && buckets_.oversized[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.oversized[cat]);
        }
        if (!found && buckets_.pinned_oob[cat] != GRID_INVALID_IDX) {
            test_list(buckets_.pinned_oob[cat]);
        }
        return found;
    }

private:
    struct SubGrid {
        uint32_t heads[GRID_SUB_COUNT];
        uint16_t row_mask[GRID_SUB_DIM]{};
        uint16_t any_row_mask = 0;
        bool     in_use = false;
    };

    struct OobCell {
        CellKey  key{};
        uint32_t head = GRID_INVALID_IDX;
        bool     occupied = false;
    };

    static size_t next_pow2(size_t n) {
        size_t p = 64;
        while (p < n && p < (size_t(1) << 26)) p <<= 1;
        return p;
    }

    uint32_t alloc_gen() {
        uint32_t g = next_gen_++;
        if (next_gen_ == 0u) next_gen_ = 1u;
        if (g == 0u) {
            g = next_gen_++;
            if (next_gen_ == 0u) next_gen_ = 1u;
        }
        return g;
    }

    static CellKey macro_cell_of(WorldPos p) {
        int64_t cx = floor_div(p.x, GRID_MACRO_UNITS);
        int64_t cz = floor_div(p.z, GRID_MACRO_UNITS);
        constexpr int64_t kMaxMacro = WORLD_MAX_ABS_UNITS / GRID_MACRO_UNITS;
        if (cx < -kMaxMacro) cx = -kMaxMacro;
        if (cx >  kMaxMacro) cx =  kMaxMacro;
        if (cz < -kMaxMacro) cz = -kMaxMacro;
        if (cz >  kMaxMacro) cz =  kMaxMacro;
        return CellKey{static_cast<int32_t>(cx), static_cast<int32_t>(cz), 1};
    }

    static CellKey oob_key_for_node(WorldPos pos, int32_t half_x, int32_t half_z) {
        if (half_x > CELL_UNITS || half_z > CELL_UNITS) {
            return macro_cell_of(pos);
        }
        return cell_of(pos, 0);
    }

    uint32_t validate_id(GridNodeId node_id) const {
        if (node_id == GRID_INVALID_NODE) return GRID_INVALID_IDX;
        const uint32_t idx = detail::grid_id_index(node_id);
        const uint32_t gen = detail::grid_id_gen(node_id);
        if (idx >= nodes_.size()) return GRID_INVALID_IDX;
        const GridNode& n = nodes_[idx];
        if (!n.alive || n.gen != gen) return GRID_INVALID_IDX;
        return idx;
    }

    void reset_buckets() {
        for (size_t c = 0; c < GRID_CATEGORY_COUNT; ++c) {
            for (int32_t b = 0; b < GRID_BUCKET_COUNT; ++b) {
                buckets_.heads[c][b] = GRID_INVALID_IDX;
                bucket_counts_[c][b] = 0;
                bucket_subgrid_[c][b] = -1;
            }
            buckets_.oversized[c] = GRID_INVALID_IDX;
            buckets_.pinned_oob[c] = GRID_INVALID_IDX;
            buckets_.max_extent_xz[c] = 0;
        }
        std::memset(buckets_.cat_mask, 0, sizeof(buckets_.cat_mask));
        for (uint32_t i = 0; i < GRID_MAX_HOT_SUBGRIDS; ++i) {
            sub_grids_[i].in_use = false;
            sub_grids_[i].any_row_mask = 0;
            std::memset(sub_grids_[i].row_mask, 0, sizeof(sub_grids_[i].row_mask));
            for (int32_t s = 0; s < GRID_SUB_COUNT; ++s) sub_grids_[i].heads[s] = GRID_INVALID_IDX;
        }
    }

    int8_t alloc_subgrid() {
        for (uint32_t i = 0; i < GRID_MAX_HOT_SUBGRIDS; ++i) {
            if (!sub_grids_[i].in_use) {
                sub_grids_[i].in_use = true;
                sub_grids_[i].any_row_mask = 0;
                std::memset(sub_grids_[i].row_mask, 0, sizeof(sub_grids_[i].row_mask));
                for (int32_t s = 0; s < GRID_SUB_COUNT; ++s) sub_grids_[i].heads[s] = GRID_INVALID_IDX;
                return static_cast<int8_t>(i);
            }
        }
        return -1;
    }

    void free_subgrid(int8_t sg) {
        if (sg < 0 || sg >= static_cast<int8_t>(GRID_MAX_HOT_SUBGRIDS)) return;
        sub_grids_[sg].in_use = false;
        sub_grids_[sg].any_row_mask = 0;
        std::memset(sub_grids_[sg].row_mask, 0, sizeof(sub_grids_[sg].row_mask));
        for (int32_t s = 0; s < GRID_SUB_COUNT; ++s) sub_grids_[sg].heads[s] = GRID_INVALID_IDX;
    }

    uint16_t compute_sub_bucket(WorldPos pos, uint16_t b) const {
        const int32_t bx = static_cast<int32_t>(b % GRID_DIM);
        const int32_t bz = static_cast<int32_t>(b / GRID_DIM);
        const int64_t lx = pos.x - (grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS);
        const int64_t lz = pos.z - (grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS);
        int32_t sx = static_cast<int32_t>(lx >> 8);
        int32_t sz = static_cast<int32_t>(lz >> 8);
        if (sx < 0) sx = 0; else if (sx >= GRID_SUB_DIM) sx = GRID_SUB_DIM - 1;
        if (sz < 0) sz = 0; else if (sz >= GRID_SUB_DIM) sz = GRID_SUB_DIM - 1;
        return static_cast<uint16_t>((sz << 4) | sx);
    }

    void link_to_subgrid(uint32_t idx, uint8_t sg, uint16_t sb) {
        GridNode& n = nodes_[idx];
        uint32_t& head = sub_grids_[sg].heads[sb];
        n.prev = GRID_INVALID_IDX;
        n.next = head;
        if (head != GRID_INVALID_IDX) nodes_[head].prev = idx;
        head = idx;
        n.sub_bucket = sb;
        const uint32_t sz = static_cast<uint32_t>(sb >> 4);
        const uint32_t sx = static_cast<uint32_t>(sb & 15u);
        sub_grids_[sg].row_mask[sz] |= static_cast<uint16_t>(1u << sx);
        sub_grids_[sg].any_row_mask |= static_cast<uint16_t>(1u << sz);
    }

    void unlink_from_subgrid(uint32_t idx, uint8_t sg) {
        GridNode& n = nodes_[idx];
        const uint16_t sb = n.sub_bucket;
        if (sb >= GRID_SUB_COUNT) return;
        uint32_t& head = sub_grids_[sg].heads[sb];
        if (n.prev != GRID_INVALID_IDX) nodes_[n.prev].next = n.next;
        else head = n.next;
        if (n.next != GRID_INVALID_IDX) nodes_[n.next].prev = n.prev;
        if (head == GRID_INVALID_IDX) {
            const uint32_t sz = static_cast<uint32_t>(sb >> 4);
            const uint32_t sx = static_cast<uint32_t>(sb & 15u);
            sub_grids_[sg].row_mask[sz] &= static_cast<uint16_t>(~(1u << sx));
            if (sub_grids_[sg].row_mask[sz] == 0u) {
                sub_grids_[sg].any_row_mask &= static_cast<uint16_t>(~(1u << sz));
            }
        }
        n.prev = GRID_INVALID_IDX;
        n.next = GRID_INVALID_IDX;
        n.sub_bucket = GRID_SUB_NONE;
    }

    static uint16_t range_mask_16(int32_t lo, int32_t hi) {
        if (lo > hi) return 0u;
        const uint32_t hi_mask = (hi >= 15) ? 0xFFFFu : ((1u << (hi + 1)) - 1u);
        const uint32_t lo_mask = (lo <= 0) ? 0u : ((1u << lo) - 1u);
        return static_cast<uint16_t>(hi_mask & ~lo_mask);
    }

    template <typename Visitor>
    void visit_subgrid_box(uint8_t sg, int32_t bx, int32_t bz,
                           int64_t qx0, int64_t qx1, int64_t qz0, int64_t qz1,
                           Visitor& visit) const {
        const SubGrid& g = sub_grids_[sg];
        if (g.any_row_mask == 0u) return;
        const int64_t b0x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
        const int64_t b0z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
        int64_t sx0 = floor_div(qx0 - b0x, GRID_SUB_UNITS);
        int64_t sx1 = floor_div(qx1 - b0x, GRID_SUB_UNITS);
        int64_t sz0 = floor_div(qz0 - b0z, GRID_SUB_UNITS);
        int64_t sz1 = floor_div(qz1 - b0z, GRID_SUB_UNITS);
        if (sx0 < 0) sx0 = 0; if (sx1 >= GRID_SUB_DIM) sx1 = GRID_SUB_DIM - 1;
        if (sz0 < 0) sz0 = 0; if (sz1 >= GRID_SUB_DIM) sz1 = GRID_SUB_DIM - 1;
        const uint32_t col_mask = range_mask_16(static_cast<int32_t>(sx0), static_cast<int32_t>(sx1));
        uint32_t rows = static_cast<uint32_t>(g.any_row_mask) &
                        range_mask_16(static_cast<int32_t>(sz0), static_cast<int32_t>(sz1));
        while (rows != 0u) {
            const uint32_t sz = detail::ctz16(rows);
            rows &= rows - 1u;
            uint32_t cols = static_cast<uint32_t>(g.row_mask[sz]) & col_mask;
            const uint32_t row_base = sz << 4;
            while (cols != 0u) {
                const uint32_t sx = detail::ctz16(cols);
                cols &= cols - 1u;
                visit(g.heads[row_base | sx]);
            }
        }
    }

    template <typename Visitor>
    void visit_subgrid_radius_rings(uint8_t sg, int32_t bx, int32_t bz,
                                    int64_t cx, int64_t cz, double r2, double max_ext,
                                    int64_t qx0, int64_t qx1, int64_t qz0, int64_t qz1,
                                    bool fast_sub, bool can_prune,
                                    const GridHit* out, uint32_t out_cap, uint32_t& count,
                                    Visitor& visit) const {
        const SubGrid& g = sub_grids_[sg];
        if (g.any_row_mask == 0u) return;
        const int64_t b0x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
        const int64_t b0z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
        int64_t sx0_64 = floor_div(qx0 - b0x, GRID_SUB_UNITS);
        int64_t sx1_64 = floor_div(qx1 - b0x, GRID_SUB_UNITS);
        int64_t sz0_64 = floor_div(qz0 - b0z, GRID_SUB_UNITS);
        int64_t sz1_64 = floor_div(qz1 - b0z, GRID_SUB_UNITS);
        if (sx0_64 < 0) sx0_64 = 0; if (sx1_64 >= GRID_SUB_DIM) sx1_64 = GRID_SUB_DIM - 1;
        if (sz0_64 < 0) sz0_64 = 0; if (sz1_64 >= GRID_SUB_DIM) sz1_64 = GRID_SUB_DIM - 1;
        const int32_t sx0 = static_cast<int32_t>(sx0_64);
        const int32_t sx1 = static_cast<int32_t>(sx1_64);
        const int32_t sz0 = static_cast<int32_t>(sz0_64);
        const int32_t sz1 = static_cast<int32_t>(sz1_64);
        if (sx0 > sx1 || sz0 > sz1) return;

        const double rcx = fast_sub ? static_cast<double>(cx - b0x) : detail::delta_d(cx, b0x);
        const double rcz = fast_sub ? static_cast<double>(cz - b0z) : detail::delta_d(cz, b0z);

        auto try_cell = [&](int32_t sx, int32_t sz) {
            if ((g.row_mask[sz] & static_cast<uint16_t>(1u << sx)) == 0u) return;
            const double cx0 = static_cast<double>(sx * GRID_SUB_UNITS);
            const double cx1 = static_cast<double>((sx + 1) * GRID_SUB_UNITS);
            const double cz0 = static_cast<double>(sz * GRID_SUB_UNITS);
            const double cz1 = static_cast<double>((sz + 1) * GRID_SUB_UNITS);
            const double cdx = (rcx < cx0) ? (cx0 - rcx) : ((rcx > cx1) ? (rcx - cx1) : 0.0);
            const double cdz = (rcz < cz0) ? (cz0 - rcz) : ((rcz > cz1) ? (rcz - cz1) : 0.0);
            if (can_prune && count == out_cap && (cdx * cdx + cdz * cdz) > out[0].metric) return;
            double adx = cdx - max_ext;
            if (adx < 0.0) adx = 0.0;
            double adz = cdz - max_ext;
            if (adz < 0.0) adz = 0.0;
            if (adx * adx + adz * adz <= r2) {
                visit(g.heads[(sz << 4) | sx]);
            }
        };

        int64_t csx64 = floor_div(cx - b0x, GRID_SUB_UNITS);
        int64_t csz64 = floor_div(cz - b0z, GRID_SUB_UNITS);
        if (csx64 < sx0) csx64 = sx0; else if (csx64 > sx1) csx64 = sx1;
        if (csz64 < sz0) csz64 = sz0; else if (csz64 > sz1) csz64 = sz1;
        const int32_t csx = static_cast<int32_t>(csx64);
        const int32_t csz = static_cast<int32_t>(csz64);

        const int32_t max_rx = ((csx - sx0) > (sx1 - csx)) ? (csx - sx0) : (sx1 - csx);
        const int32_t max_rz = ((csz - sz0) > (sz1 - csz)) ? (csz - sz0) : (sz1 - csz);
        const int32_t max_ring = (max_rx > max_rz) ? max_rx : max_rz;

        try_cell(csx, csz);
        for (int32_t ring = 1; ring <= max_ring; ++ring) {
            if (can_prune && count == out_cap && ring >= 2) {
                const double min_r = static_cast<double>((ring - 1) * GRID_SUB_UNITS);
                if (min_r * min_r > out[0].metric) break;
            }
            const int32_t rx0 = (csx - ring > sx0) ? (csx - ring) : sx0;
            const int32_t rx1 = (csx + ring < sx1) ? (csx + ring) : sx1;
            const int32_t rz_top = csz - ring;
            const int32_t rz_bot = csz + ring;
            if (rz_top >= sz0 && (g.any_row_mask & static_cast<uint16_t>(1u << rz_top)) != 0u) {
                uint32_t cols = static_cast<uint32_t>(g.row_mask[rz_top]) & range_mask_16(rx0, rx1);
                while (cols != 0u) {
                    const int32_t sx = static_cast<int32_t>(detail::ctz16(cols));
                    cols &= cols - 1u;
                    try_cell(sx, rz_top);
                }
            }
            if (rz_bot <= sz1 && (g.any_row_mask & static_cast<uint16_t>(1u << rz_bot)) != 0u) {
                uint32_t cols = static_cast<uint32_t>(g.row_mask[rz_bot]) & range_mask_16(rx0, rx1);
                while (cols != 0u) {
                    const int32_t sx = static_cast<int32_t>(detail::ctz16(cols));
                    cols &= cols - 1u;
                    try_cell(sx, rz_bot);
                }
            }
            const int32_t iz0 = (rz_top + 1 > sz0) ? (rz_top + 1) : sz0;
            const int32_t iz1 = (rz_bot - 1 < sz1) ? (rz_bot - 1) : sz1;
            if (iz0 <= iz1) {
                const int32_t lx = csx - ring;
                const int32_t rx = csx + ring;
                uint32_t rows = static_cast<uint32_t>(g.any_row_mask) & range_mask_16(iz0, iz1);
                while (rows != 0u) {
                    const int32_t sz = static_cast<int32_t>(detail::ctz16(rows));
                    rows &= rows - 1u;
                    if (lx >= sx0) try_cell(lx, sz);
                    if (rx <= sx1) try_cell(rx, sz);
                }
            }
        }
    }

    template <typename Visitor>
    void visit_subgrid_radius(uint8_t sg, int32_t bx, int32_t bz,
                              int64_t cx, int64_t cz, double r2, double max_ext,
                              int64_t qx0, int64_t qx1, int64_t qz0, int64_t qz1,
                              Visitor& visit) const {
        const SubGrid& g = sub_grids_[sg];
        if (g.any_row_mask == 0u) return;
        const int64_t b0x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
        const int64_t b0z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
        int64_t sx0 = floor_div(qx0 - b0x, GRID_SUB_UNITS);
        int64_t sx1 = floor_div(qx1 - b0x, GRID_SUB_UNITS);
        int64_t sz0 = floor_div(qz0 - b0z, GRID_SUB_UNITS);
        int64_t sz1 = floor_div(qz1 - b0z, GRID_SUB_UNITS);
        if (sx0 < 0) sx0 = 0; if (sx1 >= GRID_SUB_DIM) sx1 = GRID_SUB_DIM - 1;
        if (sz0 < 0) sz0 = 0; if (sz1 >= GRID_SUB_DIM) sz1 = GRID_SUB_DIM - 1;
        const double rcx = detail::delta_d(cx, b0x);
        const double rcz = detail::delta_d(cz, b0z);
        const uint32_t col_mask = range_mask_16(static_cast<int32_t>(sx0), static_cast<int32_t>(sx1));
        uint32_t rows = static_cast<uint32_t>(g.any_row_mask) &
                        range_mask_16(static_cast<int32_t>(sz0), static_cast<int32_t>(sz1));
        while (rows != 0u) {
            const int32_t sz = static_cast<int32_t>(detail::ctz16(rows));
            rows &= rows - 1u;
            const double z0 = static_cast<double>(sz * GRID_SUB_UNITS) - max_ext;
            const double z1 = static_cast<double>((sz + 1) * GRID_SUB_UNITS) + max_ext;
            const double dz = (rcz < z0) ? (z0 - rcz) : ((rcz > z1) ? (rcz - z1) : 0.0);
            const double dz2 = dz * dz;
            if (dz2 > r2) continue;
            const double rem_x2 = r2 - dz2;
            uint32_t cols = static_cast<uint32_t>(g.row_mask[sz]) & col_mask;
            const uint32_t row_base = static_cast<uint32_t>(sz) << 4;
            while (cols != 0u) {
                const int32_t sx = static_cast<int32_t>(detail::ctz16(cols));
                cols &= cols - 1u;
                const double x0 = static_cast<double>(sx * GRID_SUB_UNITS) - max_ext;
                const double x1 = static_cast<double>((sx + 1) * GRID_SUB_UNITS) + max_ext;
                const double dx = (rcx < x0) ? (x0 - rcx) : ((rcx > x1) ? (rcx - x1) : 0.0);
                if (dx * dx <= rem_x2) {
                    visit(g.heads[row_base | static_cast<uint32_t>(sx)]);
                }
            }
        }
    }

    template <typename Visitor>
    void visit_subgrid_swept(uint8_t sg, int32_t bx, int32_t bz,
                             int64_t ax, int64_t az,
                             const detail::SweptSegmentPrecomp& sp, double pad_d, bool fast_sub,
                             int64_t qx0, int64_t qx1, int64_t qz0, int64_t qz1,
                             bool can_prune, const GridHit* out, uint32_t out_cap, uint32_t& count,
                             Visitor& visit) const {
        const SubGrid& g = sub_grids_[sg];
        if (g.any_row_mask == 0u) return;
        const int64_t b0x = grid_min_.x + static_cast<int64_t>(bx) * GRID_BUCKET_UNITS;
        const int64_t b0z = grid_min_.z + static_cast<int64_t>(bz) * GRID_BUCKET_UNITS;
        int64_t sx0_64 = floor_div(qx0 - b0x, GRID_SUB_UNITS);
        int64_t sx1_64 = floor_div(qx1 - b0x, GRID_SUB_UNITS);
        int64_t sz0_64 = floor_div(qz0 - b0z, GRID_SUB_UNITS);
        int64_t sz1_64 = floor_div(qz1 - b0z, GRID_SUB_UNITS);
        if (sx0_64 < 0) sx0_64 = 0; if (sx1_64 >= GRID_SUB_DIM) sx1_64 = GRID_SUB_DIM - 1;
        if (sz0_64 < 0) sz0_64 = 0; if (sz1_64 >= GRID_SUB_DIM) sz1_64 = GRID_SUB_DIM - 1;
        const int32_t sx0 = static_cast<int32_t>(sx0_64);
        const int32_t sx1 = static_cast<int32_t>(sx1_64);
        const int32_t sz0 = static_cast<int32_t>(sz0_64);
        const int32_t sz1 = static_cast<int32_t>(sz1_64);
        if (sx0 > sx1 || sz0 > sz1) return;

        const double base_x = (fast_sub ? static_cast<double>(b0x - ax) : detail::delta_d(b0x, ax)) - pad_d;
        const double base_z = (fast_sub ? static_cast<double>(b0z - az) : detail::delta_d(b0z, az)) - pad_d;
        const double span_w = static_cast<double>(GRID_SUB_UNITS) + 2.0 * pad_d;
        const int32_t z_step = (sp.seg_dz < 0.0) ? -1 : 1;
        const int32_t x_step = (sp.seg_dx < 0.0) ? -1 : 1;
        const int32_t z_start = (z_step > 0) ? sz0 : sz1;
        const int32_t z_end   = (z_step > 0) ? (sz1 + 1) : (sz0 - 1);
        const int32_t x_start = (x_step > 0) ? sx0 : sx1;
        const int32_t x_end   = (x_step > 0) ? (sx1 + 1) : (sx0 - 1);
        const uint16_t col_mask = range_mask_16(sx0, sx1);

        for (int32_t sz = z_start; sz != z_end; sz += z_step) {
            const uint16_t row_bits = static_cast<uint16_t>(g.row_mask[sz] & col_mask);
            if (row_bits == 0u) continue;
            const double smin_z = base_z + static_cast<double>(sz * GRID_SUB_UNITS);
            const double smax_z = smin_z + span_w;
            const int32_t row_base = sz << 4;
            for (int32_t sx = x_start; sx != x_end; sx += x_step) {
                if ((row_bits & static_cast<uint16_t>(1u << sx)) == 0u) continue;
                const double smin_x = base_x + static_cast<double>(sx * GRID_SUB_UNITS);
                const double smax_x = smin_x + span_w;
                double st0 = 0.0;
                if (!detail::segment_intersects_aabb_2d_fast(sp, smin_x, smax_x, smin_z, smax_z, &st0)) {
                    continue;
                }
                if (can_prune && count == out_cap && st0 > out[0].metric + 1e-9) {
                    continue;
                }
                visit(g.heads[row_base | sx]);
            }
        }
    }

    uint16_t classify_bucket(WorldPos pos, int32_t half_x, int32_t half_z, bool always_q) const {
        int64_t rx = 0, rz = 0;
        if (!checked_sub_i64(pos.x, grid_min_.x, &rx) ||
            !checked_sub_i64(pos.z, grid_min_.z, &rz)) {
            return always_q ? GRID_BUCKET_PINNED_OOB : GRID_BUCKET_NONE;
        }
        const int64_t hx = static_cast<int64_t>(half_x);
        const int64_t hz = static_cast<int64_t>(half_z);
        if (rx < -hx || rx >= GRID_SPAN_UNITS + hx ||
            rz < -hz || rz >= GRID_SPAN_UNITS + hz) {
            return always_q ? GRID_BUCKET_PINNED_OOB : GRID_BUCKET_NONE;
        }
        if (hx == 0 && (rx < 0 || rx >= GRID_SPAN_UNITS)) {
            return always_q ? GRID_BUCKET_PINNED_OOB : GRID_BUCKET_NONE;
        }
        if (hz == 0 && (rz < 0 || rz >= GRID_SPAN_UNITS)) {
            return always_q ? GRID_BUCKET_PINNED_OOB : GRID_BUCKET_NONE;
        }
        const int64_t bx = floor_div(rx, GRID_BUCKET_UNITS);
        const int64_t bz = floor_div(rz, GRID_BUCKET_UNITS);
        if (bx >= 0 && bx < GRID_DIM && bz >= 0 && bz < GRID_DIM &&
            half_x <= GRID_BUCKET_UNITS && half_z <= GRID_BUCKET_UNITS) {
            return static_cast<uint16_t>(bz * GRID_DIM + bx);
        }
        return GRID_BUCKET_OVERSIZED;
    }

    bool bucket_range_for_box(int64_t qx0, int64_t qx1, int64_t qz0, int64_t qz1,
                              int32_t& out_bx0, int32_t& out_bx1,
                              int32_t& out_bz0, int32_t& out_bz1) const {
        const int64_t gx0 = grid_min_.x;
        const int64_t gx1 = detail::sat_add_i64(grid_min_.x, GRID_SPAN_UNITS);
        const int64_t gz0 = grid_min_.z;
        const int64_t gz1 = detail::sat_add_i64(grid_min_.z, GRID_SPAN_UNITS);
        if (qx1 < gx0 || qx0 >= gx1 || qz1 < gz0 || qz0 >= gz1) return false;
        if (qx0 < gx0) qx0 = gx0;
        if (qx1 >= gx1) qx1 = gx1 - 1;
        if (qz0 < gz0) qz0 = gz0;
        if (qz1 >= gz1) qz1 = gz1 - 1;
        const int64_t bx0 = floor_div(qx0 - gx0, GRID_BUCKET_UNITS);
        const int64_t bx1 = floor_div(qx1 - gx0, GRID_BUCKET_UNITS);
        const int64_t bz0 = floor_div(qz0 - gz0, GRID_BUCKET_UNITS);
        const int64_t bz1 = floor_div(qz1 - gz0, GRID_BUCKET_UNITS);
        if (bx0 > bx1 || bz0 > bz1) return false;
        out_bx0 = static_cast<int32_t>(bx0 < 0 ? 0 : (bx0 >= GRID_DIM ? GRID_DIM - 1 : bx0));
        out_bx1 = static_cast<int32_t>(bx1 < 0 ? 0 : (bx1 >= GRID_DIM ? GRID_DIM - 1 : bx1));
        out_bz0 = static_cast<int32_t>(bz0 < 0 ? 0 : (bz0 >= GRID_DIM ? GRID_DIM - 1 : bz0));
        out_bz1 = static_cast<int32_t>(bz1 < 0 ? 0 : (bz1 >= GRID_DIM ? GRID_DIM - 1 : bz1));
        return out_bx0 <= out_bx1 && out_bz0 <= out_bz1;
    }

    // Zero-tombstone open-addressed hash table for out-of-window nodes (Knuth Algorithm R delete).
    void oob_grow(size_t new_cap) {
        new_cap = next_pow2(new_cap);
        if (new_cap <= oob_cells_.size()) return;
        std::vector<OobCell> next(new_cap);
        const size_t mask = new_cap - 1;
        size_t count = 0;
        for (const auto& c : oob_cells_) {
            if (!c.occupied) continue;
            size_t slot = static_cast<size_t>(cell_id(c.key)) & mask;
            while (next[slot].occupied) slot = (slot + 1) & mask;
            next[slot] = c;
            ++count;
        }
        oob_cells_.swap(next);
        oob_cell_count_ = count;
    }

    OobCell* oob_find(CellKey k) {
        if (oob_cells_.empty()) return nullptr;
        const size_t mask = oob_cells_.size() - 1;
        size_t slot = static_cast<size_t>(cell_id(k)) & mask;
        for (;;) {
            if (!oob_cells_[slot].occupied) return nullptr;
            if (oob_cells_[slot].key == k) return &oob_cells_[slot];
            slot = (slot + 1) & mask;
        }
    }

    OobCell& oob_get_or_create(CellKey k) {
        if ((oob_cell_count_ + 1) * 10 >= oob_cells_.size() * 6) {
            oob_grow(oob_cells_.size() * 2);
        }
        const size_t mask = oob_cells_.size() - 1;
        size_t slot = static_cast<size_t>(cell_id(k)) & mask;
        for (;;) {
            if (!oob_cells_[slot].occupied) {
                oob_cells_[slot] = OobCell{k, GRID_INVALID_IDX, true};
                ++oob_cell_count_;
                return oob_cells_[slot];
            }
            if (oob_cells_[slot].key == k) return oob_cells_[slot];
            slot = (slot + 1) & mask;
        }
    }

    void oob_erase_key(CellKey k) {
        if (oob_cells_.empty()) return;
        const size_t mask = oob_cells_.size() - 1;
        size_t i = static_cast<size_t>(cell_id(k)) & mask;
        while (oob_cells_[i].occupied && !(oob_cells_[i].key == k)) {
            i = (i + 1) & mask;
        }
        if (!oob_cells_[i].occupied) return;
        size_t hole = i;
        size_t cur = (hole + 1) & mask;
        while (oob_cells_[cur].occupied) {
            const size_t home = static_cast<size_t>(cell_id(oob_cells_[cur].key)) & mask;
            const bool wraps_ok = (hole < cur) ? (home <= hole || home > cur)
                                               : (home <= hole && home > cur);
            if (wraps_ok) {
                oob_cells_[hole] = oob_cells_[cur];
                hole = cur;
            }
            cur = (cur + 1) & mask;
        }
        oob_cells_[hole] = OobCell{};
        if (oob_cell_count_ > 0) --oob_cell_count_;
    }

    void oob_link(uint32_t idx, CellKey ck) {
        GridNode& n = nodes_[idx];
        OobCell& cell = oob_get_or_create(ck);
        n.oob_cell = ck;
        n.prev = GRID_INVALID_IDX;
        n.next = cell.head;
        if (cell.head != GRID_INVALID_IDX) nodes_[cell.head].prev = idx;
        cell.head = idx;
        if (ck.layer == 1) {
            ++oob_macro_nodes_;
            const int32_t ext = (n.half_x > n.half_z) ? n.half_x : n.half_z;
            if (ext > max_oob_macro_ext_) max_oob_macro_ext_ = ext;
        } else {
            ++oob_normal_nodes_;
        }
    }

    void oob_unlink(uint32_t idx) {
        GridNode& n = nodes_[idx];
        OobCell* cell = oob_find(n.oob_cell);
        if (cell) {
            if (n.prev != GRID_INVALID_IDX) nodes_[n.prev].next = n.next;
            else cell->head = n.next;
            if (n.next != GRID_INVALID_IDX) nodes_[n.next].prev = n.prev;
            if (cell->head == GRID_INVALID_IDX) {
                oob_erase_key(n.oob_cell);
            }
            if (n.oob_cell.layer == 1) {
                if (oob_macro_nodes_ > 0) --oob_macro_nodes_;
                if (oob_macro_nodes_ == 0) max_oob_macro_ext_ = 0;
            } else {
                if (oob_normal_nodes_ > 0) --oob_normal_nodes_;
            }
        }
        n.prev = GRID_INVALID_IDX;
        n.next = GRID_INVALID_IDX;
    }

    void dense_add(std::vector<uint32_t>& vec, uint32_t idx) {
        nodes_[idx].indexed_pos = static_cast<uint32_t>(vec.size());
        vec.push_back(idx);
    }

    void dense_remove(std::vector<uint32_t>& vec, uint32_t idx) {
        const uint32_t pos = nodes_[idx].indexed_pos;
        if (pos == GRID_INVALID_IDX || pos >= vec.size()) return;
        const uint32_t last = vec.back();
        vec[pos] = last;
        nodes_[last].indexed_pos = pos;
        vec.pop_back();
        nodes_[idx].indexed_pos = GRID_INVALID_IDX;
    }

    void place_node(uint32_t idx) {
        GridNode& n = nodes_[idx];
        const uint16_t b = classify_bucket(n.pos, n.half_x, n.half_z, n.always_queryable != 0);
        n.bucket = b;
        n.sub_bucket = 0xFFu;
        const uint8_t c = n.category;

        if (b == GRID_BUCKET_NONE) {
            const int32_t ext = (n.half_x > n.half_z) ? n.half_x : n.half_z;
            if (ext > GRID_MACRO_MAX_EXTENT) {
                dense_add(oob_oversized_nodes_, idx);
            } else if (ext > CELL_UNITS) {
                oob_link(idx, macro_cell_of(n.pos));
            } else {
                oob_link(idx, cell_of(n.pos, 0));
            }
            return;
        }
        if (b == GRID_BUCKET_PINNED_OOB) {
            uint32_t& head = buckets_.pinned_oob[c];
            n.prev = GRID_INVALID_IDX;
            n.next = head;
            if (head != GRID_INVALID_IDX) nodes_[head].prev = idx;
            head = idx;
            dense_add(pinned_oob_nodes_, idx);
            return;
        }
        if (b == GRID_BUCKET_OVERSIZED) {
            uint32_t& head = buckets_.oversized[c];
            n.prev = GRID_INVALID_IDX;
            n.next = head;
            if (head != GRID_INVALID_IDX) nodes_[head].prev = idx;
            head = idx;
            dense_add(indexed_nodes_, idx);
            ++indexed_count_;
            return;
        }

        // Regular 4x4-block bucket (with automatic 4x4 1x1-block subdivision when crowded).
        buckets_.cat_mask[b] |= static_cast<uint8_t>(1u << c);
        const int32_t ext = (n.half_x > n.half_z) ? n.half_x : n.half_z;
        if (ext > buckets_.max_extent_xz[c]) buckets_.max_extent_xz[c] = ext;

        uint32_t& cnt = bucket_counts_[c][b];
        int8_t sg = bucket_subgrid_[c][b];
        if (sg < 0 && cnt >= GRID_SUBDIVIDE_AT) {
            sg = alloc_subgrid();
            if (sg >= 0) {
                bucket_subgrid_[c][b] = sg;
                uint32_t cur = buckets_.heads[c][b];
                buckets_.heads[c][b] = GRID_INVALID_IDX;
                while (cur != GRID_INVALID_IDX) {
                    const uint32_t nxt = nodes_[cur].next;
                    link_to_subgrid(cur, static_cast<uint8_t>(sg), compute_sub_bucket(nodes_[cur].pos, b));
                    cur = nxt;
                }
            }
        }
        if (sg >= 0) {
            link_to_subgrid(idx, static_cast<uint8_t>(sg), compute_sub_bucket(n.pos, b));
        } else {
            uint32_t& head = buckets_.heads[c][b];
            n.prev = GRID_INVALID_IDX;
            n.next = head;
            if (head != GRID_INVALID_IDX) nodes_[head].prev = idx;
            head = idx;
        }
        ++cnt;
        dense_add(indexed_nodes_, idx);
        ++indexed_count_;
    }

    void unplace_node(uint32_t idx) {
        GridNode& n = nodes_[idx];
        const uint16_t b = n.bucket;
        const uint8_t c = n.category;

        if (b == GRID_BUCKET_NONE) {
            if (n.indexed_pos != GRID_INVALID_IDX) {
                dense_remove(oob_oversized_nodes_, idx);
            } else {
                oob_unlink(idx);
            }
            return;
        }
        if (b == GRID_BUCKET_PINNED_OOB) {
            uint32_t& head = buckets_.pinned_oob[c];
            if (n.prev != GRID_INVALID_IDX) nodes_[n.prev].next = n.next;
            else head = n.next;
            if (n.next != GRID_INVALID_IDX) nodes_[n.next].prev = n.prev;
            n.prev = GRID_INVALID_IDX;
            n.next = GRID_INVALID_IDX;
            n.bucket = GRID_BUCKET_NONE;
            dense_remove(pinned_oob_nodes_, idx);
            return;
        }
        if (b == GRID_BUCKET_OVERSIZED) {
            uint32_t& head = buckets_.oversized[c];
            if (n.prev != GRID_INVALID_IDX) nodes_[n.prev].next = n.next;
            else head = n.next;
            if (n.next != GRID_INVALID_IDX) nodes_[n.next].prev = n.prev;
            n.prev = GRID_INVALID_IDX;
            n.next = GRID_INVALID_IDX;
            n.bucket = GRID_BUCKET_NONE;
            dense_remove(indexed_nodes_, idx);
            if (indexed_count_ > 0) --indexed_count_;
            return;
        }

        const int8_t sg = bucket_subgrid_[c][b];
        if (sg >= 0) {
            unlink_from_subgrid(idx, static_cast<uint8_t>(sg));
        } else {
            uint32_t& head = buckets_.heads[c][b];
            if (n.prev != GRID_INVALID_IDX) nodes_[n.prev].next = n.next;
            else head = n.next;
            if (n.next != GRID_INVALID_IDX) nodes_[n.next].prev = n.prev;
            n.prev = GRID_INVALID_IDX;
            n.next = GRID_INVALID_IDX;
        }
        if (bucket_counts_[c][b] > 0) --bucket_counts_[c][b];
        if (bucket_counts_[c][b] == 0) {
            buckets_.cat_mask[b] &= static_cast<uint8_t>(~(1u << c));
            if (sg >= 0) {
                free_subgrid(sg);
                bucket_subgrid_[c][b] = -1;
            }
        }
        n.bucket = GRID_BUCKET_NONE;
        n.sub_bucket = GRID_SUB_NONE;
        dense_remove(indexed_nodes_, idx);
        if (indexed_count_ > 0) --indexed_count_;
    }

    // Rebalance active buckets after a window shift in O(indexed_count + window_cells) time
    // without ever scanning distant unindexed nodes!
    void rebalance_window() {
        // Detach currently indexed and pinned_oob nodes into a reusable scratch list.
        rebalance_scratch_.clear();
        rebalance_scratch_.insert(rebalance_scratch_.end(), indexed_nodes_.begin(), indexed_nodes_.end());
        rebalance_scratch_.insert(rebalance_scratch_.end(), pinned_oob_nodes_.begin(), pinned_oob_nodes_.end());

        for (uint32_t idx : rebalance_scratch_) {
            GridNode& n = nodes_[idx];
            n.prev = GRID_INVALID_IDX;
            n.next = GRID_INVALID_IDX;
            n.indexed_pos = GRID_INVALID_IDX;
            n.bucket = GRID_BUCKET_NONE;
            n.sub_bucket = GRID_SUB_NONE;
        }
        indexed_nodes_.clear();
        pinned_oob_nodes_.clear();
        indexed_count_ = 0;
        reset_buckets();

        // Pull any out-of-window nodes from normal cells overlapping the new 96x96-block window (+1 cell margin).
        if (oob_normal_nodes_ > 0) {
            const WorldPos hi = grid_max();
            const CellKey c0 = cell_of(WorldPos{detail::sat_sub_i64(grid_min_.x, CELL_UNITS), 0,
                                                detail::sat_sub_i64(grid_min_.z, CELL_UNITS)}, 0);
            const CellKey c1 = cell_of(WorldPos{detail::sat_add_i64(hi.x, CELL_UNITS), 0,
                                                detail::sat_add_i64(hi.z, CELL_UNITS)}, 0);
            for (int32_t cz = c0.cz; cz <= c1.cz; ++cz) {
                for (int32_t cx = c0.cx; cx <= c1.cx; ++cx) {
                    OobCell* cell = oob_find(CellKey{cx, cz, 0});
                    if (!cell) continue;
                    uint32_t cur = cell->head;
                    while (cur != GRID_INVALID_IDX) {
                        const uint32_t nxt = nodes_[cur].next;
                        const GridNode& n = nodes_[cur];
                        if (classify_bucket(n.pos, n.half_x, n.half_z, n.always_queryable != 0) != GRID_BUCKET_NONE) {
                            oob_unlink(cur);
                            rebalance_scratch_.push_back(cur);
                        }
                        cur = nxt;
                    }
                }
            }
        }

        // Pull any oversized out-of-window nodes stored in 64-block macro-cells overlapping the window.
        if (oob_macro_nodes_ > 0) {
            const WorldPos hi = grid_max();
            const int64_t pad = static_cast<int64_t>(max_oob_macro_ext_);
            const CellKey m0 = macro_cell_of(WorldPos{detail::sat_sub_i64(grid_min_.x, pad), 0,
                                                      detail::sat_sub_i64(grid_min_.z, pad)});
            const CellKey m1 = macro_cell_of(WorldPos{detail::sat_add_i64(hi.x, pad), 0,
                                                      detail::sat_add_i64(hi.z, pad)});
            for (int32_t mz = m0.cz; mz <= m1.cz; ++mz) {
                for (int32_t mx = m0.cx; mx <= m1.cx; ++mx) {
                    OobCell* cell = oob_find(CellKey{mx, mz, 1});
                    if (!cell) continue;
                    uint32_t cur = cell->head;
                    while (cur != GRID_INVALID_IDX) {
                        const uint32_t nxt = nodes_[cur].next;
                        const GridNode& n = nodes_[cur];
                        if (classify_bucket(n.pos, n.half_x, n.half_z, n.always_queryable != 0) != GRID_BUCKET_NONE) {
                            oob_unlink(cur);
                            rebalance_scratch_.push_back(cur);
                        }
                        cur = nxt;
                    }
                }
            }
        }

        for (size_t i = 0; i < oob_oversized_nodes_.size();) {
            const uint32_t idx = oob_oversized_nodes_[i];
            const GridNode& n = nodes_[idx];
            if (classify_bucket(n.pos, n.half_x, n.half_z, n.always_queryable != 0) != GRID_BUCKET_NONE) {
                dense_remove(oob_oversized_nodes_, idx);
                rebalance_scratch_.push_back(idx);
            } else {
                ++i;
            }
        }

        for (uint32_t idx : rebalance_scratch_) {
            if (nodes_[idx].alive) place_node(idx);
        }
    }

    SpatialGridBuckets     buckets_{};
    uint32_t               bucket_counts_[GRID_CATEGORY_COUNT][GRID_BUCKET_COUNT]{};
    int8_t                 bucket_subgrid_[GRID_CATEGORY_COUNT][GRID_BUCKET_COUNT]{};
    SubGrid                sub_grids_[GRID_MAX_HOT_SUBGRIDS]{};
    WorldPos               grid_min_{};
    std::vector<GridNode>  nodes_;
    std::vector<uint32_t>  free_list_;
    std::vector<uint32_t>  indexed_nodes_;
    std::vector<uint32_t>  pinned_oob_nodes_;
    std::vector<uint32_t>  oob_oversized_nodes_;
    std::vector<uint32_t>  rebalance_scratch_;
    std::vector<OobCell>   oob_cells_;
    size_t                 oob_cell_count_    = 0;
    size_t                 oob_normal_nodes_  = 0;
    size_t                 oob_macro_nodes_   = 0;
    int32_t                max_oob_macro_ext_ = 0;
    uint32_t               next_gen_          = 1u;
    uint32_t               alive_count_       = 0;
    uint32_t               indexed_count_     = 0;
};

}  // namespace scale
}  // namespace trmod
