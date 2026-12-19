// Pure C++ lock-safe snapshots, distance LOD selector, 32-bone pose cache, map pins, and camera FX channel.
// Header-only inline channels so offline tests (map_test, camera_test, etc.) link without vehicle_rt.cpp.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace trmod { namespace veh_rt {

constexpr int   kRenderMaxCars          = 64;
constexpr int   kDefaultMaxHdCars       = 6;
constexpr float kDefaultHdMaxDistBlocks = 42.0f;
constexpr float kDefaultCullDistBlocks  = 120.0f;

constexpr int kMaxFxBillboards = 256;
constexpr int kMaxFxSkids      = 192;
constexpr int kMaxFxPetrol     = 32;
constexpr int kMaxMapPins      = 16;

enum class VehicleLod : uint8_t { Hd = 0, Classic = 1, Culled = 2 };

struct LodConfig {
    int   max_hd_cars       = kDefaultMaxHdCars;
    float hd_max_dist_blk   = kDefaultHdMaxDistBlocks;
    float cull_dist_blk     = kDefaultCullDistBlocks;
};

struct LodCandidate {
    int        index      = -1;
    float      dist_blk   = 0.0f;
    bool       in_view    = true;
    bool       in_frustum = true;
    bool       is_player  = false;
    bool       is_wreck   = false;
    bool       burning    = false;
    bool       has_hd     = true;
    VehicleLod chosen     = VehicleLod::Culled;
};

struct LodCounts {
    int hd      = 0;
    int classic = 0;
    int culled  = 0;
    int wrecks  = 0;
};

// Deterministic distance LOD classifier:
// - Cars past cull_dist_blk (120 blk) or !in_view are Culled.
// - Nearest <= max_hd_cars (default 6) in-frustum visible cars within hd_max_dist_blk get Hd (player car prioritized).
// - Off-frustum cars inside cull_dist_blk never steal HD slots; they fall back to Classic.
// - A burning wreck in view counts as 1 car toward the HD cap.
// - Remaining visible cars inside cull_dist_blk fall back to Classic.
inline LodCounts select_vehicle_lods(LodCandidate* list, int count, const LodConfig& cfg) {
    LodCounts out{};
    if (!list || count <= 0) return out;
    const int cap = (cfg.max_hd_cars < 0) ? 0 : cfg.max_hd_cars;
    int order[kRenderMaxCars];
    const int n = (count > kRenderMaxCars) ? kRenderMaxCars : count;
    for (int i = 0; i < n; ++i) {
        list[i].chosen = VehicleLod::Culled;
        order[i] = i;
    }
    std::sort(order, order + n, [&](int a, int b) {
        const LodCandidate& ca = list[a];
        const LodCandidate& cb = list[b];
        if (ca.is_player != cb.is_player) return ca.is_player;
        if (ca.in_frustum != cb.in_frustum) return ca.in_frustum;
        if (ca.dist_blk != cb.dist_blk) return ca.dist_blk < cb.dist_blk;
        return ca.index < cb.index;
    });
    int hd_used = 0;
    for (int k = 0; k < n; ++k) {
        LodCandidate& c = list[order[k]];
        if (!c.in_view || c.dist_blk > cfg.cull_dist_blk) {
            c.chosen = VehicleLod::Culled;
            ++out.culled;
            continue;
        }
        const bool hd_ok = c.has_hd &&
                           (c.is_player || (c.in_frustum && c.dist_blk <= cfg.hd_max_dist_blk)) &&
                           hd_used < cap;
        if (hd_ok) {
            c.chosen = VehicleLod::Hd;
            ++hd_used;
            ++out.hd;
        } else {
            c.chosen = VehicleLod::Classic;
            ++out.classic;
        }
        if (c.is_wreck) ++out.wrecks;
    }
    return out;
}

// Per-frame atomic LOD counters read by [rock] profile=1 in src/rock.cpp.
// Counts each unique vehicle (by TR1 item index 0..255) at most once per render frame so
// multi-pass draws (e.g. reflection/portal/main passes) never inflate hd/classic/culled counts,
// and enforces the hard per-frame max_hd_cars cap via try_claim_hd_slot().
struct VehicleLodStats {
    std::atomic<uint32_t> frame_hd{0};
    std::atomic<uint32_t> frame_classic{0};
    std::atomic<uint32_t> frame_culled{0};
    std::atomic<uint32_t> frame_wrecks{0};
    std::atomic<uint32_t> sum_hd{0};
    std::atomic<uint32_t> sum_classic{0};
    std::atomic<uint32_t> sum_culled{0};
    std::atomic<uint32_t> sum_wrecks{0};
    std::atomic<uint32_t> frames{0};

    std::atomic<uint64_t> seen_hd[4]      = {{0}, {0}, {0}, {0}};
    std::atomic<uint64_t> seen_classic[4] = {{0}, {0}, {0}, {0}};
    std::atomic<uint64_t> seen_culled[4]  = {{0}, {0}, {0}, {0}};
    std::atomic<uint64_t> seen_wreck[4]   = {{0}, {0}, {0}, {0}};

    void clear_frame_masks() {
        for (int i = 0; i < 4; ++i) {
            seen_hd[i].store(0ull, std::memory_order_relaxed);
            seen_classic[i].store(0ull, std::memory_order_relaxed);
            seen_culled[i].store(0ull, std::memory_order_relaxed);
            seen_wreck[i].store(0ull, std::memory_order_relaxed);
        }
        frame_hd.store(0u, std::memory_order_relaxed);
        frame_classic.store(0u, std::memory_order_relaxed);
        frame_culled.store(0u, std::memory_order_relaxed);
        frame_wrecks.store(0u, std::memory_order_relaxed);
    }

    // Hard per-frame HD cap guard: allows repeated passes of the same <= max_hd_cars items
    // in a render frame while downgrading any (max_hd_cars + 1)th distinct item to Classic.
    bool try_claim_hd_slot(int item_idx, int max_hd_cars) {
        if (max_hd_cars <= 0 || item_idx < 0 || item_idx >= 256) return false;
        const int w = item_idx >> 6;
        const uint64_t bit = 1ull << (item_idx & 63);
        if ((seen_hd[w].load(std::memory_order_relaxed) & bit) != 0ull) {
            return true; // already claimed in an earlier pass this frame
        }
        uint32_t cur = frame_hd.load(std::memory_order_relaxed);
        while (cur < static_cast<uint32_t>(max_hd_cars)) {
            if (frame_hd.compare_exchange_weak(cur, cur + 1u, std::memory_order_relaxed)) {
                const uint64_t prev = seen_hd[w].fetch_or(bit, std::memory_order_relaxed);
                if ((prev & bit) == 0ull) {
                    sum_hd.fetch_add(1u, std::memory_order_relaxed);
                } else {
                    frame_hd.fetch_sub(1u, std::memory_order_relaxed);
                }
                return true;
            }
        }
        return false;
    }

    // Deduplicated per-car draw accounting (counts each unique item_idx at most once per frame).
    void record_draw(int item_idx, VehicleLod lod, bool is_wreck) {
        if (item_idx < 0 || item_idx >= 256) {
            record_draw(lod, is_wreck);
            return;
        }
        const int w = item_idx >> 6;
        const uint64_t bit = 1ull << (item_idx & 63);
        if (lod == VehicleLod::Hd) {
            const uint64_t prev = seen_hd[w].fetch_or(bit, std::memory_order_relaxed);
            if ((prev & bit) == 0ull) {
                frame_hd.fetch_add(1u, std::memory_order_relaxed);
                sum_hd.fetch_add(1u, std::memory_order_relaxed);
            }
        } else if (lod == VehicleLod::Classic) {
            if ((seen_hd[w].load(std::memory_order_relaxed) & bit) == 0ull) {
                const uint64_t prev = seen_classic[w].fetch_or(bit, std::memory_order_relaxed);
                if ((prev & bit) == 0ull) {
                    frame_classic.fetch_add(1u, std::memory_order_relaxed);
                    sum_classic.fetch_add(1u, std::memory_order_relaxed);
                }
            }
        } else {
            if ((seen_hd[w].load(std::memory_order_relaxed) & bit) == 0ull &&
                (seen_classic[w].load(std::memory_order_relaxed) & bit) == 0ull) {
                const uint64_t prev = seen_culled[w].fetch_or(bit, std::memory_order_relaxed);
                if ((prev & bit) == 0ull) {
                    frame_culled.fetch_add(1u, std::memory_order_relaxed);
                    sum_culled.fetch_add(1u, std::memory_order_relaxed);
                }
            }
        }
        if (is_wreck && lod != VehicleLod::Culled) {
            const uint64_t prev = seen_wreck[w].fetch_or(bit, std::memory_order_relaxed);
            if ((prev & bit) == 0ull) {
                frame_wrecks.fetch_add(1u, std::memory_order_relaxed);
                sum_wrecks.fetch_add(1u, std::memory_order_relaxed);
            }
        }
    }

    void record_draw(VehicleLod lod, bool is_wreck) {
        if (lod == VehicleLod::Hd) {
            frame_hd.fetch_add(1u, std::memory_order_relaxed);
            sum_hd.fetch_add(1u, std::memory_order_relaxed);
        } else if (lod == VehicleLod::Classic) {
            frame_classic.fetch_add(1u, std::memory_order_relaxed);
            sum_classic.fetch_add(1u, std::memory_order_relaxed);
        } else {
            frame_culled.fetch_add(1u, std::memory_order_relaxed);
            sum_culled.fetch_add(1u, std::memory_order_relaxed);
        }
        if (is_wreck && lod != VehicleLod::Culled) {
            frame_wrecks.fetch_add(1u, std::memory_order_relaxed);
            sum_wrecks.fetch_add(1u, std::memory_order_relaxed);
        }
    }

    void on_render_frame() {
        clear_frame_masks();
        frames.fetch_add(1u, std::memory_order_relaxed);
    }

    void record(const LodCounts& c) {
        frame_hd.store(static_cast<uint32_t>(c.hd), std::memory_order_relaxed);
        frame_classic.store(static_cast<uint32_t>(c.classic), std::memory_order_relaxed);
        frame_culled.store(static_cast<uint32_t>(c.culled), std::memory_order_relaxed);
        frame_wrecks.store(static_cast<uint32_t>(c.wrecks), std::memory_order_relaxed);
        sum_hd.fetch_add(static_cast<uint32_t>(c.hd), std::memory_order_relaxed);
        sum_classic.fetch_add(static_cast<uint32_t>(c.classic), std::memory_order_relaxed);
        sum_culled.fetch_add(static_cast<uint32_t>(c.culled), std::memory_order_relaxed);
        sum_wrecks.fetch_add(static_cast<uint32_t>(c.wrecks), std::memory_order_relaxed);
        frames.fetch_add(1u, std::memory_order_relaxed);
    }

    void reset_window(uint32_t* out_hd, uint32_t* out_classic, uint32_t* out_culled,
                      uint32_t* out_wrecks, uint32_t* out_frames) {
        if (out_hd) *out_hd = sum_hd.exchange(0u, std::memory_order_relaxed);
        if (out_classic) *out_classic = sum_classic.exchange(0u, std::memory_order_relaxed);
        if (out_culled) *out_culled = sum_culled.exchange(0u, std::memory_order_relaxed);
        if (out_wrecks) *out_wrecks = sum_wrecks.exchange(0u, std::memory_order_relaxed);
        if (out_frames) *out_frames = frames.exchange(0u, std::memory_order_relaxed);
    }
};

inline VehicleLodStats& lod_stats() {
    static VehicleLodStats s;
    return s;
}

// Dedicated 32-bone packed TR1 frame scratch buffer (148 B x 2 duplicate frames = 296 B).
struct VehiclePoseCache {
    static constexpr int kMaxBones   = 32;
    static constexpr int kHeaderSize = 20;
    static constexpr int kFrameBytes = kHeaderSize + 4 * kMaxBones; // 148 B
    static constexpr int kBufBytes   = kFrameBytes * 2;             // 296 B

    uint8_t buf[kBufBytes] = {};
    int     bone_count = 0;

    static uint32_t pack10(float rad) {
        constexpr float kPi = 3.14159265358979323846f;
        const int v = static_cast<int>(std::lround(rad * (512.0f / kPi)));
        return static_cast<uint32_t>(v) & 1023u;
    }

    static uint32_t pack_euler(float rx, float ry, float rz) {
        return (pack10(rx) << 20) | (pack10(ry) << 10) | pack10(rz);
    }

    bool reset(int n_bones, const uint8_t* template_frame = nullptr) {
        if (n_bones < 1 || n_bones > kMaxBones) {
            bone_count = 0;
            return false;
        }
        bone_count = n_bones;
        const int fbytes = frame_bytes();
        std::memset(buf, 0, sizeof(buf));
        if (template_frame) {
            std::memcpy(buf, template_frame, static_cast<size_t>(fbytes));
        }
        const int16_t nb = static_cast<int16_t>(bone_count);
        std::memcpy(buf + 18, &nb, sizeof(nb));
        return true;
    }

    int frame_bytes() const { return kHeaderSize + 4 * bone_count; }

    bool set_bone_rot(int bone, float rx, float ry, float rz) {
        if (bone < 0 || bone >= bone_count || bone >= kMaxBones) return false;
        const uint32_t packed = pack_euler(rx, ry, rz);
        std::memcpy(buf + kHeaderSize + 4 * bone, &packed, sizeof(packed));
        return true;
    }

    bool set_bone_packed(int bone, uint32_t packed) {
        if (bone < 0 || bone >= bone_count || bone >= kMaxBones) return false;
        std::memcpy(buf + kHeaderSize + 4 * bone, &packed, sizeof(packed));
        return true;
    }

    uint32_t get_bone_packed(int bone) const {
        if (bone < 0 || bone >= bone_count || bone >= kMaxBones) return 0u;
        uint32_t v = 0;
        std::memcpy(&v, buf + kHeaderSize + 4 * bone, sizeof(v));
        return v;
    }

    void commit_duplicate() {
        const int fb = frame_bytes();
        if (fb >= kHeaderSize && fb * 2 <= kBufBytes) {
            std::memcpy(buf + fb, buf, static_cast<size_t>(fb));
        }
    }
};

struct VehicleRenderItem {
    uint32_t   handle_id       = 0;
    uint32_t   handle_gen      = 0;
    int        item_idx        = -1;
    int        object_id       = -1;
    int        wreck_object_id = -1;
    bool       is_wreck        = false;
    bool       use_paint_tint  = false;
    bool       has_roof_tint   = false;
    bool       has_rim_tint    = false;
    VehicleLod lod             = VehicleLod::Culled;
    float      anchor_x        = 0.0f;
    float      anchor_y        = 0.0f;
    float      anchor_z        = 0.0f;
    float      paint[3]        = {1.0f, 1.0f, 1.0f};
    float      roof_paint[3]   = {1.0f, 1.0f, 1.0f};
    float      rim_paint[3]    = {1.0f, 1.0f, 1.0f};
    float      dents[6][4]     = {}; // xyz local bind pos, w depth (0..1)
    int        dent_count      = 0;
    float      scorch          = 0.0f;
    uint32_t   body_bone_mask  = 1u;
    uint32_t   mesh_bits       = 0xFFFFFFFFu;
    uint8_t    lamp_mask       = 0x0Fu;
    uint8_t    fire_stage      = 0;
    float      fire_intensity  = 0.0f;
    // Open-door underbody floor-slab & top-rail sawtooth trim (removes floor-pan tris leaked onto HD door bones)
    uint32_t   open_door_mask  = 0u;
    float      door_trim[4]    = {}; // [0]=bot_abs_x, [1]=bot_y, [2]=top_abs_x, [3]=top_y (0 = disabled)
    // Shader index ranges (from OBJECT_HD_MATERIALS) so uVehTint only touches solid Shader 14 paint
    // and uVehRimTint only touches solid Shader 3 metal/rims (never glass, seats, interior, or spare wheels).
    bool       has_shader_ranges = false;
    bool       unique_anchor     = true;
    uint32_t   paint_idx_start   = 0;
    uint32_t   paint_idx_count   = 0;
    uint32_t   rim_idx_start     = 0;
    uint32_t   rim_idx_count     = 0;
};

// Per-object open-door bind-space trim bounds stripping accidental underbody floor-pan / roof-seam triangles
// assigned to hinged side door bones in WBSALOON/WBCAB (bones 10,12,14,16) and WB90 (bones 10,12).
inline bool vehicle_door_trim_params(int object_id, float out_trim[4]) {
    if (!out_trim) return false;
    out_trim[0] = out_trim[1] = out_trim[2] = out_trim[3] = 0.0f;
    if (object_id == 139 || object_id == 137) {
        // Wendover 2000 & Hackney Cab: floor-pan leak at y > -94 & |x| < 302; roof-seam fringe at y < -530 & |x| < 226
        out_trim[0] = 302.0f;
        out_trim[1] = -94.0f;
        out_trim[2] = 226.0f;
        out_trim[3] = -530.0f;
        return true;
    }
    if (object_id == 140) {
        // Moorland 90: underbody sill floor leak on bones 10/12 at y > -186 & |x| < 355
        out_trim[0] = 355.0f;
        out_trim[1] = -186.0f;
        return true;
    }
    return false;
}

inline bool vehicle_door_vertex_trimmed(const float trim[4], float abs_x, float y) {
    if (!trim || trim[0] <= 0.5f) return false;
    if (y > trim[1] && abs_x < trim[0]) return true;
    if (trim[2] > 0.5f && y < trim[3] && abs_x < trim[2]) return true;
    return false;
}

// Lighter factory saloon glass alpha multiplier applied to blended window glass (Q0/Q1, alpha < 0.92)
// so Lara is clearly visible through rear/side/front glazing while headlamp/taillamp lenses (Q2/Q3) stay untouched.
inline float vehicle_glass_alpha_scale(int object_id, bool wrecked) {
    if (wrecked) return 0.0f;
    if (object_id == 139 || object_id == 137 || object_id == 119 || object_id == 140) return 0.42f;
    return 0.48f;
}

struct VehicleRenderFrame {
    uint64_t          seq   = 0;
    int               count = 0;
    VehicleRenderItem items[kRenderMaxCars]{};
};

// Active draw hint set strictly inside vehicle OBJECT_DRAW (same thread as GL submission in TR1/OpenGL)
// so vehicle_fx_gl.inl knows the exact instance being submitted without ambiguous anchor guessing.
struct ActiveVehicleDraw {
    bool              active = false;
    VehicleRenderItem item{};
};

inline ActiveVehicleDraw& active_draw() {
    thread_local ActiveVehicleDraw d;
    return d;
}

enum class FxSpriteKind : uint8_t { Smoke = 0, Steam, Flame, Fireball, Spark, Spray, Dust };

struct FxBillboard {
    float        x = 0, y = 0, z = 0;
    float        size = 128.0f;
    float        r = 1, g = 1, b = 1, a = 1;
    float        rot = 0.0f;
    FxSpriteKind kind = FxSpriteKind::Smoke;
};

struct FxSkidQuad {
    float   x0 = 0, y0 = 0, z0 = 0;
    float   x1 = 0, y1 = 0, z1 = 0;
    float   nx = 0, nz = 1;
    float   half_width = 36.0f;
    float   alpha = 0.5f;
    uint8_t surface = 0; // 0 asphalt, 1 wet, 2 gravel/dirt, 3 sand/snow
};

struct FxPetrolNode {
    float x = 0, y = 0, z = 0;
    float radius = 140.0f;
    float alpha = 0.7f;
    bool  burning = false;
};

struct VehicleFxPacket {
    uint64_t     seq            = 0;
    int          billboard_count = 0;
    FxBillboard  billboards[kMaxFxBillboards]{};
    int          skid_count     = 0;
    FxSkidQuad   skids[kMaxFxSkids]{};
    int          petrol_count   = 0;
    FxPetrolNode petrol[kMaxFxPetrol]{};
};

enum class MapPinKind : uint8_t { ManorGarage = 0, Coachworks, OwnedCar, TrialCheckpoint };

struct VehicleMapPin {
    MapPinKind kind   = MapPinKind::ManorGarage;
    float      x_blk  = 0.0f;
    float      z_blk  = 0.0f;
    int        room   = -1;
    int        bay    = -1;
    bool       wrecked = false;
    uint8_t    paint[3] = {220, 200, 120};
    char       label[32] = {};
};

struct VehicleMapPins {
    int           count = 0;
    VehicleMapPin pins[kMaxMapPins]{};
};

struct VehicleCameraFx {
    bool  active         = false;
    bool  hd_fov_enabled = true;
    bool  shake_enabled  = true;
    float fov_delta_deg  = 0.0f; // 0..10 deg widening at speed in HD
    float shake_amp      = 0.0f; // 0..1 surface/flat-tyre/crash shake
    float shudder_amp    = 0.0f; // 0..1 fire/explosion shudder
    float speed_norm     = 0.0f; // 0..1
};

// Shared inline channels (single header-only instance across translation units)
struct RenderChannels {
    std::mutex         render_mu;
    VehicleRenderFrame render_frame{};

    std::mutex         fx_mu;
    VehicleFxPacket    fx_packet{};

    std::mutex         pins_mu;
    VehicleMapPins     map_pins{};

    std::mutex         cam_mu;
    VehicleCameraFx    cam_fx{};

    // Lock-free fast-path guards for stock TR1 levels (1..15) and [vehicles] enabled=0
    std::atomic<bool>     vehicles_enabled{true};
    std::atomic<bool>     active_in_level{false};
    std::atomic<uint64_t> pins_rev{0};
    std::atomic<uint64_t> fx_seq{0};

    // 256-bit atomic mask of TR1 item indices currently bound to vehicles (for map.cpp:213 filter)
    std::atomic<uint64_t> item_mask[4] = {{0}, {0}, {0}, {0}};
};

inline RenderChannels& channels() {
    static RenderChannels c;
    return c;
}

inline void set_vehicles_enabled(bool on) { channels().vehicles_enabled.store(on, std::memory_order_relaxed); }
inline bool vehicles_enabled()            { return channels().vehicles_enabled.load(std::memory_order_relaxed); }
inline void set_active_in_level(bool on)  { channels().active_in_level.store(on, std::memory_order_release); }
inline bool active_in_level()             { return channels().active_in_level.load(std::memory_order_acquire); }
inline uint64_t map_pins_rev()            { return channels().pins_rev.load(std::memory_order_relaxed); }
inline uint64_t fx_packet_seq()           { return channels().fx_seq.load(std::memory_order_relaxed); }

inline void publish_render_frame(const VehicleRenderFrame& f) {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.render_mu);
    c.render_frame = f;
}

inline VehicleRenderFrame snapshot_render_frame() {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.render_mu);
    return c.render_frame;
}

inline void publish_fx_packet(const VehicleFxPacket& p) {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.fx_mu);
    c.fx_packet = p;
    const bool has_any = (p.billboard_count > 0 || p.skid_count > 0 || p.petrol_count > 0);
    c.fx_seq.store(has_any ? (p.seq ? p.seq : 1ull) : 0ull, std::memory_order_release);
}

inline VehicleFxPacket snapshot_fx_packet() {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.fx_mu);
    return c.fx_packet;
}

inline void publish_map_pins(const VehicleMapPins& p) {
    auto& c = channels();
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    mix(static_cast<uint64_t>(p.count));
    for (int i = 0; i < p.count; ++i) {
        const auto& m = p.pins[i];
        mix(static_cast<uint64_t>(m.kind));
        mix(static_cast<uint64_t>(std::llround(m.x_blk * 16.0f)));
        mix(static_cast<uint64_t>(std::llround(m.z_blk * 16.0f)));
        mix(static_cast<uint64_t>(m.room + 2));
        mix(static_cast<uint64_t>(m.wrecked ? 1 : 0));
        mix((static_cast<uint64_t>(m.paint[0]) << 16) | (static_cast<uint64_t>(m.paint[1]) << 8) | m.paint[2]);
    }
    std::lock_guard<std::mutex> lk(c.pins_mu);
    c.map_pins = p;
    c.pins_rev.store(h, std::memory_order_relaxed);
}

inline VehicleMapPins snapshot_map_pins() {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.pins_mu);
    return c.map_pins;
}

inline void publish_camera_fx(const VehicleCameraFx& fx) {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.cam_mu);
    c.cam_fx = fx;
}

inline VehicleCameraFx snapshot_camera_fx() {
    auto& c = channels();
    std::lock_guard<std::mutex> lk(c.cam_mu);
    return c.cam_fx;
}

// Test-only fixed orbit camera state (`cam orbit ...` / `cam off` via testctl).
struct TestOrbitState {
    bool  active      = false;
    bool  target_veh  = false;
    int   veh_inst_id = -1;
    float yaw_deg     = 0.0f;
    float pitch_deg   = 15.0f;
    float dist        = 1600.0f;

    // Live resolved target updated each tick by vehicle_rt (fallback to tr1::lara_item() in camera.cpp)
    bool  have_veh    = false;
    float veh_x = 0.0f, veh_y = 0.0f, veh_z = 0.0f, veh_yaw = 0.0f;
    int   veh_room = -1;

    bool  have_lara   = false;
    float lara_x = 0.0f, lara_y = 0.0f, lara_z = 0.0f, lara_yaw = 0.0f;
    int   lara_room = -1;
};

struct TestOrbitChannel {
    std::atomic<bool> active{false};
    std::mutex        mu;
    TestOrbitState    state{};
};

inline TestOrbitChannel& test_orbit_channel() {
    static TestOrbitChannel ch;
    return ch;
}

inline bool test_orbit_active() {
    return test_orbit_channel().active.load(std::memory_order_acquire);
}

inline void set_test_orbit_config(bool target_veh, int veh_inst_id, float yaw_deg, float pitch_deg, float dist) {
    auto& ch = test_orbit_channel();
    std::lock_guard<std::mutex> lk(ch.mu);
    ch.state.active      = true;
    ch.state.target_veh  = target_veh;
    ch.state.veh_inst_id = veh_inst_id;
    ch.state.yaw_deg     = yaw_deg;
    ch.state.pitch_deg   = pitch_deg;
    ch.state.dist        = dist;
    ch.state.have_veh    = false;
    ch.active.store(true, std::memory_order_release);
}

inline void clear_test_orbit() {
    auto& ch = test_orbit_channel();
    std::lock_guard<std::mutex> lk(ch.mu);
    ch.state = TestOrbitState{};
    ch.active.store(false, std::memory_order_release);
}

inline void update_test_orbit_targets(bool have_veh, float vx, float vy, float vz, float vyaw, int vroom,
                                      bool have_lara, float lx, float ly, float lz, float lyaw, int lroom) {
    auto& ch = test_orbit_channel();
    std::lock_guard<std::mutex> lk(ch.mu);
    ch.state.have_veh  = have_veh;
    ch.state.veh_x     = vx; ch.state.veh_y = vy; ch.state.veh_z = vz;
    ch.state.veh_yaw   = vyaw; ch.state.veh_room = vroom;
    ch.state.have_lara = have_lara;
    ch.state.lara_x    = lx; ch.state.lara_y = ly; ch.state.lara_z = lz;
    ch.state.lara_yaw  = lyaw; ch.state.lara_room = lroom;
}

inline TestOrbitState snapshot_test_orbit() {
    auto& ch = test_orbit_channel();
    std::lock_guard<std::mutex> lk(ch.mu);
    return ch.state;
}

inline void clear_all_channels() {
    set_active_in_level(false);
    lod_stats().clear_frame_masks();
    publish_render_frame(VehicleRenderFrame{});
    publish_fx_packet(VehicleFxPacket{});
    publish_map_pins(VehicleMapPins{});
    publish_camera_fx(VehicleCameraFx{});
    clear_test_orbit();
    auto& c = channels();
    for (int i = 0; i < 4; ++i) c.item_mask[i].store(0ull, std::memory_order_relaxed);
    active_draw().active = false;
}

inline void set_vehicle_item_bit(int item, bool on) {
    if (item < 0 || item >= 256) return;
    const int word = item >> 6;
    const uint64_t bit = 1ull << (item & 63);
    auto& a = channels().item_mask[word];
    if (on) a.fetch_or(bit, std::memory_order_relaxed);
    else a.fetch_and(~bit, std::memory_order_relaxed);
}

inline void replace_vehicle_item_mask(const uint64_t words[4]) {
    auto& c = channels();
    for (int i = 0; i < 4; ++i) c.item_mask[i].store(words[i], std::memory_order_relaxed);
}

inline bool vehicle_is_item(int item) {
    if (item < 0 || item >= 256) return false;
    const uint64_t w = channels().item_mask[item >> 6].load(std::memory_order_relaxed);
    return (w & (1ull << (item & 63))) != 0ull;
}

}} // namespace trmod::veh_rt
