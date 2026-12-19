// GTA-style Population Manager, single-owner native TR1 item-slot pooler,
// bounded per-area Simulation LOD tiers (0..3), analytical route catch-up,
// approaching-route cell-exit wake scheduling, min-heap due events, and
// immutable PopulationSnapshot (docs/ENGINE_SCALE.md Sections 3.2, 3.4, 3.5).
#include "population.h"
#include "scale_cfg.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace trmod {
namespace scale {

namespace {

constexpr double kPi = 3.14159265358979323846;

size_t next_pow2_pop(size_t n) {
    size_t p = 64;
    while (p < n && p < (size_t(1) << 26)) p <<= 1;
    return p;
}

uint64_t mix_u64(uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdull;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ull;
    x ^= x >> 33;
    return x;
}

double horiz_dist_u(WorldPos a, WorldPos b) {
    const double dx = detail::delta_d(a.x, b.x);
    const double dz = detail::delta_d(a.z, b.z);
    return std::sqrt(dx * dx + dz * dz);
}

std::atomic<uint32_t>& global_epoch_counter() {
    static std::atomic<uint32_t> g_epoch{1u};
    return g_epoch;
}

}  // namespace

PopulationConfig make_population_config(const ScaleConfig& sc, bool classic_mode, bool rock_enabled,
                                        int resolved_ai_slots) {
    PopulationConfig cfg{};
    cfg.enabled = sc.enabled;
    cfg.classic_mode = classic_mode;
    cfg.rock_enabled = rock_enabled;

    int eff_ai = sc.enabled ? sc.ai_slots : AI_SLOTS_STOCK;
    if (resolved_ai_slots > 0 && resolved_ai_slots < eff_ai) {
        eff_ai = resolved_ai_slots;
    }
    if (eff_ai < 1) eff_ai = 1;
    if (eff_ai > static_cast<int>(POP_MAX_HOSTILE_ACTIVE)) {
        eff_ai = static_cast<int>(POP_MAX_HOSTILE_ACTIVE);
    }
    cfg.max_active_hostiles = static_cast<uint32_t>(eff_ai);
    cfg.max_tier0_hostiles = (cfg.max_active_hostiles < 32u) ? cfg.max_active_hostiles : 32u;
    cfg.max_tier1_hostiles = (cfg.max_active_hostiles < 32u) ? cfg.max_active_hostiles : 32u;

    switch (sc.crowd) {
        case CrowdPreset::Low:
            cfg.max_tier2_peds = 96;
            cfg.max_tier2_vehicles = 16;
            cfg.tier2_stagger_ticks = 10;  // 3 Hz
            break;
        case CrowdPreset::High:
            cfg.max_tier2_peds = 320;
            cfg.max_tier2_vehicles = 40;
            cfg.tier2_stagger_ticks = 6;   // 5 Hz
            break;
        case CrowdPreset::Medium:
        case CrowdPreset::Auto:
        default:
            cfg.max_tier2_peds = 224;
            cfg.max_tier2_vehicles = 28;
            cfg.tier2_stagger_ticks = 8;   // ~3.75 Hz
            break;
    }
    return cfg;
}

bool PoolManifest::add_slot(int16_t native_item, SlotPoolKind kind, int16_t orig_object_id) {
    const int16_t lim = (level_item_count > 0 && level_item_count <= POP_MAX_RESIDENT_ITEMS)
                      ? level_item_count : POP_MAX_RESIDENT_ITEMS;
    if (native_item <= POP_LARA_ITEM || native_item >= lim || native_item >= POP_MAX_RESIDENT_ITEMS) {
        return false;
    }
    if (native_item >= POP_CINEMA_FIRST_ITEM && native_item <= POP_CINEMA_LAST_ITEM) {
        return false;
    }
    if (orig_object_id > POP_MAX_OBJECT_ID) return false;
    if (slots.size() >= POP_MAX_AMBIENT_SLOTS) return false;

    switch (kind) {
        case SlotPoolKind::Vehicle:
            if (native_item < POP_TRAFFIC_FIRST_ITEM || native_item > POP_TRAFFIC_LAST_ITEM) {
                return false;
            }
            break;
        case SlotPoolKind::DriverHandover:
            if (native_item < POP_DRIVER_FIRST_ITEM || native_item > POP_DRIVER_LAST_ITEM) {
                return false;
            }
            if (orig_object_id != POP_DRIVER_OBJ_ALT_A && orig_object_id != POP_DRIVER_OBJ_ALT_B) {
                return false;
            }
            break;
        case SlotPoolKind::Pedestrian:
        case SlotPoolKind::StorySpare:
            if (native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM) {
                return false;
            }
            break;
        default:
            return false;
    }

    for (const auto& s : slots) {
        if (s.native_item == native_item) return false;
    }
    slots.push_back(PoolSlotDesc{native_item, orig_object_id, kind});
    return true;
}

bool PoolManifest::add_range(int16_t first_item, int16_t last_item_inclusive, SlotPoolKind kind,
                             int16_t orig_object_id) {
    if (first_item > last_item_inclusive) return false;
    const size_t before = slots.size();
    for (int16_t i = first_item; i <= last_item_inclusive; ++i) {
        if (!add_slot(i, kind, orig_object_id)) {
            slots.resize(before);
            return false;
        }
    }
    return true;
}

PoolManifest make_default_pool_manifest(int16_t holding_room) {
    PoolManifest m{};
    m.holding_room = holding_room;
    m.level_item_count = POP_MAX_RESIDENT_ITEMS;
    // Disjoint Westborough layout (158 <= 160 ambient pooled carriers):
    //   0         : Lara (protected)
    //   1..82     : 82 pooled pedestrians
    //   83        : fixed motorbike (untouched)
    //   84..129   : 46 approved Westborough vehicle carriers
    //   130..143  : 14 pooled pedestrians (total 96 pedestrians)
    //   144..151  : 8 story spares
    //   152..215  : 64 disjoint hostile enemy items (untouched)
    //   239..240  : fixed moorland90 & bicycle (untouched)
    //   241..248  : 8 driver handover carriers
    //   253..254  : cinema guests inn_pat & inn_alf (protected)
    m.add_range(1,   82,  SlotPoolKind::Pedestrian,     1);
    m.add_range(84,  129, SlotPoolKind::Vehicle,        139);
    m.add_range(130, 143, SlotPoolKind::Pedestrian,     1);
    m.add_range(144, 151, SlotPoolKind::StorySpare,     1);
    m.add_range(241, 244, SlotPoolKind::DriverHandover, POP_DRIVER_OBJ_ALT_A);
    m.add_range(245, 248, SlotPoolKind::DriverHandover, POP_DRIVER_OBJ_ALT_B);
    return m;
}

bool CameraView::in_frustum(WorldPos target, float pad_units) const {
    const double dx = detail::delta_d(target.x, eye_pos.x);
    const double dz = detail::delta_d(target.z, eye_pos.z);
    const double dist = std::sqrt(dx * dx + dz * dz);
    if (dist <= static_cast<double>(pad_units)) return true;

    double fx = static_cast<double>(forward_x);
    double fz = static_cast<double>(forward_z);
    const double flen = std::sqrt(fx * fx + fz * fz);
    if (flen < 1e-6) {
        fx = 0.0;
        fz = 1.0;
    } else {
        fx /= flen;
        fz /= flen;
    }
    const double dot = (dx * fx + dz * fz) / dist;
    const double pad_angle = static_cast<double>(pad_units) / dist;
    return dot >= (static_cast<double>(cos_half_fov) - pad_angle);
}

void ActorRoute::compile() {
    segments.clear();
    total_period_ticks = 0.0;
    bounds_min = WorldPos{};
    bounds_max = WorldPos{};
    has_motion = false;
    if (waypoints.empty()) return;

    bounds_min = waypoints[0].pos;
    bounds_max = waypoints[0].pos;
    auto expand_bounds = [&](WorldPos p) {
        if (p.x < bounds_min.x) bounds_min.x = p.x;
        if (p.y < bounds_min.y) bounds_min.y = p.y;
        if (p.z < bounds_min.z) bounds_min.z = p.z;
        if (p.x > bounds_max.x) bounds_max.x = p.x;
        if (p.y > bounds_max.y) bounds_max.y = p.y;
        if (p.z > bounds_max.z) bounds_max.z = p.z;
    };

    const double spd = (speed_u_per_tick > 1e-3f) ? static_cast<double>(speed_u_per_tick) : 1.0;
    double t = 0.0;

    auto add_wait = [&](const RouteWaypoint& wp, float fallback_yaw) {
        expand_bounds(wp.pos);
        if (wp.wait_ticks == 0) return;
        Segment seg{};
        seg.from = wp.pos;
        seg.to = wp.pos;
        seg.t_start = t;
        seg.t_end = t + static_cast<double>(wp.wait_ticks);
        seg.yaw_rad = wp.has_face_yaw ? wp.face_yaw_rad : fallback_yaw;
        seg.is_wait = true;
        segments.push_back(seg);
        t = seg.t_end;
    };

    auto add_move = [&](WorldPos from, WorldPos to, float& last_yaw) {
        expand_bounds(from);
        expand_bounds(to);
        const double dx = detail::delta_d(to.x, from.x);
        const double dy = detail::delta_d(to.y, from.y);
        const double dz = detail::delta_d(to.z, from.z);
        const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (len < 1e-3) return;
        has_motion = true;
        const float yaw = static_cast<float>(std::atan2(dx, dz));
        last_yaw = yaw;
        Segment seg{};
        seg.from = from;
        seg.to = to;
        seg.t_start = t;
        const double dur = len / spd;
        seg.t_end = t + dur;
        seg.dx = dx;
        seg.dy = dy;
        seg.dz = dz;
        seg.inv_dur = (dur > 0.0) ? (1.0 / dur) : 0.0;
        seg.horiz_len_blocks = std::sqrt(dx * dx + dz * dz) / static_cast<double>(BLOCK_UNITS);
        seg.vx = static_cast<float>(dx / dur);
        seg.vz = static_cast<float>(dz / dur);
        seg.yaw_rad = yaw;
        seg.is_wait = false;
        segments.push_back(seg);
        t = seg.t_end;
    };

    float last_yaw = waypoints[0].has_face_yaw ? waypoints[0].face_yaw_rad : 0.0f;
    const size_t n = waypoints.size();
    if (n == 1 || mode == RouteMode::Stationary) {
        Segment seg{};
        seg.from = waypoints[0].pos;
        seg.to = waypoints[0].pos;
        seg.t_start = 0.0;
        seg.t_end = 1.0;
        seg.yaw_rad = last_yaw;
        seg.is_wait = true;
        segments.push_back(seg);
        total_period_ticks = 1.0;
        return;
    }

    if (mode == RouteMode::Loop) {
        for (size_t i = 0; i < n; ++i) {
            add_wait(waypoints[i], last_yaw);
            const size_t nxt = (i + 1) % n;
            add_move(waypoints[i].pos, waypoints[nxt].pos, last_yaw);
        }
    } else {
        for (size_t i = 0; i + 1 < n; ++i) {
            add_wait(waypoints[i], last_yaw);
            add_move(waypoints[i].pos, waypoints[i + 1].pos, last_yaw);
        }
        add_wait(waypoints[n - 1], last_yaw);
        for (size_t i = n - 1; i > 0; --i) {
            add_move(waypoints[i].pos, waypoints[i - 1].pos, last_yaw);
            if (i - 1 > 0) add_wait(waypoints[i - 1], last_yaw);
        }
    }

    if (segments.empty() || t <= 0.0) {
        Segment seg{};
        seg.from = waypoints[0].pos;
        seg.to = waypoints[0].pos;
        seg.t_start = 0.0;
        seg.t_end = 1.0;
        seg.yaw_rad = last_yaw;
        seg.is_wait = true;
        segments.push_back(seg);
        total_period_ticks = 1.0;
    } else {
        total_period_ticks = t;
    }
}

RouteSample ActorRoute::evaluate(double phase_ticks) const {
    RouteSample out{};
    if (segments.empty()) {
        if (!waypoints.empty()) {
            out.pos = waypoints[0].pos;
            out.yaw_rad = waypoints[0].has_face_yaw ? waypoints[0].face_yaw_rad : 0.0f;
        }
        out.clip_id = idle_clip_id;
        return out;
    }

    double p = phase_ticks;
    if (total_period_ticks > 0.0) {
        if (p < 0.0 || p >= total_period_ticks) {
            if (p >= total_period_ticks && p < 2.0 * total_period_ticks) {
                p -= total_period_ticks;
            } else {
                p = std::fmod(p, total_period_ticks);
                if (p < 0.0) p += total_period_ticks;
            }
        }
    } else {
        p = 0.0;
    }

    size_t lo = 0;
    size_t hi = segments.size();
    while (lo + 1 < hi) {
        const size_t mid = lo + ((hi - lo) >> 1);
        if (segments[mid].t_start <= p) lo = mid;
        else hi = mid;
    }
    const Segment& seg = segments[lo];
    if (seg.is_wait || seg.t_end <= seg.t_start) {
        out.pos = seg.from;
        out.yaw_rad = seg.yaw_rad;
        out.clip_id = idle_clip_id;
        const double wraw = p * 0.02;
        out.anim_phase = static_cast<float>(wraw - std::floor(wraw));
        out.moving = false;
        return out;
    }

    double u = (p - seg.t_start) * seg.inv_dur;
    if (u < 0.0) u = 0.0;
    if (u > 1.0) u = 1.0;

    out.pos.x = seg.from.x + static_cast<int64_t>(std::llround(seg.dx * u));
    out.pos.y = seg.from.y + static_cast<int64_t>(std::llround(seg.dy * u));
    out.pos.z = seg.from.z + static_cast<int64_t>(std::llround(seg.dz * u));
    out.yaw_rad = seg.yaw_rad;
    out.vx = seg.vx;
    out.vz = seg.vz;
    out.clip_id = walk_clip_id;
    out.moving = true;

    const double cyc_raw = seg.horiz_len_blocks * u * static_cast<double>(anim_cycles_per_block);
    double cyc = cyc_raw - std::floor(cyc_raw);
    if (cyc < 0.0) cyc += 1.0;
    out.anim_phase = static_cast<float>(cyc);
    return out;
}

double ActorRoute::ticks_to_cell_exit(double phase_ticks, CellKey cur_cell) const {
    if (segments.empty() || total_period_ticks <= 0.0) return 0.0;

    const double xmin = static_cast<double>(cur_cell.cx) * static_cast<double>(CELL_UNITS);
    const double xmax = xmin + static_cast<double>(CELL_UNITS);
    const double zmin = static_cast<double>(cur_cell.cz) * static_cast<double>(CELL_UNITS);
    const double zmax = zmin + static_cast<double>(CELL_UNITS);

    double p = std::fmod(phase_ticks, total_period_ticks);
    if (p < 0.0) p += total_period_ticks;

    size_t start_seg = 0;
    size_t hi = segments.size();
    while (start_seg + 1 < hi) {
        const size_t mid = start_seg + ((hi - start_seg) >> 1);
        if (segments[mid].t_start <= p) start_seg = mid;
        else hi = mid;
    }

    double elapsed = 0.0;
    const size_t n = segments.size();
    for (size_t step = 0; step <= n; ++step) {
        const Segment& seg = segments[(start_seg + step) % n];
        const double seg_start = (step == 0) ? p : seg.t_start;
        const double seg_end = (step == n) ? p : seg.t_end;
        if (seg_end <= seg_start) continue;

        if (seg.is_wait) {
            if (cell_of(seg.from, cur_cell.layer) != cur_cell) {
                return (elapsed >= 1.0) ? std::ceil(elapsed) : 1.0;
            }
            elapsed += (seg_end - seg_start);
            continue;
        }

        const double full_dur = seg.t_end - seg.t_start;
        if (full_dur <= 0.0) continue;
        const double u0 = (seg_start - seg.t_start) / full_dur;
        const double u1 = (seg_end - seg.t_start) / full_dur;

        const double fx = static_cast<double>(seg.from.x);
        const double fz = static_cast<double>(seg.from.z);
        const double dx = detail::delta_d(seg.to.x, seg.from.x);
        const double dz = detail::delta_d(seg.to.z, seg.from.z);

        const double sx = fx + dx * u0;
        const double sz = fz + dz * u0;
        if (sx < xmin || sx >= xmax || sz < zmin || sz >= zmax) {
            return (elapsed >= 1.0) ? std::ceil(elapsed) : 1.0;
        }

        double u_exit = 2.0;
        if (dx > 0.0) {
            const double ux = (xmax - fx) / dx;
            if (ux >= u0 && ux <= u1 && ux < u_exit) u_exit = ux;
        } else if (dx < 0.0) {
            const double ux = (xmin - fx) / dx;
            if (ux >= u0 && ux <= u1 && ux < u_exit) u_exit = ux;
        }
        if (dz > 0.0) {
            const double uz = (zmax - fz) / dz;
            if (uz >= u0 && uz <= u1 && uz < u_exit) u_exit = uz;
        } else if (dz < 0.0) {
            const double uz = (zmin - fz) / dz;
            if (uz >= u0 && uz <= u1 && uz < u_exit) u_exit = uz;
        }

        if (u_exit <= u1) {
            double dt = std::ceil(elapsed + (u_exit - u0) * full_dur);
            if (dt < 1.0) dt = 1.0;
            // Ensure integer rounding at phase_ticks + dt has actually crossed into the adjacent cell.
            for (int guard = 0; guard < 4; ++guard) {
                if (cell_of(evaluate(phase_ticks + dt).pos, cur_cell.layer) != cur_cell) {
                    return dt;
                }
                dt += 1.0;
            }
            return dt;
        }
        elapsed += (seg_end - seg_start);
    }
    return 0.0;
}

uint32_t PopulationManager::next_monotonic_epoch() {
    uint32_t e = global_epoch_counter().fetch_add(1u, std::memory_order_relaxed) + 1u;
    if (e == 0u) e = global_epoch_counter().fetch_add(1u, std::memory_order_relaxed) + 1u;
    return e;
}

GridCategory PopulationManager::grid_category_for(ActorKind k) {
    switch (k) {
        case ActorKind::Vehicle:         return GridCategory::Vehicles;
        case ActorKind::HostileCreature: return GridCategory::HostileCreatures;
        case ActorKind::Pedestrian:
        case ActorKind::StoryNpc:
        default:                         return GridCategory::Pedestrians;
    }
}

bool PopulationManager::is_approved_vehicle_item(int16_t native_item, bool fixed_native) {
    if (native_item >= POP_TRAFFIC_FIRST_ITEM && native_item <= POP_TRAFFIC_LAST_ITEM) return true;
    if (fixed_native) {
        return native_item == POP_FIXED_BIKE_ITEM ||
               native_item == POP_FIXED_CAR_ITEM ||
               native_item == POP_FIXED_CYCLE_ITEM;
    }
    return false;
}

bool PopulationManager::is_vehicle_object_id(int16_t object_id) {
    switch (object_id) {
        case 58:  case 59:  case 60:   // vehicle wreck shells
        case 118: case 119: case 120:  // bicycle, GT/Special, Bramwell
        case 137: case 138: case 139: case 140:  // taxi, bus, Wendover, Moorland90
        case 182:                      // motorbike
            return true;
        default:
            return false;
    }
}

bool PopulationManager::is_valid_driver_object_id(int16_t object_id) {
    // Matches CAB2 driver slot specification in src/street_traffic.h (7 or 148).
    return object_id == POP_DRIVER_OBJ_ALT_A || object_id == POP_DRIVER_OBJ_ALT_B;
}

void PopulationManager::oriented_aabb_extents(int32_t hx, int32_t hz, float yaw_rad,
                                              int32_t& out_hx, int32_t& out_hz) {
    if (hx == hz) {
        out_hx = hx;
        out_hz = hz;
        return;
    }
    const double c = std::fabs(std::cos(static_cast<double>(yaw_rad)));
    const double s = std::fabs(std::sin(static_cast<double>(yaw_rad)));
    out_hx = static_cast<int32_t>(std::ceil(c * static_cast<double>(hx) + s * static_cast<double>(hz)));
    out_hz = static_cast<int32_t>(std::ceil(s * static_cast<double>(hx) + c * static_cast<double>(hz)));
}

bool PopulationManager::obb_overlap_2d(WorldPos a, float yaw_a, double hx_a, double hz_a,
                                       WorldPos b, float yaw_b, double hx_b, double hz_b,
                                       double eps) {
    const double dx = detail::delta_d(b.x, a.x);
    const double dz = detail::delta_d(b.z, a.z);
    const double max_r = hx_a + hz_a + hx_b + hz_b + 4.0;
    if (std::fabs(dx) > max_r || std::fabs(dz) > max_r) return false;

    const double ca = std::cos(static_cast<double>(yaw_a));
    const double sa = std::sin(static_cast<double>(yaw_a));
    const double cb = std::cos(static_cast<double>(yaw_b));
    const double sb = std::sin(static_cast<double>(yaw_b));
    // Local right = (cos, -sin), local forward = (sin, cos).
    const double axes[4][2] = {{ca, -sa}, {sa, ca}, {cb, -sb}, {sb, cb}};
    for (int k = 0; k < 4; ++k) {
        const double ax = axes[k][0];
        const double az = axes[k][1];
        const double dist = std::fabs(dx * ax + dz * az);
        const double ra = hx_a * std::fabs(ca * ax - sa * az) + hz_a * std::fabs(sa * ax + ca * az);
        const double rb = hx_b * std::fabs(cb * ax - sb * az) + hz_b * std::fabs(sb * ax + cb * az);
        if (dist >= ra + rb - eps) return false;
    }
    return true;
}

WorldPos PopulationManager::apply_lateral_offset(WorldPos base, float yaw_rad, float lat_u) {
    if (std::fabs(lat_u) < 0.5f) return base;
    const double rx = std::cos(static_cast<double>(yaw_rad));
    const double rz = -std::sin(static_cast<double>(yaw_rad));
    base.x += static_cast<int64_t>(std::llround(rx * static_cast<double>(lat_u)));
    base.z += static_cast<int64_t>(std::llround(rz * static_cast<double>(lat_u)));
    return base;
}

bool PopulationManager::is_valid_pool_item(int16_t native_item, SlotPoolKind kind, int16_t level_items) {
    if (level_items <= 0 || level_items > POP_MAX_RESIDENT_ITEMS) return false;
    if (native_item <= POP_LARA_ITEM || native_item >= level_items || native_item >= POP_MAX_RESIDENT_ITEMS) {
        return false;
    }
    if (native_item >= POP_CINEMA_FIRST_ITEM && native_item <= POP_CINEMA_LAST_ITEM) return false;
    switch (kind) {
        case SlotPoolKind::Vehicle:
            return native_item >= POP_TRAFFIC_FIRST_ITEM && native_item <= POP_TRAFFIC_LAST_ITEM;
        case SlotPoolKind::DriverHandover:
            return native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM;
        case SlotPoolKind::Pedestrian:
        case SlotPoolKind::StorySpare:
            return !(native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM);
        default:
            return false;
    }
}

bool PopulationManager::validate_native_item_for_kind(ActorKind kind, int16_t native_item,
                                                      bool fixed_native) const {
    if (native_item <= POP_LARA_ITEM || native_item >= level_item_count_ ||
        native_item >= POP_MAX_RESIDENT_ITEMS) {
        return false;
    }
    if (native_item >= POP_CINEMA_FIRST_ITEM && native_item <= POP_CINEMA_LAST_ITEM) return false;
    if (kind == ActorKind::Vehicle) {
        // Vehicles may NEVER occupy driver items 241..248 or non-vehicle slots, even on partial manifests.
        if (native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM) return false;
        return is_approved_vehicle_item(native_item, fixed_native);
    }
    if (fixed_native) {
        // Fixed non-vehicles may NEVER claim driver items 241..248, fixed vehicle items, or vehicle carriers.
        if (native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM) return false;
        if (native_item == POP_FIXED_BIKE_ITEM || native_item == POP_FIXED_CAR_ITEM ||
            native_item == POP_FIXED_CYCLE_ITEM) {
            return false;
        }
        if (native_item >= POP_TRAFFIC_FIRST_ITEM && native_item <= POP_TRAFFIC_LAST_ITEM) return false;
    }
    return true;
}

void PopulationManager::reset_item_owners() {
    for (int i = 0; i < POP_MAX_RESIDENT_ITEMS; ++i) {
        item_owners_[i] = ItemOwnerRecord{};
    }
    item_owners_[POP_LARA_ITEM].kind = ItemOwnerKind::ProtectedLara;
    for (int i = POP_CINEMA_FIRST_ITEM; i <= POP_CINEMA_LAST_ITEM && i < POP_MAX_RESIDENT_ITEMS; ++i) {
        item_owners_[i].kind = ItemOwnerKind::ProtectedCinema;
    }
}

const ItemOwnerRecord& PopulationManager::item_owner(int16_t native_item) const {
    static const ItemOwnerRecord kProtected{ItemOwnerKind::ProtectedCinema, INVALID_ID, INVALID_SLOT, 0u, 0u};
    if (native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) return kProtected;
    return item_owners_[native_item];
}

bool PopulationManager::is_item_protected_for_vehicle(int16_t native_item) const {
    if (native_item <= POP_LARA_ITEM || native_item >= level_item_count_ ||
        native_item >= POP_MAX_RESIDENT_ITEMS) {
        return true;
    }
    if (native_item >= POP_DRIVER_FIRST_ITEM && native_item <= POP_DRIVER_LAST_ITEM) return true;
    if (native_item >= POP_CINEMA_FIRST_ITEM && native_item <= POP_CINEMA_LAST_ITEM) return true;
    const ItemOwnerRecord& rec = item_owners_[native_item];
    if (rec.kind == ItemOwnerKind::ProtectedLara || rec.kind == ItemOwnerKind::ProtectedCinema) {
        return true;
    }
    if (rec.kind == ItemOwnerKind::PooledCarrier && rec.pool_slot < slots_.size() &&
        slots_[rec.pool_slot].kind != SlotPoolKind::Vehicle) {
        return true;
    }
    return false;
}

bool PopulationManager::reserve_external_vehicle_item(uint32_t external_id, uint32_t external_gen,
                                                      int16_t native_item) {
    if (external_id == 0u || is_item_protected_for_vehicle(native_item)) return false;
    if (!is_approved_vehicle_item(native_item, true)) return false;

    // Enforce bi-directional uniqueness: one VehicleHandle {id, gen} may hold AT MOST ONE native item!
    for (int16_t other = 1; other < POP_MAX_RESIDENT_ITEMS; ++other) {
        if (other == native_item) continue;
        const ItemOwnerRecord& orec = item_owners_[other];
        if (orec.kind == ItemOwnerKind::ExternalVehicle &&
            orec.external_id == external_id && orec.external_gen == external_gen) {
            return false;
        }
    }
    // Also reject if a live actor with this external handle already exists on a different item or pooled slot.
    for (uint32_t aidx : external_actors_) {
        if (aidx >= actors_.size() || !actors_[aidx].alive) continue;
        const WorldActor& a = actors_[aidx];
        if (a.external_id == external_id && a.external_gen == external_gen) {
            if (!a.fixed_native || a.fixed_item_index != native_item) return false;
        }
    }

    ItemOwnerRecord& rec = item_owners_[native_item];
    if (rec.kind == ItemOwnerKind::ExternalVehicle) {
        return rec.external_id == external_id && rec.external_gen == external_gen;
    }
    if (rec.kind == ItemOwnerKind::Free) {
        rec.kind = ItemOwnerKind::ExternalVehicle;
        rec.owner_id = INVALID_ID;
        rec.pool_slot = INVALID_SLOT;
        rec.external_id = external_id;
        rec.external_gen = external_gen;
        return true;
    }
    if (rec.kind == ItemOwnerKind::PooledCarrier && rec.pool_slot < slots_.size()) {
        PooledSlot& s = slots_[rec.pool_slot];
        if (s.kind != SlotPoolKind::Vehicle) return false;
        if (s.pending_release) {
            for (size_t i = 0; i < pending_release_slots_.size(); ++i) {
                if (pending_release_slots_[i] == rec.pool_slot) {
                    pending_release_slots_[i] = pending_release_slots_.back();
                    pending_release_slots_.pop_back();
                    break;
                }
            }
            complete_pending_release(rec.pool_slot);
        }
        if (s.occupied || s.external_reserved || rec.owner_id != INVALID_ID) return false;
        auto& free_list = pool_free_[static_cast<size_t>(SlotPoolKind::Vehicle)];
        bool removed = false;
        for (size_t i = 0; i < free_list.size(); ++i) {
            if (free_list[i] == rec.pool_slot) {
                free_list[i] = free_list.back();
                free_list.pop_back();
                removed = true;
                break;
            }
        }
        if (!removed) return false;
        s.external_reserved = true;
        rec.kind = ItemOwnerKind::ExternalVehicle;
        rec.owner_id = INVALID_ID;
        rec.external_id = external_id;
        rec.external_gen = external_gen;
        return true;
    }
    return false;
}

bool PopulationManager::release_external_vehicle_item(uint32_t external_id, uint32_t external_gen,
                                                      int16_t native_item) {
    if (external_id == 0u || native_item <= POP_LARA_ITEM || native_item >= POP_MAX_RESIDENT_ITEMS) {
        return false;
    }
    ItemOwnerRecord& rec = item_owners_[native_item];
    if (rec.kind != ItemOwnerKind::ExternalVehicle ||
        rec.external_id != external_id || rec.external_gen != external_gen) {
        return false;
    }
    if (rec.owner_id != INVALID_ID) {
        // Detach any still-registered fixed actor bound to this external item before releasing.
        unregister_actor(rec.owner_id);
    }
    if (rec.pool_slot != INVALID_SLOT && rec.pool_slot < slots_.size()) {
        PooledSlot& s = slots_[rec.pool_slot];
        s.external_reserved = false;
        pool_free_[static_cast<size_t>(s.kind)].push_back(rec.pool_slot);
        rec.kind = ItemOwnerKind::PooledCarrier;
        rec.owner_id = INVALID_ID;
        rec.external_id = 0u;
        rec.external_gen = 0u;
    } else {
        rec = ItemOwnerRecord{};
    }
    return true;
}

bool PopulationManager::external_vehicle_owner_of(int16_t native_item, uint32_t& out_id,
                                                  uint32_t& out_gen) const {
    out_id = 0u;
    out_gen = 0u;
    if (native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) return false;
    const ItemOwnerRecord& rec = item_owners_[native_item];
    if (rec.kind != ItemOwnerKind::ExternalVehicle || rec.external_id == 0u) return false;
    out_id = rec.external_id;
    out_gen = rec.external_gen;
    return true;
}

bool PopulationManager::has_external_vehicle_reservations() const {
    for (int16_t i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
        if (item_owners_[i].kind == ItemOwnerKind::ExternalVehicle && item_owners_[i].external_id != 0u) {
            return true;
        }
    }
    return false;
}

EntityId PopulationManager::find_entity_by_external_handle(uint32_t external_id,
                                                           uint32_t external_gen) const {
    if (external_id == 0u) return INVALID_ID;
    for (uint32_t aidx : external_actors_) {
        if (aidx < actors_.size() && actors_[aidx].alive &&
            actors_[aidx].external_id == external_id &&
            actors_[aidx].external_gen == external_gen) {
            return actors_[aidx].entity_id;
        }
    }
    return INVALID_ID;
}

void PopulationManager::reset_external_vehicle_reservations() {
    for (int16_t i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
        const ItemOwnerRecord& rec = item_owners_[i];
        if (rec.kind == ItemOwnerKind::ExternalVehicle && rec.external_id != 0u) {
            release_external_vehicle_item(rec.external_id, rec.external_gen, i);
        }
    }
}

PopulationManager::PopulationManager() {
    epoch_ = next_monotonic_epoch();
    reset_item_owners();
    entity_map_.resize(64);
    cell_dir_.resize(64);
    route_supercells_.resize(64);
    engaged_mc_.resize(64);
}

bool PopulationManager::init(const PopulationConfig& cfg, const PoolManifest& manifest,
                             NativeSlotBridge* bridge) {
    // Reject re-initialization while live external VehicleRegistry reservations exist so native
    // ownership can never be silently wiped or split! Detach/reset the external backend first.
    if (has_external_vehicle_reservations()) {
        return false;
    }
    // Validate the entire manifest BEFORE modifying live state or invoking any bridge callback!
    if (manifest.level_item_count <= 0 || manifest.level_item_count > POP_MAX_RESIDENT_ITEMS) {
        return false;
    }
    if (manifest.slots.size() > POP_MAX_AMBIENT_SLOTS) return false;

    bool seen[POP_MAX_RESIDENT_ITEMS]{};
    for (const auto& d : manifest.slots) {
        if (!is_valid_pool_item(d.native_item, d.kind, manifest.level_item_count)) return false;
        if (d.orig_object_id > POP_MAX_OBJECT_ID) return false;
        if (d.kind == SlotPoolKind::DriverHandover && !is_valid_driver_object_id(d.orig_object_id)) {
            return false;
        }
        if (seen[d.native_item]) return false;
        seen[d.native_item] = true;
    }

    reset();

    cfg_ = cfg;
    set_config(cfg);
    cfg_.holding_room = manifest.holding_room;
    level_item_count_ = manifest.level_item_count;
    bridge_ = bridge;

    slots_.clear();
    slots_.reserve(manifest.slots.size());
    for (size_t k = 0; k < POP_SLOT_POOL_COUNT; ++k) {
        pool_free_[k].clear();
        pool_cap_[k] = 0;
    }

    reset_item_owners();
    for (const auto& d : manifest.slots) {
        const uint16_t idx = static_cast<uint16_t>(slots_.size());
        PooledSlot ps{};
        ps.native_item = d.native_item;
        ps.orig_object_id = d.orig_object_id;
        ps.kind = d.kind;
        ps.generation = 1;
        ps.epoch = epoch_;
        slots_.push_back(ps);
        const size_t ki = static_cast<size_t>(d.kind);
        pool_free_[ki].push_back(idx);
        ++pool_cap_[ki];

        item_owners_[d.native_item].kind = ItemOwnerKind::PooledCarrier;
        item_owners_[d.native_item].owner_id = INVALID_ID;
        item_owners_[d.native_item].pool_slot = idx;
    }

    // Pre-reserve bounded active/event/grid buffers so cold, steady, due, and burst ticks never allocate.
    if (pending_release_slots_.capacity() < POP_MAX_AMBIENT_SLOTS) {
        pending_release_slots_.reserve(POP_MAX_AMBIENT_SLOTS);
    }
    if (active_list_.capacity() < 1024)       active_list_.reserve(1024);
    if (engaged_hostiles_.capacity() < 128)   engaged_hostiles_.reserve(128);
    if (external_actors_.capacity() < 128)    external_actors_.reserve(128);
    if (staged_site_actors_.capacity() < 256) staged_site_actors_.reserve(256);
    if (live_vehicles_.capacity() < 128)      live_vehicles_.reserve(128);
    if (eval_order_.capacity() < 1024)        eval_order_.reserve(1024);
    if (eval_decisions_.capacity() < 1024)    eval_decisions_.reserve(1024);
    if (cap_eval_scratch_.capacity() < 256)   cap_eval_scratch_.reserve(256);
    if (cap_sleep_scratch_.capacity() < 256)  cap_sleep_scratch_.reserve(256);
    if (sleep_scratch_.capacity() < 1024)   sleep_scratch_.reserve(1024);
    if (retire_scratch_.capacity() < 1024)  retire_scratch_.reserve(1024);
    if (retired_notify_.capacity() < 1024)  retired_notify_.reserve(1024);
    if (due_heap_.capacity() < 1024)        due_heap_.reserve(1024);
    if (fired_events_.capacity() < 1024)    fired_events_.reserve(1024);
    if (snapshot_.native_items.capacity() < 256) snapshot_.native_items.reserve(256);
    if (snapshot_.tier2_crowd.capacity() < 640)  snapshot_.tier2_crowd.reserve(640);
    if (grid_.node_capacity() < 2048)       grid_.reserve(2048, 2048);
    engaged_mc_cache_clear();
    ++engaged_mc_dirty_gen_;

    snapshot_.epoch = epoch_;
    snapshot_.ambient_slots_cap = static_cast<uint32_t>(slots_.size());
    return true;
}

void PopulationManager::reserve_world(size_t max_actors, size_t max_cells, size_t max_spawn_sites) {
    actors_.reserve(max_actors);
    actor_free_.reserve(max_actors);
    entity_map_grow(next_pow2_pop(max_actors * 2 + 64));
    cell_dir_grow(next_pow2_pop(max_cells * 2 + 64));
    engaged_mc_grow(next_pow2_pop(max_cells * 2 + 64));
    spawn_sites_.reserve(max_spawn_sites);
    site_next_.reserve(max_spawn_sites);
    if (pending_release_slots_.capacity() < POP_MAX_AMBIENT_SLOTS) {
        pending_release_slots_.reserve(POP_MAX_AMBIENT_SLOTS);
    }
    if (grid_.node_capacity() < 2048) grid_.reserve(2048, 2048);
    if (active_list_.capacity() < 1024) active_list_.reserve(1024);
    if (engaged_hostiles_.capacity() < 128) engaged_hostiles_.reserve(128);
    if (engaged_hostiles_.capacity() < max_actors && max_actors <= 65536u) {
        engaged_hostiles_.reserve(max_actors);
    }
    if (external_actors_.capacity() < 128) external_actors_.reserve(128);
    const size_t want_staged = std::max<size_t>(256u, std::min<size_t>(max_spawn_sites, max_actors));
    if (staged_site_actors_.capacity() < want_staged && want_staged <= 65536u) {
        staged_site_actors_.reserve(want_staged);
    }
    if (engaged_mc_.size() < 4096u) {
        const size_t want_mc = next_pow2_pop(std::max<size_t>(256u, std::min<size_t>(max_actors / 2u, 4096u)));
        if (want_mc > engaged_mc_.size()) engaged_mc_grow(want_mc);
    }
    if (live_vehicles_.capacity() < 128) live_vehicles_.reserve(128);
    if (eval_order_.capacity() < 1024) eval_order_.reserve(1024);
    if (eval_decisions_.capacity() < 1024) eval_decisions_.reserve(1024);
    if (cap_eval_scratch_.capacity() < 256) cap_eval_scratch_.reserve(256);
    if (cap_sleep_scratch_.capacity() < 256) cap_sleep_scratch_.reserve(256);
    if (sleep_scratch_.capacity() < 1024) sleep_scratch_.reserve(1024);
    if (retire_scratch_.capacity() < 1024) retire_scratch_.reserve(1024);
    if (retired_notify_.capacity() < 1024) retired_notify_.reserve(1024);
    if (due_heap_.capacity() < 1024) due_heap_.reserve(1024);
    if (fired_events_.capacity() < 1024) fired_events_.reserve(1024);
}

void PopulationManager::reset() {
    // Reject independent destructive reset while a ScopedVehicleRegistryBinding holds active
    // reservations (prevents wiping routes/actors mid-loan; teardown must go through the binding!).
    if (external_vehicle_binding_locked_ && has_external_vehicle_reservations()) {
        return;
    }
    ++mut_depth_;
    drain_all_pending_releases();
    for (uint16_t i = 0; i < static_cast<uint16_t>(slots_.size()); ++i) {
        if (slots_[i].occupied) release_slot_internal(i);
    }

    // Snapshot active ExternalVehicle reservations BEFORE resetting so an independent PopulationManager::reset()
    // never splits native item ownership with a still-live VehicleRegistry! (Explicit clearing goes through
    // reset_external_vehicle_reservations() / IItemReservationBackend::reset()).
    struct SavedExtRes { int16_t item; uint32_t id; uint32_t gen; };
    SavedExtRes saved_ext[POP_MAX_RESIDENT_ITEMS]{};
    int saved_ext_n = 0;
    for (int16_t i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
        if (item_owners_[i].kind == ItemOwnerKind::ExternalVehicle && item_owners_[i].external_id != 0u) {
            saved_ext[saved_ext_n++] = SavedExtRes{i, item_owners_[i].external_id, item_owners_[i].external_gen};
        }
    }

    // Advance lifetime epoch strictly so NO pre-reset SlotHandle can ever alias!
    epoch_ = next_monotonic_epoch();

    for (size_t k = 0; k < POP_SLOT_POOL_COUNT; ++k) pool_free_[k].clear();
    pending_release_slots_.clear();
    for (uint16_t i = 0; i < static_cast<uint16_t>(slots_.size()); ++i) {
        slots_[i].occupied = false;
        slots_[i].bridge_active = false;
        slots_[i].external_pin = false;
        slots_[i].external_reserved = false;
        slots_[i].pending_release = false;
        slots_[i].leased_object_id = -1;
        slots_[i].owner_entity = INVALID_ID;
        slots_[i].owner_actor = POP_INVALID_INDEX;
        slots_[i].generation = 1;
        slots_[i].epoch = epoch_;
        pool_free_[static_cast<size_t>(slots_[i].kind)].push_back(i);
    }

    reset_item_owners();
    for (uint16_t i = 0; i < static_cast<uint16_t>(slots_.size()); ++i) {
        const int16_t ni = slots_[i].native_item;
        if (ni > 0 && ni < POP_MAX_RESIDENT_ITEMS) {
            item_owners_[ni].kind = ItemOwnerKind::PooledCarrier;
            item_owners_[ni].owner_id = INVALID_ID;
            item_owners_[ni].pool_slot = i;
        }
    }

    actors_.clear();
    actor_free_.clear();
    active_list_.clear();
    engaged_hostiles_.clear();
    for (auto& mc : engaged_mc_) mc = EngagedMicroCell{};
    engaged_mc_used_ = 0;
    engaged_mc_cache_clear();
    ++engaged_mc_dirty_gen_;
    external_actors_.clear();
    staged_site_actors_.clear();
    live_vehicles_.clear();
    engaged_cursor_ = 0;
    global_route_cursor_ = 0;
    route_sc_cursor_ = 0;
    spawn_cell_cursor_ = 0;
    max_vehicle_speed_u_ = 160.0f;
    worst_active_hostile_dist_ = 0.0;
    any_active_unengaged_hostile_ = false;
    eval_gen_ = 1;
    alive_actors_ = 0;
    for (int e = 0; e < saved_ext_n; ++e) {
        reserve_external_vehicle_item(saved_ext[e].id, saved_ext[e].gen, saved_ext[e].item);
    }
    for (size_t k = 0; k < POP_ACTOR_KIND_COUNT; ++k) {
        active_kind_count_[k] = 0;
        alive_ambient_kind_count_[k] = 0;
        worst_admitted_dist_[k] = 0.0;
    }
    amb_sleep_head_ = POP_INVALID_INDEX;
    amb_sleep_cursor_ = POP_INVALID_INDEX;
    amb_sleep_count_ = 0;
    routes_.clear();
    route_rt_.clear();
    route_sc_nodes_.clear();
    global_routes_.clear();
    for (auto& sc : route_supercells_) sc = RouteSuperCell{};
    route_sc_used_ = 0;
    route_probe_gen_ = 1;

    spawn_sites_.clear();
    site_next_.clear();
    due_heap_.clear();
    fired_events_.clear();
    eval_order_.clear();
    sleep_scratch_.clear();
    retire_scratch_.clear();
    retired_notify_.clear();
    grid_.clear();

    for (auto& e : entity_map_) e = EntityMapEntry{};
    entity_map_used_ = 0;
    for (auto& c : cell_dir_) c = CellBucket{};
    cell_dir_used_ = 0;

    origin_ = WorldPos{};
    current_tick_ = 0;
    last_focus_cell_ = CellKey{};
    last_scan_pos_ = WorldPos{};
    has_ticked_ = false;
    grid_anchored_ = false;
    auto_center_grid_ = true;
    cell_stripe_ = 0;
    next_event_seq_ = 1;
    tick_spawns_ = 0;
    tick_veh_spawns_ = 0;
    tick_native_acquires_ = 0;
    tick_native_releases_ = 0;
    tick_retires_ = 0;
    tick_promotes_ = 0;
    tick_demotes_ = 0;
    tick_updated_ = 0;

    snapshot_.native_items.clear();
    snapshot_.tier2_crowd.clear();
    snapshot_.epoch = epoch_;
    snapshot_.origin = origin_;
    snapshot_.tick = 0;
    snapshot_.classic_or_no_rock = !cfg_.tier2_allowed();
    snapshot_.tier0_count = 0;
    snapshot_.tier1_count = 0;
    snapshot_.tier2_count = 0;
    snapshot_.tier3_count = 0;
    snapshot_.ambient_slots_used = 0;
    snapshot_.ambient_slots_cap = static_cast<uint32_t>(slots_.size());
    snapshot_.spawns_this_tick = 0;
    snapshot_.retires_this_tick = 0;
    snapshot_.promotions_this_tick = 0;
    snapshot_.demotions_this_tick = 0;
    snapshot_.due_events_fired = 0;
    snapshot_.actors_updated_tick = 0;
    --mut_depth_;
}

void PopulationManager::release_level_storage() {
    // Never release backing storage when reset() is refused (active wired binding with live
    // reservations); callers must tear down through ScopedVehicleRegistryBinding::reload() or
    // detach_registry() first so live actors, grid nodes, and snapshots are never silently dropped!
    if (external_vehicle_binding_locked_ && has_external_vehicle_reservations()) {
        return;
    }
    reset();
    std::vector<WorldActor>().swap(actors_);
    std::vector<uint32_t>().swap(actor_free_);
    std::vector<uint32_t>().swap(active_list_);
    std::vector<uint32_t>().swap(engaged_hostiles_);
    std::vector<EngagedMicroCell>(64).swap(engaged_mc_);
    engaged_mc_used_ = 0;
    engaged_mc_cache_clear();
    ++engaged_mc_dirty_gen_;
    std::vector<uint32_t>().swap(external_actors_);
    std::vector<uint32_t>().swap(staged_site_actors_);
    std::vector<uint32_t>().swap(live_vehicles_);
    std::vector<ActorRoute>().swap(routes_);
    std::vector<RouteRuntime>().swap(route_rt_);
    std::vector<RouteScNode>().swap(route_sc_nodes_);
    std::vector<uint32_t>().swap(global_routes_);
    std::vector<RouteSuperCell>(64).swap(route_supercells_);
    route_sc_used_ = 0;
    std::vector<uint16_t>().swap(pending_release_slots_);
    std::vector<AmbientSpawnSite>().swap(spawn_sites_);
    std::vector<uint32_t>().swap(site_next_);
    std::vector<DueEvent>().swap(due_heap_);
    std::vector<DueEvent>().swap(fired_events_);
    std::vector<EvalItem>().swap(eval_order_);
    std::vector<EvalDecision>().swap(eval_decisions_);
    std::vector<uint32_t>().swap(sleep_scratch_);
    std::vector<uint32_t>().swap(retire_scratch_);
    std::vector<EntityId>().swap(retired_notify_);
    std::vector<EvalItem>().swap(cap_eval_scratch_);
    std::vector<uint32_t>().swap(cap_sleep_scratch_);
    std::vector<EntityMapEntry>(64).swap(entity_map_);
    std::vector<CellBucket>(64).swap(cell_dir_);
    entity_map_used_ = 0;
    cell_dir_used_ = 0;
    grid_.release_storage();
    std::vector<PopulationSnapshot::NativeItemView>().swap(snapshot_.native_items);
    std::vector<PopulationSnapshot::CrowdInstance>().swap(snapshot_.tier2_crowd);
}

void PopulationManager::set_config(const PopulationConfig& cfg) {
    cfg_ = cfg;
    if (external_vehicle_binding_locked_) {
        cfg_.external_vehicles_only = true;
    }
    if (cfg_.carrier_evict_min_blocks < POP_MIN_CARRIER_EVICT_BLOCKS) {
        cfg_.carrier_evict_min_blocks = POP_MIN_CARRIER_EVICT_BLOCKS;
    }
    if (cfg_.max_active_hostiles > POP_MAX_HOSTILE_ACTIVE) {
        cfg_.max_active_hostiles = POP_MAX_HOSTILE_ACTIVE;
    }
    if (cfg_.max_tier0_hostiles > cfg_.max_active_hostiles) {
        cfg_.max_tier0_hostiles = cfg_.max_active_hostiles;
    }
    if (cfg_.max_tier1_hostiles > cfg_.max_active_hostiles) {
        cfg_.max_tier1_hostiles = cfg_.max_active_hostiles;
    }
    // Enforce hard engine crowd ceilings so raised configs cannot explode single-cell latency or memory.
    if (cfg_.max_tier0_peds > 64u) cfg_.max_tier0_peds = 64u;
    if (cfg_.max_tier1_peds > 96u) cfg_.max_tier1_peds = 96u;
    if (cfg_.max_tier2_peds > POP_MAX_TIER2_PEDS) cfg_.max_tier2_peds = POP_MAX_TIER2_PEDS;
    if (cfg_.max_tier0_vehicles > 24u) cfg_.max_tier0_vehicles = 24u;
    if (cfg_.max_tier1_vehicles > 46u) cfg_.max_tier1_vehicles = 46u;
    if (cfg_.max_tier2_vehicles > POP_MAX_TIER2_VEHICLES) cfg_.max_tier2_vehicles = POP_MAX_TIER2_VEHICLES;

    const size_t want_active = static_cast<size_t>(cfg_.max_tier0_peds) + cfg_.max_tier1_peds +
                               cfg_.max_tier2_peds + cfg_.max_tier0_vehicles +
                               cfg_.max_tier1_vehicles + cfg_.max_tier2_vehicles +
                               cfg_.max_active_hostiles + 256u;
    if (want_active <= 65536u) {
        if (active_list_.capacity() < want_active)    active_list_.reserve(want_active);
        if (eval_order_.capacity() < want_active)     eval_order_.reserve(want_active);
        if (eval_decisions_.capacity() < want_active) eval_decisions_.reserve(want_active);
        if (sleep_scratch_.capacity() < want_active)  sleep_scratch_.reserve(want_active);
        if (retire_scratch_.capacity() < want_active) retire_scratch_.reserve(want_active);
        if (retired_notify_.capacity() < want_active) retired_notify_.reserve(want_active);
        const size_t want_t2 = static_cast<size_t>(cfg_.max_tier2_peds) + cfg_.max_tier2_vehicles + 64u;
        if (snapshot_.tier2_crowd.capacity() < want_t2) snapshot_.tier2_crowd.reserve(want_t2);
    }
    // Guard against rollover re-entrancy while enforcing Tier 2 eligibility and hostile cap!
    ++mut_depth_;
    sleep_disallowed_tier2_actors();
    enforce_active_hostile_cap();
    --mut_depth_;
    if (mut_depth_ == 0u && (has_ticked_ || !snapshot_.native_items.empty() || !snapshot_.tier2_crowd.empty())) {
        rebuild_snapshot(current_tick_);
    }
}

namespace {
constexpr int32_t POP_ENG_MC_UNITS = BLOCK_UNITS / 16;  // 64-unit micro-cell for immediate nearest engaged wake

CellKey engaged_mc_key_of(WorldPos p, int16_t layer) {
    int64_t cx = floor_div(p.x, POP_ENG_MC_UNITS);
    int64_t cz = floor_div(p.z, POP_ENG_MC_UNITS);
    constexpr int64_t kMaxMc = WORLD_MAX_ABS_UNITS / POP_ENG_MC_UNITS;
    if (cx < -kMaxMc) cx = -kMaxMc;
    if (cx >  kMaxMc) cx =  kMaxMc;
    if (cz < -kMaxMc) cz = -kMaxMc;
    if (cz >  kMaxMc) cz =  kMaxMc;
    return CellKey{static_cast<int32_t>(cx), static_cast<int32_t>(cz), layer};
}
}  // namespace

void PopulationManager::engaged_mc_grow(size_t new_cap) {
    new_cap = next_pow2_pop(new_cap);
    if (new_cap <= engaged_mc_.size()) return;
    std::vector<EngagedMicroCell> next(new_cap);
    const size_t mask = new_cap - 1;
    size_t used = 0;
    for (const auto& c : engaged_mc_) {
        if (!c.occupied) continue;
        size_t slot = static_cast<size_t>(cell_id(c.key)) & mask;
        while (next[slot].occupied) slot = (slot + 1) & mask;
        next[slot] = c;
        ++used;
    }
    engaged_mc_.swap(next);
    engaged_mc_used_ = used;
}

PopulationManager::EngagedMicroCell* PopulationManager::engaged_mc_find(CellKey k) {
    if (engaged_mc_.empty()) return nullptr;
    const size_t mask = engaged_mc_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!engaged_mc_[slot].occupied) return nullptr;
        if (engaged_mc_[slot].key == k) return &engaged_mc_[slot];
        slot = (slot + 1) & mask;
    }
}

PopulationManager::EngagedMicroCell& PopulationManager::engaged_mc_get_or_create(CellKey k) {
    if ((engaged_mc_used_ + 1) * 10 >= engaged_mc_.size() * 6) {
        engaged_mc_grow(engaged_mc_.size() * 2);
    }
    const size_t mask = engaged_mc_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!engaged_mc_[slot].occupied) {
            EngagedMicroCell mc{};
            mc.key = k;
            mc.head = POP_INVALID_INDEX;
            mc.cursor = POP_INVALID_INDEX;
            mc.count = 0;
            mc.occupied = true;
            engaged_mc_[slot] = mc;
            ++engaged_mc_used_;
            return engaged_mc_[slot];
        }
        if (engaged_mc_[slot].key == k) return engaged_mc_[slot];
        slot = (slot + 1) & mask;
    }
}

void PopulationManager::engaged_mc_erase(CellKey k) {
    if (engaged_mc_.empty()) return;
    const size_t mask = engaged_mc_.size() - 1;
    size_t i = static_cast<size_t>(cell_id(k)) & mask;
    while (engaged_mc_[i].occupied && !(engaged_mc_[i].key == k)) {
        i = (i + 1) & mask;
    }
    if (!engaged_mc_[i].occupied) return;
    size_t hole = i;
    size_t cur = (hole + 1) & mask;
    while (engaged_mc_[cur].occupied) {
        const size_t home = static_cast<size_t>(cell_id(engaged_mc_[cur].key)) & mask;
        const bool wraps_ok = (hole < cur) ? (home <= hole || home > cur)
                                           : (home <= hole && home > cur);
        if (wraps_ok) {
            engaged_mc_[hole] = engaged_mc_[cur];
            hole = cur;
        }
        cur = (cur + 1) & mask;
    }
    engaged_mc_[hole] = EngagedMicroCell{};
    if (engaged_mc_used_ > 0) --engaged_mc_used_;
}

void PopulationManager::engaged_mc_cache_clear() {
    for (size_t i = 0; i < kMcCacheSlots; ++i) {
        mc_cache_[i] = EngagedMcCacheSlot{};
    }
    mc_cache_lru_clock_ = 0;
}

void PopulationManager::engaged_mc_cache_on_sleep(uint32_t actor_idx, CellKey mk) {
    if (actor_idx >= actors_.size()) return;
    const WorldActor& a = actors_[actor_idx];
    for (size_t s = 0; s < kMcCacheSlots; ++s) {
        EngagedMcCacheSlot& slot = mc_cache_[s];
        if (!slot.valid || slot.gen != engaged_mc_dirty_gen_ || !(slot.key == mk)) continue;
        const double dx = detail::delta_d(a.pos.x, slot.focus.x);
        const double dz = detail::delta_d(a.pos.z, slot.focus.z);
        const double d2 = dx * dx + dz * dz;
        if (d2 > slot.unseen_bound_d2) continue;
        // Skip if already present.
        bool dup = false;
        for (uint32_t i = 0; i < slot.count; ++i) {
            if (slot.ids[i] == actor_idx) { dup = true; break; }
        }
        if (dup) continue;
        if (slot.count == 64u) {
            const uint32_t last = 63u;
            if (d2 > slot.d2s[last] || (d2 == slot.d2s[last] && a.entity_id >= slot.eids[last])) {
                if (d2 < slot.unseen_bound_d2) slot.unseen_bound_d2 = d2;
                continue;
            }
            if (slot.d2s[last] < slot.unseen_bound_d2) slot.unseen_bound_d2 = slot.d2s[last];
        }
        uint32_t pos = 0;
        while (pos < slot.count &&
               (slot.d2s[pos] < d2 || (slot.d2s[pos] == d2 && slot.eids[pos] < a.entity_id))) {
            ++pos;
        }
        const uint32_t new_count = (slot.count < 64u) ? (slot.count + 1u) : 64u;
        for (uint32_t j = new_count - 1u; j > pos; --j) {
            slot.ids[j]  = slot.ids[j - 1u];
            slot.d2s[j]  = slot.d2s[j - 1u];
            slot.eids[j] = slot.eids[j - 1u];
        }
        slot.ids[pos]  = actor_idx;
        slot.d2s[pos]  = d2;
        slot.eids[pos] = a.entity_id;
        slot.count     = new_count;
    }
}

void PopulationManager::engaged_mc_cache_on_wake(uint32_t actor_idx, CellKey mk) {
    for (size_t s = 0; s < kMcCacheSlots; ++s) {
        EngagedMcCacheSlot& slot = mc_cache_[s];
        if (!slot.valid || slot.gen != engaged_mc_dirty_gen_ || !(slot.key == mk)) continue;
        for (uint32_t i = 0; i < slot.count; ++i) {
            if (slot.ids[i] == actor_idx) {
                for (uint32_t j = i + 1u; j < slot.count; ++j) {
                    slot.ids[j - 1u]  = slot.ids[j];
                    slot.d2s[j - 1u]  = slot.d2s[j];
                    slot.eids[j - 1u] = slot.eids[j];
                }
                --slot.count;
                break;
            }
        }
    }
}

void PopulationManager::engaged_mc_link(uint32_t actor_idx, bool from_sleep) {
    (void)from_sleep;
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (!a.alive || a.in_eng_mc || !a.in_sleep_list) return;
    if (a.kind != ActorKind::HostileCreature || (a.pin_flags & PIN_HOSTILE_ENGAGED) == 0u) return;
    const CellKey mk = engaged_mc_key_of(a.pos, a.layer);
    EngagedMicroCell& mc = engaged_mc_get_or_create(mk);
    a.eng_mc_key = mk;
    a.eng_mc_prev = POP_INVALID_INDEX;
    a.eng_mc_next = mc.head;
    if (mc.head != POP_INVALID_INDEX) {
        actors_[mc.head].eng_mc_prev = actor_idx;
    }
    mc.head = actor_idx;
    ++mc.count;
    a.in_eng_mc = true;
    engaged_mc_cache_on_sleep(actor_idx, mk);
}

void PopulationManager::engaged_mc_unlink(uint32_t actor_idx, bool from_wake) {
    (void)from_wake;
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (!a.in_eng_mc) return;
    const CellKey mk = a.eng_mc_key;
    if (EngagedMicroCell* mc = engaged_mc_find(mk)) {
        if (mc->cursor == actor_idx) mc->cursor = a.eng_mc_next;
        if (a.eng_mc_prev != POP_INVALID_INDEX) actors_[a.eng_mc_prev].eng_mc_next = a.eng_mc_next;
        else mc->head = a.eng_mc_next;
        if (a.eng_mc_next != POP_INVALID_INDEX) actors_[a.eng_mc_next].eng_mc_prev = a.eng_mc_prev;
        if (mc->count > 0) --mc->count;
        if (mc->count == 0) engaged_mc_erase(mk);
    }
    a.eng_mc_prev = POP_INVALID_INDEX;
    a.eng_mc_next = POP_INVALID_INDEX;
    a.in_eng_mc = false;
    engaged_mc_cache_on_wake(actor_idx, mk);
}

void PopulationManager::engaged_hostiles_add(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (a.engaged_pos == POP_INVALID_INDEX) {
        a.engaged_pos = static_cast<uint32_t>(engaged_hostiles_.size());
        engaged_hostiles_.push_back(actor_idx);
    }
    if (a.in_sleep_list) engaged_mc_link(actor_idx);
}

void PopulationManager::engaged_hostiles_remove(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    engaged_mc_unlink(actor_idx);
    const uint32_t pos = a.engaged_pos;
    if (pos == POP_INVALID_INDEX || pos >= engaged_hostiles_.size()) return;
    const uint32_t last = engaged_hostiles_.back();
    engaged_hostiles_[pos] = last;
    actors_[last].engaged_pos = pos;
    engaged_hostiles_.pop_back();
    a.engaged_pos = POP_INVALID_INDEX;
}

void PopulationManager::external_actors_add(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (a.external_pos != POP_INVALID_INDEX) return;
    a.external_pos = static_cast<uint32_t>(external_actors_.size());
    external_actors_.push_back(actor_idx);
}

void PopulationManager::external_actors_remove(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    const uint32_t pos = a.external_pos;
    if (pos == POP_INVALID_INDEX || pos >= external_actors_.size()) return;
    const uint32_t last = external_actors_.back();
    external_actors_[pos] = last;
    actors_[last].external_pos = pos;
    external_actors_.pop_back();
    a.external_pos = POP_INVALID_INDEX;
}

void PopulationManager::staged_site_actors_add(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (a.staged_site_pos != POP_INVALID_INDEX) return;
    a.staged_site_pos = static_cast<uint32_t>(staged_site_actors_.size());
    staged_site_actors_.push_back(actor_idx);
}

void PopulationManager::staged_site_actors_remove(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    const uint32_t pos = a.staged_site_pos;
    if (pos == POP_INVALID_INDEX || pos >= staged_site_actors_.size()) return;
    const uint32_t last = staged_site_actors_.back();
    staged_site_actors_[pos] = last;
    actors_[last].staged_site_pos = pos;
    staged_site_actors_.pop_back();
    a.staged_site_pos = POP_INVALID_INDEX;
}

void PopulationManager::live_vehicles_add(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (a.vehicle_list_pos != POP_INVALID_INDEX) return;
    a.vehicle_list_pos = static_cast<uint32_t>(live_vehicles_.size());
    live_vehicles_.push_back(actor_idx);
}

void PopulationManager::live_vehicles_remove(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    const uint32_t pos = a.vehicle_list_pos;
    if (pos == POP_INVALID_INDEX || pos >= live_vehicles_.size()) return;
    const uint32_t last = live_vehicles_.back();
    live_vehicles_[pos] = last;
    actors_[last].vehicle_list_pos = pos;
    live_vehicles_.pop_back();
    a.vehicle_list_pos = POP_INVALID_INDEX;
}

bool PopulationManager::for_each_live_vehicle(VehicleVisitorFn fn, void* ctx) const {
    if (!fn) return true;
    for (uint32_t idx : live_vehicles_) {
        if (idx >= actors_.size() || !actors_[idx].alive) continue;
        if (!fn(actors_[idx], ctx)) return false;
    }
    return true;
}

uint32_t PopulationManager::count_live_hostile_slots(EntityId exclude) const {
    uint32_t n = 0;
    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (!a.alive || a.kind != ActorKind::HostileCreature || a.entity_id == exclude) continue;
        if (a.fixed_native) {
            // Only count fixed hostiles actively holding a live Tier 0/1 slot (not losers retired in Pass 6B!).
            if (a.tier == SimTier::Tier0 || a.tier == SimTier::Tier1) ++n;
        } else if (a.slot_handle.valid()) {
            const PooledSlot* ps = resolve_slot(a.slot_handle);
            if (ps && ps->bridge_active) ++n;
        }
    }
    // Also count any bridge-active pooled slot held by a hostile not currently in active_list_ (defense-in-depth).
    for (const PooledSlot& s : slots_) {
        if (!s.occupied || !s.bridge_active || s.pending_release || s.owner_entity == exclude) continue;
        if (s.owner_actor != POP_INVALID_INDEX && s.owner_actor < actors_.size()) {
            const WorldActor& a = actors_[s.owner_actor];
            if (a.alive && a.kind == ActorKind::HostileCreature && a.active_pos == POP_INVALID_INDEX) {
                ++n;
            }
        }
    }
    return n;
}

void PopulationManager::sleep_disallowed_tier2_actors() {
    if (cfg_.tier2_allowed()) return;
    ++mut_depth_;
    cap_sleep_scratch_.clear();
    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (a.alive && a.tier == SimTier::Tier2) {
            cap_sleep_scratch_.push_back(idx);
        }
    }
    for (uint32_t idx : cap_sleep_scratch_) {
        if (idx < actors_.size() && actors_[idx].alive) {
            sleep_actor(idx);
        }
    }
    --mut_depth_;
}

void PopulationManager::capture_route_pose_now(WorldActor& a, uint32_t actor_idx) {
    if (a.route_id == POP_INVALID_ROUTE || a.route_id >= routes_.size()) return;
    if (a.route_suspended || (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u) return;
    const uint64_t dt = (current_tick_ >= a.last_sim_tick) ? (current_tick_ - a.last_sim_tick) : 0;
    if (dt > 0) {
        if (a.kind == ActorKind::Vehicle && !a.in_sleep_list) {
            step_vehicle_route(a, actor_idx, current_tick_);
            return;
        }
        a.route_phase += static_cast<double>(dt);
        const RouteSample rs = routes_[a.route_id].evaluate(a.route_phase);
        a.pos = apply_lateral_offset(rs.pos, rs.yaw_rad, a.lateral_offset_u);
        a.yaw_rad = rs.yaw_rad;
        a.vx = rs.vx;
        a.vz = rs.vz;
        a.clip_id = rs.clip_id;
        a.phase = rs.anim_phase;
        a.last_sim_tick = current_tick_;
        const CellKey nc = cell_of(a.pos, a.layer);
        if (nc != a.cell) {
            if (a.in_sleep_list) {
                sleep_list_unlink(actor_idx);
                a.cell = nc;
                sleep_list_link(actor_idx);
            } else {
                a.cell = nc;
            }
        }
        if (a.grid_node != GRID_INVALID_NODE) {
            int32_t rhx = a.half_x, rhz = a.half_z;
            oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
            grid_.update(a.grid_node, a.pos, rhx, a.half_y, rhz);
        }
    }
}

void PopulationManager::enforce_active_hostile_cap() {
    ++mut_depth_;
    const uint32_t cap_total = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
    const uint32_t cap_t0 = std::min<uint32_t>(cfg_.max_tier0_hostiles, std::min<uint32_t>(cap_total, 32u));

    // First synchronously release any pooled slot held by a sleeping hostile (prelease-then-register defense!).
    for (uint16_t si = 0; si < static_cast<uint16_t>(slots_.size()); ++si) {
        const PooledSlot& s = slots_[si];
        if (!s.occupied || s.pending_release) continue;
        if (s.owner_actor != POP_INVALID_INDEX && s.owner_actor < actors_.size()) {
            const WorldActor& a = actors_[s.owner_actor];
            if (a.alive && a.kind == ActorKind::HostileCreature &&
                (a.in_sleep_list || a.tier == SimTier::Tier3 || a.active_pos == POP_INVALID_INDEX)) {
                release_slot_internal(si);
            }
        }
    }

    cap_eval_scratch_.clear();
    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (!a.alive || a.kind != ActorKind::HostileCreature) continue;
        const uint8_t prio = ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u || a.promote_requested)
                           ? 0 : ((a.pin_flags != PIN_NONE) ? 1 : 2);
        cap_eval_scratch_.push_back(EvalItem{idx, horiz_dist_u(a.pos, last_scan_pos_), prio, a.entity_id});
    }
    if (!cap_eval_scratch_.empty()) {
        std::sort(cap_eval_scratch_.begin(), cap_eval_scratch_.end(), [](const EvalItem& a, const EvalItem& b) {
            if (a.priority != b.priority) return a.priority < b.priority;
            if (a.dist_u != b.dist_u) return a.dist_u < b.dist_u;
            return a.entity_id < b.entity_id;
        });

        cap_sleep_scratch_.clear();
        uint32_t kept = 0;
        for (const EvalItem& item : cap_eval_scratch_) {
            WorldActor& a = actors_[item.actor_idx];
            if (!a.alive) continue;
            const bool has_carrier = a.fixed_native ||
                                     (a.slot_handle.valid() && resolve_slot(a.slot_handle) != nullptr);
            if (kept < cap_total && has_carrier && (a.tier == SimTier::Tier0 || a.tier == SimTier::Tier1)) {
                if (a.tier == SimTier::Tier0 && kept >= cap_t0) {
                    a.tier = SimTier::Tier1;
                }
                ++kept;
            } else {
                if (a.slot_handle.valid()) {
                    const SlotHandle h = a.slot_handle;
                    a.slot_handle = SlotHandle{};
                    if (resolve_slot(h) != nullptr) {
                        release_slot_internal(h.slot);
                    }
                }
                cap_sleep_scratch_.push_back(item.actor_idx);
            }
        }
        for (uint32_t idx : cap_sleep_scratch_) {
            if (idx < actors_.size() && actors_[idx].alive) {
                sleep_actor(idx);
            }
        }
    }
    --mut_depth_;
}

void PopulationManager::advance_epoch_for_rollover() {
    epoch_ = next_monotonic_epoch();
    for (uint16_t i = 0; i < static_cast<uint16_t>(slots_.size()); ++i) {
        PooledSlot& s = slots_[i];
        if (s.occupied && s.external_pin) {
            // Preserve unrelated active external leases' current epoch so their holders can still release.
            continue;
        }
        s.epoch = epoch_;
        if (!s.occupied) {
            s.generation = 1;
        } else if (s.owner_actor != POP_INVALID_INDEX && s.owner_actor < actors_.size()) {
            WorldActor& a = actors_[s.owner_actor];
            if (a.alive && a.slot_handle.slot == i) {
                a.slot_handle.epoch = epoch_;
            }
        }
    }
    // Never run nested cap enforcement or snapshot rebuild while ANY mutation or release is in flight!
    if (mut_depth_ == 0u) {
        enforce_active_hostile_cap();
        rebuild_snapshot(current_tick_);
    }
}

void PopulationManager::on_origin_rebase(WorldPos new_origin, uint32_t new_epoch) {
    ++mut_depth_;
    drain_all_pending_releases();

    uint32_t next_e = next_monotonic_epoch();
    if (new_epoch > next_e) {
        next_e = new_epoch;
        uint32_t cur = global_epoch_counter().load(std::memory_order_relaxed);
        while (cur < next_e &&
               !global_epoch_counter().compare_exchange_weak(cur, next_e, std::memory_order_relaxed)) {
        }
    }
    if (next_e <= epoch_) {
        next_e = epoch_ + 1u;
        if (next_e == 0u) next_e = 1u;
    }

    origin_ = new_origin;
    epoch_ = next_e;
    grid_.set_window_origin(new_origin);
    grid_anchored_ = true;
    auto_center_grid_ = false;

    for (uint16_t i = 0; i < static_cast<uint16_t>(slots_.size()); ++i) {
        PooledSlot& s = slots_[i];
        if (!s.occupied) {
            s.epoch = epoch_;
            continue;
        }
        if (s.external_pin || s.owner_actor == POP_INVALID_INDEX || s.owner_actor >= actors_.size()) {
            release_slot_internal(i);
            s.epoch = epoch_;
            continue;
        }
        const uint32_t aidx = s.owner_actor;
        WorldActor& a = actors_[aidx];
        if (a.alive && a.pin_flags != PIN_NONE) {
            s.epoch = epoch_;
            a.slot_handle.epoch = epoch_;
        } else {
            release_slot_internal(i);
            s.epoch = epoch_;
            if (a.alive) {
                sleep_actor(aidx);
            }
        }
    }

    // Rebase MUST enforce both Tier 2 mode eligibility and the single hostile admission gate!
    sleep_disallowed_tier2_actors();
    enforce_active_hostile_cap();
    --mut_depth_;
    if (mut_depth_ == 0u) {
        rebuild_snapshot(current_tick_);
    }
}

// --- Zero-tombstone EntityId -> actor_idx open-addressed hash table (Knuth Algorithm R) ---

void PopulationManager::entity_map_grow(size_t new_cap) {
    new_cap = next_pow2_pop(new_cap);
    if (new_cap <= entity_map_.size()) return;
    std::vector<EntityMapEntry> next(new_cap);
    const size_t mask = new_cap - 1;
    size_t used = 0;
    for (const auto& e : entity_map_) {
        if (!e.occupied) continue;
        size_t slot = static_cast<size_t>(mix_u64(e.id)) & mask;
        while (next[slot].occupied) slot = (slot + 1) & mask;
        next[slot] = e;
        ++used;
    }
    entity_map_.swap(next);
    entity_map_used_ = used;
}

void PopulationManager::entity_map_insert(EntityId id, uint32_t actor_idx) {
    if ((entity_map_used_ + 1) * 10 >= entity_map_.size() * 6) {
        entity_map_grow(entity_map_.size() * 2);
    }
    const size_t mask = entity_map_.size() - 1;
    size_t slot = static_cast<size_t>(mix_u64(id)) & mask;
    for (;;) {
        if (!entity_map_[slot].occupied) {
            entity_map_[slot] = EntityMapEntry{id, actor_idx, true};
            ++entity_map_used_;
            return;
        }
        if (entity_map_[slot].id == id) {
            entity_map_[slot].actor_idx = actor_idx;
            return;
        }
        slot = (slot + 1) & mask;
    }
}

void PopulationManager::entity_map_erase(EntityId id) {
    if (entity_map_.empty()) return;
    const size_t mask = entity_map_.size() - 1;
    size_t i = static_cast<size_t>(mix_u64(id)) & mask;
    while (entity_map_[i].occupied && entity_map_[i].id != id) {
        i = (i + 1) & mask;
    }
    if (!entity_map_[i].occupied) return;

    size_t hole = i;
    size_t cur = (hole + 1) & mask;
    while (entity_map_[cur].occupied) {
        const size_t home = static_cast<size_t>(mix_u64(entity_map_[cur].id)) & mask;
        const bool wraps_ok = (hole < cur) ? (home <= hole || home > cur)
                                           : (home <= hole && home > cur);
        if (wraps_ok) {
            entity_map_[hole] = entity_map_[cur];
            hole = cur;
        }
        cur = (cur + 1) & mask;
    }
    entity_map_[hole] = EntityMapEntry{};
    if (entity_map_used_ > 0) --entity_map_used_;
}

uint32_t PopulationManager::entity_map_find(EntityId id) const {
    if (id == INVALID_ID || entity_map_.empty()) return POP_INVALID_INDEX;
    if (id > 0u && id <= static_cast<EntityId>(actors_.size())) {
        const uint32_t hint = static_cast<uint32_t>(id - 1u);
        if (actors_[hint].alive && actors_[hint].entity_id == id) return hint;
    }
    const size_t mask = entity_map_.size() - 1;
    size_t slot = static_cast<size_t>(mix_u64(id)) & mask;
    for (;;) {
        if (!entity_map_[slot].occupied) return POP_INVALID_INDEX;
        if (entity_map_[slot].id == id) return entity_map_[slot].actor_idx;
        slot = (slot + 1) & mask;
    }
}

// --- Zero-tombstone CellKey -> CellBucket directory (Knuth Algorithm R, reclaims empty cells) ---

void PopulationManager::cell_dir_grow(size_t new_cap) {
    new_cap = next_pow2_pop(new_cap);
    if (new_cap <= cell_dir_.size()) return;
    std::vector<CellBucket> next(new_cap);
    const size_t mask = new_cap - 1;
    size_t used = 0;
    for (const auto& c : cell_dir_) {
        if (!c.occupied) continue;
        size_t slot = static_cast<size_t>(cell_id(c.key)) & mask;
        while (next[slot].occupied) slot = (slot + 1) & mask;
        next[slot] = c;
        ++used;
    }
    cell_dir_.swap(next);
    cell_dir_used_ = used;
}

PopulationManager::CellBucket* PopulationManager::cell_dir_find(CellKey k) {
    if (cell_dir_.empty()) return nullptr;
    const size_t mask = cell_dir_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!cell_dir_[slot].occupied) return nullptr;
        if (cell_dir_[slot].key == k) return &cell_dir_[slot];
        slot = (slot + 1) & mask;
    }
}

const PopulationManager::CellBucket* PopulationManager::cell_dir_find(CellKey k) const {
    if (cell_dir_.empty()) return nullptr;
    const size_t mask = cell_dir_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!cell_dir_[slot].occupied) return nullptr;
        if (cell_dir_[slot].key == k) return &cell_dir_[slot];
        slot = (slot + 1) & mask;
    }
}

PopulationManager::CellBucket& PopulationManager::cell_dir_get_or_create(CellKey k) {
    if ((cell_dir_used_ + 1) * 10 >= cell_dir_.size() * 6) {
        cell_dir_grow(cell_dir_.size() * 2);
    }
    const size_t mask = cell_dir_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!cell_dir_[slot].occupied) {
            CellBucket cb{};
            cb.key = k;
            cb.occupied = true;
            cell_dir_[slot] = cb;
            ++cell_dir_used_;
            return cell_dir_[slot];
        }
        if (cell_dir_[slot].key == k) return cell_dir_[slot];
        slot = (slot + 1) & mask;
    }
}

void PopulationManager::cell_dir_erase(CellKey k) {
    if (cell_dir_.empty()) return;
    const size_t mask = cell_dir_.size() - 1;
    size_t i = static_cast<size_t>(cell_id(k)) & mask;
    while (cell_dir_[i].occupied && !(cell_dir_[i].key == k)) {
        i = (i + 1) & mask;
    }
    if (!cell_dir_[i].occupied) return;

    size_t hole = i;
    size_t cur = (hole + 1) & mask;
    while (cell_dir_[cur].occupied) {
        const size_t home = static_cast<size_t>(cell_id(cell_dir_[cur].key)) & mask;
        const bool wraps_ok = (hole < cur) ? (home <= hole || home > cur)
                                           : (home <= hole && home > cur);
        if (wraps_ok) {
            cell_dir_[hole] = cell_dir_[cur];
            hole = cur;
        }
        cur = (cur + 1) & mask;
    }
    cell_dir_[hole] = CellBucket{};
    if (cell_dir_used_ > 0) --cell_dir_used_;
}

// --- Zero-tombstone supercell index for moving routes (64x64-block supercells) ---

namespace {
constexpr int32_t POP_ROUTE_SC_UNITS = 64 * BLOCK_UNITS;  // 65536 units

CellKey route_sc_key_of(int64_t x, int64_t z) {
    int64_t cx = floor_div(x, POP_ROUTE_SC_UNITS);
    int64_t cz = floor_div(z, POP_ROUTE_SC_UNITS);
    constexpr int64_t kMaxSc = WORLD_MAX_ABS_UNITS / POP_ROUTE_SC_UNITS;
    if (cx < -kMaxSc) cx = -kMaxSc;
    if (cx >  kMaxSc) cx =  kMaxSc;
    if (cz < -kMaxSc) cz = -kMaxSc;
    if (cz >  kMaxSc) cz =  kMaxSc;
    return CellKey{static_cast<int32_t>(cx), static_cast<int32_t>(cz), 2};
}
}  // namespace

void PopulationManager::route_sc_grow(size_t new_cap) {
    new_cap = next_pow2_pop(new_cap);
    if (new_cap <= route_supercells_.size()) return;
    std::vector<RouteSuperCell> next(new_cap);
    const size_t mask = new_cap - 1;
    size_t used = 0;
    for (const auto& c : route_supercells_) {
        if (!c.occupied) continue;
        size_t slot = static_cast<size_t>(cell_id(c.key)) & mask;
        while (next[slot].occupied) slot = (slot + 1) & mask;
        next[slot] = c;
        ++used;
    }
    route_supercells_.swap(next);
    route_sc_used_ = used;
}

PopulationManager::RouteSuperCell* PopulationManager::route_sc_find(CellKey k) {
    if (route_supercells_.empty()) return nullptr;
    const size_t mask = route_supercells_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!route_supercells_[slot].occupied) return nullptr;
        if (route_supercells_[slot].key == k) return &route_supercells_[slot];
        slot = (slot + 1) & mask;
    }
}

PopulationManager::RouteSuperCell& PopulationManager::route_sc_get_or_create(CellKey k) {
    if ((route_sc_used_ + 1) * 10 >= route_supercells_.size() * 6) {
        route_sc_grow(route_supercells_.size() * 2);
    }
    const size_t mask = route_supercells_.size() - 1;
    size_t slot = static_cast<size_t>(cell_id(k)) & mask;
    for (;;) {
        if (!route_supercells_[slot].occupied) {
            RouteSuperCell sc{};
            sc.key = k;
            sc.head = POP_INVALID_INDEX;
            sc.scan_cursor = POP_INVALID_INDEX;
            sc.occupied = true;
            route_supercells_[slot] = sc;
            ++route_sc_used_;
            return route_supercells_[slot];
        }
        if (route_supercells_[slot].key == k) return route_supercells_[slot];
        slot = (slot + 1) & mask;
    }
}

void PopulationManager::index_route_supercells(uint32_t route_id) {
    if (route_id >= routes_.size()) return;
    const ActorRoute& rt = routes_[route_id];
    if (!rt.has_motion) return;
    const CellKey c0 = route_sc_key_of(rt.bounds_min.x, rt.bounds_min.z);
    const CellKey c1 = route_sc_key_of(rt.bounds_max.x, rt.bounds_max.z);
    const int64_t nx = static_cast<int64_t>(c1.cx) - static_cast<int64_t>(c0.cx) + 1;
    const int64_t nz = static_cast<int64_t>(c1.cz) - static_cast<int64_t>(c0.cz) + 1;
    if (nx <= 0 || nz <= 0 || nx * nz > 64) {
        global_routes_.push_back(route_id);
        return;
    }
    for (int32_t cz = c0.cz; cz <= c1.cz; ++cz) {
        for (int32_t cx = c0.cx; cx <= c1.cx; ++cx) {
            RouteSuperCell& sc = route_sc_get_or_create(CellKey{cx, cz, 2});
            const uint32_t nidx = static_cast<uint32_t>(route_sc_nodes_.size());
            route_sc_nodes_.push_back(RouteScNode{route_id, sc.head});
            sc.head = nidx;
        }
    }
}

void PopulationManager::route_sleep_link(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.alive || !a.in_sleep_list || a.in_route_sleep) return;
    if (a.route_id == POP_INVALID_ROUTE || a.route_id >= routes_.size()) return;
    if (!routes_[a.route_id].has_motion) return;
    if (a.route_suspended || (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u) return;

    RouteRuntime& rr = route_rt_[a.route_id];
    a.route_sleep_prev = POP_INVALID_INDEX;
    a.route_sleep_next = rr.sleep_head;
    if (rr.sleep_head != POP_INVALID_INDEX) {
        actors_[rr.sleep_head].route_sleep_prev = actor_idx;
    }
    rr.sleep_head = actor_idx;
    ++rr.sleep_count;
    a.in_route_sleep = true;
}

void PopulationManager::route_sleep_unlink(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.in_route_sleep) return;
    if (a.route_id < route_rt_.size()) {
        RouteRuntime& rr = route_rt_[a.route_id];
        if (rr.sleep_cursor == actor_idx) {
            rr.sleep_cursor = a.route_sleep_next;
        }
        if (a.route_sleep_prev != POP_INVALID_INDEX) {
            actors_[a.route_sleep_prev].route_sleep_next = a.route_sleep_next;
        } else {
            rr.sleep_head = a.route_sleep_next;
        }
        if (a.route_sleep_next != POP_INVALID_INDEX) {
            actors_[a.route_sleep_next].route_sleep_prev = a.route_sleep_prev;
        }
        if (rr.sleep_count > 0) --rr.sleep_count;
    }
    a.route_sleep_prev = POP_INVALID_INDEX;
    a.route_sleep_next = POP_INVALID_INDEX;
    a.in_route_sleep = false;
}

void PopulationManager::amb_sleep_link(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.alive || !a.ambient || !a.in_sleep_list || a.in_amb_sleep) return;
    a.amb_sleep_prev = POP_INVALID_INDEX;
    a.amb_sleep_next = amb_sleep_head_;
    if (amb_sleep_head_ != POP_INVALID_INDEX) {
        actors_[amb_sleep_head_].amb_sleep_prev = actor_idx;
    }
    amb_sleep_head_ = actor_idx;
    ++amb_sleep_count_;
    a.in_amb_sleep = true;
}

void PopulationManager::amb_sleep_unlink(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.in_amb_sleep) return;
    if (amb_sleep_cursor_ == actor_idx) {
        amb_sleep_cursor_ = a.amb_sleep_next;
    }
    if (a.amb_sleep_prev != POP_INVALID_INDEX) {
        actors_[a.amb_sleep_prev].amb_sleep_next = a.amb_sleep_next;
    } else {
        amb_sleep_head_ = a.amb_sleep_next;
    }
    if (a.amb_sleep_next != POP_INVALID_INDEX) {
        actors_[a.amb_sleep_next].amb_sleep_prev = a.amb_sleep_prev;
    }
    if (amb_sleep_count_ > 0) --amb_sleep_count_;
    a.amb_sleep_prev = POP_INVALID_INDEX;
    a.amb_sleep_next = POP_INVALID_INDEX;
    a.in_amb_sleep = false;
}

void PopulationManager::sleep_list_link(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (a.in_sleep_list) return;
    const size_t ki = static_cast<size_t>(a.kind);
    CellBucket& b = cell_dir_get_or_create(a.cell);
    a.sleep_prev = POP_INVALID_INDEX;
    a.sleep_next = b.sleep_head[ki];
    if (b.sleep_head[ki] != POP_INVALID_INDEX) {
        actors_[b.sleep_head[ki]].sleep_prev = actor_idx;
    }
    b.sleep_head[ki] = actor_idx;
    ++b.sleep_count;
    a.in_sleep_list = true;
    route_sleep_link(actor_idx);
    amb_sleep_link(actor_idx);
    engaged_mc_link(actor_idx);
}

void PopulationManager::sleep_list_unlink(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.in_sleep_list) return;
    engaged_mc_unlink(actor_idx);
    route_sleep_unlink(actor_idx);
    amb_sleep_unlink(actor_idx);
    const size_t ki = static_cast<size_t>(a.kind);
    if (CellBucket* b = cell_dir_find(a.cell)) {
        if (b->scan_cursor[ki] == actor_idx) {
            b->scan_cursor[ki] = a.sleep_next;
        }
        if (a.sleep_prev != POP_INVALID_INDEX) actors_[a.sleep_prev].sleep_next = a.sleep_next;
        else b->sleep_head[ki] = a.sleep_next;
        if (a.sleep_next != POP_INVALID_INDEX) actors_[a.sleep_next].sleep_prev = a.sleep_prev;
        if (b->sleep_count > 0) --b->sleep_count;
        if (b->sleep_count == 0 && b->site_head == POP_INVALID_INDEX) {
            cell_dir_erase(a.cell);
        }
    }
    a.sleep_prev = POP_INVALID_INDEX;
    a.sleep_next = POP_INVALID_INDEX;
    a.in_sleep_list = false;
}

void PopulationManager::active_list_add(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (a.active_pos != POP_INVALID_INDEX) return;
    a.active_pos = static_cast<uint32_t>(active_list_.size());
    active_list_.push_back(actor_idx);
    ++active_kind_count_[static_cast<size_t>(a.kind)];
}

void PopulationManager::active_list_remove(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    const uint32_t pos = a.active_pos;
    if (pos == POP_INVALID_INDEX || pos >= active_list_.size()) return;
    const uint32_t last = active_list_.back();
    active_list_[pos] = last;
    actors_[last].active_pos = pos;
    active_list_.pop_back();
    a.active_pos = POP_INVALID_INDEX;
    const size_t ki = static_cast<size_t>(a.kind);
    if (active_kind_count_[ki] > 0) --active_kind_count_[ki];
}

void PopulationManager::link_actor_grid(WorldActor& a, uint32_t actor_idx) {
    const bool hazard = (a.pin_flags & PIN_VEHICLE_HAZARD) != 0u;
    int32_t rhx = a.half_x, rhz = a.half_z;
    oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
    if (a.grid_node != GRID_INVALID_NODE) {
        grid_.update(a.grid_node, a.pos, rhx, a.half_y, rhz);
        grid_.set_always_queryable(a.grid_node, hazard);
        return;
    }
    a.grid_node = grid_.insert(grid_category_for(a.kind), a.entity_id, actor_idx,
                               a.pos, rhx, a.half_y, rhz, hazard);
}

void PopulationManager::unlink_actor_grid(WorldActor& a) {
    if (a.grid_node != GRID_INVALID_NODE) {
        grid_.remove(a.grid_node);
        a.grid_node = GRID_INVALID_NODE;
    }
}

void PopulationManager::probe_overlapping_routes(const CameraView& view, uint64_t tick_num) {
    if (route_sc_used_ == 0 && global_routes_.empty()) return;

    const double wake_r_u = static_cast<double>(
        cfg_.tier2_allowed() ? cfg_.tier2_radius_blocks : cfg_.tier1_radius_blocks) * BLOCK_UNITS;
    const double t0_u = static_cast<double>(cfg_.tier0_radius_blocks) * BLOCK_UNITS;
    const double hyst_u = static_cast<double>(cfg_.tier_hysteresis_blocks) * BLOCK_UNITS;

    const int64_t r_pad = static_cast<int64_t>(std::ceil(wake_r_u)) + BLOCK_UNITS;
    const int64_t wx0 = detail::sat_sub_i64(view.focus_pos.x, r_pad);
    const int64_t wx1 = detail::sat_add_i64(view.focus_pos.x, r_pad);
    const int64_t wz0 = detail::sat_sub_i64(view.focus_pos.z, r_pad);
    const int64_t wz1 = detail::sat_add_i64(view.focus_pos.z, r_pad);

    const uint32_t base_budget = (cfg_.max_sleep_probes_per_tick > 0) ? cfg_.max_sleep_probes_per_tick : 128u;
    const uint32_t aux_budget = std::max<uint32_t>(32u, base_budget / 4u);
    uint32_t probe_rem[POP_ACTOR_KIND_COUNT] = {base_budget, aux_budget, aux_budget, aux_budget};
    uint32_t swap_wakes_rem = 16u;
    uint32_t route_visits_rem = std::max<uint32_t>(128u, base_budget);
    uint32_t eval_rem = std::max<uint32_t>(128u, base_budget);
    const CellKey focus_cell = cell_of(view.focus_pos, view.focus_layer);

    ++route_probe_gen_;
    if (route_probe_gen_ == 0u) route_probe_gen_ = 1u;
    const uint32_t gen = route_probe_gen_;

    auto probe_route = [&](uint32_t rid, uint32_t& class_eval_rem, uint32_t per_route_cap) {
        if (rid >= routes_.size() || route_visits_rem == 0u || class_eval_rem == 0u || eval_rem == 0u) return;
        RouteRuntime& rr = route_rt_[rid];
        if (rr.last_probed_gen == gen) return;
        rr.last_probed_gen = gen;
        --route_visits_rem;
        if (rr.sleep_count == 0 || rr.sleep_head == POP_INVALID_INDEX) return;

        // Time-aware skip for distant single-actor routes while focus stays in same cell.
        if (rr.sleep_count == 1 && rr.last_check_focus == focus_cell && tick_num < rr.next_check_tick) {
            return;
        }

        const ActorRoute& rt = routes_[rid];
        if (rt.bounds_max.x < wx0 || rt.bounds_min.x > wx1 ||
            rt.bounds_max.z < wz0 || rt.bounds_min.z > wz1) {
            return;
        }

        uint32_t cur = (rr.sleep_cursor != POP_INVALID_INDEX) ? rr.sleep_cursor : rr.sleep_head;
        uint32_t visited = 0;
        const uint32_t avail_eval = std::min(class_eval_rem, eval_rem);
        const uint32_t max_steps = std::min<uint32_t>(rr.sleep_count, std::min<uint32_t>(avail_eval, per_route_cap));
        bool wrapped = false;
        bool woke_any = false;
        double min_outside_u = 1e30;

        while (cur != POP_INVALID_INDEX && visited < max_steps && class_eval_rem > 0u && eval_rem > 0u) {
            WorldActor& a = actors_[cur];
            const uint32_t nxt = a.route_sleep_next;
            ++visited;

            const size_t ki = static_cast<size_t>(a.kind);
            const uint32_t cap = admission_cap_for(a.kind);
            const bool has_open = (active_kind_count_[ki] < cap);
            if (!has_open && probe_rem[ki] == 0) {
                cur = nxt;
                if (cur == POP_INVALID_INDEX && !wrapped) {
                    wrapped = true;
                    cur = rr.sleep_head;
                    if (cur == rr.sleep_cursor) break;
                }
                continue;
            }
            if (!has_open && probe_rem[ki] > 0) --probe_rem[ki];
            --class_eval_rem;
            --eval_rem;

            const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
            const RouteSample rs = rt.evaluate(a.route_phase + static_cast<double>(dt));
            const double dist_u = horiz_dist_u(rs.pos, view.focus_pos);
            if (dist_u > wake_r_u) {
                const double outside = dist_u - wake_r_u;
                if (outside < min_outside_u) min_outside_u = outside;
            } else {
                min_outside_u = 0.0;
            }
            const bool same_layer = (a.layer == view.focus_layer);
            const bool in_range = same_layer && (dist_u <= wake_r_u);
            const bool pinned_or_promoted = (a.pin_flags != PIN_NONE) || a.promote_requested;

            bool should_wake = false;
            if (pinned_or_promoted && (in_range || (a.pin_flags & PIN_VEHICLE_HAZARD) != 0u)) {
                if (a.kind == ActorKind::HostileCreature && !has_open) {
                    const bool req_eng = ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u) || a.promote_requested;
                    if (swap_wakes_rem > 0 &&
                        ((req_eng && any_active_unengaged_hostile_) || dist_u + 0.5 < worst_active_hostile_dist_)) {
                        should_wake = true;
                        --swap_wakes_rem;
                    }
                } else {
                    should_wake = true;
                }
            } else if (in_range) {
                if (has_open) {
                    should_wake = true;
                } else {
                    const double margin = (dist_u <= t0_u) ? 256.0 : hyst_u;
                    if (swap_wakes_rem > 0 && dist_u + margin < worst_admitted_dist_[ki]) {
                        should_wake = true;
                        --swap_wakes_rem;
                    }
                }
            }

            if (should_wake) {
                wake_actor(cur, tick_num);
                woke_any = true;
            }

            if (nxt != POP_INVALID_INDEX) {
                cur = nxt;
            } else if (!wrapped) {
                wrapped = true;
                cur = rr.sleep_head;
                if (cur == rr.sleep_cursor) break;
            } else {
                break;
            }
        }
        rr.sleep_cursor = cur;
        const double safe_skip_margin = static_cast<double>(CELL_UNITS * 2);
        if (rr.sleep_count == 1 && !woke_any && min_outside_u > safe_skip_margin && min_outside_u < 1e29) {
            const double spd = std::max<double>(1.0, static_cast<double>(rt.speed_u_per_tick));
            const uint64_t skip = static_cast<uint64_t>((min_outside_u - safe_skip_margin) / spd);
            rr.next_check_tick = tick_num + std::min<uint64_t>(skip, 256ull);
            rr.last_check_focus = focus_cell;
        } else {
            rr.next_check_tick = 0;
        }
    };

    // Reserve a fair dedicated visit + eval slice for global_routes_ so busy local supercells or
    // shared multi-actor routes can NEVER starve global arrivals!
    const uint32_t global_reserve = global_routes_.empty() ? 0u
        : std::min<uint32_t>(32u, std::max<uint32_t>(16u, route_visits_rem / 4u));
    const uint32_t global_eval_reserve = global_routes_.empty() ? 0u
        : std::min<uint32_t>(32u, std::max<uint32_t>(16u, eval_rem / 4u));
    uint32_t local_visits_rem = (route_visits_rem > global_reserve) ? (route_visits_rem - global_reserve) : 0u;
    uint32_t local_eval_rem = (eval_rem > global_eval_reserve) ? (eval_rem - global_eval_reserve) : 0u;

    if (route_sc_used_ > 0 && local_visits_rem > 0u && local_eval_rem > 0u) {
        const CellKey sc0 = route_sc_key_of(wx0, wz0);
        const CellKey sc1 = route_sc_key_of(wx1, wz1);

        // Collect all occupied overlapping supercells (<= 9 for 48b radius; capped at 64 stack slots)
        // and rotate across them with fair per-supercell eval & visit slices so busy routes in one
        // supercell (e.g. focus supercell) can NEVER starve arrivals in an adjacent supercell!
        RouteSuperCell* scs[64]{};
        uint32_t n_sc = 0;
        for (int32_t scz = sc0.cz; scz <= sc1.cz && n_sc < 64u; ++scz) {
            for (int32_t scx = sc0.cx; scx <= sc1.cx && n_sc < 64u; ++scx) {
                if (RouteSuperCell* c = route_sc_find(CellKey{scx, scz, 2})) {
                    if (c->head != POP_INVALID_INDEX) scs[n_sc++] = c;
                }
            }
        }

        auto probe_sc = [&](RouteSuperCell* cell, uint32_t max_visits_here, uint32_t max_eval_here) {
            if (!cell || cell->head == POP_INVALID_INDEX || local_visits_rem == 0u || local_eval_rem == 0u) return;
            uint32_t cur = (cell->scan_cursor != POP_INVALID_INDEX) ? cell->scan_cursor : cell->head;
            uint32_t n_here = 0;
            uint32_t sc_eval = std::min(local_eval_rem, max_eval_here);
            bool wrapped = false;
            while (cur != POP_INVALID_INDEX && n_here < max_visits_here &&
                   local_visits_rem > 0u && sc_eval > 0u && local_eval_rem > 0u) {
                const uint32_t nxt = route_sc_nodes_[cur].next;
                const uint32_t before_v = route_visits_rem;
                const uint32_t before_e = sc_eval;
                probe_route(route_sc_nodes_[cur].route_id, sc_eval, 16u);
                if (route_visits_rem < before_v) {
                    const uint32_t spent_v = before_v - route_visits_rem;
                    local_visits_rem = (local_visits_rem > spent_v) ? (local_visits_rem - spent_v) : 0u;
                }
                if (sc_eval < before_e) {
                    const uint32_t spent_e = before_e - sc_eval;
                    local_eval_rem = (local_eval_rem > spent_e) ? (local_eval_rem - spent_e) : 0u;
                }
                ++n_here;
                if (nxt != POP_INVALID_INDEX) {
                    cur = nxt;
                } else if (!wrapped) {
                    wrapped = true;
                    cur = cell->head;
                    if (cur == cell->scan_cursor) break;
                } else {
                    break;
                }
            }
            cell->scan_cursor = cur;
        };

        if (n_sc > 0u) {
            const uint32_t start_sc = route_sc_cursor_ % n_sc;
            ++route_sc_cursor_;
            // Pass 1: guaranteed fair per-supercell slice across every overlapping supercell.
            const uint32_t fair_eval = std::max<uint32_t>(16u, local_eval_rem / n_sc);
            const uint32_t fair_vis  = std::max<uint32_t>(4u, local_visits_rem / n_sc);
            for (uint32_t i = 0; i < n_sc && local_visits_rem > 0u && local_eval_rem > 0u; ++i) {
                probe_sc(scs[(start_sc + i) % n_sc], fair_vis, fair_eval);
            }
            // Pass 2: redistribute any leftover budget in the same rotated order.
            for (uint32_t i = 0; i < n_sc && local_visits_rem > 0u && local_eval_rem > 0u; ++i) {
                probe_sc(scs[(start_sc + i) % n_sc], local_visits_rem, local_eval_rem);
            }
        }
    }
    if (!global_routes_.empty() && route_visits_rem > 0u && eval_rem > 0u) {
        const size_t gn = global_routes_.size();
        const uint32_t max_g = static_cast<uint32_t>(std::min<size_t>(gn, route_visits_rem));
        const uint32_t per_g = std::max<uint32_t>(4u, std::min<uint32_t>(16u,
            eval_rem / std::max<uint32_t>(1u, std::min<uint32_t>(max_g, 8u))));
        uint32_t global_eval_rem = eval_rem;
        uint32_t actual_g = 0;
        for (uint32_t i = 0; i < max_g && route_visits_rem > 0u && global_eval_rem > 0u && eval_rem > 0u; ++i) {
            const size_t gi = (global_route_cursor_ + i) % gn;
            probe_route(global_routes_[gi], global_eval_rem, per_g);
            ++actual_g;
        }
        if (actual_g > 0u) {
            global_route_cursor_ = static_cast<uint32_t>((global_route_cursor_ + actual_g) % gn);
        }
    }
}

void PopulationManager::retire_sleeping_ambient(const CameraView& view, uint64_t tick_num) {
    if (amb_sleep_count_ == 0 || amb_sleep_head_ == POP_INVALID_INDEX) return;
    const double retire_u = static_cast<double>(cfg_.retire_radius_blocks) * BLOCK_UNITS;
    const uint32_t max_steps = std::min<uint32_t>(amb_sleep_count_, 128u);

    uint32_t cur = (amb_sleep_cursor_ != POP_INVALID_INDEX) ? amb_sleep_cursor_ : amb_sleep_head_;
    uint32_t visited = 0;
    bool wrapped = false;

    while (cur != POP_INVALID_INDEX && visited < max_steps) {
        WorldActor& a = actors_[cur];
        const uint32_t nxt = a.amb_sleep_next;
        ++visited;

        if (a.alive && a.ambient && a.pin_flags == PIN_NONE && !a.promote_requested) {
            WorldPos check_pos = a.pos;
            if (a.route_id != POP_INVALID_ROUTE && a.route_id < routes_.size() &&
                !a.route_suspended && (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u) {
                const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
                check_pos = routes_[a.route_id].evaluate(a.route_phase + static_cast<double>(dt)).pos;
            }
            const double d = horiz_dist_u(check_pos, view.focus_pos);
            if (d > retire_u) {
                const bool occluded = view.is_occluded &&
                                      view.is_occluded(view.eye_pos, check_pos, view.occlusion_ctx);
                if (!view.in_frustum(check_pos, 512.0f) || occluded) {
                    retire_scratch_.push_back(cur);
                }
            }
        }

        if (nxt != POP_INVALID_INDEX) {
            cur = nxt;
        } else if (!wrapped) {
            wrapped = true;
            cur = amb_sleep_head_;
            if (cur == amb_sleep_cursor_) break;
        } else {
            break;
        }
    }
    amb_sleep_cursor_ = cur;
}

void PopulationManager::step_vehicle_route(WorldActor& a, uint32_t actor_idx, uint64_t tick_num) {
    if (a.route_id == POP_INVALID_ROUTE || a.route_id >= routes_.size()) {
        a.last_sim_tick = tick_num;
        return;
    }
    if (a.route_suspended || (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u) {
        a.last_sim_tick = tick_num;
        return;
    }
    const ActorRoute& rt = routes_[a.route_id];
    const uint64_t dt_u64 = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
    if (dt_u64 == 0) return;

    // Record start-of-tick pose once per tick_num for simultaneous swept-OBB collision checks.
    if (!a.has_prev_tick_pose || a.prev_tick_num != tick_num) {
        a.prev_tick_pos = a.pos;
        a.prev_tick_yaw = a.yaw_rad;
        a.prev_tick_num = tick_num;
        a.has_prev_tick_pose = true;
    }

    const float v_nom = std::max(1.0f, rt.speed_u_per_tick);
    if (!a.speed_init) {
        a.cur_speed_u = rt.has_motion ? v_nom : 0.0f;
        a.progress_anchor_phase = a.route_phase;
        a.no_progress_ticks = 0;
        a.speed_init = true;
    }
    if (!rt.has_motion) {
        a.cur_speed_u = 0.0f;
        a.vx = 0.0f;
        a.vz = 0.0f;
        a.wait_ticks = 0;
        a.no_progress_ticks = 0;
        a.blocked_by_actor = POP_INVALID_INDEX;
        a.wait_blocked_static = false;
        a.wait_blocked_same_dir = false;
        a.yield_for_entity = INVALID_ID;
        a.yield_reverse_ticks = 0;
        a.last_sim_tick = tick_num;
        return;
    }

    auto shortest_angle_diff = [](float target, float cur) -> float {
        return static_cast<float>(std::remainder(
            static_cast<double>(target) - static_cast<double>(cur), 6.28318530717958647692));
    };

    auto update_progress_tracker = [&]() {
        double dp = a.route_phase - a.progress_anchor_phase;
        if (rt.mode == RouteMode::Loop && rt.total_period_ticks > 0.0) {
            const double P = rt.total_period_ticks;
            dp = std::fmod(dp, P);
            if (dp < -0.5 * P) dp += P;
            if (dp >  0.5 * P) dp -= P;
        }
        if (dp >= 24.0) {
            a.progress_anchor_phase = a.route_phase;
            a.no_progress_ticks = 0;
        } else if (a.no_progress_ticks < 60000u) {
            ++a.no_progress_ticks;
        }
    };

    auto commit_grid_pose = [&]() {
        a.cell = cell_of(a.pos, a.layer);
        if (a.grid_node != GRID_INVALID_NODE) {
            int32_t rhx = a.half_x, rhz = a.half_z;
            oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
            grid_.update(a.grid_node, a.pos, rhx, a.half_y, rhz);
        } else {
            link_actor_grid(a, actor_idx);
        }
    };

    // Query nearby vehicles in SpatialGrid (stack-allocated, zero heap allocations).
    GridHit hits[32]{};
    const int32_t query_r = std::max<int32_t>(5632, static_cast<int32_t>(v_nom * 32.0f) + 1536);
    const uint32_t nh = grid_anchored_
        ? grid_.query_radius(GridCategory::Vehicles, a.pos, query_r, 512, hits, 32)
        : 0u;
    uint32_t nbrs[32]{};
    uint32_t nn = 0;
    for (uint32_t hi = 0; hi < nh; ++hi) {
        const uint32_t bidx = hits[hi].user_index;
        if (bidx >= actors_.size() || bidx == actor_idx) continue;
        const WorldActor& ba = actors_[bidx];
        if (!ba.alive || ba.kind != ActorKind::Vehicle || ba.layer != a.layer) continue;
        nbrs[nn++] = bidx;
    }

    // Query nearby pedestrians on the same layer for crossing yield & clearance (zero overhead when 0 peds).
    uint32_t ped_nbrs[16]{};
    uint32_t npn = 0;
    if (grid_anchored_ && active_kind_count_[static_cast<size_t>(ActorKind::Pedestrian)] > 0u) {
        GridHit phits[16]{};
        const int32_t ped_qr = std::min<int32_t>(4096, static_cast<int32_t>(v_nom * 18.0f) + 1280);
        const uint32_t nph = grid_.query_radius(GridCategory::Pedestrians, a.pos, ped_qr, 512, phits, 16);
        for (uint32_t hi = 0; hi < nph; ++hi) {
            const uint32_t pidx = phits[hi].user_index;
            if (pidx >= actors_.size() || pidx == actor_idx) continue;
            const WorldActor& pa = actors_[pidx];
            if (!pa.alive || pa.kind != ActorKind::Pedestrian || pa.layer != a.layer) continue;
            ped_nbrs[npn++] = pidx;
        }
    }

    // Fast unobstructed path: zero vehicle/ped neighbors nearby, already at cruise speed, aligned yaw,
    // no lateral offset, no deadlock yield active, no upcoming street corner requiring corridor check,
    // and neither start nor end of step enters a scheduled dwell wait.
    if (nn == 0u && npn == 0u && a.yield_reverse_ticks == 0u && a.yield_for_entity == INVALID_ID &&
        std::fabs(a.lateral_offset_u) < 0.5f && a.cur_speed_u >= v_nom - 0.1f) {
        const RouteSample rs0 = rt.evaluate(a.route_phase);
        const RouteSample rs1 = rt.evaluate(a.route_phase + static_cast<double>(dt_u64));
        const RouteSample rs_la = rt.evaluate(a.route_phase + static_cast<double>(dt_u64) + 32.0);
        const float dy0 = std::fabs(shortest_angle_diff(rs1.yaw_rad, a.yaw_rad));
        const float dyla = std::fabs(shortest_angle_diff(rs_la.yaw_rad, rs0.yaw_rad));
        const bool street_turn_ahead = (dyla > 0.5f);
        const bool ok_yaw_now = (dy0 < 0.05f);
        if (rs0.moving && rs1.moving && ok_yaw_now && !street_turn_ahead) {
            const WorldPos old_p = a.pos;
            double adv = static_cast<double>(dt_u64);
            RouteSample rs_use = rs1;
            double moved_d = std::hypot(double(rs_use.pos.x - old_p.x), double(rs_use.pos.z - old_p.z));
            if (moved_d <= 0.5 && dy0 > 2.6f) {
                adv += 0.05;
                rs_use = rt.evaluate(a.route_phase + adv);
                moved_d = std::hypot(double(rs_use.pos.x - old_p.x), double(rs_use.pos.z - old_p.z));
            }
            a.route_phase += adv;
            a.pos = rs_use.pos;
            a.yaw_rad = rs_use.yaw_rad;
            if (moved_d > 0.5) {
                a.vx = rs_use.vx;
                a.vz = rs_use.vz;
                a.cur_speed_u = std::hypot(rs_use.vx, rs_use.vz);
            } else {
                a.vx = 0.0f;
                a.vz = 0.0f;
                a.cur_speed_u = 0.0f;
            }
            a.clip_id = rs_use.clip_id;
            a.phase = rs_use.anim_phase;
            a.wait_ticks = 0;
            a.blocked_by_actor = POP_INVALID_INDEX;
            a.wait_blocked_static = false;
            a.wait_blocked_same_dir = false;
            if (a.deadlock_go_ticks > 0) --a.deadlock_go_ticks;
            update_progress_tracker();
            a.last_sim_tick = tick_num;
            commit_grid_pose();
            return;
        }
    }

    struct FastObb {
        double x, z, c, s, hx, hz, rx, rz;
        static FastObb make_sc(WorldPos p, double s_, double c_, double hx_in, double hz_in) {
            const double ac = std::fabs(c_);
            const double as = std::fabs(s_);
            return FastObb{static_cast<double>(p.x), static_cast<double>(p.z), c_, s_,
                           hx_in, hz_in, ac * hx_in + as * hz_in, as * hx_in + ac * hz_in};
        }
        static FastObb make(WorldPos p, float yaw, double hx_in, double hz_in) {
            const double c_ = std::cos(static_cast<double>(yaw));
            const double s_ = std::sin(static_cast<double>(yaw));
            return make_sc(p, s_, c_, hx_in, hz_in);
        }
    };
    auto fast_obb_hits = [](const FastObb& o1, double pad1_lat, double pad1_lon,
                            const FastObb& o2, double pad2_lat, double pad2_lon) -> bool {
        const double dx = o2.x - o1.x;
        const double dz = o2.z - o1.z;
        const double pad = std::max(pad1_lat, pad1_lon) + std::max(pad2_lat, pad2_lon);
        if (std::fabs(dx) >= o1.rx + o2.rx + pad) return false;
        if (std::fabs(dz) >= o1.rz + o2.rz + pad) return false;
        const double hx1 = o1.hx + pad1_lat, hz1 = o1.hz + pad1_lon;
        const double hx2 = o2.hx + pad2_lat, hz2 = o2.hz + pad2_lon;
        const double axes[4][2] = {{o1.c, -o1.s}, {o1.s, o1.c}, {o2.c, -o2.s}, {o2.s, o2.c}};
        for (int k = 0; k < 4; ++k) {
            const double ax = axes[k][0], az = axes[k][1];
            const double dist = std::fabs(dx * ax + dz * az);
            const double r1 = hx1 * std::fabs(o1.c * ax - o1.s * az) + hz1 * std::fabs(o1.s * ax + o1.c * az);
            const double r2 = hx2 * std::fabs(o2.c * ax - o2.s * az) + hz2 * std::fabs(o2.s * ax + o2.c * az);
            if (dist >= r1 + r2) return false;
        }
        return true;
    };
    auto fast_obb_pen = [](const FastObb& o1, const FastObb& o2, double margin) -> double {
        const double dx = o2.x - o1.x;
        const double dz = o2.z - o1.z;
        if (std::fabs(dx) >= o1.rx + o2.rx + 2.0 * margin) return 0.0;
        if (std::fabs(dz) >= o1.rz + o2.rz + 2.0 * margin) return 0.0;
        const double hx1 = o1.hx + margin, hz1 = o1.hz + margin;
        const double hx2 = o2.hx + margin, hz2 = o2.hz + margin;
        const double axes[4][2] = {{o1.c, -o1.s}, {o1.s, o1.c}, {o2.c, -o2.s}, {o2.s, o2.c}};
        double min_ov = 1e30;
        for (int k = 0; k < 4; ++k) {
            const double ax = axes[k][0], az = axes[k][1];
            const double dist = std::fabs(dx * ax + dz * az);
            const double r1 = hx1 * std::fabs(o1.c * ax - o1.s * az) + hz1 * std::fabs(o1.s * ax + o1.c * az);
            const double r2 = hx2 * std::fabs(o2.c * ax - o2.s * az) + hz2 * std::fabs(o2.s * ax + o2.c * az);
            const double ov = (r1 + r2) - dist;
            if (ov <= 0.0) return 0.0;
            if (ov < min_ov) min_ov = ov;
        }
        return (min_ov < 1e29) ? min_ov : 0.0;
    };
    auto point_in_obb = [](const FastObb& o, WorldPos pt, double pad_lat, double pad_lon) -> bool {
        const double dx = static_cast<double>(pt.x) - o.x;
        const double dz = static_cast<double>(pt.z) - o.z;
        const double lx = dx * o.c - dz * o.s;
        const double lz = dx * o.s + dz * o.c;
        return std::fabs(lx) < o.hx + pad_lat && std::fabs(lz) < o.hz + pad_lon;
    };

    static constexpr int kSamples    = 16;
    static constexpr int kDynSamples = 13;  // Check 2 dynamic lookahead up to 25 ticks
    static constexpr double kT[kSamples] = {
        0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0, 10.0, 13.0, 16.0, 20.0, 25.0, 34.0, 44.0, 54.0
    };
    const double hx_a = static_cast<double>(a.half_x > 64 ? a.half_x : 410);
    const double hz_a = static_cast<double>(a.half_z > 64 ? a.half_z : 910);
    constexpr double kPadLat        = 24.0;
    constexpr double kPadLon        = 220.0;
    constexpr float  kAccel         = 8.0f;
    constexpr float  kComfortBrake  = 9.0f;
    constexpr float  kMaxBrake      = 14.0f;
    constexpr float  kMaxFwdYawStep = 0.48f;  // ~27.5 deg/tick smooth street turn
    constexpr float  kMaxRevYawStep = 0.35f;  // ~20.0 deg/tick smooth reverse steering (< 30 deg!)

    // Simultaneous swept intermediate OBB test at u in {0.25, 0.50, 0.75} against neighbor B
    // (using B's actual start->end pose when B already stepped on this tick_num!).
    auto swept_pair_hits = [&](WorldPos start_p, float start_y, WorldPos end_p, float end_y,
                               const WorldActor& ba, double hx_b, double hz_b,
                               bool a_reversing, double pad) -> bool {
        const WorldPos b_start_p = (ba.has_prev_tick_pose && ba.prev_tick_num == tick_num)
                                 ? ba.prev_tick_pos : ba.pos;
        const float b_start_y    = (ba.has_prev_tick_pose && ba.prev_tick_num == tick_num)
                                 ? ba.prev_tick_yaw : ba.yaw_rad;
        const double da_y = static_cast<double>(shortest_angle_diff(end_y, start_y));
        const double db_y = static_cast<double>(shortest_angle_diff(ba.yaw_rad, b_start_y));
        const bool b_rev  = (ba.vx * std::sin(ba.yaw_rad) + ba.vz * std::cos(ba.yaw_rad)) < -1.0f;
        if (!a_reversing && !b_rev && std::fabs(da_y) < 1e-4 && std::fabs(db_y) < 1e-4) {
            return false;
        }
        if (std::llabs(end_p.x - ba.pos.x) > 2800 && std::llabs(start_p.x - b_start_p.x) > 2800) return false;
        if (std::llabs(end_p.z - ba.pos.z) > 2800 && std::llabs(start_p.z - b_start_p.z) > 2800) return false;
        static constexpr double kU[3] = {0.25, 0.50, 0.75};
        for (int ui = 0; ui < 3; ++ui) {
            const double f = kU[ui];
            const WorldPos pa{
                static_cast<int64_t>(std::llround(static_cast<double>(start_p.x) + static_cast<double>(end_p.x - start_p.x) * f)),
                end_p.y,
                static_cast<int64_t>(std::llround(static_cast<double>(start_p.z) + static_cast<double>(end_p.z - start_p.z) * f))
            };
            const WorldPos pb{
                static_cast<int64_t>(std::llround(static_cast<double>(b_start_p.x) + static_cast<double>(ba.pos.x - b_start_p.x) * f)),
                ba.pos.y,
                static_cast<int64_t>(std::llround(static_cast<double>(b_start_p.z) + static_cast<double>(ba.pos.z - b_start_p.z) * f))
            };
            const float ya = static_cast<float>(static_cast<double>(start_y) + da_y * f);
            const float yb = static_cast<float>(static_cast<double>(b_start_y) + db_y * f);
            if (fast_obb_pen(FastObb::make(pa, ya, hx_a, hz_a),
                             FastObb::make(pb, yb, hx_b, hz_b), pad) > 0.0) {
                return true;
            }
        }
        return false;
    };

    const uint64_t steps = std::min<uint64_t>(dt_u64, 16ull);
    for (uint64_t sub = 0; sub < steps; ++sub) {
        const WorldPos step_start_pos = a.pos;
        const float step_start_yaw = a.yaw_rad;

        // Handle scheduled waypoint dwell waits with exact 1-tick clock advance and zero velocity!
        const RouteSample rs_cur = rt.evaluate(a.route_phase);
        if (!rs_cur.moving) {
            a.route_phase += 1.0;
            const RouteSample rs_post = rt.evaluate(a.route_phase);
            a.pos = apply_lateral_offset(rs_post.pos, rs_post.yaw_rad, a.lateral_offset_u);
            a.yaw_rad = rs_post.yaw_rad;
            a.cur_speed_u = 0.0f;
            a.vx = 0.0f;
            a.vz = 0.0f;
            a.clip_id = rs_post.clip_id;
            a.phase = rs_post.anim_phase;
            a.wait_ticks = 0;
            a.blocked_by_actor = POP_INVALID_INDEX;
            a.wait_blocked_static = false;
            a.wait_blocked_same_dir = false;
            update_progress_tracker();
            commit_grid_pose();
            continue;
        }

        FastObb sa[kSamples]{};
        double ax0 = 1e30, ax1 = -1e30, az0 = 1e30, az1 = -1e30;
        sa[0] = FastObb::make(a.pos, a.yaw_rad, hx_a, hz_a);
        ax0 = sa[0].x - sa[0].rx; ax1 = sa[0].x + sa[0].rx;
        az0 = sa[0].z - sa[0].rz; az1 = sa[0].z + sa[0].rz;
        float last_syaw = a.yaw_rad;
        double last_ss = sa[0].s;
        double last_sc = sa[0].c;
        for (int k = 1; k < kSamples; ++k) {
            const RouteSample rs = rt.evaluate(a.route_phase + kT[k]);
            if (rs.yaw_rad != last_syaw) {
                last_syaw = rs.yaw_rad;
                last_ss = std::sin(static_cast<double>(rs.yaw_rad));
                last_sc = std::cos(static_cast<double>(rs.yaw_rad));
            }
            const WorldPos sp = (std::fabs(a.lateral_offset_u) < 0.01f)
                ? rs.pos
                : WorldPos{
                      rs.pos.x + static_cast<int64_t>(std::llround(last_sc * static_cast<double>(a.lateral_offset_u))),
                      rs.pos.y,
                      rs.pos.z + static_cast<int64_t>(std::llround(-last_ss * static_cast<double>(a.lateral_offset_u)))
                  };
            sa[k] = FastObb::make_sc(sp, last_ss, last_sc, hx_a, hz_a);
            if (sa[k].x - sa[k].rx < ax0) ax0 = sa[k].x - sa[k].rx;
            if (sa[k].x + sa[k].rx > ax1) ax1 = sa[k].x + sa[k].rx;
            if (sa[k].z - sa[k].rz < az0) az0 = sa[k].z - sa[k].rz;
            if (sa[k].z + sa[k].rz > az1) az1 = sa[k].z + sa[k].rz;
        }
        ax0 -= 256.0; ax1 += 256.0;
        az0 -= 256.0; az1 += 256.0;

        // Detect the first sharp street corner (45..148 deg turn: -0.85 < dot < 0.70)
        // AND the first sharp hairpin/turnaround (> 110 deg turn: dot <= -0.35) along A's lookahead.
        double first_corner_t = -1.0;
        double first_hairpin_t = -1.0;
        const double route_s0 = std::sin(static_cast<double>(rs_cur.yaw_rad));
        const double route_c0 = std::cos(static_cast<double>(rs_cur.yaw_rad));
        for (int k = 1; k < kSamples; ++k) {
            const double prev_s = (k == 1) ? route_s0 : sa[k - 1].s;
            const double prev_c = (k == 1) ? route_c0 : sa[k - 1].c;
            const double step_dot = prev_s * sa[k].s + prev_c * sa[k].c;
            if (first_hairpin_t < 0.0 && step_dot <= -0.35) {
                double t_lo = kT[k - 1];
                double t_hi = kT[k];
                for (int bi = 0; bi < 6; ++bi) {
                    const double t_mid = 0.5 * (t_lo + t_hi);
                    const RouteSample ms = rt.evaluate(a.route_phase + t_mid);
                    const double d0 = route_s0 * std::sin(static_cast<double>(ms.yaw_rad)) +
                                      route_c0 * std::cos(static_cast<double>(ms.yaw_rad));
                    if (d0 <= -0.35) t_hi = t_mid;
                    else t_lo = t_mid;
                }
                first_hairpin_t = t_hi;
            }
            if (first_corner_t < 0.0 && step_dot < 0.70 && step_dot > -0.85) {
                double t_lo = kT[k - 1];
                double t_hi = kT[k];
                for (int bi = 0; bi < 6; ++bi) {
                    const double t_mid = 0.5 * (t_lo + t_hi);
                    const RouteSample ms = rt.evaluate(a.route_phase + t_mid);
                    const double d0 = route_s0 * std::sin(static_cast<double>(ms.yaw_rad)) +
                                      route_c0 * std::cos(static_cast<double>(ms.yaw_rad));
                    if (d0 < 0.70) t_hi = t_mid;
                    else t_lo = t_mid;
                }
                first_corner_t = t_hi;
            }
            if (first_corner_t >= 0.0 && first_hairpin_t >= 0.0) break;
        }
        // Corner stop-line setback: hz_a + diagonal_radius + 24u (~1932u for a 410x910 car) so a car
        // holding behind the stop line sits clear of an adjacent/turning car's diagonal corner sweep
        // while staying close enough to launch briskly in 1:1 zipper merges!
        const double diag_a = std::hypot(hx_a, hz_a);
        const double corner_clear_t = (hz_a + diag_a + 24.0) / static_cast<double>(v_nom);

        // Precompute exact 3-angle (25%, 50%, 75%) corner-sweep OBBs along the moving turn arc
        // (evaluating at +0.6, +1.2, +1.8 ticks past the vertex rather than tank-pivoting in-place)
        // so Check 1 anticipates actual corner-sweep obstructions cleanly without blocking on
        // rear parked obstacles (e.g. a parked car 80u behind a return corner!).
        bool has_corner_sweep = false;
        WorldPos corner_vertex{};
        FastObb corner_sweep_obb[3]{};
        if (first_corner_t > 0.0 && first_corner_t <= 12.0) {
            const RouteSample cs_pre = rt.evaluate(a.route_phase + std::max(0.0, first_corner_t - 0.1));
            const RouteSample cs_pst = rt.evaluate(a.route_phase + first_corner_t + 0.1);
            const float cdy = shortest_angle_diff(cs_pst.yaw_rad, cs_pre.yaw_rad);
            if (std::fabs(cdy) > 0.5f && std::fabs(cdy) < 2.2f) {
                corner_vertex = apply_lateral_offset(cs_pst.pos, cs_pst.yaw_rad, a.lateral_offset_u);
                const RouteSample cs1 = rt.evaluate(a.route_phase + first_corner_t + 0.6);
                const RouteSample cs2 = rt.evaluate(a.route_phase + first_corner_t + 1.2);
                const RouteSample cs3 = rt.evaluate(a.route_phase + first_corner_t + 1.8);
                corner_sweep_obb[0] = FastObb::make(apply_lateral_offset(cs1.pos, cs1.yaw_rad, a.lateral_offset_u),
                                                    cs_pre.yaw_rad + 0.25f * cdy, hx_a, hz_a);
                corner_sweep_obb[1] = FastObb::make(apply_lateral_offset(cs2.pos, cs2.yaw_rad, a.lateral_offset_u),
                                                    cs_pre.yaw_rad + 0.50f * cdy, hx_a, hz_a);
                corner_sweep_obb[2] = FastObb::make(apply_lateral_offset(cs3.pos, cs3.yaw_rad, a.lateral_offset_u),
                                                    cs_pre.yaw_rad + 0.75f * cdy, hx_a, hz_a);
                has_corner_sweep = true;
            }
        }

        // Precompute current physical OBBs for neighbors once per tick (zero trig in Check 3!).
        FastObb b_cur[32]{};
        double cur_max_pen = 0.0;
        for (uint32_t ni = 0; ni < nn; ++ni) {
            const WorldActor& b = actors_[nbrs[ni]];
            const double hx_b = static_cast<double>(b.half_x > 64 ? b.half_x : 410);
            const double hz_b = static_cast<double>(b.half_z > 64 ? b.half_z : 910);
            b_cur[ni] = FastObb::make(b.pos, b.yaw_rad, hx_b, hz_b);
            const double pen = fast_obb_pen(sa[0], b_cur[ni], 4.0);
            if (pen > cur_max_pen) cur_max_pen = pen;
        }

        // Persistent head-on / single-lane yielder latch: keep backing continuously until A clears
        // into a verified refuge (off winner's forward corridor, e.g. onto its private side leg)
        // or winner passes behind A, preventing winner ping-pong on long single-lane corridors!
        if (a.yield_for_entity != INVALID_ID) {
            WorldActor* win = find_actor(a.yield_for_entity);
            if (!win || !win->alive || win->in_sleep_list) {
                a.yield_for_entity = INVALID_ID;
                a.yield_reverse_ticks = 0;
                a.yield_stuck_ticks = 0;
            } else {
                const double wfx = std::sin(static_cast<double>(win->yaw_rad));
                const double wfz = std::cos(static_cast<double>(win->yaw_rad));
                const double wrx = std::cos(static_cast<double>(win->yaw_rad));
                const double wrz = -std::sin(static_cast<double>(win->yaw_rad));
                const double dxw = static_cast<double>(a.pos.x - win->pos.x);
                const double dzw = static_cast<double>(a.pos.z - win->pos.z);
                const double fwd_rel = dxw * wfx + dzw * wfz;
                const double lat_abs = std::fabs(dxw * wrx + dzw * wrz);
                const double win_hx = static_cast<double>(win->half_x > 64 ? win->half_x : 410);
                const double win_hz = static_cast<double>(win->half_z > 64 ? win->half_z : 910);
                // Verified refuge: A's full rotated length clears winner's corridor width (+200u margin),
                // OR A is already behind winner's rear bumper!
                const bool in_refuge = (lat_abs > std::max(hx_a, hz_a) + win_hx + 200.0) ||
                                       (fwd_rel < -(hz_a + win_hz + 320.0));
                if (in_refuge) {
                    a.yield_for_entity = INVALID_ID;
                    a.yield_reverse_ticks = 0;
                    a.yield_stuck_ticks = 0;
                } else {
                    if (a.yield_reverse_ticks < 30u) a.yield_reverse_ticks = 30u;
                    if (win->deadlock_go_ticks < 45u) win->deadlock_go_ticks = 45u;
                }
            }
        }

        if (a.yield_fail_cooldown > 0u) --a.yield_fail_cooldown;

        // Deadlock cycle micro-reverse yield: smoothly back up along route with bounded per-tick
        // steering (<= 20 deg/tick -> zero reverse turn snaps!), swept intermediate OBB checks
        // against ALL neighbors (including parked cars!), geometric rear-blocker retreat
        // propagation through corners, moving-car rear cushions, pedestrians, and StaticProxies!
        if (a.yield_reverse_ticks > 0u) {
            --a.yield_reverse_ticks;
            const double base_rev_v = std::min(24.0, static_cast<double>(v_nom));
            static constexpr double kRevFracs[4] = {1.0, 0.75, 0.5, 0.25};
            bool reversed = false;
            uint32_t rev_blocker_idx = POP_INVALID_INDEX;
            for (int fi = 0; fi < 4; ++fi) {
                const double rev_t = (base_rev_v * kRevFracs[fi]) / static_cast<double>(v_nom);
                double cand_phase = a.route_phase - rev_t;
                if (rt.mode == RouteMode::Loop && rt.total_period_ticks > 0.0) {
                    while (cand_phase < 0.0) cand_phase += rt.total_period_ticks;
                } else if (cand_phase < 0.0) {
                    cand_phase = 0.0;
                }
                const RouteSample cs = rt.evaluate(cand_phase);
                const float dyaw = shortest_angle_diff(cs.yaw_rad, a.yaw_rad);
                // Slew yaw smoothly in reverse (<= 20 deg/tick) and taper speed around sharp corners!
                const float cand_yaw = (std::fabs(dyaw) <= kMaxRevYawStep)
                    ? cs.yaw_rad
                    : (a.yaw_rad + (dyaw > 0.0f ? kMaxRevYawStep : -kMaxRevYawStep));
                const double eff_rev_t = (std::fabs(dyaw) > kMaxRevYawStep) ? (rev_t * 0.65) : rev_t;
                double eff_phase = a.route_phase - eff_rev_t;
                if (rt.mode == RouteMode::Loop && rt.total_period_ticks > 0.0) {
                    while (eff_phase < 0.0) eff_phase += rt.total_period_ticks;
                } else if (eff_phase < 0.0) {
                    eff_phase = 0.0;
                }
                const RouteSample ecs = rt.evaluate(eff_phase);
                const WorldPos cpos = apply_lateral_offset(ecs.pos, ecs.yaw_rad, a.lateral_offset_u);
                const FastObb cand_o = FastObb::make(cpos, cand_yaw, hx_a, hz_a);
                bool rev_blocked = false;
                for (uint32_t ni = 0; ni < nn; ++ni) {
                    const WorldActor& ba = actors_[nbrs[ni]];
                    if (fast_obb_pen(cand_o, b_cur[ni], 4.0) > 0.0) {
                        rev_blocked = true;
                        if (rev_blocker_idx == POP_INVALID_INDEX && ba.cur_speed_u < 4.0f) {
                            rev_blocker_idx = nbrs[ni];
                        }
                        break;
                    }
                    // Swept intermediate OBB guard across u = 0.25, 0.50, 0.75 (prevents corner swing hits!).
                    if (swept_pair_hits(step_start_pos, step_start_yaw, cpos, cand_yaw,
                                        ba, b_cur[ni].hx, b_cur[ni].hz, true, 4.0)) {
                        rev_blocked = true;
                        if (rev_blocker_idx == POP_INVALID_INDEX && ba.cur_speed_u < 4.0f) {
                            rev_blocker_idx = nbrs[ni];
                        }
                        break;
                    }
                    // Never back into ANY moving car approaching our candidate pose (full stopping cushion!).
                    const double b_spd = static_cast<double>(ba.cur_speed_u);
                    if (b_spd >= 4.0) {
                        const double b_to_a = (cand_o.x - b_cur[ni].x) * b_cur[ni].s +
                                              (cand_o.z - b_cur[ni].z) * b_cur[ni].c;
                        const double b_lat = std::fabs((cand_o.x - b_cur[ni].x) * b_cur[ni].c -
                                                       (cand_o.z - b_cur[ni].z) * b_cur[ni].s);
                        const double stop_cush = b_spd * b_spd / 16.0 + 320.0;
                        if (b_to_a > 0.0 && b_to_a < b_cur[ni].hz + hz_a + stop_cush &&
                            b_lat < b_cur[ni].hx + hx_a + 128.0) {
                            rev_blocked = true;
                            break;
                        }
                    } else {
                        const double rev_dot = cand_o.s * b_cur[ni].s + cand_o.c * b_cur[ni].c;
                        const double bx_rel = (b_cur[ni].x - cand_o.x) * cand_o.s + (b_cur[ni].z - cand_o.z) * cand_o.c;
                        if (rev_dot > 0.5 && bx_rel < 0.0 &&
                            fast_obb_hits(cand_o, 16.0, 112.0, b_cur[ni], 0.0, 0.0)) {
                            rev_blocked = true;
                            if (rev_blocker_idx == POP_INVALID_INDEX) rev_blocker_idx = nbrs[ni];
                            break;
                        }
                    }
                }
                if (!rev_blocked) {
                    for (uint32_t pi = 0; pi < npn; ++pi) {
                        const WorldActor& pa = actors_[ped_nbrs[pi]];
                        if (!point_in_obb(sa[0], pa.pos, 8.0, 12.0) &&
                            point_in_obb(cand_o, pa.pos, 10.0, 16.0)) {
                            rev_blocked = true;
                            break;
                        }
                    }
                }
                const int32_t sr = static_cast<int32_t>(std::max(hx_a, hz_a));
                const bool wall_hit = grid_anchored_ && grid_.any_in_radius(
                    GridCategory::StaticProxies, cpos, sr, 512, [](const GridHit&) { return true; });
                if (!rev_blocked && !wall_hit) {
                    const double disp_x = static_cast<double>(cpos.x - step_start_pos.x);
                    const double disp_z = static_cast<double>(cpos.z - step_start_pos.z);
                    a.route_phase = eff_phase;
                    a.pos = cpos;
                    a.yaw_rad = cand_yaw;
                    a.cur_speed_u = 0.0f;
                    a.vx = static_cast<float>(disp_x);
                    a.vz = static_cast<float>(disp_z);
                    a.clip_id = ecs.clip_id;
                    a.phase = ecs.anim_phase;
                    a.yield_stuck_ticks = 0;
                    a.corridor_hold = false;
                    reversed = true;
                    break;
                }
            }
            if (!reversed) {
                a.cur_speed_u = 0.0f;
                a.vx = 0.0f;
                a.vz = 0.0f;
                a.corridor_hold = false;
                // Geometric rear-blocker retreat propagation: if another routed vehicle occupies
                // our retreat path (even around a refuge corner or held by corridor reservation!),
                // instruct it to back up along its own route to clear space for our retreat!
                bool blocker_is_routed = false;
                if (rev_blocker_idx < actors_.size() && rev_blocker_idx != actor_idx) {
                    WorldActor& rb = actors_[rev_blocker_idx];
                    if (rb.alive && rb.kind == ActorKind::Vehicle &&
                        rb.cur_speed_u < 4.0f && rb.wait_ticks >= 4u &&
                        rb.entity_id != a.yield_for_entity &&
                        rb.route_id != POP_INVALID_ROUTE && rb.route_id < routes_.size() &&
                        routes_[rb.route_id].has_motion && !rb.route_suspended &&
                        (rb.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u) {
                        blocker_is_routed = true;
                        if (rb.yield_reverse_ticks < 45u) rb.yield_reverse_ticks = 45u;
                        rb.deadlock_go_ticks = 0u;
                    }
                }
                if (a.yield_stuck_ticks < 250u) ++a.yield_stuck_ticks;
                const uint8_t abort_lim = blocker_is_routed ? 36u : 12u;
                if (a.yield_stuck_ticks >= abort_lim) {
                    // Retreat genuinely blocked (parked obstacle, wall, or dead-end follower):
                    // record cooldown against this winner so resolve_vehicle_deadlocks flips direction!
                    if (a.yield_for_entity != INVALID_ID) {
                        a.last_failed_yield_for = a.yield_for_entity;
                        a.yield_fail_cooldown = 180u;
                        if (WorldActor* win = find_actor(a.yield_for_entity)) {
                            win->deadlock_go_ticks = 0;
                        }
                    }
                    a.yield_for_entity = INVALID_ID;
                    a.yield_reverse_ticks = 0;
                    a.yield_stuck_ticks = 0;
                }
            }
            update_progress_tracker();
            commit_grid_pose();
            continue;
        }

        // Smooth forward hairpin turnaround (> 106 deg heading delta at route endpoint or acute
        // corner): slew heading smoothly at <= 27.5 deg/tick (checked against OBB + swept guard!)
        // with vx = vz = 0 instead of snapping 164..180 deg in a single tick!
        const float cur_route_dyaw = shortest_angle_diff(rs_cur.yaw_rad, a.yaw_rad);
        if (std::fabs(cur_route_dyaw) > 1.85f) {
            const float cand_yaw = a.yaw_rad + (cur_route_dyaw > 0.0f ? kMaxFwdYawStep : -kMaxFwdYawStep);
            const FastObb cand_o = FastObb::make(a.pos, cand_yaw, hx_a, hz_a);
            bool pivot_blocked = false;
            for (uint32_t ni = 0; ni < nn; ++ni) {
                if (fast_obb_pen(cand_o, b_cur[ni], 4.0) > 0.0 ||
                    swept_pair_hits(step_start_pos, step_start_yaw, a.pos, cand_yaw,
                                    actors_[nbrs[ni]], b_cur[ni].hx, b_cur[ni].hz, false, 4.0)) {
                    pivot_blocked = true;
                    break;
                }
            }
            if (!pivot_blocked) {
                a.yaw_rad = cand_yaw;
            }
            a.cur_speed_u = 0.0f;
            a.vx = 0.0f;
            a.vz = 0.0f;
            update_progress_tracker();
            commit_grid_pose();
            continue;
        }

        float v_limit = v_nom;
        // Realistic smooth deceleration approaching a sharp (45..148 deg) street corner (down to
        // ~36 u/t) or a > 110 deg hairpin turnaround (down to ~16 u/t so smooth turns & safety
        // guards never exceed <= 36 u/t single-tick braking drop!).
        if (first_corner_t > 0.0 && v_nom > 36.0f) {
            const double v_turn = 36.0;
            const double d_to_stop = std::max(0.0, (first_corner_t - corner_clear_t) * static_cast<double>(v_nom));
            const float v_corner = static_cast<float>(std::sqrt(v_turn * v_turn + 2.0 * 9.0 * d_to_stop));
            if (v_corner < v_limit) v_limit = v_corner;
        }
        if (first_hairpin_t > 0.0 && v_nom > 16.0f) {
            const double d_hp = std::max(0.0, (first_hairpin_t - 0.5) * static_cast<double>(v_nom));
            const float v_hp = static_cast<float>(std::sqrt(16.0 * 16.0 + 2.0 * 8.5 * d_hp));
            if (v_hp < v_limit) v_limit = v_hp;
        }
        if (std::fabs(cur_route_dyaw) > 0.12f && v_limit > 28.0f) {
            // While actively slewing through a street corner, bound turning speed to <= 28 u/t so
            // even an emergency safety-guard stop never creates an abrupt > 32 u/t drop!
            v_limit = 28.0f;
        }
        uint32_t tightest_blocker = POP_INVALID_INDEX;
        bool tightest_static = false;
        bool tightest_same_dir = false;
        bool tightest_corridor_hold = false;
        float desired_lat = 0.0f;
        bool has_lat_req = false;

        // Pre-Entry Single-Lane Corridor Reservation: before turning onto a long (>= 4096u) segment
        // shared head-on with an opposing vehicle (|lat| < hx_a + hx_b - 320u, genuine single lane
        // where lateral pull-over cannot pass), hold cleanly before the entry corner until clear!
        if (first_corner_t > 0.2 && !rt.segments.empty() && rt.total_period_ticks > 0.0) {
            double post_ph = std::fmod(a.route_phase + first_corner_t + 0.5, rt.total_period_ticks);
            if (post_ph < 0.0) post_ph += rt.total_period_ticks;
            const ActorRoute::Segment* post_seg = nullptr;
            for (const auto& sg : rt.segments) {
                if (!sg.is_wait && post_ph >= sg.t_start - 1e-6 && post_ph <= sg.t_end + 1e-6) {
                    post_seg = &sg;
                    break;
                }
            }
            if (post_seg) {
                const double sdx = static_cast<double>(post_seg->to.x - post_seg->from.x);
                const double sdz = static_cast<double>(post_seg->to.z - post_seg->from.z);
                const double slen = std::hypot(sdx, sdz);
                if (slen >= 4096.0) {
                    const double sfx = sdx / slen;
                    const double sfz = sdz / slen;
                    const double srx = sfz;
                    const double srz = -sfx;
                    for (uint32_t bidx : active_list_) {
                        if (bidx >= actors_.size() || bidx == actor_idx) continue;
                        const WorldActor& ba = actors_[bidx];
                        if (!ba.alive || ba.kind != ActorKind::Vehicle || ba.layer != a.layer) continue;
                        const double bfx = std::sin(static_cast<double>(ba.yaw_rad));
                        const double bfz = std::cos(static_cast<double>(ba.yaw_rad));
                        const double rx = static_cast<double>(ba.pos.x - post_seg->from.x);
                        const double rz = static_cast<double>(ba.pos.z - post_seg->from.z);
                        const double lon = rx * sfx + rz * sfz;
                        const double lat = std::fabs(rx * srx + rz * srz);
                        const double hx_b = static_cast<double>(ba.half_x > 64 ? ba.half_x : 410);
                        const double hz_b = static_cast<double>(ba.half_z > 64 ? ba.half_z : 910);
                        const bool opposing_on_lane =
                            (sfx * bfx + sfz * bfz < -0.65) &&
                            (lat < hx_a + hx_b - 320.0) &&
                            (lon > -(hz_b + 256.0) && lon < slen + hz_b + 512.0);
                        bool opp_entering_far_end = false;
                        bool opp_waiting_far_end = false;
                        if (!opposing_on_lane && !ba.tick_start_yielding &&
                            lon > slen - 256.0 && lon < slen + 2400.0 &&
                            lat < 2560.0 && ba.route_id != POP_INVALID_ROUTE && ba.route_id < routes_.size()) {
                            const RouteSample bs_la = routes_[ba.route_id].evaluate(ba.route_phase + 30.0);
                            const double blx = static_cast<double>(bs_la.pos.x - post_seg->from.x);
                            const double blz = static_cast<double>(bs_la.pos.z - post_seg->from.z);
                            const double b_lat_la = std::fabs(blx * srx + blz * srz);
                            const double b_lon_la = blx * sfx + blz * sfz;
                            const double b_dot_la = sfx * std::sin(static_cast<double>(bs_la.yaw_rad)) +
                                                    sfz * std::cos(static_cast<double>(bs_la.yaw_rad));
                            if (b_dot_la < -0.65 && b_lat_la < hx_a + hx_b - 320.0 &&
                                b_lon_la > 0.0 && b_lon_la < slen) {
                                opp_waiting_far_end = true;
                                // Strictly anti-symmetric corridor entry arbitration evaluated ONLY
                                // from common tick-start state: active grant > longer wait (> 30t
                                // margin, preventing moving arrivals from starving waiters) > entity_id.
                                const bool a_go = (a.tick_start_deadlock_go > 0u);
                                const bool b_go = (ba.tick_start_deadlock_go > 0u);
                                if (b_go != a_go) {
                                    opp_entering_far_end = b_go;
                                } else {
                                    const int wa = static_cast<int>(a.tick_start_wait_ticks);
                                    const int wb = static_cast<int>(ba.tick_start_wait_ticks);
                                    if (wb > wa + 30 || (std::abs(wb - wa) <= 30 && ba.entity_id < a.entity_id)) {
                                        opp_entering_far_end = true;
                                    }
                                }
                            }
                        }
                        if (opposing_on_lane || opp_entering_far_end) {
                            const double t_pre = std::max(0.0, first_corner_t - corner_clear_t);
                            const double d_clear = std::max(0.0, (t_pre - 1.5) * static_cast<double>(v_nom));
                            const float v_res = (d_clear <= 1.0)
                                ? 0.0f
                                : static_cast<float>(std::sqrt(2.0 * static_cast<double>(kComfortBrake) * d_clear));
                            if (v_res < v_limit) {
                                v_limit = v_res;
                                tightest_blocker = bidx;
                                tightest_static = false;
                                tightest_same_dir = false;
                                tightest_corridor_hold = true;
                            }
                            break;
                        } else if (opp_waiting_far_end && first_corner_t <= 36.0) {
                            // Winner won entry against an opposing waiter at the far end: latch
                            // grant across the corner entry until fully on the shared lane!
                            if (a.deadlock_go_ticks < 70u) a.deadlock_go_ticks = 70u;
                        }
                    }
                }
            }
        }

        const double afx = sa[0].s;
        const double afz = sa[0].c;
        const double arx = sa[0].c;
        const double arz = -sa[0].s;
        const bool a_straight = (first_corner_t < 0.0) &&
                                (std::fabs(sa[0].c - sa[kDynSamples - 1].c) < 1e-4 &&
                                 std::fabs(sa[0].s - sa[kDynSamples - 1].s) < 1e-4);

        // Pedestrian crossing yield (Side A): smoothly brake ONLY for pedestrians actually inside
        // the road lane (|lat| < hx_a + 16 = 426u, strictly narrower than pedestrian kerb-wait 506u
        // so a kerb-waiting pedestrian can NEVER deadlock a stopped car!). Track tightest_ped_yield
        // so sustained continuous arrivals grant the waiting car a fair bounded crosswalk turn!
        bool tightest_ped_yield = false;
        for (uint32_t pi = 0; pi < npn; ++pi) {
            const WorldActor& pa = actors_[ped_nbrs[pi]];
            const double px = static_cast<double>(pa.pos.x);
            const double pz = static_cast<double>(pa.pos.z);
            const double dxp = px - sa[0].x;
            const double dzp = pz - sa[0].z;
            const double fwd_p = dxp * afx + dzp * afz;
            const double lat_p = std::fabs(dxp * arx + dzp * arz);
            if (lat_p >= hx_a - 64.0) {
                const double p_dot = std::fabs(std::sin(static_cast<double>(pa.yaw_rad)) * afx +
                                               std::cos(static_cast<double>(pa.yaw_rad)) * afz);
                if (p_dot > 0.75) continue;
            }
            if (fwd_p < -(hz_a + 128.0) && first_corner_t < 0.0) continue;
            if (px + 256.0 < ax0 || px - 256.0 > ax1 || pz + 256.0 < az0 || pz - 256.0 > az1) continue;
            for (int k = 1; k < kDynSamples; ++k) {
                if (point_in_obb(sa[k], pa.pos, 16.0, 96.0)) {
                    const double fwd_pk = (px - sa[k].x) * sa[k].s + (pz - sa[k].z) * sa[k].c;
                    if (fwd_pk < -(hz_a + 32.0)) continue;
                    double t_lo = kT[k - 1];
                    double t_hi = kT[k];
                    for (int bi = 0; bi < 4; ++bi) {
                        const double t_mid = 0.5 * (t_lo + t_hi);
                        const RouteSample ms = rt.evaluate(a.route_phase + t_mid);
                        const WorldPos mp = apply_lateral_offset(ms.pos, ms.yaw_rad, a.lateral_offset_u);
                        if (point_in_obb(FastObb::make(mp, ms.yaw_rad, hx_a, hz_a), pa.pos, 16.0, 96.0)) {
                            t_hi = t_mid;
                        } else {
                            t_lo = t_mid;
                        }
                    }
                    const double d_clear = std::max(0.0, (t_lo - 2.0) * static_cast<double>(v_nom));
                    const float v_ped = (d_clear <= 1.0)
                        ? 0.0f
                        : static_cast<float>(std::sqrt(2.0 * static_cast<double>(kComfortBrake) * d_clear));
                    if (v_ped < v_limit) {
                        v_limit = v_ped;
                        if (v_ped < 24.0f) tightest_ped_yield = true;
                    } else if (v_ped <= 0.5f) {
                        tightest_ped_yield = true;
                    }
                    break;
                }
            }
        }

        for (uint32_t ni = 0; ni < nn; ++ni) {
            const WorldActor& b = actors_[nbrs[ni]];
            const FastObb& bo = b_cur[ni];
            const double dir_dot = afx * bo.s + afz * bo.c;

            // Check narrow-pass oncoming pull-over (e.g. 720u separation vs 820u combined width).
            if (dir_dot < -0.65) {
                const double fwd_b = (bo.x - sa[0].x) * afx + (bo.z - sa[0].z) * afz;
                if (fwd_b >= -(hz_a + bo.hz + 256.0)) {
                    const double a_base_x = sa[0].x - arx * static_cast<double>(a.lateral_offset_u);
                    const double a_base_z = sa[0].z - arz * static_cast<double>(a.lateral_offset_u);
                    const double b_base_x = bo.x - bo.c * static_cast<double>(b.lateral_offset_u);
                    const double b_base_z = bo.z + bo.s * static_cast<double>(b.lateral_offset_u);
                    const double base_lat = (b_base_x - a_base_x) * arx + (b_base_z - a_base_z) * arz;
                    const double base_lat_abs = std::fabs(base_lat);
                    const double comb_hx = hx_a + bo.hx;
                    const double want_sep = comb_hx + 2.0 * kPadLat + 64.0;
                    if (base_lat_abs >= comb_hx - 320.0 && base_lat_abs < want_sep) {
                        const double need = want_sep - base_lat_abs;
                        const float shift = static_cast<float>(need * 0.55);
                        const float tgt = (base_lat >= 0.0) ? -shift : shift;
                        if (!has_lat_req || std::fabs(tgt) > std::fabs(desired_lat)) {
                            desired_lat = tgt;
                            has_lat_req = true;
                        }
                    }
                }
            }

            // Check 1: Current physical OBB of B along A's forward path (parked, queued, following, or turning!).
            const bool b_reversing = (b.yield_reverse_ticks > 0u) ||
                                     ((static_cast<double>(b.vx) * bo.s + static_cast<double>(b.vz) * bo.c) < -1.0);
            const bool b_stopped = b_reversing || (b.speed_init && b.cur_speed_u < 2.0f);
            const double fwd_b_0 = (bo.x - sa[0].x) * afx + (bo.z - sa[0].z) * afz;
            bool hit_static = false;
            if (bo.x + bo.rx >= ax0 && bo.x - bo.rx <= ax1 && bo.z + bo.rz >= az0 && bo.z - bo.rz <= az1) {
                for (int k = 1; k < kSamples; ++k) {
                    const double k_dot = sa[k].s * bo.s + sa[k].c * bo.c;
                    const double fwd_b_k = (bo.x - sa[k].x) * sa[k].s + (bo.z - sa[k].z) * sa[k].c;
                    // Never let symmetric longitudinal padding on A's REAR bumper hit a same-direction
                    // follower or parked car strictly behind sa[k] along sa[k]'s travel direction!
                    if (dir_dot > 0.5 && k_dot > 0.5 && fwd_b_0 < 0.0 &&
                        (sa[k].s * afx + sa[k].c * afz) > 0.5) {
                        continue;
                    }
                    double p1_lat = 20.0;
                    double p1_lon = 24.0;
                    if (k_dot > 0.35) {
                        if (fwd_b_k < 0.0) {
                            // B is strictly behind sa[k] (e.g. parked car behind return corner):
                            // require only physical non-penetration margin, never 200u rear pad!
                            p1_lat = 8.0;
                            p1_lon = 8.0;
                        } else {
                            p1_lat = kPadLat;
                            p1_lon = kPadLon;
                        }
                    } else if (std::fabs(k_dot) <= 0.35 && b_stopped) {
                        // Keep turning/stopped cross-cars outside our +88u corner tail-swing zone
                        // when ahead of us, while allowing tight lateral clearance when beside us.
                        p1_lat = 10.0;
                        p1_lon = (fwd_b_0 > 0.0 && b.route_id == a.route_id) ? 120.0 : 16.0;
                    }
                    if (fast_obb_hits(sa[k], p1_lat, p1_lon, bo, 0.0, 0.0)) {
                        hit_static = true;
                        double t_lo = kT[k - 1];
                        double t_hi = kT[k];
                        for (int bi = 0; bi < 4; ++bi) {
                            const double t_mid = 0.5 * (t_lo + t_hi);
                            const RouteSample ms = rt.evaluate(a.route_phase + t_mid);
                            const WorldPos mp = apply_lateral_offset(ms.pos, ms.yaw_rad, a.lateral_offset_u);
                            const FastObb mo = FastObb::make(mp, ms.yaw_rad, hx_a, hz_a);
                            if (fast_obb_hits(mo, p1_lat, p1_lon, bo, 0.0, 0.0)) t_hi = t_mid;
                            else t_lo = t_mid;
                        }
                        double t_hit = t_lo;

                        bool held_before_box = false;
                        const bool box_occupied = (t_hit <= first_corner_t + 12.0) ||
                                                  (b_stopped && b.wait_ticks >= 3u);
                        if (first_corner_t > 0.5 && t_hit > first_corner_t - 0.5 && box_occupied) {
                            const RouteSample rs_back = rt.evaluate(
                                (a.route_phase >= 28.0) ? (a.route_phase - 28.0)
                                : (rt.mode == RouteMode::Loop && rt.total_period_ticks > 0.0
                                   ? (a.route_phase - 28.0 + rt.total_period_ticks) : 0.0));
                            const double back_dot = sa[0].s * std::sin(static_cast<double>(rs_back.yaw_rad)) +
                                                    sa[0].c * std::cos(static_cast<double>(rs_back.yaw_rad));
                            if (back_dot > 0.70) {
                                const double t_pre_box = std::max(0.0, first_corner_t - corner_clear_t);
                                if (t_pre_box < t_hit) {
                                    t_hit = t_pre_box;
                                    held_before_box = true;
                                }
                            }
                        }

                        float v_safe = 0.0f;
                        if (k_dot > 0.60 && !b_stopped && !held_before_box) {
                            // String-stable safe-headway car-following: smoothly match leader speed
                            // without oscillation on smooth curves/roundabouts, and brake below leader
                            // speed when compressed before a sharp street corner (or critically close
                            // < 1.5 ticks) so followers never tailgate into corner tail-swing!
                            const double vb = static_cast<double>(b.cur_speed_u);
                            const double follow_head_t = (first_corner_t > 0.0) ? 3.0 : 2.4;
                            if (t_hit >= follow_head_t) {
                                const double d_gap = (t_hit - follow_head_t) * static_cast<double>(v_nom);
                                v_safe = static_cast<float>(std::sqrt(vb * vb + 2.0 * 8.0 * d_gap));
                            } else if (first_corner_t > 0.0) {
                                const double ratio = std::max(0.0, t_hit / follow_head_t);
                                v_safe = static_cast<float>(vb * ratio);
                            } else if (t_hit < 0.5) {
                                const double ratio = std::max(0.0, t_hit / 0.5);
                                v_safe = static_cast<float>(vb * ratio);
                            } else {
                                v_safe = static_cast<float>(vb);
                            }
                        } else {
                            // Add closing safety cushion when B is actively reversing toward A!
                            const double rev_extra = b_reversing ? 400.0 : 0.0;
                            const double head_t = held_before_box ? 1.2 : ((k_dot > 0.60) ? 2.0 : 2.5);
                            const double d_clear = std::max(0.0, (t_hit - head_t) * static_cast<double>(v_nom) - rev_extra);
                            v_safe = (d_clear <= 1.0)
                                   ? 0.0f
                                   : static_cast<float>(std::sqrt(2.0 * 8.5 * d_clear));
                        }
                        if (v_safe < v_limit || (v_safe <= 0.5f && tightest_blocker == POP_INVALID_INDEX)) {
                            if (v_safe < v_limit) v_limit = v_safe;
                            tightest_blocker = nbrs[ni];
                            tightest_static = true;
                            tightest_same_dir = ((dir_dot > 0.5 && (first_corner_t < 0.0 || t_hit < first_corner_t)) ||
                                                 (held_before_box && b.route_id == a.route_id && b_stopped));
                        }
                        break;
                    }
                }
                // Also anticipate the 25%/50%/75% diagonal corner-sweep envelope BEFORE reaching a sharp
                // street corner against both stationary and predicted-future positions of adjacent cars
                // (skipping rear followers behind A and parked cars strictly behind the post-turn exit!).
                const bool b_is_rear_follower = (dir_dot > 0.35 && fwd_b_0 < 0.0);
                const bool b_is_parked_rear = (b.route_id == POP_INVALID_ROUTE) &&
                    ((bo.x - corner_sweep_obb[2].x) * corner_sweep_obb[2].s +
                     (bo.z - corner_sweep_obb[2].z) * corner_sweep_obb[2].c < -hz_a);
                if (!hit_static && !b_is_rear_follower && !b_is_parked_rear &&
                    has_corner_sweep && first_corner_t > 0.2) {
                    bool sweep_hit = false;
                    if (b_stopped || first_corner_t <= 8.0) {
                        sweep_hit = fast_obb_hits(corner_sweep_obb[0], 14.0, 14.0, bo, 0.0, 0.0) ||
                                    fast_obb_hits(corner_sweep_obb[1], 14.0, 14.0, bo, 0.0, 0.0) ||
                                    fast_obb_hits(corner_sweep_obb[2], 14.0, 14.0, bo, 0.0, 0.0);
                    }
                    if (!sweep_hit && !b_stopped && first_corner_t <= 12.0) {
                        const bool b_ahead_or_prio = (fwd_b_0 > 32.0) ||
                                                     (fwd_b_0 >= -320.0 && (b.entity_id < a.entity_id || b.cur_speed_u > a.cur_speed_u + 4.0f));
                        if (b_ahead_or_prio) {
                            const double dt_pred = std::min(first_corner_t, 9.0);
                            const double dt_pair[2] = {dt_pred, std::min(dt_pred + 2.0, 11.0)};
                            for (int pi = 0; pi < 2 && !sweep_hit; ++pi) {
                                const WorldPos bp_fut{
                                    static_cast<int64_t>(std::llround(bo.x + static_cast<double>(b.vx) * dt_pair[pi])),
                                    b.pos.y,
                                    static_cast<int64_t>(std::llround(bo.z + static_cast<double>(b.vz) * dt_pair[pi]))
                                };
                                const FastObb bo_fut = FastObb::make(bp_fut, b.yaw_rad, bo.hx, bo.hz);
                                sweep_hit = fast_obb_hits(corner_sweep_obb[0], 16.0, 16.0, bo_fut, 0.0, 0.0) ||
                                            fast_obb_hits(corner_sweep_obb[1], 16.0, 16.0, bo_fut, 0.0, 0.0) ||
                                            fast_obb_hits(corner_sweep_obb[2], 16.0, 16.0, bo_fut, 0.0, 0.0);
                            }
                        }
                    }
                    if (sweep_hit) {
                        hit_static = true;
                        const double d_clear = std::max(0.0, (first_corner_t - 2.0) * static_cast<double>(v_nom));
                        const float v_safe = (d_clear <= 1.0)
                                           ? 0.0f
                                           : static_cast<float>(std::sqrt(2.0 * 8.5 * d_clear));
                        if (v_safe < v_limit || (v_safe <= 0.5f && tightest_blocker == POP_INVALID_INDEX)) {
                            if (v_safe < v_limit) v_limit = v_safe;
                            tightest_blocker = nbrs[ni];
                            tightest_static = true;
                            tightest_same_dir = false;
                        }
                    }
                }
                if (!b_is_rear_follower && !b_is_parked_rear && has_corner_sweep && first_corner_t > 0.0 &&
                    std::fabs(bo.x - static_cast<double>(corner_vertex.x)) < 2800.0 &&
                    std::fabs(bo.z - static_cast<double>(corner_vertex.z)) < 2800.0) {
                    const double d_caut = std::max(0.0, (first_corner_t - 5.0) * static_cast<double>(v_nom));
                    const float v_caut = static_cast<float>(std::sqrt(28.0 * 28.0 + 2.0 * 8.5 * d_caut));
                    if (v_caut < v_limit) v_limit = v_caut;
                }
            }

            // Check 2: Dynamic future-path intersection with moving routed vehicle B (crossings, merges, turns).
            if (b.route_id != POP_INVALID_ROUTE && b.route_id < routes_.size() &&
                !(b.route_id == a.route_id && b_stopped) &&
                !b.route_suspended && (b.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u &&
                routes_[b.route_id].has_motion) {
                const ActorRoute& brt = routes_[b.route_id];
                const double b_vnom = std::max(1.0, static_cast<double>(brt.speed_u_per_tick));
                if (static_cast<double>(brt.bounds_max.x) + bo.hz + 256.0 < ax0 ||
                    static_cast<double>(brt.bounds_min.x) - bo.hz - 256.0 > ax1 ||
                    static_cast<double>(brt.bounds_max.z) + bo.hz + 256.0 < az0 ||
                    static_cast<double>(brt.bounds_min.z) - bo.hz - 256.0 > az1) {
                    continue;
                }
                const double bdx = bo.x - sa[0].x;
                const double bdz = bo.z - sa[0].z;
                const double max_reach = (static_cast<double>(v_nom) + b_vnom) * 26.0 + 2048.0;
                if (bdx * bdx + bdz * bdz > max_reach * max_reach) continue;

                const double fwd_b_rel = bdx * afx + bdz * afz;
                const double lat_b_abs = std::fabs(bdx * arx + bdz * arz);
                if (dir_dot > 0.70 && fwd_b_rel < -100.0 && lat_b_abs < hx_a + bo.hx + 128.0) continue;
                if (dir_dot > 0.70 && fwd_b_rel > 0.0 && lat_b_abs < hx_a + bo.hx + 64.0) continue;

                if (a_straight && std::fabs(dir_dot) > 0.99) {
                    if (lat_b_abs > hx_a + bo.hx + 2.0 * kPadLat + 8.0) {
                        const RouteSample bs_end = brt.evaluate(b.route_phase + kT[kDynSamples - 1]);
                        if (std::fabs(static_cast<double>(bs_end.yaw_rad) - static_cast<double>(b.yaw_rad)) < 1e-3) {
                            continue;
                        }
                    }
                }

                FastObb sb[kDynSamples]{};
                double bx0 = 1e30, bx1 = -1e30, bz0 = 1e30, bz1 = -1e30;
                sb[0] = bo;
                bx0 = sb[0].x - sb[0].rx; bx1 = sb[0].x + sb[0].rx;
                bz0 = sb[0].z - sb[0].rz; bz1 = sb[0].z + sb[0].rz;
                for (int k = 1; k < kDynSamples; ++k) {
                    const RouteSample bs = brt.evaluate(b.route_phase + kT[k]);
                    const WorldPos bp = apply_lateral_offset(bs.pos, bs.yaw_rad, b.lateral_offset_u);
                    sb[k] = FastObb::make(bp, bs.yaw_rad, bo.hx, bo.hz);
                    if (sb[k].x - sb[k].rx < bx0) bx0 = sb[k].x - sb[k].rx;
                    if (sb[k].x + sb[k].rx > bx1) bx1 = sb[k].x + sb[k].rx;
                    if (sb[k].z - sb[k].rz < bz0) bz0 = sb[k].z - sb[k].rz;
                    if (sb[k].z + sb[k].rz > bz1) bz1 = sb[k].z + sb[k].rz;
                }
                if (bx1 < ax0 || bx0 > ax1 || bz1 < az0 || bz0 > az1) continue;

                const bool b_head_waiting = (b.wait_ticks >= 8u && !b.wait_blocked_same_dir && b_stopped);
                const bool a_head_waiting = (a.wait_ticks >= 8u && !a.wait_blocked_same_dir &&
                                             a.speed_init && a.cur_speed_u < 2.0f);
                const double max_dt = (b_head_waiting || a_head_waiting || first_corner_t > 0.0) ? 24.0 : 14.0;

                bool a_in_box = false;
                bool b_in_box = false;
                double t_a_enter = 1e30;
                double t_b_enter = 1e30;
                for (int ka = 0; ka < kDynSamples; ++ka) {
                    for (int kb = 0; kb < kDynSamples; ++kb) {
                        if (ka == 0 && kb == 0) continue;
                        if (ka == 0) {
                            const bool b_ahead_same = (dir_dot > 0.70 && fwd_b_rel > 0.0);
                            if (!b_ahead_same &&
                                fast_obb_hits(sa[0], 12.0, 12.0, sb[kb], 12.0, 12.0)) {
                                a_in_box = true;
                            }
                            continue;
                        }
                        if (kb == 0) {
                            if (kT[ka] <= 12.0 &&
                                (sa[ka].s * sb[0].s + sa[ka].c * sb[0].c) < 0.70 &&
                                fast_obb_hits(sa[ka], 12.0, 12.0, sb[0], 12.0, 12.0)) {
                                b_in_box = true;
                            }
                            continue;
                        }
                        if (std::fabs(kT[ka] - kT[kb]) > max_dt) continue;
                        if (fast_obb_hits(sa[ka], kPadLat, 64.0, sb[kb], kPadLat, 64.0)) {
                            if (kT[ka] < t_a_enter) t_a_enter = kT[ka];
                            if (kT[kb] < t_b_enter) t_b_enter = kT[kb];
                        }
                    }
                }
                if (t_a_enter < 1e29 || b_in_box) {
                    bool b_has_priority = false;
                    const bool a_ready = (t_a_enter <= 16.0);
                    const bool b_ready = (t_b_enter <= 16.0);
                    const bool a_can_go = !a.wait_blocked_same_dir;
                    const bool b_can_go = !b.wait_blocked_same_dir;
                    const bool a_won_zipper = (a.wait_ticks >= 8u && a_ready && a_can_go &&
                                               static_cast<int>(a.wait_ticks) >= static_cast<int>(b.wait_ticks) + 8);
                    const bool b_won_zipper = (b.wait_ticks >= 8u && b_ready && b_can_go &&
                                               static_cast<int>(b.wait_ticks) >= static_cast<int>(a.wait_ticks) + 8);

                    if (a_in_box && !b_in_box) {
                        b_has_priority = false;
                    } else if (b_in_box && !a_in_box) {
                        b_has_priority = true;
                    } else if (a.deadlock_go_ticks > 0u && b.deadlock_go_ticks == 0u) {
                        b_has_priority = false;
                    } else if (b.deadlock_go_ticks > 0u && a.deadlock_go_ticks == 0u) {
                        b_has_priority = true;
                    } else if (a_won_zipper) {
                        b_has_priority = false;
                    } else if (b_won_zipper) {
                        b_has_priority = true;
                    } else if (t_b_enter + 2.0 < t_a_enter) {
                        b_has_priority = true;
                    } else if (t_a_enter + 2.0 < t_b_enter) {
                        b_has_priority = false;
                    } else {
                        b_has_priority = (b.entity_id < a.entity_id);
                    }

                    // Never yield in Check 2 dynamic crossing lookahead to a stopped vehicle B that
                    // is held outside a single-lane corridor entrance or already blocked by A:
                    // B cannot advance until A clears the corridor/intersection (Check 1 & Check 3
                    // still enforce physical non-penetration against B's footprint!).
                    const bool b_held_for_corridor_or_a =
                        b_stopped && !b_in_box && !b.tick_start_yielding &&
                        (b.tick_start_corridor_hold || b.blocked_by_actor == actor_idx);
                    const bool ignore_stalled_b = b_held_for_corridor_or_a ||
                                                  (!b_won_zipper && b_stopped && !b_in_box &&
                                                   !hit_static && (b.wait_blocked_same_dir || t_b_enter >= t_a_enter));
                    if (b_has_priority && !ignore_stalled_b) {
                        double t_stop = (t_a_enter < 1e29) ? t_a_enter : 1.0;
                        bool used_pre_box = false;
                        if (first_corner_t > 0.0 && !a_in_box && first_corner_t <= kT[kDynSamples - 1]) {
                            const double t_pre = std::max(0.0, first_corner_t - corner_clear_t);
                            if (t_pre < t_stop) {
                                t_stop = t_pre;
                                used_pre_box = true;
                            }
                        }
                        const double d_stop = std::max(0.0, (t_stop - (used_pre_box ? 1.2 : 2.5)) * static_cast<double>(v_nom));
                        const float v_safe = (d_stop <= 1.0)
                                           ? 0.0f
                                           : static_cast<float>(std::sqrt(2.0 * 9.0 * d_stop));
                        if (v_safe < v_limit) {
                            v_limit = v_safe;
                            tightest_blocker = nbrs[ni];
                            tightest_static = false;
                            tightest_same_dir = false;
                        }
                    }
                }
            }
        }

        // Smooth lateral offset adjustment (checked against StaticProxies so pull-over never enters walls).
        float cand_lat = a.lateral_offset_u;
        const float lat_diff = desired_lat - a.lateral_offset_u;
        if (std::fabs(lat_diff) > 0.5f) {
            const float step_lat = std::max(-24.0f, std::min(24.0f, lat_diff));
            const float try_lat = a.lateral_offset_u + step_lat;
            const WorldPos try_pos = apply_lateral_offset(rt.evaluate(a.route_phase).pos, a.yaw_rad, try_lat);
            const int32_t check_r = static_cast<int32_t>(std::max(hx_a, hz_a));
            if (!grid_anchored_ || !grid_.any_in_radius(GridCategory::StaticProxies, try_pos, check_r, 512,
                                                        [](const GridHit&) { return true; })) {
                cand_lat = try_lat;
            }
        }

        // Smooth kinematic speed ramp (bounded accel & decel eliminates 1-tick speed cliffs & merge stutter!).
        float cand_spd = a.cur_speed_u;
        if (v_limit > a.cur_speed_u) {
            cand_spd = std::min(v_limit, a.cur_speed_u + kAccel);
        } else {
            cand_spd = std::max(v_limit, a.cur_speed_u - kMaxBrake);
            if (v_limit <= 0.5f && cand_spd <= kMaxBrake) cand_spd = 0.0f;
        }
        if (cur_max_pen > 0.0) {
            cand_spd = std::max(cand_spd, v_nom);
        }

        // Check 3 (Hard Non-Penetration + Simultaneous Swept-OBB Commit Guard):
        // verify exact 2D physical OBB AND intermediate swept poses (u = 0.25, 0.50, 0.75) against
        // EVERY vehicle neighbor AND pedestrian clearance before committing progress or turns!
        static constexpr double kFracs[9] = {1.0, 0.875, 0.75, 0.625, 0.5, 0.375, 0.25, 0.125, 0.0};
        bool committed = false;
        float committed_spd = 0.0f;
        uint32_t pen_blocker = POP_INVALID_INDEX;
        for (int fi = 0; fi < 9; ++fi) {
            const double f = (cand_spd > 0.0f) ? kFracs[fi] : 0.0;
            double step_t = (static_cast<double>(cand_spd) * f) / static_cast<double>(v_nom);
            RouteSample cs = rt.evaluate(a.route_phase + step_t);
            WorldPos cpos = apply_lateral_offset(cs.pos, cs.yaw_rad, cand_lat);
            const float raw_dyaw = shortest_angle_diff(cs.yaw_rad, a.yaw_rad);
            if (step_t > 0.0 && std::fabs(raw_dyaw) > 2.6f &&
                std::hypot(static_cast<double>(cpos.x - step_start_pos.x),
                           static_cast<double>(cpos.z - step_start_pos.z)) <= 0.5) {
                step_t += 0.05;
                cs = rt.evaluate(a.route_phase + step_t);
                cpos = apply_lateral_offset(cs.pos, cs.yaw_rad, cand_lat);
            }
            // Never rotate in-place while stopped (f == 0); strictly rate-limit ALL forward turns
            // (<= 27.5 deg/t, zero instantaneous 164..180 deg yaw snaps on hairpins!).
            float cand_yaw = a.yaw_rad;
            if (f > 0.0) {
                cand_yaw = (std::fabs(raw_dyaw) <= kMaxFwdYawStep)
                    ? cs.yaw_rad
                    : (a.yaw_rad + (raw_dyaw > 0.0f ? kMaxFwdYawStep : -kMaxFwdYawStep));
            }
            const FastObb cand_o = FastObb::make(cpos, cand_yaw, hx_a, hz_a);
            double max_pen = 0.0;
            bool swept_blocked = false;
            for (uint32_t ni = 0; ni < nn; ++ni) {
                const double pen = fast_obb_pen(cand_o, b_cur[ni], 4.0);
                if (pen > max_pen) {
                    max_pen = pen;
                    if (fi == 0) pen_blocker = nbrs[ni];
                }
                if (cur_max_pen == 0.0 && pen == 0.0 &&
                    swept_pair_hits(step_start_pos, step_start_yaw, cpos, cand_yaw,
                                    actors_[nbrs[ni]], b_cur[ni].hx, b_cur[ni].hz, false, 4.0)) {
                    swept_blocked = true;
                    if (fi == 0 && pen_blocker == POP_INVALID_INDEX) pen_blocker = nbrs[ni];
                    break;
                }
            }
            bool ped_blocked = false;
            if (!swept_blocked && max_pen == 0.0 && f > 0.0) {
                for (uint32_t pi = 0; pi < npn; ++pi) {
                    const WorldActor& pa = actors_[ped_nbrs[pi]];
                    if (!point_in_obb(sa[0], pa.pos, 8.0, 12.0) &&
                        point_in_obb(cand_o, pa.pos, 10.0, 16.0)) {
                        const double dxp = static_cast<double>(pa.pos.x) - cand_o.x;
                        const double dzp = static_cast<double>(pa.pos.z) - cand_o.z;
                        const double lat_p = std::fabs(dxp * cand_o.c - dzp * cand_o.s);
                        bool parallel_kerb = false;
                        if (lat_p >= hx_a - 64.0) {
                            const double p_dot = std::fabs(std::sin(static_cast<double>(pa.yaw_rad)) * cand_o.s +
                                                           std::cos(static_cast<double>(pa.yaw_rad)) * cand_o.c);
                            if (p_dot > 0.75) parallel_kerb = true;
                        }
                        if (!parallel_kerb) {
                            ped_blocked = true;
                            break;
                        }
                    }
                }
            }
            bool allowed = !swept_blocked && !ped_blocked &&
                           ((cur_max_pen == 0.0) ? (max_pen == 0.0) : (max_pen + 1.0 < cur_max_pen));
            if (!allowed && !swept_blocked && !ped_blocked && cur_max_pen > 0.0 && f > 0.0) {
                bool exiting = true;
                for (uint32_t ni = 0; ni < nn; ++ni) {
                    const double pen = fast_obb_pen(cand_o, b_cur[ni], 4.0);
                    if (pen <= 0.0) continue;
                    const double old_pen = fast_obb_pen(sa[0], b_cur[ni], 4.0);
                    if (old_pen <= 0.0) { exiting = false; break; }
                    const double ddot = std::fabs(afx * b_cur[ni].s + afz * b_cur[ni].c);
                    const double b_to_a_along_b = (sa[0].x - b_cur[ni].x) * b_cur[ni].s +
                                                  (sa[0].z - b_cur[ni].z) * b_cur[ni].c;
                    if (!(ddot < 0.35 && b_to_a_along_b > 0.0 && pen <= old_pen + 1.0)) {
                        exiting = false;
                        break;
                    }
                }
                if (exiting) allowed = true;
            }
            if (allowed) {
                const double moved_d = std::hypot(static_cast<double>(cpos.x - step_start_pos.x),
                                                  static_cast<double>(cpos.z - step_start_pos.z));
                const float eff_spd = (cs.moving && moved_d > 0.5)
                                    ? static_cast<float>(static_cast<double>(cand_spd) * f)
                                    : 0.0f;
                a.route_phase += step_t;
                a.pos = cpos;
                a.yaw_rad = cand_yaw;
                a.cur_speed_u = eff_spd;
                a.lateral_offset_u = cand_lat;
                if (eff_spd > 0.0f) {
                    a.vx = static_cast<float>(std::sin(static_cast<double>(cand_yaw)) * static_cast<double>(eff_spd));
                    a.vz = static_cast<float>(std::cos(static_cast<double>(cand_yaw)) * static_cast<double>(eff_spd));
                } else {
                    a.vx = 0.0f;
                    a.vz = 0.0f;
                }
                a.clip_id = cs.clip_id;
                a.phase = cs.anim_phase;
                committed = true;
                committed_spd = eff_spd;
                break;
            }
            if (cand_spd <= 0.0f) break;
        }
        // Propagate Check 3's physical/swept blocker whenever Check 3 cut a moving command down to stop!
        if ((!committed || (cand_spd >= 4.0f && committed_spd < 4.0f)) && pen_blocker != POP_INVALID_INDEX) {
            tightest_blocker = pen_blocker;
            tightest_static = true;
            if (pen_blocker < actors_.size()) {
                const WorldActor& pb = actors_[pen_blocker];
                const double p_dot = afx * std::sin(static_cast<double>(pb.yaw_rad)) +
                                     afz * std::cos(static_cast<double>(pb.yaw_rad));
                const double p_fwd = static_cast<double>(pb.pos.x - a.pos.x) * afx +
                                     static_cast<double>(pb.pos.z - a.pos.z) * afz;
                // Only mark same-direction queue follower when blocker is actually AHEAD of A
                // (if a follower behind clipped A's corner tail-swing, A is the leader and MUST win!).
                tightest_same_dir = (p_dot > 0.5 && p_fwd > 0.0);
            }
        }
        if (!committed) {
            a.cur_speed_u = 0.0f;
            a.vx = 0.0f;
            a.vz = 0.0f;
        }
        if (a.deadlock_go_ticks > 0u) --a.deadlock_go_ticks;
        if (a.ped_claim_ticks > 0u) --a.ped_claim_ticks;
        const float moving_clear_spd = std::min(48.0f, std::max(4.0f, 0.5f * v_nom));
        if (committed && committed_spd >= moving_clear_spd) {
            a.wait_ticks = 0;
            a.ped_wait_ticks = 0;
            if (a.ped_claim_ticks > 20u && !tightest_ped_yield) a.ped_claim_ticks = 20u;
            a.blocked_by_actor = POP_INVALID_INDEX;
            a.wait_blocked_static = false;
            a.wait_blocked_same_dir = false;
            a.corridor_hold = false;
        } else if (committed && committed_spd >= 4.0f) {
            if (!tightest_ped_yield) a.ped_wait_ticks = 0;
            a.blocked_by_actor = POP_INVALID_INDEX;
            a.wait_blocked_static = false;
            a.wait_blocked_same_dir = false;
            a.corridor_hold = tightest_corridor_hold;
        } else {
            if (a.wait_ticks < 60000u) ++a.wait_ticks;
            a.blocked_by_actor = (tightest_blocker != POP_INVALID_INDEX) ? tightest_blocker : pen_blocker;
            a.wait_blocked_static = tightest_static || (!committed && pen_blocker != POP_INVALID_INDEX);
            a.wait_blocked_same_dir = tightest_same_dir;
            a.corridor_hold = tightest_corridor_hold;
            if (tightest_ped_yield && a.blocked_by_actor == POP_INVALID_INDEX) {
                if (a.ped_wait_ticks < 6000u) ++a.ped_wait_ticks;
                // Fair bounded crosswalk turn: after 45 ticks (1.5 s) yielding to continuous
                // pedestrian arrivals, hold NEW kerb arrivals for 90 ticks while draining walkers
                // already on the road so neither car nor pedestrians ever starve!
                if (a.ped_wait_ticks >= 45u && a.ped_claim_ticks == 0u) {
                    a.ped_claim_ticks = 90u;
                    a.ped_wait_ticks = 0u;
                }
            } else {
                a.ped_wait_ticks = 0;
            }
        }
        update_progress_tracker();
        commit_grid_pose();
    }
    a.last_sim_tick = tick_num;
}

void PopulationManager::resolve_vehicle_deadlocks(const CameraView& view, uint64_t tick_num) {
    (void)tick_num;
    if (active_kind_count_[static_cast<size_t>(ActorKind::Vehicle)] < 2u) return;

    // Detect directed standstill cycles (A -> B -> ... -> A) and head-on no-progress conflicts
    // among active moving-route vehicles. Legitimate queues behind stationary/parked obstacles
    // terminate at blocked_by_actor==INVALID and are NEVER treated as cycles. Zero heap allocs.
    for (uint32_t start_idx : active_list_) {
        if (start_idx >= actors_.size()) continue;
        WorldActor& start_a = actors_[start_idx];
        if (!start_a.alive || start_a.kind != ActorKind::Vehicle) continue;
        if (start_a.wait_ticks < 30u || start_a.blocked_by_actor == POP_INVALID_INDEX) continue;
        if (start_a.deadlock_go_ticks > 0u || start_a.yield_reverse_ticks > 0u ||
            start_a.yield_for_entity != INVALID_ID) continue;
        if (start_a.route_id == POP_INVALID_ROUTE || start_a.route_id >= routes_.size() ||
            !routes_[start_a.route_id].has_motion || start_a.route_suspended ||
            (start_a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u) {
            continue;
        }

        uint32_t chain[64]{};
        int len = 0;
        uint32_t cur = start_idx;
        int cyc_begin = -1;
        while (len < 64 && cur < actors_.size()) {
            const WorldActor& ca = actors_[cur];
            if (!ca.alive || ca.kind != ActorKind::Vehicle || ca.wait_ticks < 20u ||
                ca.blocked_by_actor == POP_INVALID_INDEX) {
                break;
            }
            if (ca.route_id == POP_INVALID_ROUTE || ca.route_id >= routes_.size() ||
                !routes_[ca.route_id].has_motion) {
                break;
            }
            for (int k = 0; k < len; ++k) {
                if (chain[k] == cur) {
                    cyc_begin = k;
                    break;
                }
            }
            if (cyc_begin >= 0) break;
            chain[len++] = cur;
            cur = ca.blocked_by_actor;
        }
        if (cyc_begin < 0) continue;

        bool already_resolving = false;
        uint32_t winner_idx = chain[cyc_begin];
        uint32_t worst_wait_idx = chain[cyc_begin];
        for (int k = cyc_begin; k < len; ++k) {
            const WorldActor& ca = actors_[chain[k]];
            if (ca.deadlock_go_ticks > 0u || ca.yield_reverse_ticks > 0u ||
                ca.yield_for_entity != INVALID_ID) {
                already_resolving = true;
                break;
            }
            const WorldActor& wa = actors_[winner_idx];
            const int ca_rank = ca.corridor_hold ? 0
                              : ((!ca.wait_blocked_static && !ca.wait_blocked_same_dir) ? 3
                              : (!ca.wait_blocked_static ? 2
                              : (!ca.wait_blocked_same_dir ? 1 : 0)));
            const int wa_rank = wa.corridor_hold ? 0
                              : ((!wa.wait_blocked_static && !wa.wait_blocked_same_dir) ? 3
                              : (!wa.wait_blocked_static ? 2
                              : (!wa.wait_blocked_same_dir ? 1 : 0)));
            if ((ca_rank > wa_rank) ||
                (ca_rank == wa_rank &&
                 (ca.wait_ticks > wa.wait_ticks ||
                  (ca.wait_ticks == wa.wait_ticks && ca.entity_id < wa.entity_id)))) {
                winner_idx = chain[k];
            }
            if (ca.wait_ticks > actors_[worst_wait_idx].wait_ticks) {
                worst_wait_idx = chain[k];
            }
        }
        if (already_resolving) continue;

        const int cyc_len = len - cyc_begin;
        // Check if this is a direct 2-car head-on conflict on a shared lane!
        bool head_on_pair = false;
        if (cyc_len == 2) {
            const uint32_t i0 = chain[cyc_begin];
            const uint32_t i1 = chain[cyc_begin + 1];
            const WorldActor& c0 = actors_[i0];
            const WorldActor& c1 = actors_[i1];
            const double ddot = std::sin(static_cast<double>(c0.yaw_rad)) * std::sin(static_cast<double>(c1.yaw_rad)) +
                                std::cos(static_cast<double>(c0.yaw_rad)) * std::cos(static_cast<double>(c1.yaw_rad));
            if (ddot < -0.5) {
                head_on_pair = true;
                // Deterministic persistent winner for head-on single-lane conflicts, flipping
                // direction cleanly if the preferred yielder's retreat previously failed!
                uint32_t pref_w = (c0.entity_id < c1.entity_id) ? i0 : i1;
                uint32_t pref_y = (pref_w == i0) ? i1 : i0;
                const bool y_failed = (actors_[pref_y].last_failed_yield_for == actors_[pref_w].entity_id &&
                                       actors_[pref_y].yield_fail_cooldown > 0u);
                const bool w_failed = (actors_[pref_w].last_failed_yield_for == actors_[pref_y].entity_id &&
                                       actors_[pref_w].yield_fail_cooldown > 0u);
                winner_idx = (y_failed && !w_failed) ? pref_y : pref_w;
            }
        }

        // For non-head-on multi-car box cycles that persist past 90 ticks, rotate winner cleanly
        // (never rotating onto a car held outside an occupied single-lane corridor!).
        if (!head_on_pair && cyc_len > 1 && actors_[worst_wait_idx].wait_ticks >= 90u) {
            const int rot = static_cast<int>((tick_num / 50ull) % static_cast<uint64_t>(cyc_len));
            const uint32_t rot_idx = chain[cyc_begin + rot];
            if (!actors_[rot_idx].corridor_hold) {
                winner_idx = rot_idx;
            }
        }

        WorldActor& winner = actors_[winner_idx];
        winner.deadlock_go_ticks = 130u;
        const uint32_t yielder_idx = winner.blocked_by_actor;
        if (yielder_idx < actors_.size() && yielder_idx != winner_idx && actors_[yielder_idx].alive) {
            WorldActor& yielder = actors_[yielder_idx];
            const uint16_t base_rev = head_on_pair ? 90u : 72u;
            yielder.yield_reverse_ticks = base_rev;
            yielder.yield_stuck_ticks = 0u;
            if (head_on_pair) {
                // Latch yielder persistently until it backs completely off winner's lane into a refuge!
                yielder.yield_for_entity = winner.entity_id;
            }
            // Limit preemptive cascade (additional rear followers are propagated on-demand
            // geometrically whenever the reversing car actually needs space behind it!).
            const int max_cascade = head_on_pair ? 8 : 2;
            uint32_t prev_y = yielder_idx;
            for (int depth = 0; depth < max_cascade; ++depth) {
                uint32_t fol_idx = POP_INVALID_INDEX;
                for (uint32_t cand_idx : active_list_) {
                    if (cand_idx >= actors_.size() || cand_idx == winner_idx || cand_idx == prev_y) continue;
                    const WorldActor& fa = actors_[cand_idx];
                    if (!fa.alive || fa.kind != ActorKind::Vehicle || fa.yield_reverse_ticks > 0u) continue;
                    if (fa.blocked_by_actor == prev_y && fa.wait_blocked_same_dir) {
                        fol_idx = cand_idx;
                        break;
                    }
                }
                if (fol_idx == POP_INVALID_INDEX) break;
                actors_[fol_idx].yield_reverse_ticks = static_cast<uint16_t>(std::max(28, int(base_rev) - depth * 4));
                actors_[fol_idx].yield_stuck_ticks = 0u;
                prev_y = fol_idx;
            }
        }

        // Last-resort safety valve: if a cycle stayed genuinely stuck > 6 s (wait >= 180 or no-progress
        // >= 600 without active backing), retire a hidden distant (>14b off-camera) unpinned ambient car.
        if (actors_[worst_wait_idx].wait_ticks >= 180u ||
            actors_[worst_wait_idx].no_progress_ticks >= 600u) {
            for (int k = cyc_begin; k < len; ++k) {
                const uint32_t cidx = chain[k];
                const WorldActor& ca = actors_[cidx];
                if (!ca.ambient || ca.pin_flags != PIN_NONE || ca.fixed_native) continue;
                const double dist_u = horiz_dist_u(ca.pos, view.focus_pos);
                const bool occluded = view.is_occluded &&
                                      view.is_occluded(view.eye_pos, ca.pos, view.occlusion_ctx);
                if (dist_u > 14.0 * BLOCK_UNITS && (!view.in_frustum(ca.pos, 512.0f) || occluded)) {
                    retire_scratch_.push_back(cidx);
                    break;
                }
            }
        }
    }
}

void PopulationManager::step_actor_route(WorldActor& a, uint32_t actor_idx, uint64_t tick_num) {
    if (a.kind == ActorKind::Vehicle) {
        step_vehicle_route(a, actor_idx, tick_num);
        return;
    }
    if (a.route_id != POP_INVALID_ROUTE && a.route_id < routes_.size() &&
        !a.route_suspended && (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u) {
        const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
        if (dt > 0) {
            const double cand_phase = a.route_phase + static_cast<double>(dt);
            const RouteSample rs = routes_[a.route_id].evaluate(cand_phase);
            WorldPos cand_pos = rs.pos;
            bool ped_blocked = false;

            // Pedestrian-vehicle crossing clearance (Side B): wait at the kerb before stepping into
            // a vehicle's footprint or approaching stopping corridor; never walk through car OBBs!
            if ((a.kind == ActorKind::Pedestrian || a.kind == ActorKind::StoryNpc) &&
                grid_anchored_ &&
                active_kind_count_[static_cast<size_t>(ActorKind::Vehicle)] > 0u) {
                GridHit vhits[8]{};
                const uint32_t nvh = grid_.query_radius(GridCategory::Vehicles, cand_pos, 2560, 512, vhits, 8);
                if (nvh > 0u) {
                const double p_spd = std::hypot(static_cast<double>(rs.vx), static_cast<double>(rs.vz));
                const double pfx = (p_spd > 0.1) ? (static_cast<double>(rs.vx) / p_spd) : std::sin(static_cast<double>(rs.yaw_rad));
                const double pfz = (p_spd > 0.1) ? (static_cast<double>(rs.vz) / p_spd) : std::cos(static_cast<double>(rs.yaw_rad));
                for (uint32_t vi = 0; vi < nvh; ++vi) {
                    const uint32_t vidx = vhits[vi].user_index;
                    if (vidx >= actors_.size()) continue;
                    const WorldActor& v = actors_[vidx];
                    if (!v.alive || v.kind != ActorKind::Vehicle || v.layer != a.layer) continue;
                    const double vc = std::cos(static_cast<double>(v.yaw_rad));
                    const double vs = std::sin(static_cast<double>(v.yaw_rad));
                    const double hx_v = static_cast<double>(v.half_x > 64 ? v.half_x : 410);
                    const double hz_v = static_cast<double>(v.half_z > 64 ? v.half_z : 910);

                    const double cur_dx = static_cast<double>(a.pos.x - v.pos.x);
                    const double cur_dz = static_cast<double>(a.pos.z - v.pos.z);
                    const double cur_lx = cur_dx * vc - cur_dz * vs;
                    const double cur_lz = cur_dx * vs + cur_dz * vc;

                    const double cnd_dx = static_cast<double>(cand_pos.x - v.pos.x);
                    const double cnd_dz = static_cast<double>(cand_pos.z - v.pos.z);
                    const double cnd_lx = cnd_dx * vc - cnd_dz * vs;
                    const double cnd_lz = cnd_dx * vs + cnd_dz * vc;

                    const double parallel_dot = std::fabs(pfx * vs + pfz * vc);
                    // Kerb-wait footprint (hx_v + 96 = 506u) is strictly wider than vehicle road-yield
                    // width (hx_a + 16 = 426u) so kerb-waiting pedestrians never deadlock stopped cars!
                    const bool cur_inside = (std::fabs(cur_lx) < hx_v + 96.0 && std::fabs(cur_lz) < hz_v + 128.0);
                    const bool cnd_inside = (std::fabs(cnd_lx) < hx_v + 96.0 && std::fabs(cnd_lz) < hz_v + 128.0);

                    // Rule 3: Parallel narrow-kerb walker (e.g. sidewalk inside car fender): sidestep
                    // cleanly outward past the fender instead of walking inside the car or freezing!
                    if (parallel_dot > 0.75 && std::fabs(cnd_lx) >= hx_v - 144.0 &&
                        std::fabs(cnd_lx) < hx_v + 96.0 &&
                        cnd_lz > -(hz_v + 256.0) && cnd_lz < hz_v + 896.0) {
                        const double side = (cnd_lx >= 0.0) ? 1.0 : -1.0;
                        const double shift = (hx_v + 112.0) - std::fabs(cnd_lx);
                        cand_pos.x += static_cast<int64_t>(std::llround(vc * side * shift));
                        cand_pos.z += static_cast<int64_t>(std::llround(-vs * side * shift));
                        continue;
                    }

                    // Rule 1: Hard footprint guard - never step into a vehicle's OBB when outside!
                    if (cnd_inside) {
                        if (!cur_inside) {
                            ped_blocked = true;
                            break;
                        }
                        // Already inside (e.g. tick-0 overlap): step laterally outward to clear immediately!
                        const double side = (cnd_lx >= 0.0) ? 1.0 : -1.0;
                        const double shift = (hx_v + 104.0) - std::fabs(cnd_lx);
                        cand_pos.x += static_cast<int64_t>(std::llround(vc * side * shift));
                        cand_pos.z += static_cast<int64_t>(std::llround(-vs * side * shift));
                        continue;
                    }

                    // Rule 2: Kerb wait before stepping into an approaching moving vehicle's stopping
                    // corridor OR a stopped waiting vehicle's bounded fair crosswalk turn (draining
                    // walkers already in the road while holding NEW kerb arrivals cleanly!).
                    const double v_spd = std::max(static_cast<double>(v.cur_speed_u),
                                                  std::hypot(static_cast<double>(v.vx), static_cast<double>(v.vz)));
                    if (v_spd >= 4.0 || v.ped_claim_ticks > 0u) {
                        double stop_dist = (v_spd * v_spd) / 14.0 + v_spd * 3.0 + 384.0;
                        if (v.ped_claim_ticks > 0u && stop_dist < 960.0) stop_dist = 960.0;
                        const bool cur_in_lane = (std::fabs(cur_lx) < hx_v + 96.0 &&
                                                  cur_lz > -(hz_v + 96.0) && cur_lz < hz_v + stop_dist);
                        const bool cnd_in_lane = (std::fabs(cnd_lx) < hx_v + 96.0 &&
                                                  cnd_lz > -(hz_v + 96.0) && cnd_lz < hz_v + stop_dist);
                        if (!cur_in_lane && cnd_in_lane) {
                            ped_blocked = true;
                            break;
                        }
                    }
                }
                }
            }

            if (ped_blocked) {
                a.vx = 0.0f;
                a.vz = 0.0f;
            } else {
                a.route_phase = cand_phase;
                a.pos = cand_pos;
                a.yaw_rad = rs.yaw_rad;
                a.vx = rs.vx;
                a.vz = rs.vz;
                a.clip_id = rs.clip_id;
                a.phase = rs.anim_phase;
                a.cell = cell_of(a.pos, a.layer);
            }
        }
    }
    a.last_sim_tick = tick_num;
}

void PopulationManager::resolve_pedestrian_vehicle_clearance() {
    if (!grid_anchored_ || routes_.empty() ||
        active_kind_count_[static_cast<size_t>(ActorKind::Vehicle)] == 0u ||
        active_kind_count_[static_cast<size_t>(ActorKind::Pedestrian)] == 0u) {
        return;
    }
    GridHit phits[32]{};
    for (uint32_t vidx : active_list_) {
        if (vidx >= actors_.size()) continue;
        const WorldActor& v = actors_[vidx];
        if (!v.alive || v.kind != ActorKind::Vehicle || v.in_sleep_list) continue;
        const double hx_v = static_cast<double>(v.half_x > 64 ? v.half_x : 410);
        const double hz_v = static_cast<double>(v.half_z > 64 ? v.half_z : 910);
        const double vc = std::cos(static_cast<double>(v.yaw_rad));
        const double vs = std::sin(static_cast<double>(v.yaw_rad));
        const int32_t ext = static_cast<int32_t>(std::max(hx_v, hz_v)) + 96;
        const uint32_t np = grid_.query_radius(GridCategory::Pedestrians, v.pos, ext, 512, phits, 32);
        for (uint32_t pi = 0; pi < np; ++pi) {
            const uint32_t pidx = phits[pi].user_index;
            if (pidx >= actors_.size()) continue;
            WorldActor& p = actors_[pidx];
            if (!p.alive || p.layer != v.layer ||
                (p.kind != ActorKind::Pedestrian && p.kind != ActorKind::StoryNpc)) {
                continue;
            }
            // Only separate population-routed walkers (never alter externally posed actors!).
            if (p.route_id == POP_INVALID_ROUTE || p.route_suspended ||
                (p.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u) {
                continue;
            }
            const double dx = static_cast<double>(p.pos.x - v.pos.x);
            const double dz = static_cast<double>(p.pos.z - v.pos.z);
            const double lx = dx * vc - dz * vs;
            const double lz = dx * vs + dz * vc;
            if (std::fabs(lx) < hx_v + 16.0 && std::fabs(lz) < hz_v + 16.0) {
                const double side = (lx >= 0.0) ? 1.0 : -1.0;
                const double shift = (hx_v + 36.0) - std::fabs(lx);
                p.pos.x += static_cast<int64_t>(std::llround(vc * side * shift));
                p.pos.z += static_cast<int64_t>(std::llround(-vs * side * shift));
                if (p.grid_node != GRID_INVALID_NODE) {
                    grid_.move(p.grid_node, p.pos);
                }
            }
        }
    }
}

void PopulationManager::wake_actor(uint32_t actor_idx, uint64_t tick_num) {
    WorldActor& a = actors_[actor_idx];
    if (!a.alive) return;
    if (a.in_sleep_list) {
        // For pooled moving-route vehicles waking into an active street, verify the wake/catch-up
        // pose will NOT materialize inside an already-active vehicle! (Prevents sleeping-car pop-in
        // overlaps without ever suppressing explicitly-placed fixed/resident/stationary vehicles.)
        const bool has_moving_route = (a.route_id != POP_INVALID_ROUTE && a.route_id < routes_.size() &&
                                       !a.route_suspended && (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u &&
                                       routes_[a.route_id].has_motion);
        if (a.kind == ActorKind::Vehicle && has_moving_route && grid_anchored_) {
            WorldPos wake_pos = a.pos;
            float wake_yaw = a.yaw_rad;
            double wake_phase = a.route_phase;
            const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
            if (dt > 1ull) {
                const RouteSample rs = routes_[a.route_id].evaluate(a.route_phase + static_cast<double>(dt));
                wake_pos = apply_lateral_offset(rs.pos, rs.yaw_rad, a.lateral_offset_u);
                wake_yaw = rs.yaw_rad;
                wake_phase = a.route_phase + static_cast<double>(dt);
            }
            const double hx_a = static_cast<double>(a.half_x > 64 ? a.half_x : 410) + 16.0;
            const double hz_a = static_cast<double>(a.half_z > 64 ? a.half_z : 910) + 16.0;
            const int32_t q_r = static_cast<int32_t>(std::max(hx_a, hz_a)) * 2 + 512;
            GridHit hits[16]{};
            auto wake_blocked = [&](WorldPos p, float y) -> bool {
                const uint32_t nh = grid_.query_radius(GridCategory::Vehicles, p, q_r, 512, hits, 16);
                for (uint32_t i = 0; i < nh; ++i) {
                    const uint32_t bidx = hits[i].user_index;
                    if (bidx >= actors_.size() || bidx == actor_idx) continue;
                    const WorldActor& ba = actors_[bidx];
                    if (!ba.alive || ba.kind != ActorKind::Vehicle || ba.layer != a.layer) continue;
                    const double hx_b = static_cast<double>(ba.half_x > 64 ? ba.half_x : 410) + 16.0;
                    const double hz_b = static_cast<double>(ba.half_z > 64 ? ba.half_z : 910) + 16.0;
                    if (obb_overlap_2d(p, y, hx_a, hz_a, ba.pos, ba.yaw_rad, hx_b, hz_b)) {
                        return true;
                    }
                }
                return false;
            };
            if (dt > 1ull && wake_blocked(wake_pos, wake_yaw)) {
                // Fall back to pre-catchup pose only if it is clear; otherwise keep sleeping
                // WITHOUT freezing last_sim_tick so analytical catch-up advances out of the busy spot!
                if (!wake_blocked(a.pos, a.yaw_rad)) {
                    wake_pos = a.pos;
                    wake_yaw = a.yaw_rad;
                    wake_phase = a.route_phase;
                }
            }
            if (!a.fixed_native && wake_blocked(wake_pos, wake_yaw) &&
                a.pin_flags == PIN_NONE && !a.promote_requested) {
                // Keep pooled moving vehicle sleeping (preserving last_sim_tick) until clear!
                return;
            }
            sleep_list_unlink(actor_idx);
            if (wake_phase != a.route_phase) {
                a.route_phase = wake_phase;
                const RouteSample rs = routes_[a.route_id].evaluate(a.route_phase);
                a.pos = wake_pos;
                a.yaw_rad = rs.yaw_rad;
                a.vx = rs.vx;
                a.vz = rs.vz;
                a.clip_id = rs.clip_id;
                a.phase = rs.anim_phase;
                a.cell = cell_of(a.pos, a.layer);
                a.last_sim_tick = tick_num;
            }
            // Note: when dt == 1 on a moving vehicle, keep a.last_sim_tick unchanged so Pass 6C
            // steps it once ALL waking vehicles are already indexed in SpatialGrid!
        } else {
            sleep_list_unlink(actor_idx);
            if (a.route_id != POP_INVALID_ROUTE && a.route_id < routes_.size() &&
                !a.route_suspended && (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u) {
                const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
                a.route_phase += static_cast<double>(dt);
                const RouteSample rs = routes_[a.route_id].evaluate(a.route_phase);
                a.pos = rs.pos;
                a.yaw_rad = rs.yaw_rad;
                a.vx = rs.vx;
                a.vz = rs.vz;
                a.clip_id = rs.clip_id;
                a.phase = rs.anim_phase;
                a.cell = cell_of(a.pos, a.layer);
            }
            a.last_sim_tick = tick_num;
        }
    }
    if (a.tier == SimTier::Tier3) {
        a.tier = cfg_.tier2_allowed() ? SimTier::Tier2 : SimTier::Tier1;
    }
    active_list_add(actor_idx);
    link_actor_grid(a, actor_idx);
}

void PopulationManager::activate_slotted_actor(uint32_t actor_idx) {
    if (actor_idx >= actors_.size()) return;
    WorldActor& a = actors_[actor_idx];
    if (!a.alive) return;
    if (a.in_sleep_list) {
        sleep_list_unlink(actor_idx);
    }
    if (a.tier == SimTier::Tier2 || a.tier == SimTier::Tier3) {
        a.tier = SimTier::Tier1;
    }
    a.last_sim_tick = current_tick_;
    active_list_add(actor_idx);
    link_actor_grid(a, actor_idx);
}

void PopulationManager::sleep_actor(uint32_t actor_idx) {
    WorldActor& a = actors_[actor_idx];
    if (!a.alive) return;
    if (a.slot_handle.valid()) {
        release_slot(a.slot_handle);
        a.slot_handle = SlotHandle{};
    }
    // Exclude sleeping actors from live collision and clearance queries!
    if ((a.pin_flags & PIN_VEHICLE_HAZARD) == 0u) {
        unlink_actor_grid(a);
    }
    active_list_remove(actor_idx);
    a.tier = SimTier::Tier3;
    a.cell = cell_of(a.pos, a.layer);
    sleep_list_link(actor_idx);
}

SimTier PopulationManager::admit_hostile_tier(bool want_t0, bool want_t1,
                                              uint32_t t0_hos, uint32_t t1_hos) const {
    const uint32_t max_total = (cfg_.max_active_hostiles <= POP_MAX_HOSTILE_ACTIVE)
                             ? cfg_.max_active_hostiles : POP_MAX_HOSTILE_ACTIVE;
    if (t0_hos + t1_hos >= max_total) return SimTier::Tier3;
    if (want_t0 && t0_hos < cfg_.max_tier0_hostiles) return SimTier::Tier0;
    if ((want_t1 || want_t0) && t1_hos < cfg_.max_tier1_hostiles) return SimTier::Tier1;
    return SimTier::Tier3;
}

uint32_t PopulationManager::admission_cap_for(ActorKind k) const {
    switch (k) {
        case ActorKind::Pedestrian: {
            const uint32_t native_cfg = cfg_.tier2_allowed()
                ? (cfg_.max_tier0_peds + cfg_.max_tier1_peds)
                : cfg_.classic_max_peds;
            const uint32_t native_eff = (pool_cap_[static_cast<size_t>(SlotPoolKind::Pedestrian)] > 0)
                ? std::min(native_cfg, pool_cap_[static_cast<size_t>(SlotPoolKind::Pedestrian)])
                : native_cfg;
            return cfg_.tier2_allowed() ? (native_eff + cfg_.max_tier2_peds) : native_eff;
        }
        case ActorKind::Vehicle: {
            const uint32_t native_cfg = cfg_.tier2_allowed()
                ? (cfg_.max_tier0_vehicles + cfg_.max_tier1_vehicles)
                : cfg_.classic_max_vehicles;
            const uint32_t native_eff = (pool_cap_[static_cast<size_t>(SlotPoolKind::Vehicle)] > 0)
                ? std::min(native_cfg, pool_cap_[static_cast<size_t>(SlotPoolKind::Vehicle)])
                : native_cfg;
            return cfg_.tier2_allowed() ? (native_eff + cfg_.max_tier2_vehicles) : native_eff;
        }
        case ActorKind::HostileCreature:
            return cfg_.max_active_hostiles;
        case ActorKind::StoryNpc:
        default:
            return 64u;
    }
}

double PopulationManager::vehicle_stopping_distance_u(float speed_u) {
    if (speed_u <= 1.0f) return 0.0;
    const double s = static_cast<double>(speed_u);
    return (s * s) / 12.0 + 512.0;
}

void PopulationManager::set_external_vehicle_binding_locked(bool locked) {
    external_vehicle_binding_locked_ = locked;
    if (locked) {
        cfg_.external_vehicles_only = true;
    } else {
        ext_attach_validator_ = nullptr;
        ext_role_validator_   = nullptr;
        ext_validator_ctx_    = nullptr;
    }
}

void PopulationManager::set_external_vehicle_validators(ExternalVehicleAttachValidatorFn attach_fn,
                                                        ExternalVehicleRoleValidatorFn role_fn,
                                                        void* ctx) {
    ext_attach_validator_ = attach_fn;
    ext_role_validator_   = role_fn;
    ext_validator_ctx_    = ctx;
}

bool PopulationManager::register_bound_external_vehicle(const ActorSpawnDesc& desc) {
    // Public compatibility entry point: requires an active coordinator lock AND live registry
    // attach validator (rejects uncoordinated bypass calls AND mismatched item/object/role
    // descriptors cleanly before mutating population state).
    if (!external_vehicle_binding_locked_ || ext_attach_validator_ == nullptr) {
        return false;
    }
    if (desc.kind != ActorKind::Vehicle || desc.external_id == 0u ||
        !desc.fixed_native || desc.fixed_item_index <= POP_LARA_ITEM) {
        return false;
    }
    if (!ext_attach_validator_(desc.external_id, desc.external_gen,
                               desc.fixed_item_index, desc.object_id,
                               desc.vehicle_role, ext_validator_ctx_)) {
        return false;
    }
    in_bound_external_register_ = true;
    const bool ok = register_actor(desc);
    in_bound_external_register_ = false;
    return ok;
}

bool PopulationManager::restore_external_vehicle_state(EntityId entity_id,
                                                       uint32_t expected_external_id,
                                                       uint32_t expected_external_gen,
                                                       const ExternalVehicleRestoreState& st) {
    if (expected_external_id == 0u) return false;
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    if (a.kind != ActorKind::Vehicle ||
        a.external_id != expected_external_id ||
        a.external_gen != expected_external_gen) {
        return false;
    }
    if (st.role == VehicleRoleKind::None) return false;
    if (st.role == VehicleRoleKind::FixedResident && !a.fixed_native) return false;
    if (st.route_id != POP_INVALID_ROUTE && st.route_id >= routes_.size()) return false;

    uint32_t mandatory_pins = PIN_NONE;
    if (ext_role_validator_ != nullptr) {
        if (!ext_role_validator_(a.external_id, a.external_gen, a.fixed_item_index,
                                 st.role, mandatory_pins, ext_validator_ctx_)) {
            return false;
        }
    }

    // Unlink cleanly from sleep/route/ambient rings BEFORE mutating cell, route_id, ambient, or pins!
    if (a.in_sleep_list) {
        sleep_list_unlink(idx);
    }

    const bool was_ambient = a.ambient;
    const bool new_ambient = (st.role == VehicleRoleKind::Traffic && !a.fixed_native);
    const bool new_evictable = (st.role == VehicleRoleKind::Traffic);
    if (was_ambient != new_ambient) {
        const size_t ki = static_cast<size_t>(a.kind);
        if (was_ambient) {
            if (alive_ambient_kind_count_[ki] > 0) --alive_ambient_kind_count_[ki];
        } else {
            ++alive_ambient_kind_count_[ki];
        }
    }

    uint32_t eff_pins = st.pin_flags | mandatory_pins;
    if (st.role == VehicleRoleKind::OwnedOrOneOff) eff_pins |= PIN_OWNED_VEHICLE;
    if (st.role == VehicleRoleKind::PlayerDriven)  eff_pins |= PIN_PLAYER_VEHICLE;

    a.vehicle_role           = st.role;
    a.ambient                = new_ambient;
    a.carrier_evictable      = new_evictable;
    a.layer                  = st.layer;
    a.half_x                 = st.half_x > 0 ? st.half_x : 0;
    a.half_y                 = st.half_y > 0 ? st.half_y : 0;
    a.half_z                 = st.half_z > 0 ? st.half_z : 0;
    a.route_id               = st.route_id;
    a.route_phase            = st.route_phase;
    a.pos                    = st.pos;
    a.yaw_rad                = st.yaw_rad;
    a.vx                     = st.vx;
    a.vy                     = st.vy;
    a.vz                     = st.vz;
    a.cur_speed_u            = st.cur_speed_u;
    a.lateral_offset_u       = st.lateral_offset_u;
    a.speed_init             = st.speed_init;
    a.pin_flags              = eff_pins;
    a.manual_route_suspended = st.manual_route_suspended;
    a.route_suspended        = a.manual_route_suspended || ((a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u);
    a.wait_ticks             = st.wait_ticks;
    a.yield_reverse_ticks    = st.yield_reverse_ticks;
    a.deadlock_go_ticks      = st.deadlock_go_ticks;
    a.wait_blocked_static    = st.wait_blocked_static;
    a.wait_blocked_same_dir  = st.wait_blocked_same_dir;
    a.blocked_by_actor       = POP_INVALID_INDEX;
    a.yield_for_entity       = st.yield_for_entity;
    a.progress_anchor_phase  = st.progress_anchor_phase;
    a.no_progress_ticks      = st.no_progress_ticks;
    a.cell                   = cell_of(st.pos, st.layer);
    a.last_sim_tick          = current_tick_;

    if (st.activate_now) {
        SimTier eff_tier = st.target_tier;
        if (eff_tier == SimTier::Tier3) eff_tier = SimTier::Tier1;
        if (eff_tier == SimTier::Tier2 && !cfg_.tier2_allowed()) eff_tier = SimTier::Tier1;
        a.tier = eff_tier;
        active_list_add(idx);
        link_actor_grid(a, idx);
    } else {
        // Bidirectional active -> sleep (Tier3) restoration!
        if (a.slot_handle.valid()) {
            release_slot(a.slot_handle);
            a.slot_handle = SlotHandle{};
        }
        active_list_remove(idx);
        a.tier = SimTier::Tier3;
        sleep_list_link(idx);
        if ((a.pin_flags & PIN_VEHICLE_HAZARD) != 0u) {
            link_actor_grid(a, idx);
        } else {
            unlink_actor_grid(a);
        }
    }
    return true;
}

void PopulationManager::publish_snapshot_now() {
    rebuild_snapshot(current_tick_);
}

uint32_t PopulationManager::add_route(const ActorRoute& route) {
    ActorRoute compiled = route;
    compiled.compile();
    if (compiled.has_motion && compiled.speed_u_per_tick > max_vehicle_speed_u_) {
        max_vehicle_speed_u_ = std::min(512.0f, compiled.speed_u_per_tick);
    }
    const uint32_t id = static_cast<uint32_t>(routes_.size());
    routes_.push_back(std::move(compiled));
    route_rt_.push_back(RouteRuntime{});
    index_route_supercells(id);
    return id;
}

const ActorRoute* PopulationManager::get_route(uint32_t route_id) const {
    return (route_id < routes_.size()) ? &routes_[route_id] : nullptr;
}

bool PopulationManager::register_actor(const ActorSpawnDesc& desc) {
    if (desc.entity_id == INVALID_ID) return false;
    if (entity_map_find(desc.entity_id) != POP_INVALID_INDEX) return false;
    if (desc.object_id < 0 || desc.object_id > POP_MAX_OBJECT_ID) return false;
    if (desc.route_id != POP_INVALID_ROUTE && desc.route_id >= routes_.size()) return false;
    if (desc.kind != ActorKind::Vehicle && desc.vehicle_role != VehicleRoleKind::None) return false;
    if (cfg_.external_vehicles_only && desc.kind == ActorKind::Vehicle &&
        (desc.external_id == 0u || !desc.fixed_native)) {
        // In wired external-only mode every vehicle MUST come from a live VehicleRegistry reservation!
        return false;
    }
    if (external_vehicle_binding_locked_ && desc.kind == ActorKind::Vehicle && !in_bound_external_register_) {
        // While a ScopedVehicleRegistryBinding owns vehicle lifecycle, reject unchecked raw vehicle
        // registrations so object_id, role, and pins are always derived/validated against the registry!
        return false;
    }
    if (!desc.fixed_native) {
        if (desc.kind == ActorKind::Vehicle && desc.pool_kind != SlotPoolKind::Vehicle) return false;
        if (desc.kind != ActorKind::Vehicle && desc.pool_kind == SlotPoolKind::Vehicle) return false;
        // DriverHandover slots (241..248) are strictly restricted to authorized CAB2 driver handovers
        // (Pedestrian / StoryNpc with PIN_DRIVER_HANDOVER and object_id in {7, 148}) - NEVER hostiles!
        if (desc.pool_kind == SlotPoolKind::DriverHandover) {
            if (desc.kind == ActorKind::HostileCreature) return false;
            if ((desc.pin_flags & PIN_DRIVER_HANDOVER) == 0u) return false;
            if (!is_valid_driver_object_id(desc.object_id)) return false;
        }
    }

    // Bi-directional external handle uniqueness: at most ONE live actor and ONE native item per {ext_id, ext_gen}!
    int16_t reserved_item_for_handle = -1;
    if (desc.external_id != 0u) {
        if (find_entity_by_external_handle(desc.external_id, desc.external_gen) != INVALID_ID) {
            return false;
        }
        for (int16_t i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
            const ItemOwnerRecord& r = item_owners_[i];
            if (r.kind == ItemOwnerKind::ExternalVehicle &&
                r.external_id == desc.external_id && r.external_gen == desc.external_gen) {
                reserved_item_for_handle = i;
                break;
            }
        }
        if (!desc.fixed_native && reserved_item_for_handle >= 0) {
            // An external handle that already owns a reserved native item may NEVER also register a pooled actor!
            return false;
        }
    }

    // Normalize vehicle role invariants atomically.
    VehicleRoleKind eff_role = desc.vehicle_role;
    uint32_t eff_pins = desc.pin_flags;
    bool eff_ambient = desc.ambient;
    bool eff_evictable = desc.carrier_evictable;
    if (desc.kind == ActorKind::Vehicle) {
        if (eff_role == VehicleRoleKind::None) {
            if (desc.fixed_native) eff_role = VehicleRoleKind::FixedResident;
            else if ((eff_pins & PIN_OWNED_VEHICLE) != 0u) eff_role = VehicleRoleKind::OwnedOrOneOff;
            else if ((eff_pins & PIN_PLAYER_VEHICLE) != 0u) eff_role = VehicleRoleKind::PlayerDriven;
            else if (eff_ambient || eff_evictable) eff_role = VehicleRoleKind::Traffic;
            else eff_role = VehicleRoleKind::ParkedCommon;
        }
        if (eff_role == VehicleRoleKind::FixedResident && !desc.fixed_native) return false;
        // Validate bound external vehicles directly against the live VehicleRegistry BEFORE mutating!
        if (ext_attach_validator_ != nullptr && desc.external_id != 0u) {
            if (!ext_attach_validator_(desc.external_id, desc.external_gen,
                                       desc.fixed_item_index, desc.object_id,
                                       eff_role, ext_validator_ctx_)) {
                return false;
            }
        }
        switch (eff_role) {
            case VehicleRoleKind::OwnedOrOneOff:
                eff_pins |= PIN_OWNED_VEHICLE;
                eff_ambient = false;
                eff_evictable = false;
                break;
            case VehicleRoleKind::PlayerDriven:
                eff_pins |= PIN_PLAYER_VEHICLE;
                eff_ambient = false;
                eff_evictable = false;
                break;
            case VehicleRoleKind::ParkedCommon:
                eff_ambient = false;
                eff_evictable = false;
                break;
            case VehicleRoleKind::FixedResident:
                eff_ambient = false;
                eff_evictable = false;
                break;
            case VehicleRoleKind::Traffic:
                eff_evictable = true;
                break;
            default:
                return false;
        }
    }

    bool bind_existing_external_item = false;
    if (desc.fixed_native) {
        // Always enforce role-protected native item ranges (Lara, cinema, driver 241..248, fixed cars)
        // regardless of whether the manifest is partial or empty!
        if (!validate_native_item_for_kind(desc.kind, desc.fixed_item_index, true)) {
            return false;
        }
        const ItemOwnerRecord& rec = item_owners_[desc.fixed_item_index];
        if (desc.external_id != 0u) {
            // An external vehicle attaching to a native item MUST match a live ExternalVehicle reservation!
            // Never fall back to claiming a Free item (prevents stale descriptor replay after registry reset).
            if (desc.kind == ActorKind::Vehicle &&
                rec.kind == ItemOwnerKind::ExternalVehicle &&
                reserved_item_for_handle == desc.fixed_item_index &&
                rec.external_id == desc.external_id &&
                rec.external_gen == desc.external_gen &&
                rec.owner_id == INVALID_ID) {
                bind_existing_external_item = true;
            } else {
                return false;
            }
        } else if (rec.kind == ItemOwnerKind::Free) {
            bind_existing_external_item = false;
        } else {
            return false;
        }
    }

    // Validate any pre-existing external direct lease for desc.entity_id BEFORE mutating state!
    int adopt_slot_idx = -1;
    int16_t eff_object_id = desc.object_id;
    const int pre_slot = find_slot_by_owner(desc.entity_id);
    if (pre_slot >= 0) {
        if (desc.fixed_native) return false;
        const PooledSlot& ps = slots_[static_cast<size_t>(pre_slot)];
        if (ps.pending_release || ps.external_reserved) return false;
        if (ps.kind != desc.pool_kind) return false;
        if (ps.kind == SlotPoolKind::DriverHandover &&
            (desc.kind == ActorKind::HostileCreature || (desc.pin_flags & PIN_DRIVER_HANDOVER) == 0u)) {
            return false;
        }
        if ((desc.kind == ActorKind::Vehicle) != (ps.kind == SlotPoolKind::Vehicle)) return false;
        if (!validate_native_item_for_kind(desc.kind, ps.native_item, false)) return false;
        if (ps.leased_object_id >= 0) {
            if (eff_object_id > 0 && eff_object_id != ps.leased_object_id) {
                // Reject mismatched preleased object_id so bridge and snapshot never disagree!
                return false;
            }
            if (eff_object_id == 0) eff_object_id = ps.leased_object_id;
        }
        adopt_slot_idx = pre_slot;
    }

    uint32_t idx = POP_INVALID_INDEX;
    if (!actor_free_.empty()) {
        idx = actor_free_.back();
        actor_free_.pop_back();
    } else {
        idx = static_cast<uint32_t>(actors_.size());
        actors_.emplace_back();
    }

    WorldActor& a = actors_[idx];
    a = WorldActor{};
    a.entity_id         = desc.entity_id;
    a.external_id       = desc.external_id;
    a.external_gen      = desc.external_gen;
    a.kind              = desc.kind;
    a.vehicle_role      = eff_role;
    a.pool_kind         = desc.pool_kind;
    a.tier              = SimTier::Tier3;
    a.pos               = desc.pos;
    a.layer             = desc.layer;
    a.yaw_rad           = desc.yaw_rad;
    a.half_x            = desc.half_x > 0 ? desc.half_x : 0;
    a.half_y            = desc.half_y > 0 ? desc.half_y : 0;
    a.half_z            = desc.half_z > 0 ? desc.half_z : 0;
    a.object_id         = eff_object_id;
    a.archetype_id      = desc.archetype_id;
    a.clip_id           = desc.clip_id;
    a.phase             = desc.phase;
    std::memcpy(a.livery_rgb, desc.livery_rgb, 3);
    std::memcpy(a.accent_rgb, desc.accent_rgb, 3);
    a.wheel_count       = desc.wheel_count;
    a.wheel_contacts    = desc.wheel_contacts;
    a.lamp_mask         = desc.lamp_mask;
    a.lamp_flicker      = desc.lamp_flicker;
    a.lamp_flags        = desc.lamp_flags;
    a.pin_flags         = eff_pins;
    a.route_id          = desc.route_id;
    a.route_phase       = desc.route_phase;
    a.last_sim_tick     = current_tick_;
    a.spawn_tick        = current_tick_;
    a.fixed_native      = desc.fixed_native;
    a.fixed_item_index  = desc.fixed_item_index;
    a.ambient           = eff_ambient;
    a.carrier_evictable = eff_evictable;
    a.route_suspended   = (eff_pins & PIN_SUSPENDS_ROUTE_MASK) != 0u;
    a.alive             = true;

    if (a.route_id != POP_INVALID_ROUTE && !a.route_suspended) {
        const RouteSample rs = routes_[a.route_id].evaluate(a.route_phase);
        a.pos = rs.pos;
        a.yaw_rad = rs.yaw_rad;
        a.vx = rs.vx;
        a.vz = rs.vz;
        a.clip_id = rs.clip_id;
        a.phase = rs.anim_phase;
    }

    if (a.fixed_native) {
        if (bind_existing_external_item) {
            item_owners_[a.fixed_item_index].owner_id = a.entity_id;
        } else {
            item_owners_[a.fixed_item_index].kind = ItemOwnerKind::FixedResident;
            item_owners_[a.fixed_item_index].owner_id = a.entity_id;
            item_owners_[a.fixed_item_index].pool_slot = INVALID_SLOT;
            item_owners_[a.fixed_item_index].external_id = a.external_id;
            item_owners_[a.fixed_item_index].external_gen = a.external_gen;
        }
    }

    a.cell = cell_of(a.pos, a.layer);
    entity_map_insert(a.entity_id, idx);
    ++alive_actors_;
    if (a.ambient) {
        ++alive_ambient_kind_count_[static_cast<size_t>(a.kind)];
    }
    if (a.kind == ActorKind::HostileCreature && (a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u) {
        engaged_hostiles_add(idx);
    }
    if (a.external_id != 0u || a.fixed_native) {
        external_actors_add(idx);
    }
    if (a.kind == ActorKind::Vehicle) {
        live_vehicles_add(idx);
    }

    if (adopt_slot_idx >= 0) {
        PooledSlot& ps = slots_[static_cast<size_t>(adopt_slot_idx)];
        ps.owner_actor = idx;
        ps.external_pin = false;
        a.slot_handle = SlotHandle{static_cast<uint16_t>(adopt_slot_idx), ps.generation, ps.epoch};
        if (a.kind != ActorKind::HostileCreature) {
            if (!ps.bridge_active) {
                ps.bridge_active = true;
                if (bridge_) {
                    bridge_->on_acquire(ps.native_item, a.entity_id, a.object_id,
                                        a.pos, a.yaw_rad, a.clip_id, a.phase);
                }
            }
            activate_slotted_actor(idx);
        } else {
            // Hostiles NEVER bypass the hostile admission gate or activate inert preleases above cap!
            const uint32_t cap_total = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
            if (count_live_hostile_slots(a.entity_id) < cap_total) {
                if (!ps.bridge_active) {
                    ps.bridge_active = true;
                    if (bridge_) {
                        bridge_->on_acquire(ps.native_item, a.entity_id, a.object_id,
                                            a.pos, a.yaw_rad, a.clip_id, a.phase);
                    }
                }
                activate_slotted_actor(idx);
            } else {
                a.slot_handle = SlotHandle{};
                release_slot_internal(static_cast<uint16_t>(adopt_slot_idx));
                sleep_list_link(idx);
            }
        }
        return true;
    }

    // Immediate activation for high-priority non-hostile pinned/hazard actors (e.g. out-of-window fire);
    // hostiles (including PIN_HOSTILE_ENGAGED) ALWAYS enter via the single hostile admission gate!
    constexpr uint32_t kImmediateActivatePins =
        PIN_VEHICLE_HAZARD | PIN_PLAYER_VEHICLE | PIN_DIALOGUE | PIN_COMBAT_SPAR;
    if (a.kind != ActorKind::HostileCreature && (a.pin_flags & kImmediateActivatePins) != 0u) {
        a.tier = SimTier::Tier0;
        active_list_add(idx);
        link_actor_grid(a, idx);
    } else {
        sleep_list_link(idx);
    }
    return true;
}

bool PopulationManager::unregister_actor(EntityId entity_id) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX) return false;
    WorldActor& a = actors_[idx];
    if (!a.alive) return false;

    if (a.source_site_idx < spawn_sites_.size() &&
        spawn_sites_[a.source_site_idx].live_actor_id == entity_id) {
        spawn_sites_[a.source_site_idx].live_actor_id = INVALID_ID;
    }

    if (a.slot_handle.valid()) {
        release_slot(a.slot_handle);
        a.slot_handle = SlotHandle{};
    } else {
        const int existing = find_slot_by_owner(entity_id);
        if (existing >= 0) {
            release_slot_internal(static_cast<uint16_t>(existing));
        }
    }

    if (a.fixed_native && a.fixed_item_index > POP_LARA_ITEM &&
        a.fixed_item_index < POP_MAX_RESIDENT_ITEMS) {
        ItemOwnerRecord& rec = item_owners_[a.fixed_item_index];
        if (rec.kind == ItemOwnerKind::FixedResident && rec.owner_id == entity_id) {
            rec = ItemOwnerRecord{};
        } else if (rec.kind == ItemOwnerKind::ExternalVehicle && rec.owner_id == entity_id) {
            // Preserve the external VehicleRegistry reservation until VehicleRegistry calls release().
            rec.owner_id = INVALID_ID;
        }
    }

    engaged_hostiles_remove(idx);
    external_actors_remove(idx);
    staged_site_actors_remove(idx);
    live_vehicles_remove(idx);
    unlink_actor_grid(a);
    sleep_list_unlink(idx);
    route_sleep_unlink(idx);
    amb_sleep_unlink(idx);
    active_list_remove(idx);
    entity_map_erase(entity_id);

    if (a.ambient) {
        const size_t ki = static_cast<size_t>(a.kind);
        if (alive_ambient_kind_count_[ki] > 0) --alive_ambient_kind_count_[ki];
    }
    a.alive = false;
    a.entity_id = INVALID_ID;
    a.source_site_idx = POP_INVALID_INDEX;
    actor_free_.push_back(idx);
    if (alive_actors_ > 0) --alive_actors_;
    return true;
}

WorldActor* PopulationManager::find_actor(EntityId entity_id) {
    const uint32_t idx = entity_map_find(entity_id);
    return (idx != POP_INVALID_INDEX && actors_[idx].alive) ? &actors_[idx] : nullptr;
}

const WorldActor* PopulationManager::find_actor(EntityId entity_id) const {
    const uint32_t idx = entity_map_find(entity_id);
    return (idx != POP_INVALID_INDEX && actors_[idx].alive) ? &actors_[idx] : nullptr;
}

bool PopulationManager::set_pin_flags(EntityId entity_id, uint32_t pin_flags) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    // OwnedOrOneOff and PlayerDriven vehicles retain their role pin until role explicitly transitions.
    if (a.kind == ActorKind::Vehicle) {
        if (a.vehicle_role == VehicleRoleKind::OwnedOrOneOff) {
            pin_flags |= PIN_OWNED_VEHICLE;
        } else if (a.vehicle_role == VehicleRoleKind::PlayerDriven) {
            pin_flags |= PIN_PLAYER_VEHICLE;
        }
        if (ext_role_validator_ != nullptr && a.external_id != 0u) {
            uint32_t mandatory_pins = PIN_NONE;
            if (ext_role_validator_(a.external_id, a.external_gen, a.fixed_item_index,
                                    a.vehicle_role, mandatory_pins, ext_validator_ctx_)) {
                pin_flags |= mandatory_pins;
            }
        }
    }
    const bool was_susp = a.route_suspended;
    const bool new_susp = a.manual_route_suspended || ((pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u);
    if (new_susp && !was_susp) {
        // Capture current analytical route pose BEFORE suspending route authority!
        capture_route_pose_now(a, idx);
    }
    a.pin_flags = pin_flags;
    a.route_suspended = new_susp;

    if (new_susp) {
        route_sleep_unlink(idx);
    } else if (was_susp) {
        a.last_sim_tick = current_tick_;
        if (a.in_sleep_list) route_sleep_link(idx);
    }

    if (a.kind == ActorKind::HostileCreature) {
        if ((pin_flags & PIN_HOSTILE_ENGAGED) != 0u) engaged_hostiles_add(idx);
        else engaged_hostiles_remove(idx);
    }

    constexpr uint32_t kImmediateActivatePins =
        PIN_VEHICLE_HAZARD | PIN_PLAYER_VEHICLE | PIN_DIALOGUE | PIN_COMBAT_SPAR;
    if (a.kind != ActorKind::HostileCreature && (pin_flags & kImmediateActivatePins) != 0u) {
        if (a.in_sleep_list) {
            wake_actor(idx, current_tick_);
        }
        link_actor_grid(a, idx);
    } else if (a.grid_node != GRID_INVALID_NODE) {
        grid_.set_always_queryable(a.grid_node, (pin_flags & PIN_VEHICLE_HAZARD) != 0u);
    }
    return true;
}

bool PopulationManager::add_pin_flags(EntityId entity_id, uint32_t bits) {
    const WorldActor* a = find_actor(entity_id);
    return a ? set_pin_flags(entity_id, a->pin_flags | bits) : false;
}

bool PopulationManager::clear_pin_flags(EntityId entity_id, uint32_t bits) {
    const WorldActor* a = find_actor(entity_id);
    return a ? set_pin_flags(entity_id, a->pin_flags & ~bits) : false;
}

bool PopulationManager::set_route_suspended(EntityId entity_id, bool suspended) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    const bool was_susp = a.route_suspended;
    a.manual_route_suspended = suspended;
    const bool eff_susp = a.manual_route_suspended || ((a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) != 0u);
    if (eff_susp && !was_susp) {
        capture_route_pose_now(a, idx);
    }
    a.route_suspended = eff_susp;
    a.last_sim_tick = current_tick_;
    if (eff_susp) {
        route_sleep_unlink(idx);
    } else if (a.in_sleep_list) {
        route_sleep_link(idx);
    }
    return true;
}

bool PopulationManager::clear_actor_route(EntityId entity_id) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    capture_route_pose_now(a, idx);
    route_sleep_unlink(idx);
    a.route_id = POP_INVALID_ROUTE;
    a.route_phase = 0.0;
    a.manual_route_suspended = false;
    a.route_suspended = false;
    return true;
}

bool PopulationManager::set_vehicle_role(EntityId entity_id, VehicleRoleKind new_role,
                                         uint32_t expected_external_id, uint32_t expected_external_gen,
                                         const WorldPos* optional_new_pos, int16_t optional_layer,
                                         float optional_yaw_rad) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    if (a.kind != ActorKind::Vehicle || new_role == VehicleRoleKind::None) return false;
    if (expected_external_id != 0u &&
        (a.external_id != expected_external_id || a.external_gen != expected_external_gen)) {
        return false;
    }
    if (new_role == VehicleRoleKind::FixedResident && !a.fixed_native) return false;

    // Validate role transitions for bound external vehicles directly against live VehicleRegistry
    // (CarrierRole + Rarity::OneOff) BEFORE capturing route pose or mutating any actor state!
    uint32_t mandatory_pins = PIN_NONE;
    if (ext_role_validator_ != nullptr && a.external_id != 0u) {
        if (!ext_role_validator_(a.external_id, a.external_gen, a.fixed_item_index,
                                 new_role, mandatory_pins, ext_validator_ctx_)) {
            return false;
        }
    }

    // Capture current analytical route pose atomically BEFORE modifying role/pins/route!
    if (optional_new_pos == nullptr) {
        capture_route_pose_now(a, idx);
    }

    const bool was_ambient = a.ambient;
    uint32_t new_pins = a.pin_flags;
    bool new_ambient = a.ambient;
    bool new_evictable = false;
    bool cancel_route = false;

    switch (new_role) {
        case VehicleRoleKind::Traffic:
            new_pins &= ~(PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE);
            new_ambient = !a.fixed_native;
            new_evictable = !a.fixed_native;
            break;
        case VehicleRoleKind::ParkedCommon:
            new_pins &= ~(PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE);
            new_ambient = false;
            new_evictable = false;
            cancel_route = true;
            break;
        case VehicleRoleKind::PlayerDriven:
            new_pins |= PIN_PLAYER_VEHICLE;
            new_ambient = false;
            new_evictable = false;
            break;
        case VehicleRoleKind::OwnedOrOneOff:
            new_pins |= PIN_OWNED_VEHICLE;
            new_pins &= ~PIN_PLAYER_VEHICLE;
            new_ambient = false;
            new_evictable = false;
            cancel_route = true;
            break;
        case VehicleRoleKind::FixedResident:
            new_pins &= ~PIN_PLAYER_VEHICLE;
            new_ambient = false;
            new_evictable = false;
            cancel_route = true;
            break;
        default:
            return false;
    }
    new_pins |= mandatory_pins;

    // Commit role and ambient flags BEFORE linking into the ambient sleeper ring!
    a.vehicle_role = new_role;
    a.ambient = new_ambient;
    a.carrier_evictable = new_evictable;

    if (was_ambient != new_ambient) {
        const size_t ki = static_cast<size_t>(a.kind);
        if (was_ambient) {
            amb_sleep_unlink(idx);
            if (alive_ambient_kind_count_[ki] > 0) --alive_ambient_kind_count_[ki];
        } else {
            ++alive_ambient_kind_count_[ki];
            if (a.in_sleep_list) amb_sleep_link(idx);
        }
    }

    if (cancel_route) {
        if (a.route_id != POP_INVALID_ROUTE) {
            route_sleep_unlink(idx);
            a.route_id = POP_INVALID_ROUTE;
            a.route_phase = 0.0;
            a.route_suspended = false;
        }
        a.vx = 0.0f;
        a.vy = 0.0f;
        a.vz = 0.0f;
    }

    set_pin_flags(entity_id, new_pins);

    if (optional_new_pos != nullptr) {
        const int16_t tgt_layer = (optional_layer == INT16_MIN) ? a.layer : optional_layer;
        set_actor_pose_layer(entity_id, *optional_new_pos, tgt_layer, optional_yaw_rad, 0.0f, 0.0f, 0.0f);
    }
    return true;
}

bool PopulationManager::set_actor_pose_checked(EntityId entity_id, uint32_t expected_external_id,
                                               uint32_t expected_external_gen,
                                               WorldPos pos, int16_t layer, float yaw_rad,
                                               float vx, float vy, float vz) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    const WorldActor& a = actors_[idx];
    if (expected_external_id != 0u &&
        (a.external_id != expected_external_id || a.external_gen != expected_external_gen)) {
        return false;
    }
    return set_actor_pose_layer(entity_id, pos, layer, yaw_rad, vx, vy, vz);
}

bool PopulationManager::request_promote(EntityId entity_id) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    actors_[idx].promote_requested = true;
    if (actors_[idx].in_sleep_list) {
        wake_actor(idx, current_tick_);
    }
    return true;
}

bool PopulationManager::set_actor_pose(EntityId entity_id, WorldPos pos, float yaw_rad,
                                       float vx, float vy, float vz) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX) return false;
    WorldActor& a = actors_[idx];
    if (!a.alive) return false;
    const bool yaw_changed = (yaw_rad != a.yaw_rad);
    a.pos = pos;
    a.yaw_rad = yaw_rad;
    a.vx = vx;
    a.vy = vy;
    a.vz = vz;
    if (a.grid_node != GRID_INVALID_NODE) {
        if (yaw_changed && a.half_x != a.half_z) {
            int32_t rhx = a.half_x, rhz = a.half_z;
            oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
            grid_.update(a.grid_node, pos, rhx, a.half_y, rhz);
        } else {
            grid_.move(a.grid_node, pos);
        }
    }
    const int64_t cx0 = static_cast<int64_t>(a.cell.cx) * CELL_UNITS;
    const int64_t cz0 = static_cast<int64_t>(a.cell.cz) * CELL_UNITS;
    const bool same_cell = (pos.x >= cx0 && pos.x < cx0 + CELL_UNITS &&
                            pos.z >= cz0 && pos.z < cz0 + CELL_UNITS &&
                            a.cell.layer == a.layer);
    if (!same_cell) {
        const CellKey nc = cell_of(pos, a.layer);
        if (nc != a.cell) {
            if (a.in_sleep_list) {
                sleep_list_unlink(idx);
                a.cell = nc;
                sleep_list_link(idx);
            } else {
                a.cell = nc;
            }
        }
    } else if (a.in_eng_mc) {
        if (engaged_mc_key_of(pos, a.layer) != a.eng_mc_key) {
            engaged_mc_unlink(idx);
            engaged_mc_link(idx);
        } else {
            ++engaged_mc_dirty_gen_;
        }
    }
    return true;
}

bool PopulationManager::set_actor_pose_layer(EntityId entity_id, WorldPos pos, int16_t layer,
                                             float yaw_rad, float vx, float vy, float vz) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX) return false;
    WorldActor& a = actors_[idx];
    if (!a.alive) return false;
    const bool yaw_changed = (yaw_rad != a.yaw_rad);
    a.pos = pos;
    a.layer = layer;
    a.yaw_rad = yaw_rad;
    a.vx = vx;
    a.vy = vy;
    a.vz = vz;
    if (a.grid_node != GRID_INVALID_NODE) {
        if (yaw_changed && a.half_x != a.half_z) {
            int32_t rhx = a.half_x, rhz = a.half_z;
            oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
            grid_.update(a.grid_node, pos, rhx, a.half_y, rhz);
        } else {
            grid_.move(a.grid_node, pos);
        }
    }
    const CellKey nc = cell_of(pos, layer);
    if (nc != a.cell) {
        if (a.in_sleep_list) {
            sleep_list_unlink(idx);
            a.cell = nc;
            sleep_list_link(idx);
        } else {
            a.cell = nc;
        }
    } else if (a.in_eng_mc) {
        if (engaged_mc_key_of(pos, layer) != a.eng_mc_key) {
            engaged_mc_unlink(idx);
            engaged_mc_link(idx);
        } else {
            ++engaged_mc_dirty_gen_;
        }
    }
    return true;
}

bool PopulationManager::set_actor_vehicle_state(EntityId entity_id, uint8_t wheel_count,
                                                uint8_t wheel_contacts, uint8_t lamp_mask,
                                                uint8_t lamp_flicker, uint8_t lamp_flags) {
    WorldActor* a = find_actor(entity_id);
    if (!a) return false;
    a->wheel_count = wheel_count;
    a->wheel_contacts = wheel_contacts;
    a->lamp_mask = lamp_mask;
    a->lamp_flicker = lamp_flicker;
    a->lamp_flags = lamp_flags;
    return true;
}

bool PopulationManager::add_spawn_site(const AmbientSpawnSite& site) {
    if (site.site_id == INVALID_ID || site.object_id > POP_MAX_OBJECT_ID) return false;
    if (site.route_id != POP_INVALID_ROUTE && site.route_id >= routes_.size()) return false;

    const uint32_t sidx = static_cast<uint32_t>(spawn_sites_.size());
    AmbientSpawnSite copy = site;
    copy.live_actor_id = INVALID_ID;
    if (copy.kind == ActorKind::Vehicle && copy.init_speed_u > max_vehicle_speed_u_) {
        max_vehicle_speed_u_ = std::min(512.0f, copy.init_speed_u);
    }
    spawn_sites_.push_back(copy);
    // Index by the actual initial spawn pose cell so hidden-spawning checks find routed sites accurately.
    WorldPos index_pos = copy.pos;
    if (copy.route_id != POP_INVALID_ROUTE) {
        index_pos = routes_[copy.route_id].evaluate(0.0).pos;
    }
    CellBucket& b = cell_dir_get_or_create(cell_of(index_pos, copy.layer));
    site_next_.push_back(b.site_head);
    b.site_head = sidx;
    return true;
}

uint32_t PopulationManager::remaining_vehicle_spawns_this_tick() const {
    return (cfg_.max_vehicle_spawns_per_tick > tick_veh_spawns_)
         ? (cfg_.max_vehicle_spawns_per_tick - tick_veh_spawns_) : 0u;
}

bool PopulationManager::consume_vehicle_spawn_budget() {
    if (tick_veh_spawns_ >= cfg_.max_vehicle_spawns_per_tick) return false;
    ++tick_veh_spawns_;
    return true;
}

uint32_t PopulationManager::remaining_native_acquires_this_tick() const {
    if (cfg_.max_native_acquires_per_tick == 0) return 0xFFFFFFFFu;
    return (cfg_.max_native_acquires_per_tick > tick_native_acquires_)
         ? (cfg_.max_native_acquires_per_tick - tick_native_acquires_) : 0u;
}

uint64_t PopulationManager::schedule_event(uint64_t due_tick, EntityId entity_id,
                                           uint32_t tag, uint64_t payload) {
    const uint64_t seq = next_event_seq_++;
    due_heap_.push_back(DueEvent{due_tick, seq, entity_id, tag, payload});
    std::push_heap(due_heap_.begin(), due_heap_.end(), DueEventGreater{});
    if (due_heap_.size() > fired_events_.capacity()) {
        fired_events_.reserve(due_heap_.capacity());
    }
    return seq;
}

// --- Single-owner native item-slot pool with strict 6-step release and >=90-block carrier eviction ---

int PopulationManager::find_slot_by_owner(EntityId owner_entity) const {
    if (owner_entity == INVALID_ID) return -1;
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i].occupied && slots_[i].owner_entity == owner_entity) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int PopulationManager::find_evictable_slot(SlotPoolKind kind, const CameraView* view,
                                           double requester_dist_u) const {
    const double min_veh_evict_u = std::max<double>(
        static_cast<double>(POP_MIN_CARRIER_EVICT_BLOCKS),
        static_cast<double>(cfg_.carrier_evict_min_blocks)) * BLOCK_UNITS;
    const double min_ped_evict_u = static_cast<double>(cfg_.tier0_radius_blocks) * BLOCK_UNITS;

    // VEHICLES.md Section 2.2: stealing a vehicle carrier requires an eligible off-camera patrol
    // strictly beyond 90 blocks, free of driver/action/hazard assignments. Parked cars and
    // callers without a CameraView are never eligible.
    if (kind == SlotPoolKind::Vehicle && !view) return -1;

    int best = -1;
    double best_dist = -1.0;
    EntityId best_id = 0;

    for (size_t i = 0; i < slots_.size(); ++i) {
        const PooledSlot& s = slots_[i];
        if (!s.occupied || s.pending_release || s.external_reserved || s.kind != kind || s.external_pin ||
            s.owner_actor == POP_INVALID_INDEX) {
            continue;
        }
        const WorldActor& a = actors_[s.owner_actor];
        if (!a.alive || !a.ambient || a.pin_flags != PIN_NONE || a.promote_requested) {
            continue;
        }
        if (kind == SlotPoolKind::Vehicle &&
            (!a.carrier_evictable || a.vehicle_role != VehicleRoleKind::Traffic)) {
            continue;
        }
        if (cfg_.min_ambient_lifetime_ticks > 0 &&
            (current_tick_ < a.spawn_tick ||
             (current_tick_ - a.spawn_tick) < cfg_.min_ambient_lifetime_ticks)) {
            continue;
        }

        double dist_u = 0.0;
        if (view) {
            dist_u = horiz_dist_u(a.pos, view->focus_pos);
            if (dist_u <= requester_dist_u) continue;
            const bool occluded = view->is_occluded &&
                                  view->is_occluded(view->eye_pos, a.pos, view->occlusion_ctx);
            const bool visible = view->in_frustum(a.pos, 512.0f) && !occluded;
            if (visible) continue;
            if (kind == SlotPoolKind::Vehicle && dist_u <= min_veh_evict_u) continue;
            if (kind != SlotPoolKind::Vehicle && dist_u < min_ped_evict_u) continue;
        }

        if (dist_u > best_dist || (dist_u == best_dist && a.entity_id > best_id)) {
            best = static_cast<int>(i);
            best_dist = dist_u;
            best_id = a.entity_id;
        }
    }
    return best;
}

bool PopulationManager::can_acquire_slot(SlotPoolKind kind, bool allow_evict_far_ambient,
                                         const CameraView* view, double requester_dist_u) const {
    const size_t ki = static_cast<size_t>(kind);
    if (ki >= POP_SLOT_POOL_COUNT) return false;
    if (!pool_free_[ki].empty()) return true;
    if (!allow_evict_far_ambient) return false;
    for (uint16_t ps : pending_release_slots_) {
        if (ps < slots_.size() && slots_[ps].pending_release && slots_[ps].kind == kind) {
            return true;
        }
    }
    return find_evictable_slot(kind, view, requester_dist_u) >= 0;
}

int PopulationManager::find_hostile_preempt_slot(SlotPoolKind kind, bool requester_engaged,
                                                 bool requester_near_t0,
                                                 double requester_dist_u,
                                                 const CameraView* view) const {
    // Pass 1: preempt a strictly lower-priority incumbent HostileCreature (guaranteed lower priority
    // because eval_order_ runs in (priority asc, dist asc, id asc) and stamps a.last_eval_gen = eval_gen_).
    int best_hos = -1;
    bool best_hos_unengaged = false;
    double best_hos_dist = -1.0;
    EntityId best_hos_id = 0;

    // Pass 2: if requester is engaged OR near Tier 0 on Pedestrian pool, demote the farthest
    // unpinned Pedestrian cleanly to Tier 2 HD crowd so close/engaged threats never starve!
    int best_ped = -1;
    double best_ped_dist = -1.0;
    EntityId best_ped_id = 0;

    for (size_t i = 0; i < slots_.size(); ++i) {
        const PooledSlot& s = slots_[i];
        if (!s.occupied || s.pending_release || s.external_reserved || s.external_pin ||
            s.kind != kind || s.owner_actor == POP_INVALID_INDEX || s.owner_actor >= actors_.size()) {
            continue;
        }
        const WorldActor& a = actors_[s.owner_actor];
        if (!a.alive || a.last_eval_gen == eval_gen_) continue;
        const double d = view ? horiz_dist_u(a.pos, view->focus_pos) : 0.0;

        if (a.kind == ActorKind::HostileCreature) {
            const bool inc_engaged = ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u);
            if (inc_engaged && !requester_engaged) continue;
            if (!requester_engaged && a.pin_flags != PIN_NONE) continue;
            if (inc_engaged == requester_engaged && d <= requester_dist_u) continue;
            const bool uneng = !inc_engaged;
            if (best_hos < 0 ||
                (uneng && !best_hos_unengaged) ||
                (uneng == best_hos_unengaged && (d > best_hos_dist || (d == best_hos_dist && a.entity_id > best_hos_id)))) {
                best_hos = static_cast<int>(i);
                best_hos_unengaged = uneng;
                best_hos_dist = d;
                best_hos_id = a.entity_id;
            }
        } else if (kind == SlotPoolKind::Pedestrian && a.kind == ActorKind::Pedestrian &&
                   a.pin_flags == PIN_NONE && !a.promote_requested) {
            if (best_ped < 0 || d > best_ped_dist || (d == best_ped_dist && a.entity_id > best_ped_id)) {
                best_ped = static_cast<int>(i);
                best_ped_dist = d;
                best_ped_id = a.entity_id;
            }
        }
    }
    if (best_hos >= 0) return best_hos;
    if ((requester_engaged || requester_near_t0) && best_ped >= 0) return best_ped;
    return -1;
}

bool PopulationManager::detach_slot_for_deferred_release(uint16_t slot_idx) {
    if (slot_idx >= slots_.size()) return false;
    PooledSlot& s = slots_[slot_idx];
    if (!s.occupied || s.pending_release) return false;

    const int16_t native_item = s.native_item;
    const EntityId owner = s.owner_entity;
    const bool was_active = s.bridge_active;

    ++mut_depth_;
    // Synchronously quiesce gameplay/AI callbacks and detach runtime references BEFORE deferring
    // inert physical cleanup (holding room / unlink / draw cache), guaranteeing zero duplicate
    // active bridge owners and <= 64 active hostile AI slots even during bursts!
    if (bridge_ && was_active) bridge_->quiesce_callbacks(native_item, owner);
    if (bridge_ && was_active) bridge_->clear_runtime_refs(native_item, owner);

    if (s.owner_actor != POP_INVALID_INDEX && s.owner_actor < actors_.size()) {
        WorldActor& a = actors_[s.owner_actor];
        if (a.alive && a.slot_handle.slot == slot_idx) {
            a.slot_handle = SlotHandle{};
        }
    }

    s.occupied = false;
    s.bridge_active = false;
    s.external_pin = false;
    s.leased_object_id = -1;
    s.owner_entity = INVALID_ID;
    s.owner_actor = POP_INVALID_INDEX;
    s.pending_release = was_active;
    bool rolled = false;
    if (s.generation == 0xFFFFu) {
        advance_epoch_for_rollover();
        rolled = true;
    } else {
        ++s.generation;
    }
    if (was_active) {
        pending_release_slots_.push_back(slot_idx);
    } else {
        if (native_item > POP_LARA_ITEM && native_item < POP_MAX_RESIDENT_ITEMS &&
            item_owners_[native_item].kind == ItemOwnerKind::PooledCarrier &&
            item_owners_[native_item].pool_slot == slot_idx) {
            item_owners_[native_item].owner_id = INVALID_ID;
        }
        pool_free_[static_cast<size_t>(s.kind)].push_back(slot_idx);
    }
    --mut_depth_;
    if (rolled && mut_depth_ == 0u) {
        enforce_active_hostile_cap();
        rebuild_snapshot(current_tick_);
    }
    return true;
}

bool PopulationManager::complete_pending_release(uint16_t slot_idx) {
    if (slot_idx >= slots_.size()) return false;
    PooledSlot& s = slots_[slot_idx];
    if (!s.pending_release || s.occupied) return false;

    const int16_t native_item = s.native_item;

    // Finish only the inert physical cleanup steps (quiesce & clear_runtime_refs + gen bump already ran).
    if (bridge_) bridge_->move_to_holding_room(native_item, cfg_.holding_room, s.orig_object_id);
    if (bridge_) bridge_->unlink_active(native_item);

    s.pending_release = false;
    s.leased_object_id = -1;
    s.owner_entity = INVALID_ID;
    s.owner_actor = POP_INVALID_INDEX;
    if (native_item > POP_LARA_ITEM && native_item < POP_MAX_RESIDENT_ITEMS &&
        item_owners_[native_item].kind == ItemOwnerKind::PooledCarrier &&
        item_owners_[native_item].pool_slot == slot_idx) {
        item_owners_[native_item].owner_id = INVALID_ID;
    }
    pool_free_[static_cast<size_t>(s.kind)].push_back(slot_idx);

    if (bridge_) bridge_->invalidate_draw_cache(native_item);
    return true;
}

void PopulationManager::drain_pending_releases(uint32_t max_count, uint32_t& out_released) {
    while (!pending_release_slots_.empty()) {
        if (max_count > 0 && out_released >= max_count) break;
        const uint16_t slot_idx = pending_release_slots_.back();
        pending_release_slots_.pop_back();
        if (complete_pending_release(slot_idx)) {
            ++out_released;
        }
    }
}

void PopulationManager::drain_all_pending_releases() {
    uint32_t drained = 0;
    drain_pending_releases(0u, drained);
}

SlotHandle PopulationManager::acquire_slot_internal(SlotPoolKind kind, EntityId owner_entity,
                                                    uint32_t owner_actor, int16_t object_id,
                                                    WorldPos pos, float yaw_rad,
                                                    uint16_t clip_id, float phase,
                                                    bool allow_evict, const CameraView* view,
                                                    double requester_dist_u) {
    const size_t ki = static_cast<size_t>(kind);
    if (ki >= POP_SLOT_POOL_COUNT || owner_entity == INVALID_ID ||
        object_id < 0 || object_id > POP_MAX_OBJECT_ID) {
        return SlotHandle{};
    }

    // Wired external-only mode forbids raw/pooled Vehicle leases competing with VehicleRegistry!
    if (cfg_.external_vehicles_only && kind == SlotPoolKind::Vehicle) {
        return SlotHandle{};
    }

    // Reject zero object_id sentinel on typed Vehicle / DriverHandover leases, and strictly validate
    // DriverHandover slots (items 241..248) against the CAB2 driver object allowlist {7, 148}!
    if ((kind == SlotPoolKind::Vehicle || kind == SlotPoolKind::DriverHandover) && object_id <= 0) {
        return SlotHandle{};
    }
    if (kind == SlotPoolKind::DriverHandover && !is_valid_driver_object_id(object_id)) {
        return SlotHandle{};
    }

    // Reject raw/pooled leases whose owner_entity matches any live ExternalVehicle reservation!
    for (int16_t i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
        const ItemOwnerRecord& r = item_owners_[i];
        if (r.kind == ItemOwnerKind::ExternalVehicle && r.external_id != 0u) {
            const EntityId ext_eid = (static_cast<uint64_t>(r.external_id) << 32) |
                                     static_cast<uint64_t>(r.external_gen);
            if (owner_entity == ext_eid || (r.owner_id != INVALID_ID && owner_entity == r.owner_id)) {
                return SlotHandle{};
            }
        }
    }

    // Strictly verify registered actor role, fixed status, pool kind, and object compatibility
    // BEFORE adopting an existing slot or invoking the native bridge!
    const bool is_reg_actor = (owner_actor != POP_INVALID_INDEX && owner_actor < actors_.size() &&
                               actors_[owner_actor].alive);
    if (is_reg_actor) {
        const WorldActor& a = actors_[owner_actor];
        if (a.fixed_native) return SlotHandle{};
        if (a.pool_kind != kind) return SlotHandle{};
        if ((a.kind == ActorKind::Vehicle) != (kind == SlotPoolKind::Vehicle)) return SlotHandle{};
        if (kind == SlotPoolKind::DriverHandover &&
            (a.kind == ActorKind::HostileCreature || (a.pin_flags & PIN_DRIVER_HANDOVER) == 0u)) {
            return SlotHandle{};
        }
        if (a.object_id > 0 && object_id <= 0) return SlotHandle{};
        if (a.object_id > 0 && object_id > 0 && a.object_id != object_id) return SlotHandle{};
    }

    // Idempotent per owner_entity across both lease_slot and ensure_actor_slot (pool & object must match!).
    const int existing = find_slot_by_owner(owner_entity);
    if (existing >= 0) {
        PooledSlot& s = slots_[static_cast<size_t>(existing)];
        if (s.kind != kind || s.pending_release || s.external_reserved) return SlotHandle{};
        if (object_id > 0 && s.leased_object_id >= 0 && s.leased_object_id != object_id) {
            return SlotHandle{};
        }
        if (is_reg_actor) {
            if (!s.bridge_active) {
                if (actors_[owner_actor].kind == ActorKind::HostileCreature) {
                    const uint32_t cap_total = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
                    if (count_live_hostile_slots(owner_entity) >= cap_total) {
                        return SlotHandle{};
                    }
                }
                s.bridge_active = true;
                if (bridge_) {
                    bridge_->on_acquire(s.native_item, owner_entity,
                                        (object_id > 0 ? object_id : s.leased_object_id),
                                        pos, yaw_rad, clip_id, phase);
                }
            }
            s.owner_actor = owner_actor;
            s.external_pin = false;
            actors_[owner_actor].slot_handle = SlotHandle{static_cast<uint16_t>(existing), s.generation, s.epoch};
        }
        return SlotHandle{static_cast<uint16_t>(existing), s.generation, s.epoch};
    }

    // Single authoritative hostile admission gate BEFORE any new native slot acquisition!
    if (is_reg_actor && actors_[owner_actor].kind == ActorKind::HostileCreature) {
        const uint32_t cap_total = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
        if (count_live_hostile_slots(owner_entity) >= cap_total) {
            return SlotHandle{};
        }
    }

    auto pop_matching_free_slot = [&]() -> uint16_t {
        if (pool_free_[ki].empty()) return INVALID_SLOT;
        if (kind != SlotPoolKind::DriverHandover) {
            const uint16_t idx = pool_free_[ki].back();
            pool_free_[ki].pop_back();
            return idx;
        }
        // DriverHandover rows (241..248) bind a fixed CAB2 rig (7 or 148) & animation per row:
        // ONLY select a free row whose orig_object_id exactly matches the requested driver object_id!
        for (size_t fi = pool_free_[ki].size(); fi > 0u; --fi) {
            const uint16_t cand = pool_free_[ki][fi - 1u];
            if (cand < slots_.size() && slots_[cand].orig_object_id == object_id) {
                pool_free_[ki][fi - 1u] = pool_free_[ki].back();
                pool_free_[ki].pop_back();
                return cand;
            }
        }
        return INVALID_SLOT;
    };

    uint16_t slot_idx = pop_matching_free_slot();
    if (slot_idx == INVALID_SLOT && allow_evict) {
        // First reclaim any deferred-release slot of matching pool kind (and rig for DriverHandover).
        for (size_t pi = 0; pi < pending_release_slots_.size(); ++pi) {
            const uint16_t ps = pending_release_slots_[pi];
            if (ps < slots_.size() && slots_[ps].pending_release && !slots_[ps].external_reserved &&
                slots_[ps].kind == kind &&
                (kind != SlotPoolKind::DriverHandover || slots_[ps].orig_object_id == object_id)) {
                pending_release_slots_[pi] = pending_release_slots_.back();
                pending_release_slots_.pop_back();
                complete_pending_release(ps);
                break;
            }
        }
        slot_idx = pop_matching_free_slot();
        if (slot_idx == INVALID_SLOT) {
            const int victim = find_evictable_slot(kind, view, requester_dist_u);
            if (victim < 0) return SlotHandle{};
            if (kind == SlotPoolKind::DriverHandover &&
                slots_[static_cast<size_t>(victim)].orig_object_id != object_id) {
                return SlotHandle{};
            }
            release_slot_internal(static_cast<uint16_t>(victim));
            slot_idx = pop_matching_free_slot();
        }
    }
    if (slot_idx == INVALID_SLOT) return SlotHandle{};

    PooledSlot& s = slots_[slot_idx];
    // Verify exclusive level ownership table and role-valid native item before invoking the native bridge!
    const ActorKind req_kind = is_reg_actor
                             ? actors_[owner_actor].kind
                             : ((kind == SlotPoolKind::Vehicle) ? ActorKind::Vehicle : ActorKind::Pedestrian);
    if (s.kind != kind || s.pending_release || s.external_reserved ||
        (kind == SlotPoolKind::DriverHandover && s.orig_object_id != object_id) ||
        !validate_native_item_for_kind(req_kind, s.native_item, false) ||
        item_owners_[s.native_item].kind != ItemOwnerKind::PooledCarrier ||
        item_owners_[s.native_item].pool_slot != slot_idx ||
        item_owners_[s.native_item].owner_id != INVALID_ID) {
        pool_free_[ki].push_back(slot_idx);
        return SlotHandle{};
    }

    // Keep unregistered Pedestrian/StorySpare/DriverHandover preleases inert until typed registration
    // admits them, so raw preleases can NEVER activate >64 hostiles or unauthorized drivers on the bridge!
    const bool defer_bridge = (!is_reg_actor &&
                               (kind == SlotPoolKind::Pedestrian ||
                                kind == SlotPoolKind::StorySpare ||
                                kind == SlotPoolKind::DriverHandover));

    s.occupied = true;
    s.bridge_active = !defer_bridge;
    s.external_pin = !is_reg_actor;
    s.leased_object_id = object_id;
    s.owner_entity = owner_entity;
    s.owner_actor = owner_actor;
    s.epoch = epoch_;
    item_owners_[s.native_item].owner_id = owner_entity;
    ++tick_native_acquires_;

    if (bridge_ && s.bridge_active) {
        bridge_->on_acquire(s.native_item, owner_entity, object_id, pos, yaw_rad, clip_id, phase);
    }
    return SlotHandle{slot_idx, s.generation, s.epoch};
}

bool PopulationManager::release_slot_internal(uint16_t slot_idx) {
    if (slot_idx >= slots_.size()) return false;
    PooledSlot& s = slots_[slot_idx];
    if (!s.occupied) return false;

    const int16_t native_item = s.native_item;
    const EntityId owner = s.owner_entity;
    const bool was_active = s.bridge_active;

    ++mut_depth_;
    // Strict 6-step native item release sequence (docs/ENGINE_SCALE.md Section 3.2):
    // 1. Quiesce pending callbacks for the old entity.
    if (bridge_ && was_active) bridge_->quiesce_callbacks(native_item, owner);
    // 2. Clear runtime refs (active_vehicle, player_vehicle, npc_focus, dialogue, target).
    if (bridge_ && was_active) bridge_->clear_runtime_refs(native_item, owner);
    // 3. Move item to hidden holding room and restore original object_id.
    if (bridge_ && was_active) bridge_->move_to_holding_room(native_item, cfg_.holding_room, s.orig_object_id);
    // 4. Unlink item from active item list.
    if (bridge_ && was_active) bridge_->unlink_active(native_item);

    // 5. Clear owner binding, bump LocalHandle::gen (advancing epoch on rollover), return slot to pool.
    if (s.owner_actor != POP_INVALID_INDEX && s.owner_actor < actors_.size()) {
        WorldActor& a = actors_[s.owner_actor];
        if (a.alive && a.slot_handle.slot == slot_idx) {
            a.slot_handle = SlotHandle{};
        }
    }
    s.occupied = false;
    s.bridge_active = false;
    s.external_pin = false;
    s.leased_object_id = -1;
    s.owner_entity = INVALID_ID;
    s.owner_actor = POP_INVALID_INDEX;
    if (native_item > POP_LARA_ITEM && native_item < POP_MAX_RESIDENT_ITEMS &&
        item_owners_[native_item].kind == ItemOwnerKind::PooledCarrier &&
        item_owners_[native_item].pool_slot == slot_idx) {
        item_owners_[native_item].owner_id = INVALID_ID;
    }

    bool rolled = false;
    if (s.generation == 0xFFFFu) {
        // Prevent 16-bit generation wrap from ever aliasing a historical handle!
        advance_epoch_for_rollover();
        rolled = true;
    } else {
        ++s.generation;
    }
    pool_free_[static_cast<size_t>(s.kind)].push_back(slot_idx);

    // 6. Invalidate cached draw/render state AFTER step 5 has invalidated the old handle.
    if (bridge_ && was_active) bridge_->invalidate_draw_cache(native_item);
    --mut_depth_;

    // Defer post-rollover reconciliation until AFTER step 6 completes and outermost mutation finishes!
    if (rolled && mut_depth_ == 0u) {
        enforce_active_hostile_cap();
        rebuild_snapshot(current_tick_);
    }
    return true;
}

SlotHandle PopulationManager::lease_slot(SlotPoolKind kind, EntityId owner_entity, int16_t object_id,
                                         WorldPos pos, float yaw_rad, uint16_t clip_id, float phase,
                                         bool allow_evict_far_ambient, const CameraView* view,
                                         double requester_dist_u) {
    // If owner_entity is a registered actor, bind the lease to that actor and bring it immediately
    // into active management & SpatialGrid so no sleeping actor ever holds an unmanaged carrier.
    const uint32_t actor_idx = entity_map_find(owner_entity);
    const SlotHandle h = acquire_slot_internal(kind, owner_entity, actor_idx, object_id, pos, yaw_rad,
                                               clip_id, phase, allow_evict_far_ambient, view, requester_dist_u);
    if (h.valid() && actor_idx != POP_INVALID_INDEX && actors_[actor_idx].alive) {
        actors_[actor_idx].slot_handle = h;
        activate_slotted_actor(actor_idx);
    }
    return h;
}

SlotHandle PopulationManager::ensure_actor_slot(EntityId entity_id, bool allow_evict_far_ambient,
                                                const CameraView* view) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return SlotHandle{};
    WorldActor& a = actors_[idx];
    if (a.fixed_native) return SlotHandle{};
    if (a.slot_handle.valid() && resolve_slot(a.slot_handle) != nullptr) {
        activate_slotted_actor(idx);
        return a.slot_handle;
    }
    const double req_dist = view ? horiz_dist_u(a.pos, view->focus_pos) : 0.0;
    const SlotHandle h = acquire_slot_internal(a.pool_kind, a.entity_id, idx, a.object_id,
                                               a.pos, a.yaw_rad, a.clip_id, a.phase,
                                               allow_evict_far_ambient, view, req_dist);
    if (h.valid()) {
        a.slot_handle = h;
        activate_slotted_actor(idx);
    }
    return h;
}

bool PopulationManager::release_actor_slot(EntityId entity_id) {
    const uint32_t idx = entity_map_find(entity_id);
    if (idx == POP_INVALID_INDEX || !actors_[idx].alive) return false;
    WorldActor& a = actors_[idx];
    if (!a.slot_handle.valid()) return false;
    const SlotHandle h = a.slot_handle;
    a.slot_handle = SlotHandle{};
    return release_slot(h);
}

bool PopulationManager::release_slot(SlotHandle handle) {
    if (!handle.valid() || handle.slot >= slots_.size()) return false;
    const PooledSlot& s = slots_[handle.slot];
    if (!s.occupied || s.generation != handle.gen || s.epoch != handle.epoch) return false;
    return release_slot_internal(handle.slot);
}

const PooledSlot* PopulationManager::resolve_slot(SlotHandle handle) const {
    if (!handle.valid() || handle.slot >= slots_.size()) return nullptr;
    const PooledSlot& s = slots_[handle.slot];
    if (!s.occupied || s.generation != handle.gen || s.epoch != handle.epoch) return nullptr;
    return &s;
}

int16_t PopulationManager::native_item_of(SlotHandle handle) const {
    const PooledSlot* s = resolve_slot(handle);
    return s ? s->native_item : static_cast<int16_t>(-1);
}

uint32_t PopulationManager::slots_used(SlotPoolKind kind) const {
    const size_t ki = static_cast<size_t>(kind);
    if (ki >= POP_SLOT_POOL_COUNT) return 0;
    const uint32_t free_n = static_cast<uint32_t>(pool_free_[ki].size());
    return (pool_cap_[ki] >= free_n) ? (pool_cap_[ki] - free_n) : 0;
}

uint32_t PopulationManager::slots_capacity(SlotPoolKind kind) const {
    const size_t ki = static_cast<size_t>(kind);
    return (ki < POP_SLOT_POOL_COUNT) ? pool_cap_[ki] : 0;
}

uint32_t PopulationManager::total_ambient_slots_used() const {
    uint32_t used = 0;
    for (size_t k = 0; k < POP_SLOT_POOL_COUNT; ++k) {
        used += slots_used(static_cast<SlotPoolKind>(k));
    }
    return used;
}

// --- Clearance, hidden spawning, and bounded nearby-cell waking ---

bool PopulationManager::check_spawn_clearance(WorldPos pos, int16_t layer, ActorKind kind,
                                              float yaw_rad, float init_speed_u,
                                              int32_t half_x, int32_t half_z) const {
    if (!grid_anchored_) return false;
    const int32_t hx = (half_x > 64) ? half_x : 64;
    const int32_t hz = (half_z > 64) ? half_z : 64;
    const int32_t ped_rad = std::max(cfg_.ped_clearance_units, std::max(hx, hz) + 128);

    int64_t bx0 = 0, bx1 = 0, bz0 = 0, bz1 = 0;
    WorldPos sweep_a = pos;
    WorldPos sweep_b = pos;
    int32_t corridor = 0;
    bool use_oriented_capsule = false;

    if (kind == ActorKind::Vehicle) {
        // Exact oriented vehicle capsule along yaw_rad covering full [rear, front + stop_dist]
        // with corridor half-width `hx + 128`, catching obstacles intersecting long vehicles even at speed=0!
        use_oriented_capsule = true;
        const double fx = std::sin(static_cast<double>(yaw_rad));
        const double fz = std::cos(static_cast<double>(yaw_rad));
        const double body_half_along = (hz > hx) ? static_cast<double>(hz - hx) : 0.0;
        double stop_dist = 0.0;
        if (init_speed_u > 1.0f && cfg_.vehicle_stop_decel_u > 0.1f) {
            stop_dist = (static_cast<double>(init_speed_u) * static_cast<double>(init_speed_u)) /
                        (2.0 * static_cast<double>(cfg_.vehicle_stop_decel_u)) + 512.0;
        }
        const double fwd_len = body_half_along + stop_dist;
        sweep_a.x = pos.x - static_cast<int64_t>(std::llround(fx * body_half_along));
        sweep_a.z = pos.z - static_cast<int64_t>(std::llround(fz * body_half_along));
        sweep_b.x = pos.x + static_cast<int64_t>(std::llround(fx * fwd_len));
        sweep_b.z = pos.z + static_cast<int64_t>(std::llround(fz * fwd_len));
        corridor = std::max<int32_t>(hx + 128, std::min<int32_t>(cfg_.vehicle_clearance_units, std::max(hx, hz) + 128));
        bx0 = detail::sat_sub_i64(std::min(sweep_a.x, sweep_b.x), static_cast<int64_t>(corridor));
        bx1 = detail::sat_add_i64(std::max(sweep_a.x, sweep_b.x), static_cast<int64_t>(corridor));
        bz0 = detail::sat_sub_i64(std::min(sweep_a.z, sweep_b.z), static_cast<int64_t>(corridor));
        bz1 = detail::sat_add_i64(std::max(sweep_a.z, sweep_b.z), static_cast<int64_t>(corridor));
    } else {
        bx0 = detail::sat_sub_i64(pos.x, static_cast<int64_t>(ped_rad));
        bx1 = detail::sat_add_i64(pos.x, static_cast<int64_t>(ped_rad));
        bz0 = detail::sat_sub_i64(pos.z, static_cast<int64_t>(ped_rad));
        bz1 = detail::sat_add_i64(pos.z, static_cast<int64_t>(ped_rad));
    }

    // Require complete SpatialGrid window coverage over footprint + braking corridor before spawning.
    if (!grid_.covers_box(bx0, bx1, bz0, bz1)) return false;

    static constexpr GridCategory kBlockers[4] = {
        GridCategory::Vehicles,
        GridCategory::Pedestrians,
        GridCategory::HostileCreatures,
        GridCategory::StaticProxies,
    };
    for (GridCategory cat : kBlockers) {
        auto pred = [&](const GridHit& hit) -> bool {
            if (cat == GridCategory::StaticProxies) return true;
            const uint32_t aidx = hit.user_index;
            if (aidx < actors_.size() && actors_[aidx].alive && actors_[aidx].entity_id == hit.stable_id) {
                return actors_[aidx].layer == layer;
            }
            // External grid node directly inserted by caller: treat as blocking.
            return true;
        };
        if (use_oriented_capsule) {
            if (grid_.any_in_swept_segment(cat, sweep_a, sweep_b, corridor, 512, pred)) return false;
        } else {
            if (grid_.any_in_radius(cat, pos, ped_rad, 512, pred)) return false;
        }
    }

    // Bidirectional approach clearance: NEVER spawn inside an existing moving vehicle's forward
    // stopping corridor (scaled to max_vehicle_speed_u_ stopping envelope so even 310 u/tick
    // vehicles are strictly order-independent between moving and stationary sites!).
    {
        GridHit veh_hits[32]{};
        const double max_stop_env = (max_vehicle_speed_u_ > 1.0f && cfg_.vehicle_stop_decel_u > 0.1f)
            ? (static_cast<double>(max_vehicle_speed_u_) * static_cast<double>(max_vehicle_speed_u_)) /
                  (2.0 * static_cast<double>(cfg_.vehicle_stop_decel_u)) + 1536.0
            : 4096.0;
        const int32_t approach_r = std::min<int32_t>(
            GRID_SPAN_UNITS / 2,
            std::max<int32_t>(4096, std::max<int32_t>(corridor + 2048,
                                                      static_cast<int32_t>(std::ceil(max_stop_env)))));
        const uint32_t nvh = grid_.query_radius(GridCategory::Vehicles, pos, approach_r, 512, veh_hits, 32);
        const double cand_hx = static_cast<double>(hx) + 96.0;
        const double cand_hz = static_cast<double>(hz) + 96.0;
        for (uint32_t i = 0; i < nvh; ++i) {
            const uint32_t aidx = veh_hits[i].user_index;
            if (aidx >= actors_.size() || !actors_[aidx].alive || actors_[aidx].entity_id != veh_hits[i].stable_id) {
                continue;
            }
            const WorldActor& ov = actors_[aidx];
            if (ov.layer != layer) continue;
            const double ohx = static_cast<double>(ov.half_x > 64 ? ov.half_x : 410) + 96.0;
            const double ohz = static_cast<double>(ov.half_z > 64 ? ov.half_z : 910) + 96.0;
            if (obb_overlap_2d(pos, yaw_rad, cand_hx, cand_hz, ov.pos, ov.yaw_rad, ohx, ohz)) {
                return false;
            }
            float ov_spd = std::hypot(ov.vx, ov.vz);
            if (ov.route_id != POP_INVALID_ROUTE && ov.route_id < routes_.size() &&
                !ov.route_suspended && (ov.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u &&
                routes_[ov.route_id].has_motion) {
                const float rspd = ov.speed_init ? ov.cur_speed_u : routes_[ov.route_id].speed_u_per_tick;
                if (rspd > ov_spd) ov_spd = rspd;
            }
            if (ov_spd > 1.0f && cfg_.vehicle_stop_decel_u > 0.1f) {
                const double ov_stop = (static_cast<double>(ov_spd) * static_cast<double>(ov_spd)) /
                                       (2.0 * static_cast<double>(cfg_.vehicle_stop_decel_u)) + 512.0;
                const double ofx = std::sin(static_cast<double>(ov.yaw_rad));
                const double ofz = std::cos(static_cast<double>(ov.yaw_rad));
                const int steps = std::max(1, static_cast<int>(std::ceil(ov_stop / 384.0)));
                for (int st = 1; st <= steps; ++st) {
                    const double sdist = (ov_stop * static_cast<double>(st)) / static_cast<double>(steps);
                    const WorldPos p_along{
                        ov.pos.x + static_cast<int64_t>(std::llround(ofx * sdist)),
                        ov.pos.y,
                        ov.pos.z + static_cast<int64_t>(std::llround(ofz * sdist))
                    };
                    if (obb_overlap_2d(pos, yaw_rad, cand_hx, cand_hz, p_along, ov.yaw_rad, ohx, ohz)) {
                        return false;
                    }
                }
            }
        }
    }

    // Prevent stacking on dormant/sleeping site-owned, external/fixed, OR local persistent obstacles
    // (e.g. Classic non-site ParkedCommon outside Tier 1 radius), using exact yaw-aware bounds!
    auto blocks_dormant = [&](uint32_t aidx) -> bool {
        if (aidx >= actors_.size()) return false;
        const WorldActor& oa = actors_[aidx];
        if (!oa.alive || oa.layer != layer) return false;
        if (oa.grid_node != GRID_INVALID_NODE) return false;  // already tested via SpatialGrid above
        int32_t ox = oa.half_x, oz = oa.half_z;
        oriented_aabb_extents(oa.half_x, oa.half_z, oa.yaw_rad, ox, oz);
        const int64_t ox0 = detail::sat_sub_i64(oa.pos.x, static_cast<int64_t>(ox));
        const int64_t ox1 = detail::sat_add_i64(oa.pos.x, static_cast<int64_t>(ox));
        const int64_t oz0 = detail::sat_sub_i64(oa.pos.z, static_cast<int64_t>(oz));
        const int64_t oz1 = detail::sat_add_i64(oa.pos.z, static_cast<int64_t>(oz));
        if (ox1 >= bx0 && ox0 <= bx1 && oz1 >= bz0 && oz0 <= bz1 &&
            std::llabs(oa.pos.y - pos.y) <= 512 + oa.half_y) {
            return true;
        }
        return false;
    };
    for (uint32_t aidx : staged_site_actors_) {
        if (blocks_dormant(aidx)) return false;
    }
    for (uint32_t aidx : external_actors_) {
        if (blocks_dormant(aidx)) return false;
    }
    // Check dormant local vehicles in the local 3x3 cells via the existing per-cell Vehicle sleep list!
    const CellKey sc = cell_of(pos, layer);
    const size_t vki = static_cast<size_t>(ActorKind::Vehicle);
    for (int32_t dz = -1; dz <= 1; ++dz) {
        for (int32_t dx = -1; dx <= 1; ++dx) {
            const CellBucket* b = cell_dir_find(CellKey{sc.cx + dx, sc.cz + dz, layer});
            if (!b || b->sleep_head[vki] == POP_INVALID_INDEX) continue;
            uint32_t scanned = 0;
            for (uint32_t cur = b->sleep_head[vki]; cur != POP_INVALID_INDEX && scanned < 64u;
                 cur = actors_[cur].sleep_next, ++scanned) {
                if (blocks_dormant(cur)) return false;
            }
        }
    }
    return true;
}

void PopulationManager::run_ambient_spawning(const CameraView& view, uint64_t tick_num,
                                             uint32_t& out_spawns) {
    if (spawn_sites_.empty()) return;

    const WorldPos spawn_center{
        view.focus_pos.x + static_cast<int64_t>(std::llround(static_cast<double>(view.velocity.x) * cfg_.spawn_lead_ticks)),
        view.focus_pos.y,
        view.focus_pos.z + static_cast<int64_t>(std::llround(static_cast<double>(view.velocity.z) * cfg_.spawn_lead_ticks)),
    };
    const double min_u = static_cast<double>(cfg_.spawn_min_blocks) * BLOCK_UNITS;
    const double max_u = static_cast<double>(cfg_.spawn_max_blocks) * BLOCK_UNITS;
    const double t1_u = static_cast<double>(cfg_.tier1_radius_blocks) * BLOCK_UNITS;
    const double usable_ped_u = cfg_.tier2_allowed()
        ? (static_cast<double>(cfg_.tier2_radius_blocks) * BLOCK_UNITS)
        : (static_cast<double>(std::max(cfg_.tier1_radius_blocks, cfg_.spawn_max_blocks)) * BLOCK_UNITS);
    const double usable_hostile_u = t1_u;

    const int32_t cell_rad = static_cast<int32_t>(std::ceil(cfg_.spawn_max_blocks / static_cast<float>(CELL_BLOCKS))) + 1;
    const int32_t side = 2 * cell_rad + 1;
    const uint32_t total_cells = static_cast<uint32_t>(side * side);
    const CellKey center_cell = cell_of(spawn_center, view.focus_layer);
    uint32_t ped_spawns = 0;
    uint32_t site_probes_rem = 128u;
    const uint32_t start_cell = (total_cells > 0u) ? (spawn_cell_cursor_ % total_cells) : 0u;
    uint32_t cells_visited = 0;

    for (uint32_t step = 0; step < total_cells; ++step) {
        if (site_probes_rem == 0u ||
            (ped_spawns >= cfg_.max_ped_spawns_per_tick &&
             remaining_vehicle_spawns_this_tick() == 0)) {
            break;
        }
        const uint32_t ci = (start_cell + step) % total_cells;
        const int32_t dx = static_cast<int32_t>(ci % static_cast<uint32_t>(side)) - cell_rad;
        const int32_t dz = static_cast<int32_t>(ci / static_cast<uint32_t>(side)) - cell_rad;
        ++cells_visited;

        CellBucket* bucket = cell_dir_find(CellKey{center_cell.cx + dx, center_cell.cz + dz, view.focus_layer});
        if (!bucket || bucket->site_head == POP_INVALID_INDEX) continue;

        uint32_t sidx = (bucket->site_cursor != POP_INVALID_INDEX) ? bucket->site_cursor : bucket->site_head;
        const uint32_t start_sidx = sidx;
        uint32_t cell_probes = 0;
        constexpr uint32_t kMaxCellSiteProbes = 64u;
        bool wrapped = false;

        while (sidx != POP_INVALID_INDEX && cell_probes < kMaxCellSiteProbes && site_probes_rem > 0u) {
            const uint32_t nxt = site_next_[sidx];
            ++cell_probes;
            --site_probes_rem;

            AmbientSpawnSite& site = spawn_sites_[sidx];
            bool skip = (site.layer != view.focus_layer) || (tick_num < site.next_ready_tick);

            // Track live site ownership independently of grid visibility (prevents duplicate sleepers).
            if (!skip && site.live_actor_id != INVALID_ID) {
                if (entity_map_find(site.live_actor_id) != POP_INVALID_INDEX) skip = true;
                else site.live_actor_id = INVALID_ID;
            }

            const bool is_veh = (site.kind == ActorKind::Vehicle);
            if (!skip && is_veh && (cfg_.external_vehicles_only || remaining_vehicle_spawns_this_tick() == 0)) {
                skip = true;
            }
            if (!skip && !is_veh && ped_spawns >= cfg_.max_ped_spawns_per_tick) {
                skip = true;
            }

            if (!skip) {
                // Do not spawn if this actor kind has no usable admission headroom (or staged cap in Classic/no-rock).
                const size_t ki = static_cast<size_t>(site.kind);
                const uint32_t cap = admission_cap_for(site.kind);
                if (active_kind_count_[ki] >= cap) skip = true;
                else if (!cfg_.tier2_allowed() && alive_ambient_kind_count_[ki] >= cap) skip = true;
            }

            if (!skip) {
                // Evaluate the ACTUAL initial pose and speed BEFORE visibility, ring, and clearance checks!
                WorldPos spawn_pos = site.pos;
                float spawn_yaw = site.yaw_rad;
                uint16_t spawn_clip = 0;
                float spawn_phase = 0.0f;
                float eff_speed = site.init_speed_u;
                if (site.route_id != POP_INVALID_ROUTE && site.route_id < routes_.size()) {
                    const RouteSample rs = routes_[site.route_id].evaluate(0.0);
                    spawn_pos = rs.pos;
                    spawn_yaw = rs.yaw_rad;
                    spawn_clip = rs.clip_id;
                    spawn_phase = rs.anim_phase;
                    const float route_spd = std::hypot(rs.vx, rs.vz);
                    if (route_spd > eff_speed) eff_speed = route_spd;
                }

                const double dist_focus = horiz_dist_u(spawn_pos, view.focus_pos);
                const double usable_u = (site.kind == ActorKind::HostileCreature) ? usable_hostile_u : usable_ped_u;
                const double dist_ring = horiz_dist_u(spawn_pos, spawn_center);
                const bool occluded = view.is_occluded &&
                                      view.is_occluded(view.eye_pos, spawn_pos, view.occlusion_ctx);

                if (dist_focus <= usable_u &&
                    dist_ring >= min_u && dist_ring <= max_u &&
                    (!view.in_frustum(spawn_pos, 512.0f) || occluded) &&
                    check_spawn_clearance(spawn_pos, site.layer, site.kind, spawn_yaw, eff_speed,
                                          site.half_x, site.half_z)) {
                    const bool stage_only = (!cfg_.tier2_allowed() && dist_focus > t1_u);

                    EntityId spawned_eid = INVALID_ID;
                    ActorSpawnDesc ad{};
                    ad.entity_id         = next_ambient_id_++;
                    ad.kind              = site.kind;
                    ad.vehicle_role      = is_veh ? VehicleRoleKind::Traffic : VehicleRoleKind::None;
                    ad.pool_kind         = site.pool_kind;
                    ad.pos               = spawn_pos;
                    ad.layer             = site.layer;
                    ad.yaw_rad           = spawn_yaw;
                    ad.half_x            = site.half_x;
                    ad.half_y            = site.half_y;
                    ad.half_z            = site.half_z;
                    ad.object_id         = site.object_id;
                    ad.archetype_id      = site.archetype_id;
                    ad.clip_id           = spawn_clip;
                    ad.phase             = spawn_phase;
                    std::memcpy(ad.livery_rgb, site.livery_rgb, 3);
                    std::memcpy(ad.accent_rgb, site.accent_rgb, 3);
                    ad.route_id          = site.route_id;
                    ad.route_phase       = 0.0;
                    ad.ambient           = true;
                    ad.carrier_evictable = is_veh;
                    if (register_actor(ad)) {
                        spawned_eid = ad.entity_id;
                        const uint32_t aidx = entity_map_find(spawned_eid);
                        if (aidx != POP_INVALID_INDEX) {
                            actors_[aidx].source_site_idx = sidx;
                            staged_site_actors_add(aidx);
                            if (stage_only) {
                                sleep_list_unlink(aidx);
                                actors_[aidx].tier = SimTier::Tier3;
                                active_list_add(aidx);
                                link_actor_grid(actors_[aidx], aidx);
                            } else {
                                wake_actor(aidx, tick_num);
                            }
                        }
                        // Re-fetch bucket pointer in case cell_dir_ grew during register_actor!
                        bucket = cell_dir_find(CellKey{center_cell.cx + dx, center_cell.cz + dz, view.focus_layer});
                    }

                    if (spawned_eid != INVALID_ID) {
                        site.live_actor_id = spawned_eid;
                        site.next_ready_tick = tick_num + site.cooldown_ticks;
                        ++out_spawns;
                        if (is_veh) consume_vehicle_spawn_budget();
                        else ++ped_spawns;
                    }
                }
            }

            if (nxt != POP_INVALID_INDEX) {
                sidx = nxt;
            } else if (!wrapped && bucket) {
                wrapped = true;
                sidx = bucket->site_head;
                if (sidx == start_sidx) break;
            } else {
                break;
            }
        }
        if (bucket) {
            bucket->site_cursor = sidx;
        }
    }
    if (total_cells > 0u) {
        spawn_cell_cursor_ = (start_cell + cells_visited) % total_cells;
    }
}

void PopulationManager::wake_nearby_cells(const CameraView& view, uint64_t tick_num, bool full_ring) {
    const float wake_r_blocks = cfg_.tier2_allowed() ? cfg_.tier2_radius_blocks : cfg_.tier1_radius_blocks;
    const double wake_r_u = static_cast<double>(wake_r_blocks) * BLOCK_UNITS;
    const double t0_u = static_cast<double>(cfg_.tier0_radius_blocks) * BLOCK_UNITS;
    const double hyst_u = static_cast<double>(cfg_.tier_hysteresis_blocks) * BLOCK_UNITS;
    const int32_t cell_rad = static_cast<int32_t>(std::ceil(wake_r_blocks / static_cast<float>(CELL_BLOCKS))) + 1;
    const CellKey center = cell_of(view.focus_pos, view.focus_layer);
    const uint32_t stripe = cell_stripe_ & 3u;

    const uint32_t base_budget = (cfg_.max_sleep_probes_per_tick > 0) ? cfg_.max_sleep_probes_per_tick : 128u;
    const uint32_t aux_budget = std::max<uint32_t>(32u, base_budget / 4u);
    uint32_t probe_rem[POP_ACTOR_KIND_COUNT] = {base_budget, aux_budget, aux_budget, aux_budget};
    uint32_t swap_wakes_rem = 16;

    auto visit_cell = [&](int32_t cx, int32_t cz, uint32_t per_cell_cap) {
        CellBucket* bucket = cell_dir_find(CellKey{cx, cz, view.focus_layer});
        if (!bucket || bucket->sleep_count == 0) return;

        for (size_t ki = 0; ki < POP_ACTOR_KIND_COUNT; ++ki) {
            if (bucket->sleep_head[ki] == POP_INVALID_INDEX) continue;
            const ActorKind kind = static_cast<ActorKind>(ki);
            const uint32_t cap = admission_cap_for(kind);
            uint32_t open_slots = (active_kind_count_[ki] < cap) ? (cap - active_kind_count_[ki]) : 0u;
            uint32_t cell_probes = (per_cell_cap > 0) ? std::min(probe_rem[ki], per_cell_cap) : probe_rem[ki];
            if (open_slots == 0 && cell_probes == 0) continue;

            uint32_t cur = (bucket->scan_cursor[ki] != POP_INVALID_INDEX)
                         ? bucket->scan_cursor[ki] : bucket->sleep_head[ki];
            uint32_t visited_here = 0;
            const uint32_t limit_here = (open_slots > 0) ? (open_slots + cell_probes) : cell_probes;
            const uint32_t max_steps = std::min(bucket->sleep_count, limit_here);
            bool wrapped = false;

            while (cur != POP_INVALID_INDEX && visited_here < max_steps) {
                WorldActor& a = actors_[cur];
                const uint32_t nxt = a.sleep_next;
                ++visited_here;
                if (open_slots == 0 && cell_probes > 0) {
                    --cell_probes;
                    if (probe_rem[ki] > 0) --probe_rem[ki];
                }

                WorldPos check_pos = a.pos;
                if (a.route_id != POP_INVALID_ROUTE && a.route_id < routes_.size() &&
                    !a.route_suspended && (a.pin_flags & PIN_SUSPENDS_ROUTE_MASK) == 0u) {
                    const uint64_t dt = (tick_num >= a.last_sim_tick) ? (tick_num - a.last_sim_tick) : 0;
                    check_pos = routes_[a.route_id].evaluate(a.route_phase + static_cast<double>(dt)).pos;
                }

                const double dist_u = horiz_dist_u(check_pos, view.focus_pos);
                const bool in_range = (dist_u <= wake_r_u);
                const bool pinned_or_promoted = (a.pin_flags != PIN_NONE) || a.promote_requested;

                bool should_wake = false;
                if (pinned_or_promoted && (in_range || (a.pin_flags & PIN_VEHICLE_HAZARD) != 0u)) {
                    if (kind == ActorKind::HostileCreature && open_slots == 0u) {
                        const bool req_eng = ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u) || a.promote_requested;
                        if (swap_wakes_rem > 0u &&
                            ((req_eng && any_active_unengaged_hostile_) || dist_u + 0.5 < worst_active_hostile_dist_)) {
                            should_wake = true;
                            --swap_wakes_rem;
                        }
                    } else {
                        should_wake = true;
                    }
                } else if (in_range) {
                    if (open_slots > 0) {
                        should_wake = true;
                        --open_slots;
                    } else {
                        const double margin = (dist_u <= t0_u) ? 256.0 : hyst_u;
                        if (swap_wakes_rem > 0 && dist_u + margin < worst_admitted_dist_[ki]) {
                            should_wake = true;
                            --swap_wakes_rem;
                        }
                    }
                }

                if (should_wake) {
                    wake_actor(cur, tick_num);
                    bucket = cell_dir_find(CellKey{cx, cz, view.focus_layer});
                    if (!bucket) return;
                }

                if (nxt != POP_INVALID_INDEX) {
                    cur = nxt;
                } else if (!wrapped) {
                    wrapped = true;
                    cur = bucket->sleep_head[ki];
                    if (cur == bucket->scan_cursor[ki]) break;
                } else {
                    break;
                }
                if (open_slots == 0 && cell_probes == 0) break;
            }
            if (bucket) {
                bucket->scan_cursor[ki] = cur;
            }
        }
    };

    // Visit the 9 cells of r <= 1 with focus cell FIRST, then exact border distance ascending,
    // rotating tied border cells by cell_stripe_ and guaranteeing a fair per-cell probe slice so
    // crowded border cells (e.g. (-1,-1), (-1,0)) can NEVER starve the focus cell or adjacent threats!
    struct NearCell {
        int32_t cx;
        int32_t cz;
        bool    is_focus;
        double  dist_sq;
        uint32_t rot_tie;
    };
    NearCell near_cells[9]{};
    int near_n = 0;
    for (int32_t dz = -1; dz <= 1; ++dz) {
        for (int32_t dx = -1; dx <= 1; ++dx) {
            const int32_t cx = center.cx + dx;
            const int32_t cz = center.cz + dz;
            const double x0 = static_cast<double>(cx) * CELL_UNITS;
            const double x1 = x0 + CELL_UNITS;
            const double z0 = static_cast<double>(cz) * CELL_UNITS;
            const double z1 = z0 + CELL_UNITS;
            const double fx = static_cast<double>(view.focus_pos.x);
            const double fz = static_cast<double>(view.focus_pos.z);
            const double ex = (fx < x0) ? (x0 - fx) : (fx > x1 ? (fx - x1) : 0.0);
            const double ez = (fz < z0) ? (z0 - fz) : (fz > z1 ? (fz - z1) : 0.0);
            const uint32_t ord = static_cast<uint32_t>((dz + 1) * 3 + (dx + 1));
            near_cells[near_n++] = NearCell{cx, cz, (dx == 0 && dz == 0), ex * ex + ez * ez,
                                            (ord + cell_stripe_) % 9u};
        }
    }
    std::sort(near_cells, near_cells + near_n, [](const NearCell& a, const NearCell& b) {
        if (a.is_focus != b.is_focus) return a.is_focus;
        if (a.dist_sq != b.dist_sq) return a.dist_sq < b.dist_sq;
        return a.rot_tie < b.rot_tie;
    });

    // Give each occupied r <= 1 cell a bounded fair slice (<= 12 for peds, <= 8 for hostiles/vehs)
    // so every near cell is guaranteed probes on EVERY tick.
    const uint32_t near_per_cell = std::max<uint32_t>(8u, base_budget / 10u);
    for (int i = 0; i < near_n; ++i) {
        // Ensure at least 4 probes per kind are guaranteed for each near cell even if prior cells used budget.
        for (size_t ki = 0; ki < POP_ACTOR_KIND_COUNT; ++ki) {
            if (probe_rem[ki] < 4u) probe_rem[ki] = 4u;
        }
        visit_cell(near_cells[i].cx, near_cells[i].cz, near_per_cell);
    }

    // Outer rings r = 2..cell_rad (striped across ticks unless observer moved far).
    for (int32_t r = 2; r <= cell_rad; ++r) {
        for (int32_t dz = -r; dz <= r; ++dz) {
            for (int32_t dx = -r; dx <= r; ++dx) {
                if (std::abs(dx) != r && std::abs(dz) != r) continue;
                const int32_t cx = center.cx + dx;
                const int32_t cz = center.cz + dz;
                if (!full_ring) {
                    const uint32_t h = static_cast<uint32_t>((cx * 73856093) ^ (cz * 19349663));
                    if ((h & 3u) != stripe) continue;
                }
                visit_cell(cx, cz, near_per_cell);
            }
        }
    }

    // Return any leftover probe budget to the focus cell so single-cell crowds scan at full speed.
    visit_cell(center.cx, center.cz, 0u);
}

void PopulationManager::rebuild_snapshot(uint64_t tick_num) {
    snapshot_.epoch                = epoch_;
    snapshot_.origin               = origin_;
    snapshot_.tick                 = tick_num;
    snapshot_.classic_or_no_rock   = !cfg_.tier2_allowed();
    snapshot_.spawns_this_tick     = tick_spawns_;
    snapshot_.retires_this_tick    = tick_retires_;
    snapshot_.promotions_this_tick = tick_promotes_;
    snapshot_.demotions_this_tick  = tick_demotes_;
    snapshot_.due_events_fired     = static_cast<uint32_t>(fired_events_.size());
    snapshot_.actors_updated_tick  = tick_updated_;

    snapshot_.native_items.clear();
    snapshot_.tier2_crowd.clear();
    uint32_t t0_count = 0, t1_count = 0, t2_count = 0;
    uint32_t pub_hos_total = 0, pub_hos_t0 = 0;
    const uint32_t hard_hos_cap = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
    const uint32_t hard_hos_t0 = std::min<uint32_t>(cfg_.max_tier0_hostiles, std::min<uint32_t>(hard_hos_cap, 32u));

    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (!a.alive) continue;
        if (a.tier == SimTier::Tier2) {
            if (!cfg_.tier2_allowed()) continue;
            ++t2_count;
            PopulationSnapshot::CrowdInstance ci{};
            ci.entity_id    = a.entity_id;
            ci.kind         = a.kind;
            ci.pos          = a.pos;
            ci.yaw          = a.yaw_rad;
            ci.archetype_id = a.archetype_id;
            ci.clip_id      = a.clip_id;
            ci.phase        = a.phase;
            std::memcpy(ci.livery_rgb, a.livery_rgb, 3);
            std::memcpy(ci.accent_rgb, a.accent_rgb, 3);
            ci.flags        = a.lamp_flags;
            snapshot_.tier2_crowd.push_back(ci);
            continue;
        }
        if (a.tier != SimTier::Tier0 && a.tier != SimTier::Tier1) {
            continue;
        }

        int16_t native_item = -1;
        SlotHandle sh{};
        if (a.fixed_native) {
            if (!validate_native_item_for_kind(a.kind, a.fixed_item_index, true)) continue;
            native_item = a.fixed_item_index;
        } else if (a.slot_handle.valid()) {
            const PooledSlot* ps = resolve_slot(a.slot_handle);
            if (!ps || ps->owner_entity != a.entity_id) continue;
            if ((a.kind == ActorKind::Vehicle) != (ps->kind == SlotPoolKind::Vehicle)) continue;
            if (!validate_native_item_for_kind(a.kind, ps->native_item, false)) continue;
            native_item = ps->native_item;
            sh = a.slot_handle;
        } else {
            continue;
        }

        SimTier pub_tier = a.tier;
        if (a.kind == ActorKind::HostileCreature) {
            if (pub_hos_total >= hard_hos_cap) continue;
            if (pub_tier == SimTier::Tier0 && pub_hos_t0 >= hard_hos_t0) pub_tier = SimTier::Tier1;
            ++pub_hos_total;
            if (pub_tier == SimTier::Tier0) ++pub_hos_t0;
        }

        if (pub_tier == SimTier::Tier0) ++t0_count;
        else ++t1_count;

        PopulationSnapshot::NativeItemView nv{};
        nv.entity_id          = a.entity_id;
        nv.handle             = sh;
        nv.native_item        = native_item;
        nv.object_id          = a.object_id;
        nv.kind               = a.kind;
        nv.tier               = pub_tier;
        nv.pos                = a.pos;
        nv.vx                 = a.vx;
        nv.vy                 = a.vy;
        nv.vz                 = a.vz;
        nv.yaw_rad            = a.yaw_rad;
        nv.pitch_rad          = a.pitch_rad;
        nv.roll_rad           = a.roll_rad;
        nv.half_x             = a.half_x;
        nv.half_y             = a.half_y;
        nv.half_z             = a.half_z;
        nv.wheel_count        = a.wheel_count;
        nv.wheel_contact_mask = a.wheel_contacts;
        nv.lamp_working_mask  = a.lamp_mask;
        nv.lamp_flicker_mask  = a.lamp_flicker;
        nv.lamp_state_flags   = a.lamp_flags;
        nv.archetype_id       = a.archetype_id;
        nv.clip_id            = a.clip_id;
        nv.phase              = a.phase;
        std::memcpy(nv.livery_rgb, a.livery_rgb, 3);
        std::memcpy(nv.accent_rgb, a.accent_rgb, 3);
        nv.pin_flags          = a.pin_flags;
        snapshot_.native_items.push_back(nv);
    }

    snapshot_.tier0_count = t0_count;
    snapshot_.tier1_count = t1_count;
    snapshot_.tier2_count = t2_count;
    const uint32_t published = t0_count + t1_count + t2_count;
    snapshot_.tier3_count = (alive_actors_ >= published) ? (alive_actors_ - published) : 0u;
    snapshot_.ambient_slots_used = total_ambient_slots_used();
    snapshot_.ambient_slots_cap  = static_cast<uint32_t>(slots_.size());
}

void PopulationManager::tick(const CameraView& view, uint64_t tick_num) {
    current_tick_ = tick_num;
    ++mut_depth_;
    fired_events_.clear();
    retired_notify_.clear();
    sleep_scratch_.clear();
    retire_scratch_.clear();
    tick_spawns_ = 0;
    tick_veh_spawns_ = 0;
    tick_native_acquires_ = 0;
    tick_native_releases_ = 0;
    tick_retires_ = 0;
    tick_promotes_ = 0;
    tick_demotes_ = 0;
    tick_updated_ = 0;

    // 0. Drain any deferred physical native-slot bridge cleanups up to per-tick release budget.
    drain_pending_releases(cfg_.max_native_releases_per_tick, tick_native_releases_);

    // 1. Anchor SpatialGrid automatically if no explicit floating-origin rebase anchored it yet.
    if (!grid_anchored_) {
        grid_.set_center(view.focus_pos);
        grid_anchored_ = true;
    } else if (auto_center_grid_) {
        const WorldPos gmin = grid_.grid_min();
        const int64_t gcx = gmin.x + (GRID_SPAN_UNITS / 2);
        const int64_t gcz = gmin.z + (GRID_SPAN_UNITS / 2);
        if (std::llabs(view.focus_pos.x - gcx) > CELL_UNITS ||
            std::llabs(view.focus_pos.z - gcz) > CELL_UNITS) {
            grid_.set_center(view.focus_pos);
        }
    }

    const double t0_u     = static_cast<double>(cfg_.tier0_radius_blocks) * BLOCK_UNITS;
    const double t1_u     = static_cast<double>(cfg_.tier1_radius_blocks) * BLOCK_UNITS;
    const double t2_u     = static_cast<double>(cfg_.tier2_radius_blocks) * BLOCK_UNITS;
    const double hyst_u   = static_cast<double>(cfg_.tier_hysteresis_blocks) * BLOCK_UNITS;
    const double retire_u = static_cast<double>(cfg_.retire_radius_blocks) * BLOCK_UNITS;
    const bool allow_t2   = cfg_.tier2_allowed();
    const double wake_r_u = allow_t2 ? t2_u : t1_u;

    // 2. Pop ALL user min-heap due events on exact due_tick (zero allocations via pre-sized fired_events_),
    //    bounding unpinned sleeper wakes to admission headroom + swap cap so bursts never explode active_list_.
    uint32_t due_swap_wakes_rem = 16u;
    while (!due_heap_.empty() && due_heap_.front().due_tick <= tick_num) {
        std::pop_heap(due_heap_.begin(), due_heap_.end(), DueEventGreater{});
        const DueEvent ev = due_heap_.back();
        due_heap_.pop_back();
        fired_events_.push_back(ev);
        const uint32_t aidx = entity_map_find(ev.entity_id);
        if (aidx != POP_INVALID_INDEX && actors_[aidx].alive && actors_[aidx].in_sleep_list) {
            const WorldActor& a = actors_[aidx];
            const bool pinned_or_promoted = (a.pin_flags != PIN_NONE) || a.promote_requested;
            if (pinned_or_promoted) {
                if (a.kind == ActorKind::HostileCreature &&
                    active_kind_count_[static_cast<size_t>(ActorKind::HostileCreature)] >= admission_cap_for(a.kind)) {
                    const double d = horiz_dist_u(a.pos, view.focus_pos);
                    if (due_swap_wakes_rem > 0u &&
                        (any_active_unengaged_hostile_ || d + 0.5 < worst_active_hostile_dist_)) {
                        wake_actor(aidx, tick_num);
                        --due_swap_wakes_rem;
                    }
                } else {
                    wake_actor(aidx, tick_num);
                }
            } else if (a.layer == view.focus_layer) {
                const double dist_u = horiz_dist_u(a.pos, view.focus_pos);
                if (dist_u <= wake_r_u) {
                    const size_t ki = static_cast<size_t>(a.kind);
                    const uint32_t cap = admission_cap_for(a.kind);
                    if (active_kind_count_[ki] < cap) {
                        wake_actor(aidx, tick_num);
                    } else if (due_swap_wakes_rem > 0) {
                        const double margin = (dist_u <= t0_u) ? 256.0 : hyst_u;
                        if (dist_u + margin < worst_admitted_dist_[ki]) {
                            wake_actor(aidx, tick_num);
                            --due_swap_wakes_rem;
                        }
                    }
                }
            }
        }
    }

    // 3. Supercell-indexed route probing (O(1) in distant routes, zero heap, zero allocations).
    probe_overlapping_routes(view, tick_num);

    // 3b. Bounded wake for sleeping engaged hostiles: exact immediate wake under normal combat
    //     (<= 2*cap_total); under extreme oversubscription (e.g. 20k), probe immediate 2-block
    //     micro-cells around focus FIRST so the closest engaged threat wakes on tick 1, then rotate!
    if (!engaged_hostiles_.empty()) {
        const uint32_t cap_total = std::min<uint32_t>(cfg_.max_active_hostiles, POP_MAX_HOSTILE_ACTIVE);
        const size_t en = engaged_hostiles_.size();
        if (en <= static_cast<size_t>(cap_total) * 2u) {
            for (uint32_t eidx : engaged_hostiles_) {
                if (eidx < actors_.size() && actors_[eidx].alive && actors_[eidx].in_sleep_list) {
                    wake_actor(eidx, tick_num);
                }
            }
        } else {
            const uint32_t max_probes = std::max<uint32_t>(cap_total * 2u, 128u);
            const size_t hki = static_cast<size_t>(ActorKind::HostileCreature);
            uint32_t open_slots = (active_kind_count_[hki] < cap_total) ? (cap_total - active_kind_count_[hki]) : 0u;
            uint32_t repl_wakes_rem = 32u;

            // Refresh current active-hostile distance ceiling against THIS tick's focus_pos
            // so even small focus moves (1..32u) immediately compare against live distances!
            double cur_eng_dists[256]{};
            uint32_t cur_eng_n = 0;
            uint32_t cur_uneng_n = 0;
            double cur_worst_hostile_d = 0.0;
            for (uint32_t aidx : active_list_) {
                const WorldActor& aa = actors_[aidx];
                if (!aa.alive || aa.kind != ActorKind::HostileCreature) continue;
                const double d = horiz_dist_u(aa.pos, view.focus_pos);
                if (d > cur_worst_hostile_d) cur_worst_hostile_d = d;
                if ((aa.pin_flags & PIN_HOSTILE_ENGAGED) == 0u) {
                    ++cur_uneng_n;
                } else if (cur_eng_n < 256u) {
                    cur_eng_dists[cur_eng_n++] = d;
                }
            }
            worst_active_hostile_dist_ = cur_worst_hostile_d;
            any_active_unengaged_hostile_ = (cur_uneng_n > 0u);

            // Fast proximity pass over 64-unit micro-cells in strict distance ring order
            // (r=0 focus tile FIRST, then r=1..4 covering +-288u). When the focus micro-cell
            // is heavily overcrowded (> 64 engaged sleepers), maintain a 4-slot exact-focus
            // top-64 cache with a tight lower bound unseen_bound_d2 on all unseen sleepers,
            // incrementally updated in O(64) on wake/sleep (zero heap allocations), so ANY
            // focus move (even 1..15u) and alternating focus oscillations wake the closest
            // threat on the exact tick it becomes nearest without rescanning all sleepers!
            if (engaged_mc_used_ > 0) {
                const CellKey fmc = engaged_mc_key_of(view.focus_pos, view.focus_layer);
                uint32_t mc_probes_rem = 64u;
                bool handled_center_exact = false;
                if (EngagedMicroCell* fcell = engaged_mc_find(fmc)) {
                    if (fcell->count > 64u && (open_slots > 0u || repl_wakes_rem > 0u)) {
                        handled_center_exact = true;
                        EngagedMcCacheSlot* slot = nullptr;
                        EngagedMcCacheSlot* victim = &mc_cache_[0];
                        for (size_t s = 0; s < kMcCacheSlots; ++s) {
                            EngagedMcCacheSlot& cand = mc_cache_[s];
                            if (cand.valid &&
                                cand.gen == engaged_mc_dirty_gen_ &&
                                cand.key == fmc &&
                                cand.focus == view.focus_pos) {
                                slot = &cand;
                                break;
                            }
                            if (!cand.valid || cand.gen != engaged_mc_dirty_gen_) {
                                victim = &cand;
                            } else if (victim->valid && victim->gen == engaged_mc_dirty_gen_ &&
                                       cand.lru < victim->lru) {
                                victim = &cand;
                            }
                        }

                        bool need_rebuild = (slot == nullptr);
                        if (!need_rebuild && slot->unseen_bound_d2 < 1e299) {
                            const double bound_d = std::sqrt(slot->unseen_bound_d2);
                            uint32_t worse_than_bound = open_slots + cur_uneng_n;
                            for (uint32_t k = 0; k < cur_eng_n; ++k) {
                                if (cur_eng_dists[k] > bound_d + 0.5) ++worse_than_bound;
                            }
                            if (slot->count < worse_than_bound) {
                                need_rebuild = true;
                            }
                        }

                        if (need_rebuild) {
                            if (!slot) slot = victim;
                            struct NearCand { double d2; EntityId eid; uint32_t idx; };
                            NearCand heap[64]{};
                            uint32_t hn = 0;
                            double min_unseen_d2 = 1e300;
                            auto worse_than = [](const NearCand& a, const NearCand& b) {
                                return (a.d2 > b.d2) || (a.d2 == b.d2 && a.eid > b.eid);
                            };
                            uint32_t cur = fcell->head;
                            uint32_t visited = 0;
                            const uint32_t scan_lim = fcell->count;
                            while (cur != POP_INVALID_INDEX && visited < scan_lim) {
                                const WorldActor& ca = actors_[cur];
                                const uint32_t nxt = ca.eng_mc_next;
                                ++visited;
                                if (ca.alive && ca.in_sleep_list) {
                                    const double dx = detail::delta_d(ca.pos.x, view.focus_pos.x);
                                    const double dz = detail::delta_d(ca.pos.z, view.focus_pos.z);
                                    const NearCand nc{dx * dx + dz * dz, ca.entity_id, cur};
                                    if (hn < 64u) {
                                        uint32_t pos = hn++;
                                        heap[pos] = nc;
                                        while (pos > 0u) {
                                            const uint32_t par = (pos - 1u) >> 1u;
                                            if (worse_than(heap[pos], heap[par])) {
                                                std::swap(heap[pos], heap[par]);
                                                pos = par;
                                            } else {
                                                break;
                                            }
                                        }
                                    } else if (worse_than(heap[0], nc)) {
                                        if (heap[0].d2 < min_unseen_d2) min_unseen_d2 = heap[0].d2;
                                        heap[0] = nc;
                                        uint32_t pos = 0;
                                        for (;;) {
                                            const uint32_t l = (pos << 1u) + 1u;
                                            const uint32_t r = l + 1u;
                                            uint32_t w = pos;
                                            if (l < 64u && worse_than(heap[l], heap[w])) w = l;
                                            if (r < 64u && worse_than(heap[r], heap[w])) w = r;
                                            if (w == pos) break;
                                            std::swap(heap[pos], heap[w]);
                                            pos = w;
                                        }
                                    } else {
                                        if (nc.d2 < min_unseen_d2) min_unseen_d2 = nc.d2;
                                    }
                                }
                                cur = nxt;
                            }
                            std::sort(heap, heap + hn, [](const NearCand& a, const NearCand& b) {
                                return (a.d2 < b.d2) || (a.d2 == b.d2 && a.eid < b.eid);
                            });
                            slot->key             = fmc;
                            slot->focus           = view.focus_pos;
                            slot->gen             = engaged_mc_dirty_gen_;
                            slot->count           = hn;
                            slot->unseen_bound_d2 = min_unseen_d2;
                            slot->valid           = true;
                            for (uint32_t i = 0; i < hn; ++i) {
                                slot->ids[i]  = heap[i].idx;
                                slot->d2s[i]  = heap[i].d2;
                                slot->eids[i] = heap[i].eid;
                            }
                        }
                        slot->lru = ++mc_cache_lru_clock_;
                        // Copy candidate indices locally because wake_actor mutates slot->ids in place!
                        uint32_t wake_cands[64]{};
                        const uint32_t cand_n = slot->count;
                        for (uint32_t i = 0; i < cand_n; ++i) wake_cands[i] = slot->ids[i];
                        for (uint32_t i = 0; i < cand_n; ++i) {
                            const uint32_t idx = wake_cands[i];
                            if (mc_probes_rem == 0u || (open_slots == 0u && repl_wakes_rem == 0u)) break;
                            if (idx >= actors_.size() || !actors_[idx].alive || !actors_[idx].in_sleep_list) continue;
                            --mc_probes_rem;
                            if (open_slots > 0u) {
                                wake_actor(idx, tick_num);
                                --open_slots;
                            } else if (repl_wakes_rem > 0u) {
                                const double d = horiz_dist_u(actors_[idx].pos, view.focus_pos);
                                if (any_active_unengaged_hostile_ || d + 0.5 < worst_active_hostile_dist_) {
                                    wake_actor(idx, tick_num);
                                    --repl_wakes_rem;
                                }
                            }
                        }
                    }
                }
                auto probe_mc = [&](int32_t dx_mc, int32_t dz_mc) {
                    if (mc_probes_rem == 0u || (open_slots == 0u && repl_wakes_rem == 0u)) return;
                    const CellKey mk{fmc.cx + dx_mc, fmc.cz + dz_mc, fmc.layer};
                    EngagedMicroCell* mc = engaged_mc_find(mk);
                    if (!mc || mc->head == POP_INVALID_INDEX) return;
                    uint32_t cur = (mc->cursor != POP_INVALID_INDEX) ? mc->cursor : mc->head;
                    uint32_t steps_here = 0;
                    const uint32_t cap_here = std::min(mc->count, mc_probes_rem);
                    bool wrapped = false;
                    while (cur != POP_INVALID_INDEX && steps_here < cap_here &&
                           mc_probes_rem > 0u && (open_slots > 0u || repl_wakes_rem > 0u)) {
                        const uint32_t nxt = actors_[cur].eng_mc_next;
                        ++steps_here;
                        --mc_probes_rem;
                        if (actors_[cur].alive && actors_[cur].in_sleep_list) {
                            if (open_slots > 0u) {
                                wake_actor(cur, tick_num);
                                --open_slots;
                            } else if (repl_wakes_rem > 0u) {
                                const double d = horiz_dist_u(actors_[cur].pos, view.focus_pos);
                                if (any_active_unengaged_hostile_ || d + 0.5 < worst_active_hostile_dist_) {
                                    wake_actor(cur, tick_num);
                                    --repl_wakes_rem;
                                }
                            }
                        }
                        if (nxt != POP_INVALID_INDEX) {
                            cur = nxt;
                        } else if (!wrapped) {
                            wrapped = true;
                            cur = mc->head;
                            if (cur == mc->cursor) break;
                        } else {
                            break;
                        }
                    }
                    if (EngagedMicroCell* mc2 = engaged_mc_find(mk)) {
                        mc2->cursor = cur;
                    }
                };
                if (!handled_center_exact) probe_mc(0, 0);
                for (int32_t r = 1; r <= 4 && mc_probes_rem > 0u && (open_slots > 0u || repl_wakes_rem > 0u); ++r) {
                    for (int32_t d = -r; d <= r; ++d) {
                        probe_mc(d, -r);
                        probe_mc(d,  r);
                    }
                    for (int32_t d = -r + 1; d <= r - 1; ++d) {
                        probe_mc(-r, d);
                        probe_mc( r, d);
                    }
                }
            }

            const size_t start = static_cast<size_t>(engaged_cursor_) % en;
            for (uint32_t step = 0; step < max_probes && step < en; ++step) {
                const uint32_t eidx = engaged_hostiles_[(start + step) % en];
                if (eidx >= actors_.size() || !actors_[eidx].alive || !actors_[eidx].in_sleep_list) continue;
                if (open_slots > 0u) {
                    wake_actor(eidx, tick_num);
                    --open_slots;
                } else if (repl_wakes_rem > 0u) {
                    const double d = horiz_dist_u(actors_[eidx].pos, view.focus_pos);
                    if (any_active_unengaged_hostile_ || d + 0.5 < worst_active_hostile_dist_) {
                        wake_actor(eidx, tick_num);
                        --repl_wakes_rem;
                    }
                }
            }
            engaged_cursor_ = static_cast<uint32_t>((start + std::min<size_t>(max_probes, en)) % en);
        }
    }

    // 4. Wake nearby cells (focus cell first + rotated border-tied r <= 1 with per-kind & per-cell budgets).
    const CellKey focus_cell = cell_of(view.focus_pos, view.focus_layer);
    const bool moved_far = !has_ticked_ || (focus_cell != last_focus_cell_) ||
                           (horiz_dist_u(view.focus_pos, last_scan_pos_) >= static_cast<double>(CELL_UNITS));
    wake_nearby_cells(view, tick_num, moved_far);
    last_focus_cell_ = focus_cell;
    last_scan_pos_ = view.focus_pos;
    has_ticked_ = true;
    ++cell_stripe_;

    // 4b. Bounded retirement sweep for sleeping off-camera ambient actors beyond retire_radius.
    retire_sleeping_ambient(view, tick_num);

    // 5. Hidden frustum-culled ambient spawning (common peds & common traffic; exact footprint clearance).
    run_ambient_spawning(view, tick_num, tick_spawns_);

    // 6. Build bounded evaluation order for active actors only (sleepers never enter here!).
    //    Strict priority tiers:
    //      0 = engaged / promoted HostileCreature
    //      1 = pinned / promoted non-hostile (dialogue, combat, player/owned/hazard vehicle, story)
    //      2 = unengaged HostileCreature (evaluated BEFORE unpinned pedestrians so close threats can preempt)
    //      3 = unpinned Pedestrian / Vehicle / StoryNpc
    if (++eval_gen_ == 0u) eval_gen_ = 1u;
    eval_order_.clear();
    if (eval_order_.capacity() < active_list_.size()) {
        eval_order_.reserve(active_list_.size());
    }
    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (!a.alive) continue;
        uint8_t prio = 3;
        if (a.kind == ActorKind::HostileCreature) {
            if ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u || a.promote_requested) prio = 0;
            else if (a.pin_flags != PIN_NONE) prio = 1;
            else prio = 2;
        } else {
            if (a.pin_flags != PIN_NONE || a.promote_requested) prio = 1;
            else prio = 3;
        }
        eval_order_.push_back(EvalItem{idx, horiz_dist_u(a.pos, view.focus_pos), prio, a.entity_id});
    }
    std::sort(eval_order_.begin(), eval_order_.end(), [](const EvalItem& a, const EvalItem& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        if (a.dist_u != b.dist_u) return a.dist_u < b.dist_u;
        return a.entity_id < b.entity_id;
    });

    eval_decisions_.clear();
    if (eval_decisions_.capacity() < eval_order_.size()) {
        eval_decisions_.reserve(eval_order_.size());
    }

    uint32_t t0_ped = 0, t1_ped = 0, t2_ped = 0;
    uint32_t t0_veh = 0, t1_veh = 0, t2_veh = 0;
    uint32_t t0_hos = 0, t1_hos = 0;
    uint32_t planned_acquires = 0;
    uint32_t planned_non_veh_acquires = 0;

    // Reserve a fair slice (up to 1/3) of the per-tick native acquire throttle for vehicles
    // whenever unslotted vehicles are waiting, so dense pedestrian crowds cannot starve traffic
    // for multiple ticks while strictly keeping total acquires <= max_native_acquires_per_tick.
    uint32_t non_veh_acquire_cap = cfg_.max_native_acquires_per_tick;
    if (cfg_.max_native_acquires_per_tick > 0u) {
        uint32_t veh_need = 0u;
        const uint32_t veh_native_max = allow_t2
            ? (cfg_.max_tier0_vehicles + cfg_.max_tier1_vehicles)
            : cfg_.classic_max_vehicles;
        uint32_t veh_slotted = 0u;
        for (const EvalItem& item : eval_order_) {
            const WorldActor& a = actors_[item.actor_idx];
            if (!a.alive || a.kind != ActorKind::Vehicle || a.layer != view.focus_layer) continue;
            const bool hs = a.fixed_native || (a.slot_handle.valid() && resolve_slot(a.slot_handle) != nullptr);
            if (hs) {
                ++veh_slotted;
            } else if (a.pin_flags == PIN_NONE && !a.promote_requested && item.dist_u <= t1_u + hyst_u) {
                ++veh_need;
            }
        }
        const uint32_t veh_room = (veh_native_max > veh_slotted) ? (veh_native_max - veh_slotted) : 0u;
        const uint32_t veh_want = std::min(veh_need, veh_room);
        const uint32_t veh_reserve = std::min(veh_want, std::max<uint32_t>(1u, cfg_.max_native_acquires_per_tick / 3u));
        non_veh_acquire_cap = cfg_.max_native_acquires_per_tick - veh_reserve;
    }

    // Pass 6A (Decide): choose winners and losers with ZERO bridge acquisitions.
    for (const EvalItem& item : eval_order_) {
        const WorldActor& a = actors_[item.actor_idx];
        EvalDecision dec{};
        if (!a.alive) {
            dec.action = 2;
            dec.desired = SimTier::Tier3;
            eval_decisions_.push_back(dec);
            continue;
        }
        const bool pinned = (a.pin_flags != PIN_NONE);
        const bool wrong_layer = (a.layer != view.focus_layer);
        const SimTier prev_tier = a.tier;
        const double d = item.dist_u;

        // Ambient hysteresis retirement: off-camera unpinned actors beyond retire_radius retire immediately.
        if (a.ambient && !pinned && !a.promote_requested && d > retire_u) {
            const bool occluded = view.is_occluded &&
                                  view.is_occluded(view.eye_pos, a.pos, view.occlusion_ctx);
            if (!view.in_frustum(a.pos, 512.0f) || occluded) {
                dec.action = 1;
                dec.desired = SimTier::Tier3;
                eval_decisions_.push_back(dec);
                continue;
            }
        }

        // Unpinned actors on inactive layers deactivate and sleep immediately.
        if (wrong_layer && !pinned && !a.promote_requested) {
            dec.action = 2;
            dec.desired = SimTier::Tier3;
            eval_decisions_.push_back(dec);
            continue;
        }

        // Compute desired LOD tier with outward demotion hysteresis.
        SimTier desired = SimTier::Tier3;
        if (a.kind == ActorKind::HostileCreature) {
            const bool want_t0 = (d <= t0_u) || (prev_tier == SimTier::Tier0 && d <= t0_u + hyst_u) ||
                                 pinned || a.promote_requested;
            const bool want_t1 = (d <= t1_u) || (prev_tier == SimTier::Tier1 && d <= t1_u + hyst_u) ||
                                 pinned || a.promote_requested;
            desired = admit_hostile_tier(want_t0, want_t1, t0_hos, t1_hos);
            if (desired == SimTier::Tier0) ++t0_hos;
            else if (desired == SimTier::Tier1) ++t1_hos;
        } else {
            if (pinned || a.promote_requested) {
                desired = SimTier::Tier0;
            } else if (d <= t0_u || (prev_tier == SimTier::Tier0 && d <= t0_u + hyst_u)) {
                desired = SimTier::Tier0;
            } else if (d <= t1_u || (prev_tier == SimTier::Tier1 && d <= t1_u + hyst_u)) {
                desired = SimTier::Tier1;
            } else if (allow_t2 && (d <= t2_u || (prev_tier == SimTier::Tier2 && d <= t2_u + hyst_u))) {
                desired = SimTier::Tier2;
            } else {
                desired = SimTier::Tier3;
            }

            const bool has_slot = a.fixed_native ||
                                  (a.slot_handle.valid() && resolve_slot(a.slot_handle) != nullptr);
            const bool throttle_blocked = (!has_slot && !pinned && !a.promote_requested &&
                                           cfg_.max_native_acquires_per_tick > 0 &&
                                           (planned_acquires >= cfg_.max_native_acquires_per_tick ||
                                            (a.kind != ActorKind::Vehicle && planned_non_veh_acquires >= non_veh_acquire_cap)));

            if (a.kind == ActorKind::Pedestrian) {
                if (pinned) {
                    desired = (t0_ped < (allow_t2 ? cfg_.max_tier0_peds : cfg_.classic_max_peds))
                            ? SimTier::Tier0 : SimTier::Tier1;
                } else {
                    const uint32_t max_t0 = allow_t2 ? cfg_.max_tier0_peds : cfg_.classic_max_peds;
                    const uint32_t max_t1 = allow_t2 ? cfg_.max_tier1_peds
                                                     : (cfg_.classic_max_peds > t0_ped ? cfg_.classic_max_peds - t0_ped : 0u);
                    if (throttle_blocked && (desired == SimTier::Tier0 || desired == SimTier::Tier1)) {
                        desired = allow_t2 ? SimTier::Tier2 : SimTier::Tier3;
                    }
                    if (desired == SimTier::Tier0 && t0_ped >= max_t0) desired = SimTier::Tier1;
                    if (desired == SimTier::Tier1 && t1_ped >= max_t1) desired = allow_t2 ? SimTier::Tier2 : SimTier::Tier3;
                    if (desired == SimTier::Tier2 && t2_ped >= cfg_.max_tier2_peds) desired = SimTier::Tier3;
                }
                if (desired == SimTier::Tier0) { ++t0_ped; if (!has_slot && !pinned && !a.promote_requested) { ++planned_acquires; ++planned_non_veh_acquires; } }
                else if (desired == SimTier::Tier1) { ++t1_ped; if (!has_slot && !pinned && !a.promote_requested) { ++planned_acquires; ++planned_non_veh_acquires; } }
                else if (desired == SimTier::Tier2) ++t2_ped;
            } else if (a.kind == ActorKind::Vehicle) {
                if (pinned) {
                    desired = (t0_veh < (allow_t2 ? cfg_.max_tier0_vehicles : cfg_.classic_max_vehicles))
                            ? SimTier::Tier0 : SimTier::Tier1;
                } else {
                    const uint32_t max_t0 = allow_t2 ? cfg_.max_tier0_vehicles : cfg_.classic_max_vehicles;
                    const uint32_t max_t1 = allow_t2 ? cfg_.max_tier1_vehicles
                                                     : (cfg_.classic_max_vehicles > t0_veh ? cfg_.classic_max_vehicles - t0_veh : 0u);
                    if (throttle_blocked && (desired == SimTier::Tier0 || desired == SimTier::Tier1)) {
                        desired = allow_t2 ? SimTier::Tier2 : SimTier::Tier3;
                    }
                    if (desired == SimTier::Tier0 && t0_veh >= max_t0) desired = SimTier::Tier1;
                    if (desired == SimTier::Tier1 && t1_veh >= max_t1) desired = allow_t2 ? SimTier::Tier2 : SimTier::Tier3;
                    if (desired == SimTier::Tier2 && t2_veh >= cfg_.max_tier2_vehicles) desired = SimTier::Tier3;
                }
                if (desired == SimTier::Tier0) { ++t0_veh; if (!has_slot && !pinned && !a.promote_requested) ++planned_acquires; }
                else if (desired == SimTier::Tier1) { ++t1_veh; if (!has_slot && !pinned && !a.promote_requested) ++planned_acquires; }
                else if (desired == SimTier::Tier2) ++t2_veh;
            }
        }
        dec.action = 0;
        dec.desired = desired;
        eval_decisions_.push_back(dec);
    }

    auto release_or_defer_actor_slot = [&](WorldActor& a) {
        if (!a.slot_handle.valid()) return;
        const SlotHandle h = a.slot_handle;
        const PooledSlot* ps = resolve_slot(h);
        if (!ps) {
            a.slot_handle = SlotHandle{};
            return;
        }
        if (cfg_.max_native_releases_per_tick == 0 ||
            tick_native_releases_ < cfg_.max_native_releases_per_tick) {
            if (release_slot_internal(h.slot)) {
                ++tick_native_releases_;
            }
            a.slot_handle = SlotHandle{};
        } else {
            detach_slot_for_deferred_release(h.slot);
            a.slot_handle = SlotHandle{};
        }
    };

    // Pass 6B (Quiesce losers): synchronously quiesce ALL retiring, wrong-layer, and demoted actors
    // (including fixed hostile losers!) BEFORE any replacement acquires a native slot so mixed
    // fixed->pooled replacements activate on the same tick and bridge peak stays <= 64!
    for (size_t ei = 0; ei < eval_order_.size(); ++ei) {
        const EvalItem& item = eval_order_[ei];
        const EvalDecision& dec = eval_decisions_[ei];
        WorldActor& a = actors_[item.actor_idx];
        if (!a.alive) continue;
        if (dec.action == 1) {
            release_or_defer_actor_slot(a);
            a.tier = SimTier::Tier3;
            retire_scratch_.push_back(item.actor_idx);
            continue;
        }
        if (dec.action == 2) {
            release_or_defer_actor_slot(a);
            a.tier = SimTier::Tier3;
            sleep_scratch_.push_back(item.actor_idx);
            continue;
        }
        if (dec.desired != SimTier::Tier0 && dec.desired != SimTier::Tier1) {
            if (!a.fixed_native) {
                release_or_defer_actor_slot(a);
            } else if (a.kind == ActorKind::HostileCreature) {
                // Immediately release losing fixed hostile's active claim so pooled replacements admit same-tick!
                a.tier = SimTier::Tier3;
            }
        }
    }

    // Snapshot common tick-start vehicle arbitration state before Pass 6C steps any vehicle
    // sequentially so corridor entry decisions are strictly order-independent and anti-symmetric.
    if (!routes_.empty() && active_kind_count_[static_cast<size_t>(ActorKind::Vehicle)] > 0u) {
        for (uint32_t aidx : active_list_) {
            if (aidx >= actors_.size()) continue;
            WorldActor& va = actors_[aidx];
            if (!va.alive || va.kind != ActorKind::Vehicle) continue;
            va.tick_start_wait_ticks = va.wait_ticks;
            va.tick_start_deadlock_go = va.deadlock_go_ticks;
            va.tick_start_yielding = (va.yield_reverse_ticks > 0u || va.yield_for_entity != INVALID_ID);
            va.tick_start_moving = (va.cur_speed_u >= 4.0f);
            va.tick_start_corridor_hold = va.corridor_hold;
        }
    }

    // Pass 6C (Activate winners & advance routes): stamp last_eval_gen per winner so preemption
    // only ever evicts lower-priority actors not yet processed in Pass 6C! Track committed Tier 2
    // counts from 0 so closer actors falling back under acquire throttles keep Tier 2 priority over farther ones.
    uint32_t acc_t2_ped = 0;
    uint32_t acc_t2_veh = 0;
    for (size_t ei = 0; ei < eval_order_.size(); ++ei) {
        const EvalItem& item = eval_order_[ei];
        const EvalDecision& dec = eval_decisions_[ei];
        if (dec.action != 0) continue;
        WorldActor& a = actors_[item.actor_idx];
        if (!a.alive) continue;
        a.last_eval_gen = eval_gen_;

        const bool pinned = (a.pin_flags != PIN_NONE);
        const bool is_hazard = (a.pin_flags & PIN_VEHICLE_HAZARD) != 0u;
        const SimTier prev_tier = a.tier;
        const double d = item.dist_u;
        SimTier desired = dec.desired;

        if (desired == SimTier::Tier2) {
            if (a.kind == ActorKind::Pedestrian) {
                if (acc_t2_ped < cfg_.max_tier2_peds) ++acc_t2_ped;
                else desired = SimTier::Tier3;
            } else if (a.kind == ActorKind::Vehicle) {
                if (acc_t2_veh < cfg_.max_tier2_vehicles) ++acc_t2_veh;
                else desired = SimTier::Tier3;
            }
        }

        // Advance route BEFORE native slot acquisition so Tier 2 -> Tier 0 promotion hands
        // the exact current-tick pose, yaw, clip_id, and anim_phase to bridge->on_acquire!
        bool stepped_pre_acquire = false;
        if ((desired == SimTier::Tier0 || desired == SimTier::Tier1) &&
            (prev_tier != desired || desired == SimTier::Tier0)) {
            step_actor_route(a, item.actor_idx, tick_num);
            stepped_pre_acquire = true;
        }

        // Acquire native TR1 item slot for non-fixed winners.
        if (!a.fixed_native && (desired == SimTier::Tier0 || desired == SimTier::Tier1)) {
            if (!a.slot_handle.valid() || resolve_slot(a.slot_handle) == nullptr) {
                const bool bypass_throttle = pinned || a.promote_requested ||
                                             (a.kind == ActorKind::HostileCreature && desired == SimTier::Tier0);
                const bool acquire_allowed = bypass_throttle ||
                                             remaining_native_acquires_this_tick() > 0u;
                SlotHandle h{};
                if (acquire_allowed) {
                    h = acquire_slot_internal(a.pool_kind, a.entity_id, item.actor_idx, a.object_id,
                                              a.pos, a.yaw_rad, a.clip_id, a.phase,
                                              bypass_throttle, &view, d);
                    if (!h.valid() && a.kind == ActorKind::HostileCreature) {
                        // Preempt a strictly lower-priority incumbent hostile or farthest unpinned
                        // pedestrian (falling back smoothly to Tier 2 HD crowd) so threats never starve!
                        const bool req_eng = ((a.pin_flags & PIN_HOSTILE_ENGAGED) != 0u) || a.promote_requested;
                        const bool req_near_t0 = (desired == SimTier::Tier0);
                        const int preempt = find_hostile_preempt_slot(a.pool_kind, req_eng, req_near_t0, d, &view);
                        if (preempt >= 0) {
                            if (release_slot_internal(static_cast<uint16_t>(preempt))) {
                                ++tick_native_releases_;
                            }
                            h = acquire_slot_internal(a.pool_kind, a.entity_id, item.actor_idx, a.object_id,
                                                      a.pos, a.yaw_rad, a.clip_id, a.phase,
                                                      false, &view, d);
                        }
                    }
                    if (h.valid()) {
                        a.slot_handle = h;
                    }
                }
                if (!h.valid()) {
                    // Graceful fallback under pool exhaustion or per-tick bridge throttle.
                    if (allow_t2 && a.kind == ActorKind::Pedestrian && acc_t2_ped < cfg_.max_tier2_peds) {
                        desired = SimTier::Tier2;
                        ++acc_t2_ped;
                    } else if (allow_t2 && a.kind == ActorKind::Vehicle && acc_t2_veh < cfg_.max_tier2_vehicles) {
                        desired = SimTier::Tier2;
                        ++acc_t2_veh;
                    } else if (!is_hazard) {
                        desired = SimTier::Tier3;
                    }
                }
            }
        }

        if ((prev_tier == SimTier::Tier2 || prev_tier == SimTier::Tier3) &&
            (desired == SimTier::Tier0 || desired == SimTier::Tier1)) {
            ++tick_promotes_;
        } else if ((prev_tier == SimTier::Tier0 || prev_tier == SimTier::Tier1) &&
                   (desired == SimTier::Tier2 || desired == SimTier::Tier3)) {
            ++tick_demotes_;
        }

        a.tier = desired;
        a.promote_requested = false;

        if (desired == SimTier::Tier3 && !is_hazard) {
            sleep_scratch_.push_back(item.actor_idx);
            continue;
        }

        // Staggered route evaluation (skipped whenever route is suspended by player/dialogue/combat/hazard!).
        // Active vehicles always step every tick (30 Hz) so conflict-aware braking, queueing, and yielding
        // never jump across staggered multi-tick intervals!
        bool step_now = stepped_pre_acquire || (a.kind == ActorKind::Vehicle);
        if (!step_now) {
            if (desired == SimTier::Tier0) {
                step_now = true;
            } else if (desired == SimTier::Tier1) {
                const uint32_t per = cfg_.tier1_stagger_ticks > 0 ? cfg_.tier1_stagger_ticks : 1;
                step_now = (((tick_num + a.entity_id) % per) == 0) || (prev_tier != SimTier::Tier1);
            } else if (desired == SimTier::Tier2) {
                const uint32_t per = cfg_.tier2_stagger_ticks > 0 ? cfg_.tier2_stagger_ticks : 1;
                step_now = (((tick_num + a.entity_id) % per) == 0) || (prev_tier != SimTier::Tier2);
            }
        }

        if (step_now) {
            if (!stepped_pre_acquire) {
                step_actor_route(a, item.actor_idx, tick_num);
            }
            if (a.grid_node != GRID_INVALID_NODE) {
                if (a.half_x != a.half_z) {
                    int32_t rhx = a.half_x, rhz = a.half_z;
                    oriented_aabb_extents(a.half_x, a.half_z, a.yaw_rad, rhx, rhz);
                    grid_.update(a.grid_node, a.pos, rhx, a.half_y, rhz);
                } else {
                    grid_.move(a.grid_node, a.pos);
                }
            } else {
                link_actor_grid(a, item.actor_idx);
            }
            ++tick_updated_;
        }
    }

    // 6D. Detect and break any directed traffic standstill cycles (never touching legitimate queues
    //     behind parked obstacles; zero heap allocations).
    resolve_vehicle_deadlocks(view, tick_num);

    // 7. Apply deferred sleeping and ambient retirements safely after iteration.
    for (uint32_t idx : sleep_scratch_) {
        if (idx < actors_.size() && actors_[idx].alive) {
            sleep_actor(idx);
        }
    }
    for (uint32_t idx : retire_scratch_) {
        if (idx < actors_.size() && actors_[idx].alive) {
            const EntityId eid = actors_[idx].entity_id;
            if (unregister_actor(eid)) {
                ++tick_retires_;
                retired_notify_.push_back(eid);
            }
        }
    }

    // 8. Recompute farthest active distances for bounded sleeper & oversubscribed-engaged replacement probes.
    for (size_t k = 0; k < POP_ACTOR_KIND_COUNT; ++k) worst_admitted_dist_[k] = 0.0;
    worst_active_hostile_dist_ = 0.0;
    any_active_unengaged_hostile_ = false;
    for (uint32_t idx : active_list_) {
        const WorldActor& a = actors_[idx];
        if (!a.alive) continue;
        const double d = horiz_dist_u(a.pos, view.focus_pos);
        if (a.kind == ActorKind::HostileCreature) {
            if (d > worst_active_hostile_dist_) worst_active_hostile_dist_ = d;
            if ((a.pin_flags & PIN_HOSTILE_ENGAGED) == 0u && !a.promote_requested) {
                any_active_unengaged_hostile_ = true;
            }
        }
        if (a.pin_flags != PIN_NONE) continue;
        const size_t ki = static_cast<size_t>(a.kind);
        if (d > worst_admitted_dist_[ki]) worst_admitted_dist_[ki] = d;
    }

    // 8.5 Pre-publish routed pedestrian-vehicle clearance pass: guarantees no routed pedestrian
    //     (including Tier 1/2 staggered non-step ticks and tick-1 initial poses on narrow sidewalks)
    //     is ever published inside an active vehicle's 2D OBB. Externally posed actors untouched!
    resolve_pedestrian_vehicle_clearance();

    // 9. Publish immutable PopulationSnapshot.
    --mut_depth_;
    rebuild_snapshot(tick_num);

    // 10. Deliver deferred retirement notifications after active_list_ and snapshot are completely coherent.
    if (retired_fn_) {
        for (EntityId eid : retired_notify_) {
            retired_fn_(eid, retired_ctx_);
        }
    }
}

PopulationManager& population_manager() {
    static PopulationManager* const kMgr = new PopulationManager();
    return *kMgr;
}

const SpatialGrid& population_grid() {
    return population_manager().grid();
}

const PopulationSnapshot& population_snapshot() {
    return population_manager().snapshot();
}

}  // namespace scale
}  // namespace trmod
