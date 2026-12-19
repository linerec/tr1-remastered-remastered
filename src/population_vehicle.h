// Population-core vehicle integration adapter:
//   - PopulationItemReservationBackend: implements trmod::veh_rt::IItemReservationBackend
//     on top of PopulationManager's single native item ownership table (0..254).
//   - Thin external vehicle actor registration/role/pose bridge keyed by VehicleHandle {id, gen}
//     and VehicleRoleKind (Traffic, ParkedCommon, PlayerDriven, OwnedOrOneOff, FixedResident).
//
// Scope boundary: garage bays, one-off persistence/uniqueness, save files (VEH1/VEH2),
// wreck/recovery/claim/release events, and Special/rare/one-off spawning live exclusively in
// src/vehicle_garage.{h,cpp} and src/vehicle_pool.{h,cpp} (VehicleRegistry). This header never
// creates, destroys, persists, or changes the ownership of a one-off or owned car.
//
// Pure C++ offline core with zero Win32/game dependencies; safe to include alongside <windows.h>.
#pragma once
#include "population.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>

// Interface trmod::veh_rt::VehicleHandle and trmod::veh_rt::IItemReservationBackend live in
// src/vehicle_pool.h (from the vintegrate job). Include it directly when present on the include
// path; otherwise declare only the exact matching interface so standalone offline builds compile
// without cross-branch dependencies.
#if defined(__has_include)
#if __has_include("vehicle_pool.h")
#include "vehicle_pool.h"
#define TRMOD_POP_HAS_VEHICLE_POOL_H 1
#endif
#endif

#if !defined(TRMOD_POP_HAS_VEHICLE_POOL_H) && !defined(TRMOD_VEH_RT_ITEM_RESERVATION_BACKEND_DEFINED)
#define TRMOD_VEH_RT_ITEM_RESERVATION_BACKEND_DEFINED 1
namespace trmod {
namespace veh_rt {

struct VehicleHandle {
    uint32_t id  = 0;
    uint32_t gen = 0;

    bool valid() const { return id != 0u; }
    bool operator==(const VehicleHandle& o) const { return id == o.id && gen == o.gen; }
    bool operator!=(const VehicleHandle& o) const { return !(*this == o); }
};

struct IItemReservationBackend {
    virtual ~IItemReservationBackend() {}
    virtual bool is_protected(int native_item) const = 0;
    virtual bool reserve(VehicleHandle owner, int native_item) = 0;
    virtual bool release(VehicleHandle owner, int native_item) = 0;
    virtual VehicleHandle owner_of(int native_item) const = 0;
    virtual void reset() = 0;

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

}  // namespace veh_rt
}  // namespace trmod
#endif

namespace trmod {
namespace scale {

// Adapter implementing trmod::veh_rt::IItemReservationBackend directly on top of
// PopulationManager's single authoritative native item ownership table (0..254).
class PopulationItemReservationBackend : public trmod::veh_rt::IItemReservationBackend {
public:
    PopulationItemReservationBackend() = default;
    explicit PopulationItemReservationBackend(PopulationManager& pop) : pop_(&pop) {}

    void bind(PopulationManager* pop) { pop_ = pop; }
    PopulationManager* manager() const { return pop_; }

    bool is_protected(int native_item) const override {
        if (!pop_ || native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) return true;
        return pop_->is_item_protected_for_vehicle(static_cast<int16_t>(native_item));
    }

    bool reserve(trmod::veh_rt::VehicleHandle owner, int native_item) override {
        if (!pop_ || !owner.valid() || native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) {
            return false;
        }
        return pop_->reserve_external_vehicle_item(owner.id, owner.gen,
                                                   static_cast<int16_t>(native_item));
    }

    bool release(trmod::veh_rt::VehicleHandle owner, int native_item) override {
        if (!pop_ || !owner.valid() || native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) {
            return false;
        }
        return pop_->release_external_vehicle_item(owner.id, owner.gen,
                                                   static_cast<int16_t>(native_item));
    }

    trmod::veh_rt::VehicleHandle owner_of(int native_item) const override {
        trmod::veh_rt::VehicleHandle h{};
        if (!pop_ || native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS) return h;
        uint32_t id = 0, gen = 0;
        if (pop_->external_vehicle_owner_of(static_cast<int16_t>(native_item), id, gen)) {
            h.id = id;
            h.gen = gen;
        }
        return h;
    }

    void reset() override {
        if (pop_) pop_->reset_external_vehicle_reservations();
    }

private:
    PopulationManager* pop_ = nullptr;
};

// Descriptor for registering an externally-owned vehicle (from VehicleRegistry) into
// PopulationManager for spatial indexing, LOD tiers, and snapshot publication.
struct ExternalVehicleDesc {
    trmod::veh_rt::VehicleHandle handle{};
    EntityId        entity_id            = INVALID_ID;  // INVALID_ID -> derived deterministically from handle
    VehicleRoleKind role                 = VehicleRoleKind::ParkedCommon;
    int16_t         reserved_native_item = -1;          // >= 0 when reserved externally via IItemReservationBackend
    int16_t         object_id            = 139;
    uint16_t        archetype_id         = 0;
    WorldPos        pos{};
    int16_t         layer                = 0;
    float           yaw_rad              = 0.0f;
    int32_t         half_x               = 410;
    int32_t         half_y               = 380;
    int32_t         half_z               = 910;
    uint8_t         livery_rgb[3]        = {200, 200, 200};
    uint8_t         accent_rgb[3]        = {200, 200, 200};
    uint32_t        route_id             = POP_INVALID_ROUTE;
    double          route_phase          = 0.0;
    uint32_t        extra_pin_flags      = PIN_NONE;
};

// Deterministic 64-bit EntityId derived from a valid VehicleHandle {id, gen}.
inline EntityId external_vehicle_entity_id(trmod::veh_rt::VehicleHandle h) {
    if (!h.valid()) return INVALID_ID;
    return (static_cast<uint64_t>(h.id) << 32) | static_cast<uint64_t>(h.gen);
}

// Narrowing-free conversion from runtime float coordinates to 64-bit WorldPos.
inline WorldPos world_pos_from_float(float x, float y, float z) {
    return WorldPos{
        static_cast<int64_t>(std::llround(static_cast<double>(x))),
        static_cast<int64_t>(std::llround(static_cast<double>(y))),
        static_cast<int64_t>(std::llround(static_cast<double>(z)))
    };
}

// Register an externally-owned vehicle actor into PopulationManager.
// OwnedOrOneOff and PlayerDriven roles are automatically pinned and never evicted or retired.
inline EntityId register_external_vehicle(PopulationManager& pop, const ExternalVehicleDesc& desc) {
    if (!desc.handle.valid() || desc.role == VehicleRoleKind::None || desc.object_id <= 0) {
        return INVALID_ID;
    }
    const EntityId eid = (desc.entity_id != INVALID_ID)
                       ? desc.entity_id
                       : external_vehicle_entity_id(desc.handle);
    if (eid == INVALID_ID) return INVALID_ID;

    ActorSpawnDesc ad{};
    ad.entity_id         = eid;
    ad.external_id       = desc.handle.id;
    ad.external_gen      = desc.handle.gen;
    ad.kind              = ActorKind::Vehicle;
    ad.vehicle_role      = desc.role;
    ad.pool_kind         = SlotPoolKind::Vehicle;
    ad.pos               = desc.pos;
    ad.layer             = desc.layer;
    ad.yaw_rad           = desc.yaw_rad;
    ad.half_x            = desc.half_x;
    ad.half_y            = desc.half_y;
    ad.half_z            = desc.half_z;
    ad.object_id         = desc.object_id;
    ad.archetype_id      = desc.archetype_id;
    std::memcpy(ad.livery_rgb, desc.livery_rgb, 3);
    std::memcpy(ad.accent_rgb, desc.accent_rgb, 3);
    ad.route_id          = desc.route_id;
    ad.route_phase       = desc.route_phase;
    ad.pin_flags         = desc.extra_pin_flags;
    if (desc.role == VehicleRoleKind::OwnedOrOneOff) {
        ad.pin_flags |= PIN_OWNED_VEHICLE;
    } else if (desc.role == VehicleRoleKind::PlayerDriven) {
        ad.pin_flags |= PIN_PLAYER_VEHICLE;
    }
    ad.fixed_native      = (desc.reserved_native_item >= 0);
    ad.fixed_item_index  = desc.reserved_native_item;
    ad.ambient           = (desc.role == VehicleRoleKind::Traffic && !ad.fixed_native);
    ad.carrier_evictable = (desc.role == VehicleRoleKind::Traffic && !ad.fixed_native);

    return pop.register_actor(ad) ? eid : INVALID_ID;
}

// Atomically change an externally-registered vehicle's role (and optionally pose/layer/yaw),
// rejecting stale VehicleHandle {id, gen} values and capturing any live route pose before change.
inline bool update_external_vehicle_role(PopulationManager& pop, EntityId eid,
                                         trmod::veh_rt::VehicleHandle handle,
                                         VehicleRoleKind new_role,
                                         const WorldPos* optional_new_pos = nullptr,
                                         int16_t optional_layer = INT16_MIN,
                                         float optional_yaw_rad = 0.0f) {
    if (!handle.valid()) return false;
    return pop.set_vehicle_role(eid, new_role, handle.id, handle.gen,
                                optional_new_pos, optional_layer, optional_yaw_rad);
}

// Update an externally-registered vehicle's pose/layer only when handle {id, gen} matches.
inline bool update_external_vehicle_pose(PopulationManager& pop, EntityId eid,
                                         trmod::veh_rt::VehicleHandle handle,
                                         WorldPos pos, int16_t layer, float yaw_rad,
                                         float vx = 0.0f, float vy = 0.0f, float vz = 0.0f) {
    if (!handle.valid()) return false;
    return pop.set_actor_pose_checked(eid, handle.id, handle.gen, pos, layer, yaw_rad, vx, vy, vz);
}

// Unregister an externally-registered vehicle actor only when handle {id, gen} matches.
// Preserves any IItemReservationBackend item reservation until VehicleRegistry calls release().
inline bool unregister_external_vehicle(PopulationManager& pop, EntityId eid,
                                        trmod::veh_rt::VehicleHandle handle) {
    if (!handle.valid()) return false;
    const WorldActor* a = pop.find_actor(eid);
    if (!a || a->kind != ActorKind::Vehicle ||
        a->external_id != handle.id || a->external_gen != handle.gen) {
        return false;
    }
    return pop.unregister_actor(eid);
}

// Standalone RAII guard ensuring an external reservation backend resets cleanly on scope exit.
class ScopedExternalReservationGuard {
public:
    explicit ScopedExternalReservationGuard(PopulationItemReservationBackend& backend)
        : backend_(&backend) {}
    ~ScopedExternalReservationGuard() {
        if (backend_) backend_->reset();
    }
    ScopedExternalReservationGuard(const ScopedExternalReservationGuard&) = delete;
    ScopedExternalReservationGuard& operator=(const ScopedExternalReservationGuard&) = delete;

    void disarm() { backend_ = nullptr; }

private:
    PopulationItemReservationBackend* backend_ = nullptr;
};

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
// Outcome code for coordinated registry + population operations.
enum class WiredOpStatus : uint8_t {
    Ok                = 0,
    InvalidArgs       = 1,
    PreFlightConflict = 2,
    ReserveRefused    = 3,
    ReleaseRefused    = 4,
    RollbackFailed    = 5,
    AttachFailed      = 6,
    RecoveryBlocked   = 7,
};

// Persistent recovery record created whenever a compensating release/restore/reattach fails.
// Preserves full original identity (loan handle, definition, patrol, bay, garage flags) across
// backup-evidence merges and persists until explicit checked repair or reload/reinit.
struct WiredRecoveryRecord {
    bool                         active                 = false;
    int                          native_item            = -1;
    trmod::veh_rt::VehicleHandle loan_handle{};
    trmod::veh_rt::VehicleHandle patrol_handle{};
    VehicleRoleKind              loan_role              = VehicleRoleKind::OwnedOrOneOff;
    int16_t                      loan_layer             = 0;
    trmod::veh_rt::CarrierRole   carrier_role           = trmod::veh_rt::CarrierRole::RareSpawn;
    int                          bay_index              = -1;
    WiredOpStatus                reason                 = WiredOpStatus::Ok;
    bool                         garage_dirty           = false;
    bool                         actor_missing          = false;
    bool                         has_saved_garage_flags = false;
    bool                         saved_world_live       = false;
    uint8_t                      saved_one_off_state    = 0u;
    bool                         saved_bay_occupied     = false;
    char                         def_id[64]{};
};

namespace detail {

inline bool pop_veh_ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        unsigned char ca = static_cast<unsigned char>(*a);
        unsigned char cb = static_cast<unsigned char>(*b);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

inline void merge_recovery_record(WiredRecoveryRecord& dst, const WiredRecoveryRecord& src) {
    dst.active = true;
    if (dst.native_item < 0 && src.native_item >= 0) dst.native_item = src.native_item;
    if (!dst.loan_handle.valid() && src.loan_handle.valid()) {
        dst.loan_handle = src.loan_handle;
        dst.loan_role = src.loan_role;
        dst.loan_layer = src.loan_layer;
        dst.carrier_role = src.carrier_role;
        dst.bay_index = src.bay_index;
    } else if (dst.bay_index < 0 && src.bay_index >= 0) {
        dst.bay_index = src.bay_index;
    }
    if (!dst.patrol_handle.valid() && src.patrol_handle.valid()) {
        dst.patrol_handle = src.patrol_handle;
    }
    if (dst.def_id[0] == '\0' && src.def_id[0] != '\0') {
        std::memcpy(dst.def_id, src.def_id, sizeof(dst.def_id));
        dst.def_id[sizeof(dst.def_id) - 1] = '\0';
    }
    if (dst.reason == WiredOpStatus::Ok && src.reason != WiredOpStatus::Ok) {
        dst.reason = src.reason;
    }
    dst.garage_dirty = dst.garage_dirty || src.garage_dirty;
    dst.actor_missing = dst.actor_missing || src.actor_missing;
    if (!dst.has_saved_garage_flags && src.has_saved_garage_flags) {
        dst.has_saved_garage_flags = true;
        dst.saved_world_live = src.saved_world_live;
        dst.saved_one_off_state = src.saved_one_off_state;
        dst.saved_bay_occupied = src.saved_bay_occupied;
    }
}

inline bool garage_data_equal(const trmod::veh::GarageData& a,
                              const trmod::veh::GarageData& b) {
    static_assert(std::is_trivially_copyable<trmod::veh::GarageData>::value,
                  "GarageData must be trivially copyable for snapshot comparison");
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}

inline bool is_instance_runtime_controlled(const trmod::veh_rt::VehicleInstance& inst) {
    return inst.occupied_by_player || inst.bay_index >= 0 || inst.owner_npc >= 0 ||
           inst.script_active || inst.route_active || inst.sim.coasting_empty ||
           inst.wrecked_shell || inst.health.fire_stage >= trmod::veh::FireStage::EngineFire;
}

inline bool registry_outside_focus_frustum(const CameraView& view, WorldPos check_pos) {
    const float flen = std::hypot(view.forward_x, view.forward_z);
    const float fx = (flen > 1e-4f) ? (view.forward_x / flen) : 0.0f;
    const float fz = (flen > 1e-4f) ? (view.forward_z / flen) : 1.0f;
    const float dx = static_cast<float>(detail::delta_d(check_pos.x, view.focus_pos.x));
    const float dz = static_cast<float>(detail::delta_d(check_pos.z, view.focus_pos.z));
    const float d2 = dx * dx + dz * dz;
    const float dot = dx * fx + dz * fz;
    if (dot <= 0.0f) return true;
    constexpr float kCosHalfFovSq = 0.329f; // matches VehicleRegistry::pick_farthest_carrier
    return d2 > 1.0f && (dot * dot) < (kCosHalfFovSq * d2);
}

inline void vehicle_def_extents(const trmod::veh::VehicleDef* def,
                                int32_t& out_hx, int32_t& out_hy, int32_t& out_hz) {
    out_hx = 410;
    out_hy = 380;
    out_hz = 910;
    if (!def) return;
    if (def->body.half_width > 50.0f) out_hx = static_cast<int32_t>(std::lround(def->body.half_width));
    if (def->body.height > 50.0f) out_hy = static_cast<int32_t>(std::lround(def->body.height * 0.5f));
    const float max_len = (std::max)(def->body.front, def->body.rear);
    if (max_len > 50.0f) out_hz = static_cast<int32_t>(std::lround(max_len));
}

template <typename T, typename = void>
struct has_pop_tx_hook : std::false_type {};

template <typename T>
struct has_pop_tx_hook<
    T,
    decltype((void)std::declval<T&>().population_transaction_hook(),
             (void)std::declval<T&>().set_population_transaction_hook(nullptr),
             void())> : std::true_type {};

template <typename T, typename = void>
struct has_owner_hook_restore : std::false_type {};

template <typename T>
struct has_owner_hook_restore<
    T,
    decltype((void)std::declval<const T&>().take_snapshot(
                 std::declval<trmod::veh_rt::RegistrySnapshot&>()),
             (void)std::declval<T&>().restore_snapshot_from_hook(
                 uint64_t{},
                 std::declval<const trmod::veh_rt::RegistrySnapshot&>()),
             void())> : std::true_type {};

template <typename T, typename = void>
struct has_owner_plain_snapshot : std::false_type {};

template <typename T>
struct has_owner_plain_snapshot<
    T,
    decltype((void)std::declval<const T&>().take_snapshot(
                 std::declval<trmod::veh_rt::RegistrySnapshot&>()),
             (void)std::declval<T&>().restore_snapshot(
                 std::declval<const trmod::veh_rt::RegistrySnapshot&>()),
             void())> : std::true_type {};

template <typename T>
struct has_owner_snapshot
    : std::integral_constant<bool, has_owner_hook_restore<T>::value || has_owner_plain_snapshot<T>::value> {};

template <typename Owner>
inline bool owner_take_snapshot_impl(const Owner& o,
                                     trmod::veh_rt::RegistrySnapshot& out,
                                     std::true_type) {
    o.take_snapshot(out);
    return true;
}

template <typename Owner>
inline bool owner_take_snapshot_impl(const Owner&,
                                     trmod::veh_rt::RegistrySnapshot&,
                                     std::false_type) {
    return false;
}

template <typename Owner>
inline bool owner_take_snapshot(const Owner& o, trmod::veh_rt::RegistrySnapshot& out) {
    return owner_take_snapshot_impl(o, out, has_owner_snapshot<Owner>{});
}

template <typename Owner>
inline bool owner_restore_plain_impl(Owner& o,
                                     const trmod::veh_rt::RegistrySnapshot& snap,
                                     std::true_type) {
    return o.restore_snapshot(snap);
}

template <typename Owner>
inline bool owner_restore_plain_impl(Owner&,
                                     const trmod::veh_rt::RegistrySnapshot&,
                                     std::false_type) {
    return false;
}

template <typename Owner>
inline bool owner_restore_auth_impl(Owner& o,
                                    uint64_t auth_nonce,
                                    const trmod::veh_rt::RegistrySnapshot& snap,
                                    std::true_type) {
    return o.restore_snapshot_from_hook(auth_nonce, snap);
}

template <typename Owner>
inline bool owner_restore_auth_impl(Owner& o,
                                    uint64_t,
                                    const trmod::veh_rt::RegistrySnapshot& snap,
                                    std::false_type) {
    return owner_restore_plain_impl(o, snap, has_owner_plain_snapshot<Owner>{});
}

template <typename Owner>
inline bool owner_restore_snapshot_auth(Owner& o,
                                        uint64_t auth_nonce,
                                        const trmod::veh_rt::RegistrySnapshot& snap) {
    return owner_restore_auth_impl(o, auth_nonce, snap, has_owner_hook_restore<Owner>{});
}

template <typename T, typename = void>
struct has_owner_equals_snapshot : std::false_type {};

template <typename T>
struct has_owner_equals_snapshot<
    T,
    decltype((void)std::declval<const T&>().equals_snapshot(
                 std::declval<const trmod::veh_rt::RegistrySnapshot&>()),
             void())> : std::true_type {};

template <typename Owner>
inline bool owner_equals_snapshot_impl(const Owner& o,
                                       const trmod::veh_rt::RegistrySnapshot& snap,
                                       std::true_type) {
    return o.equals_snapshot(snap);
}

template <typename Owner>
inline bool owner_equals_snapshot_impl(const Owner&,
                                       const trmod::veh_rt::RegistrySnapshot&,
                                       std::false_type) {
    return true;
}

template <typename Owner>
inline bool owner_equals_snapshot(const Owner& o,
                                  const trmod::veh_rt::RegistrySnapshot& snap) {
    return owner_equals_snapshot_impl(o, snap, has_owner_equals_snapshot<Owner>{});
}

template <typename Hook, typename = void>
struct has_pre_commit_hook : std::false_type {};

template <typename Hook>
struct has_pre_commit_hook<
    Hook,
    decltype((void)std::declval<Hook&>().pre_commit_transaction(uint64_t{}), void())>
    : std::true_type {};

template <typename Hook, typename = void>
struct has_garage_pre_commit_hook : std::false_type {};

template <typename Hook>
struct has_garage_pre_commit_hook<
    Hook,
    decltype((void)std::declval<Hook&>().begin_transaction_with_garage(
                 std::declval<uint64_t&>(), static_cast<const trmod::veh::GarageData*>(nullptr)),
             (void)std::declval<Hook&>().pre_commit_transaction_with_garage(
                 uint64_t{}, static_cast<const trmod::veh::GarageData*>(nullptr)),
             (void)std::declval<const Hook&>().transaction_mutated(uint64_t{}),
             (void)std::declval<const Hook&>().authorize_owner_snapshot_restore(uint64_t{}),
             void())>
    : std::true_type {};

template <typename Coord, typename Hook,
          bool HasPreCommit = has_pre_commit_hook<Hook>::value,
          bool HasGaragePre = has_garage_pre_commit_hook<Hook>::value>
struct OwnerTxHookBase : public Hook {
    Coord* coord = nullptr;

    bool begin_transaction(uint64_t& out_token) override {
        return coord ? coord->begin_transaction(out_token) : false;
    }
    void commit_transaction(uint64_t token) override {
        if (coord) coord->commit_transaction(token);
    }
    bool rollback_transaction(uint64_t token) override {
        return coord ? coord->rollback_transaction(token) : false;
    }
};

template <typename Coord, typename Hook>
struct OwnerTxHookBase<Coord, Hook, true, false> : public Hook {
    Coord* coord = nullptr;

    bool begin_transaction(uint64_t& out_token) override {
        return coord ? coord->begin_transaction(out_token) : false;
    }
    bool pre_commit_transaction(uint64_t token) override {
        return coord ? coord->pre_commit_transaction(token, nullptr) : false;
    }
    void commit_transaction(uint64_t token) override {
        if (coord) coord->commit_transaction(token);
    }
    bool rollback_transaction(uint64_t token) override {
        return coord ? coord->rollback_transaction(token) : false;
    }
};

template <typename Coord, typename Hook>
struct OwnerTxHookBase<Coord, Hook, true, true> : public Hook {
    Coord* coord = nullptr;

    bool begin_transaction(uint64_t& out_token) override {
        return coord ? coord->begin_transaction(out_token, nullptr) : false;
    }
    bool begin_transaction_with_garage(uint64_t& out_token,
                                       const trmod::veh::GarageData* garage) override {
        return coord ? coord->begin_transaction(out_token, garage) : false;
    }
    bool pre_commit_transaction(uint64_t token) override {
        return coord ? coord->pre_commit_transaction(token, nullptr) : false;
    }
    bool pre_commit_transaction_with_garage(uint64_t token,
                                            const trmod::veh::GarageData* garage) override {
        return coord ? coord->pre_commit_transaction(token, garage) : false;
    }
    bool transaction_mutated(uint64_t token) const override {
        return coord ? coord->transaction_mutated(token) : false;
    }
    bool authorize_owner_snapshot_restore(uint64_t nonce) const override {
        return coord ? coord->authorize_owner_snapshot_restore(nonce) : false;
    }
    void commit_transaction(uint64_t token) override {
        if (coord) coord->commit_transaction(token);
    }
    bool rollback_transaction(uint64_t token) override {
        return coord ? coord->rollback_transaction(token) : false;
    }
};

template <typename Coord, typename Owner, bool HasHook = has_pop_tx_hook<Owner>::value>
struct OwnerTxHookAdapter {
    void bind(Coord&, Owner&) {}
    void unbind(Owner&) {}
    bool installed(const Owner&) const { return false; }
    const void* raw_ptr() const { return nullptr; }
};

template <typename Coord, typename Owner>
struct OwnerTxHookAdapter<Coord, Owner, true>
    : public OwnerTxHookBase<
          Coord,
          typename std::remove_const<
              typename std::remove_pointer<
                  decltype(std::declval<Owner&>().population_transaction_hook())>::type>::type> {
    using HookType = typename std::remove_const<
        typename std::remove_pointer<
            decltype(std::declval<Owner&>().population_transaction_hook())>::type>::type;
    using Base = OwnerTxHookBase<Coord, HookType>;

    void bind(Coord& c, Owner& o) {
        Base::coord = &c;
        o.set_population_transaction_hook(this);
    }
    void unbind(Owner& o) {
        if (o.population_transaction_hook() == this) {
            o.set_population_transaction_hook(nullptr);
        }
        Base::coord = nullptr;
    }
    bool installed(const Owner& o) const {
        return o.population_transaction_hook() == this;
    }
    const HookType* raw_ptr() const { return this; }
};

}  // namespace detail

// Saved per-vehicle population binding so carrier suspension/resumption, rollback, and
// coordinated snapshot restore preserve full actor metadata without heap allocation.
struct SavedExternalActorBinding {
    struct SyncWatermark {
        bool     has_synced_pose = false;
        WorldPos last_pop_pos{};
        float    last_pop_yaw    = 0.0f;
        float    last_pop_vx     = 0.0f;
        float    last_pop_vy     = 0.0f;
        float    last_pop_vz     = 0.0f;
        float    last_sim_x      = 0.0f;
        float    last_sim_y      = 0.0f;
        float    last_sim_z      = 0.0f;
        float    last_sim_yaw    = 0.0f;
        float    last_sim_vx     = 0.0f;
        float    last_sim_vy     = 0.0f;
        float    last_sim_vz     = 0.0f;
    };

    bool                         valid                  = false;
    trmod::veh_rt::VehicleHandle handle{};
    VehicleRoleKind              role                   = VehicleRoleKind::Traffic;
    int16_t                      layer                  = 0;
    int16_t                      fixed_item_index       = -1;
    int16_t                      object_id              = 0;
    int32_t                      half_x                 = 410;
    int32_t                      half_y                 = 380;
    int32_t                      half_z                 = 910;
    uint8_t                      livery_rgb[3]{};
    uint8_t                      accent_rgb[3]{};
    uint32_t                     route_id               = POP_INVALID_ROUTE;
    double                       route_phase            = 0.0;
    WorldPos                     pos{};
    float                        yaw_rad                = 0.0f;
    float                        vx                     = 0.0f;
    float                        vy                     = 0.0f;
    float                        vz                     = 0.0f;
    float                        cur_speed_u            = 0.0f;
    float                        lateral_offset_u       = 0.0f;
    bool                         speed_init             = false;
    uint32_t                     extra_pin_flags        = PIN_NONE;
    bool                         manual_route_suspended = false;
    uint16_t                     wait_ticks             = 0;
    uint16_t                     yield_reverse_ticks    = 0;
    uint16_t                     deadlock_go_ticks      = 0;
    bool                         wait_blocked_static    = false;
    bool                         wait_blocked_same_dir  = false;
    EntityId                     yield_for_entity       = INVALID_ID;
    double                       progress_anchor_phase  = 0.0;
    uint16_t                     no_progress_ticks      = 0;
    bool                         was_active             = false;
    SimTier                      was_tier               = SimTier::Tier3;
    SyncWatermark                watermark{};
};

// Explicit transaction outcome distinguishing committed change, genuine unchanged no-op,
// failed/refused action, commit rejection, and failed rollback.
enum class WiredTxOutcome : uint8_t {
    Committed      = 0,
    UnchangedNoOp  = 1,
    ActionFailed   = 2,
    CommitFailed   = 3,
    RollbackFailed = 4,
};

namespace detail {

inline bool binding_actor_equals(const SavedExternalActorBinding& a,
                                 const SavedExternalActorBinding& b) {
    static_assert(std::is_trivially_copyable<SavedExternalActorBinding>::value,
                  "SavedExternalActorBinding must be trivially copyable for snapshot comparison");
    SavedExternalActorBinding ca;
    SavedExternalActorBinding cb;
    std::memcpy(&ca, &a, sizeof(ca));
    std::memcpy(&cb, &b, sizeof(cb));
    std::memset(&ca.watermark, 0, sizeof(ca.watermark));
    std::memset(&cb.watermark, 0, sizeof(cb.watermark));
    return std::memcmp(&ca, &cb, sizeof(ca)) == 0;
}

}  // namespace detail

struct WiredRegistrySnapshot {
    trmod::veh_rt::RegistrySnapshot reg_snap{};
    SavedExternalActorBinding       bindings[trmod::veh_rt::kMaxInstances]{};
};

// Single-lifecycle-owner coordinator binding a VehicleRegistry to a PopulationManager through
// PopulationItemReservationBackend. Prevents split ownership across reload/teardown, builds
// ExternalVehicleDesc directly from live unsuspended registry instances, validates EVERY
// external registration and role change directly against VehicleRegistry, stages/commits/rolls
// back reservation + actor + publication atomically, enforces VEHICLES.md Section 2.2 off-camera
// + >90-block carrier eligibility, syncs live population patrol poses before ranking carriers,
// and explicitly unbinds the borrowed backend on final scope exit.
//
// Required game shutdown / reload order:
//   1. Live reload while keeping the binding: call binding.reload() or binding.reinit(...).
//      Only AFTER binding.reload() (or after binding destruction) may pop.release_level_storage() run.
//   2. Final level-exit / shutdown scope order (declare in this exact order so C++ destroys in reverse):
//        PopulationManager pop;
//        PopulationItemReservationBackend backend(pop);
//        VehicleRegistry reg;
//        ScopedVehicleRegistryBinding binding(pop, backend, reg);
//      ~ScopedVehicleRegistryBinding() resets reg_, calls reg_.unbind_reservation_backend(&backend_)
//      while both reg_ and backend_ are alive, and unlocks pop_; then pop.release_level_storage()
//      may run safely before reg, backend, and pop are destroyed.
class ScopedVehicleRegistryBinding {
public:
    ScopedVehicleRegistryBinding(PopulationManager& pop,
                                 PopulationItemReservationBackend& backend,
                                 trmod::veh_rt::VehicleRegistry& reg,
                                 bool enforce_external_only = true)
        : pop_(pop), backend_(backend), reg_(reg), enforce_external_only_(enforce_external_only),
          s_(new Scratch()) {
        backend_.bind(&pop_);
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        clear_saved_bindings();
        clear_recovery();
        reg_.reset(&backend_);
        last_op_status_ = WiredOpStatus::Ok;
    }

    ~ScopedVehicleRegistryBinding() {
        detach_registry();
    }

    ScopedVehicleRegistryBinding(const ScopedVehicleRegistryBinding&) = delete;
    ScopedVehicleRegistryBinding& operator=(const ScopedVehicleRegistryBinding&) = delete;

    WiredOpStatus last_op_status() const { return last_op_status_; }

    // True when a double-fault transfer or failed compensation left any carrier/loan requiring
    // explicit checked repair. Persists across rejected calls until repair or reload/reinit.
    bool needs_recovery() const {
        if (recovery_active_) return true;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) return true;
        }
        for (int i = trmod::veh_rt::kFirstTrafficItem; i <= trmod::veh_rt::kLastTrafficItem; ++i) {
            if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(i)) {
                if (bk->recovery_needed) return true;
            }
        }
        return false;
    }

    int recovery_record_count() const {
        int n = 0;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) ++n;
        }
        return n;
    }

    const WiredRecoveryRecord* recovery_record(int index) const {
        if (index < 0) return nullptr;
        int seen = 0;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) {
                if (seen == index) return &s_->recovery_records[i];
                ++seen;
            }
        }
        return nullptr;
    }

    // Checked explicit repair for persistent recovery records: preflights target attachments before
    // any mutation, stages backups of registry, garage, and bindings, replays the complete immutable
    // pre-fault target on every retry, rolls back all three on any failure, and clears recovery ONLY
    // when exact target handles, reservations, bay bindings, garage flags, actors, and publication pass.
    bool try_repair_recovery(trmod::veh::GarageData* garage = nullptr,
                             bool release_unattachable_loans = false) {
        if (!needs_recovery()) {
            last_op_status_ = WiredOpStatus::Ok;
            return true;
        }
        if (reg_.backend() != &backend_) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return false;
        }
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active && s_->recovery_records[i].garage_dirty && !garage) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
        }

        bool any_backup_recovery = false;
        for (int i = trmod::veh_rt::kFirstTrafficItem; i <= trmod::veh_rt::kLastTrafficItem; ++i) {
            if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(i)) {
                if (bk->recovery_needed) { any_backup_recovery = true; break; }
            }
        }
        bool any_missing_loan = false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const WiredRecoveryRecord& rec = s_->recovery_records[i];
            if (!rec.active || !rec.loan_handle.valid()) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(rec.loan_handle);
            if (!inst || !inst->active || inst->suspended ||
                (rec.native_item >= 0 && (inst->native_item != rec.native_item ||
                                          backend_.owner_of(rec.native_item) != rec.loan_handle))) {
                any_missing_loan = true;
                break;
            }
        }
        if (any_backup_recovery || any_missing_loan) {
            recovery_needs_reg_restore_ = true;
        }
        const bool need_reg_restore = recovery_needs_reg_restore_;

        // Pre-flight target actor EntityIds and routes BEFORE mutating registry, garage, or population!
        if (need_reg_restore) {
            if (!recovery_has_snap_) {
                last_op_status_ = WiredOpStatus::RollbackFailed;
                return false;
            }
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                const SavedExternalActorBinding& sb = s_->recovery_snap.bindings[i];
                if (!sb.valid) continue;
                const trmod::veh_rt::VehicleInstance* target_inst = nullptr;
                for (int s = 0; s < trmod::veh_rt::kMaxInstances; ++s) {
                    if (s_->recovery_snap.reg_snap.slots[s].active &&
                        s_->recovery_snap.reg_snap.slots[s].handle == sb.handle) {
                        target_inst = &s_->recovery_snap.reg_snap.slots[s];
                        break;
                    }
                }
                if (!target_inst || target_inst->suspended) continue;
                if (sb.route_id != POP_INVALID_ROUTE && pop_.get_route(sb.route_id) == nullptr) {
                    last_op_status_ = WiredOpStatus::PreFlightConflict;
                    return false;
                }
                const EntityId teid = external_vehicle_entity_id(sb.handle);
                if (teid == INVALID_ID) {
                    last_op_status_ = WiredOpStatus::InvalidArgs;
                    return false;
                }
                if (const WorldActor* conflict = pop_.find_actor(teid)) {
                    if (conflict->kind != ActorKind::Vehicle ||
                        conflict->external_id != sb.handle.id ||
                        conflict->external_gen != sb.handle.gen) {
                        last_op_status_ = WiredOpStatus::PreFlightConflict;
                        return false;
                    }
                }
            }
        } else {
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                const WiredRecoveryRecord& rec = s_->recovery_records[i];
                if (!rec.active || !rec.loan_handle.valid()) continue;
                const EntityId teid = external_vehicle_entity_id(rec.loan_handle);
                if (teid == INVALID_ID) {
                    last_op_status_ = WiredOpStatus::InvalidArgs;
                    return false;
                }
                if (const WorldActor* conflict = pop_.find_actor(teid)) {
                    if (conflict->kind != ActorKind::Vehicle ||
                        conflict->external_id != rec.loan_handle.id ||
                        conflict->external_gen != rec.loan_handle.gen) {
                        if (!release_unattachable_loans) {
                            last_op_status_ = WiredOpStatus::PreFlightConflict;
                            return false;
                        }
                    }
                }
            }
        }

        // Stage current live state so ANY mid-repair failure rolls back ALL three layers cleanly.
        const bool had_garage = (garage != nullptr);
        if (had_garage) s_->repair_garage_backup = *garage;
        reg_.take_snapshot(s_->repair_reg_backup);
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->repair_bindings_backup[i] = s_->bindings[i];
        }

        bool all_ok = true;
        {
            AttachScope rec_scope(internal_recovery_depth_);
            if (need_reg_restore) {
                if (!reg_.restore_snapshot(s_->recovery_snap.reg_snap)) {
                    all_ok = false;
                } else {
                    if (had_garage && recovery_has_garage_snap_) {
                        *garage = s_->recovery_garage_snap;
                    }
                    for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                        s_->bindings[i] = s_->recovery_snap.bindings[i];
                    }
                    if (!reconcile_exact_attachment_set(s_->bindings)) {
                        all_ok = false;
                    }
                }
                // Verify exact target registry slots, bay bindings, garage bay states, and actor set.
                if (all_ok) {
                    for (int s = 0; s < trmod::veh_rt::kMaxInstances; ++s) {
                        const trmod::veh_rt::VehicleInstance& want = s_->recovery_snap.reg_snap.slots[s];
                        if (!want.active || want.suspended) continue;
                        const trmod::veh_rt::VehicleInstance* cur = reg_.find(want.handle);
                        if (!cur || !cur->active || cur->suspended ||
                            cur->native_item != want.native_item ||
                            cur->bay_index != want.bay_index ||
                            cur->bay_gen != want.bay_gen ||
                            cur->role != want.role ||
                            backend_.owner_of(want.native_item) != want.handle) {
                            all_ok = false;
                            break;
                        }
                        if (want.bay_index >= 0) {
                            const trmod::veh_rt::VehicleInstance* by_bay = reg_.find_by_bay(want.bay_index);
                            if (!by_bay || by_bay->handle != want.handle) {
                                all_ok = false;
                                break;
                            }
                            if (had_garage && recovery_has_garage_snap_ &&
                                want.bay_index < trmod::veh::kGarageBays &&
                                (garage->bays[want.bay_index].occupied !=
                                     s_->recovery_garage_snap.bays[want.bay_index].occupied ||
                                 !detail::pop_veh_ieq(garage->bays[want.bay_index].def_id,
                                                      s_->recovery_garage_snap.bays[want.bay_index].def_id))) {
                                all_ok = false;
                                break;
                            }
                        }
                    }
                }
                if (all_ok && !verify_exact_attachment_set(s_->recovery_snap.bindings)) {
                    all_ok = false;
                }
            } else {
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                    WiredRecoveryRecord& rec = s_->recovery_records[i];
                    if (!rec.active) continue;
                    if (rec.loan_handle.valid()) {
                        const trmod::veh_rt::VehicleInstance* inst = reg_.find(rec.loan_handle);
                        if (inst && inst->active && !inst->suspended) {
                            EntityId eid = pop_.find_entity_by_external_handle(rec.loan_handle.id, rec.loan_handle.gen);
                            if (eid == INVALID_ID) {
                                const SavedExternalActorBinding* lsb = find_saved_binding(rec.loan_handle);
                                eid = lsb ? reattach_from_saved(*lsb)
                                          : attach_from_registry(rec.loan_handle, rec.loan_role, rec.loan_layer);
                            }
                            if (eid == INVALID_ID && release_unattachable_loans) {
                                if (reg_.release_carrier(rec.loan_handle, garage) &&
                                    reg_.find(rec.loan_handle) == nullptr) {
                                    erase_saved_binding(rec.loan_handle);
                                    if (rec.patrol_handle.valid()) {
                                        const SavedExternalActorBinding* psb = find_saved_binding(rec.patrol_handle);
                                        const EntityId pe = psb
                                            ? reattach_from_saved(*psb)
                                            : attach_from_registry(rec.patrol_handle, VehicleRoleKind::Traffic);
                                        if (pe == INVALID_ID) all_ok = false;
                                    }
                                } else {
                                    all_ok = false;
                                }
                            } else if (eid == INVALID_ID) {
                                all_ok = false;
                            }
                        } else {
                            all_ok = false;
                        }
                    }
                    if (all_ok && had_garage && !recovery_has_garage_snap_ &&
                        rec.has_saved_garage_flags && rec.def_id[0] != '\0') {
                        trmod::veh::set_one_off_world_live(*garage, rec.def_id, rec.saved_world_live);
                    }
                }
            }
        }

        if (all_ok) {
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->saved_recs[i] = s_->recovery_records[i];
                s_->recovery_records[i] = WiredRecoveryRecord{};
            }
            recovery_active_ = false;
            if (!verify_wired_invariants(garage)) {
                recovery_active_ = true;
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                    s_->recovery_records[i] = s_->saved_recs[i];
                }
                all_ok = false;
            } else {
                recovery_has_snap_ = false;
                recovery_has_garage_snap_ = false;
                recovery_needs_reg_restore_ = false;
                last_op_status_ = WiredOpStatus::Ok;
            }
        }
        if (!all_ok) {
            AttachScope rec_scope(internal_recovery_depth_);
            (void)reg_.restore_snapshot(s_->repair_reg_backup);
            if (had_garage) std::memcpy(garage, &s_->repair_garage_backup, sizeof(*garage));
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->repair_bindings_backup[i];
            }
            (void)reconcile_exact_attachment_set(s_->bindings);
            last_op_status_ = WiredOpStatus::RollbackFailed;
        }
        pop_.publish_snapshot_now();
        return all_ok;
    }

    // Validate that a population role is legal for a given VehicleRegistry CarrierRole and VehicleDef.
    // OwnedBay, RareSpawn, and OneOff vehicles MUST be pinned (OwnedOrOneOff or PlayerDriven) and
    // can NEVER be downgraded into Traffic or ParkedCommon.
    static bool is_role_compatible(trmod::veh_rt::CarrierRole cr,
                                   VehicleRoleKind vr,
                                   const trmod::veh::VehicleDef* def) {
        if (vr == VehicleRoleKind::None) return false;
        const bool is_oneoff = (def && def->rarity == trmod::veh::Rarity::OneOff);
        if (is_oneoff || cr == trmod::veh_rt::CarrierRole::RareSpawn ||
            cr == trmod::veh_rt::CarrierRole::OwnedBay) {
            return vr == VehicleRoleKind::OwnedOrOneOff || vr == VehicleRoleKind::PlayerDriven;
        }
        switch (cr) {
            case trmod::veh_rt::CarrierRole::TrafficPatrol:
                return vr == VehicleRoleKind::Traffic ||
                       vr == VehicleRoleKind::ParkedCommon ||
                       vr == VehicleRoleKind::PlayerDriven;
            case trmod::veh_rt::CarrierRole::FixedResident:
                return vr == VehicleRoleKind::FixedResident ||
                       vr == VehicleRoleKind::PlayerDriven ||
                       vr == VehicleRoleKind::OwnedOrOneOff;
            case trmod::veh_rt::CarrierRole::DataOnlyTest:
                return vr == VehicleRoleKind::OwnedOrOneOff ||
                       vr == VehicleRoleKind::PlayerDriven ||
                       vr == VehicleRoleKind::ParkedCommon ||
                       vr == VehicleRoleKind::FixedResident;
            default:
                return false;
        }
    }

    // Ordered final teardown of all registry reservations and external vehicle actors, explicitly
    // unbinding the borrowed backend from VehicleRegistry while both objects are alive, and
    // immediately republishing the cleared snapshot so readers never observe stale items.
    void detach_registry() {
        clear_saved_bindings();
        clear_recovery();
        if (reg_.backend() == &backend_) {
            reg_.reset(&backend_);
            (void)reg_.unbind_reservation_backend(&backend_);
        }
        pop_.set_external_vehicle_binding_locked(false);
        pop_.set_external_vehicle_validators(nullptr, nullptr, nullptr);
        pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
    }

    // Coordinated level reload: detach registry -> reset population -> rebind registry cleanly
    // while retaining the bound backend pointer across reloads.
    void reload() {
        clear_saved_bindings();
        clear_recovery();
        reg_.reset(&backend_);
        pop_.reset();
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        reg_.reset(&backend_);
        pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
    }

    // Coordinated population re-initialization: safely detaches registry reservations first so
    // PopulationManager::init() never runs while external reservations are live, then rebinds.
    bool reinit(const PopulationConfig& cfg, const PoolManifest& manifest,
                NativeSlotBridge* bridge = nullptr) {
        clear_saved_bindings();
        clear_recovery();
        reg_.reset(&backend_);
        PopulationConfig eff_cfg = cfg;
        if (enforce_external_only_) eff_cfg.external_vehicles_only = true;
        const bool ok = pop_.init(eff_cfg, manifest, bridge);
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        reg_.reset(&backend_);
        pop_.publish_snapshot_now();
        last_op_status_ = ok ? WiredOpStatus::Ok : WiredOpStatus::InvalidArgs;
        return ok;
    }

    // Coordinated snapshot / restore preserving both VehicleRegistry state and attached
    // PopulationManager vehicle actors (role, dims, route, pose, velocity, layer, pins,
    // manual/hazard route suspension, traffic wait/yield state, active/sleep tier, and
    // immediate snapshot publication). Pre-flights collisions and rolls back atomically on refusal.
    void take_snapshot_coordinated(WiredRegistrySnapshot& out) {
        refresh_saved_bindings();
        reg_.take_snapshot(out.reg_snap);
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            out.bindings[i] = s_->bindings[i];
        }
    }

    bool restore_snapshot_coordinated(const WiredRegistrySnapshot& snap) {
        if (needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return false;
        }
        last_op_status_ = WiredOpStatus::Ok;
        if (reg_.backend() != &backend_) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return false;
        }

        // Stage current live state BEFORE mutating registry or population.
        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->rollback_bindings[i] = s_->bindings[i];
        }
        reg_.take_snapshot(s_->rollback_reg_snap);
        rollback_has_garage_snap_ = false;

        // Pre-flight EVERY target active unsuspended binding against PopulationManager BEFORE
        // touching VehicleRegistry so conflicting EntityIds, invalid routes, or bad roles fail
        // cleanly with zero mutation!
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding& sb = snap.bindings[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* target_inst = nullptr;
            for (int s = 0; s < trmod::veh_rt::kMaxInstances; ++s) {
                if (snap.reg_snap.slots[s].active && snap.reg_snap.slots[s].handle == sb.handle) {
                    target_inst = &snap.reg_snap.slots[s];
                    break;
                }
            }
            if (!target_inst || target_inst->suspended) continue;
            if (target_inst->native_item < 0 || target_inst->native_item >= POP_MAX_RESIDENT_ITEMS ||
                target_inst->object_id <= 0 || target_inst->object_id > POP_MAX_OBJECT_ID) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
            const trmod::veh::VehicleDef* def = reg_.def_bank()
                ? reg_.def_bank()->find(target_inst->def_id) : nullptr;
            if (!is_role_compatible(target_inst->role, sb.role, def)) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
            if (sb.route_id != POP_INVALID_ROUTE && pop_.get_route(sb.route_id) == nullptr) {
                last_op_status_ = WiredOpStatus::PreFlightConflict;
                return false;
            }
            const EntityId target_eid = external_vehicle_entity_id(sb.handle);
            if (target_eid == INVALID_ID) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
            if (const WorldActor* conflict = pop_.find_actor(target_eid)) {
                if (conflict->kind != ActorKind::Vehicle ||
                    conflict->external_id != sb.handle.id ||
                    conflict->external_gen != sb.handle.gen) {
                    last_op_status_ = WiredOpStatus::PreFlightConflict;
                    return false;
                }
            }
        }

        if (!reg_.restore_snapshot(snap.reg_snap)) {
            // Roll back population actors & publication to staged pre-call bindings so single or
            // multi-item journal refusals never drop live actors or snapshots!
            const auto te = reg_.last_transfer_error();
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool rb_act_ok = reconcile_exact_attachment_set(s_->bindings);
            if (te == trmod::veh_rt::TransferError::RollbackFailed || !rb_act_ok) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, false);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = map_transfer_error(te);
            }
            pop_.publish_snapshot_now();
            return false;
        }

        // Apply exact target attachment set in BOTH directions: detach any live vehicle actors
        // absent from snap.bindings (including saved absences), then attach/restore every target!
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->bindings[i] = snap.bindings[i];
            if (s_->bindings[i].valid) {
                const trmod::veh_rt::VehicleInstance* inst = reg_.find(s_->bindings[i].handle);
                if (!inst || !inst->active) s_->bindings[i] = SavedExternalActorBinding{};
            }
        }
        const bool exact_ok = reconcile_exact_attachment_set(s_->bindings);
        if (!exact_ok || !verify_exact_attachment_set(s_->bindings) || !verify_wired_invariants()) {
            const bool rb_reg_ok = reg_.restore_snapshot(s_->rollback_reg_snap);
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool rb_act_ok = reconcile_exact_attachment_set(s_->bindings);
            const bool clean_rb = rb_reg_ok &&
                                  reg_.last_transfer_error() != trmod::veh_rt::TransferError::RollbackFailed &&
                                  rb_act_ok &&
                                  verify_exact_attachment_set(s_->bindings) &&
                                  verify_wired_invariants();
            if (!clean_rb) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, false);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = WiredOpStatus::AttachFailed;
            }
            pop_.publish_snapshot_now();
            return false;
        }
        pop_.publish_snapshot_now();
        return true;
    }

    // Explicitly detach a single vehicle actor from PopulationManager and clear its tracking record
    // ONLY if detachment succeeds (never erase saved metadata of a suspended patrol on a failed detach!).
    bool detach_from_registry(trmod::veh_rt::VehicleHandle handle) {
        if (needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return false;
        }
        if (!handle.valid()) return false;
        const EntityId eid = pop_.find_entity_by_external_handle(handle.id, handle.gen);
        if (eid == INVALID_ID) return false;
        if (!unregister_external_vehicle(pop_, eid, handle)) return false;
        erase_saved_binding(handle);
        return true;
    }

    // Build and register a PopulationManager vehicle actor directly from a live, unsuspended
    // VehicleRegistry instance, verifying backend ownership, recovery state, item index,
    // object_id, and role together.
    EntityId attach_from_registry(trmod::veh_rt::VehicleHandle handle,
                                  VehicleRoleKind role,
                                  int16_t layer = 0,
                                  int32_t half_x = 410,
                                  int32_t half_y = 380,
                                  int32_t half_z = 910,
                                  uint32_t route_id = POP_INVALID_ROUTE,
                                  double route_phase = 0.0,
                                  uint32_t extra_pin_flags = PIN_NONE) {
        if (internal_recovery_depth_ == 0 && needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return INVALID_ID;
        }
        if (!handle.valid() || role == VehicleRoleKind::None) return INVALID_ID;
        if (reg_.backend() != &backend_) return INVALID_ID;
        const trmod::veh_rt::VehicleInstance* inst = reg_.find(handle);
        if (!inst || !inst->active || inst->suspended) return INVALID_ID;
        if (inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) return INVALID_ID;
        if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(inst->native_item)) {
            if (bk->recovery_needed) return INVALID_ID;
        }
        if (inst->object_id <= 0 || inst->object_id > POP_MAX_OBJECT_ID) return INVALID_ID;
        if (backend_.owner_of(inst->native_item) != handle) return INVALID_ID;
        const trmod::veh::VehicleDef* def = reg_.def_bank() ? reg_.def_bank()->find(inst->def_id) : nullptr;
        if (!is_role_compatible(inst->role, role, def)) return INVALID_ID;

        const EntityId eid = external_vehicle_entity_id(handle);
        if (eid == INVALID_ID) return INVALID_ID;

        ActorSpawnDesc ad{};
        ad.entity_id         = eid;
        ad.external_id       = handle.id;
        ad.external_gen      = handle.gen;
        ad.kind              = ActorKind::Vehicle;
        ad.vehicle_role      = role;
        ad.pool_kind         = SlotPoolKind::Vehicle;
        ad.pos               = WorldPos{
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.x))),
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.y))),
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.z)))
        };
        ad.layer             = layer;
        ad.yaw_rad           = inst->sim.yaw;
        ad.half_x            = half_x;
        ad.half_y            = half_y;
        ad.half_z            = half_z;
        ad.object_id         = static_cast<int16_t>(inst->object_id);
        std::memcpy(ad.livery_rgb, inst->paint, 3);
        std::memcpy(ad.accent_rgb, inst->roof_paint, 3);
        ad.route_id          = route_id;
        ad.route_phase       = route_phase;
        ad.pin_flags         = extra_pin_flags;
        if (role == VehicleRoleKind::OwnedOrOneOff) {
            ad.pin_flags |= PIN_OWNED_VEHICLE;
        } else if (role == VehicleRoleKind::PlayerDriven) {
            ad.pin_flags |= PIN_PLAYER_VEHICLE;
        }
        ad.fixed_native      = true;
        ad.fixed_item_index  = static_cast<int16_t>(inst->native_item);
        ad.ambient           = false;
        ad.carrier_evictable = (role == VehicleRoleKind::Traffic);

        {
            AttachScope auth(coordinator_attach_depth_);
            if (!pop_.register_bound_external_vehicle(ad)) return INVALID_ID;
        }
        if (const WorldActor* a = pop_.find_actor(eid)) {
            save_binding(capture_binding_from_actor(handle, *a, inst, nullptr));
        }
        return eid;
    }

    // Acquire a carrier strictly enforcing VEHICLES.md Section 2.2 (off-camera and > 90 blocks)
    // and live-distance farthest ranking across all strictly eligible patrols, pre-flighting the
    // prospective handle's EntityId before mutating registry, blocking new loans while any
    // persistent recovery is pending, and recording persistent recovery on compensation failure.
    trmod::veh_rt::VehicleHandle acquire_carrier_coordinated(
        const CameraView& view,
        const char* def_id,
        trmod::veh_rt::CarrierRole carrier_role,
        int bay_index,
        const char* spawn_id,
        WorldPos spawn_pos,
        float spawn_yaw,
        int spawn_room,
        VehicleRoleKind pop_role,
        trmod::veh::GarageData* garage = nullptr,
        trmod::veh_rt::CarrierOccupiedFn extra_occupied_fn = nullptr,
        void* extra_occupied_ctx = nullptr,
        int16_t layer = 0,
        EntityId* out_entity_id = nullptr) {
        if (out_entity_id) *out_entity_id = INVALID_ID;
        // Never clear recovery or reissue onto a spare carrier while recovery is pending!
        if (needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return trmod::veh_rt::VehicleHandle{};
        }
        last_op_status_ = WiredOpStatus::Ok;
        if (reg_.backend() != &backend_) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return trmod::veh_rt::VehicleHandle{};
        }
        const trmod::veh::VehicleDef* def = (def_id && reg_.def_bank())
            ? reg_.def_bank()->find(def_id) : nullptr;
        if (!is_role_compatible(carrier_role, pop_role, def)) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return trmod::veh_rt::VehicleHandle{};
        }

        // Synchronize patrol poses bidirectionally (honoring external sim moves and population
        // route motion) BEFORE staging rollback snapshots and ranking candidates!
        sync_patrol_poses_to_registry();

        // Stage latest live bindings, registry snapshot & garage snapshot BEFORE mutating anything!
        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->rollback_bindings[i] = s_->bindings[i];
        }
        reg_.take_snapshot(s_->rollback_reg_snap);
        rollback_has_garage_snap_ = (garage != nullptr);
        if (garage) s_->rollback_garage_snap = *garage;

        // Pre-flight prospective issued handle's derived EntityId BEFORE touching VehicleRegistry!
        const trmod::veh_rt::VehicleHandle next_h{s_->rollback_reg_snap.next_id, s_->rollback_reg_snap.next_gen};
        const EntityId prospective_eid = external_vehicle_entity_id(next_h);
        if (prospective_eid == INVALID_ID || pop_.find_actor(prospective_eid) != nullptr) {
            last_op_status_ = WiredOpStatus::PreFlightConflict;
            return trmod::veh_rt::VehicleHandle{};
        }

        const int best_item = pick_farthest_eligible_item(view, extra_occupied_fn, extra_occupied_ctx);
        if (best_item < 0) {
            last_op_status_ = WiredOpStatus::ReserveRefused;
            return trmod::veh_rt::VehicleHandle{};
        }
        trmod::veh_rt::VehicleHandle expected_patrol{};
        if (const trmod::veh_rt::VehicleInstance* pinst = reg_.find_by_item(best_item)) {
            expected_patrol = pinst->handle;
        }

        struct BestItemCtx { int best_item; };
        BestItemCtx bctx{best_item};
        auto only_best_filter = [](int native_item, void* raw_ctx) -> bool {
            const BestItemCtx* c = static_cast<const BestItemCtx*>(raw_ctx);
            return !c || native_item != c->best_item;
        };

        const trmod::veh_rt::VehicleHandle h = reg_.acquire_carrier(
            def_id, carrier_role, bay_index, spawn_id,
            static_cast<float>(view.focus_pos.x), static_cast<float>(view.focus_pos.z),
            view.forward_x, view.forward_z,
            static_cast<float>(spawn_pos.x), static_cast<float>(spawn_pos.y),
            static_cast<float>(spawn_pos.z), spawn_yaw, spawn_room,
            garage, only_best_filter, &bctx);
        if (!h.valid()) {
            const auto te = reg_.last_transfer_error();
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool rb_act_ok = reconcile_exact_attachment_set(s_->bindings);
            if (te == trmod::veh_rt::TransferError::RollbackFailed || !rb_act_ok || needs_recovery()) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       best_item, trmod::veh_rt::VehicleHandle{}, expected_patrol,
                                       pop_role, layer, def_id, carrier_role, bay_index);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = (te != trmod::veh_rt::TransferError::None)
                                ? map_transfer_error(te)
                                : WiredOpStatus::ReserveRefused;
            }
            pop_.publish_snapshot_now();
            return trmod::veh_rt::VehicleHandle{};
        }

        const int acquired_item = reg_.find(h) ? reg_.find(h)->native_item : best_item;
        int32_t hx = 410, hy = 380, hz = 910;
        detail::vehicle_def_extents(def, hx, hy, hz);
        const EntityId eid = attach_from_registry(h, pop_role, layer, hx, hy, hz);
        if (eid == INVALID_ID) {
            // Checked compensation: release newly acquired carrier and restore exact pre-call actors!
            const bool rb_ok = reg_.release_carrier(h, garage);
            const bool loan_gone = (reg_.find(h) == nullptr);
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool act_ok = rb_ok && loan_gone && reconcile_exact_attachment_set(s_->bindings);
            const bool clean_rb = act_ok &&
                                  reg_.last_transfer_error() != trmod::veh_rt::TransferError::RollbackFailed &&
                                  verify_wired_invariants(garage);
            if (!clean_rb) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       acquired_item, h, expected_patrol, pop_role, layer, def_id,
                                       carrier_role, bay_index);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = WiredOpStatus::AttachFailed;
            }
            pop_.publish_snapshot_now();
            return trmod::veh_rt::VehicleHandle{};
        }
        pop_.publish_snapshot_now();
        if (out_entity_id) *out_entity_id = eid;
        return h;
    }

    // Release a leased carrier atomically: pre-flight EntityId collision checks before touching
    // VehicleRegistry, roll back actors & publication cleanly on single-refusal failure, surface
    // RollbackFailed / recovery_needed on double-fault, and reattach the resumed patrol with full
    // saved state on success.
    bool release_carrier_coordinated(trmod::veh_rt::VehicleHandle h,
                                     trmod::veh::GarageData* garage = nullptr,
                                     int16_t fallback_patrol_layer = 0,
                                     EntityId* out_resumed_entity_id = nullptr) {
        if (out_resumed_entity_id) *out_resumed_entity_id = INVALID_ID;
        if (needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return false;
        }
        last_op_status_ = WiredOpStatus::Ok;
        if (!h.valid() || reg_.backend() != &backend_) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return false;
        }
        const trmod::veh_rt::VehicleInstance* inst = reg_.find(h);
        if (!inst || !inst->active) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return false;
        }
        const int ni = inst->native_item;

        trmod::veh_rt::VehicleHandle expected_patrol{};
        if (ni >= 0) {
            if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(ni)) {
                if (bk->leased && bk->lease_handle == h) {
                    expected_patrol = bk->patrol_handle;
                }
            }
        }

        // Stage current live state BEFORE mutating registry, garage, or population.
        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->rollback_bindings[i] = s_->bindings[i];
        }
        reg_.take_snapshot(s_->rollback_reg_snap);
        rollback_has_garage_snap_ = (garage != nullptr);
        if (garage) s_->rollback_garage_snap = *garage;
        const trmod::veh_rt::CarrierRole loan_carrier_role = inst->role;
        const int loan_bay_index = inst->bay_index;

        // Pre-flight check on resumed patrol EntityId & route BEFORE calling VehicleRegistry so
        // an occupied non-matching EntityId leaves lessee, registry, and backend untouched!
        if (expected_patrol.valid()) {
            const EntityId target_eid = external_vehicle_entity_id(expected_patrol);
            if (target_eid == INVALID_ID) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
            if (const WorldActor* conflict = pop_.find_actor(target_eid)) {
                if (conflict->kind != ActorKind::Vehicle ||
                    conflict->external_id != expected_patrol.id ||
                    conflict->external_gen != expected_patrol.gen) {
                    last_op_status_ = WiredOpStatus::PreFlightConflict;
                    return false;
                }
            }
            if (const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol)) {
                if (sb->route_id != POP_INVALID_ROUTE && pop_.get_route(sb->route_id) == nullptr) {
                    last_op_status_ = WiredOpStatus::PreFlightConflict;
                    return false;
                }
            }
        }

        char loan_def_id[64]{};
        std::memcpy(loan_def_id, inst->def_id, sizeof(loan_def_id));
        loan_def_id[sizeof(loan_def_id) - 1] = '\0';
        const VehicleRoleKind loan_role = find_saved_binding(h) ? find_saved_binding(h)->role : VehicleRoleKind::OwnedOrOneOff;
        const int16_t loan_layer = find_saved_binding(h) ? find_saved_binding(h)->layer : 0;

        if (!reg_.release_carrier(h, garage)) {
            const auto te = reg_.last_transfer_error();
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool rb_act_ok = reconcile_exact_attachment_set(s_->bindings);
            if (te == trmod::veh_rt::TransferError::RollbackFailed || !rb_act_ok || needs_recovery()) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       ni, h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, loan_bay_index);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = map_transfer_error(te);
            }
            pop_.publish_snapshot_now();
            return false;
        }
        erase_saved_binding(h);

        // Explicitly verify both registry teardown and backend reservation handoff succeeded!
        bool post_ok = (reg_.find(h) == nullptr);
        EntityId reid = INVALID_ID;
        if (post_ok && expected_patrol.valid()) {
            const trmod::veh_rt::VehicleInstance* pinst = reg_.find(expected_patrol);
            if (ni < 0 || backend_.owner_of(ni) != expected_patrol ||
                !pinst || !pinst->active || pinst->suspended || pinst->native_item != ni) {
                post_ok = false;
            } else {
                if (const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol)) {
                    reid = reattach_from_saved(*sb);
                } else {
                    reid = attach_from_registry(expected_patrol, VehicleRoleKind::Traffic, fallback_patrol_layer);
                }
                if (reid == INVALID_ID) post_ok = false;
            }
        } else if (post_ok && ni >= 0 && backend_.owner_of(ni).valid()) {
            post_ok = false;
        }

        if (!post_ok) {
            const bool rb_ok = reg_.restore_snapshot(s_->rollback_reg_snap);
            if (rb_ok && garage && rollback_has_garage_snap_) {
                *garage = s_->rollback_garage_snap;
            }
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->rollback_bindings[i];
            }
            const bool rb_act_ok = reconcile_exact_attachment_set(s_->bindings);
            const bool clean_rb = rb_ok &&
                                  reg_.last_transfer_error() != trmod::veh_rt::TransferError::RollbackFailed &&
                                  rb_act_ok &&
                                  verify_wired_invariants(garage);
            if (!clean_rb) {
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       ni, h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, loan_bay_index);
                last_op_status_ = WiredOpStatus::RollbackFailed;
            } else {
                last_op_status_ = WiredOpStatus::AttachFailed;
            }
            pop_.publish_snapshot_now();
            return false;
        }
        pop_.publish_snapshot_now();
        if (out_resumed_entity_id) *out_resumed_entity_id = reid;
        return true;
    }

    // Bi-directional invariant verification across VehicleRegistry, backend, and PopulationManager:
    //   0. Wired exclusive lock check & zero pending recovery records / backup recovery flags
    //   1. Registry -> backend -> PopulationManager forward check (item, object_id, role, pins,
    //      and zero unattached world-live RareSpawn / OwnedBay / OneOff vehicles)
    //   2. Tracked attachment completeness check (detects silent actor wipes e.g. raw restore_snapshot)
    //   3. Backend -> Registry reverse reservation check
    //   4. PopulationManager -> Registry reverse live-vehicle enumeration (detects any rogue/stale car)
    bool verify_wired_invariants(const trmod::veh::GarageData* garage = nullptr) const {
        if (reg_.backend() != &backend_) return false;
        if (needs_recovery()) return false;
        if (enforce_external_only_ &&
            (!pop_.is_external_vehicle_binding_locked() || !pop_.config().external_vehicles_only)) {
            return false;
        }
        if (!reg_.verify_invariants(garage)) return false;

        // 0b. Garage one-off world-live consistency: active unwrecked unowned OneOff MUST have
        //     one_off_is_world_live == true and state == 0; absence MUST have world_live == false.
        if (garage && reg_.def_bank()) {
            for (const auto& def : reg_.def_bank()->defs) {
                if (def.rarity != trmod::veh::Rarity::OneOff) continue;
                bool has_unowned_live = false;
                bool has_bay_live = false;
                for (int s = 0; s < reg_.slot_count(); ++s) {
                    const trmod::veh_rt::VehicleInstance* inst = reg_.slot(s);
                    if (!inst || !inst->active || inst->suspended) continue;
                    if (!detail::pop_veh_ieq(inst->def_id, def.id)) continue;
                    if (inst->bay_index >= 0) {
                        has_bay_live = true;
                    } else if (!inst->wrecked_shell) {
                        has_unowned_live = true;
                    }
                }
                const bool g_world_live = trmod::veh::one_off_is_world_live(*garage, def.id);
                const uint8_t g_state = trmod::veh::one_off_state(*garage, def.id);
                if (has_unowned_live && (!g_world_live || g_state != 0u)) return false;
                if (!has_unowned_live && g_world_live) return false;
                if (has_bay_live && (g_state != 1u || g_world_live)) return false;
            }
        }

        // 1. Forward: every active unsuspended VehicleInstance must match backend ownership, actor, & role.
        for (int s = 0; s < reg_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = reg_.slot(s);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) return false;
            if (backend_.owner_of(inst->native_item) != inst->handle) return false;
            const trmod::veh::VehicleDef* def = reg_.def_bank() ? reg_.def_bank()->find(inst->def_id) : nullptr;
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            const bool requires_live_actor =
                (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                inst->role == trmod::veh_rt::CarrierRole::OwnedBay ||
                reg_.is_leased_carrier(inst->native_item);
            if (requires_live_actor && eid == INVALID_ID) {
                return false;
            }
            if (eid != INVALID_ID) {
                const WorldActor* a = pop_.find_actor(eid);
                if (!a || !a->alive || a->kind != ActorKind::Vehicle || !a->fixed_native ||
                    a->fixed_item_index != inst->native_item ||
                    a->object_id != inst->object_id ||
                    !is_role_compatible(inst->role, a->vehicle_role, def)) {
                    return false;
                }
                const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                                      inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                                      inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
                if (must_pin && (a->pin_flags & (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)) == 0u) {
                    return false;
                }
            }
        }

        // 2. Tracked attachments: every handle attached through this coordinator that is still active
        //    and unsuspended in VehicleRegistry must still exist as a live actor in PopulationManager.
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding& sb = s_->bindings[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (eid == INVALID_ID || pop_.find_actor(eid) == nullptr) return false;
        }

        // 3. Reverse backend: every ExternalVehicle reservation must match a live unsuspended instance.
        uint32_t ext_traffic_reserved = 0u;
        for (int i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
            const trmod::veh_rt::VehicleHandle owner = backend_.owner_of(i);
            if (!owner.valid()) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(owner);
            if (!inst || !inst->active || inst->suspended || inst->native_item != i) return false;
            if (i >= POP_TRAFFIC_FIRST_ITEM && i <= POP_TRAFFIC_LAST_ITEM) {
                ++ext_traffic_reserved;
            }
        }
        if (pop_.config().external_vehicles_only &&
            pop_.slots_used(SlotPoolKind::Vehicle) != ext_traffic_reserved) {
            return false;
        }

        // 4. Reverse PopulationManager: EVERY live vehicle actor in PopulationManager must correspond
        //    to a live unsuspended VehicleInstance in VehicleRegistry with matching item, object_id & role!
        struct RevCtx {
            const trmod::veh_rt::VehicleRegistry* reg;
            const PopulationItemReservationBackend* backend;
            bool ok;
        };
        RevCtx rctx{&reg_, &backend_, true};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            RevCtx* c = static_cast<RevCtx*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || !a.fixed_native || a.external_id == 0u) {
                c->ok = false;
                return false;
            }
            trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            const trmod::veh_rt::VehicleInstance* inst = c->reg->find(h);
            if (!inst || !inst->active || inst->suspended ||
                inst->native_item != a.fixed_item_index ||
                inst->object_id != a.object_id ||
                c->backend->owner_of(inst->native_item) != h) {
                c->ok = false;
                return false;
            }
            const trmod::veh::VehicleDef* def = c->reg->def_bank()
                ? c->reg->def_bank()->find(inst->def_id) : nullptr;
            if (!is_role_compatible(inst->role, a.vehicle_role, def)) {
                c->ok = false;
                return false;
            }
            const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                                  inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                                  inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
            if (must_pin && (a.pin_flags & (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)) == 0u) {
                c->ok = false;
                return false;
            }
            return true;
        }, &rctx);
        return rctx.ok;
    }

private:
    static WiredOpStatus map_transfer_error(trmod::veh_rt::TransferError te) {
        switch (te) {
            case trmod::veh_rt::TransferError::None:           return WiredOpStatus::Ok;
            case trmod::veh_rt::TransferError::InvalidArgs:    return WiredOpStatus::InvalidArgs;
            case trmod::veh_rt::TransferError::OwnerMismatch:  return WiredOpStatus::InvalidArgs;
            case trmod::veh_rt::TransferError::ReleaseRefused: return WiredOpStatus::ReleaseRefused;
            case trmod::veh_rt::TransferError::ReserveRefused: return WiredOpStatus::ReserveRefused;
            case trmod::veh_rt::TransferError::RollbackFailed: return WiredOpStatus::RollbackFailed;
            default:                                           return WiredOpStatus::InvalidArgs;
        }
    }

    static bool validate_attach_cb(uint32_t external_id, uint32_t external_gen,
                                   int16_t native_item, int16_t object_id,
                                   VehicleRoleKind role, void* raw_ctx) {
        const ScopedVehicleRegistryBinding* self =
            static_cast<const ScopedVehicleRegistryBinding*>(raw_ctx);
        if (!self || self->reg_.backend() != &self->backend_) return false;
        if (self->coordinator_attach_depth_ <= 0) return false;
        const trmod::veh_rt::VehicleHandle h{external_id, external_gen};
        if (!h.valid()) return false;
        const trmod::veh_rt::VehicleInstance* inst = self->reg_.find(h);
        if (!inst || !inst->active || inst->suspended) return false;
        if (inst->native_item != native_item ||
            inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) {
            return false;
        }
        if (const trmod::veh_rt::CarrierBackup* bk = self->reg_.backup_for_item(inst->native_item)) {
            if (bk->recovery_needed) return false;
        }
        if (self->backend_.owner_of(inst->native_item) != h) return false;
        if (inst->object_id != object_id ||
            inst->object_id <= 0 || inst->object_id > POP_MAX_OBJECT_ID) {
            return false;
        }
        const trmod::veh::VehicleDef* def = self->reg_.def_bank()
            ? self->reg_.def_bank()->find(inst->def_id) : nullptr;
        return is_role_compatible(inst->role, role, def);
    }

    static bool validate_role_cb(uint32_t external_id, uint32_t external_gen,
                                 int16_t native_item, VehicleRoleKind new_role,
                                 uint32_t& out_mandatory_pins, void* raw_ctx) {
        out_mandatory_pins = PIN_NONE;
        const ScopedVehicleRegistryBinding* self =
            static_cast<const ScopedVehicleRegistryBinding*>(raw_ctx);
        if (!self || self->reg_.backend() != &self->backend_) return false;
        const trmod::veh_rt::VehicleHandle h{external_id, external_gen};
        if (!h.valid()) return false;
        const trmod::veh_rt::VehicleInstance* inst = self->reg_.find(h);
        if (!inst || !inst->active || inst->suspended) return false;
        if (inst->native_item != native_item) return false;
        const trmod::veh::VehicleDef* def = self->reg_.def_bank()
            ? self->reg_.def_bank()->find(inst->def_id) : nullptr;
        if (!is_role_compatible(inst->role, new_role, def)) return false;
        const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                              inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                              inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
        if (must_pin) {
            out_mandatory_pins = (new_role == VehicleRoleKind::PlayerDriven)
                               ? (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)
                               : PIN_OWNED_VEHICLE;
        } else if (new_role == VehicleRoleKind::PlayerDriven) {
            out_mandatory_pins = PIN_PLAYER_VEHICLE;
        }
        return true;
    }

    static SavedExternalActorBinding capture_binding_from_actor(
        trmod::veh_rt::VehicleHandle h,
        const WorldActor& a,
        const trmod::veh_rt::VehicleInstance* inst = nullptr,
        const SavedExternalActorBinding* prev = nullptr) {
        SavedExternalActorBinding sb;
        std::memset(&sb, 0, sizeof(sb));
        sb.valid                  = true;
        sb.handle                 = h;
        sb.role                   = a.vehicle_role;
        sb.layer                  = a.layer;
        sb.fixed_item_index       = a.fixed_item_index;
        sb.object_id              = a.object_id;
        sb.half_x                 = a.half_x;
        sb.half_y                 = a.half_y;
        sb.half_z                 = a.half_z;
        std::memcpy(sb.livery_rgb, a.livery_rgb, 3);
        std::memcpy(sb.accent_rgb, a.accent_rgb, 3);
        sb.route_id               = a.route_id;
        sb.route_phase            = a.route_phase;
        sb.pos                    = a.pos;
        sb.yaw_rad                = a.yaw_rad;
        sb.vx                     = a.vx;
        sb.vy                     = a.vy;
        sb.vz                     = a.vz;
        sb.cur_speed_u            = a.cur_speed_u;
        sb.lateral_offset_u       = a.lateral_offset_u;
        sb.speed_init             = a.speed_init;
        sb.extra_pin_flags        = a.pin_flags;
        sb.manual_route_suspended = a.manual_route_suspended;
        sb.wait_ticks             = a.wait_ticks;
        sb.yield_reverse_ticks    = a.yield_reverse_ticks;
        sb.deadlock_go_ticks      = a.deadlock_go_ticks;
        sb.wait_blocked_static    = a.wait_blocked_static;
        sb.wait_blocked_same_dir  = a.wait_blocked_same_dir;
        sb.yield_for_entity       = a.yield_for_entity;
        sb.progress_anchor_phase  = a.progress_anchor_phase;
        sb.no_progress_ticks      = a.no_progress_ticks;
        sb.was_active             = (a.active_pos != POP_INVALID_INDEX);
        sb.was_tier               = a.tier;
        if (prev && prev->watermark.has_synced_pose) {
            sb.watermark = prev->watermark;
        } else if (inst) {
            sb.watermark.has_synced_pose = true;
            sb.watermark.last_pop_pos    = a.pos;
            sb.watermark.last_pop_yaw    = a.yaw_rad;
            sb.watermark.last_pop_vx     = a.vx;
            sb.watermark.last_pop_vy     = a.vy;
            sb.watermark.last_pop_vz     = a.vz;
            sb.watermark.last_sim_x      = inst->sim.x;
            sb.watermark.last_sim_y      = inst->sim.y;
            sb.watermark.last_sim_z      = inst->sim.z;
            sb.watermark.last_sim_yaw    = inst->sim.yaw;
            sb.watermark.last_sim_vx     = inst->sim.vx;
            sb.watermark.last_sim_vy     = inst->sim.vy;
            sb.watermark.last_sim_vz     = inst->sim.vz;
        }
        return sb;
    }

    SavedExternalActorBinding* find_saved_binding_mut(trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return nullptr;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) return &s_->bindings[i];
        }
        return nullptr;
    }

    void sync_patrol_poses_to_registry() {
        for (int s = 0; s < reg_.slot_count(); ++s) {
            trmod::veh_rt::VehicleInstance* inst = reg_.slot(s);
            if (!inst || !inst->active || inst->suspended ||
                inst->role != trmod::veh_rt::CarrierRole::TrafficPatrol ||
                detail::is_instance_runtime_controlled(*inst)) {
                continue;
            }
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            if (eid == INVALID_ID) continue;
            const WorldActor* a = pop_.find_actor(eid);
            if (!a || !a->alive) continue;

            SavedExternalActorBinding* sb = find_saved_binding_mut(inst->handle);
            bool pull_from_sim = false;
            if (sb && sb->watermark.has_synced_pose) {
                const bool sim_changed = (inst->sim.x != sb->watermark.last_sim_x ||
                                          inst->sim.y != sb->watermark.last_sim_y ||
                                          inst->sim.z != sb->watermark.last_sim_z ||
                                          inst->sim.yaw != sb->watermark.last_sim_yaw ||
                                          inst->sim.vx != sb->watermark.last_sim_vx ||
                                          inst->sim.vy != sb->watermark.last_sim_vy ||
                                          inst->sim.vz != sb->watermark.last_sim_vz);
                const bool pop_changed = (a->pos.x != sb->watermark.last_pop_pos.x ||
                                          a->pos.y != sb->watermark.last_pop_pos.y ||
                                          a->pos.z != sb->watermark.last_pop_pos.z ||
                                          a->yaw_rad != sb->watermark.last_pop_yaw ||
                                          a->vx != sb->watermark.last_pop_vx ||
                                          a->vy != sb->watermark.last_pop_vy ||
                                          a->vz != sb->watermark.last_pop_vz);
                if (sim_changed && (!pop_changed || a->route_id == POP_INVALID_ROUTE)) {
                    pull_from_sim = true;
                }
            }
            if (pull_from_sim) {
                const WorldPos wp = world_pos_from_float(inst->sim.x, inst->sim.y, inst->sim.z);
                (void)pop_.set_actor_pose_checked(eid, inst->handle.id, inst->handle.gen,
                                                  wp, a->layer, inst->sim.yaw,
                                                  inst->sim.vx, inst->sim.vy, inst->sim.vz);
                a = pop_.find_actor(eid);
            } else {
                inst->sim.x   = static_cast<float>(a->pos.x);
                inst->sim.y   = static_cast<float>(a->pos.y);
                inst->sim.z   = static_cast<float>(a->pos.z);
                inst->sim.yaw = a->yaw_rad;
                inst->sim.vx  = a->vx;
                inst->sim.vy  = a->vy;
                inst->sim.vz  = a->vz;
            }
            if (a && a->alive) {
                SavedExternalActorBinding updated = capture_binding_from_actor(inst->handle, *a, inst, nullptr);
                save_binding(updated);
            }
        }
    }

    void clear_saved_bindings() {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->bindings[i] = SavedExternalActorBinding{};
        }
    }

    const SavedExternalActorBinding* find_saved_binding(trmod::veh_rt::VehicleHandle h) const {
        if (!h.valid()) return nullptr;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) return &s_->bindings[i];
        }
        return nullptr;
    }

    void save_binding(const SavedExternalActorBinding& sb) {
        if (!sb.valid || !sb.handle.valid()) return;
        int free_idx = -1;
        int stale_idx = -1;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == sb.handle) {
                s_->bindings[i] = sb;
                return;
            }
            if (!s_->bindings[i].valid && free_idx < 0) {
                free_idx = i;
            } else if (s_->bindings[i].valid && stale_idx < 0) {
                const trmod::veh_rt::VehicleInstance* inst = reg_.find(s_->bindings[i].handle);
                if (!inst || !inst->active) stale_idx = i;
            }
        }
        const int dst = (free_idx >= 0) ? free_idx : stale_idx;
        if (dst >= 0) s_->bindings[dst] = sb;
    }

    void erase_saved_binding(trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) {
                s_->bindings[i] = SavedExternalActorBinding{};
            }
        }
    }

    void refresh_saved_bindings() {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            SavedExternalActorBinding& sb = s_->bindings[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(sb.handle);
            if (!inst || !inst->active) {
                sb = SavedExternalActorBinding{};
                continue;
            }
            if (inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (const WorldActor* a = (eid != INVALID_ID) ? pop_.find_actor(eid) : nullptr) {
                const SavedExternalActorBinding prev = sb;
                sb = capture_binding_from_actor(sb.handle, *a, inst, &prev);
            }
        }
    }

    struct AttachScope {
        int& depth;
        explicit AttachScope(int& d) : depth(d) { ++depth; }
        ~AttachScope() { --depth; }
        AttachScope(const AttachScope&) = delete;
        AttachScope& operator=(const AttachScope&) = delete;
    };

    void clear_recovery() {
        recovery_active_ = false;
        recovery_has_snap_ = false;
        recovery_has_garage_snap_ = false;
        recovery_needs_reg_restore_ = false;
        rollback_has_garage_snap_ = false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->recovery_records[i] = WiredRecoveryRecord{};
        }
    }

    void add_recovery_record(const WiredRecoveryRecord& rec) {
        recovery_active_ = true;
        int free_idx = -1;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) {
                if ((rec.native_item >= 0 && s_->recovery_records[i].native_item == rec.native_item) ||
                    (rec.loan_handle.valid() && s_->recovery_records[i].loan_handle == rec.loan_handle)) {
                    detail::merge_recovery_record(s_->recovery_records[i], rec);
                    return;
                }
            } else if (free_idx < 0) {
                free_idx = i;
            }
        }
        if (free_idx >= 0) {
            s_->recovery_records[free_idx] = rec;
            s_->recovery_records[free_idx].active = true;
        }
    }

    void capture_recovery_state(WiredOpStatus reason, bool garage_dirty,
                                int native_item = -1,
                                trmod::veh_rt::VehicleHandle loan_h = {},
                                trmod::veh_rt::VehicleHandle patrol_h = {},
                                VehicleRoleKind loan_role = VehicleRoleKind::OwnedOrOneOff,
                                int16_t loan_layer = 0,
                                const char* def_id = nullptr,
                                trmod::veh_rt::CarrierRole carrier_role = trmod::veh_rt::CarrierRole::RareSpawn,
                                int bay_index = -1) {
        recovery_active_ = true;
        if (!recovery_has_snap_) {
            s_->recovery_snap.reg_snap = s_->rollback_reg_snap;
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->recovery_snap.bindings[i] = s_->rollback_bindings[i];
            }
            recovery_has_snap_ = true;
        }
        if (!recovery_has_garage_snap_ && rollback_has_garage_snap_) {
            s_->recovery_garage_snap = s_->rollback_garage_snap;
            recovery_has_garage_snap_ = true;
        }
        if (native_item >= 0 || loan_h.valid()) {
            WiredRecoveryRecord rec{};
            rec.active = true;
            rec.native_item = native_item;
            rec.loan_handle = loan_h;
            rec.patrol_handle = patrol_h;
            rec.loan_role = loan_role;
            rec.loan_layer = loan_layer;
            rec.carrier_role = carrier_role;
            rec.bay_index = bay_index;
            rec.reason = reason;
            rec.garage_dirty = garage_dirty;
            rec.actor_missing = loan_h.valid() &&
                (pop_.find_entity_by_external_handle(loan_h.id, loan_h.gen) == INVALID_ID);
            if (def_id && def_id[0]) {
                const size_t n = (std::min)(std::strlen(def_id), sizeof(rec.def_id) - 1);
                std::memcpy(rec.def_id, def_id, n);
                rec.def_id[n] = '\0';
            }
            if (loan_h.valid()) {
                const trmod::veh_rt::VehicleInstance* linst = reg_.find(loan_h);
                if (!linst || !linst->active || linst->suspended ||
                    (native_item >= 0 && (linst->native_item != native_item ||
                                          backend_.owner_of(native_item) != loan_h))) {
                    recovery_needs_reg_restore_ = true;
                }
            }
            if (recovery_has_garage_snap_ && rec.def_id[0] != '\0') {
                rec.has_saved_garage_flags = true;
                rec.saved_world_live = trmod::veh::one_off_is_world_live(s_->recovery_garage_snap, rec.def_id);
                rec.saved_one_off_state = trmod::veh::one_off_state(s_->recovery_garage_snap, rec.def_id);
                rec.saved_bay_occupied = (bay_index >= 0 && bay_index < trmod::veh::kGarageBays)
                    ? s_->recovery_garage_snap.bays[bay_index].occupied : false;
            }
            add_recovery_record(rec);
        }
        // Merge backup evidence without replacing valid identity recorded above!
        for (int i = trmod::veh_rt::kFirstTrafficItem; i <= trmod::veh_rt::kLastTrafficItem; ++i) {
            if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(i)) {
                if (bk->recovery_needed) {
                    recovery_needs_reg_restore_ = true;
                    WiredRecoveryRecord rec{};
                    rec.active = true;
                    rec.native_item = i;
                    rec.loan_handle = bk->lease_handle;
                    rec.patrol_handle = bk->patrol_handle;
                    rec.reason = reason;
                    rec.garage_dirty = garage_dirty;
                    rec.actor_missing = true;
                    add_recovery_record(rec);
                }
            }
        }
        for (int s = 0; s < reg_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = reg_.slot(s);
            if (!inst || !inst->active || inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            if (eid != INVALID_ID) continue;
            const trmod::veh::VehicleDef* def = reg_.def_bank() ? reg_.def_bank()->find(inst->def_id) : nullptr;
            const bool is_critical = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                                     inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                                     inst->role == trmod::veh_rt::CarrierRole::OwnedBay ||
                                     reg_.is_leased_carrier(inst->native_item);
            if (is_critical) {
                WiredRecoveryRecord rec{};
                rec.active = true;
                rec.native_item = inst->native_item;
                rec.loan_handle = inst->handle;
                rec.carrier_role = inst->role;
                rec.bay_index = inst->bay_index;
                rec.reason = reason;
                rec.garage_dirty = garage_dirty;
                rec.actor_missing = true;
                std::memcpy(rec.def_id, inst->def_id, sizeof(rec.def_id));
                rec.def_id[sizeof(rec.def_id) - 1] = '\0';
                add_recovery_record(rec);
            }
        }
    }

    int pick_farthest_eligible_item(const CameraView& view,
                                    trmod::veh_rt::CarrierOccupiedFn extra_occupied_fn,
                                    void* extra_occupied_ctx) const {
        int best_item = -1;
        double best_dist_sq = -1.0;
        const double min_blocks = (std::max)(
            static_cast<double>(POP_MIN_CARRIER_EVICT_BLOCKS),
            static_cast<double>(pop_.config().carrier_evict_min_blocks));
        const double min_u = min_blocks * BLOCK_UNITS;

        for (int s = 0; s < reg_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = reg_.slot(s);
            if (!inst || !inst->active || inst->suspended ||
                inst->role != trmod::veh_rt::CarrierRole::TrafficPatrol) {
                continue;
            }
            if (inst->occupied_by_player || inst->bay_index >= 0 || inst->owner_npc >= 0 ||
                inst->script_active || inst->route_active || inst->sim.coasting_empty ||
                inst->wrecked_shell || inst->health.fire_stage >= trmod::veh::FireStage::EngineFire) {
                continue;
            }
            const int ni = inst->native_item;
            if (ni < trmod::veh_rt::kFirstTrafficItem || ni > trmod::veh_rt::kLastTrafficItem) continue;
            const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(ni);
            if (!bk || bk->leased || bk->recovery_needed || bk->patrol_handle != inst->handle) continue;
            if (backend_.owner_of(ni) != inst->handle) continue;
            if (extra_occupied_fn && extra_occupied_fn(ni, extra_occupied_ctx)) continue;

            WorldPos check_pos{
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.x))),
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.y))),
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.z)))
            };
            const EntityId peid = external_vehicle_entity_id(inst->handle);
            if (const WorldActor* a = pop_.find_actor(peid)) {
                if (!a->alive || a->pin_flags != PIN_NONE ||
                    a->vehicle_role != VehicleRoleKind::Traffic) {
                    continue;
                }
                check_pos = a->pos;
            }
            const double dx = detail::delta_d(check_pos.x, view.focus_pos.x);
            const double dz = detail::delta_d(check_pos.z, view.focus_pos.z);
            const double dist_sq = dx * dx + dz * dz;
            if (std::sqrt(dist_sq) <= min_u) continue;
            if (view.in_frustum(check_pos, 512.0f) ||
                !detail::registry_outside_focus_frustum(view, check_pos)) {
                continue;
            }
            if (dist_sq > best_dist_sq || (dist_sq == best_dist_sq && (best_item < 0 || ni < best_item))) {
                best_dist_sq = dist_sq;
                best_item = ni;
            }
        }
        return best_item;
    }

    static bool target_has_active_handle(const SavedExternalActorBinding* target,
                                         const trmod::veh_rt::VehicleRegistry& reg,
                                         trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (!target[i].valid || target[i].handle != h) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg.find(h);
            return inst && inst->active && !inst->suspended;
        }
        return false;
    }

    bool reconcile_exact_attachment_set(const SavedExternalActorBinding* target) {
        // 1. Collect and detach EVERY live vehicle actor in PopulationManager that is absent from
        //    target (or inactive/suspended in registry) - restores saved absences cleanly!
        struct ExtraItem { EntityId eid; trmod::veh_rt::VehicleHandle h; };
        struct ExtraCollect {
            const SavedExternalActorBinding* target;
            const trmod::veh_rt::VehicleRegistry* reg;
            ExtraItem items[trmod::veh_rt::kMaxInstances]{};
            int count = 0;
        };
        ExtraCollect ec{target, &reg_, {}, 0};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            ExtraCollect* c = static_cast<ExtraCollect*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) return true;
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            if (!target_has_active_handle(c->target, *c->reg, h)) {
                if (c->count < trmod::veh_rt::kMaxInstances) {
                    c->items[c->count++] = {a.entity_id, h};
                }
            }
            return true;
        }, &ec);
        bool all_ok = true;
        for (int i = 0; i < ec.count; ++i) {
            if (!unregister_external_vehicle(pop_, ec.items[i].eid, ec.items[i].h)) {
                all_ok = false;
            }
        }

        // 2. Attach / fully restore every active unsuspended entry in target!
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding sb = target[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || backend_.owner_of(inst->native_item) != sb.handle) {
                all_ok = false;
                continue;
            }
            if (const trmod::veh_rt::CarrierBackup* bk = reg_.backup_for_item(inst->native_item)) {
                if (bk->recovery_needed) {
                    all_ok = false;
                    continue;
                }
            }
            if (reattach_from_saved(sb) == INVALID_ID) {
                all_ok = false;
            }
        }
        return all_ok;
    }

    bool verify_exact_attachment_set(const SavedExternalActorBinding* target) const {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding& sb = target[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = reg_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (eid == INVALID_ID || pop_.find_actor(eid) == nullptr) return false;
        }
        struct ExactRev {
            const SavedExternalActorBinding* target;
            const trmod::veh_rt::VehicleRegistry* reg;
            bool ok = true;
        };
        ExactRev er{target, &reg_, true};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            ExactRev* c = static_cast<ExactRev*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) {
                c->ok = false;
                return false;
            }
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            if (!target_has_active_handle(c->target, *c->reg, h)) {
                c->ok = false;
                return false;
            }
            return true;
        }, &er);
        return er.ok;
    }

    EntityId reattach_from_saved(const SavedExternalActorBinding& sb) {
        const SavedExternalActorBinding copy = sb;
        const bool existed = (pop_.find_entity_by_external_handle(copy.handle.id, copy.handle.gen) != INVALID_ID);
        EntityId reid = existed
            ? pop_.find_entity_by_external_handle(copy.handle.id, copy.handle.gen)
            : attach_from_registry(copy.handle, copy.role, copy.layer,
                                   copy.half_x, copy.half_y, copy.half_z,
                                   copy.route_id, copy.route_phase,
                                   copy.extra_pin_flags);
        if (reid == INVALID_ID) return INVALID_ID;

        ExternalVehicleRestoreState st{};
        st.role                   = copy.role;
        st.layer                  = copy.layer;
        st.half_x                 = copy.half_x;
        st.half_y                 = copy.half_y;
        st.half_z                 = copy.half_z;
        st.route_id               = copy.route_id;
        st.route_phase            = copy.route_phase;
        st.pos                    = copy.pos;
        st.yaw_rad                = copy.yaw_rad;
        st.vx                     = copy.vx;
        st.vy                     = copy.vy;
        st.vz                     = copy.vz;
        st.cur_speed_u            = copy.cur_speed_u;
        st.lateral_offset_u       = copy.lateral_offset_u;
        st.speed_init             = copy.speed_init;
        st.pin_flags              = copy.extra_pin_flags;
        st.manual_route_suspended = copy.manual_route_suspended;
        st.wait_ticks             = copy.wait_ticks;
        st.yield_reverse_ticks    = copy.yield_reverse_ticks;
        st.deadlock_go_ticks      = copy.deadlock_go_ticks;
        st.wait_blocked_static    = copy.wait_blocked_static;
        st.wait_blocked_same_dir  = copy.wait_blocked_same_dir;
        st.yield_for_entity       = copy.yield_for_entity;
        st.progress_anchor_phase  = copy.progress_anchor_phase;
        st.no_progress_ticks      = copy.no_progress_ticks;
        st.activate_now           = copy.was_active;
        st.target_tier            = copy.was_tier;

        if (!pop_.restore_external_vehicle_state(reid, copy.handle.id, copy.handle.gen, st)) {
            if (!existed) {
                pop_.unregister_actor(reid);
            }
            return INVALID_ID;
        }
        if (const WorldActor* a = pop_.find_actor(reid)) {
            save_binding(capture_binding_from_actor(copy.handle, *a, reg_.find(copy.handle), &copy));
        }
        return reid;
    }

    struct Scratch {
        WiredRegistrySnapshot             recovery_snap{};
        trmod::veh::GarageData            recovery_garage_snap{};
        trmod::veh::GarageData            rollback_garage_snap{};
        trmod::veh::GarageData            repair_garage_backup{};
        trmod::veh_rt::RegistrySnapshot   repair_reg_backup{};
        SavedExternalActorBinding         repair_bindings_backup[trmod::veh_rt::kMaxInstances]{};
        WiredRecoveryRecord               recovery_records[trmod::veh_rt::kMaxInstances]{};
        WiredRecoveryRecord               saved_recs[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         bindings[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         rollback_bindings[trmod::veh_rt::kMaxInstances]{};
        trmod::veh_rt::RegistrySnapshot   rollback_reg_snap{};
    };

    PopulationManager&                pop_;
    PopulationItemReservationBackend& backend_;
    trmod::veh_rt::VehicleRegistry&   reg_;
    bool                              enforce_external_only_ = true;
    int                               coordinator_attach_depth_ = 0;
    int                               internal_recovery_depth_ = 0;
    WiredOpStatus                     last_op_status_ = WiredOpStatus::Ok;
    bool                              recovery_active_ = false;
    bool                              recovery_has_snap_ = false;
    bool                              recovery_has_garage_snap_ = false;
    bool                              recovery_needs_reg_restore_ = false;
    bool                              rollback_has_garage_snap_ = false;
    std::unique_ptr<Scratch>          s_;
};

// Unified population-aware coordinator wrapping the runtime VehicleRegistryOwner (single runtime
// registry owner in src/vehicle_pool.h). Automatically installs itself as the owner's single
// IPopulationTransactionHook when supported, performs preflighted coordinated fixed/traffic
// registration, strict off-camera > 90-block live-distance carrier lending with complete
// eligibility fallback, release, bay bind/release/wreck/recovery, single-boundary transactional
// garage + registry + population rollback, identity-preserving persistent recovery & checked
// repair, reload retaining the backend, and explicit final-exit unbind.
//
// Required game shutdown / reload order:
//   1. Declare in order: PopulationManager -> PopulationItemReservationBackend ->
//      VehicleRegistryOwner -> PopulationVehicleCoordinator (C++ destroys coordinator first).
//   2. Live reload: call coord.reload() or coord.reinit(...), then pop.release_level_storage() if needed.
//   3. Final exit: coord.shutdown_final() (or scope exit) uninstalls the transaction hook, detaches
//      actors, unbinds backend, unlocks PopulationManager, and republishes the cleared snapshot
//      before storage release.
template <typename Owner>
class PopulationVehicleCoordinatorT {
public:
    PopulationVehicleCoordinatorT(PopulationManager& pop,
                                  PopulationItemReservationBackend& backend,
                                  Owner& owner,
                                  bool enforce_external_only = true,
                                  bool reset_on_bind = true)
        : pop_(pop), backend_(backend), owner_(owner), enforce_external_only_(enforce_external_only),
          s_(new Scratch()) {
        backend_.bind(&pop_);
        owner_.bind_external_backend(&backend_);
        if (reset_on_bind) {
            owner_.reset_for_reload();
        }
        s_->tx_hook.bind(*this, owner_);
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        clear_saved_bindings();
        clear_recovery();
        if (!reset_on_bind) {
            import_untracked_live_actors();
        }
        sync_tracked_next_from_owner();
        last_op_status_ = WiredOpStatus::Ok;
    }

    ~PopulationVehicleCoordinatorT() {
        shutdown_final();
    }

    PopulationVehicleCoordinatorT(const PopulationVehicleCoordinatorT&) = delete;
    PopulationVehicleCoordinatorT& operator=(const PopulationVehicleCoordinatorT&) = delete;

    const Owner& owner() const { return owner_; }
    WiredOpStatus last_op_status() const { return last_op_status_; }
    bool transaction_hook_installed() const { return s_->tx_hook.installed(owner_); }
    bool authorize_owner_snapshot_restore(uint64_t nonce) const {
        return restore_auth_nonce_ != 0u && nonce == restore_auth_nonce_;
    }

    void set_native_repair_pending(bool pending) { external_repair_pending_ = pending; }
    bool native_repair_pending() const { return external_repair_pending_; }

    bool logical_recovery_pending() const {
        if (recovery_active_) return true;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) return true;
        }
        for (int i = trmod::veh_rt::kFirstTrafficItem; i <= trmod::veh_rt::kLastTrafficItem; ++i) {
            if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(i)) {
                if (bk->recovery_needed) return true;
            }
        }
        return false;
    }

    bool needs_recovery() const {
        return external_repair_pending_ || logical_recovery_pending();
    }

    int recovery_record_count() const {
        int n = 0;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) ++n;
        }
        return n;
    }

    const WiredRecoveryRecord* recovery_record(int index) const {
        if (index < 0) return nullptr;
        int seen = 0;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) {
                if (seen == index) return &s_->recovery_records[i];
                ++seen;
            }
        }
        return nullptr;
    }

    // IPopulationTransactionHook entry points (invoked automatically by owner_.execute_garage_transaction
    // through the installed hook adapter, providing ONE unified rollback boundary).
    bool begin_transaction(uint64_t& out_token,
                           const trmod::veh::GarageData* garage = nullptr) {
        if (internal_reg_tx_) {
            out_token = 0u;
            return true;
        }
        if (needs_recovery() || tx_active_) {
            out_token = 0u;
            return false;
        }
        import_untracked_live_actors();
        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->tx_bindings[i] = s_->bindings[i];
        }
        capture_tx_instances();
        tx_has_reg_snap_ = detail::owner_take_snapshot(owner_, s_->tx_reg_snap);
        if (garage && !tx_has_garage_snap_) {
            std::memcpy(&s_->tx_garage_snap, garage, sizeof(s_->tx_garage_snap));
            tx_has_garage_snap_ = true;
        }
        tx_active_ = true;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_action_mutated_ = false;
        tx_action_failed_ = false;
        tx_action_error_ = WiredOpStatus::Ok;
        tx_active_token_ = ++tx_token_seq_;
        out_token = tx_active_token_;
        return true;
    }

    // Optional pre-commit veto called BEFORE user commit() by updated VehicleRegistryOwner.
    // Reconciles population actors against post-action owner_ state and vetoes commit whenever
    // recovery was triggered, a rollback was forced, or any required actor failed to attach.
    bool pre_commit_transaction(uint64_t token,
                                const trmod::veh::GarageData* garage = nullptr) {
        if (internal_reg_tx_) return true;
        if (!tx_active_ || token != tx_active_token_) return false;
        if (tx_force_rollback_) return false;
        if (owner_.has_recovery_needed() ||
            owner_.last_transfer_error() == trmod::veh_rt::TransferError::RollbackFailed) {
            return false;
        }
        if (!reconcile_post_action_actors(garage)) {
            return false;
        }
        tx_pre_committed_ = true;
        return true;
    }

    bool transaction_mutated(uint64_t token) const {
        if (internal_reg_tx_ || !tx_active_ || token != tx_active_token_) return false;
        if (tx_action_mutated_ || tx_action_failed_ || tx_force_rollback_) return true;
        // Generic full-snapshot registry comparison when owner supports equals_snapshot;
        // fallback to staged instance checks only on older owners without equals_snapshot.
        if (tx_has_reg_snap_ && detail::has_owner_equals_snapshot<Owner>::value) {
            if (!detail::owner_equals_snapshot(owner_, s_->tx_reg_snap)) return true;
        } else {
            int cur_live = 0;
            for (int s = 0; s < owner_.slot_count(); ++s) {
                const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
                if (!inst || !inst->active || inst->suspended) continue;
                ++cur_live;
                bool found = false;
                for (int i = 0; i < tx_instance_count_; ++i) {
                    const TxInstanceSnapshot& ti = s_->tx_instances[i];
                    if (!ti.valid || ti.handle != inst->handle) continue;
                    found = (ti.native_item == inst->native_item &&
                             ti.role == inst->role &&
                             ti.bay_index == inst->bay_index &&
                             ti.wrecked_shell == inst->wrecked_shell);
                    break;
                }
                if (!found) return true;
            }
            if (cur_live != tx_instance_count_) return true;
        }

        // Generic full-binding actor state comparison against staged pre-tx bindings.
        struct DiffCtx {
            const SavedExternalActorBinding* tx_bindings;
            int seen = 0;
            bool diff = false;
        };
        DiffCtx dctx{s_->tx_bindings, 0, false};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            DiffCtx* c = static_cast<DiffCtx*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) return true;
            ++c->seen;
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            const SavedExternalActorBinding* sb = find_binding_in(c->tx_bindings, h);
            if (!sb) {
                c->diff = true;
                return false;
            }
            const SavedExternalActorBinding cur = capture_binding_from_actor(h, a, nullptr, nullptr);
            if (!detail::binding_actor_equals(*sb, cur)) {
                c->diff = true;
                return false;
            }
            return true;
        }, &dctx);
        if (dctx.diff) return true;
        int expected_actors = 0;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (!s_->tx_bindings[i].valid) continue;
            if (handle_in_tx_instances(s_->tx_bindings[i].handle)) ++expected_actors;
        }
        return dctx.seen != expected_actors;
    }

    void commit_transaction(uint64_t token) {
        if (internal_reg_tx_) return;
        if (!tx_active_ || token != tx_active_token_) return;
        bool ok = true;
        if (!tx_pre_committed_) {
            ok = !tx_force_rollback_ &&
                 !owner_.has_recovery_needed() &&
                 owner_.last_transfer_error() != trmod::veh_rt::TransferError::RollbackFailed &&
                 reconcile_post_action_actors();
        } else {
            ok = !owner_.has_recovery_needed() && verify_wired_invariants(nullptr);
        }
        if (!ok) {
            capture_tx_rollback_recovery(
                owner_.last_transfer_error() != trmod::veh_rt::TransferError::None
                    ? map_transfer_error(owner_.last_transfer_error())
                    : WiredOpStatus::RollbackFailed);
            last_op_status_ = WiredOpStatus::RollbackFailed;
        } else {
            refresh_saved_bindings();
        }
        pop_.publish_snapshot_now();
        tx_active_ = false;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_has_garage_snap_ = false;
        tx_has_reg_snap_ = false;
    }

    bool rollback_transaction(uint64_t token) {
        if (internal_reg_tx_) return true;
        if (!tx_active_ || token != tx_active_token_) return false;

        bool act_ok = false;
        {
            AttachScope rec_scope(internal_recovery_depth_);
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->tx_bindings[i];
            }
            act_ok = reconcile_exact_attachment_set(s_->bindings);
        }
        const bool exact_ok = act_ok && verify_exact_attachment_set(s_->bindings);
        const bool reg_matches_tx = verify_owner_matches_tx_instances();
        const bool reg_clean = !owner_.has_recovery_needed() &&
                               owner_.last_transfer_error() == trmod::veh_rt::TransferError::None;
        const bool clean_rb = reg_clean && reg_matches_tx && exact_ok;

        if (clean_rb) {
            clear_recovery();
            pop_.publish_snapshot_now();
            tx_active_ = false;
            tx_pre_committed_ = false;
            tx_force_rollback_ = false;
            tx_has_garage_snap_ = false;
            tx_has_reg_snap_ = false;
            return true;
        }

        capture_tx_rollback_recovery(
            owner_.last_transfer_error() != trmod::veh_rt::TransferError::None
                ? map_transfer_error(owner_.last_transfer_error())
                : WiredOpStatus::RollbackFailed);
        pop_.publish_snapshot_now();
        tx_active_ = false;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_has_garage_snap_ = false;
        tx_has_reg_snap_ = false;
        return false;
    }

    void shutdown_final() {
        if (shutdown_done_) return;
        shutdown_done_ = true;
        s_->tx_hook.unbind(owner_);
        tx_active_ = false;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_has_garage_snap_ = false;
        tx_has_reg_snap_ = false;
        clear_saved_bindings();
        clear_recovery();
        if (owner_.reservation_backend() == &backend_) {
            owner_.shutdown_final();
        }
        pop_.set_external_vehicle_binding_locked(false);
        pop_.set_external_vehicle_validators(nullptr, nullptr, nullptr);
        pop_.publish_snapshot_now();
        tracked_next_known_ = false;
        last_op_status_ = WiredOpStatus::Ok;
    }

    void reload() {
        shutdown_done_ = false;
        tx_active_ = false;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_has_garage_snap_ = false;
        tx_has_reg_snap_ = false;
        clear_saved_bindings();
        clear_recovery();
        owner_.reset_for_reload();
        if (tracked_next_known_) {
            tracked_next_id_ = 1u;
            tracked_next_gen_ = (tracked_next_gen_ + 1u == 0u) ? 1u : (tracked_next_gen_ + 1u);
        }
        pop_.reset();
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        s_->tx_hook.bind(*this, owner_);
        pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
    }

    bool reinit(const PopulationConfig& cfg, const PoolManifest& manifest,
                NativeSlotBridge* bridge = nullptr) {
        shutdown_done_ = false;
        tx_active_ = false;
        tx_pre_committed_ = false;
        tx_force_rollback_ = false;
        tx_has_garage_snap_ = false;
        tx_has_reg_snap_ = false;
        clear_saved_bindings();
        clear_recovery();
        owner_.reset_for_reload();
        if (tracked_next_known_) {
            tracked_next_id_ = 1u;
            tracked_next_gen_ = (tracked_next_gen_ + 1u == 0u) ? 1u : (tracked_next_gen_ + 1u);
        }
        PopulationConfig eff_cfg = cfg;
        if (enforce_external_only_) eff_cfg.external_vehicles_only = true;
        const bool ok = pop_.init(eff_cfg, manifest, bridge);
        pop_.set_external_vehicle_binding_locked(enforce_external_only_);
        pop_.set_external_vehicle_validators(&validate_attach_cb, &validate_role_cb, this);
        s_->tx_hook.bind(*this, owner_);
        pop_.publish_snapshot_now();
        last_op_status_ = ok ? WiredOpStatus::Ok : WiredOpStatus::InvalidArgs;
        return ok;
    }

    trmod::veh_rt::VehicleHandle register_fixed_coordinated(
        int native_item, const char* def_id, int object_id,
        WorldPos pos, float yaw, int room,
        VehicleRoleKind role = VehicleRoleKind::FixedResident,
        int16_t layer = 0, int32_t half_x = 410, int32_t half_y = 380, int32_t half_z = 910,
        EntityId* out_entity_id = nullptr) {
        if (out_entity_id) *out_entity_id = INVALID_ID;
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return trmod::veh_rt::VehicleHandle{};
        }
        if (owner_.reservation_backend() != &backend_ ||
            native_item < 0 || native_item >= POP_MAX_RESIDENT_ITEMS ||
            object_id <= 0 || object_id > POP_MAX_OBJECT_ID ||
            backend_.is_protected(native_item)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return trmod::veh_rt::VehicleHandle{};
        }
        const trmod::veh::VehicleDef* def = (def_id && owner_.def_bank())
            ? owner_.def_bank()->find(def_id) : nullptr;
        if (!ScopedVehicleRegistryBinding::is_role_compatible(
                trmod::veh_rt::CarrierRole::FixedResident, role, def)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return trmod::veh_rt::VehicleHandle{};
        }
        if (backend_.owner_of(native_item).valid()) {
            set_op_error(WiredOpStatus::ReserveRefused);
            return trmod::veh_rt::VehicleHandle{};
        }
        // Pre-flight predicted next handle EntityId BEFORE touching VehicleRegistryOwner so
        // collisions leave owner_, backend_, and handle counters completely untouched!
        sync_tracked_next_from_owner();
        const trmod::veh_rt::VehicleHandle pred = predict_next_handle();
        if (pred.valid()) {
            const EntityId peid = external_vehicle_entity_id(pred);
            if (peid == INVALID_ID || pop_.find_actor(peid) != nullptr) {
                set_op_error(WiredOpStatus::PreFlightConflict);
                return trmod::veh_rt::VehicleHandle{};
            }
        }

        // Execute registration + actor attachment atomically inside a rollback-protected scope
        // so any unexpected post-registration attachment failure performs a real unregister!
        trmod::veh_rt::VehicleHandle h{};
        EntityId eid = INVALID_ID;
        bool attach_failed = false;
        trmod::veh_rt::TransferError rb_err = trmod::veh_rt::TransferError::None;
        if (tx_active_) {
            h = owner_.register_fixed(
                native_item, def_id, object_id,
                static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z), yaw, room);
            if (!h.valid()) {
                set_op_error(WiredOpStatus::ReserveRefused);
                return trmod::veh_rt::VehicleHandle{};
            }
            note_issued_handle(h);
            tx_action_mutated_ = true;
            eid = attach_from_owner(h, role, layer, half_x, half_y, half_z);
            if (eid == INVALID_ID) {
                tx_action_failed_ = true;
                set_op_error(WiredOpStatus::AttachFailed);
                return trmod::veh_rt::VehicleHandle{};
            }
        } else {
            trmod::veh::GarageData dummy_g{};
            bool changed = false;
            internal_reg_tx_ = true;
            (void)owner_.execute_garage_transaction(
                dummy_g,
                [&]() -> bool {
                    h = owner_.register_fixed(
                        native_item, def_id, object_id,
                        static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z), yaw, room);
                    if (!h.valid()) return false;
                    note_issued_handle(h);
                    eid = attach_from_owner(h, role, layer, half_x, half_y, half_z);
                    if (eid == INVALID_ID) {
                        attach_failed = true;
                        return true;
                    }
                    return true;
                },
                [&](const trmod::veh::GarageData&, const trmod::veh::GarageData&) -> bool {
                    return !attach_failed;
                },
                &changed, &rb_err);
            internal_reg_tx_ = false;
            if (!h.valid()) {
                set_op_error(WiredOpStatus::ReserveRefused);
                return trmod::veh_rt::VehicleHandle{};
            }
            if (attach_failed) {
                if (rb_err != trmod::veh_rt::TransferError::None || owner_.find(h) != nullptr) {
                    capture_recovery_state(WiredOpStatus::RollbackFailed, false,
                                           native_item, h, trmod::veh_rt::VehicleHandle{},
                                           role, layer, def_id,
                                           trmod::veh_rt::CarrierRole::FixedResident, -1);
                    set_op_error(WiredOpStatus::RollbackFailed);
                } else {
                    set_op_error(WiredOpStatus::AttachFailed);
                }
                pop_.publish_snapshot_now();
                return trmod::veh_rt::VehicleHandle{};
            }
        }
        if (out_entity_id) *out_entity_id = eid;
        last_op_status_ = WiredOpStatus::Ok;
        return h;
    }

    trmod::veh_rt::VehicleHandle register_traffic_coordinated(
        int native_item, const char* def_id, int object_id, int orig_quest_npc,
        WorldPos pos, float yaw, int room,
        int16_t layer = 0, int32_t half_x = 410, int32_t half_y = 380, int32_t half_z = 910,
        uint32_t route_id = POP_INVALID_ROUTE, double route_phase = 0.0,
        EntityId* out_entity_id = nullptr) {
        if (out_entity_id) *out_entity_id = INVALID_ID;
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return trmod::veh_rt::VehicleHandle{};
        }
        if (owner_.reservation_backend() != &backend_ ||
            native_item < trmod::veh_rt::kFirstTrafficItem ||
            native_item > trmod::veh_rt::kLastTrafficItem ||
            object_id <= 0 || object_id > POP_MAX_OBJECT_ID ||
            backend_.is_protected(native_item)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return trmod::veh_rt::VehicleHandle{};
        }
        if (route_id != POP_INVALID_ROUTE && pop_.get_route(route_id) == nullptr) {
            set_op_error(WiredOpStatus::PreFlightConflict);
            return trmod::veh_rt::VehicleHandle{};
        }
        if (backend_.owner_of(native_item).valid()) {
            set_op_error(WiredOpStatus::ReserveRefused);
            return trmod::veh_rt::VehicleHandle{};
        }
        sync_tracked_next_from_owner();
        const trmod::veh_rt::VehicleHandle pred = predict_next_handle();
        if (pred.valid()) {
            const EntityId peid = external_vehicle_entity_id(pred);
            if (peid == INVALID_ID || pop_.find_actor(peid) != nullptr) {
                set_op_error(WiredOpStatus::PreFlightConflict);
                return trmod::veh_rt::VehicleHandle{};
            }
        }

        trmod::veh_rt::VehicleHandle h{};
        EntityId eid = INVALID_ID;
        bool attach_failed = false;
        trmod::veh_rt::TransferError rb_err = trmod::veh_rt::TransferError::None;
        if (tx_active_) {
            h = owner_.register_traffic(
                native_item, def_id, object_id, orig_quest_npc,
                static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z), yaw, room);
            if (!h.valid()) {
                set_op_error(WiredOpStatus::ReserveRefused);
                return trmod::veh_rt::VehicleHandle{};
            }
            note_issued_handle(h);
            tx_action_mutated_ = true;
            eid = attach_from_owner(
                h, VehicleRoleKind::Traffic, layer, half_x, half_y, half_z, route_id, route_phase);
            if (eid == INVALID_ID) {
                tx_action_failed_ = true;
                set_op_error(WiredOpStatus::AttachFailed);
                return trmod::veh_rt::VehicleHandle{};
            }
        } else {
            trmod::veh::GarageData dummy_g{};
            bool changed = false;
            internal_reg_tx_ = true;
            (void)owner_.execute_garage_transaction(
                dummy_g,
                [&]() -> bool {
                    h = owner_.register_traffic(
                        native_item, def_id, object_id, orig_quest_npc,
                        static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z), yaw, room);
                    if (!h.valid()) return false;
                    note_issued_handle(h);
                    eid = attach_from_owner(
                        h, VehicleRoleKind::Traffic, layer, half_x, half_y, half_z, route_id, route_phase);
                    if (eid == INVALID_ID) {
                        attach_failed = true;
                        return true;
                    }
                    return true;
                },
                [&](const trmod::veh::GarageData&, const trmod::veh::GarageData&) -> bool {
                    return !attach_failed;
                },
                &changed, &rb_err);
            internal_reg_tx_ = false;
            if (!h.valid()) {
                set_op_error(WiredOpStatus::ReserveRefused);
                return trmod::veh_rt::VehicleHandle{};
            }
            if (attach_failed) {
                if (rb_err != trmod::veh_rt::TransferError::None || owner_.find(h) != nullptr) {
                    capture_recovery_state(WiredOpStatus::RollbackFailed, false,
                                           native_item, h, trmod::veh_rt::VehicleHandle{},
                                           VehicleRoleKind::Traffic, layer, def_id,
                                           trmod::veh_rt::CarrierRole::TrafficPatrol, -1);
                    set_op_error(WiredOpStatus::RollbackFailed);
                } else {
                    set_op_error(WiredOpStatus::AttachFailed);
                }
                pop_.publish_snapshot_now();
                return trmod::veh_rt::VehicleHandle{};
            }
        }
        if (out_entity_id) *out_entity_id = eid;
        last_op_status_ = WiredOpStatus::Ok;
        return h;
    }

    bool detach_from_owner(trmod::veh_rt::VehicleHandle handle) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!handle.valid()) return false;
        const EntityId eid = pop_.find_entity_by_external_handle(handle.id, handle.gen);
        if (eid == INVALID_ID) return false;
        if (!unregister_external_vehicle(pop_, eid, handle)) return false;
        erase_saved_binding(handle);
        return true;
    }

    EntityId attach_from_owner(trmod::veh_rt::VehicleHandle handle,
                               VehicleRoleKind role,
                               int16_t layer = 0,
                               int32_t half_x = 410,
                               int32_t half_y = 380,
                               int32_t half_z = 910,
                               uint32_t route_id = POP_INVALID_ROUTE,
                               double route_phase = 0.0,
                               uint32_t extra_pin_flags = PIN_NONE) {
        if (internal_recovery_depth_ == 0 && needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return INVALID_ID;
        }
        if (!handle.valid() || role == VehicleRoleKind::None) return INVALID_ID;
        if (owner_.reservation_backend() != &backend_) return INVALID_ID;
        const trmod::veh_rt::VehicleInstance* inst = owner_.find(handle);
        if (!inst || !inst->active || inst->suspended) return INVALID_ID;
        if (inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) return INVALID_ID;
        if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(inst->native_item)) {
            if (bk->recovery_needed) return INVALID_ID;
        }
        if (inst->object_id <= 0 || inst->object_id > POP_MAX_OBJECT_ID) return INVALID_ID;
        if (backend_.owner_of(inst->native_item) != handle) return INVALID_ID;
        const trmod::veh::VehicleDef* def = owner_.def_bank() ? owner_.def_bank()->find(inst->def_id) : nullptr;
        if (!ScopedVehicleRegistryBinding::is_role_compatible(inst->role, role, def)) return INVALID_ID;

        const EntityId eid = external_vehicle_entity_id(handle);
        if (eid == INVALID_ID) return INVALID_ID;

        ActorSpawnDesc ad{};
        ad.entity_id         = eid;
        ad.external_id       = handle.id;
        ad.external_gen      = handle.gen;
        ad.kind              = ActorKind::Vehicle;
        ad.vehicle_role      = role;
        ad.pool_kind         = SlotPoolKind::Vehicle;
        ad.pos               = WorldPos{
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.x))),
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.y))),
            static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.z)))
        };
        ad.layer             = layer;
        ad.yaw_rad           = inst->sim.yaw;
        ad.half_x            = half_x;
        ad.half_y            = half_y;
        ad.half_z            = half_z;
        ad.object_id         = static_cast<int16_t>(inst->object_id);
        std::memcpy(ad.livery_rgb, inst->paint, 3);
        std::memcpy(ad.accent_rgb, inst->roof_paint, 3);
        ad.route_id          = route_id;
        ad.route_phase       = route_phase;
        ad.pin_flags         = extra_pin_flags;
        if (role == VehicleRoleKind::OwnedOrOneOff) {
            ad.pin_flags |= PIN_OWNED_VEHICLE;
        } else if (role == VehicleRoleKind::PlayerDriven) {
            ad.pin_flags |= PIN_PLAYER_VEHICLE;
        }
        ad.fixed_native      = true;
        ad.fixed_item_index  = static_cast<int16_t>(inst->native_item);
        ad.ambient           = false;
        ad.carrier_evictable = (role == VehicleRoleKind::Traffic);

        {
            AttachScope auth(coordinator_attach_depth_);
            if (!pop_.register_bound_external_vehicle(ad)) return INVALID_ID;
        }
        if (const WorldActor* a = pop_.find_actor(eid)) {
            save_binding(capture_binding_from_actor(handle, *a, inst, nullptr));
        }
        return eid;
    }

    trmod::veh_rt::VehicleHandle acquire_carrier_coordinated(
        const CameraView& view,
        const char* def_id,
        trmod::veh_rt::CarrierRole carrier_role,
        int bay_index,
        const char* spawn_id,
        WorldPos spawn_pos,
        float spawn_yaw,
        int spawn_room,
        VehicleRoleKind pop_role,
        trmod::veh::GarageData* garage = nullptr,
        trmod::veh_rt::CarrierOccupiedFn extra_occupied_fn = nullptr,
        void* extra_occupied_ctx = nullptr,
        int16_t layer = 0,
        EntityId* out_entity_id = nullptr) {
        if (out_entity_id) *out_entity_id = INVALID_ID;
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return trmod::veh_rt::VehicleHandle{};
        }
        last_op_status_ = WiredOpStatus::Ok;
        if (owner_.reservation_backend() != &backend_) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return trmod::veh_rt::VehicleHandle{};
        }
        const trmod::veh::VehicleDef* def = (def_id && owner_.def_bank())
            ? owner_.def_bank()->find(def_id) : nullptr;
        if (!ScopedVehicleRegistryBinding::is_role_compatible(carrier_role, pop_role, def)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return trmod::veh_rt::VehicleHandle{};
        }

        sync_patrol_poses_to_owner();

        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->staged_bindings[i] = s_->bindings[i];
        staged_has_reg_snap_ = detail::owner_take_snapshot(owner_, s_->staged_reg_snap);
        staged_has_garage_snap_ = (garage != nullptr);
        if (garage) s_->staged_garage_snap = *garage;

        // Pre-flight prospective issued handle's derived EntityId BEFORE touching owner_!
        sync_tracked_next_from_owner();
        const trmod::veh_rt::VehicleHandle pred = predict_next_handle();
        if (pred.valid()) {
            const EntityId peid = external_vehicle_entity_id(pred);
            if (peid == INVALID_ID || pop_.find_actor(peid) != nullptr) {
                set_op_error(WiredOpStatus::PreFlightConflict);
                return trmod::veh_rt::VehicleHandle{};
            }
        }

        const int best_item = pick_farthest_eligible_item(view, extra_occupied_fn, extra_occupied_ctx);
        if (best_item < 0) {
            set_op_error(WiredOpStatus::ReserveRefused);
            return trmod::veh_rt::VehicleHandle{};
        }
        trmod::veh_rt::VehicleHandle expected_patrol{};
        if (const trmod::veh_rt::VehicleInstance* pinst = owner_.find_by_item(best_item)) {
            expected_patrol = pinst->handle;
        }

        struct BestItemCtx { int best_item; };
        BestItemCtx bctx{best_item};
        auto only_best_filter = [](int native_item, void* raw_ctx) -> bool {
            const BestItemCtx* c = static_cast<const BestItemCtx*>(raw_ctx);
            return !c || native_item != c->best_item;
        };

        const trmod::veh_rt::VehicleHandle h = owner_.acquire_carrier(
            def_id, carrier_role, bay_index, spawn_id,
            static_cast<float>(view.focus_pos.x), static_cast<float>(view.focus_pos.z),
            view.forward_x, view.forward_z,
            static_cast<float>(spawn_pos.x), static_cast<float>(spawn_pos.y),
            static_cast<float>(spawn_pos.z), spawn_yaw, spawn_room,
            garage, only_best_filter, &bctx);
        if (!h.valid()) {
            if (pred.valid()) note_issued_handle(pred);
            const auto te = owner_.last_transfer_error();
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->bindings[i] = s_->staged_bindings[i];
            const bool act_ok = reconcile_exact_attachment_set(s_->bindings);
            if (te == trmod::veh_rt::TransferError::RollbackFailed || !act_ok || needs_recovery()) {
                tx_action_mutated_ = true;
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       best_item, trmod::veh_rt::VehicleHandle{}, expected_patrol,
                                       pop_role, layer, def_id, carrier_role, bay_index);
                set_op_error(WiredOpStatus::RollbackFailed);
            } else {
                const WiredOpStatus st = (te != trmod::veh_rt::TransferError::None)
                                       ? map_transfer_error(te)
                                       : WiredOpStatus::ReserveRefused;
                set_op_error(st);
            }
            if (!tx_active_) pop_.publish_snapshot_now();
            return trmod::veh_rt::VehicleHandle{};
        }
        note_issued_handle(h);
        tx_action_mutated_ = true;

        const int acquired_item = owner_.find(h) ? owner_.find(h)->native_item : best_item;
        int32_t hx = 410, hy = 380, hz = 910;
        detail::vehicle_def_extents(def, hx, hy, hz);
        const EntityId eid = attach_from_owner(h, pop_role, layer, hx, hy, hz);
        if (eid == INVALID_ID) {
            const bool rb_ok = owner_.release_carrier(h, garage);
            const bool loan_gone = (owner_.find(h) == nullptr);
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->bindings[i] = s_->staged_bindings[i];
            const bool act_ok = rb_ok && loan_gone && reconcile_exact_attachment_set(s_->bindings);
            const bool clean_rb = act_ok &&
                                  owner_.last_transfer_error() != trmod::veh_rt::TransferError::RollbackFailed &&
                                  verify_wired_invariants(garage);
            if (!clean_rb) {
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       acquired_item, h, expected_patrol, pop_role, layer, def_id,
                                       carrier_role, bay_index);
                set_op_error(WiredOpStatus::RollbackFailed);
            } else {
                set_op_error(WiredOpStatus::AttachFailed);
            }
            if (!tx_active_) pop_.publish_snapshot_now();
            return trmod::veh_rt::VehicleHandle{};
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        if (out_entity_id) *out_entity_id = eid;
        return h;
    }

    bool release_carrier_coordinated(trmod::veh_rt::VehicleHandle h,
                                     trmod::veh::GarageData* garage = nullptr,
                                     int16_t fallback_patrol_layer = 0,
                                     EntityId* out_resumed_entity_id = nullptr) {
        if (out_resumed_entity_id) *out_resumed_entity_id = INVALID_ID;
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        last_op_status_ = WiredOpStatus::Ok;
        if (!h.valid() || owner_.reservation_backend() != &backend_) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        const trmod::veh_rt::VehicleInstance* inst = owner_.find(h);
        if (!inst || !inst->active) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        const int ni = inst->native_item;
        const trmod::veh_rt::CarrierRole loan_carrier_role = inst->role;
        const int loan_bay_index = inst->bay_index;
        char loan_def_id[64]{};
        std::memcpy(loan_def_id, inst->def_id, sizeof(loan_def_id));
        loan_def_id[sizeof(loan_def_id) - 1] = '\0';
        const VehicleRoleKind loan_role = find_saved_binding(h) ? find_saved_binding(h)->role : VehicleRoleKind::OwnedOrOneOff;
        const int16_t loan_layer = find_saved_binding(h) ? find_saved_binding(h)->layer : 0;

        trmod::veh_rt::VehicleHandle expected_patrol{};
        if (ni >= 0) {
            if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(ni)) {
                if (bk->leased && bk->lease_handle == h) expected_patrol = bk->patrol_handle;
            }
        }

        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->staged_bindings[i] = s_->bindings[i];
        staged_has_reg_snap_ = detail::owner_take_snapshot(owner_, s_->staged_reg_snap);
        staged_has_garage_snap_ = (garage != nullptr);
        if (garage) s_->staged_garage_snap = *garage;

        if (expected_patrol.valid()) {
            const EntityId target_eid = external_vehicle_entity_id(expected_patrol);
            if (target_eid == INVALID_ID) {
                set_op_error(WiredOpStatus::InvalidArgs);
                return false;
            }
            if (const WorldActor* conflict = pop_.find_actor(target_eid)) {
                if (conflict->kind != ActorKind::Vehicle ||
                    conflict->external_id != expected_patrol.id ||
                    conflict->external_gen != expected_patrol.gen) {
                    set_op_error(WiredOpStatus::PreFlightConflict);
                    return false;
                }
            }
            if (const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol)) {
                if (sb->route_id != POP_INVALID_ROUTE && pop_.get_route(sb->route_id) == nullptr) {
                    set_op_error(WiredOpStatus::PreFlightConflict);
                    return false;
                }
            }
        }

        if (!owner_.release_carrier(h, garage)) {
            const auto te = owner_.last_transfer_error();
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->bindings[i] = s_->staged_bindings[i];
            const bool act_ok = reconcile_exact_attachment_set(s_->bindings);
            if (te == trmod::veh_rt::TransferError::RollbackFailed || !act_ok || needs_recovery()) {
                tx_action_mutated_ = true;
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       ni, h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, loan_bay_index);
                set_op_error(WiredOpStatus::RollbackFailed);
            } else {
                set_op_error(map_transfer_error(te));
            }
            if (!tx_active_) pop_.publish_snapshot_now();
            return false;
        }
        tx_action_mutated_ = true;
        erase_saved_binding(h);

        bool post_ok = (owner_.find(h) == nullptr);
        EntityId reid = INVALID_ID;
        if (post_ok && expected_patrol.valid()) {
            const trmod::veh_rt::VehicleInstance* pinst = owner_.find(expected_patrol);
            if (ni < 0 || backend_.owner_of(ni) != expected_patrol ||
                !pinst || !pinst->active || pinst->suspended || pinst->native_item != ni) {
                post_ok = false;
            } else {
                if (const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol)) {
                    reid = reattach_from_saved(*sb);
                } else {
                    reid = attach_from_owner(expected_patrol, VehicleRoleKind::Traffic, fallback_patrol_layer);
                }
                if (reid == INVALID_ID) post_ok = false;
            }
        } else if (post_ok && ni >= 0 && backend_.owner_of(ni).valid()) {
            post_ok = false;
        }

        if (!post_ok) {
            bool clean_rb = false;
            if (staged_has_reg_snap_ && restore_owner_snapshot_internal(s_->staged_reg_snap)) {
                if (garage && staged_has_garage_snap_) *garage = s_->staged_garage_snap;
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->bindings[i] = s_->staged_bindings[i];
                clean_rb = reconcile_exact_attachment_set(s_->bindings) && verify_wired_invariants(garage);
            }
            if (!clean_rb) {
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::RollbackFailed, garage != nullptr,
                                       ni, h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, loan_bay_index);
                set_op_error(WiredOpStatus::RollbackFailed);
            } else {
                set_op_error(WiredOpStatus::AttachFailed);
            }
            if (!tx_active_) pop_.publish_snapshot_now();
            return false;
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        if (out_resumed_entity_id) *out_resumed_entity_id = reid;
        return true;
    }

    bool bind_to_bay_coordinated(trmod::veh_rt::VehicleHandle h, int bay, trmod::veh::GarageData& g) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!owner_.bind_to_bay(h, bay, g)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        sync_tracked_next_from_owner();
        tx_action_mutated_ = true;
        const EntityId eid = pop_.find_entity_by_external_handle(h.id, h.gen);
        if (eid != INVALID_ID) {
            if (const WorldActor* a = pop_.find_actor(eid)) {
                const VehicleRoleKind want_role = (a->vehicle_role == VehicleRoleKind::PlayerDriven)
                                                ? VehicleRoleKind::PlayerDriven
                                                : VehicleRoleKind::OwnedOrOneOff;
                (void)pop_.set_vehicle_role(eid, want_role, h.id, h.gen);
                if (const WorldActor* a2 = pop_.find_actor(eid)) {
                    save_binding(capture_binding_from_actor(h, *a2, owner_.find(h), nullptr));
                }
            }
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    bool release_bay_binding_coordinated(int bay, trmod::veh::GarageData& g, bool despawn_if_leased = true) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        trmod::veh_rt::VehicleHandle old_h{};
        trmod::veh_rt::VehicleHandle expected_patrol{};
        int ni = -1;
        char loan_def_id[64]{};
        VehicleRoleKind loan_role = VehicleRoleKind::OwnedOrOneOff;
        int16_t loan_layer = 0;
        trmod::veh_rt::CarrierRole loan_carrier_role = trmod::veh_rt::CarrierRole::OwnedBay;

        refresh_saved_bindings();
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->staged_bindings[i] = s_->bindings[i];
        staged_has_reg_snap_ = detail::owner_take_snapshot(owner_, s_->staged_reg_snap);
        staged_has_garage_snap_ = true;
        s_->staged_garage_snap = g;

        if (const trmod::veh_rt::VehicleInstance* inst = owner_.find_by_bay(bay)) {
            old_h = inst->handle;
            ni = inst->native_item;
            loan_carrier_role = inst->role;
            std::memcpy(loan_def_id, inst->def_id, sizeof(loan_def_id));
            loan_def_id[sizeof(loan_def_id) - 1] = '\0';
            if (const SavedExternalActorBinding* lsb = find_saved_binding(old_h)) {
                loan_role = lsb->role;
                loan_layer = lsb->layer;
            }
            if (despawn_if_leased && ni >= 0) {
                if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(ni)) {
                    if (bk->leased && bk->lease_handle == old_h) expected_patrol = bk->patrol_handle;
                }
            }
        }

        // Pre-flight resumed patrol EntityId & route BEFORE mutating bay or registry!
        if (despawn_if_leased && expected_patrol.valid()) {
            const EntityId peid = external_vehicle_entity_id(expected_patrol);
            if (peid == INVALID_ID) {
                set_op_error(WiredOpStatus::InvalidArgs);
                return false;
            }
            if (const WorldActor* conflict = pop_.find_actor(peid)) {
                if (conflict->kind != ActorKind::Vehicle ||
                    conflict->external_id != expected_patrol.id ||
                    conflict->external_gen != expected_patrol.gen) {
                    set_op_error(WiredOpStatus::PreFlightConflict);
                    return false;
                }
            }
            if (const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol)) {
                if (sb->route_id != POP_INVALID_ROUTE && pop_.get_route(sb->route_id) == nullptr) {
                    set_op_error(WiredOpStatus::PreFlightConflict);
                    return false;
                }
            }
        }

        if (!owner_.release_bay_binding(bay, g, despawn_if_leased)) {
            const auto te = owner_.last_transfer_error();
            const WiredOpStatus st = (te != trmod::veh_rt::TransferError::None)
                                   ? map_transfer_error(te) : WiredOpStatus::InvalidArgs;
            if (owner_.has_recovery_needed() || te == trmod::veh_rt::TransferError::RollbackFailed) {
                tx_action_mutated_ = true;
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::RollbackFailed, true,
                                       ni, old_h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, bay);
                set_op_error(WiredOpStatus::RollbackFailed);
            } else {
                set_op_error(st);
            }
            return false;
        }
        tx_action_mutated_ = true;

        // 1. Detect double-fault inside release_carrier (which VehicleRegistry::release_bay_binding
        //    can still return true from while setting bk.recovery_needed and deactivating old_h!).
        if (owner_.has_recovery_needed() ||
            owner_.last_transfer_error() == trmod::veh_rt::TransferError::RollbackFailed) {
            tx_action_failed_ = true;
            capture_recovery_state(WiredOpStatus::RollbackFailed, true,
                                   ni, old_h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                   loan_carrier_role, bay);
            set_op_error(WiredOpStatus::RollbackFailed);
            if (!tx_active_) pop_.publish_snapshot_now();
            return false;
        }

        if (despawn_if_leased && old_h.valid()) {
            const trmod::veh_rt::VehicleInstance* live_old = owner_.find(old_h);
            if (live_old != nullptr && live_old->active && !live_old->suspended) {
                // 2. Fallback to live loan (e.g. single reserve refusal during carrier return kept
                //    old_h live as RareSpawn while backend release detached its actor): restore its
                //    exact actor BEFORE permitting commit!
                EntityId leid = pop_.find_entity_by_external_handle(old_h.id, old_h.gen);
                if (leid == INVALID_ID) {
                    const SavedExternalActorBinding* lsb = find_saved_binding(old_h);
                    leid = lsb ? reattach_from_saved(*lsb)
                               : attach_from_owner(old_h, loan_role, loan_layer);
                }
                if (leid == INVALID_ID || !verify_wired_invariants(&g)) {
                    tx_action_failed_ = true;
                    capture_recovery_state(WiredOpStatus::AttachFailed, true,
                                           ni, old_h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                           live_old->role, -1);
                    set_op_error(WiredOpStatus::AttachFailed);
                    if (!tx_active_) pop_.publish_snapshot_now();
                    return false;
                }
                if (const WorldActor* a = pop_.find_actor(leid)) {
                    save_binding(capture_binding_from_actor(old_h, *a, live_old, nullptr));
                }
            } else {
                // 3. Despawn succeeded: erase old loan binding and reattach the resumed patrol!
                erase_saved_binding(old_h);
                if (expected_patrol.valid()) {
                    const trmod::veh_rt::VehicleInstance* pinst = owner_.find(expected_patrol);
                    EntityId pe = INVALID_ID;
                    if (pinst && pinst->active && !pinst->suspended &&
                        ni >= 0 && backend_.owner_of(ni) == expected_patrol) {
                        const SavedExternalActorBinding* sb = find_saved_binding(expected_patrol);
                        pe = sb ? reattach_from_saved(*sb)
                                : attach_from_owner(expected_patrol, VehicleRoleKind::Traffic);
                    }
                    if (pe == INVALID_ID || !verify_wired_invariants(&g)) {
                        tx_action_failed_ = true;
                        capture_recovery_state(WiredOpStatus::RollbackFailed, true,
                                               ni, old_h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                               loan_carrier_role, bay);
                        set_op_error(WiredOpStatus::RollbackFailed);
                        if (!tx_active_) pop_.publish_snapshot_now();
                        return false;
                    }
                }
            }
        } else if (old_h.valid() && owner_.find(old_h) != nullptr) {
            EntityId leid = pop_.find_entity_by_external_handle(old_h.id, old_h.gen);
            if (leid == INVALID_ID) {
                const SavedExternalActorBinding* lsb = find_saved_binding(old_h);
                leid = lsb ? reattach_from_saved(*lsb)
                           : attach_from_owner(old_h, loan_role, loan_layer);
            }
            if (leid == INVALID_ID || !verify_wired_invariants(&g)) {
                tx_action_failed_ = true;
                capture_recovery_state(WiredOpStatus::AttachFailed, true,
                                       ni, old_h, expected_patrol, loan_role, loan_layer, loan_def_id,
                                       loan_carrier_role, bay);
                set_op_error(WiredOpStatus::AttachFailed);
                if (!tx_active_) pop_.publish_snapshot_now();
                return false;
            }
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    bool mark_instance_wrecked_coordinated(trmod::veh_rt::VehicleHandle h, trmod::veh::GarageData* g,
                                           bool* out_permanent_loss = nullptr) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!owner_.mark_instance_wrecked(h, g, out_permanent_loss)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        tx_action_mutated_ = true;
        const EntityId eid = pop_.find_entity_by_external_handle(h.id, h.gen);
        if (eid != INVALID_ID) {
            (void)pop_.add_pin_flags(eid, PIN_VEHICLE_HAZARD);
            if (const WorldActor* a = pop_.find_actor(eid)) {
                save_binding(capture_binding_from_actor(h, *a, owner_.find(h), nullptr));
            }
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    // Sync an externally-moved vehicle's pose & velocity from owner_.find(h)->sim into
    // PopulationManager (e.g. quest/estate traffic motion via notify_traffic_pose). Refused while
    // recovery is pending so no checked motion update can succeed and vanish on repair.
    bool sync_pose_from_owner(trmod::veh_rt::VehicleHandle h, int16_t layer = INT16_MIN) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!h.valid() || owner_.reservation_backend() != &backend_) return false;
        const trmod::veh_rt::VehicleInstance* inst = owner_.find(h);
        if (!inst || !inst->active || inst->suspended) return false;
        const EntityId eid = pop_.find_entity_by_external_handle(h.id, h.gen);
        if (eid == INVALID_ID) return false;
        const WorldActor* a = pop_.find_actor(eid);
        if (!a || !a->alive) return false;
        const int16_t eff_layer = (layer != INT16_MIN) ? layer : a->layer;
        const WorldPos wp = world_pos_from_float(inst->sim.x, inst->sim.y, inst->sim.z);
        if (!pop_.set_actor_pose_checked(eid, h.id, h.gen, wp, eff_layer, inst->sim.yaw,
                                         inst->sim.vx, inst->sim.vy, inst->sim.vz)) {
            return false;
        }
        if (tx_active_) tx_action_mutated_ = true;
        if (const WorldActor* a2 = pop_.find_actor(eid)) {
            save_binding(capture_binding_from_actor(h, *a2, inst, nullptr));
        }
        return true;
    }

    // Coordinated role transition (e.g. player boarding/exiting, parking/unparking traffic)
    // checked against VehicleRegistryOwner and blocked while recovery is pending.
    bool set_vehicle_role_coordinated(trmod::veh_rt::VehicleHandle h,
                                      VehicleRoleKind new_role,
                                      const WorldPos* optional_new_pos = nullptr,
                                      int16_t optional_layer = INT16_MIN,
                                      float optional_yaw_rad = 0.0f) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!h.valid() || owner_.reservation_backend() != &backend_) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        const EntityId eid = pop_.find_entity_by_external_handle(h.id, h.gen);
        if (eid == INVALID_ID) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        if (!pop_.set_vehicle_role(eid, new_role, h.id, h.gen,
                                   optional_new_pos, optional_layer, optional_yaw_rad)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        if (tx_active_) tx_action_mutated_ = true;
        if (const WorldActor* a = pop_.find_actor(eid)) {
            save_binding(capture_binding_from_actor(h, *a, owner_.find(h), nullptr));
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    // Coordinated direct part damage (testctl Damage / Burn): blocked during recovery and keeps
    // PIN_VEHICLE_HAZARD synchronized when fire_stage reaches EngineFire or wrecked_shell is set.
    bool apply_direct_part_damage_coordinated(trmod::veh_rt::VehicleHandle h,
                                              const trmod::veh::VehicleDef& def,
                                              const char* part_id, float amount,
                                              trmod::veh::DamageEvents& out_ev) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!owner_.apply_direct_part_damage(h, def, part_id, amount, out_ev)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        if (tx_active_) tx_action_mutated_ = true;
        if (const trmod::veh_rt::VehicleInstance* inst = owner_.find(h)) {
            if (inst->wrecked_shell ||
                inst->health.fire_stage >= trmod::veh::FireStage::EngineFire) {
                const EntityId eid = pop_.find_entity_by_external_handle(h.id, h.gen);
                if (eid != INVALID_ID) {
                    (void)pop_.add_pin_flags(eid, PIN_VEHICLE_HAZARD);
                    if (const WorldActor* a = pop_.find_actor(eid)) {
                        save_binding(capture_binding_from_actor(h, *a, inst, nullptr));
                    }
                }
                if (!tx_active_) pop_.publish_snapshot_now();
            }
        }
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    bool recover_bay_instance_coordinated(int bay, trmod::veh::GarageData& g,
                                          WorldPos pos, float yaw, int room) {
        if (needs_recovery()) {
            set_op_error(WiredOpStatus::RecoveryBlocked);
            return false;
        }
        if (!owner_.recover_bay_instance(bay, g, static_cast<float>(pos.x), static_cast<float>(pos.y),
                                         static_cast<float>(pos.z), yaw, room)) {
            set_op_error(WiredOpStatus::InvalidArgs);
            return false;
        }
        tx_action_mutated_ = true;
        if (const trmod::veh_rt::VehicleInstance* inst = owner_.find_by_bay(bay)) {
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            if (eid != INVALID_ID) {
                (void)pop_.clear_pin_flags(eid, PIN_VEHICLE_HAZARD);
                (void)pop_.set_actor_pose_checked(eid, inst->handle.id, inst->handle.gen, pos, 0, yaw);
                if (const WorldActor* a = pop_.find_actor(eid)) {
                    save_binding(capture_binding_from_actor(inst->handle, *a, inst, nullptr));
                }
            } else {
                const trmod::veh::VehicleDef* def = owner_.def_bank()
                    ? owner_.def_bank()->find(inst->def_id) : nullptr;
                int32_t hx = 410, hy = 380, hz = 910;
                detail::vehicle_def_extents(def, hx, hy, hz);
                if (attach_from_owner(inst->handle, VehicleRoleKind::OwnedOrOneOff, 0, hx, hy, hz) == INVALID_ID) {
                    tx_action_failed_ = true;
                    set_op_error(WiredOpStatus::AttachFailed);
                    if (!tx_active_) pop_.publish_snapshot_now();
                    return false;
                }
            }
        }
        if (!tx_active_) pop_.publish_snapshot_now();
        last_op_status_ = WiredOpStatus::Ok;
        return true;
    }

    // Single-boundary transactional execution over GarageData + VehicleRegistryOwner + PopulationManager.
    // Uses the installed IPopulationTransactionHook as the ONE rollback handler (with direct fallback
    // only on older owners lacking IPopulationTransactionHook), distinguishes unchanged no-ops from
    // clean preflight refusals and failed-after-mutation rollbacks, and never permits commit while
    // any actor, reservation, or garage invariant disagrees.
    template <class ActionFn, class CommitFn>
    bool execute_garage_transaction_coordinated(trmod::veh::GarageData& garage,
                                                ActionFn&& action,
                                                CommitFn&& commit,
                                                bool* out_changed = nullptr,
                                                trmod::veh_rt::TransferError* out_rollback_err = nullptr,
                                                WiredTxOutcome* out_outcome = nullptr) {
        if (out_changed) *out_changed = false;
        if (out_rollback_err) *out_rollback_err = trmod::veh_rt::TransferError::None;
        if (out_outcome) *out_outcome = WiredTxOutcome::ActionFailed;
        if (needs_recovery()) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return false;
        }

        const bool using_hook = s_->tx_hook.installed(owner_);
        uint64_t manual_tok = 0u;
        std::memcpy(&s_->tx_garage_snap, &garage, sizeof(s_->tx_garage_snap));
        tx_has_garage_snap_ = true;
        if (!using_hook) {
            if (!begin_transaction(manual_tok)) {
                tx_has_garage_snap_ = false;
                last_op_status_ = WiredOpStatus::RecoveryBlocked;
                return false;
            }
        }

        bool action_mutated_and_failed = false;
        bool action_clean_refused = false;
        WiredOpStatus action_err = WiredOpStatus::Ok;

        auto wrapped_action = [&]() -> bool {
            tx_action_error_ = WiredOpStatus::Ok;
            tx_action_mutated_ = false;
            tx_action_failed_ = false;
            tx_force_rollback_ = false;
            const bool r = action();
            const bool garage_mut = !detail::garage_data_equal(garage, s_->tx_garage_snap);
            const bool reg_mut = tx_has_reg_snap_ && detail::has_owner_equals_snapshot<Owner>::value &&
                                 !detail::owner_equals_snapshot(owner_, s_->tx_reg_snap);
            const bool any_mut = tx_action_mutated_ || garage_mut || reg_mut ||
                                 (tx_active_ && transaction_mutated(tx_active_token_));
            if (tx_action_failed_ || (!r && any_mut) || owner_.has_recovery_needed()) {
                action_mutated_and_failed = true;
                tx_force_rollback_ = true;
                action_err = (tx_action_error_ != WiredOpStatus::Ok)
                           ? tx_action_error_
                           : (owner_.has_recovery_needed()
                                  ? WiredOpStatus::RollbackFailed
                                  : WiredOpStatus::InvalidArgs);
                return true; // force owner_.execute_garage_transaction into atomic rollback!
            }
            if (r) {
                if (!reconcile_post_action_actors(&garage)) {
                    action_mutated_and_failed = true;
                    tx_force_rollback_ = true;
                    action_err = (tx_action_error_ != WiredOpStatus::Ok)
                               ? tx_action_error_
                               : WiredOpStatus::InvalidArgs;
                    return true;
                }
                return true;
            }
            if (tx_action_error_ != WiredOpStatus::Ok) {
                action_clean_refused = true;
                action_err = tx_action_error_;
                return false;
            }
            return false;
        };

        auto wrapped_commit = [&](trmod::veh::GarageData& g_cur,
                                  const trmod::veh::GarageData& g_prior) -> bool {
            if (action_mutated_and_failed) {
                return false; // never invoke user's commit() after a broken action!
            }
            return commit(g_cur, g_prior);
        };

        bool changed = false;
        trmod::veh_rt::TransferError rb_err = trmod::veh_rt::TransferError::None;
        const bool ok = owner_.execute_garage_transaction(
            garage, wrapped_action, wrapped_commit, &changed, &rb_err);
        tx_force_rollback_ = false;

        if (!using_hook) {
            if (ok) {
                commit_transaction(manual_tok);
            } else if (changed) {
                if (!rollback_transaction(manual_tok) && rb_err == trmod::veh_rt::TransferError::None) {
                    rb_err = trmod::veh_rt::TransferError::RollbackFailed;
                }
            } else {
                commit_transaction(manual_tok);
            }
        }
        tx_has_garage_snap_ = false;

        if (out_rollback_err) *out_rollback_err = rb_err;

        if (action_clean_refused) {
            if (out_changed) *out_changed = false;
            if (out_outcome) *out_outcome = WiredTxOutcome::ActionFailed;
            last_op_status_ = action_err;
            return false;
        }
        if (action_mutated_and_failed) {
            if (out_changed) *out_changed = false;
            if (rb_err != trmod::veh_rt::TransferError::None || needs_recovery() ||
                !verify_wired_invariants(&garage)) {
                if (out_outcome) *out_outcome = WiredTxOutcome::RollbackFailed;
                last_op_status_ = (rb_err != trmod::veh_rt::TransferError::None)
                                ? map_transfer_error(rb_err) : WiredOpStatus::RollbackFailed;
            } else {
                if (out_outcome) *out_outcome = WiredTxOutcome::ActionFailed;
                last_op_status_ = action_err;
            }
            return false;
        }

        if (out_changed) *out_changed = changed;
        if (ok) {
            if (out_outcome) *out_outcome = changed ? WiredTxOutcome::Committed : WiredTxOutcome::UnchangedNoOp;
            last_op_status_ = WiredOpStatus::Ok;
            return true;
        }
        if (!changed) {
            if (out_outcome) *out_outcome = WiredTxOutcome::ActionFailed;
            last_op_status_ = WiredOpStatus::Ok;
            return false;
        }

        if (rb_err != trmod::veh_rt::TransferError::None || needs_recovery() ||
            !verify_wired_invariants(&garage)) {
            if (out_outcome) *out_outcome = WiredTxOutcome::RollbackFailed;
            last_op_status_ = (rb_err != trmod::veh_rt::TransferError::None)
                            ? map_transfer_error(rb_err) : WiredOpStatus::RollbackFailed;
        } else {
            if (out_outcome) *out_outcome = WiredTxOutcome::CommitFailed;
            last_op_status_ = WiredOpStatus::Ok;
        }
        return false;
    }

    // Checked explicit repair for persistent recovery records: preflights target attachments before
    // any mutation, stages backups of registry (when supported), garage, and bindings, replays the
    // complete immutable pre-fault target on every retry, rolls back all three on any failure, and
    // clears recovery ONLY when exact target handles, reservations, bay bindings, garage flags,
    // actors, and publication pass.
    bool try_repair_recovery(trmod::veh::GarageData* garage = nullptr,
                             bool release_unattachable_loans = false) {
        if (!needs_recovery()) {
            last_op_status_ = WiredOpStatus::Ok;
            return true;
        }
        // Only the runtime native-repair phase may clear an active native repair hold once
        // logical recovery has already completed.
        if (!logical_recovery_pending() && external_repair_pending_) {
            last_op_status_ = WiredOpStatus::RecoveryBlocked;
            return false;
        }
        if (owner_.reservation_backend() != &backend_) {
            last_op_status_ = WiredOpStatus::InvalidArgs;
            return false;
        }
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active && s_->recovery_records[i].garage_dirty && !garage) {
                last_op_status_ = WiredOpStatus::InvalidArgs;
                return false;
            }
        }

        const bool any_backup_recovery = owner_.has_recovery_needed();
        bool any_missing_loan = false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const WiredRecoveryRecord& rec = s_->recovery_records[i];
            if (!rec.active || !rec.loan_handle.valid()) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(rec.loan_handle);
            if (!inst || !inst->active || inst->suspended ||
                (rec.native_item >= 0 && (inst->native_item != rec.native_item ||
                                          backend_.owner_of(rec.native_item) != rec.loan_handle))) {
                any_missing_loan = true;
                break;
            }
        }
        if (any_backup_recovery || any_missing_loan) {
            recovery_needs_reg_restore_ = true;
        }
        const bool need_reg_restore = recovery_needs_reg_restore_;

        // Pre-flight target attachments BEFORE mutating owner_, garage, or population!
        if (need_reg_restore) {
            if (!recovery_has_reg_snap_ || !detail::has_owner_snapshot<Owner>::value) {
                last_op_status_ = WiredOpStatus::RollbackFailed;
                return false;
            }
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                const SavedExternalActorBinding& sb = s_->recovery_bindings[i];
                if (!sb.valid) continue;
                const trmod::veh_rt::VehicleInstance* target_inst = nullptr;
                for (int s = 0; s < trmod::veh_rt::kMaxInstances; ++s) {
                    if (s_->recovery_reg_snap.slots[s].active &&
                        s_->recovery_reg_snap.slots[s].handle == sb.handle) {
                        target_inst = &s_->recovery_reg_snap.slots[s];
                        break;
                    }
                }
                if (!target_inst || target_inst->suspended) continue;
                if (sb.route_id != POP_INVALID_ROUTE && pop_.get_route(sb.route_id) == nullptr) {
                    last_op_status_ = WiredOpStatus::PreFlightConflict;
                    return false;
                }
                const EntityId teid = external_vehicle_entity_id(sb.handle);
                if (teid == INVALID_ID) {
                    last_op_status_ = WiredOpStatus::InvalidArgs;
                    return false;
                }
                if (const WorldActor* conflict = pop_.find_actor(teid)) {
                    if (conflict->kind != ActorKind::Vehicle ||
                        conflict->external_id != sb.handle.id ||
                        conflict->external_gen != sb.handle.gen) {
                        last_op_status_ = WiredOpStatus::PreFlightConflict;
                        return false;
                    }
                }
            }
        } else {
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                const WiredRecoveryRecord& rec = s_->recovery_records[i];
                if (!rec.active || !rec.loan_handle.valid()) continue;
                const EntityId teid = external_vehicle_entity_id(rec.loan_handle);
                if (teid == INVALID_ID) {
                    last_op_status_ = WiredOpStatus::InvalidArgs;
                    return false;
                }
                if (const WorldActor* conflict = pop_.find_actor(teid)) {
                    if (conflict->kind != ActorKind::Vehicle ||
                        conflict->external_id != rec.loan_handle.id ||
                        conflict->external_gen != rec.loan_handle.gen) {
                        if (!release_unattachable_loans) {
                            last_op_status_ = WiredOpStatus::PreFlightConflict;
                            return false;
                        }
                    }
                }
            }
        }

        // Stage current live state so ANY mid-repair failure rolls back ALL three layers cleanly.
        const bool had_garage = (garage != nullptr);
        if (had_garage) std::memcpy(&s_->repair_garage_backup, garage, sizeof(s_->repair_garage_backup));
        const bool had_reg_backup = detail::owner_take_snapshot(owner_, s_->repair_reg_backup);
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->repair_bindings_backup[i] = s_->bindings[i];
        }

        bool all_ok = true;
        {
            AttachScope rec_scope(internal_recovery_depth_);
            if (need_reg_restore) {
                if (!restore_owner_snapshot_internal(s_->recovery_reg_snap)) {
                    all_ok = false;
                } else {
                    if (had_garage && recovery_has_garage_snap_) {
                        std::memcpy(garage, &s_->recovery_garage_snap, sizeof(*garage));
                    }
                    for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                        s_->bindings[i] = s_->recovery_bindings[i];
                    }
                    if (!reconcile_exact_attachment_set(s_->bindings)) {
                        all_ok = false;
                    }
                }
                // Verify exact whole-object target registry, garage, bay bindings, and actor set.
                if (all_ok && !detail::owner_equals_snapshot(owner_, s_->recovery_reg_snap)) {
                    all_ok = false;
                }
                if (all_ok && had_garage && recovery_has_garage_snap_ &&
                    !detail::garage_data_equal(*garage, s_->recovery_garage_snap)) {
                    all_ok = false;
                }
                if (all_ok) {
                    for (int s = 0; s < trmod::veh_rt::kMaxInstances; ++s) {
                        const trmod::veh_rt::VehicleInstance& want = s_->recovery_reg_snap.slots[s];
                        if (!want.active || want.suspended) continue;
                        const trmod::veh_rt::VehicleInstance* cur = owner_.find(want.handle);
                        if (!cur || !cur->active || cur->suspended ||
                            cur->native_item != want.native_item ||
                            cur->bay_index != want.bay_index ||
                            cur->bay_gen != want.bay_gen ||
                            cur->role != want.role ||
                            backend_.owner_of(want.native_item) != want.handle) {
                            all_ok = false;
                            break;
                        }
                        if (want.bay_index >= 0) {
                            const trmod::veh_rt::VehicleInstance* by_bay = owner_.find_by_bay(want.bay_index);
                            if (!by_bay || by_bay->handle != want.handle) {
                                all_ok = false;
                                break;
                            }
                            if (had_garage && recovery_has_garage_snap_ &&
                                want.bay_index < trmod::veh::kGarageBays &&
                                (garage->bays[want.bay_index].occupied !=
                                     s_->recovery_garage_snap.bays[want.bay_index].occupied ||
                                 !detail::pop_veh_ieq(garage->bays[want.bay_index].def_id,
                                                      s_->recovery_garage_snap.bays[want.bay_index].def_id))) {
                                all_ok = false;
                                break;
                            }
                        }
                    }
                }
                if (all_ok && !verify_exact_attachment_set(s_->recovery_bindings)) {
                    all_ok = false;
                }
            } else {
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                    WiredRecoveryRecord& rec = s_->recovery_records[i];
                    if (!rec.active) continue;
                    if (rec.loan_handle.valid()) {
                        const trmod::veh_rt::VehicleInstance* inst = owner_.find(rec.loan_handle);
                        if (inst && inst->active && !inst->suspended) {
                            EntityId eid = pop_.find_entity_by_external_handle(rec.loan_handle.id, rec.loan_handle.gen);
                            if (eid == INVALID_ID) {
                                const SavedExternalActorBinding* lsb = find_saved_binding(rec.loan_handle);
                                eid = lsb ? reattach_from_saved(*lsb)
                                          : attach_from_owner(rec.loan_handle, rec.loan_role, rec.loan_layer);
                            }
                            if (eid == INVALID_ID && release_unattachable_loans) {
                                if (owner_.release_carrier(rec.loan_handle, garage) &&
                                    owner_.find(rec.loan_handle) == nullptr) {
                                    erase_saved_binding(rec.loan_handle);
                                    if (rec.patrol_handle.valid()) {
                                        const SavedExternalActorBinding* psb = find_saved_binding(rec.patrol_handle);
                                        const EntityId pe = psb
                                            ? reattach_from_saved(*psb)
                                            : attach_from_owner(rec.patrol_handle, VehicleRoleKind::Traffic);
                                        if (pe == INVALID_ID) all_ok = false;
                                    }
                                } else {
                                    all_ok = false;
                                }
                            } else if (eid == INVALID_ID) {
                                all_ok = false;
                            }
                        } else {
                            all_ok = false;
                        }
                    }
                    if (all_ok && had_garage && !recovery_has_garage_snap_ &&
                        rec.has_saved_garage_flags && rec.def_id[0] != '\0') {
                        trmod::veh::set_one_off_world_live(*garage, rec.def_id, rec.saved_world_live);
                    }
                }
            }
        }

        if (all_ok) {
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->saved_recs[i] = s_->recovery_records[i];
                s_->recovery_records[i] = WiredRecoveryRecord{};
            }
            recovery_active_ = false;
            if (!verify_wired_invariants(garage)) {
                recovery_active_ = true;
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) s_->recovery_records[i] = s_->saved_recs[i];
                all_ok = false;
            } else {
                recovery_has_reg_snap_ = false;
                recovery_has_garage_snap_ = false;
                recovery_needs_reg_restore_ = false;
                last_op_status_ = WiredOpStatus::Ok;
            }
        }
        if (!all_ok) {
            AttachScope rec_scope(internal_recovery_depth_);
            if (had_reg_backup) {
                (void)restore_owner_snapshot_internal(s_->repair_reg_backup);
            }
            if (had_garage) std::memcpy(garage, &s_->repair_garage_backup, sizeof(*garage));
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->bindings[i] = s_->repair_bindings_backup[i];
            }
            (void)reconcile_exact_attachment_set(s_->bindings);
            last_op_status_ = WiredOpStatus::RollbackFailed;
        }
        pop_.publish_snapshot_now();
        return all_ok;
    }

    bool verify_wired_invariants(const trmod::veh::GarageData* garage = nullptr) const {
        if (owner_.reservation_backend() != &backend_) return false;
        if (needs_recovery()) return false;
        if (enforce_external_only_ &&
            (!pop_.is_external_vehicle_binding_locked() || !pop_.config().external_vehicles_only)) {
            return false;
        }
        if (!owner_.verify_invariants(garage)) return false;

        if (garage && owner_.def_bank()) {
            for (const auto& def : owner_.def_bank()->defs) {
                if (def.rarity != trmod::veh::Rarity::OneOff) continue;
                bool has_unowned_live = false;
                bool has_bay_live = false;
                for (int s = 0; s < owner_.slot_count(); ++s) {
                    const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
                    if (!inst || !inst->active || inst->suspended) continue;
                    if (!detail::pop_veh_ieq(inst->def_id, def.id)) continue;
                    if (inst->bay_index >= 0) {
                        has_bay_live = true;
                    } else if (!inst->wrecked_shell) {
                        has_unowned_live = true;
                    }
                }
                const bool g_world_live = trmod::veh::one_off_is_world_live(*garage, def.id);
                const uint8_t g_state = trmod::veh::one_off_state(*garage, def.id);
                if (has_unowned_live && (!g_world_live || g_state != 0u)) return false;
                if (!has_unowned_live && g_world_live) return false;
                if (has_bay_live && (g_state != 1u || g_world_live)) return false;
            }
        }

        for (int s = 0; s < owner_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) return false;
            if (backend_.owner_of(inst->native_item) != inst->handle) return false;
            const trmod::veh::VehicleDef* def = owner_.def_bank() ? owner_.def_bank()->find(inst->def_id) : nullptr;
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            const bool requires_live_actor =
                (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                inst->role == trmod::veh_rt::CarrierRole::OwnedBay ||
                owner_.is_leased_carrier(inst->native_item);
            if (requires_live_actor && eid == INVALID_ID) return false;
            if (eid != INVALID_ID) {
                const WorldActor* a = pop_.find_actor(eid);
                if (!a || !a->alive || a->kind != ActorKind::Vehicle || !a->fixed_native ||
                    a->fixed_item_index != inst->native_item ||
                    a->object_id != inst->object_id ||
                    !ScopedVehicleRegistryBinding::is_role_compatible(inst->role, a->vehicle_role, def)) {
                    return false;
                }
                const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                                      inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                                      inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
                if (must_pin && (a->pin_flags & (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)) == 0u) {
                    return false;
                }
            }
        }

        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding& sb = s_->bindings[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (eid == INVALID_ID || pop_.find_actor(eid) == nullptr) return false;
        }

        uint32_t ext_traffic_reserved = 0u;
        for (int i = 1; i < POP_MAX_RESIDENT_ITEMS; ++i) {
            const trmod::veh_rt::VehicleHandle oh = backend_.owner_of(i);
            if (!oh.valid()) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(oh);
            if (!inst || !inst->active || inst->suspended || inst->native_item != i) return false;
            if (i >= POP_TRAFFIC_FIRST_ITEM && i <= POP_TRAFFIC_LAST_ITEM) ++ext_traffic_reserved;
        }
        if (pop_.config().external_vehicles_only &&
            pop_.slots_used(SlotPoolKind::Vehicle) != ext_traffic_reserved) {
            return false;
        }

        struct RevCtx {
            const Owner* owner;
            const PopulationItemReservationBackend* backend;
            bool ok;
        };
        RevCtx rctx{&owner_, &backend_, true};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            RevCtx* c = static_cast<RevCtx*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || !a.fixed_native || a.external_id == 0u) {
                c->ok = false;
                return false;
            }
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            const trmod::veh_rt::VehicleInstance* inst = c->owner->find(h);
            if (!inst || !inst->active || inst->suspended ||
                inst->native_item != a.fixed_item_index ||
                inst->object_id != a.object_id ||
                c->backend->owner_of(inst->native_item) != h) {
                c->ok = false;
                return false;
            }
            const trmod::veh::VehicleDef* def = c->owner->def_bank()
                ? c->owner->def_bank()->find(inst->def_id) : nullptr;
            if (!ScopedVehicleRegistryBinding::is_role_compatible(inst->role, a.vehicle_role, def)) {
                c->ok = false;
                return false;
            }
            const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                                  inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                                  inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
            if (must_pin && (a.pin_flags & (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)) == 0u) {
                c->ok = false;
                return false;
            }
            return true;
        }, &rctx);
        return rctx.ok;
    }

private:
    struct AttachScope {
        int& depth;
        explicit AttachScope(int& d) : depth(d) { ++depth; }
        ~AttachScope() { --depth; }
        AttachScope(const AttachScope&) = delete;
        AttachScope& operator=(const AttachScope&) = delete;
    };

    struct TxInstanceSnapshot {
        bool                         valid         = false;
        trmod::veh_rt::VehicleHandle handle{};
        trmod::veh_rt::VehicleHandle patrol_handle{};
        int                          native_item   = -1;
        trmod::veh_rt::CarrierRole   role          = trmod::veh_rt::CarrierRole::TrafficPatrol;
        int                          bay_index     = -1;
        bool                         wrecked_shell = false;
        VehicleRoleKind              pop_role      = VehicleRoleKind::OwnedOrOneOff;
        int16_t                      pop_layer     = 0;
        char                         def_id[64]{};
    };

    bool restore_owner_snapshot_internal(const trmod::veh_rt::RegistrySnapshot& snap) {
        const uint64_t nonce = (++restore_nonce_seq_ == 0u) ? ++restore_nonce_seq_ : restore_nonce_seq_;
        struct NonceScope {
            uint64_t& slot;
            NonceScope(uint64_t& s, uint64_t v) : slot(s) { slot = v; }
            ~NonceScope() { slot = 0u; }
            NonceScope(const NonceScope&) = delete;
            NonceScope& operator=(const NonceScope&) = delete;
        };
        NonceScope guard(restore_auth_nonce_, nonce);
        return detail::owner_restore_snapshot_auth(owner_, nonce, snap);
    }

    void set_op_error(WiredOpStatus st) {
        last_op_status_ = st;
        if (tx_active_ && tx_action_error_ == WiredOpStatus::Ok && st != WiredOpStatus::Ok) {
            tx_action_error_ = st;
        }
    }

    static WiredOpStatus map_transfer_error(trmod::veh_rt::TransferError te) {
        switch (te) {
            case trmod::veh_rt::TransferError::None:           return WiredOpStatus::Ok;
            case trmod::veh_rt::TransferError::InvalidArgs:    return WiredOpStatus::InvalidArgs;
            case trmod::veh_rt::TransferError::OwnerMismatch:  return WiredOpStatus::InvalidArgs;
            case trmod::veh_rt::TransferError::ReleaseRefused: return WiredOpStatus::ReleaseRefused;
            case trmod::veh_rt::TransferError::ReserveRefused: return WiredOpStatus::ReserveRefused;
            case trmod::veh_rt::TransferError::RollbackFailed: return WiredOpStatus::RollbackFailed;
            default:                                           return WiredOpStatus::InvalidArgs;
        }
    }

    static bool validate_attach_cb(uint32_t external_id, uint32_t external_gen,
                                   int16_t native_item, int16_t object_id,
                                   VehicleRoleKind role, void* raw_ctx) {
        const PopulationVehicleCoordinatorT* self =
            static_cast<const PopulationVehicleCoordinatorT*>(raw_ctx);
        if (!self || self->owner_.reservation_backend() != &self->backend_) return false;
        if (self->coordinator_attach_depth_ <= 0) return false;
        const trmod::veh_rt::VehicleHandle h{external_id, external_gen};
        if (!h.valid()) return false;
        const trmod::veh_rt::VehicleInstance* inst = self->owner_.find(h);
        if (!inst || !inst->active || inst->suspended) return false;
        if (inst->native_item != native_item ||
            inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) {
            return false;
        }
        if (const trmod::veh_rt::CarrierBackup* bk = self->owner_.backup_for_item(inst->native_item)) {
            if (bk->recovery_needed) return false;
        }
        if (self->backend_.owner_of(inst->native_item) != h) return false;
        if (inst->object_id != object_id ||
            inst->object_id <= 0 || inst->object_id > POP_MAX_OBJECT_ID) {
            return false;
        }
        const trmod::veh::VehicleDef* def = self->owner_.def_bank()
            ? self->owner_.def_bank()->find(inst->def_id) : nullptr;
        return ScopedVehicleRegistryBinding::is_role_compatible(inst->role, role, def);
    }

    static bool validate_role_cb(uint32_t external_id, uint32_t external_gen,
                                 int16_t native_item, VehicleRoleKind new_role,
                                 uint32_t& out_mandatory_pins, void* raw_ctx) {
        out_mandatory_pins = PIN_NONE;
        const PopulationVehicleCoordinatorT* self =
            static_cast<const PopulationVehicleCoordinatorT*>(raw_ctx);
        if (!self || self->owner_.reservation_backend() != &self->backend_) return false;
        const trmod::veh_rt::VehicleHandle h{external_id, external_gen};
        if (!h.valid()) return false;
        const trmod::veh_rt::VehicleInstance* inst = self->owner_.find(h);
        if (!inst || !inst->active || inst->suspended) return false;
        if (inst->native_item != native_item) return false;
        const trmod::veh::VehicleDef* def = self->owner_.def_bank()
            ? self->owner_.def_bank()->find(inst->def_id) : nullptr;
        if (!ScopedVehicleRegistryBinding::is_role_compatible(inst->role, new_role, def)) return false;
        const bool must_pin = (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                              inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                              inst->role == trmod::veh_rt::CarrierRole::OwnedBay;
        if (must_pin) {
            out_mandatory_pins = (new_role == VehicleRoleKind::PlayerDriven)
                               ? (PIN_OWNED_VEHICLE | PIN_PLAYER_VEHICLE)
                               : PIN_OWNED_VEHICLE;
        } else if (new_role == VehicleRoleKind::PlayerDriven) {
            out_mandatory_pins = PIN_PLAYER_VEHICLE;
        }
        return true;
    }

    static SavedExternalActorBinding capture_binding_from_actor(
        trmod::veh_rt::VehicleHandle h,
        const WorldActor& a,
        const trmod::veh_rt::VehicleInstance* inst = nullptr,
        const SavedExternalActorBinding* prev = nullptr) {
        SavedExternalActorBinding sb;
        std::memset(&sb, 0, sizeof(sb));
        sb.valid                  = true;
        sb.handle                 = h;
        sb.role                   = a.vehicle_role;
        sb.layer                  = a.layer;
        sb.fixed_item_index       = a.fixed_item_index;
        sb.object_id              = a.object_id;
        sb.half_x                 = a.half_x;
        sb.half_y                 = a.half_y;
        sb.half_z                 = a.half_z;
        std::memcpy(sb.livery_rgb, a.livery_rgb, 3);
        std::memcpy(sb.accent_rgb, a.accent_rgb, 3);
        sb.route_id               = a.route_id;
        sb.route_phase            = a.route_phase;
        sb.pos                    = a.pos;
        sb.yaw_rad                = a.yaw_rad;
        sb.vx                     = a.vx;
        sb.vy                     = a.vy;
        sb.vz                     = a.vz;
        sb.cur_speed_u            = a.cur_speed_u;
        sb.lateral_offset_u       = a.lateral_offset_u;
        sb.speed_init             = a.speed_init;
        sb.extra_pin_flags        = a.pin_flags;
        sb.manual_route_suspended = a.manual_route_suspended;
        sb.wait_ticks             = a.wait_ticks;
        sb.yield_reverse_ticks    = a.yield_reverse_ticks;
        sb.deadlock_go_ticks      = a.deadlock_go_ticks;
        sb.wait_blocked_static    = a.wait_blocked_static;
        sb.wait_blocked_same_dir  = a.wait_blocked_same_dir;
        sb.yield_for_entity       = a.yield_for_entity;
        sb.progress_anchor_phase  = a.progress_anchor_phase;
        sb.no_progress_ticks      = a.no_progress_ticks;
        sb.was_active             = (a.active_pos != POP_INVALID_INDEX);
        sb.was_tier               = a.tier;
        if (prev && prev->watermark.has_synced_pose) {
            sb.watermark = prev->watermark;
        } else if (inst) {
            sb.watermark.has_synced_pose = true;
            sb.watermark.last_pop_pos    = a.pos;
            sb.watermark.last_pop_yaw    = a.yaw_rad;
            sb.watermark.last_pop_vx     = a.vx;
            sb.watermark.last_pop_vy     = a.vy;
            sb.watermark.last_pop_vz     = a.vz;
            sb.watermark.last_sim_x      = inst->sim.x;
            sb.watermark.last_sim_y      = inst->sim.y;
            sb.watermark.last_sim_z      = inst->sim.z;
            sb.watermark.last_sim_yaw    = inst->sim.yaw;
            sb.watermark.last_sim_vx     = inst->sim.vx;
            sb.watermark.last_sim_vy     = inst->sim.vy;
            sb.watermark.last_sim_vz     = inst->sim.vz;
        }
        return sb;
    }

    void sync_tracked_next_from_owner() {
        for (int s = 0; s < owner_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || !inst->handle.valid()) continue;
            const uint32_t nid = (inst->handle.id + 1u == 0u) ? 1u : (inst->handle.id + 1u);
            const uint32_t ngen = (inst->handle.gen + 1u == 0u) ? 1u : (inst->handle.gen + 1u);
            if (!tracked_next_known_ || nid > tracked_next_id_) tracked_next_id_ = nid;
            if (!tracked_next_known_ || ngen > tracked_next_gen_) tracked_next_gen_ = ngen;
            tracked_next_known_ = true;
        }
    }

    void note_issued_handle(trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return;
        const uint32_t nid = (h.id + 1u == 0u) ? 1u : (h.id + 1u);
        const uint32_t ngen = (h.gen + 1u == 0u) ? 1u : (h.gen + 1u);
        if (!tracked_next_known_ || nid > tracked_next_id_) tracked_next_id_ = nid;
        if (!tracked_next_known_ || ngen > tracked_next_gen_) tracked_next_gen_ = ngen;
        tracked_next_known_ = true;
    }

    trmod::veh_rt::VehicleHandle predict_next_handle() const {
        if (s_ && detail::owner_take_snapshot(owner_, s_->predict_snap)) {
            return trmod::veh_rt::VehicleHandle{s_->predict_snap.next_id, s_->predict_snap.next_gen};
        }
        if (tracked_next_known_) {
            return trmod::veh_rt::VehicleHandle{tracked_next_id_, tracked_next_gen_};
        }
        return trmod::veh_rt::VehicleHandle{};
    }

    void import_untracked_live_actors() {
        struct ImpCtx { PopulationVehicleCoordinatorT* self; };
        ImpCtx ictx{this};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            ImpCtx* c = static_cast<ImpCtx*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) return true;
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            if (const trmod::veh_rt::VehicleInstance* inst = c->self->owner_.find(h)) {
                const SavedExternalActorBinding* prev = c->self->find_saved_binding(h);
                c->self->save_binding(capture_binding_from_actor(h, a, inst, prev));
            }
            return true;
        }, &ictx);
    }

    void capture_tx_instances() {
        tx_instance_count_ = 0;
        for (int s = 0; s < owner_.slot_count() && tx_instance_count_ < trmod::veh_rt::kMaxInstances; ++s) {
            const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || inst->suspended) continue;
            TxInstanceSnapshot& dst = s_->tx_instances[tx_instance_count_++];
            dst = TxInstanceSnapshot{};
            dst.valid = true;
            dst.handle = inst->handle;
            dst.native_item = inst->native_item;
            dst.role = inst->role;
            dst.bay_index = inst->bay_index;
            dst.wrecked_shell = inst->wrecked_shell;
            std::memcpy(dst.def_id, inst->def_id, sizeof(dst.def_id));
            dst.def_id[sizeof(dst.def_id) - 1] = '\0';
            if (inst->native_item >= 0) {
                if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(inst->native_item)) {
                    if (bk->leased && bk->lease_handle == inst->handle) {
                        dst.patrol_handle = bk->patrol_handle;
                    }
                }
            }
            if (const SavedExternalActorBinding* sb = find_saved_binding(inst->handle)) {
                dst.pop_role = sb->role;
                dst.pop_layer = sb->layer;
            }
        }
    }

    bool verify_owner_matches_tx_instances() const {
        for (int i = 0; i < tx_instance_count_; ++i) {
            const TxInstanceSnapshot& ti = s_->tx_instances[i];
            if (!ti.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(ti.handle);
            if (!inst || !inst->active || inst->suspended ||
                inst->native_item != ti.native_item ||
                inst->bay_index != ti.bay_index ||
                backend_.owner_of(ti.native_item) != ti.handle) {
                return false;
            }
        }
        return true;
    }

    void capture_tx_rollback_recovery(WiredOpStatus reason) {
        recovery_active_ = true;
        recovery_needs_reg_restore_ = true;
        if (!recovery_has_reg_snap_) {
            for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                s_->recovery_bindings[i] = s_->tx_bindings[i];
            }
            if (tx_has_reg_snap_) {
                s_->recovery_reg_snap = s_->tx_reg_snap;
                recovery_has_reg_snap_ = true;
            }
        }
        if (!recovery_has_garage_snap_ && tx_has_garage_snap_) {
            std::memcpy(&s_->recovery_garage_snap, &s_->tx_garage_snap, sizeof(s_->recovery_garage_snap));
            recovery_has_garage_snap_ = true;
        }
        for (int i = 0; i < tx_instance_count_; ++i) {
            const TxInstanceSnapshot& ti = s_->tx_instances[i];
            if (!ti.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(ti.handle);
            const EntityId eid = pop_.find_entity_by_external_handle(ti.handle.id, ti.handle.gen);
            const bool missing_in_owner = (!inst || !inst->active || inst->suspended ||
                                           inst->native_item != ti.native_item ||
                                           inst->bay_index != ti.bay_index ||
                                           backend_.owner_of(ti.native_item) != ti.handle);
            const bool missing_actor = (eid == INVALID_ID);
            if (missing_in_owner || missing_actor) {
                WiredRecoveryRecord rec{};
                rec.active = true;
                rec.native_item = ti.native_item;
                rec.loan_handle = ti.handle;
                rec.patrol_handle = ti.patrol_handle;
                rec.loan_role = ti.pop_role;
                rec.loan_layer = ti.pop_layer;
                rec.carrier_role = ti.role;
                rec.bay_index = ti.bay_index;
                rec.reason = reason;
                rec.garage_dirty = true;
                rec.actor_missing = missing_actor;
                std::memcpy(rec.def_id, ti.def_id, sizeof(rec.def_id));
                rec.def_id[sizeof(rec.def_id) - 1] = '\0';
                if (recovery_has_garage_snap_ && rec.def_id[0] != '\0') {
                    rec.has_saved_garage_flags = true;
                    rec.saved_world_live = trmod::veh::one_off_is_world_live(s_->recovery_garage_snap, rec.def_id);
                    rec.saved_one_off_state = trmod::veh::one_off_state(s_->recovery_garage_snap, rec.def_id);
                    rec.saved_bay_occupied = (ti.bay_index >= 0 && ti.bay_index < trmod::veh::kGarageBays)
                        ? s_->recovery_garage_snap.bays[ti.bay_index].occupied : false;
                }
                add_recovery_record(rec);
            }
        }
        merge_backup_recovery_evidence(reason, true);
    }

    void clear_recovery() {
        recovery_active_ = false;
        external_repair_pending_ = false;
        recovery_has_reg_snap_ = false;
        recovery_has_garage_snap_ = false;
        recovery_needs_reg_restore_ = false;
        staged_has_reg_snap_ = false;
        staged_has_garage_snap_ = false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->recovery_records[i] = WiredRecoveryRecord{};
        }
    }

    void add_recovery_record(const WiredRecoveryRecord& rec) {
        recovery_active_ = true;
        int free_idx = -1;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->recovery_records[i].active) {
                if ((rec.native_item >= 0 && s_->recovery_records[i].native_item == rec.native_item) ||
                    (rec.loan_handle.valid() && s_->recovery_records[i].loan_handle == rec.loan_handle)) {
                    detail::merge_recovery_record(s_->recovery_records[i], rec);
                    return;
                }
            } else if (free_idx < 0) {
                free_idx = i;
            }
        }
        if (free_idx >= 0) {
            s_->recovery_records[free_idx] = rec;
            s_->recovery_records[free_idx].active = true;
        }
    }

    void merge_backup_recovery_evidence(WiredOpStatus reason, bool garage_dirty) {
        for (int i = trmod::veh_rt::kFirstTrafficItem; i <= trmod::veh_rt::kLastTrafficItem; ++i) {
            if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(i)) {
                if (bk->recovery_needed) {
                    recovery_needs_reg_restore_ = true;
                    WiredRecoveryRecord rec{};
                    rec.active = true;
                    rec.native_item = i;
                    rec.loan_handle = bk->lease_handle;
                    rec.patrol_handle = bk->patrol_handle;
                    rec.reason = reason;
                    rec.garage_dirty = garage_dirty;
                    rec.actor_missing = true;
                    add_recovery_record(rec);
                }
            }
        }
    }

    void capture_recovery_state(WiredOpStatus reason, bool garage_dirty,
                                int native_item = -1,
                                trmod::veh_rt::VehicleHandle loan_h = {},
                                trmod::veh_rt::VehicleHandle patrol_h = {},
                                VehicleRoleKind loan_role = VehicleRoleKind::OwnedOrOneOff,
                                int16_t loan_layer = 0,
                                const char* def_id = nullptr,
                                trmod::veh_rt::CarrierRole carrier_role = trmod::veh_rt::CarrierRole::RareSpawn,
                                int bay_index = -1) {
        recovery_active_ = true;
        if (tx_active_) {
            // Inside an active transaction, the immutable repair target MUST be the
            // transaction-entry state (registry, garage, bindings together) rather than
            // any intermediate operation snapshot staged after earlier transaction mutations.
            recovery_needs_reg_restore_ = true;
            if (!recovery_has_reg_snap_) {
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                    s_->recovery_bindings[i] = s_->tx_bindings[i];
                }
                if (tx_has_reg_snap_) {
                    s_->recovery_reg_snap = s_->tx_reg_snap;
                    recovery_has_reg_snap_ = true;
                }
            }
            if (!recovery_has_garage_snap_ && tx_has_garage_snap_) {
                std::memcpy(&s_->recovery_garage_snap, &s_->tx_garage_snap, sizeof(s_->recovery_garage_snap));
                recovery_has_garage_snap_ = true;
            }
        } else {
            if (!recovery_has_reg_snap_ && staged_has_reg_snap_) {
                s_->recovery_reg_snap = s_->staged_reg_snap;
                for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
                    s_->recovery_bindings[i] = s_->staged_bindings[i];
                }
                recovery_has_reg_snap_ = true;
            }
            if (!recovery_has_garage_snap_ && staged_has_garage_snap_) {
                std::memcpy(&s_->recovery_garage_snap, &s_->staged_garage_snap, sizeof(s_->recovery_garage_snap));
                recovery_has_garage_snap_ = true;
            }
        }
        if (native_item >= 0 || loan_h.valid()) {
            WiredRecoveryRecord rec{};
            rec.active = true;
            rec.native_item = native_item;
            rec.loan_handle = loan_h;
            rec.patrol_handle = patrol_h;
            rec.loan_role = loan_role;
            rec.loan_layer = loan_layer;
            rec.carrier_role = carrier_role;
            rec.bay_index = bay_index;
            if (tx_active_ && loan_h.valid()) {
                for (int i = 0; i < tx_instance_count_; ++i) {
                    const TxInstanceSnapshot& ti = s_->tx_instances[i];
                    if (ti.valid && ti.handle == loan_h) {
                        rec.loan_role = ti.pop_role;
                        rec.loan_layer = ti.pop_layer;
                        rec.carrier_role = ti.role;
                        rec.bay_index = ti.bay_index;
                        break;
                    }
                }
            }
            rec.reason = reason;
            rec.garage_dirty = garage_dirty;
            rec.actor_missing = loan_h.valid() &&
                (pop_.find_entity_by_external_handle(loan_h.id, loan_h.gen) == INVALID_ID);
            if (def_id && def_id[0]) {
                const size_t n = (std::min)(std::strlen(def_id), sizeof(rec.def_id) - 1);
                std::memcpy(rec.def_id, def_id, n);
                rec.def_id[n] = '\0';
            }
            if (loan_h.valid()) {
                const trmod::veh_rt::VehicleInstance* linst = owner_.find(loan_h);
                if (!linst || !linst->active || linst->suspended ||
                    (native_item >= 0 && (linst->native_item != native_item ||
                                          backend_.owner_of(native_item) != loan_h))) {
                    recovery_needs_reg_restore_ = true;
                }
            }
            if (recovery_has_garage_snap_ && rec.def_id[0] != '\0') {
                rec.has_saved_garage_flags = true;
                rec.saved_world_live = trmod::veh::one_off_is_world_live(s_->recovery_garage_snap, rec.def_id);
                rec.saved_one_off_state = trmod::veh::one_off_state(s_->recovery_garage_snap, rec.def_id);
                rec.saved_bay_occupied = (rec.bay_index >= 0 && rec.bay_index < trmod::veh::kGarageBays)
                    ? s_->recovery_garage_snap.bays[rec.bay_index].occupied : false;
            }
            add_recovery_record(rec);
        }
        merge_backup_recovery_evidence(reason, garage_dirty);
    }

    SavedExternalActorBinding* find_saved_binding_mut(trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return nullptr;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) return &s_->bindings[i];
        }
        return nullptr;
    }

    static const SavedExternalActorBinding* find_binding_in(
        const SavedExternalActorBinding* arr, trmod::veh_rt::VehicleHandle h) {
        if (!arr || !h.valid()) return nullptr;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (arr[i].valid && arr[i].handle == h) return &arr[i];
        }
        return nullptr;
    }

    static VehicleRoleKind default_pop_role_for(const trmod::veh_rt::VehicleInstance& inst,
                                                const trmod::veh::VehicleDef* def) {
        const bool is_oneoff = (def && def->rarity == trmod::veh::Rarity::OneOff);
        if (is_oneoff || inst.role == trmod::veh_rt::CarrierRole::RareSpawn ||
            inst.role == trmod::veh_rt::CarrierRole::OwnedBay) {
            return VehicleRoleKind::OwnedOrOneOff;
        }
        switch (inst.role) {
            case trmod::veh_rt::CarrierRole::TrafficPatrol: return VehicleRoleKind::Traffic;
            case trmod::veh_rt::CarrierRole::FixedResident: return VehicleRoleKind::FixedResident;
            default:                                        return VehicleRoleKind::ParkedCommon;
        }
    }

    bool handle_in_tx_instances(trmod::veh_rt::VehicleHandle h) const {
        for (int i = 0; i < tx_instance_count_; ++i) {
            if (s_->tx_instances[i].valid && s_->tx_instances[i].handle == h) return true;
        }
        return false;
    }

    // Reconcile PopulationManager actors against live unsuspended owner_ instances inside the
    // transaction hook (pre_commit_transaction / commit_transaction) so direct owner mutations
    // (such as raw release_bay_binding resuming a patrol or keeping a live-loan fallback) never
    // commit with a missing actor, stale role, or unpublished snapshot.
    bool reconcile_post_action_actors(const trmod::veh::GarageData* garage = nullptr) {
        AttachScope rec_scope(internal_recovery_depth_);
        if (owner_.has_recovery_needed() ||
            owner_.last_transfer_error() == trmod::veh_rt::TransferError::RollbackFailed) {
            return false;
        }

        // 1. Detach any live vehicle actor whose handle is no longer active & unsuspended in owner_.
        struct StaleItem { EntityId eid; trmod::veh_rt::VehicleHandle h; };
        struct StaleCollect {
            const Owner* owner;
            const PopulationItemReservationBackend* backend;
            StaleItem items[trmod::veh_rt::kMaxInstances]{};
            int count = 0;
        };
        StaleCollect sc{&owner_, &backend_, {}, 0};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            StaleCollect* c = static_cast<StaleCollect*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) return true;
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            const trmod::veh_rt::VehicleInstance* inst = c->owner->find(h);
            if (!inst || !inst->active || inst->suspended ||
                inst->native_item != a.fixed_item_index ||
                c->backend->owner_of(inst->native_item) != h) {
                if (c->count < trmod::veh_rt::kMaxInstances) {
                    c->items[c->count++] = {a.entity_id, h};
                }
            }
            return true;
        }, &sc);
        for (int i = 0; i < sc.count; ++i) {
            if (!unregister_external_vehicle(pop_, sc.items[i].eid, sc.items[i].h)) {
                return false;
            }
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(sc.items[i].h);
            if (!inst || !inst->active) {
                erase_saved_binding(sc.items[i].h);
            }
        }

        // Erase saved bindings for deactivated handles (preserving suspended patrol metadata).
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (!s_->bindings[i].valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(s_->bindings[i].handle);
            if (!inst || !inst->active) {
                s_->bindings[i] = SavedExternalActorBinding{};
            }
        }

        // 2. Ensure every active unsuspended instance that had a binding, is critical, or was
        //    newly created has a valid, role-compatible live actor in PopulationManager.
        for (int s = 0; s < owner_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || inst->native_item >= POP_MAX_RESIDENT_ITEMS) return false;
            if (backend_.owner_of(inst->native_item) != inst->handle) return false;
            if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(inst->native_item)) {
                if (bk->recovery_needed) return false;
            }
            const trmod::veh::VehicleDef* def = owner_.def_bank()
                ? owner_.def_bank()->find(inst->def_id) : nullptr;
            const bool is_critical =
                (def && def->rarity == trmod::veh::Rarity::OneOff) ||
                inst->role == trmod::veh_rt::CarrierRole::RareSpawn ||
                inst->role == trmod::veh_rt::CarrierRole::OwnedBay ||
                owner_.is_leased_carrier(inst->native_item);

            EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            const SavedExternalActorBinding* sb = find_saved_binding(inst->handle);
            if (!sb) sb = find_binding_in(s_->tx_bindings, inst->handle);

            if (eid == INVALID_ID) {
                if (sb != nullptr) {
                    SavedExternalActorBinding adj = *sb;
                    if (!ScopedVehicleRegistryBinding::is_role_compatible(inst->role, adj.role, def)) {
                        adj.role = default_pop_role_for(*inst, def);
                    }
                    eid = reattach_from_saved(adj);
                    if (eid == INVALID_ID) return false;
                } else if (is_critical || !handle_in_tx_instances(inst->handle)) {
                    int32_t hx = 410, hy = 380, hz = 910;
                    detail::vehicle_def_extents(def, hx, hy, hz);
                    eid = attach_from_owner(inst->handle, default_pop_role_for(*inst, def),
                                            0, hx, hy, hz);
                    if (eid == INVALID_ID) return false;
                }
            } else if (const WorldActor* a = pop_.find_actor(eid)) {
                if (!ScopedVehicleRegistryBinding::is_role_compatible(inst->role, a->vehicle_role, def)) {
                    const VehicleRoleKind want = default_pop_role_for(*inst, def);
                    if (!pop_.set_vehicle_role(eid, want, inst->handle.id, inst->handle.gen)) {
                        return false;
                    }
                }
                if (const WorldActor* a2 = pop_.find_actor(eid)) {
                    const SavedExternalActorBinding* prev_sb = find_saved_binding(inst->handle);
                    save_binding(capture_binding_from_actor(inst->handle, *a2, inst, prev_sb));
                }
            }
        }
        return verify_wired_invariants(garage);
    }

    void sync_patrol_poses_to_owner() {
        for (int s = 0; s < owner_.slot_count(); ++s) {
            trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || inst->suspended ||
                inst->role != trmod::veh_rt::CarrierRole::TrafficPatrol ||
                detail::is_instance_runtime_controlled(*inst)) {
                continue;
            }
            const EntityId eid = pop_.find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            if (eid == INVALID_ID) continue;
            const WorldActor* a = pop_.find_actor(eid);
            if (!a || !a->alive) continue;

            SavedExternalActorBinding* sb = find_saved_binding_mut(inst->handle);
            bool pull_from_sim = false;
            if (sb && sb->watermark.has_synced_pose) {
                const bool sim_changed = (inst->sim.x != sb->watermark.last_sim_x ||
                                          inst->sim.y != sb->watermark.last_sim_y ||
                                          inst->sim.z != sb->watermark.last_sim_z ||
                                          inst->sim.yaw != sb->watermark.last_sim_yaw ||
                                          inst->sim.vx != sb->watermark.last_sim_vx ||
                                          inst->sim.vy != sb->watermark.last_sim_vy ||
                                          inst->sim.vz != sb->watermark.last_sim_vz);
                const bool pop_changed = (a->pos.x != sb->watermark.last_pop_pos.x ||
                                          a->pos.y != sb->watermark.last_pop_pos.y ||
                                          a->pos.z != sb->watermark.last_pop_pos.z ||
                                          a->yaw_rad != sb->watermark.last_pop_yaw ||
                                          a->vx != sb->watermark.last_pop_vx ||
                                          a->vy != sb->watermark.last_pop_vy ||
                                          a->vz != sb->watermark.last_pop_vz);
                if (sim_changed && (!pop_changed || a->route_id == POP_INVALID_ROUTE)) {
                    pull_from_sim = true;
                }
            }
            if (pull_from_sim) {
                const WorldPos wp = world_pos_from_float(inst->sim.x, inst->sim.y, inst->sim.z);
                (void)pop_.set_actor_pose_checked(eid, inst->handle.id, inst->handle.gen,
                                                  wp, a->layer, inst->sim.yaw,
                                                  inst->sim.vx, inst->sim.vy, inst->sim.vz);
                a = pop_.find_actor(eid);
            } else {
                inst->sim.x   = static_cast<float>(a->pos.x);
                inst->sim.y   = static_cast<float>(a->pos.y);
                inst->sim.z   = static_cast<float>(a->pos.z);
                inst->sim.yaw = a->yaw_rad;
                inst->sim.vx  = a->vx;
                inst->sim.vy  = a->vy;
                inst->sim.vz  = a->vz;
            }
            if (a && a->alive) {
                save_binding(capture_binding_from_actor(inst->handle, *a, inst, nullptr));
            }
        }
    }

    int pick_farthest_eligible_item(const CameraView& view,
                                    trmod::veh_rt::CarrierOccupiedFn extra_occupied_fn,
                                    void* extra_occupied_ctx) const {
        int best_item = -1;
        double best_dist_sq = -1.0;
        const double min_blocks = (std::max)(
            static_cast<double>(POP_MIN_CARRIER_EVICT_BLOCKS),
            static_cast<double>(pop_.config().carrier_evict_min_blocks));
        const double min_u = min_blocks * BLOCK_UNITS;

        for (int s = 0; s < owner_.slot_count(); ++s) {
            const trmod::veh_rt::VehicleInstance* inst = owner_.slot(s);
            if (!inst || !inst->active || inst->suspended ||
                inst->role != trmod::veh_rt::CarrierRole::TrafficPatrol) {
                continue;
            }
            if (inst->occupied_by_player || inst->bay_index >= 0 || inst->owner_npc >= 0 ||
                inst->script_active || inst->route_active || inst->sim.coasting_empty ||
                inst->wrecked_shell || inst->health.fire_stage >= trmod::veh::FireStage::EngineFire) {
                continue;
            }
            const int ni = inst->native_item;
            if (ni < trmod::veh_rt::kFirstTrafficItem || ni > trmod::veh_rt::kLastTrafficItem) continue;
            const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(ni);
            if (!bk || bk->leased || bk->recovery_needed || bk->patrol_handle != inst->handle) continue;
            if (backend_.owner_of(ni) != inst->handle) continue;
            if (extra_occupied_fn && extra_occupied_fn(ni, extra_occupied_ctx)) continue;

            WorldPos check_pos{
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.x))),
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.y))),
                static_cast<int64_t>(std::llround(static_cast<double>(inst->sim.z)))
            };
            const EntityId peid = external_vehicle_entity_id(inst->handle);
            if (const WorldActor* a = pop_.find_actor(peid)) {
                if (!a->alive || a->pin_flags != PIN_NONE ||
                    a->vehicle_role != VehicleRoleKind::Traffic) {
                    continue;
                }
                check_pos = a->pos;
            }
            const double dx = detail::delta_d(check_pos.x, view.focus_pos.x);
            const double dz = detail::delta_d(check_pos.z, view.focus_pos.z);
            const double dist_sq = dx * dx + dz * dz;
            if (std::sqrt(dist_sq) <= min_u) continue;
            if (view.in_frustum(check_pos, 512.0f) ||
                !detail::registry_outside_focus_frustum(view, check_pos)) {
                continue;
            }
            if (dist_sq > best_dist_sq || (dist_sq == best_dist_sq && (best_item < 0 || ni < best_item))) {
                best_dist_sq = dist_sq;
                best_item = ni;
            }
        }
        return best_item;
    }

    void clear_saved_bindings() {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            s_->bindings[i] = SavedExternalActorBinding{};
        }
    }

    const SavedExternalActorBinding* find_saved_binding(trmod::veh_rt::VehicleHandle h) const {
        if (!h.valid()) return nullptr;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) return &s_->bindings[i];
        }
        return nullptr;
    }

    void save_binding(const SavedExternalActorBinding& sb) {
        if (!sb.valid || !sb.handle.valid()) return;
        int free_idx = -1;
        int stale_idx = -1;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == sb.handle) {
                s_->bindings[i] = sb;
                return;
            }
            if (!s_->bindings[i].valid && free_idx < 0) {
                free_idx = i;
            } else if (s_->bindings[i].valid && stale_idx < 0) {
                const trmod::veh_rt::VehicleInstance* inst = owner_.find(s_->bindings[i].handle);
                if (!inst || !inst->active) stale_idx = i;
            }
        }
        const int dst = (free_idx >= 0) ? free_idx : stale_idx;
        if (dst >= 0) s_->bindings[dst] = sb;
    }

    void erase_saved_binding(trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (s_->bindings[i].valid && s_->bindings[i].handle == h) {
                s_->bindings[i] = SavedExternalActorBinding{};
            }
        }
    }

    void refresh_saved_bindings() {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            SavedExternalActorBinding& sb = s_->bindings[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(sb.handle);
            if (!inst || !inst->active) {
                sb = SavedExternalActorBinding{};
                continue;
            }
            if (inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (const WorldActor* a = (eid != INVALID_ID) ? pop_.find_actor(eid) : nullptr) {
                const SavedExternalActorBinding prev = sb;
                sb = capture_binding_from_actor(sb.handle, *a, inst, &prev);
            }
        }
    }

    static bool target_has_active_handle(const SavedExternalActorBinding* target,
                                         const Owner& owner,
                                         trmod::veh_rt::VehicleHandle h) {
        if (!h.valid()) return false;
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            if (!target[i].valid || target[i].handle != h) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner.find(h);
            return inst && inst->active && !inst->suspended;
        }
        return false;
    }

    bool reconcile_exact_attachment_set(const SavedExternalActorBinding* target) {
        struct ExtraItem { EntityId eid; trmod::veh_rt::VehicleHandle h; };
        struct ExtraCollect {
            const SavedExternalActorBinding* target;
            const Owner* owner;
            ExtraItem items[trmod::veh_rt::kMaxInstances]{};
            int count = 0;
        };
        ExtraCollect ec{target, &owner_, {}, 0};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            ExtraCollect* c = static_cast<ExtraCollect*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) return true;
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            if (!target_has_active_handle(c->target, *c->owner, h)) {
                if (c->count < trmod::veh_rt::kMaxInstances) {
                    c->items[c->count++] = {a.entity_id, h};
                }
            }
            return true;
        }, &ec);
        bool all_ok = true;
        for (int i = 0; i < ec.count; ++i) {
            if (!unregister_external_vehicle(pop_, ec.items[i].eid, ec.items[i].h)) {
                all_ok = false;
            }
        }
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding sb = target[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || backend_.owner_of(inst->native_item) != sb.handle) {
                all_ok = false;
                continue;
            }
            if (const trmod::veh_rt::CarrierBackup* bk = owner_.backup_for_item(inst->native_item)) {
                if (bk->recovery_needed) {
                    all_ok = false;
                    continue;
                }
            }
            if (reattach_from_saved(sb) == INVALID_ID) all_ok = false;
        }
        return all_ok;
    }

    bool verify_exact_attachment_set(const SavedExternalActorBinding* target) const {
        for (int i = 0; i < trmod::veh_rt::kMaxInstances; ++i) {
            const SavedExternalActorBinding& sb = target[i];
            if (!sb.valid) continue;
            const trmod::veh_rt::VehicleInstance* inst = owner_.find(sb.handle);
            if (!inst || !inst->active || inst->suspended) continue;
            const EntityId eid = pop_.find_entity_by_external_handle(sb.handle.id, sb.handle.gen);
            if (eid == INVALID_ID || pop_.find_actor(eid) == nullptr) return false;
        }
        struct ExactRev {
            const SavedExternalActorBinding* target;
            const Owner* owner;
            bool ok = true;
        };
        ExactRev er{target, &owner_, true};
        pop_.for_each_live_vehicle([](const WorldActor& a, void* raw) -> bool {
            ExactRev* c = static_cast<ExactRev*>(raw);
            if (!a.alive || a.kind != ActorKind::Vehicle || a.external_id == 0u) {
                c->ok = false;
                return false;
            }
            const trmod::veh_rt::VehicleHandle h{a.external_id, a.external_gen};
            if (!target_has_active_handle(c->target, *c->owner, h)) {
                c->ok = false;
                return false;
            }
            return true;
        }, &er);
        return er.ok;
    }

    EntityId reattach_from_saved(const SavedExternalActorBinding& sb) {
        const SavedExternalActorBinding copy = sb;
        const bool existed = (pop_.find_entity_by_external_handle(copy.handle.id, copy.handle.gen) != INVALID_ID);
        EntityId reid = existed
            ? pop_.find_entity_by_external_handle(copy.handle.id, copy.handle.gen)
            : attach_from_owner(copy.handle, copy.role, copy.layer,
                                copy.half_x, copy.half_y, copy.half_z,
                                copy.route_id, copy.route_phase,
                                copy.extra_pin_flags);
        if (reid == INVALID_ID) return INVALID_ID;

        ExternalVehicleRestoreState st{};
        st.role                   = copy.role;
        st.layer                  = copy.layer;
        st.half_x                 = copy.half_x;
        st.half_y                 = copy.half_y;
        st.half_z                 = copy.half_z;
        st.route_id               = copy.route_id;
        st.route_phase            = copy.route_phase;
        st.pos                    = copy.pos;
        st.yaw_rad                = copy.yaw_rad;
        st.vx                     = copy.vx;
        st.vy                     = copy.vy;
        st.vz                     = copy.vz;
        st.cur_speed_u            = copy.cur_speed_u;
        st.lateral_offset_u       = copy.lateral_offset_u;
        st.speed_init             = copy.speed_init;
        st.pin_flags              = copy.extra_pin_flags;
        st.manual_route_suspended = copy.manual_route_suspended;
        st.wait_ticks             = copy.wait_ticks;
        st.yield_reverse_ticks    = copy.yield_reverse_ticks;
        st.deadlock_go_ticks      = copy.deadlock_go_ticks;
        st.wait_blocked_static    = copy.wait_blocked_static;
        st.wait_blocked_same_dir  = copy.wait_blocked_same_dir;
        st.yield_for_entity       = copy.yield_for_entity;
        st.progress_anchor_phase  = copy.progress_anchor_phase;
        st.no_progress_ticks      = copy.no_progress_ticks;
        st.activate_now           = copy.was_active;
        st.target_tier            = copy.was_tier;

        if (!pop_.restore_external_vehicle_state(reid, copy.handle.id, copy.handle.gen, st)) {
            if (!existed) pop_.unregister_actor(reid);
            return INVALID_ID;
        }
        if (const WorldActor* a = pop_.find_actor(reid)) {
            save_binding(capture_binding_from_actor(copy.handle, *a, owner_.find(copy.handle), &copy));
        }
        return reid;
    }

    struct Scratch {
        detail::OwnerTxHookAdapter<PopulationVehicleCoordinatorT, Owner> tx_hook{};
        WiredRecoveryRecord               recovery_records[trmod::veh_rt::kMaxInstances]{};
        WiredRecoveryRecord               saved_recs[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         bindings[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         staged_bindings[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         tx_bindings[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         recovery_bindings[trmod::veh_rt::kMaxInstances]{};
        SavedExternalActorBinding         repair_bindings_backup[trmod::veh_rt::kMaxInstances]{};
        TxInstanceSnapshot                tx_instances[trmod::veh_rt::kMaxInstances]{};
        trmod::veh_rt::RegistrySnapshot   staged_reg_snap{};
        trmod::veh_rt::RegistrySnapshot   tx_reg_snap{};
        trmod::veh_rt::RegistrySnapshot   recovery_reg_snap{};
        trmod::veh_rt::RegistrySnapshot   repair_reg_backup{};
        trmod::veh_rt::RegistrySnapshot   predict_snap{};
        trmod::veh::GarageData            staged_garage_snap{};
        trmod::veh::GarageData            tx_garage_snap{};
        trmod::veh::GarageData            recovery_garage_snap{};
        trmod::veh::GarageData            repair_garage_backup{};
    };

    PopulationManager&                pop_;
    PopulationItemReservationBackend& backend_;
    Owner&                            owner_;
    bool                              enforce_external_only_ = true;
    int                               coordinator_attach_depth_ = 0;
    int                               internal_recovery_depth_ = 0;
    WiredOpStatus                     last_op_status_ = WiredOpStatus::Ok;
    bool                              recovery_active_ = false;
    bool                              external_repair_pending_ = false;
    bool                              recovery_has_reg_snap_ = false;
    bool                              recovery_has_garage_snap_ = false;
    bool                              recovery_needs_reg_restore_ = false;
    bool                              staged_has_reg_snap_ = false;
    bool                              staged_has_garage_snap_ = false;
    bool                              tx_active_ = false;
    bool                              tx_pre_committed_ = false;
    bool                              tx_force_rollback_ = false;
    bool                              internal_reg_tx_ = false;
    bool                              tx_has_reg_snap_ = false;
    bool                              tx_has_garage_snap_ = false;
    bool                              tx_action_mutated_ = false;
    bool                              tx_action_failed_ = false;
    WiredOpStatus                     tx_action_error_ = WiredOpStatus::Ok;
    uint64_t                          tx_token_seq_ = 0u;
    uint64_t                          tx_active_token_ = 0u;
    uint64_t                          restore_nonce_seq_ = 0u;
    uint64_t                          restore_auth_nonce_ = 0u;
    int                               tx_instance_count_ = 0;
    uint32_t                          tracked_next_id_ = 1u;
    uint32_t                          tracked_next_gen_ = 1u;
    bool                              tracked_next_known_ = false;
    bool                              shutdown_done_ = false;
    std::unique_ptr<Scratch>          s_;
};

using PopulationVehicleCoordinator = PopulationVehicleCoordinatorT<trmod::veh_rt::VehicleRegistryOwner>;
#endif

}  // namespace scale
}  // namespace trmod
