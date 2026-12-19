// GTA-style Population Manager, single-owner native TR1 item-slot pooler,
// Simulation LOD tiers (0..3) with bounded per-area admission, analytical route catch-up,
// approaching-route wake scheduling, min-heap due events, and immutable PopulationSnapshot
// (docs/ENGINE_SCALE.md Sections 3.2, 3.4, 3.5).
//
// Pure C++ offline core with zero Win32/game dependencies; safe to include alongside <windows.h>.
#pragma once
#include "spatial_grid.h"
#include "world_types.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod {
namespace scale {

// Hard engine and builder safety limits (docs/ENGINE_SCALE.md Section 3.2 & vreview #1/#2).
constexpr int16_t  POP_LARA_ITEM            = 0;     // Lara (item 0) - NEVER pooled or overwritten
constexpr int16_t  POP_FIXED_BIKE_ITEM      = 83;    // approved fixed resident motorbike
constexpr int16_t  POP_MAX_RESIDENT_ITEMS   = 255;   // < 256 builder & .sav ceiling (0..254)
constexpr int16_t  POP_CINEMA_FIRST_ITEM    = 253;   // inn_pat (cinema.py) - NEVER touched
constexpr int16_t  POP_CINEMA_LAST_ITEM     = 254;   // inn_alf (cinema.py) - NEVER touched
constexpr int16_t  POP_TRAFFIC_FIRST_ITEM   = 84;    // approved Westborough traffic carriers 84..129
constexpr int16_t  POP_TRAFFIC_LAST_ITEM    = 129;
constexpr int16_t  POP_FIXED_CAR_ITEM       = 239;   // approved fixed resident Moorland 90
constexpr int16_t  POP_FIXED_CYCLE_ITEM     = 240;   // approved fixed resident bicycle
constexpr int16_t  POP_DRIVER_FIRST_ITEM    = 241;   // Westborough driver handover items 241..248
constexpr int16_t  POP_DRIVER_LAST_ITEM     = 248;
constexpr int16_t  POP_MAX_OBJECT_ID        = 189;   // 0..189; 190 is ALPHABET font
constexpr uint16_t POP_MAX_AMBIENT_SLOTS    = 160;   // <= 160 ambient pooled carriers out of < 256
constexpr uint16_t POP_MAX_HOSTILE_ACTIVE   = 64;    // matches ai_scale.h 64-slot hostile AI cap
constexpr uint32_t POP_MAX_TIER2_PEDS       = 512;   // hard engine cap bounding raised-cap single-cell crowd pressure
constexpr uint32_t POP_MAX_TIER2_VEHICLES   = 64;    // hard engine cap bounding Tier 2 crowd vehicles
constexpr int16_t  POP_DRIVER_OBJ_ALT_A     = 7;     // CAB2 driver object id (street_traffic.h)
constexpr int16_t  POP_DRIVER_OBJ_ALT_B     = 148;   // CAB2 driver object id (street_traffic.h)
constexpr float    POP_MIN_CARRIER_EVICT_BLOCKS = 90.0f; // VEHICLES.md Section 2.2 minimum off-camera carrier steal distance

constexpr uint32_t POP_INVALID_INDEX        = 0xFFFFFFFFu;
constexpr uint32_t POP_INVALID_ROUTE        = 0xFFFFFFFFu;

enum class ActorKind : uint8_t {
    Pedestrian      = 0,
    Vehicle         = 1,
    HostileCreature = 2,
    StoryNpc        = 3,
    Count           = 4,
};

constexpr size_t POP_ACTOR_KIND_COUNT = static_cast<size_t>(ActorKind::Count);

enum class SlotPoolKind : uint8_t {
    Pedestrian     = 0,
    Vehicle        = 1,
    DriverHandover = 2,
    StorySpare     = 3,
    Count          = 4,
};

constexpr size_t POP_SLOT_POOL_COUNT = static_cast<size_t>(SlotPoolKind::Count);

enum class SimTier : uint8_t {
    Tier0 = 0,  // 30 Hz full near / combat / pinned / interacting
    Tier1 = 1,  // 10 Hz staggered mid-range native or crowd
    Tier2 = 2,  // 3-5 Hz staggered far HD GPU-instanced crowd (0 TR1 slots; skipped in Classic/rock=0)
    Tier3 = 3,  // 0 Hz sleeping (analytical catch-up on wake; excluded from SpatialGrid)
};

enum class RouteMode : uint8_t {
    Stationary = 0,
    Loop       = 1,  // last waypoint wraps back to first
    Back       = 2,  // ping-pong: 0 -> N-1 -> 0
};

// Explicit actor pin bitmask: prevents ambient retirement and slot eviction.
constexpr uint32_t PIN_NONE             = 0u;
constexpr uint32_t PIN_STORY_NPC        = 1u << 0;
constexpr uint32_t PIN_DIALOGUE         = 1u << 1;
constexpr uint32_t PIN_COMBAT_SPAR      = 1u << 2;
constexpr uint32_t PIN_WITNESS          = 1u << 3;
constexpr uint32_t PIN_PLAYER_VEHICLE   = 1u << 4;
constexpr uint32_t PIN_OWNED_VEHICLE    = 1u << 5;
constexpr uint32_t PIN_VEHICLE_HAZARD   = 1u << 6;
constexpr uint32_t PIN_HOSTILE_ENGAGED  = 1u << 7;
constexpr uint32_t PIN_DRIVER_HANDOVER  = 1u << 8;

constexpr uint32_t PIN_SUSPENDS_ROUTE_MASK =
    PIN_DIALOGUE | PIN_COMBAT_SPAR | PIN_PLAYER_VEHICLE | PIN_VEHICLE_HAZARD | PIN_DRIVER_HANDOVER;

// Lamp state bitmask exposed in PopulationSnapshot::NativeItemView for home_night/home_rain.
constexpr uint8_t LAMP_FLAG_HEADLIGHT   = 1u << 0;
constexpr uint8_t LAMP_FLAG_HIGH_BEAM   = 1u << 1;
constexpr uint8_t LAMP_FLAG_BRAKE       = 1u << 2;
constexpr uint8_t LAMP_FLAG_REVERSE     = 1u << 3;
constexpr uint8_t LAMP_FLAG_HAZARD      = 1u << 4;

// Role of a vehicle registered into the population core (externally owned vehicles from
// VehicleRegistry register with their stable external_id + external_gen and role; the
// population core never owns bays, garages, one-off persistence, or wreck/recovery state).
enum class VehicleRoleKind : uint8_t {
    None          = 0,  // non-vehicle actor
    Traffic       = 1,  // ambient traffic patrol; carrier_evictable=true (>90b off-camera), ambient-retirable
    ParkedCommon  = 2,  // parked common vehicle; NEVER carrier-evictable
    PlayerDriven  = 3,  // player-driven vehicle; pinned, route suspended, NEVER evicted or retired
    OwnedOrOneOff = 4,  // owned/one-off vehicle from VehicleRegistry; ALWAYS pinned, NEVER evicted or retired
    FixedResident = 5,  // fixed resident vehicle (83, 239, 240); NEVER evicted or retired
};

// Single-level native item ownership classification (prevents any duplicate item claims).
enum class ItemOwnerKind : uint8_t {
    Free            = 0,
    ProtectedLara   = 1,
    ProtectedCinema = 2,
    PooledCarrier   = 3,
    FixedResident   = 4,
    ExternalVehicle = 5,  // reserved externally via IItemReservationBackend (VehicleRegistry)
};

struct ItemOwnerRecord {
    ItemOwnerKind kind         = ItemOwnerKind::Free;
    EntityId      owner_id     = INVALID_ID;
    uint16_t      pool_slot    = INVALID_SLOT;
    uint32_t      external_id  = 0;
    uint32_t      external_gen = 0;
};

// Calibrated defaults from Phase 1 measurements + documented assumptions for unmeasured scenes
// (driving, dense crowd, combat). Every threshold is configurable here.
struct PopulationConfig {
    bool     enabled                     = true;   // mirrors [scale] enabled
    bool     classic_mode                = false;  // Classic graphics skips Tier 2
    bool     rock_enabled                = true;   // [rock] enabled=0 skips Tier 2
    bool     external_vehicles_only      = false;  // true = refuse local/ambient vehicle creation (VehicleRegistry owns all cars)

    // LOD tier radii (blocks) & demotion hysteresis margin
    float    tier0_radius_blocks         = 8.0f;
    float    tier1_radius_blocks         = 18.0f;
    float    tier2_radius_blocks         = 48.0f;
    float    tier_hysteresis_blocks      = 2.0f;

    // Ambient spawn ring, hysteresis retirement, and carrier-steal safety distance (blocks)
    float    spawn_min_blocks            = 18.0f;
    float    spawn_max_blocks            = 36.0f;
    float    retire_radius_blocks        = 42.0f;
    float    carrier_evict_min_blocks    = 90.0f;  // VEHICLES.md Section 2.2 off-camera steal distance
    float    spawn_lead_ticks            = 18.0f;  // forward travel lead for fast driving (310 u/t)

    // Per-tick creation and native bridge throttles (prevents single-tick spikes)
    uint32_t max_ped_spawns_per_tick     = 4;
    uint32_t max_vehicle_spawns_per_tick = 2;
    uint32_t max_native_acquires_per_tick = 16;    // 0 = unlimited; pinned/interaction bypass
    uint32_t max_native_releases_per_tick = 16;    // 0 = unlimited; unsafe invalidations stay immediate

    // Per-tier active population caps (docs/ENGINE_SCALE.md Section 3.4 & 3.5)
    uint32_t max_tier0_peds              = 48;
    uint32_t max_tier0_vehicles          = 12;
    uint32_t max_tier0_hostiles          = 32;
    uint32_t max_tier1_peds              = 64;
    uint32_t max_tier1_vehicles          = 24;
    uint32_t max_tier1_hostiles          = 32;
    uint32_t max_active_hostiles         = POP_MAX_HOSTILE_ACTIVE;  // hard shared cap (20..64)
    uint32_t max_tier2_peds              = 288;
    uint32_t max_tier2_vehicles          = 32;

    // Bounded sleeper wake probe budget per tick (keeps 20,000 actors in one cell strictly O(1))
    uint32_t max_sleep_probes_per_tick   = 128;

    // Classic / [rock] enabled=0 conservative native caps
    uint32_t classic_max_peds            = 48;
    uint32_t classic_max_vehicles        = 24;

    // Stagger periods in 30 Hz ticks (Tier 1 = 10 Hz, Tier 2 = 5 Hz default)
    uint32_t tier1_stagger_ticks         = 3;
    uint32_t tier2_stagger_ticks         = 6;

    // Minimum ambient lifetime (ticks) before pool pressure may displace a far off-camera actor
    uint32_t min_ambient_lifetime_ticks  = 90;

    // Clearance and stopping-distance checks for hidden spawning (TR units)
    int32_t  ped_clearance_units         = 420;
    int32_t  vehicle_clearance_units     = 960;
    float    vehicle_stop_decel_u        = 6.0f;   // conservative decel (u/tick^2) for v^2/(2a)

    int16_t  holding_room                = 0;      // hidden holding room for released native slots

    bool tier2_allowed() const { return enabled && !classic_mode && rock_enabled; }
};

struct ScaleConfig;

// Build a PopulationConfig calibrated to a resolved ScaleConfig preset and active AI slot capacity.
PopulationConfig make_population_config(const ScaleConfig& sc, bool classic_mode, bool rock_enabled,
                                        int resolved_ai_slots = -1);

// Manifest declaration of one native TR1 item carrier slot.
struct PoolSlotDesc {
    int16_t      native_item    = -1;
    int16_t      orig_object_id = -1;
    SlotPoolKind kind           = SlotPoolKind::Pedestrian;
};

// Manifest-approved native TR1 item-slot pool (enforces <= 160 ambient slots, < 256 items,
// no duplicates, excludes Lara item 0, cinema guests 253..254, and driver items in vehicle pool).
struct PoolManifest {
    std::vector<PoolSlotDesc> slots;
    int16_t holding_room     = 0;
    int16_t level_item_count = POP_MAX_RESIDENT_ITEMS;  // <= 255 placed level items

    bool add_slot(int16_t native_item, SlotPoolKind kind, int16_t orig_object_id = -1);
    bool add_range(int16_t first_item, int16_t last_item_inclusive, SlotPoolKind kind,
                   int16_t orig_object_id = -1);
};

// Build a standard disjoint Westborough manifest (96 ped + 46 vehicle [84..129] + 8 driver [241..248]
// + 8 story spare [144..151] = 158 <= 160 slots). Preserves Lara (0), fixed vehicles (83, 239, 240),
// 64 disjoint hostile enemy items (152..215), and cinema guests (253..254).
PoolManifest make_default_pool_manifest(int16_t holding_room = 0);

// Strict 6-step native item-slot bridge (invoked in fixed order on every slot release):
//   1. quiesce_callbacks
//   2. clear_runtime_refs
//   3. move_to_holding_room (ItemNewRoom + original object restore)
//   4. unlink_active
//   5. [PopulationManager bumps LocalHandle::gen and releases slot]
//   6. invalidate_draw_cache
struct NativeSlotBridge {
    virtual ~NativeSlotBridge() = default;

    virtual void on_acquire(int16_t native_item, EntityId entity_id,
                            int16_t object_id, WorldPos pos, float yaw_rad,
                            uint16_t clip_id, float phase) {
        (void)native_item; (void)entity_id; (void)object_id;
        (void)pos; (void)yaw_rad; (void)clip_id; (void)phase;
    }
    virtual void quiesce_callbacks(int16_t native_item, EntityId entity_id) {
        (void)native_item; (void)entity_id;
    }
    virtual void clear_runtime_refs(int16_t native_item, EntityId entity_id) {
        (void)native_item; (void)entity_id;
    }
    virtual void move_to_holding_room(int16_t native_item, int16_t holding_room,
                                      int16_t restore_object_id) {
        (void)native_item; (void)holding_room; (void)restore_object_id;
    }
    virtual void unlink_active(int16_t native_item) {
        (void)native_item;
    }
    virtual void invalidate_draw_cache(int16_t native_item) {
        (void)native_item;
    }
};

// External vehicle full-state restore payload (used privately by ScopedVehicleRegistryBinding
// for atomic snapshot restoration and rollback across surviving and sleeping actors).
struct ExternalVehicleRestoreState {
    VehicleRoleKind role                   = VehicleRoleKind::Traffic;
    int16_t         layer                  = 0;
    int32_t         half_x                 = 410;
    int32_t         half_y                 = 380;
    int32_t         half_z                 = 910;
    uint32_t        route_id               = POP_INVALID_ROUTE;
    double          route_phase            = 0.0;
    WorldPos        pos{};
    float           yaw_rad                = 0.0f;
    float           vx                     = 0.0f;
    float           vy                     = 0.0f;
    float           vz                     = 0.0f;
    float           cur_speed_u            = 0.0f;
    float           lateral_offset_u       = 0.0f;
    bool            speed_init             = false;
    uint32_t        pin_flags              = PIN_NONE;
    bool            manual_route_suspended = false;
    uint16_t        wait_ticks             = 0;
    uint16_t        yield_reverse_ticks    = 0;
    uint16_t        deadlock_go_ticks      = 0;
    bool            wait_blocked_static    = false;
    bool            wait_blocked_same_dir  = false;
    EntityId        yield_for_entity       = INVALID_ID;
    double          progress_anchor_phase  = 0.0;
    uint16_t        no_progress_ticks      = 0;
    bool            activate_now           = false;
    SimTier         target_tier            = SimTier::Tier3;
};

using OcclusionFn    = bool (*)(WorldPos eye, WorldPos target, void* ctx);
using ActorRetiredFn = void (*)(EntityId entity_id, void* ctx);
struct CameraView;
struct AmbientSpawnSite;
class PopulationManager;
class ScopedVehicleRegistryBinding;
template <typename Owner>
class PopulationVehicleCoordinatorT;

// Camera & player motion state passed to PopulationManager::tick().
struct CameraView {
    WorldPos    focus_pos{};             // player/Lara global 64-bit position
    WorldPos    eye_pos{};               // camera global 64-bit position
    WorldPos    velocity{};              // player velocity (units/tick) for forward spawn lead
    int16_t     focus_layer    = 0;
    float       forward_x      = 0.0f;   // unit XZ camera forward vector
    float       forward_z      = 1.0f;
    float       cos_half_fov   = 0.50f;  // cos(60 deg) generous horizontal frustum guard
    OcclusionFn is_occluded    = nullptr;
    void*       occlusion_ctx  = nullptr;

    bool in_frustum(WorldPos target, float pad_units = 512.0f) const;
};

struct RouteWaypoint {
    WorldPos pos{};
    uint32_t wait_ticks   = 0;
    float    face_yaw_rad = 0.0f;
    bool     has_face_yaw = false;
};

struct RouteSample {
    WorldPos pos{};
    float    yaw_rad    = 0.0f;
    float    vx         = 0.0f;
    float    vz         = 0.0f;
    float    anim_phase = 0.0f;
    uint16_t clip_id    = 0;
    bool     moving     = false;
};

// Waypoint/lane route with O(1) period modulo and O(log M) analytical evaluation.
struct ActorRoute {
    RouteMode                  mode                  = RouteMode::Loop;
    float                      speed_u_per_tick      = 32.0f;
    uint16_t                   walk_clip_id          = 1;
    uint16_t                   idle_clip_id          = 0;
    float                      anim_cycles_per_block = 0.5f;
    std::vector<RouteWaypoint> waypoints;

    struct Segment {
        WorldPos from{};
        WorldPos to{};
        double   t_start          = 0.0;
        double   t_end            = 0.0;
        double   dx               = 0.0;
        double   dy               = 0.0;
        double   dz               = 0.0;
        double   inv_dur          = 0.0;
        double   horiz_len_blocks = 0.0;
        float    vx               = 0.0f;
        float    vz               = 0.0f;
        float    yaw_rad          = 0.0f;
        bool     is_wait          = false;
    };
    std::vector<Segment> segments;
    double               total_period_ticks = 0.0;
    WorldPos             bounds_min{};
    WorldPos             bounds_max{};
    bool                 has_motion         = false;

    void compile();
    RouteSample evaluate(double phase_ticks) const;
    // Returns ticks from `phase_ticks` until the route crosses out of `cur_cell` (0 = stays in cell).
    double ticks_to_cell_exit(double phase_ticks, CellKey cur_cell) const;
};

struct ActorSpawnDesc {
    EntityId     entity_id        = INVALID_ID;
    ActorKind    kind             = ActorKind::Pedestrian;
    SlotPoolKind pool_kind        = SlotPoolKind::Pedestrian;
    WorldPos     pos{};
    int16_t      layer            = 0;
    float        yaw_rad          = 0.0f;
    int32_t      half_x           = 160;
    int32_t      half_y           = 380;
    int32_t      half_z           = 160;
    int16_t      object_id        = 0;
    uint16_t     archetype_id     = 0;
    uint16_t     clip_id          = 0;
    float        phase            = 0.0f;
    uint8_t      livery_rgb[3]    = {200, 200, 200};
    uint8_t      accent_rgb[3]    = {200, 200, 200};
    uint8_t      wheel_count      = 0;
    uint8_t      wheel_contacts   = 0;
    uint8_t      lamp_mask        = 0;
    uint8_t      lamp_flicker     = 0;
    uint8_t      lamp_flags       = 0;
    uint32_t     pin_flags        = PIN_NONE;
    uint32_t        route_id          = POP_INVALID_ROUTE;
    double          route_phase       = 0.0;
    uint32_t        external_id       = 0;     // optional external stable id (e.g. VehicleHandle::id)
    uint32_t        external_gen      = 0;     // optional external generation (e.g. VehicleHandle::gen)
    VehicleRoleKind vehicle_role      = VehicleRoleKind::None;
    bool            ambient           = false; // true = eligible for off-camera retirement
    bool            carrier_evictable = true;  // true = eligible Traffic patrol victim (>90b off-camera)
    bool            fixed_native      = false; // true = exclusive fixed_item_index outside ambient pool
    int16_t         fixed_item_index  = -1;
};

struct AmbientSpawnSite {
    uint64_t     site_id          = INVALID_ID;
    ActorKind    kind             = ActorKind::Pedestrian;
    SlotPoolKind pool_kind        = SlotPoolKind::Pedestrian;
    WorldPos     pos{};
    int16_t      layer            = 0;
    float        yaw_rad          = 0.0f;
    float        init_speed_u     = 0.0f;
    int32_t      half_x           = 160;
    int32_t      half_y           = 380;
    int32_t      half_z           = 160;
    int16_t      object_id        = 0;
    uint16_t     archetype_id     = 0;
    uint8_t      livery_rgb[3]    = {200, 200, 200};
    uint8_t      accent_rgb[3]    = {200, 200, 200};
    uint32_t     route_id         = POP_INVALID_ROUTE;
    uint32_t     cooldown_ticks   = 90;
    uint64_t     next_ready_tick  = 0;
    uint64_t     seed             = 1;
    EntityId     live_actor_id    = INVALID_ID;  // prevents duplicate spawns while site actor exists
};

// User min-heap due event for timed quests, rare-car windows, and sleeping schedules.
struct DueEvent {
    uint64_t due_tick  = 0;
    uint64_t seq       = 0;
    EntityId entity_id = INVALID_ID;
    uint32_t tag       = 0;
    uint64_t payload   = 0;
};

// Locked immutable per-tick snapshot exposed to services/fields, vehicles, and world_crowd_gl.inl.
struct PopulationSnapshot {
    struct NativeItemView {
        EntityId   entity_id          = INVALID_ID;
        SlotHandle handle{};
        int16_t    native_item        = -1;
        int16_t    object_id          = -1;
        ActorKind  kind               = ActorKind::Pedestrian;
        SimTier    tier               = SimTier::Tier0;
        WorldPos   pos{};
        float      vx                 = 0.0f;
        float      vy                 = 0.0f;
        float      vz                 = 0.0f;
        float      yaw_rad            = 0.0f;
        float      pitch_rad          = 0.0f;
        float      roll_rad           = 0.0f;
        int32_t    half_x             = 0;
        int32_t    half_y             = 0;
        int32_t    half_z             = 0;
        uint8_t    wheel_count        = 0;
        uint8_t    wheel_contact_mask = 0;  // bits 0..3 grounded wheel contacts
        uint8_t    lamp_working_mask  = 0;  // bits 0..3 fl/fr/rl/rr working lamps
        uint8_t    lamp_flicker_mask  = 0;  // bits 0..3 flickering lamps
        uint8_t    lamp_state_flags   = 0;  // LAMP_FLAG_*
        uint16_t   archetype_id       = 0;
        uint16_t   clip_id            = 0;
        float      phase              = 0.0f;
        uint8_t    livery_rgb[3]      = {200, 200, 200};
        uint8_t    accent_rgb[3]      = {200, 200, 200};
        uint32_t   pin_flags          = PIN_NONE;
    };

    struct CrowdInstance {
        EntityId  entity_id     = INVALID_ID;
        ActorKind kind          = ActorKind::Pedestrian;
        WorldPos  pos{};
        float     yaw           = 0.0f;
        uint16_t  archetype_id  = 0;
        uint16_t  clip_id       = 0;
        float     phase         = 0.0f;
        uint8_t   livery_rgb[3] = {200, 200, 200};
        uint8_t   accent_rgb[3] = {200, 200, 200};
        uint8_t   flags         = 0;
    };

    uint32_t                    epoch                = 0;
    WorldPos                    origin{};
    uint64_t                    tick                 = 0;
    bool                        classic_or_no_rock   = false;

    std::vector<NativeItemView> native_items;
    std::vector<CrowdInstance>  tier2_crowd;

    uint32_t                    tier0_count          = 0;
    uint32_t                    tier1_count          = 0;
    uint32_t                    tier2_count          = 0;
    uint32_t                    tier3_count          = 0;
    uint32_t                    ambient_slots_used   = 0;
    uint32_t                    ambient_slots_cap    = 0;
    uint32_t                    spawns_this_tick     = 0;
    uint32_t                    retires_this_tick    = 0;
    uint32_t                    promotions_this_tick = 0;
    uint32_t                    demotions_this_tick  = 0;
    uint32_t                    due_events_fired     = 0;
    uint32_t                    actors_updated_tick  = 0;
};

struct PooledSlot {
    int16_t      native_item       = -1;
    int16_t      orig_object_id    = -1;
    int16_t      leased_object_id  = -1;
    SlotPoolKind kind              = SlotPoolKind::Pedestrian;
    uint16_t     generation        = 1;
    uint32_t     epoch             = 0;
    EntityId     owner_entity      = INVALID_ID;
    uint32_t     owner_actor       = POP_INVALID_INDEX;
    bool         occupied          = false;
    bool         bridge_active     = false;
    bool         external_pin      = false;
    bool         external_reserved = false;
    bool         pending_release   = false;
};

struct WorldActor {
    EntityId        entity_id         = INVALID_ID;
    uint32_t        external_id       = 0;
    uint32_t        external_gen      = 0;
    ActorKind       kind              = ActorKind::Pedestrian;
    VehicleRoleKind vehicle_role      = VehicleRoleKind::None;
    SlotPoolKind    pool_kind         = SlotPoolKind::Pedestrian;
    SimTier         tier              = SimTier::Tier3;
    WorldPos        pos{};
    int16_t         layer             = 0;
    float           vx                = 0.0f;
    float           vy                = 0.0f;
    float           vz                = 0.0f;
    float           yaw_rad           = 0.0f;
    float           pitch_rad         = 0.0f;
    float           roll_rad          = 0.0f;
    int32_t         half_x            = 160;
    int32_t         half_y            = 380;
    int32_t         half_z            = 160;
    int16_t         object_id         = 0;
    uint16_t        archetype_id      = 0;
    uint16_t        clip_id           = 0;
    float           phase             = 0.0f;
    uint8_t         livery_rgb[3]     = {200, 200, 200};
    uint8_t         accent_rgb[3]     = {200, 200, 200};
    uint8_t         wheel_count       = 0;
    uint8_t         wheel_contacts    = 0;
    uint8_t         lamp_mask         = 0;
    uint8_t         lamp_flicker      = 0;
    uint8_t         lamp_flags        = 0;
    uint32_t        pin_flags         = PIN_NONE;

    uint32_t        route_id          = POP_INVALID_ROUTE;
    double          route_phase       = 0.0;
    float           cur_speed_u       = 0.0f;
    float           lateral_offset_u  = 0.0f;
    uint32_t        blocked_by_actor  = POP_INVALID_INDEX;
    uint16_t        wait_ticks        = 0;
    uint16_t        tick_start_wait_ticks = 0;
    uint16_t        yield_reverse_ticks = 0;
    uint16_t        deadlock_go_ticks = 0;
    uint16_t        tick_start_deadlock_go = 0;
    bool            tick_start_yielding = false;
    bool            tick_start_moving = false;
    bool            corridor_hold = false;
    bool            tick_start_corridor_hold = false;
    EntityId        yield_for_entity  = INVALID_ID;
    EntityId        last_failed_yield_for = INVALID_ID;
    uint16_t        yield_fail_cooldown = 0;
    uint16_t        ped_wait_ticks    = 0;
    uint16_t        ped_claim_ticks   = 0;
    double          progress_anchor_phase = 0.0;
    uint16_t        no_progress_ticks = 0;
    uint8_t         yield_stuck_ticks = 0;
    WorldPos        prev_tick_pos{};
    float           prev_tick_yaw     = 0.0f;
    uint64_t        prev_tick_num     = 0;
    bool            has_prev_tick_pose = false;
    uint64_t        last_sim_tick     = 0;
    uint64_t        spawn_tick        = 0;

    SlotHandle      slot_handle{};
    GridNodeId      grid_node         = GRID_INVALID_NODE;
    uint32_t        source_site_idx   = POP_INVALID_INDEX;
    int16_t         fixed_item_index  = -1;
    bool            fixed_native      = false;
    bool            ambient           = false;
    bool            carrier_evictable = true;
    bool            speed_init        = false;
    bool            wait_blocked_static = false;
    bool            wait_blocked_same_dir = false;
    bool            manual_route_suspended = false;
    bool            route_suspended   = false;
    bool            promote_requested = false;
    bool            alive             = false;

    CellKey         cell{};
    uint32_t        sleep_prev        = POP_INVALID_INDEX;
    uint32_t        sleep_next        = POP_INVALID_INDEX;
    bool            in_sleep_list     = false;
    uint32_t        route_sleep_prev  = POP_INVALID_INDEX;
    uint32_t        route_sleep_next  = POP_INVALID_INDEX;
    bool            in_route_sleep    = false;
    uint32_t        amb_sleep_prev    = POP_INVALID_INDEX;
    uint32_t        amb_sleep_next    = POP_INVALID_INDEX;
    bool            in_amb_sleep      = false;
    CellKey         eng_mc_key{};
    uint32_t        eng_mc_prev       = POP_INVALID_INDEX;
    uint32_t        eng_mc_next       = POP_INVALID_INDEX;
    bool            in_eng_mc         = false;
    uint32_t        active_pos        = POP_INVALID_INDEX;
    uint32_t        engaged_pos       = POP_INVALID_INDEX;
    uint32_t        external_pos      = POP_INVALID_INDEX;
    uint32_t        staged_site_pos   = POP_INVALID_INDEX;
    uint32_t        vehicle_list_pos  = POP_INVALID_INDEX;
    uint32_t        last_eval_gen     = 0;
};

class PopulationManager {
public:
    PopulationManager();

    // Configure pool manifest, LOD config, and optional native-slot bridge.
    // Always advances the monotonic lifetime epoch so prior handles can never alias.
    bool init(const PopulationConfig& cfg, const PoolManifest& manifest,
              NativeSlotBridge* bridge = nullptr);

    // Pre-allocate logical actor, cell directory, bounded active, and event storage.
    void reserve_world(size_t max_actors, size_t max_cells = 4096, size_t max_spawn_sites = 1024);

    // Clear all world actors, routes, spawn sites, due events, release slots, and bump epoch.
    void reset();

    // Release high-water vector allocations on level exit.
    void release_level_storage();

    void set_config(const PopulationConfig& cfg);
    const PopulationConfig& config() const { return cfg_; }
    void set_bridge(NativeSlotBridge* bridge) { bridge_ = bridge; }
    void set_retired_listener(ActorRetiredFn fn, void* ctx) {
        retired_fn_ = fn;
        retired_ctx_ = ctx;
    }

    // Floating-origin rebase: bumps monotonic epoch, updates grid origin, refreshes active slots,
    // releases unpinned external leases, enforces hostile cap, and republishes PopulationSnapshot.
    void on_origin_rebase(WorldPos new_origin, uint32_t new_epoch);

    uint32_t epoch() const { return epoch_; }
    WorldPos origin() const { return origin_; }
    uint64_t current_tick() const { return current_tick_; }

    // Single authoritative native item ownership table (0..254), also backing IItemReservationBackend.
    const ItemOwnerRecord& item_owner(int16_t native_item) const;
    int16_t level_item_count() const { return level_item_count_; }
    bool is_item_protected_for_vehicle(int16_t native_item) const;
    bool reserve_external_vehicle_item(uint32_t external_id, uint32_t external_gen, int16_t native_item);
    bool release_external_vehicle_item(uint32_t external_id, uint32_t external_gen, int16_t native_item);
    bool external_vehicle_owner_of(int16_t native_item, uint32_t& out_id, uint32_t& out_gen) const;
    bool has_external_vehicle_reservations() const;
    EntityId find_entity_by_external_handle(uint32_t external_id, uint32_t external_gen) const;
    void reset_external_vehicle_reservations();

    // Exclusive wired-mode query & explicit snapshot publication.
    // Binding lock, validated registration, and full-state restoration are private to
    // ScopedVehicleRegistryBinding so external callers cannot bypass VehicleRegistry checks.
    bool is_external_vehicle_binding_locked() const { return external_vehicle_binding_locked_; }
    void publish_snapshot_now();

    // Route authoring (compiled once; shared by Tier 0/1/2/3 analytical evaluation).
    uint32_t add_route(const ActorRoute& route);
    const ActorRoute* get_route(uint32_t route_id) const;
    uint32_t route_count() const { return static_cast<uint32_t>(routes_.size()); }

    // Logical actor lifecycle.
    bool register_actor(const ActorSpawnDesc& desc);
    bool unregister_actor(EntityId entity_id);
    WorldActor* find_actor(EntityId entity_id);
    const WorldActor* find_actor(EntityId entity_id) const;

    // Atomic external vehicle role/pose transitions (checked by external_id + external_gen when nonzero;
    // captures current analytical route pose BEFORE suspending/clearing routes).
    bool set_vehicle_role(EntityId entity_id, VehicleRoleKind new_role,
                          uint32_t expected_external_id = 0, uint32_t expected_external_gen = 0,
                          const WorldPos* optional_new_pos = nullptr,
                          int16_t optional_layer = INT16_MIN,
                          float optional_yaw_rad = 0.0f);
    bool set_actor_pose_checked(EntityId entity_id, uint32_t expected_external_id,
                                uint32_t expected_external_gen,
                                WorldPos pos, int16_t layer, float yaw_rad,
                                float vx = 0.0f, float vy = 0.0f, float vz = 0.0f);

    // Pinning, route authority suspension, promotion requests, and synchronized pose/layer edits.
    bool set_pin_flags(EntityId entity_id, uint32_t pin_flags);
    bool add_pin_flags(EntityId entity_id, uint32_t bits);
    bool clear_pin_flags(EntityId entity_id, uint32_t bits);
    bool set_route_suspended(EntityId entity_id, bool suspended);
    bool clear_actor_route(EntityId entity_id);
    bool request_promote(EntityId entity_id);
    bool set_actor_pose(EntityId entity_id, WorldPos pos, float yaw_rad,
                        float vx = 0.0f, float vy = 0.0f, float vz = 0.0f);
    bool set_actor_pose_layer(EntityId entity_id, WorldPos pos, int16_t layer, float yaw_rad,
                              float vx = 0.0f, float vy = 0.0f, float vz = 0.0f);
    bool set_actor_vehicle_state(EntityId entity_id, uint8_t wheel_count, uint8_t wheel_contacts,
                                 uint8_t lamp_mask, uint8_t lamp_flicker, uint8_t lamp_flags);

    // Ambient spawn sites (cell-partitioned, hidden frustum-culled, site-reserved spawning).
    bool add_spawn_site(const AmbientSpawnSite& site);

    // Shared per-tick vehicle spawn and native bridge acquire budgets.
    uint32_t remaining_vehicle_spawns_this_tick() const;
    bool consume_vehicle_spawn_budget();
    uint32_t remaining_native_acquires_this_tick() const;

    // Min-heap due-event queue (0 Hz sleeping actors wake/trigger on exact due_tick).
    uint64_t schedule_event(uint64_t due_tick, EntityId entity_id, uint32_t tag, uint64_t payload = 0);
    const std::vector<DueEvent>& fired_events_this_tick() const { return fired_events_; }
    size_t pending_event_count() const { return due_heap_.size(); }

    // Slot pool lease/release (idempotent per owner; strict off-camera carrier-steal rules).
    bool can_acquire_slot(SlotPoolKind kind, bool allow_evict_far_ambient,
                          const CameraView* view, double requester_dist_u = 0.0) const;
    SlotHandle lease_slot(SlotPoolKind kind, EntityId owner_entity, int16_t object_id,
                          WorldPos pos, float yaw_rad, uint16_t clip_id = 0, float phase = 0.0f,
                          bool allow_evict_far_ambient = true,
                          const CameraView* view = nullptr,
                          double requester_dist_u = 0.0);
    SlotHandle ensure_actor_slot(EntityId entity_id, bool allow_evict_far_ambient = true,
                                 const CameraView* view = nullptr);
    bool release_actor_slot(EntityId entity_id);
    bool release_slot(SlotHandle handle);
    const PooledSlot* resolve_slot(SlotHandle handle) const;
    int16_t native_item_of(SlotHandle handle) const;
    const PooledSlot* slot_at(uint16_t slot_idx) const {
        return (slot_idx < slots_.size()) ? &slots_[slot_idx] : nullptr;
    }
    uint32_t slots_used(SlotPoolKind kind) const;
    uint32_t slots_capacity(SlotPoolKind kind) const;
    uint32_t total_ambient_slots_used() const;
    uint32_t total_ambient_slots_capacity() const { return static_cast<uint32_t>(slots_.size()); }

    // Execute one 30 Hz simulation tick and publish immutable PopulationSnapshot.
    void tick(const CameraView& view, uint64_t tick_num);

    const SpatialGrid& grid() const { return grid_; }
    SpatialGrid& mutable_grid() { return grid_; }
    const PopulationSnapshot& snapshot() const { return snapshot_; }

    uint32_t alive_actor_count() const { return alive_actors_; }
    uint32_t active_actor_count() const { return static_cast<uint32_t>(active_list_.size()); }
    uint32_t live_vehicle_count() const { return static_cast<uint32_t>(live_vehicles_.size()); }

    using VehicleVisitorFn = bool (*)(const WorldActor& actor, void* ctx);
    bool for_each_live_vehicle(VehicleVisitorFn fn, void* ctx) const;

    // Supported public registration entry point for bound external vehicles: requires an active
    // coordinator-authorized attach and live VehicleRegistry validation (always rejects mismatches
    // or uncoordinated bypass calls cleanly before mutating population state).
    bool register_bound_external_vehicle(const ActorSpawnDesc& desc);

private:
    friend class ScopedVehicleRegistryBinding;
    template <typename Owner>
    friend class PopulationVehicleCoordinatorT;

    using ExternalVehicleAttachValidatorFn = bool (*)(
        uint32_t external_id, uint32_t external_gen, int16_t native_item,
        int16_t object_id, VehicleRoleKind role, void* ctx);
    using ExternalVehicleRoleValidatorFn = bool (*)(
        uint32_t external_id, uint32_t external_gen, int16_t native_item,
        VehicleRoleKind new_role, uint32_t& out_mandatory_pins, void* ctx);

    void set_external_vehicle_binding_locked(bool locked);
    void set_external_vehicle_validators(ExternalVehicleAttachValidatorFn attach_fn,
                                         ExternalVehicleRoleValidatorFn role_fn,
                                         void* ctx);
    bool restore_external_vehicle_state(EntityId entity_id, uint32_t expected_external_id,
                                        uint32_t expected_external_gen,
                                        const ExternalVehicleRestoreState& state);
    void resolve_pedestrian_vehicle_clearance();

    struct CellBucket {
        CellKey  key{};
        uint32_t sleep_head[POP_ACTOR_KIND_COUNT]  = {POP_INVALID_INDEX, POP_INVALID_INDEX,
                                                      POP_INVALID_INDEX, POP_INVALID_INDEX};
        uint32_t scan_cursor[POP_ACTOR_KIND_COUNT] = {POP_INVALID_INDEX, POP_INVALID_INDEX,
                                                      POP_INVALID_INDEX, POP_INVALID_INDEX};
        uint32_t site_head   = POP_INVALID_INDEX;
        uint32_t site_cursor = POP_INVALID_INDEX;
        uint32_t sleep_count = 0;
        bool     occupied    = false;
    };

    struct EntityMapEntry {
        EntityId id        = INVALID_ID;
        uint32_t actor_idx = POP_INVALID_INDEX;
        bool     occupied  = false;
    };

    struct RouteSuperCell {
        CellKey  key{};
        uint32_t head        = POP_INVALID_INDEX;
        uint32_t scan_cursor = POP_INVALID_INDEX;
        bool     occupied    = false;
    };

    struct RouteScNode {
        uint32_t route_id = POP_INVALID_ROUTE;
        uint32_t next     = POP_INVALID_INDEX;
    };

    struct RouteRuntime {
        uint32_t sleep_head      = POP_INVALID_INDEX;
        uint32_t sleep_cursor    = POP_INVALID_INDEX;
        uint32_t sleep_count     = 0;
        uint32_t last_probed_gen = 0;
        uint64_t next_check_tick = 0;
        CellKey  last_check_focus{};
    };

    struct DueEventGreater {
        bool operator()(const DueEvent& a, const DueEvent& b) const {
            if (a.due_tick != b.due_tick) return a.due_tick > b.due_tick;
            return a.seq > b.seq;
        }
    };

    struct EvalItem {
        uint32_t actor_idx = 0;
        double   dist_u    = 0.0;
        uint8_t  priority  = 1;
        EntityId entity_id = INVALID_ID;
    };

    struct EvalDecision {
        uint8_t action  = 0;  // 0 = tier evaluate, 1 = retire, 2 = sleep (wrong layer)
        SimTier desired = SimTier::Tier3;
    };

    struct EngagedMicroCell {
        CellKey  key{};
        uint32_t head     = POP_INVALID_INDEX;
        uint32_t cursor   = POP_INVALID_INDEX;
        uint32_t count    = 0;
        bool     occupied = false;
    };

    static GridCategory grid_category_for(ActorKind k);
    static bool is_approved_vehicle_item(int16_t native_item, bool fixed_native);
    static bool is_vehicle_object_id(int16_t object_id);
    static bool is_valid_driver_object_id(int16_t object_id);
    static double vehicle_stopping_distance_u(float speed_u);
    static void oriented_aabb_extents(int32_t hx, int32_t hz, float yaw_rad,
                                      int32_t& out_hx, int32_t& out_hz);
    static bool obb_overlap_2d(WorldPos a, float yaw_a, double hx_a, double hz_a,
                               WorldPos b, float yaw_b, double hx_b, double hz_b,
                               double eps = 0.0);
    static WorldPos apply_lateral_offset(WorldPos base, float yaw_rad, float lat_u);
    static bool is_valid_pool_item(int16_t native_item, SlotPoolKind kind, int16_t level_items);
    bool validate_native_item_for_kind(ActorKind kind, int16_t native_item, bool fixed_native) const;
    static uint32_t next_monotonic_epoch();

    void reset_item_owners();
    void advance_epoch_for_rollover();
    void capture_route_pose_now(WorldActor& a, uint32_t actor_idx);
    void engaged_hostiles_add(uint32_t actor_idx);
    void engaged_hostiles_remove(uint32_t actor_idx);
    void engaged_mc_grow(size_t new_cap);
    EngagedMicroCell* engaged_mc_find(CellKey k);
    EngagedMicroCell& engaged_mc_get_or_create(CellKey k);
    void engaged_mc_erase(CellKey k);
    void engaged_mc_link(uint32_t actor_idx, bool from_sleep = false);
    void engaged_mc_unlink(uint32_t actor_idx, bool from_wake = false);
    void engaged_mc_cache_clear();
    void engaged_mc_cache_on_sleep(uint32_t actor_idx, CellKey mk);
    void engaged_mc_cache_on_wake(uint32_t actor_idx, CellKey mk);
    void external_actors_add(uint32_t actor_idx);
    void external_actors_remove(uint32_t actor_idx);
    void staged_site_actors_add(uint32_t actor_idx);
    void staged_site_actors_remove(uint32_t actor_idx);
    void live_vehicles_add(uint32_t actor_idx);
    void live_vehicles_remove(uint32_t actor_idx);
    void step_vehicle_route(WorldActor& a, uint32_t actor_idx, uint64_t tick_num);
    void resolve_vehicle_deadlocks(const CameraView& view, uint64_t tick_num);
    void step_actor_route(WorldActor& a, uint32_t actor_idx, uint64_t tick_num);
    uint32_t count_live_hostile_slots(EntityId exclude = INVALID_ID) const;
    void sleep_disallowed_tier2_actors();
    void enforce_active_hostile_cap();
    int  find_hostile_preempt_slot(SlotPoolKind kind, bool requester_engaged, bool requester_near_t0,
                                   double requester_dist_u, const CameraView* view) const;

    // Zero-tombstone open-addressed EntityId -> actor_idx map (Knuth Algorithm R deletion).
    void entity_map_grow(size_t new_cap);
    void entity_map_insert(EntityId id, uint32_t actor_idx);
    void entity_map_erase(EntityId id);
    uint32_t entity_map_find(EntityId id) const;

    // Zero-tombstone open-addressed CellKey -> CellBucket directory (empty cells reclaimed).
    void cell_dir_grow(size_t new_cap);
    CellBucket* cell_dir_find(CellKey k);
    const CellBucket* cell_dir_find(CellKey k) const;
    CellBucket& cell_dir_get_or_create(CellKey k);
    void cell_dir_erase(CellKey k);

    // Zero-tombstone open-addressed supercell index for moving routes.
    void route_sc_grow(size_t new_cap);
    RouteSuperCell* route_sc_find(CellKey k);
    RouteSuperCell& route_sc_get_or_create(CellKey k);
    void index_route_supercells(uint32_t route_id);

    void sleep_list_link(uint32_t actor_idx);
    void sleep_list_unlink(uint32_t actor_idx);
    void route_sleep_link(uint32_t actor_idx);
    void route_sleep_unlink(uint32_t actor_idx);
    void amb_sleep_link(uint32_t actor_idx);
    void amb_sleep_unlink(uint32_t actor_idx);
    void active_list_add(uint32_t actor_idx);
    void active_list_remove(uint32_t actor_idx);

    void link_actor_grid(WorldActor& a, uint32_t actor_idx);
    void unlink_actor_grid(WorldActor& a);
    void probe_overlapping_routes(const CameraView& view, uint64_t tick_num);
    void retire_sleeping_ambient(const CameraView& view, uint64_t tick_num);
    void wake_actor(uint32_t actor_idx, uint64_t tick_num);
    void activate_slotted_actor(uint32_t actor_idx);
    void sleep_actor(uint32_t actor_idx);

    // Single authoritative hostile admission decision (published + engaged + fixed <= max_active_hostiles <= 64).
    SimTier admit_hostile_tier(bool want_t0, bool want_t1, uint32_t t0_hos, uint32_t t1_hos) const;
    uint32_t admission_cap_for(ActorKind k) const;
    bool check_spawn_clearance(WorldPos pos, int16_t layer, ActorKind kind, float yaw_rad,
                               float init_speed_u, int32_t half_x, int32_t half_z) const;
    void run_ambient_spawning(const CameraView& view, uint64_t tick_num, uint32_t& out_spawns);
    void wake_nearby_cells(const CameraView& view, uint64_t tick_num, bool full_ring);

    int find_slot_by_owner(EntityId owner_entity) const;
    bool detach_slot_for_deferred_release(uint16_t slot_idx);
    bool complete_pending_release(uint16_t slot_idx);
    void drain_pending_releases(uint32_t max_count, uint32_t& out_released);
    void drain_all_pending_releases();
    SlotHandle acquire_slot_internal(SlotPoolKind kind, EntityId owner_entity,
                                     uint32_t owner_actor, int16_t object_id,
                                     WorldPos pos, float yaw_rad,
                                     uint16_t clip_id, float phase,
                                     bool allow_evict, const CameraView* view,
                                     double requester_dist_u);
    bool release_slot_internal(uint16_t slot_idx);
    int  find_evictable_slot(SlotPoolKind kind, const CameraView* view,
                             double requester_dist_u) const;
    void rebuild_snapshot(uint64_t tick_num);

    PopulationConfig          cfg_{};
    NativeSlotBridge*         bridge_             = nullptr;
    ActorRetiredFn            retired_fn_         = nullptr;
    void*                     retired_ctx_        = nullptr;
    SpatialGrid               grid_;
    PopulationSnapshot        snapshot_;

    int16_t                   level_item_count_   = POP_MAX_RESIDENT_ITEMS;
    ItemOwnerRecord           item_owners_[POP_MAX_RESIDENT_ITEMS]{};

    uint32_t                  epoch_              = 1;
    WorldPos                  origin_{};
    uint64_t                  current_tick_       = 0;
    CellKey                   last_focus_cell_{};
    WorldPos                  last_scan_pos_{};
    bool                      has_ticked_         = false;
    bool                      grid_anchored_      = false;
    bool                      auto_center_grid_   = true;
    uint32_t                  cell_stripe_        = 0;
    uint64_t                  next_ambient_id_    = 0x8000000000000001ull;
    uint64_t                  next_event_seq_     = 1;
    uint32_t                  route_probe_gen_    = 1;
    uint32_t                  eval_gen_           = 1;

    std::vector<PooledSlot>   slots_;
    std::vector<uint16_t>     pool_free_[POP_SLOT_POOL_COUNT];
    std::vector<uint16_t>     pending_release_slots_;
    uint32_t                  pool_cap_[POP_SLOT_POOL_COUNT] = {};

    std::vector<ActorRoute>      routes_;
    std::vector<RouteRuntime>    route_rt_;
    std::vector<RouteSuperCell>  route_supercells_;
    size_t                       route_sc_used_   = 0;
    std::vector<RouteScNode>     route_sc_nodes_;
    std::vector<uint32_t>        global_routes_;

    std::vector<WorldActor>   actors_;
    std::vector<uint32_t>     actor_free_;
    std::vector<uint32_t>     active_list_;
    std::vector<uint32_t>     engaged_hostiles_;
    struct EngagedMcCacheSlot {
        CellKey  key{};
        WorldPos focus{};
        uint32_t gen              = 0;
        uint32_t lru              = 0;
        uint32_t count            = 0;
        double   unseen_bound_d2  = 1e300;
        bool     valid            = false;
        uint32_t ids[64]{};
        double   d2s[64]{};
        EntityId eids[64]{};
    };
    static constexpr size_t   kMcCacheSlots       = 4u;
    std::vector<EngagedMicroCell> engaged_mc_;
    size_t                    engaged_mc_used_     = 0;
    EngagedMcCacheSlot        mc_cache_[kMcCacheSlots]{};
    uint32_t                  mc_cache_lru_clock_  = 0;
    uint32_t                  engaged_mc_dirty_gen_ = 1;
    std::vector<uint32_t>     external_actors_;
    std::vector<uint32_t>     staged_site_actors_;
    std::vector<uint32_t>     live_vehicles_;
    uint32_t                  engaged_cursor_      = 0;
    uint32_t                  global_route_cursor_ = 0;
    uint32_t                  route_sc_cursor_     = 0;
    uint32_t                  spawn_cell_cursor_   = 0;
    float                     max_vehicle_speed_u_ = 160.0f;
    bool                      external_vehicle_binding_locked_ = false;
    bool                      in_bound_external_register_ = false;
    ExternalVehicleAttachValidatorFn ext_attach_validator_ = nullptr;
    ExternalVehicleRoleValidatorFn   ext_role_validator_   = nullptr;
    void*                     ext_validator_ctx_           = nullptr;
    double                    worst_active_hostile_dist_ = 0.0;
    bool                      any_active_unengaged_hostile_ = false;
    uint32_t                  mut_depth_           = 0;
    uint32_t                  alive_actors_       = 0;
    uint32_t                  active_kind_count_[POP_ACTOR_KIND_COUNT] = {};
    uint32_t                  alive_ambient_kind_count_[POP_ACTOR_KIND_COUNT] = {};
    double                    worst_admitted_dist_[POP_ACTOR_KIND_COUNT] = {};
    uint32_t                  amb_sleep_head_     = POP_INVALID_INDEX;
    uint32_t                  amb_sleep_cursor_   = POP_INVALID_INDEX;
    uint32_t                  amb_sleep_count_    = 0;

    std::vector<EntityMapEntry> entity_map_;
    size_t                      entity_map_used_  = 0;

    std::vector<CellBucket>   cell_dir_;
    size_t                    cell_dir_used_      = 0;

    std::vector<AmbientSpawnSite> spawn_sites_;
    std::vector<uint32_t>         site_next_;

    std::vector<DueEvent>       due_heap_;
    std::vector<DueEvent>       fired_events_;

    // Pre-reserved per-tick scratch buffers (zero per-tick heap allocations).
    std::vector<EvalItem>     eval_order_;
    std::vector<EvalDecision> eval_decisions_;
    std::vector<uint32_t>     sleep_scratch_;
    std::vector<uint32_t>     retire_scratch_;
    std::vector<EntityId>     retired_notify_;
    std::vector<EvalItem>     cap_eval_scratch_;
    std::vector<uint32_t>     cap_sleep_scratch_;
    uint32_t                  tick_spawns_          = 0;
    uint32_t                  tick_veh_spawns_      = 0;
    uint32_t                  tick_native_acquires_ = 0;
    uint32_t                  tick_native_releases_ = 0;
    uint32_t                  tick_retires_         = 0;
    uint32_t                  tick_promotes_        = 0;
    uint32_t                  tick_demotes_         = 0;
    uint32_t                  tick_updated_         = 0;
};

// Locked downstream interfaces (TASK.md): global singleton accessors (immortal heap instance,
// zero ExitProcess static-destructor hazard).
PopulationManager&        population_manager();
const SpatialGrid&        population_grid();
const PopulationSnapshot& population_snapshot();

}  // namespace scale
}  // namespace trmod
