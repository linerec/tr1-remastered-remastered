// Pure C++ VehicleRegistry, carrier leasing, reload detector, dismount guard,
// dual-profile CAB2/VEH2 validation, SRF1 surface map, pre-impact gunfire ray-test,
// burnt-shell swap guard, and testctl veh command parser (zero Win32/TR1/GL dependencies).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "vehicle_damage.h"
#include "vehicle_def.h"
#include "vehicle_garage.h"
#include "vehicle_render.h"
#include "vehicle_sim.h"

namespace trmod { namespace street { struct Rig; } }
namespace trmod { namespace veh_rt {
const street::Rig& rider_contact_rig();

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

    // Optional atomic ownership swap. Default implementation checks owner_of, release, and reserve,
    // attempting checked rollback to from_owner if reserve(to_owner) is refused.
    virtual bool transfer(VehicleHandle from_owner, VehicleHandle to_owner, int native_item) {
        if (!from_owner.valid() || !to_owner.valid() || is_protected(native_item)) return false;
        if (owner_of(native_item) != from_owner) return false;
        if (!release(from_owner, native_item)) return false;
        if (!reserve(to_owner, native_item)) {
            (void)reserve(from_owner, native_item);
            return false;
        }
        return owner_of(native_item) == to_owner;
    }
};

class DefaultItemReservationBackend : public IItemReservationBackend {
public:
    bool is_protected(int native_item) const override;
    bool reserve(VehicleHandle owner, int native_item) override;
    bool release(VehicleHandle owner, int native_item) override;
    VehicleHandle owner_of(int native_item) const override;
    void reset() override;
    bool transfer(VehicleHandle from_owner, VehicleHandle to_owner, int native_item) override;
private:
    VehicleHandle owners_[kItemBudgetLimit]{};
};

enum class TransferError : uint8_t {
    None = 0,
    InvalidArgs,
    OwnerMismatch,
    ReleaseRefused,
    ReserveRefused,
    RollbackFailed
};

enum class CarrierRole : uint8_t {
    TrafficPatrol = 0,
    FixedResident,
    OwnedBay,
    RareSpawn,
    DataOnlyTest
};

struct CarrierBackup {
    bool        leased          = false;
    bool        recovery_needed = false; // set on double-fault rollback failure (explicit recovery state)
    int         item_idx        = -1;
    int         orig_object_id  = -1;
    int         orig_quest_npc  = -1;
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
    int                  city_thing    = -1;    // one of Kingsmere's cars (city_cars.h): drawn by the city, native mesh hidden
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
    // Per-instance testctl road-following steering route (`veh route`, pure physics Input)
    static constexpr int kMaxRoutePoints = 64;
    float                route_x[kMaxRoutePoints] = {}; // world units
    float                route_z[kMaxRoutePoints] = {}; // world units
    int                  route_count     = 0;
    int                  route_at        = 0;
    float                route_max_speed = 95.0f;
    float                route_seg_x0    = 0.0f;
    float                route_seg_z0    = 0.0f;
    int                  route_ticks     = 0;
    bool                 route_active    = false;
    veh::Surface         last_surface    = veh::Surface::Asphalt;
    veh::SimState        sim{};
    veh::HealthState     health{};
    veh::UpgradeLevels   upgrades{};
    veh::DriveEffects    fx{};
};

// She and her car are somewhere else, at rest: the road checks, a drive she skips. Only where it is changes; what it has been
// through, whose it is and how it looks stay (test/vehicle_integration_test.cpp compares every byte).
inline void set_down(VehicleInstance& car, veh::SimState at, int room, veh::Surface under, bool driven) {
    if (driven) at.nitrous_charge = car.sim.nitrous_charge;
    car.sim = at;
    car.room = room;
    car.prev_x = at.x; car.prev_y = at.y; car.prev_z = at.z; car.prev_yaw = at.yaw;
    std::memset(car.prev_wheel_spin, 0, sizeof car.prev_wheel_spin);
    car.route_active = car.script_active = false;
    car.last_surface = under;
}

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
// Lifetime contract: an injected IItemReservationBackend* is borrowed and MUST outlive every
// VehicleRegistry operation until explicitly unbound via unbind_reservation_backend() or
// set_reservation_backend(nullptr) while both registry and backend are alive.
// ~VehicleRegistry() never dereferences a borrowed external backend pointer.
class VehicleRegistry {
public:
    VehicleRegistry();
    ~VehicleRegistry() = default;

    void set_reservation_backend(IItemReservationBackend* external_backend);
    bool unbind_reservation_backend(IItemReservationBackend* expected = nullptr, bool force_clear = false);
    void set_strict_carrier_eligibility(bool strict) { strict_carrier_eligibility_ = strict; }
    bool strict_carrier_eligibility() const { return strict_carrier_eligibility_; }
    void reset(IItemReservationBackend* external_backend = nullptr);
    void set_def_bank(const veh::DefBank* bank) { bank_ = bank; }
    const veh::DefBank* def_bank() const { return bank_; }
    IItemReservationBackend* reservation_backend() const { return backend_; }
    IItemReservationBackend* backend() const { return backend_; }
    bool has_external_backend() const { return injected_backend_ != nullptr; }
    bool has_live_reservations() const;
    bool has_recovery_needed() const;
    TransferError last_transfer_error() const { return last_transfer_error_; }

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

    // Transactional snapshot / restore for atomic Garage.bin rollback (preserves unchanged backend bindings
    // and keeps handle issuance strictly monotonic across rollback; returns false with prior state intact on refusal).
    void take_snapshot(RegistrySnapshot& out) const;
    bool restore_snapshot(const RegistrySnapshot& snap);
    bool equals_snapshot(const RegistrySnapshot& snap) const;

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
    int find_free_slot_index() const;
    VehicleHandle issue_handle();
    bool has_free_slot() const;
    void release_owned_slots_on_backend();
    int pick_farthest_carrier(float lara_x, float lara_z, float cam_fx, float cam_fz,
                              CarrierOccupiedFn occupied_fn, void* occupied_ctx) const;
    void apply_livery_defaults(VehicleInstance& inst, const veh::VehicleDef& def, const char* livery_pref);

    DefaultItemReservationBackend default_backend_;
    IItemReservationBackend*      injected_backend_    = nullptr;
    IItemReservationBackend*      backend_             = nullptr;
    const veh::DefBank*           bank_                = nullptr;
    VehicleInstance               slots_[kMaxInstances]{};
    CarrierBackup                 backups_[kTrafficPoolCount]{};
    uint32_t                      next_id_             = 1u;
    uint32_t                      next_gen_            = 1u;
    TransferError                 last_transfer_error_ = TransferError::None;
    bool                          strict_carrier_eligibility_ = false;
};

// RAII lifetime guard enforcing single-owner bind and explicit unbind while both registry & backend live.
class ScopedBackendBinding {
public:
    ScopedBackendBinding(VehicleRegistry& reg, IItemReservationBackend& backend)
        : reg_(&reg), backend_(&backend) {
        reg_->set_reservation_backend(backend_);
    }
    ~ScopedBackendBinding() { unbind(); }
    ScopedBackendBinding(const ScopedBackendBinding&) = delete;
    ScopedBackendBinding& operator=(const ScopedBackendBinding&) = delete;

    bool unbind() {
        if (!reg_ || !backend_) return false;
        const bool ok = reg_->unbind_reservation_backend(backend_, true);
        reg_ = nullptr;
        backend_ = nullptr;
        return ok;
    }
private:
    VehicleRegistry*         reg_     = nullptr;
    IItemReservationBackend* backend_ = nullptr;
};

struct GunHitResult;

inline bool garage_data_equal(const veh::GarageData& a, const veh::GarageData& b) {
    static_assert(std::is_trivially_copyable<veh::GarageData>::value,
                  "GarageData must be trivially copyable for snapshot comparison");
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}

// Explicit transaction outcome distinguishing committed change, genuine unchanged no-op,
// failed action after mutation, rejected commit, and failed rollback.
enum class TransactionOutcome : uint8_t {
    Committed      = 0,
    UnchangedNoOp  = 1,
    ActionFailed   = 2,
    CommitFailed   = 3,
    RollbackFailed = 4,
};

// Single lifetime owner for the runtime VehicleRegistry.
// Optional population-side transaction hook (borrowed, never owned or dereferenced in ~VehicleRegistryOwner)
// so a future population coordinator can snapshot & restore actor membership and publications inside the
// exact same VehicleRegistryOwner::execute_garage_transaction() as GarageData and VehicleRegistry (review).
struct IPopulationTransactionHook {
    virtual ~IPopulationTransactionHook() = default;
    virtual bool begin_transaction(uint64_t& out_token) = 0;
    virtual bool begin_transaction_with_garage(uint64_t& out_token, const veh::GarageData* garage) {
        (void)garage;
        return begin_transaction(out_token);
    }
    virtual bool pre_commit_transaction(uint64_t token) { (void)token; return true; }
    virtual bool pre_commit_transaction_with_garage(uint64_t token, const veh::GarageData* garage) {
        (void)garage;
        return pre_commit_transaction(token);
    }
    virtual bool transaction_mutated(uint64_t token) const { (void)token; return false; }
    virtual bool authorize_owner_snapshot_restore(uint64_t nonce) const { (void)nonce; return false; }
    virtual void commit_transaction(uint64_t token) = 0;
    virtual bool rollback_transaction(uint64_t token) = 0;
};

// All runtime mutations, garage transactions, reload resets, and final-exit backend unbinds
// route through this owner so no caller bypasses backend lifetime discipline.
class VehicleRegistryOwner {
public:
    VehicleRegistryOwner() : tx_scratch_(new TxScratch()) {}
    ~VehicleRegistryOwner() = default;
    VehicleRegistryOwner(const VehicleRegistryOwner&) = delete;
    VehicleRegistryOwner& operator=(const VehicleRegistryOwner&) = delete;

    // Backend lifetime management:
    // - bind_external_backend() switches cleanly to a borrowed external backend (or nullptr -> default).
    // - reset_for_reload() resets level instances while keeping an attached external backend across reloads.
    // - shutdown_final() explicitly unbinds any external backend on final runtime exit and restores default.
    void bind_external_backend(IItemReservationBackend* external_backend);
    bool unbind_external_backend(IItemReservationBackend* expected = nullptr, bool force_clear = true);
    void set_population_transaction_hook(IPopulationTransactionHook* hook) {
        tx_hook_ = hook;
        reg_.set_strict_carrier_eligibility(hook != nullptr);
    }
    const IPopulationTransactionHook* population_transaction_hook() const { return tx_hook_; }
    void reset_for_reload();
    void shutdown_final();

    void set_def_bank(const veh::DefBank* bank) { reg_.set_def_bank(bank); }
    const veh::DefBank* def_bank() const { return reg_.def_bank(); }
    const IItemReservationBackend* reservation_backend() const { return reg_.reservation_backend(); }
    bool has_external_backend() const { return reg_.has_external_backend(); }
    bool has_live_reservations() const { return reg_.has_live_reservations(); }
    bool has_recovery_needed() const { return reg_.has_recovery_needed(); }
    TransferError last_transfer_error() const { return reg_.last_transfer_error(); }

    // Coordinated mutations
    VehicleHandle register_fixed(int native_item, const char* def_id, int object_id,
                                 float x, float y, float z, float yaw, int room);
    VehicleHandle register_traffic(int native_item, const char* def_id, int object_id, int orig_quest_npc,
                                   float x, float y, float z, float yaw, int room);
    VehicleHandle acquire_carrier(const char* def_id, CarrierRole role, int bay_index, const char* spawn_id,
                                  float lara_x, float lara_z, float cam_fx, float cam_fz,
                                  float spawn_x, float spawn_y, float spawn_z, float spawn_yaw, int spawn_room,
                                  veh::GarageData* garage = nullptr,
                                  CarrierOccupiedFn occupied_fn = nullptr, void* occupied_ctx = nullptr);
    bool release_carrier(VehicleHandle h, veh::GarageData* garage = nullptr);
    bool bind_to_bay(VehicleHandle h, int bay, veh::GarageData& g);
    bool release_bay_binding(int bay, veh::GarageData& g, bool despawn_if_leased = true);
    bool mark_instance_wrecked(VehicleHandle h, veh::GarageData* g, bool* out_permanent_loss = nullptr);
    bool recover_bay_instance(int bay, veh::GarageData& g, float x, float y, float z, float yaw, int room);
    bool apply_direct_part_damage(VehicleHandle h, const veh::VehicleDef& def,
                                  const char* part_id, float amount, veh::DamageEvents& out_ev);

    // Transactional GarageData + VehicleRegistry (+ optional population actor/publication) execution:
    // rolls back full captured state generically on any failed action or rejected commit, while
    // distinguishing genuine unchanged no-op from failure.
    template <class ActionFn, class CommitFn>
    bool execute_garage_transaction(veh::GarageData& garage, ActionFn&& action, CommitFn&& commit,
                                    bool* out_changed = nullptr, TransferError* out_rollback_err = nullptr,
                                    TransactionOutcome* out_outcome = nullptr) {
        if (out_changed) *out_changed = false;
        if (out_rollback_err) *out_rollback_err = TransferError::None;
        if (out_outcome) *out_outcome = TransactionOutcome::ActionFailed;
        if (tx_in_flight_ || !tx_scratch_) {
            if (out_rollback_err) *out_rollback_err = TransferError::RollbackFailed;
            return false;
        }
        uint64_t pop_token = 0u;
        const bool have_pop = (tx_hook_ != nullptr);
        if (have_pop && !tx_hook_->begin_transaction_with_garage(pop_token, &garage)) {
            if (out_rollback_err) *out_rollback_err = TransferError::RollbackFailed;
            return false;
        }
        struct TxFlightGuard {
            bool& flag;
            explicit TxFlightGuard(bool& f) : flag(f) { flag = true; }
            ~TxFlightGuard() { flag = false; }
            TxFlightGuard(const TxFlightGuard&) = delete;
            TxFlightGuard& operator=(const TxFlightGuard&) = delete;
        } flight(tx_in_flight_);

        veh::GarageData& prior = tx_scratch_->prior;
        RegistrySnapshot& reg_prior = tx_scratch_->reg_prior;
        std::memcpy(&prior, &garage, sizeof(prior));
        reg_.take_snapshot(reg_prior);
        const bool changed = action();
        if (out_changed) *out_changed = changed;
        if (!changed) {
            const bool mutated = !garage_data_equal(garage, prior) ||
                                 !reg_.equals_snapshot(reg_prior) ||
                                 (have_pop && tx_hook_->transaction_mutated(pop_token));
            if (mutated) {
                if (out_changed) *out_changed = false;
                std::memcpy(&garage, &prior, sizeof(garage));
                const bool reg_ok = reg_.restore_snapshot(reg_prior);
                const bool pop_ok = have_pop ? tx_hook_->rollback_transaction(pop_token) : true;
                if (!reg_ok || !pop_ok) {
                    if (out_outcome) *out_outcome = TransactionOutcome::RollbackFailed;
                    if (out_rollback_err) {
                        *out_rollback_err = !reg_ok ? reg_.last_transfer_error() : TransferError::RollbackFailed;
                    }
                } else if (out_outcome) {
                    *out_outcome = TransactionOutcome::ActionFailed;
                }
                return false;
            }
            if (have_pop) {
                if (!tx_hook_->pre_commit_transaction_with_garage(pop_token, &garage)) {
                    std::memcpy(&garage, &prior, sizeof(garage));
                    const bool reg_ok = reg_.restore_snapshot(reg_prior);
                    const bool pop_ok = tx_hook_->rollback_transaction(pop_token);
                    if (!reg_ok || !pop_ok) {
                        if (out_outcome) *out_outcome = TransactionOutcome::RollbackFailed;
                        if (out_rollback_err) {
                            *out_rollback_err = !reg_ok ? reg_.last_transfer_error() : TransferError::RollbackFailed;
                        }
                    } else if (out_outcome) {
                        *out_outcome = TransactionOutcome::ActionFailed;
                    }
                    return false;
                }
                tx_hook_->commit_transaction(pop_token);
            }
            if (out_outcome) *out_outcome = TransactionOutcome::UnchangedNoOp;
            return true;
        }
        const bool pre_ok = !have_pop || tx_hook_->pre_commit_transaction_with_garage(pop_token, &garage);
        if (pre_ok && commit(garage, prior)) {
            if (have_pop) tx_hook_->commit_transaction(pop_token);
            if (out_outcome) *out_outcome = TransactionOutcome::Committed;
            return true;
        }
        if (!pre_ok && out_changed) *out_changed = false;
        std::memcpy(&garage, &prior, sizeof(garage));
        const bool reg_ok = reg_.restore_snapshot(reg_prior);
        const bool pop_ok = have_pop ? tx_hook_->rollback_transaction(pop_token) : true;
        if (!reg_ok || !pop_ok) {
            if (out_outcome) *out_outcome = TransactionOutcome::RollbackFailed;
            if (out_rollback_err) {
                *out_rollback_err = !reg_ok ? reg_.last_transfer_error() : TransferError::RollbackFailed;
            }
        } else if (out_outcome) {
            *out_outcome = pre_ok ? TransactionOutcome::CommitFailed : TransactionOutcome::ActionFailed;
        }
        return false;
    }

    // Coordinated read/query & ray-test helpers
    GunHitResult ray_test(float ox, float oy, float oz, float dx, float dy, float dz,
                          float max_dist, VehicleHandle ignore_handle = {}) const;
    VehicleInstance*       find(VehicleHandle h) { return reg_.find(h); }
    const VehicleInstance* find(VehicleHandle h) const { return reg_.find(h); }
    VehicleInstance*       find_by_id(uint32_t id);
    const VehicleInstance* find_by_id(uint32_t id) const;
    VehicleInstance*       find_by_item(int native_item) { return reg_.find_by_item(native_item); }
    const VehicleInstance* find_by_item(int native_item) const { return reg_.find_by_item(native_item); }
    VehicleInstance*       find_by_bay(int bay) { return reg_.find_by_bay(bay); }
    const VehicleInstance* find_by_bay(int bay) const { return reg_.find_by_bay(bay); }
    VehicleInstance*       find_by_def_oneoff(const char* def_id) { return reg_.find_by_def_oneoff(def_id); }

    bool is_leased_carrier(int native_item) const { return reg_.is_leased_carrier(native_item); }
    bool is_runtime_controlled(int native_item) const { return reg_.is_runtime_controlled(native_item); }
    const CarrierBackup* backup_for_item(int native_item) const { return reg_.backup_for_item(native_item); }
    int  leased_count() const { return reg_.leased_count(); }
    int  active_count() const { return reg_.active_count(); }
    int  slot_count() const { return reg_.slot_count(); }
    VehicleInstance*       slot(int i) { return reg_.slot(i); }
    const VehicleInstance* slot(int i) const { return reg_.slot(i); }
    void sync_item_mask() const { reg_.sync_item_mask(); }
    void take_snapshot(RegistrySnapshot& out) const { reg_.take_snapshot(out); }
    bool equals_snapshot(const RegistrySnapshot& snap) const { return reg_.equals_snapshot(snap); }
    bool restore_snapshot(const RegistrySnapshot& snap) {
        // Sealed whenever an external reservation backend or transaction hook is installed so
        // callers cannot bypass the hook and overwrite VehicleRegistry out from under population.
        if (reg_.has_external_backend() || tx_hook_ != nullptr) return false;
        return reg_.restore_snapshot(snap);
    }
    bool restore_snapshot_from_hook(uint64_t auth_nonce, const RegistrySnapshot& snap) {
        if (tx_hook_ == nullptr || auth_nonce == 0u) return false;
        if (!tx_hook_->authorize_owner_snapshot_restore(auth_nonce)) return false;
        return reg_.restore_snapshot(snap);
    }
    bool verify_invariants(const veh::GarageData* g = nullptr, std::string* out_err = nullptr) const {
        return reg_.verify_invariants(g, out_err);
    }

private:
    struct TxScratch {
        veh::GarageData  prior{};
        RegistrySnapshot reg_prior{};
    };
    VehicleRegistry             reg_{};
    IItemReservationBackend*    bound_external_ = nullptr;
    IPopulationTransactionHook* tx_hook_        = nullptr;
    std::unique_ptr<TxScratch>  tx_scratch_;
    bool                        tx_in_flight_   = false;
};

// Per-site rare/one-off natural spawn cooldown tracker (zero startup penalty on first visit;
// enforces exact kSpawnCooldownMin per (def_id, spawn_id) without cross-site lockouts).
struct RareSpawnCooldownTable {
    static constexpr int kMaxEntries = 32;
    struct Entry {
        char     def_id[32]   = {};
        char     spawn_id[24] = {};
        uint32_t last_tick    = 0u;
        bool     used         = false;
    };
    Entry entries[kMaxEntries]{};

    void  clear();
    float minutes_since(const char* def_id, const char* spawn_id, uint32_t cur_tick) const;
    void  record_spawn(const char* def_id, const char* spawn_id, uint32_t cur_tick);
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
    Invalid = 0, Spawn, Despawn, Cash, Damage, Burn, AimShot, Drive, Route, Bail, Exit, State, Garage, Pop
};

enum class VehGarageOp : uint8_t {
    None = 0, Claim, Release, Repair, Upgrade, Cover, Rebuild, Trial, State
};

struct VehCmd {
    VehCmdKind  kind = VehCmdKind::Invalid;
    VehGarageOp garage_op = VehGarageOp::None;
    char        def_id[32]   = {};
    char        part_id[32]  = {};
    char        script[128]  = {};
    int         inst_id      = -1;
    int         room         = 0;
    int         bay          = -1;
    int         trial_idx    = -1;
    veh::UpgradeSlot upgrade_slot = veh::UpgradeSlot::Engine;
    int32_t     pence        = 0;
    float       x_blk        = 0.0f;
    float       z_blk        = 0.0f;
    float       y_u          = 2560.0f;
    float       yaw_deg      = 0.0f;
    float       amount       = 0.0f;
    float       max_speed    = 95.0f;
    int         route_count  = 0;
    float       route_x[VehicleInstance::kMaxRoutePoints] = {}; // blocks
    float       route_z[VehicleInstance::kMaxRoutePoints] = {}; // blocks
};

bool parse_veh_command(const char* args, VehCmd& out);

// Pure C++ pure-pursuit waypoint steering controller for testctl `veh route`.
// Generates genuine veh::Input (gas, brake, steer) fed into veh::step() with zero teleportation.
// Returns true while the route is still active, false once arrived and halted.
bool compute_route_input(VehicleInstance& inst, const veh::VehicleDef& def, veh::Input& out_in);

// ---------------------------------------------------------------------------
// Car boarding/driving/exit 15-joint rider solver, 32-bone HD meshtree FK, and activity HUD/beacon helpers
// ---------------------------------------------------------------------------
enum class CarRiderPhase : uint8_t { Enter = 0, Drive = 1, Exit = 2 };

struct CarRiderPlan {
    bool    use_mot_clip = false;
    char    clip_name[48] = {};
    int     pdp_anim     = -1;
    int     enter_total  = 28;
    int16_t root_dx      = 0;
    int16_t root_dy      = 0;
    int16_t root_dz      = 0;
};

// Exact 80-byte 15-joint TR1 frame (byte-identical to first 80 bytes of street::Frame / anim 1408).
struct LaraRiderFrame {
    int16_t  bounds[6] = {};
    int16_t  root[3]   = {};
    int16_t  n         = 15;
    uint32_t rot[15]   = {};
};
static_assert(sizeof(LaraRiderFrame) == 80, "TR1 15-joint rider frame must be 80 bytes");

// Exact interior seat, steering wheel, pedal, doorway, and HD roofline geometry per vehicle model.
struct CarSeatRig {
    float seat_x             = 156.0f;
    float seat_y             = -162.0f;
    float seat_z             = 52.0f;
    float wheel_x            = 160.0f;
    float wheel_y            = -355.0f;
    float wheel_z            = 195.0f;
    float wheel_ax           = 0.0f;
    float wheel_ay           = -0.45f;
    float wheel_az           = 0.89f;
    float wheel_radius       = 64.0f;
    float pedal_y            = -118.0f;
    float pedal_z            = 320.0f;
    float entry_x            = 525.0f;
    float entry_z            = 45.0f;
    float sill_y             = -85.0f;
    float roof_outer_y       = -548.4f;
    float roof_inner_y       = -529.0f;
    float seat_cushion_y     = -165.0f;
    float pelvis_recline_deg = 8.0f;
    float torso_recline_deg  = 12.0f;
    float head_pitch_deg     = -14.0f;
    float half_width         = 358.0f;
    int   enter_ticks        = 20;
};

// Forward-kinematics evaluation of a packed 15-joint Lara frame (using exact GYM.PHD rig-0 offsets).
struct LaraPoseEval {
    float joint[15][3]    = {}; // world/car-local XYZ of all 15 joints (0=pelvis, 3=Lfoot, 6=Rfoot, 7=torso, 10=Rhand, 13=Lhand, 14=head)
    float head_crown_cl_y = 0.0f; // Classic head top (-89 u along head up-axis)
    float head_crown_hd_y = 0.0f; // HD hair/crown top (-118 u along head up-axis)
};

CarSeatRig car_seat_rig(int object_id, const veh::VehicleDef* def = nullptr);
float door_open_curve(float frame_f, int enter_total);
void  shift_packed_frame_root(int16_t bounds[6], int16_t root[3], int16_t dx, int16_t dy, int16_t dz);
CarRiderPlan select_car_rider_plan(int object_id, const veh::SeatDef* seat, int enter_side,
                                   CarRiderPhase phase, int frame_idx, bool has_mot_clips);
bool  solve_car_rider_frame(const CarSeatRig& rig, int enter_side, CarRiderPhase phase,
                            float frame_f, float steer, LaraRiderFrame& out);
bool  solve_car_walk_frame(float walk_phase_rad, LaraRiderFrame& out);
bool  solve_car_walk_frame_local(float walk_phase_rad, float car_lx, float car_lz, float rel_yaw_rad,
                                 LaraRiderFrame& out);
// Kingsmere's vehicles (km_*) borrow the clips of the mod's saloon and off-roader: a frame moved to their own seat and flank.
void  fit_rider(const class CarClipBank& bank, const char* def_id, const CarSeatRig& rig, int side, LaraRiderFrame& f);
bool  eval_lara_frame_pose(const LaraRiderFrame& frame, LaraPoseEval& out);

// Kimodo / animtool named car clips (MOT1 binary + motions.json / clip_events.json door timing).
// Clip naming: `car.<model>.<enter|drive|exit>.<left|right>` for rig=0 (15-joint Lara).
// Fallback to procedural solve_car_rider_frame() whenever a model or phase has no clip.
struct CarDoorEventTiming {
    bool  has_events  = false;
    float open_start  = -1.0f;
    float open_full   = -1.0f;
    float close_start = -1.0f;
    float close_done  = -1.0f;
    char  door_id[16] = {}; // e.g. "door_fr" / "door_fl"
};

struct CarMotClip {
    char                        name[48] = {};
    int                         contact  = -1;
    bool                        loop     = false;
    CarDoorEventTiming          door{};
    std::vector<LaraRiderFrame> frames;

    int size() const { return static_cast<int>(frames.size()); }
    const LaraRiderFrame& at(int tick) const {
        if (frames.empty()) {
            static const LaraRiderFrame kEmpty{};
            return kEmpty;
        }
        if (tick <= 0) return frames.front();
        const int n = static_cast<int>(frames.size());
        if (loop) return frames[static_cast<size_t>(tick % n)];
        return frames[static_cast<size_t>(tick < n ? tick : (n - 1))];
    }
};

class CarClipBank {
public:
    void   clear();
    bool   empty() const { return clips_.empty(); }
    size_t clip_count() const { return clips_.size(); }
    size_t event_track_count() const;

    // Parse MOT1 binary bytes (`car_clips.mot`); accepts standalone pdpBytes header values and
    // imports all rig=0, 15-joint clips while skipping non-Lara rigs cleanly.
    bool load_mot_bytes(const uint8_t* data, size_t len);
    // Import a single 15-joint rig-0 clip (e.g. from already-loaded GYM.MOT poses::bank()).
    bool insert_clip(const char* name, int contact, bool loop, const LaraRiderFrame* frames, int count);
    // Parse door timing events from `car_clips.motions.json` or `clip_events.json`.
    bool load_events_json(const char* json_text, size_t len);

    const CarMotClip* find_by_name(const char* name) const;
    static const char* canonical_clip_model(const char* def_id);
    const CarMotClip* find_clip(const char* def_id, CarRiderPhase phase, int side) const;
    // Query seated drive target root in car-local space (from drive clip if loaded, else false).
    bool drive_seat_root(const char* def_id, int side, float out_root[3]) const;

private:
    std::map<std::string, CarMotClip>         clips_;
    std::map<std::string, CarDoorEventTiming> pending_events_;
};

float evaluate_clip_door_curve(float frame_f, int total_frames, const CarDoorEventTiming& timing);
void  blend_rider_frames(const LaraRiderFrame& a, const LaraRiderFrame& b, float t, LaraRiderFrame& out);
bool  sample_car_rider_clip(const CarClipBank& bank, const char* def_id, const CarSeatRig& rig,
                            int enter_side, CarRiderPhase phase, int phase_tick, float steer,
                            const LaraRiderFrame* exit_from_drive,
                            LaraRiderFrame& out, float* out_door_open = nullptr,
                            int* out_total_ticks = nullptr, bool* out_used_clip = nullptr);

// Exact TR1 item transform helpers (RotYXZ = Ry(yaw) * Rx(pitch) * Rz(roll)) for ride_log & veh state.
void  car_local_to_world(float car_x, float car_y, float car_z, float yaw, float pitch, float roll,
                         float lx, float ly, float lz, float& wx, float& wy, float& wz);
void  world_to_car_local(float car_x, float car_y, float car_z, float yaw, float pitch, float roll,
                         float wx, float wy, float wz, float& lx, float& ly, float& lz);
void  compute_lara_seat_offset(float lara_x, float lara_y, float lara_z,
                               float lara_yaw, float lara_pitch, float lara_roll,
                               int16_t root_x, int16_t root_y, int16_t root_z,
                               float car_x, float car_y, float car_z,
                               float car_yaw, float car_pitch, float car_roll,
                               const CarSeatRig& rig,
                               float out_seat_w[3], float out_off_car[3]);

// Replay TR1 linear meshtree onto float[n][12] skinning matrices (preserving out[0..11] bone-0 transform).
// Bind-pose TRM vertices are transformed by R_skin[k] = R_0 * R_k, t_skin[k] = t_0 + R_0 * (pos_k - R_k * piv_k).
bool compute_vehicle_skin_matrices(float* out_matrices, int nmeshes, const int32_t* tree_words,
                                   uint32_t mesh_bits,
                                   const float local_rot[][3], const float local_trans[][3]);

// Post-step runtime stabilization: caps anomalous velocity, suppresses flat-road pitch/lift
// wheelie feedback without altering airborne jumps/slopes, and guards against NO_HEIGHT walls/voids.
void stabilize_vehicle_step(veh::SimState& s, const veh::VehicleDef& def, veh::WorldQuery& world,
                            float prev_x, float prev_y, float prev_z);

// Format live activity HUD banner text and emit 3D checkpoint beacon billboards.
bool format_activity_hud(const veh::ActivityState& st, char* out, size_t out_cap);
// The same line in the player's language, and what came of the run: medal 1..3 with its time and purse, or 0 when the
// time ran out. best_ticks is the record before this run (0: none).
bool activity_line(const veh::ActivityState& st, bool korean, wchar_t* out, size_t out_cap);
const wchar_t* activity_name(const veh::ActivityDef& def, bool korean, wchar_t (&buf)[96]);
bool activity_result_line(const veh::ActivityDef& def, int medal, int ticks, int best_ticks, int pence, bool korean,
                          wchar_t* out, size_t out_cap);
int  emit_checkpoint_beacon_billboards(const veh::ActivityState& st, uint32_t tick,
                                       FxBillboard* out, int max_out, float ground_y = 2560.0f);

}} // namespace trmod::veh_rt
