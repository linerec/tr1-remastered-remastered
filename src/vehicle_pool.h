// Pure C++ VehicleRegistry, carrier leasing, reload detector, dismount guard,
// dual-profile CAB2/VEH2 validation, SRF1 surface map, pre-impact gunfire ray-test,
// burnt-shell swap guard, and testctl veh command parser (zero Win32/TR1/GL dependencies).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "vehicle_damage.h"
#include "vehicle_def.h"
#include "vehicle_garage.h"
#include "vehicle_render.h"
#include "vehicle_sim.h"

namespace trmod { namespace veh_rt {

constexpr int kItemBudgetLimit   = 255; // len(items) == 255 preserved (253..254 cinema)
constexpr int kFirstTrafficItem  = 84;
constexpr int kLastTrafficItem   = 129;
constexpr int kTrafficPoolCount  = kLastTrafficItem - kFirstTrafficItem + 1; // 46
constexpr int kResidentBikeItem  = 83;
constexpr int kResidentCarItem   = 239;
constexpr int kResidentCycleItem = 240;
constexpr int kFirstDriverItem   = 241;
constexpr int kLastDriverItem    = 248;
constexpr int kFirstCinemaItem   = 253;
constexpr int kLastCinemaItem    = 254;
constexpr int kMaxLeasedCarriers = 4;   // docs/VEHICLES.md: at most 4 leased traffic items (keeping >= 42 ambient)
constexpr int kMaxInstances      = 64;

// Stable handle (never use raw TR1 item index as identity!)
struct VehicleHandle {
    uint32_t id  = 0;
    uint32_t gen = 0;

    bool valid() const { return id != 0u; }
    bool operator==(const VehicleHandle& o) const { return id == o.id && gen == o.gen; }
    bool operator!=(const VehicleHandle& o) const { return !(*this == o); }
};

// Small item-reservation backend interface so a later population-core job can back VehicleRegistry.
struct IItemReservationBackend {
    virtual ~IItemReservationBackend() {}
    virtual bool is_protected(int native_item) const = 0;
    virtual bool reserve(VehicleHandle owner, int native_item) = 0;
    virtual bool release(VehicleHandle owner, int native_item) = 0;
    virtual VehicleHandle owner_of(int native_item) const = 0;
    virtual void reset() = 0;
};

class DefaultItemReservationBackend : public IItemReservationBackend {
public:
    bool is_protected(int native_item) const override;
    bool reserve(VehicleHandle owner, int native_item) override;
    bool release(VehicleHandle owner, int native_item) override;
    VehicleHandle owner_of(int native_item) const override;
    void reset() override;
private:
    VehicleHandle owners_[kItemBudgetLimit]{};
};

enum class CarrierRole : uint8_t {
    TrafficPatrol = 0,
    FixedResident,
    OwnedBay,
    RareSpawn,
    DataOnlyTest
};

struct CarrierBackup {
    bool        leased         = false;
    int         item_idx       = -1;
    int         orig_object_id = -1;
    int         orig_quest_npc = -1;
    char        orig_def_id[32] = {};
    VehicleHandle patrol_handle{};
    VehicleHandle lease_handle{};
};

struct DriveScriptStep {
    char held[8] = {};
    int  ticks   = 0;
};

struct VehicleInstance {
    VehicleHandle        handle{};
    bool                 active        = false;
    bool                 suspended     = false; // patrol paused while its carrier is leased
    int                  native_item   = -1;    // reserved TR1 item index (0..254)
    int                  object_id     = -1;
    int                  wreck_object_id = -1;
    int                  room          = 0;
    CarrierRole          role          = CarrierRole::TrafficPatrol;
    int                  bay_index     = -1;    // 0..3 if owned
    uint32_t             bay_gen       = 0;     // matches GarageData::bay_generation[bay]
    bool                 leased_carrier = false;
    bool                 occupied_by_player = false;
    bool                 locked        = false;
    bool                 alarm_active  = false;
    int                  alarm_ticks   = 0;
    int                  owner_npc     = -1;
    char                 def_id[32]    = {};
    char                 livery_id[24] = {};
    char                 spawn_id[24]  = {};
    uint8_t              paint[3]      = {200, 200, 200};
    uint8_t              roof_paint[3] = {200, 200, 200};
    uint8_t              rim_paint[3]  = {192, 196, 200};
    bool                 has_roof_paint = false;
    bool                 has_rim_paint  = false;
    bool                 show_extra     = false;
    bool                 use_paint_tint = false;
    bool                 wrecked_shell  = false;
    bool                 unique_anchor  = true; // precomputed once/tick for zero-lock GL draw
    bool                 high_beam      = false;
    bool                 hazard_on      = false;
    bool                 braking        = false;
    bool                 reversing      = false;
    float                door_open[8]   = {}; // 0..1 open fraction per DoorDef
    float                prev_x = 0, prev_y = 0, prev_z = 0, prev_yaw = 0;
    float                prev_wheel_spin[4] = {};
    // Per-instance testctl drive script (so concurrent `veh drive` commands do not clobber each other)
    static constexpr int kMaxScriptSteps = 16;
    DriveScriptStep      script_steps[kMaxScriptSteps]{};
    int                  script_count  = 0;
    int                  script_at     = 0;
    int                  script_tick   = 0;
    bool                 script_active = false;
    veh::SimState        sim{};
    veh::HealthState     health{};
    veh::UpgradeLevels   upgrades{};
    veh::DriveEffects    fx{};
};

// Optional external check preventing carrier theft from occupied/owned native traffic items.
using CarrierOccupiedFn = bool (*)(int native_item, void* ctx);

// Atomic snapshot for transactional rollback (e.g. when Garage.bin save fails or read_only).
struct RegistrySnapshot {
    VehicleInstance slots[kMaxInstances]{};
    CarrierBackup   backups[kTrafficPoolCount]{};
    VehicleHandle   backend_owners[kItemBudgetLimit]{};
    uint32_t        next_id  = 1u;
    uint32_t        next_gen = 1u;
};

// Runtime registry: SOLE owner of native item reservations for vehicles.
class VehicleRegistry {
public:
    VehicleRegistry();

    void reset(IItemReservationBackend* external_backend = nullptr);
    void set_def_bank(const veh::DefBank* bank) { bank_ = bank; }
    const veh::DefBank* def_bank() const { return bank_; }
    IItemReservationBackend* backend() const { return backend_; }

    // Register fixed residents (83, 239, 240) and ambient traffic pool (84..129).
    VehicleHandle register_fixed(int native_item, const char* def_id, int object_id,
                                 float x, float y, float z, float yaw, int room);
    VehicleHandle register_traffic(int native_item, const char* def_id, int object_id, int orig_quest_npc,
                                   float x, float y, float z, float yaw, int room);

    // Lease farthest eligible carrier in 84..129 (off-camera or >= 90 blk, unoccupied) for bay/rare/test.
    VehicleHandle acquire_carrier(const char* def_id, CarrierRole role, int bay_index, const char* spawn_id,
                                  float lara_x, float lara_z, float cam_fx, float cam_fz,
                                  float spawn_x, float spawn_y, float spawn_z, float spawn_yaw, int spawn_room,
                                  veh::GarageData* garage = nullptr,
                                  CarrierOccupiedFn occupied_fn = nullptr, void* occupied_ctx = nullptr);

    // Transactional snapshot / restore for atomic Garage.bin rollback
    void take_snapshot(RegistrySnapshot& out) const;
    void restore_snapshot(const RegistrySnapshot& snap);

    // Direct deterministic part damage helper for testctl `veh damage`
    static bool apply_direct_part_damage(VehicleInstance& inst, const veh::VehicleDef& def,
                                         const char* part_id, float amount, veh::DamageEvents& out_ev);

    // Release a leased carrier (restores original object_id/quest_npc and resumes patrol).
    bool release_carrier(VehicleHandle h, veh::GarageData* garage = nullptr);

    // Coordinate garage ownership & one-off transitions through stable handles.
    bool bind_to_bay(VehicleHandle h, int bay, veh::GarageData& g);
    bool release_bay_binding(int bay, veh::GarageData& g, bool despawn_if_leased = true);
    bool mark_instance_wrecked(VehicleHandle h, veh::GarageData* g, bool* out_permanent_loss = nullptr);
    bool recover_bay_instance(int bay, veh::GarageData& g, float x, float y, float z, float yaw, int room);

    // Lookup by stable handle (primary API) or native item (for engine callbacks).
    VehicleInstance*       find(VehicleHandle h);
    const VehicleInstance* find(VehicleHandle h) const;
    VehicleInstance*       find_by_item(int native_item);
    const VehicleInstance* find_by_item(int native_item) const;
    VehicleInstance*       find_by_bay(int bay);
    const VehicleInstance* find_by_bay(int bay) const;
    VehicleInstance*       find_by_def_oneoff(const char* def_id);

    // Authoritative ownership queries for quest.cpp & map.cpp
    bool is_leased_carrier(int native_item) const;
    bool is_runtime_controlled(int native_item) const;
    const CarrierBackup* backup_for_item(int native_item) const;
    int  leased_count() const;
    int  active_count() const;

    // Iteration over slots (check inst.active && !inst.suspended)
    int slot_count() const { return kMaxInstances; }
    VehicleInstance*       slot(int i) { return (i >= 0 && i < kMaxInstances) ? &slots_[i] : nullptr; }
    const VehicleInstance* slot(int i) const { return (i >= 0 && i < kMaxInstances) ? &slots_[i] : nullptr; }

    // Synchronize VehicleItemMask in vehicle_render.h
    void sync_item_mask() const;

    // Verify all hard invariants (no double-booked items, protected items untouched, one-off uniqueness).
    bool verify_invariants(const veh::GarageData* g = nullptr, std::string* out_err = nullptr) const;

private:
    VehicleInstance* alloc_slot(VehicleHandle& out_h);
    bool has_free_slot() const;
    int pick_farthest_carrier(float lara_x, float lara_z, float cam_fx, float cam_fz,
                              CarrierOccupiedFn occupied_fn, void* occupied_ctx) const;
    void apply_livery_defaults(VehicleInstance& inst, const veh::VehicleDef& def, const char* livery_pref);

    DefaultItemReservationBackend default_backend_;
    IItemReservationBackend*      backend_ = nullptr;
    const veh::DefBank*           bank_    = nullptr;
    VehicleInstance               slots_[kMaxInstances]{};
    CarrierBackup                 backups_[kTrafficPoolCount]{};
    uint32_t                      next_id_  = 1u;
    uint32_t                      next_gen_ = 1u;
};

// ---------------------------------------------------------------------------
// Safe reload detection (earlier, equal, and later RVA_LEVEL_TIMER + level_gen)
// ---------------------------------------------------------------------------
struct ReloadDetector {
    bool      initialized    = false;
    uint32_t  prev_level_gen = 0;
    int       prev_level     = -100;
    uintptr_t prev_rooms_ptr = 0;
    uintptr_t prev_lara_ptr  = 0;
    int32_t   prev_timer     = -1;

    void reset() { *this = ReloadDetector{}; }

    // Returns true if a level load / restart / savegame reload occurred since the previous tick.
    bool check(uint32_t level_gen, int level, uintptr_t rooms_ptr, uintptr_t lara_ptr,
               int32_t timer, bool paused_hold = false);
};

// Narrow dismount guard: triggers ONLY on active non-demo TR1 Home with BOTH state 71..94
// AND known rider animation family (preserving death, swimming, vanilla, TR2/TR3).
bool should_recover_dismount(int game_id, bool demo, int level, bool session_active,
                             int16_t state, int16_t anim, int16_t hp, int16_t water_status,
                             int bike_anim_base);

// ---------------------------------------------------------------------------
// Dual-profile CAB2 & VEH2 binary trailer parser and slot validator
// ---------------------------------------------------------------------------
struct Veh2Entry {
    uint16_t object_id      = 0;
    uint16_t nmeshes        = 0;
    uint16_t wreck_object   = 0xFFFFu;
    uint16_t entry_flags    = 0; // bit0 = is_wreck, bit1 = has_roof_extra
    uint16_t phd_anim       = 0;
    uint16_t pdp_anim       = 0;
    uint16_t scratch_anim   = 0xFFFFu;
    uint16_t frame_bytes    = 0;
    uint32_t phd_frame_off  = 0;
    uint32_t pdp_frame_off  = 0;
    uint32_t body_bone_mask = 0;

    bool is_wreck() const { return (entry_flags & 1u) != 0u; }
    bool has_roof_extra() const { return (entry_flags & 2u) != 0u; }
};

struct Veh2Trailer {
    bool                   present   = false;
    uint16_t               version   = 0;
    uint32_t               phd_bytes = 0;
    uint32_t               pdp_bytes = 0;
    uint32_t               flags     = 0;
    std::vector<Veh2Entry> entries;
};

struct LiveSlotView {
    bool     loaded          = false;
    int      nmeshes         = 0;
    int      anim_index      = -1;
    const uint8_t* frame_ptr = nullptr;
    const uint8_t* next_anim_frame_ptr = nullptr;
    int      frame0_nmeshes  = 0;
    int      frame1_nmeshes  = 0;
    int      first_frame     = 0;
    int      last_frame      = 0;
};

bool parse_veh2_trailer(const uint8_t* data, size_t len, Veh2Trailer& out);
bool validate_veh2_entry(const Veh2Entry& e, const LiveSlotView& slot,
                         uint32_t actual_phd_bytes, uint32_t actual_pdp_bytes);
bool validate_cab2_slot(int object_id, const LiveSlotView& slot);

// ---------------------------------------------------------------------------
// CPU Surface Map (DATA\GYM.SRF, SRF1 v1 format)
// ---------------------------------------------------------------------------
struct SrfRoom {
    int32_t              room_x = 0;
    int32_t              room_z = 0;
    uint16_t             nx     = 0;
    uint16_t             nz     = 0;
    std::vector<uint8_t> cells; // size nx * nz, indexed [zi + xi * nz]
};

class SrfMap {
public:
    bool load_bytes(const uint8_t* data, size_t len);
    bool load_file(const wchar_t* path);
    void clear() { rooms_.clear(); loaded_ = false; }
    bool loaded() const { return loaded_; }
    size_t room_count() const { return rooms_.size(); }
    veh::Surface sample(int room, float x_u, float z_u, veh::Surface fallback = veh::Surface::Asphalt) const;
private:
    bool                 loaded_ = false;
    std::vector<SrfRoom> rooms_;
};

// ---------------------------------------------------------------------------
// Pre-impact gunshot ray vs vehicles (skips shattered glass panes)
// ---------------------------------------------------------------------------
struct GunHitResult {
    bool          hit       = false;
    VehicleHandle handle{};
    float         dist      = 0.0f;
    veh::Vec3     local_hit{};
    char          part_id[24] = {};
    bool          is_glass  = false;
};

GunHitResult ray_test_vehicles(const VehicleRegistry& reg,
                               float ox, float oy, float oz,
                               float dx, float dy, float dz,
                               float max_dist,
                               VehicleHandle ignore_handle = {});

// Helper for testctl `veh aim_shot`: compute local center of a named part on VehicleDef.
bool find_part_local_center(const veh::VehicleDef& def, const char* part_id, veh::Vec3& out_local);

// ---------------------------------------------------------------------------
// Compatible padded burnt-shell swapper (zero cross-item leakage)
// ---------------------------------------------------------------------------
struct ObjectDrawSlots {
    void*   hd_mesh_ptr      = nullptr;
    void*   hd_materials_ptr = nullptr;
    int16_t classic_mesh_idx = 0;
    int16_t nmeshes          = 0;
};

struct ScopedBurntShellSwap {
    ObjectDrawSlots* target   = nullptr;
    uint32_t*        item_bits = nullptr;
    ObjectDrawSlots  saved{};
    uint32_t         saved_bits = 0xFFFFFFFFu;
    bool             swapped  = false;

    bool apply(ObjectDrawSlots& intact, const ObjectDrawSlots& wreck, uint32_t& mesh_bits);
    void restore();
    ~ScopedBurntShellSwap() { restore(); }
};

// ---------------------------------------------------------------------------
// Exact Section 3 testctl `veh` command grammar parser
// ---------------------------------------------------------------------------
enum class VehCmdKind : uint8_t {
    Invalid = 0, Spawn, Cash, Damage, Burn, AimShot, Drive, Bail, State
};

struct VehCmd {
    VehCmdKind kind = VehCmdKind::Invalid;
    char       def_id[32]  = {};
    char       part_id[32] = {};
    char       script[128] = {};
    int        inst_id     = -1;
    int        room        = 0;
    int32_t    pence       = 0;
    float      x_blk       = 0.0f;
    float      z_blk       = 0.0f;
    float      y_u         = 2560.0f;
    float      yaw_deg     = 0.0f;
    float      amount      = 0.0f;
};

bool parse_veh_command(const char* args, VehCmd& out);

}} // namespace trmod::veh_rt
