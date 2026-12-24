// Implementation of pure C++ VehicleRegistry, carrier leasing, reload detector, dismount guard,
// dual-profile CAB2/VEH2 validation, SRF1 reader, pre-impact gunfire ray-test, and testctl veh parser.
#include "vehicle_pool.h"
#include "street_traffic.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace trmod { namespace veh_rt {

namespace {

template <size_t N>
void copy_str(char (&dst)[N], const char* src) {
    if (!src) { dst[0] = '\0'; return; }
    size_t n = std::strlen(src);
    if (n >= N) n = N - 1;
    if (n > 0) std::memcpy(dst, src, n);
    dst[n] = '\0';
}

bool ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) !=
            std::tolower(static_cast<unsigned char>(*b))) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

uint16_t rd_u16(const uint8_t* p) {
    uint16_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

uint32_t rd_u32(const uint8_t* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

int32_t rd_i32(const uint8_t* p) {
    int32_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

bool ray_aabb(float ox, float oy, float oz, float dx, float dy, float dz,
              float minx, float miny, float minz, float maxx, float maxy, float maxz,
              float max_t, float& out_t) {
    float tmin = 0.0f;
    float tmax = max_t;
    const float o[3] = {ox, oy, oz};
    const float d[3] = {dx, dy, dz};
    const float lo[3] = {minx, miny, minz};
    const float hi[3] = {maxx, maxy, maxz};
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-6f) {
            if (o[i] < lo[i] || o[i] > hi[i]) return false;
        } else {
            const float inv = 1.0f / d[i];
            float t0 = (lo[i] - o[i]) * inv;
            float t1 = (hi[i] - o[i]) * inv;
            if (t0 > t1) std::swap(t0, t1);
            if (t0 > tmin) tmin = t0;
            if (t1 < tmax) tmax = t1;
            if (tmin > tmax) return false;
        }
    }
    if (tmax < 0.0f || tmin > max_t) return false;
    out_t = (tmin >= 0.0f) ? tmin : tmax;
    return out_t >= 0.0f && out_t <= max_t;
}

} // namespace

// ---------------------------------------------------------------------------
// DefaultItemReservationBackend
// ---------------------------------------------------------------------------
bool DefaultItemReservationBackend::is_protected(int native_item) const {
    if (native_item < 0 || native_item >= kItemBudgetLimit) return true;
    if (native_item == 0) return true; // Lara
    if (native_item >= kFirstDriverItem && native_item <= kLastDriverItem) return true; // 241..248 drivers
    if (native_item >= kFirstCinemaItem && native_item <= kLastCinemaItem) return true; // 253..254 cinema
    return false;
}

bool DefaultItemReservationBackend::reserve(VehicleHandle owner, int native_item) {
    if (!owner.valid() || is_protected(native_item)) return false;
    if (owners_[native_item].valid() && owners_[native_item] != owner) return false;
    owners_[native_item] = owner;
    return true;
}

bool DefaultItemReservationBackend::release(VehicleHandle owner, int native_item) {
    if (native_item < 0 || native_item >= kItemBudgetLimit) return false;
    if (!owners_[native_item].valid() || owners_[native_item] != owner) return false;
    owners_[native_item] = VehicleHandle{};
    return true;
}

VehicleHandle DefaultItemReservationBackend::owner_of(int native_item) const {
    if (native_item < 0 || native_item >= kItemBudgetLimit) return VehicleHandle{};
    return owners_[native_item];
}

void DefaultItemReservationBackend::reset() {
    for (int i = 0; i < kItemBudgetLimit; ++i) owners_[i] = VehicleHandle{};
}

bool DefaultItemReservationBackend::transfer(VehicleHandle from_owner, VehicleHandle to_owner, int native_item) {
    if (!from_owner.valid() || !to_owner.valid() || is_protected(native_item)) return false;
    if (owners_[native_item] != from_owner) return false;
    owners_[native_item] = to_owner;
    return true;
}

// ---------------------------------------------------------------------------
// VehicleRegistry
// ---------------------------------------------------------------------------
VehicleRegistry::VehicleRegistry() : injected_backend_(nullptr), backend_(&default_backend_) {}

bool VehicleRegistry::has_live_reservations() const {
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && !slots_[i].suspended && slots_[i].native_item >= 0) return true;
    }
    return false;
}

bool VehicleRegistry::has_recovery_needed() const {
    for (int i = 0; i < kTrafficPoolCount; ++i) {
        if (backups_[i].recovery_needed) return true;
    }
    return false;
}

void VehicleRegistry::release_owned_slots_on_backend() {
    if (backend_) {
        for (int i = 0; i < kMaxInstances; ++i) {
            const auto& inst = slots_[i];
            if (inst.active && !inst.suspended && inst.native_item >= 0 && inst.native_item < kItemBudgetLimit) {
                if (backend_->owner_of(inst.native_item) == inst.handle) {
                    (void)backend_->release(inst.handle, inst.native_item);
                }
            }
        }
    }
    for (int i = 0; i < kMaxInstances; ++i) slots_[i] = VehicleInstance{};
    for (int i = 0; i < kTrafficPoolCount; ++i) backups_[i] = CarrierBackup{};
    last_transfer_error_ = TransferError::None;
}

void VehicleRegistry::set_reservation_backend(IItemReservationBackend* external_backend) {
    IItemReservationBackend* next = external_backend ? external_backend : &default_backend_;
    if (backend_ == next && injected_backend_ == external_backend) return;
    // Release any reservations owned by this registry on the departing backend before switching.
    release_owned_slots_on_backend();
    injected_backend_ = external_backend;
    backend_ = next;
    sync_item_mask();
}

bool VehicleRegistry::unbind_reservation_backend(IItemReservationBackend* expected, bool force_clear) {
    if (expected != nullptr && injected_backend_ != expected) return false;
    if (!force_clear && has_live_reservations()) return false;
    release_owned_slots_on_backend();
    injected_backend_ = nullptr;
    backend_ = &default_backend_;
    sync_item_mask();
    return true;
}

void VehicleRegistry::reset(IItemReservationBackend* external_backend) {
    if (external_backend) {
        if (backend_ && backend_ != external_backend) {
            release_owned_slots_on_backend();
        }
        injected_backend_ = external_backend;
    }
    backend_ = injected_backend_ ? injected_backend_ : &default_backend_;
    backend_->reset();
    for (int i = 0; i < kMaxInstances; ++i) slots_[i] = VehicleInstance{};
    for (int i = 0; i < kTrafficPoolCount; ++i) backups_[i] = CarrierBackup{};
    last_transfer_error_ = TransferError::None;
    next_id_ = 1u;
    next_gen_ += 1u;
    if (next_gen_ == 0u) next_gen_ = 1u;
    sync_item_mask();
}

int VehicleRegistry::find_free_slot_index() const {
    for (int i = 0; i < kMaxInstances; ++i) {
        if (!slots_[i].active) return i;
    }
    return -1;
}

VehicleHandle VehicleRegistry::issue_handle() {
    VehicleHandle h{};
    h.id = next_id_++;
    h.gen = next_gen_++;
    if (next_id_ == 0u) next_id_ = 1u;
    if (next_gen_ == 0u) next_gen_ = 1u;
    return h;
}

VehicleInstance* VehicleRegistry::alloc_slot(VehicleHandle& out_h) {
    const int idx = find_free_slot_index();
    if (idx < 0) return nullptr;
    slots_[idx] = VehicleInstance{};
    out_h = issue_handle();
    slots_[idx].handle = out_h;
    slots_[idx].active = true;
    return &slots_[idx];
}

void VehicleRegistry::apply_livery_defaults(VehicleInstance& inst, const veh::VehicleDef& def, const char* livery_pref) {
    int chosen = -1;
    if (livery_pref && livery_pref[0]) {
        for (int i = 0; i < def.livery_count; ++i) {
            if (ieq(def.liveries[i].id, livery_pref)) { chosen = i; break; }
        }
    }
    if (chosen < 0 && def.livery_count > 0) {
        chosen = static_cast<int>((inst.handle.id * 2654435761u) % static_cast<uint32_t>(def.livery_count));
    }
    if (chosen >= 0 && chosen < def.livery_count) {
        const auto& lv = def.liveries[chosen];
        copy_str(inst.livery_id, lv.id);
        std::memcpy(inst.paint, lv.paint, 3);
        std::memcpy(inst.roof_paint, lv.roof_paint, 3);
        inst.has_roof_paint = lv.has_roof_paint;
        inst.show_extra = lv.show_extra;
        inst.use_paint_tint = true;
        if (ieq(lv.id, "night_meet_gold")) {
            inst.rim_paint[0] = 206; inst.rim_paint[1] = 168; inst.rim_paint[2] = 72;
            inst.has_rim_paint = true;
        }
    } else {
        inst.livery_id[0] = '\0';
        inst.use_paint_tint = false;
    }
}

namespace {

void init_sim_equilibrium(veh::SimState& s, const veh::VehicleDef* def) {
    float comp_eq = 24.0f;
    if (def) {
        const float travel = (std::max)(12.0f, (std::min)(1000.0f, def->handling.susp_travel));
        const float stiff  = (std::max)(0.05f, (std::min)(5.0f, def->handling.susp_stiff));
        comp_eq = (std::min)(6.0f / stiff, travel * 0.45f);
        s.rpm = (std::max)(50.0f, (std::min)(5000.0f, def->engine.idle_rpm));
    }
    s.gear = 1;
    s.nitrous_charge = 100.0f;
    for (int w = 0; w < 4; ++w) {
        s.wheel_comp[w] = comp_eq;
        s.wheel_ground[w] = true;
    }
}

} // namespace

VehicleHandle VehicleRegistry::register_fixed(int native_item, const char* def_id, int object_id,
                                              float x, float y, float z, float yaw, int room) {
    if (!backend_ || backend_->is_protected(native_item)) return VehicleHandle{};
    if (object_id < 0 || object_id > veh::kMaxObjectId) return VehicleHandle{};
    if (backend_->owner_of(native_item).valid()) return VehicleHandle{};

    VehicleHandle h{};
    VehicleInstance* inst = alloc_slot(h);
    if (!inst) return VehicleHandle{};
    if (!backend_->reserve(h, native_item)) {
        inst->active = false;
        return VehicleHandle{};
    }
    inst->native_item = native_item;
    inst->object_id = object_id;
    inst->room = room;
    inst->role = CarrierRole::FixedResident;
    copy_str(inst->def_id, def_id);
    inst->sim.x = inst->prev_x = x;
    inst->sim.y = inst->prev_y = y;
    inst->sim.z = inst->prev_z = z;
    inst->sim.yaw = inst->prev_yaw = yaw;
    const veh::VehicleDef* def = bank_ ? bank_->find(def_id) : nullptr;
    init_sim_equilibrium(inst->sim, def);
    if (def) {
        inst->wreck_object_id = def->wreck_object_id;
        veh::init_health(inst->health, *def, inst->upgrades);
        apply_livery_defaults(*inst, *def, nullptr);
    }
    sync_item_mask();
    return h;
}

VehicleHandle VehicleRegistry::register_traffic(int native_item, const char* def_id, int object_id, int orig_quest_npc,
                                                float x, float y, float z, float yaw, int room) {
    if (native_item < kFirstTrafficItem || native_item > kLastTrafficItem) return VehicleHandle{};
    if (object_id < 0 || object_id > veh::kMaxObjectId) return VehicleHandle{};
    if (!backend_ || backend_->owner_of(native_item).valid()) return VehicleHandle{};

    VehicleHandle h{};
    VehicleInstance* inst = alloc_slot(h);
    if (!inst) return VehicleHandle{};
    if (!backend_->reserve(h, native_item)) {
        inst->active = false;
        return VehicleHandle{};
    }
    inst->native_item = native_item;
    inst->object_id = object_id;
    inst->room = room;
    inst->role = CarrierRole::TrafficPatrol;
    copy_str(inst->def_id, def_id);
    inst->sim.x = inst->prev_x = x;
    inst->sim.y = inst->prev_y = y;
    inst->sim.z = inst->prev_z = z;
    inst->sim.yaw = inst->prev_yaw = yaw;
    const veh::VehicleDef* def = bank_ ? bank_->find(def_id) : nullptr;
    init_sim_equilibrium(inst->sim, def);
    if (def) {
        inst->wreck_object_id = def->wreck_object_id;
        veh::init_health(inst->health, *def, inst->upgrades);
        apply_livery_defaults(*inst, *def, nullptr);
    }

    CarrierBackup& bk = backups_[native_item - kFirstTrafficItem];
    bk = CarrierBackup{};
    bk.leased = false;
    bk.item_idx = native_item;
    bk.orig_object_id = object_id;
    bk.orig_quest_npc = orig_quest_npc;
    copy_str(bk.orig_def_id, def_id);
    bk.patrol_handle = h;

    sync_item_mask();
    return h;
}

bool VehicleRegistry::has_free_slot() const {
    for (int i = 0; i < kMaxInstances; ++i) {
        if (!slots_[i].active) return true;
    }
    return false;
}

int VehicleRegistry::pick_farthest_carrier(float lara_x, float lara_z, float cam_fx, float cam_fz,
                                           CarrierOccupiedFn occupied_fn, void* occupied_ctx) const {
    const float flen = std::hypot(cam_fx, cam_fz);
    const float fx = (flen > 1e-4f) ? (cam_fx / flen) : 0.0f;
    const float fz = (flen > 1e-4f) ? (cam_fz / flen) : 1.0f;

    // Require tier >= 1 (outside camera frustum OR >= 90 blocks away): never evict an in-view nearby car!
    // Tier 3 (strictly eligible per VEHICLES.md 101-102: >= 90 blocks AND outside camera frustum) ranks
    // purely by live distance d2 so a farther off-frustum carrier beats a nearer directly-behind one.
    int best_tier = 0; // tier 3: >=90 blk & outside frustum; tier 2: >=90 blk; tier 1: behind cam
    float best_d2 = -1.0f;
    int best_idx = -1;

    constexpr float kFarThreshSq = (90.0f * 1024.0f) * (90.0f * 1024.0f);
    // cos(55 deg)^2 ~= 0.329: outside a generous 110-deg horizontal camera frustum
    constexpr float kCosHalfFovSq = 0.329f;

    for (int i = 0; i < kTrafficPoolCount; ++i) {
        const CarrierBackup& bk = backups_[i];
        if (bk.item_idx < kFirstTrafficItem || bk.item_idx > kLastTrafficItem) continue;
        if (bk.leased || bk.recovery_needed || !bk.patrol_handle.valid()) continue;
        if (occupied_fn && occupied_fn(bk.item_idx, occupied_ctx)) continue;
        const VehicleInstance* patrol = find(bk.patrol_handle);
        if (!patrol || !patrol->active || patrol->suspended) continue;
        if (patrol->occupied_by_player || patrol->bay_index >= 0) continue;
        if (patrol->owner_npc >= 0 || patrol->script_active || patrol->route_active ||
            patrol->sim.coasting_empty || patrol->wrecked_shell) continue;
        if (patrol->health.fire_stage >= veh::FireStage::EngineFire) continue;
        if (backend_->owner_of(bk.item_idx) != bk.patrol_handle) continue;

        const float dx = patrol->sim.x - lara_x;
        const float dz = patrol->sim.z - lara_z;
        const float d2 = dx * dx + dz * dz;
        const bool wired_strict = strict_carrier_eligibility_;
        const bool far_enough = wired_strict ? (d2 > kFarThreshSq) : (d2 >= kFarThreshSq);
        const float dot = dx * fx + dz * fz;
        const bool behind_cam = (dot <= 0.0f);
        const bool outside_frustum = behind_cam || (d2 > 1.0f && (dot * dot) < (kCosHalfFovSq * d2));

        int tier = 0;
        if (far_enough && outside_frustum) tier = 3;
        else if (!wired_strict && far_enough) tier = 2;
        else if (!wired_strict && behind_cam) tier = 1;
        if (tier < 1) continue;

        if (tier > best_tier || (tier == best_tier && d2 > best_d2)) {
            best_tier = tier;
            best_d2 = d2;
            best_idx = i;
        }
    }
    return best_idx;
}

VehicleHandle VehicleRegistry::acquire_carrier(const char* def_id, CarrierRole role, int bay_index, const char* spawn_id,
                                               float lara_x, float lara_z, float cam_fx, float cam_fz,
                                               float spawn_x, float spawn_y, float spawn_z, float spawn_yaw, int spawn_room,
                                               veh::GarageData* garage,
                                               CarrierOccupiedFn occupied_fn, void* occupied_ctx) {
    if (!backend_ || !def_id || !def_id[0]) return VehicleHandle{};
    if (has_recovery_needed()) {
        last_transfer_error_ = TransferError::RollbackFailed;
        return VehicleHandle{};
    }
    const veh::VehicleDef* def = bank_ ? bank_->find(def_id) : nullptr;
    if (!def || def->object_id < 0 || def->object_id > veh::kMaxObjectId) return VehicleHandle{};

    // Enforce one-off uniqueness strictly before reserving anything
    if (def->rarity == veh::Rarity::OneOff) {
        if (garage && veh::one_off_state(*garage, def->id) == 2u) {
            return VehicleHandle{}; // permanently lost
        }
        if (find_by_def_oneoff(def->id) != nullptr) {
            return VehicleHandle{}; // already live in world
        }
        if (role != CarrierRole::OwnedBay && garage) {
            if (veh::one_off_state(*garage, def->id) == 1u) {
                return VehicleHandle{}; // already owned in a bay
            }
            if (veh::one_off_is_world_live(*garage, def->id)) {
                return VehicleHandle{};
            }
        }
    }

    if (role == CarrierRole::OwnedBay) {
        if (bay_index < 0 || bay_index >= veh::kGarageBays) return VehicleHandle{};
        if (find_by_bay(bay_index) != nullptr) return VehicleHandle{};
    }

    if (leased_count() >= kMaxLeasedCarriers) return VehicleHandle{};

    last_transfer_error_ = TransferError::None;
    const int bk_idx = pick_farthest_carrier(lara_x, lara_z, cam_fx, cam_fz, occupied_fn, occupied_ctx);
    if (bk_idx < 0) return VehicleHandle{};

    CarrierBackup& bk = backups_[bk_idx];
    VehicleInstance* patrol = find(bk.patrol_handle);
    if (!patrol || patrol->suspended || patrol->native_item != bk.item_idx) {
        last_transfer_error_ = TransferError::OwnerMismatch;
        return VehicleHandle{};
    }
    if (backend_->owner_of(bk.item_idx) != bk.patrol_handle) {
        last_transfer_error_ = TransferError::OwnerMismatch;
        return VehicleHandle{};
    }

    const int slot_idx = find_free_slot_index();
    if (slot_idx < 0) return VehicleHandle{};

    const VehicleHandle new_h = issue_handle();

    // Commit both halves of ownership transfer together BEFORE mutating patrol, backup, slot, or garage!
    const bool xfer_ok = backend_->transfer(bk.patrol_handle, new_h, bk.item_idx) &&
                         (backend_->owner_of(bk.item_idx) == new_h);
    if (!xfer_ok) {
        if (backend_->owner_of(bk.item_idx) == bk.patrol_handle) {
            // Clean refusal or successful rollback: patrol, backup, and garage remain 100% intact.
            last_transfer_error_ = TransferError::ReserveRefused;
        } else {
            // Double-fault: patrol lost ownership and rollback reserve also failed -> explicit recovery state.
            patrol->suspended = true;
            patrol->native_item = -1;
            bk.leased = false;
            bk.lease_handle = VehicleHandle{};
            bk.recovery_needed = true;
            last_transfer_error_ = TransferError::RollbackFailed;
            sync_item_mask();
        }
        return VehicleHandle{};
    }

    VehicleInstance* inst = &slots_[slot_idx];
    *inst = VehicleInstance{};
    inst->handle = new_h;
    inst->active = true;

    patrol->suspended = true;
    patrol->native_item = -1;
    bk.leased = true;
    bk.recovery_needed = false;
    bk.lease_handle = new_h;

    inst->native_item = bk.item_idx;
    inst->object_id = def->object_id;
    inst->wreck_object_id = def->wreck_object_id;
    inst->room = spawn_room;
    inst->role = role;
    inst->bay_index = (role == CarrierRole::OwnedBay) ? bay_index : -1;
    inst->bay_gen = (role == CarrierRole::OwnedBay && garage) ? garage->bay_generation[bay_index] : 0u;
    inst->leased_carrier = true;
    copy_str(inst->def_id, def->id);
    copy_str(inst->spawn_id, spawn_id ? spawn_id : "");
    inst->sim.x = inst->prev_x = spawn_x;
    inst->sim.y = inst->prev_y = spawn_y;
    inst->sim.z = inst->prev_z = spawn_z;
    inst->sim.yaw = inst->prev_yaw = spawn_yaw;
    init_sim_equilibrium(inst->sim, def);

    veh::init_health(inst->health, *def, inst->upgrades);
    if (role == CarrierRole::OwnedBay && garage && garage->bays[bay_index].occupied) {
        const auto& slot = garage->bays[bay_index];
        inst->upgrades = slot.upgrades;
        veh::garage_restore_health(slot, *def, inst->health);
        copy_str(inst->livery_id, slot.livery_id);
        std::memcpy(inst->paint, slot.paint, 3);
        std::memcpy(inst->roof_paint, slot.roof_paint, 3);
        inst->has_roof_paint = slot.has_roof_paint;
        inst->show_extra = slot.show_extra;
        inst->use_paint_tint = true;
        inst->wrecked_shell = slot.wrecked;
        inst->locked = false;
        if (ieq(slot.livery_id, "night_meet_gold")) {
            inst->rim_paint[0] = 206; inst->rim_paint[1] = 168; inst->rim_paint[2] = 72;
            inst->has_rim_paint = true;
        }
    } else {
        const char* sp_livery = nullptr;
        if (spawn_id && spawn_id[0]) {
            for (int s = 0; s < def->spawn_count; ++s) {
                if (ieq(def->spawns[s].id, spawn_id) && def->spawns[s].livery[0]) {
                    sp_livery = def->spawns[s].livery;
                    break;
                }
            }
        }
        apply_livery_defaults(*inst, *def, sp_livery);
        inst->locked = (def->lock_chance >= 0.99f);
    }

    if (def->rarity == veh::Rarity::OneOff && garage && role != CarrierRole::OwnedBay) {
        veh::set_one_off_world_live(*garage, def->id, true);
    }

    sync_item_mask();
    return new_h;
}

bool VehicleRegistry::release_carrier(VehicleHandle h, veh::GarageData* garage) {
    last_transfer_error_ = TransferError::None;
    if (!backend_) { last_transfer_error_ = TransferError::InvalidArgs; return false; }
    VehicleInstance* inst = find(h);
    if (!inst || !inst->leased_carrier) {
        last_transfer_error_ = TransferError::InvalidArgs;
        return false;
    }

    const int item = inst->native_item;
    if (item < kFirstTrafficItem || item > kLastTrafficItem) {
        last_transfer_error_ = TransferError::InvalidArgs;
        return false;
    }
    CarrierBackup& bk = backups_[item - kFirstTrafficItem];
    if (!bk.leased || bk.lease_handle != h) {
        last_transfer_error_ = TransferError::OwnerMismatch;
        return false;
    }
    VehicleInstance* patrol = find(bk.patrol_handle);
    if (!patrol || !patrol->active || !patrol->suspended || patrol->native_item != -1) {
        last_transfer_error_ = TransferError::OwnerMismatch;
        return false;
    }
    if (backend_->owner_of(item) != h) {
        last_transfer_error_ = TransferError::OwnerMismatch;
        return false;
    }

    // Commit both halves of ownership transfer together BEFORE touching garage world-live, instance, backup, or patrol!
    const bool xfer_ok = backend_->transfer(h, bk.patrol_handle, item) &&
                         (backend_->owner_of(item) == bk.patrol_handle);
    if (!xfer_ok) {
        if (backend_->owner_of(item) == h) {
            // Clean refusal or rolled-back transfer: instance, backup, patrol, and garage remain 100% intact.
            last_transfer_error_ = TransferError::ReserveRefused;
            return false;
        }
        // Catastrophic double-fault (lessee lost ownership and rollback also failed) -> explicit recovery state.
        if (bank_ && garage) {
            if (const auto* def = bank_->find(inst->def_id)) {
                if (def->rarity == veh::Rarity::OneOff && inst->bay_index < 0) {
                    veh::set_one_off_world_live(*garage, def->id, false);
                }
            }
        }
        inst->active = false;
        inst->native_item = -1;
        inst->leased_carrier = false;
        bk.leased = false;
        bk.lease_handle = VehicleHandle{};
        bk.recovery_needed = true;
        last_transfer_error_ = TransferError::RollbackFailed;
        sync_item_mask();
        return false;
    }

    if (bank_ && garage) {
        if (const auto* def = bank_->find(inst->def_id)) {
            if (def->rarity == veh::Rarity::OneOff && inst->bay_index < 0) {
                veh::set_one_off_world_live(*garage, def->id, false);
            }
        }
    }

    inst->active = false;
    inst->native_item = -1;
    inst->leased_carrier = false;

    // Restore original patrol binding cleanly
    bk.leased = false;
    bk.recovery_needed = false;
    bk.lease_handle = VehicleHandle{};
    patrol->suspended = false;
    patrol->native_item = item;
    patrol->object_id = bk.orig_object_id;
    copy_str(patrol->def_id, bk.orig_def_id);

    sync_item_mask();
    return true;
}

bool VehicleRegistry::bind_to_bay(VehicleHandle h, int bay, veh::GarageData& g) {
    if (bay < 0 || bay >= veh::kGarageBays || g.read_only) return false;
    VehicleInstance* inst = find(h);
    if (!inst || !bank_) return false;
    const veh::VehicleDef* def = bank_->find(inst->def_id);
    if (!def) return false;
    if (inst->bay_index >= 0 && inst->bay_index != bay) return false;
    if (find_by_bay(bay) != nullptr && find_by_bay(bay) != inst) return false;

    // Pre-validate carrier leasing cap and slot availability BEFORE mutating GarageData!
    const bool needs_new_lease =
        (inst->role == CarrierRole::TrafficPatrol &&
         !inst->leased_carrier &&
         inst->native_item >= kFirstTrafficItem && inst->native_item <= kLastTrafficItem);
    if (needs_new_lease) {
        if (leased_count() >= kMaxLeasedCarriers || !has_free_slot()) return false;
    }

    veh::OwnedSlot car_state{};
    car_state.occupied = true;
    copy_str(car_state.def_id, def->id);
    copy_str(car_state.livery_id, inst->livery_id);
    std::memcpy(car_state.paint, inst->paint, 3);
    std::memcpy(car_state.roof_paint, inst->roof_paint, 3);
    car_state.has_roof_paint = inst->has_roof_paint;
    car_state.show_extra = inst->show_extra;
    car_state.upgrades = inst->upgrades;
    car_state.dirt = inst->health.dirt;
    car_state.parked_x = inst->sim.x;
    car_state.parked_y = inst->sim.y;
    car_state.parked_z = inst->sim.z;
    car_state.parked_yaw = inst->sim.yaw;
    car_state.parked_room = inst->room;
    // Preserve actual world position when claiming outside Croft Manor bay (e.g. on the forecourt of the coach house)
    car_state.outside_garage = (veh::garage_bay_at(inst->sim.x, inst->sim.z, inst->room) != bay);

    if (!veh::garage_claim_bay(g, bay, *def, car_state, inst->health)) {
        return false;
    }

    // If a traffic patrol was claimed directly, convert cleanly into a leased carrier
    if (needs_new_lease) {
        CarrierBackup& bk = backups_[inst->native_item - kFirstTrafficItem];
        if (!bk.leased && bk.patrol_handle == h) {
            VehicleHandle ph{};
            VehicleInstance* patrol = alloc_slot(ph);
            if (patrol) {
                patrol->suspended = true;
                patrol->native_item = -1;
                patrol->object_id = bk.orig_object_id;
                patrol->role = CarrierRole::TrafficPatrol;
                copy_str(patrol->def_id, bk.orig_def_id);
                patrol->sim = inst->sim;
                bk.patrol_handle = ph;
                bk.leased = true;
                bk.lease_handle = h;
                inst->leased_carrier = true;
            }
        }
    }

    inst->role = CarrierRole::OwnedBay;
    inst->bay_index = bay;
    inst->bay_gen = g.bay_generation[bay];
    inst->locked = false;
    inst->owner_npc = -1;
    if (def->rarity == veh::Rarity::OneOff) {
        veh::set_one_off_world_live(g, def->id, false);
    }
    return true;
}

bool VehicleRegistry::release_bay_binding(int bay, veh::GarageData& g, bool despawn_if_leased) {
    if (bay < 0 || bay >= veh::kGarageBays) return false;
    // Do not desync VehicleRegistry if GarageData is read-only, empty, or quarantined!
    if (g.read_only || !g.bays[bay].occupied || g.bays[bay].quarantined) return false;

    VehicleInstance* inst = find_by_bay(bay);
    veh::garage_release_bay(g, bay);
    if (g.bays[bay].occupied) return false; // release was refused by GarageData

    if (!inst) return true;

    const veh::VehicleDef* def = bank_ ? bank_->find(inst->def_id) : nullptr;
    inst->bay_index = -1;
    inst->bay_gen = 0u;
    if (inst->leased_carrier && despawn_if_leased) {
        if (release_carrier(inst->handle, &g)) {
            if (def && def->rarity == veh::Rarity::OneOff) {
                veh::set_one_off_world_live(g, def->id, false);
            }
        } else {
            // Backend refused carrier return: keep live instance consistent as RareSpawn (never orphaned OwnedBay).
            inst->role = CarrierRole::RareSpawn;
            if (def && def->rarity == veh::Rarity::OneOff) {
                veh::set_one_off_world_live(g, def->id, true);
            }
        }
    } else if (inst->leased_carrier) {
        // Still live in world (e.g. parked outside): convert to RareSpawn so distance sweep reclaims carrier!
        inst->role = CarrierRole::RareSpawn;
        if (def && def->rarity == veh::Rarity::OneOff) {
            veh::set_one_off_world_live(g, def->id, true);
        }
    } else {
        inst->role = CarrierRole::FixedResident;
        if (def && def->rarity == veh::Rarity::OneOff) {
            veh::set_one_off_world_live(g, def->id, true);
        }
    }
    return true;
}

void VehicleRegistry::take_snapshot(RegistrySnapshot& out) const {
    static_assert(std::is_trivially_copyable<VehicleInstance>::value,
                  "VehicleInstance must be trivially copyable for generic snapshot/restore");
    static_assert(std::is_trivially_copyable<CarrierBackup>::value,
                  "CarrierBackup must be trivially copyable for generic snapshot/restore");
    std::memcpy(out.slots, slots_, sizeof(slots_));
    std::memcpy(out.backups, backups_, sizeof(backups_));
    for (int i = 0; i < kItemBudgetLimit; ++i) {
        out.backend_owners[i] = backend_ ? backend_->owner_of(i) : VehicleHandle{};
    }
    out.next_id = next_id_;
    out.next_gen = next_gen_;
}

bool VehicleRegistry::equals_snapshot(const RegistrySnapshot& snap) const {
    if (std::memcmp(slots_, snap.slots, sizeof(slots_)) != 0) return false;
    if (std::memcmp(backups_, snap.backups, sizeof(backups_)) != 0) return false;
    for (int i = 0; i < kItemBudgetLimit; ++i) {
        const VehicleHandle cur = backend_ ? backend_->owner_of(i) : VehicleHandle{};
        if (cur != snap.backend_owners[i]) return false;
    }
    return true;
}

bool VehicleRegistry::restore_snapshot(const RegistrySnapshot& snap) {
    last_transfer_error_ = TransferError::None;
    if (!backend_) {
        last_transfer_error_ = TransferError::InvalidArgs;
        return false;
    }

    // 1. Pre-validate every changed item BEFORE touching backend or registry state!
    //    Unchanged bindings (cur == want) are NEVER touched (preserving attached population actors!).
    VehicleHandle cur_owners[kItemBudgetLimit]{};
    for (int i = 0; i < kItemBudgetLimit; ++i) {
        cur_owners[i] = backend_->owner_of(i);
        const VehicleHandle want = snap.backend_owners[i];
        if (cur_owners[i] == want) continue;
        if (want.valid() && backend_->is_protected(i)) {
            last_transfer_error_ = TransferError::InvalidArgs;
            return false;
        }
        if (cur_owners[i].valid() && !find(cur_owners[i])) {
            // Item currently belongs to an external non-registry actor; never steal it.
            last_transfer_error_ = TransferError::OwnerMismatch;
            return false;
        }
    }

    // 2. Apply ONLY changed items with an undo journal; roll back all prior changes if any call is refused.
    struct AppliedDiff {
        int           item;
        VehicleHandle old_owner;
        VehicleHandle new_owner;
    };
    AppliedDiff applied[kItemBudgetLimit]{};
    int napplied = 0;

    for (int i = 0; i < kItemBudgetLimit; ++i) {
        const VehicleHandle cur  = cur_owners[i];
        const VehicleHandle want = snap.backend_owners[i];
        if (cur == want) continue;

        bool ok = false;
        if (cur.valid() && want.valid()) {
            ok = backend_->transfer(cur, want, i) && (backend_->owner_of(i) == want);
        } else if (cur.valid() && !want.valid()) {
            ok = backend_->release(cur, i) && !backend_->owner_of(i).valid();
        } else if (!cur.valid() && want.valid()) {
            ok = backend_->reserve(want, i) && (backend_->owner_of(i) == want);
        }

        if (!ok) {
            // Roll back all previously applied diffs in reverse order; keep registry state untouched!
            bool rb_ok = true;
            for (int j = napplied - 1; j >= 0; --j) {
                const auto& d = applied[j];
                bool uok = false;
                if (d.new_owner.valid() && d.old_owner.valid()) {
                    uok = backend_->transfer(d.new_owner, d.old_owner, d.item) &&
                          (backend_->owner_of(d.item) == d.old_owner);
                } else if (d.new_owner.valid() && !d.old_owner.valid()) {
                    uok = backend_->release(d.new_owner, d.item) && !backend_->owner_of(d.item).valid();
                } else if (!d.new_owner.valid() && d.old_owner.valid()) {
                    uok = backend_->reserve(d.old_owner, d.item) &&
                          (backend_->owner_of(d.item) == d.old_owner);
                }
                if (!uok) rb_ok = false;
            }
            last_transfer_error_ = rb_ok ? TransferError::ReserveRefused : TransferError::RollbackFailed;
            return false;
        }

        applied[napplied++] = {i, cur, want};
    }

    // 3. Commit registry slots & backups while keeping handle issuance STRICTLY MONOTONIC
    //    (restored live instances retain their exact handles; newly issued handles never reuse rolled-back IDs!).
    std::memcpy(slots_, snap.slots, sizeof(slots_));
    std::memcpy(backups_, snap.backups, sizeof(backups_));

    uint32_t max_id  = (next_id_  > snap.next_id)  ? next_id_  : snap.next_id;
    uint32_t max_gen = (next_gen_ > snap.next_gen) ? next_gen_ : snap.next_gen;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (!slots_[i].active) continue;
        if (slots_[i].handle.id  >= max_id)  max_id  = slots_[i].handle.id  + 1u;
        if (slots_[i].handle.gen >= max_gen) max_gen = slots_[i].handle.gen + 1u;
    }
    if (max_id  == 0u) max_id  = 1u;
    if (max_gen == 0u) max_gen = 1u;
    next_id_  = max_id;
    next_gen_ = max_gen;

    sync_item_mask();
    return true;
}

bool VehicleRegistry::apply_direct_part_damage(VehicleInstance& inst, const veh::VehicleDef& def,
                                               const char* part_id, float amount, veh::DamageEvents& out_ev) {
    out_ev = veh::DamageEvents{};
    if (!part_id || !part_id[0] || amount < 0.0f) return false;
    auto& h = inst.health;

    if (ieq(part_id, "engine") || ieq(part_id, "chassis")) {
        h.engine_hp = (std::max)(0.0f, h.engine_hp - amount);
        return true;
    }
    if (ieq(part_id, "fuel") || ieq(part_id, "fuel_tank")) {
        h.fuel_hp = (std::max)(0.0f, h.fuel_hp - amount);
        if (h.fuel_hp <= 0.0f && def.caps.has_fuel) h.fuel_leaking = true;
        return true;
    }
    if (ieq(part_id, "steering")) {
        h.steering_hp = (std::max)(0.0f, h.steering_hp - amount);
        return true;
    }
    for (int w = 0; w < def.wheel_count; ++w) {
        char tbuf[16], sbuf[16];
        std::snprintf(tbuf, sizeof(tbuf), "tyre_%s", def.wheels[w].id);
        std::snprintf(sbuf, sizeof(sbuf), "susp_%s", def.wheels[w].id);
        if (ieq(part_id, tbuf) || ieq(part_id, def.wheels[w].id)) {
            const bool was = h.tyre_hp[w] > 0.0f;
            h.tyre_hp[w] = (std::max)(0.0f, h.tyre_hp[w] - amount);
            out_ev.tyre_burst = was && h.tyre_hp[w] <= 0.0f;
            if (out_ev.tyre_burst && def.wheels[w].tyre_bone >= 0 && def.caps.has_tyre_bones) {
                out_ev.detached_bones |= (1u << def.wheels[w].tyre_bone);
            }
            return true;
        }
        if (ieq(part_id, sbuf)) {
            h.susp_hp[w] = (std::max)(0.0f, h.susp_hp[w] - amount);
            return true;
        }
    }
    for (int l = 0; l < def.light_count; ++l) {
        char lbuf[16];
        std::snprintf(lbuf, sizeof(lbuf), "light_%s", def.lights[l].id);
        if (ieq(part_id, lbuf) || ieq(part_id, def.lights[l].id)) {
            const bool was = h.light_hp[l] > 0.0f;
            h.light_hp[l] = (std::max)(0.0f, h.light_hp[l] - amount);
            if (was && h.light_hp[l] <= 0.0f && def.lights[l].bone >= 0) {
                out_ev.shattered_glass |= (1u << def.lights[l].bone);
            }
            return true;
        }
    }
    for (int d = 0; d < def.door_count; ++d) {
        const auto& dr = def.doors[d];
        char gbuf[24];
        std::snprintf(gbuf, sizeof(gbuf), "glass_%s", dr.id);
        if (ieq(part_id, gbuf)) {
            const bool was = h.door_glass_hp[d] > 0.0f;
            h.door_glass_hp[d] = (std::max)(0.0f, h.door_glass_hp[d] - amount);
            if (was && h.door_glass_hp[d] <= 0.0f && dr.glass_bone >= 0) {
                out_ev.shattered_glass |= (1u << dr.glass_bone);
            }
            return true;
        }
        if (ieq(part_id, dr.id)) {
            const bool was = h.door_hp[d] > 0.0f;
            h.door_hp[d] = (std::max)(0.0f, h.door_hp[d] - amount);
            if (was && h.door_hp[d] <= 0.0f && dr.bone >= 0) {
                out_ev.detached_bones |= (1u << dr.bone);
                if (dr.glass_bone >= 0) out_ev.detached_bones |= (1u << dr.glass_bone);
            }
            return true;
        }
    }
    for (int p = 0; p < def.part_count; ++p) {
        const auto& pt = def.parts[p];
        const bool alias_ws = (pt.kind == veh::PartKind::GlassFront && ieq(part_id, "windscreen"));
        if (!ieq(part_id, pt.id) && !alias_ws) continue;
        const bool was = h.part_hp[p] > 0.0f;
        h.part_hp[p] = (std::max)(0.0f, h.part_hp[p] - amount);
        if (was && h.part_hp[p] <= 0.0f && pt.bone >= 0) {
            if (pt.kind == veh::PartKind::GlassFront || pt.kind == veh::PartKind::GlassRear) {
                out_ev.shattered_glass |= (1u << pt.bone);
                if (pt.alt_bone >= 0) out_ev.shattered_glass |= (1u << pt.alt_bone);
            } else if (pt.detachable) {
                out_ev.detached_bones |= (1u << pt.bone);
            }
        }
        return true;
    }
    return false;
}

bool VehicleRegistry::mark_instance_wrecked(VehicleHandle h, veh::GarageData* g, bool* out_permanent_loss) {
    if (out_permanent_loss) *out_permanent_loss = false;
    VehicleInstance* inst = find(h);
    if (!inst || !bank_) return false;
    const veh::VehicleDef* def = bank_->find(inst->def_id);
    if (!def) return false;

    if (g && inst->bay_index >= 0 && inst->bay_index < veh::kGarageBays) {
        bool perm = false;
        const bool survived = veh::garage_on_owned_wreck_gen(*g, inst->bay_index, inst->bay_gen, *def, &perm);
        if (!survived && !perm) return false;
        if (out_permanent_loss) *out_permanent_loss = perm;
        if (perm) {
            inst->bay_index = -1;
            inst->bay_gen = 0u;
            if (inst->role == CarrierRole::OwnedBay) {
                inst->role = CarrierRole::RareSpawn;
            }
        }
    } else if (g && def->rarity == veh::Rarity::OneOff) {
        // Unowned one-off wrecked in the wild -> lost forever
        veh::set_one_off_state(*g, def->id, 2u);
        veh::set_one_off_world_live(*g, def->id, false);
        if (out_permanent_loss) *out_permanent_loss = true;
    }

    inst->wrecked_shell = true;
    inst->health.fire_stage = veh::FireStage::Wrecked;
    inst->health.exploded_once = true;
    return true;
}

bool VehicleRegistry::recover_bay_instance(int bay, veh::GarageData& g, float x, float y, float z, float yaw, int room) {
    if (bay < 0 || bay >= veh::kGarageBays || !bank_) return false;
    if (!g.bays[bay].occupied || !g.bays[bay].wrecked) return false;
    const veh::VehicleDef* def = bank_->find(g.bays[bay].def_id);
    if (!def) return false;

    veh::HealthState fresh{};
    veh::init_health(fresh, *def, g.bays[bay].upgrades);
    if (!veh::garage_recover_wreck(g, bay, *def, fresh)) return false;

    VehicleInstance* inst = find_by_bay(bay);
    if (inst) {
        inst->wrecked_shell = false;
        inst->health = fresh;
        inst->upgrades = g.bays[bay].upgrades;
        inst->bay_gen = g.bay_generation[bay];
        inst->sim = veh::SimState{};
        inst->sim.x = inst->prev_x = x;
        inst->sim.y = inst->prev_y = y;
        inst->sim.z = inst->prev_z = z;
        inst->sim.yaw = inst->prev_yaw = yaw;
        inst->room = room;
    }
    return true;
}

VehicleInstance* VehicleRegistry::find(VehicleHandle h) {
    if (!h.valid()) return nullptr;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && slots_[i].handle == h) return &slots_[i];
    }
    return nullptr;
}

const VehicleInstance* VehicleRegistry::find(VehicleHandle h) const {
    if (!h.valid()) return nullptr;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && slots_[i].handle == h) return &slots_[i];
    }
    return nullptr;
}

VehicleInstance* VehicleRegistry::find_by_item(int native_item) {
    if (!backend_ || native_item < 0 || native_item >= kItemBudgetLimit) return nullptr;
    return find(backend_->owner_of(native_item));
}

const VehicleInstance* VehicleRegistry::find_by_item(int native_item) const {
    if (!backend_ || native_item < 0 || native_item >= kItemBudgetLimit) return nullptr;
    return find(backend_->owner_of(native_item));
}

VehicleInstance* VehicleRegistry::find_by_bay(int bay) {
    if (bay < 0 || bay >= veh::kGarageBays) return nullptr;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && !slots_[i].suspended && slots_[i].bay_index == bay) return &slots_[i];
    }
    return nullptr;
}

const VehicleInstance* VehicleRegistry::find_by_bay(int bay) const {
    if (bay < 0 || bay >= veh::kGarageBays) return nullptr;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && !slots_[i].suspended && slots_[i].bay_index == bay) return &slots_[i];
    }
    return nullptr;
}

VehicleInstance* VehicleRegistry::find_by_def_oneoff(const char* def_id) {
    if (!def_id || !def_id[0]) return nullptr;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && !slots_[i].suspended && ieq(slots_[i].def_id, def_id)) {
            return &slots_[i];
        }
    }
    return nullptr;
}

bool VehicleRegistry::is_leased_carrier(int native_item) const {
    if (native_item < kFirstTrafficItem || native_item > kLastTrafficItem) return false;
    return backups_[native_item - kFirstTrafficItem].leased;
}

bool VehicleRegistry::is_runtime_controlled(int native_item) const {
    const VehicleInstance* inst = find_by_item(native_item);
    if (!inst) return false;
    return inst->leased_carrier || inst->bay_index >= 0 || inst->occupied_by_player ||
           inst->script_active || inst->route_active || inst->sim.coasting_empty ||
           inst->wrecked_shell || inst->health.fire_stage >= veh::FireStage::EngineFire;
}

const CarrierBackup* VehicleRegistry::backup_for_item(int native_item) const {
    if (native_item < kFirstTrafficItem || native_item > kLastTrafficItem) return nullptr;
    return &backups_[native_item - kFirstTrafficItem];
}

int VehicleRegistry::leased_count() const {
    int n = 0;
    for (int i = 0; i < kTrafficPoolCount; ++i) {
        if (backups_[i].leased) ++n;
    }
    return n;
}

int VehicleRegistry::active_count() const {
    int n = 0;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (slots_[i].active && !slots_[i].suspended) ++n;
    }
    return n;
}

void VehicleRegistry::sync_item_mask() const {
    uint64_t words[4] = {0, 0, 0, 0};
    for (int i = 0; i < kMaxInstances; ++i) {
        const auto& inst = slots_[i];
        if (!inst.active || inst.suspended) continue;
        if (inst.native_item >= 0 && inst.native_item < 256) {
            words[inst.native_item >> 6] |= (1ull << (inst.native_item & 63));
        }
    }
    replace_vehicle_item_mask(words);
}

bool VehicleRegistry::verify_invariants(const veh::GarageData* g, std::string* out_err) const {
    auto fail = [&](const std::string& msg) -> bool {
        if (out_err) *out_err = msg;
        return false;
    };
    if (!backend_) return fail("null reservation backend");

    // 1. No protected item reserved
    for (int item = 0; item < kItemBudgetLimit; ++item) {
        const VehicleHandle owner = backend_->owner_of(item);
        if (owner.valid() && backend_->is_protected(item)) {
            return fail("protected native item reserved: " + std::to_string(item));
        }
        if (owner.valid() && !find(owner)) {
            return fail("dangling reservation owner on item " + std::to_string(item));
        }
    }

    // 2. No native item held by two active instances, and backend matches instance
    int item_seen[kItemBudgetLimit];
    std::fill_n(item_seen, kItemBudgetLimit, 0);
    int bay_seen[veh::kGarageBays] = {};

    for (int i = 0; i < kMaxInstances; ++i) {
        const auto& inst = slots_[i];
        if (!inst.active) continue;
        if (inst.suspended) {
            if (inst.native_item != -1) return fail("suspended patrol still holds native item");
            continue;
        }
        if (inst.native_item < 0 || inst.native_item >= kItemBudgetLimit) {
            return fail("active instance has invalid native item");
        }
        if (backend_->is_protected(inst.native_item)) {
            return fail("active instance holds protected item");
        }
        if (++item_seen[inst.native_item] > 1) {
            return fail("native item double-booked: " + std::to_string(inst.native_item));
        }
        if (backend_->owner_of(inst.native_item) != inst.handle) {
            return fail("backend owner mismatch on item " + std::to_string(inst.native_item));
        }
        if (inst.bay_index >= 0) {
            if (inst.bay_index >= veh::kGarageBays) return fail("invalid bay_index");
            if (++bay_seen[inst.bay_index] > 1) return fail("duplicate bay binding");
        } else if (inst.role == CarrierRole::OwnedBay) {
            return fail("orphaned OwnedBay instance with bay_index < 0");
        }
    }

    if (leased_count() > kMaxLeasedCarriers) {
        return fail("leased carrier count exceeds cap: " + std::to_string(leased_count()));
    }

    // 3. Lease backup consistency
    for (int i = 0; i < kTrafficPoolCount; ++i) {
        const auto& bk = backups_[i];
        if (bk.item_idx < 0) continue;
        const VehicleInstance* patrol = find(bk.patrol_handle);
        if (bk.leased) {
            if (!patrol || !patrol->suspended) return fail("leased carrier patrol not suspended");
            const VehicleInstance* lessee = find(bk.lease_handle);
            if (!lessee || !lessee->active || lessee->native_item != bk.item_idx) {
                return fail("leased carrier missing active lessee");
            }
        } else if (bk.patrol_handle.valid()) {
            if (bk.recovery_needed) {
                if (!patrol || !patrol->suspended || patrol->native_item != -1 || backend_->owner_of(bk.item_idx).valid()) {
                    return fail("recovery_needed patrol inconsistent");
                }
            } else if (!patrol || patrol->suspended || patrol->native_item != bk.item_idx) {
                return fail("unleased carrier patrol not bound");
            }
        }
    }

    // 4. One-off uniqueness across registry + garage
    if (bank_) {
        for (const auto& def : bank_->defs) {
            if (def.rarity != veh::Rarity::OneOff) continue;
            int live_count = 0;
            int live_bay_count = 0;
            for (int i = 0; i < kMaxInstances; ++i) {
                const auto& inst = slots_[i];
                if (!inst.active || inst.suspended) continue;
                if (ieq(inst.def_id, def.id)) {
                    ++live_count;
                    if (inst.bay_index >= 0) ++live_bay_count;
                }
            }
            if (live_count > 1) {
                return fail(std::string("one-off duplicated in registry: ") + def.id);
            }
            if (g) {
                int garage_bays = 0;
                for (int b = 0; b < veh::kGarageBays; ++b) {
                    if (g->bays[b].occupied && ieq(g->bays[b].def_id, def.id)) ++garage_bays;
                }
                if (garage_bays > 1) {
                    return fail(std::string("one-off duplicated in garage bays: ") + def.id);
                }
                const uint8_t st = veh::one_off_state(*g, def.id);
                if (st == 1u && garage_bays != 1) {
                    return fail(std::string("one-off state==owned but bay count != 1: ") + def.id);
                }
                if (st == 2u && garage_bays > 0) {
                    return fail(std::string("one-off state==lost_forever but still in bay: ") + def.id);
                }
                if (st == 1u && live_count > 0 && live_bay_count != live_count) {
                    return fail(std::string("one-off owned in bay AND spawned wild: ") + def.id);
                }
            }
        }
    }

    return true;
}

// ---------------------------------------------------------------------------
// VehicleRegistryOwner (single runtime lifetime owner + explicit final-exit unbind)
// ---------------------------------------------------------------------------
void VehicleRegistryOwner::bind_external_backend(IItemReservationBackend* external_backend) {
    if (external_backend == bound_external_ && (external_backend != nullptr) == reg_.has_external_backend()) {
        return;
    }
    if (bound_external_ || reg_.has_external_backend()) {
        (void)reg_.unbind_reservation_backend(bound_external_, true);
        bound_external_ = nullptr;
    }
    if (external_backend) {
        reg_.set_reservation_backend(external_backend);
        bound_external_ = external_backend;
    }
}

bool VehicleRegistryOwner::unbind_external_backend(IItemReservationBackend* expected, bool force_clear) {
    const bool ok = reg_.unbind_reservation_backend(expected, force_clear);
    if (ok && !reg_.has_external_backend()) {
        bound_external_ = nullptr;
    }
    return ok;
}

void VehicleRegistryOwner::reset_for_reload() {
    // Ordinary level reload resets active instances while preserving an attached external backend.
    reg_.reset();
}

void VehicleRegistryOwner::shutdown_final() {
    // Final runtime exit / DLL unload explicitly unbinds any borrowed external backend first
    // (releasing vehicle-owned slots and preserving foreign claims), clears any population tx hook,
    // and resets to the default backend.
    tx_hook_ = nullptr;
    reg_.set_strict_carrier_eligibility(false);
    if (bound_external_ || reg_.has_external_backend()) {
        (void)reg_.unbind_reservation_backend(bound_external_, true);
        bound_external_ = nullptr;
    }
    reg_.reset(nullptr);
}

void RareSpawnCooldownTable::clear() {
    for (int i = 0; i < kMaxEntries; ++i) entries[i] = Entry{};
}

float RareSpawnCooldownTable::minutes_since(const char* def_id, const char* spawn_id, uint32_t cur_tick) const {
    if (!def_id || !def_id[0]) return 60.0f;
    const char* sid = spawn_id ? spawn_id : "";
    for (int i = 0; i < kMaxEntries; ++i) {
        if (!entries[i].used) continue;
        if (ieq(entries[i].def_id, def_id) && ieq(entries[i].spawn_id, sid)) {
            if (cur_tick < entries[i].last_tick) return 0.0f;
            return static_cast<float>(cur_tick - entries[i].last_tick) / (30.0f * 60.0f);
        }
    }
    // Never spawned at this site in the current session -> immediately eligible (zero startup lockout).
    return 60.0f;
}

void RareSpawnCooldownTable::record_spawn(const char* def_id, const char* spawn_id, uint32_t cur_tick) {
    if (!def_id || !def_id[0]) return;
    const char* sid = spawn_id ? spawn_id : "";
    int free_idx = -1;
    int oldest_idx = 0;
    for (int i = 0; i < kMaxEntries; ++i) {
        if (entries[i].used) {
            if (ieq(entries[i].def_id, def_id) && ieq(entries[i].spawn_id, sid)) {
                entries[i].last_tick = cur_tick;
                return;
            }
            if (entries[i].last_tick < entries[oldest_idx].last_tick) oldest_idx = i;
        } else if (free_idx < 0) {
            free_idx = i;
        }
    }
    const int dst = (free_idx >= 0) ? free_idx : oldest_idx;
    entries[dst] = Entry{};
    copy_str(entries[dst].def_id, def_id);
    copy_str(entries[dst].spawn_id, sid);
    entries[dst].last_tick = cur_tick;
    entries[dst].used = true;
}

VehicleHandle VehicleRegistryOwner::register_fixed(int native_item, const char* def_id, int object_id,
                                                   float x, float y, float z, float yaw, int room) {
    return reg_.register_fixed(native_item, def_id, object_id, x, y, z, yaw, room);
}

VehicleHandle VehicleRegistryOwner::register_traffic(int native_item, const char* def_id, int object_id, int orig_quest_npc,
                                                     float x, float y, float z, float yaw, int room) {
    return reg_.register_traffic(native_item, def_id, object_id, orig_quest_npc, x, y, z, yaw, room);
}

VehicleHandle VehicleRegistryOwner::acquire_carrier(const char* def_id, CarrierRole role, int bay_index, const char* spawn_id,
                                                    float lara_x, float lara_z, float cam_fx, float cam_fz,
                                                    float spawn_x, float spawn_y, float spawn_z, float spawn_yaw, int spawn_room,
                                                    veh::GarageData* garage,
                                                    CarrierOccupiedFn occupied_fn, void* occupied_ctx) {
    return reg_.acquire_carrier(def_id, role, bay_index, spawn_id,
                                lara_x, lara_z, cam_fx, cam_fz,
                                spawn_x, spawn_y, spawn_z, spawn_yaw, spawn_room,
                                garage, occupied_fn, occupied_ctx);
}

bool VehicleRegistryOwner::release_carrier(VehicleHandle h, veh::GarageData* garage) {
    return reg_.release_carrier(h, garage);
}

bool VehicleRegistryOwner::bind_to_bay(VehicleHandle h, int bay, veh::GarageData& g) {
    return reg_.bind_to_bay(h, bay, g);
}

bool VehicleRegistryOwner::release_bay_binding(int bay, veh::GarageData& g, bool despawn_if_leased) {
    return reg_.release_bay_binding(bay, g, despawn_if_leased);
}

bool VehicleRegistryOwner::mark_instance_wrecked(VehicleHandle h, veh::GarageData* g, bool* out_permanent_loss) {
    return reg_.mark_instance_wrecked(h, g, out_permanent_loss);
}

bool VehicleRegistryOwner::recover_bay_instance(int bay, veh::GarageData& g,
                                                float x, float y, float z, float yaw, int room) {
    return reg_.recover_bay_instance(bay, g, x, y, z, yaw, room);
}

bool VehicleRegistryOwner::apply_direct_part_damage(VehicleHandle h, const veh::VehicleDef& def,
                                                    const char* part_id, float amount, veh::DamageEvents& out_ev) {
    VehicleInstance* inst = reg_.find(h);
    if (!inst) return false;
    return VehicleRegistry::apply_direct_part_damage(*inst, def, part_id, amount, out_ev);
}

GunHitResult VehicleRegistryOwner::ray_test(float ox, float oy, float oz, float dx, float dy, float dz,
                                            float max_dist, VehicleHandle ignore_handle) const {
    return ray_test_vehicles(reg_, ox, oy, oz, dx, dy, dz, max_dist, ignore_handle);
}

VehicleInstance* VehicleRegistryOwner::find_by_id(uint32_t id) {
    if (id == 0u) return nullptr;
    for (int i = 0; i < reg_.slot_count(); ++i) {
        VehicleInstance* inst = reg_.slot(i);
        if (inst && inst->active && !inst->suspended && inst->handle.id == id) return inst;
    }
    return nullptr;
}

const VehicleInstance* VehicleRegistryOwner::find_by_id(uint32_t id) const {
    if (id == 0u) return nullptr;
    for (int i = 0; i < reg_.slot_count(); ++i) {
        const VehicleInstance* inst = reg_.slot(i);
        if (inst && inst->active && !inst->suspended && inst->handle.id == id) return inst;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// ReloadDetector & Narrow Dismount Guard
// ---------------------------------------------------------------------------
bool ReloadDetector::check(uint32_t level_gen, int level, uintptr_t rooms_ptr, uintptr_t lara_ptr,
                           int32_t timer, bool paused_hold) {
    if (!initialized) {
        initialized = true;
        prev_level_gen = level_gen;
        prev_level = level;
        prev_rooms_ptr = rooms_ptr;
        prev_lara_ptr = lara_ptr;
        prev_timer = timer;
        return true;
    }
    const bool gen_changed   = (level_gen != prev_level_gen);
    const bool lvl_changed   = (level != prev_level);
    const bool rooms_changed = (rooms_ptr != prev_rooms_ptr);
    const bool lara_changed  = (lara_ptr != prev_lara_ptr);
    // A timer that stands still is a stall (menus, loading, cut-ins), not a reload: a save loaded at the same tick still bumps level_gen.
    (void)paused_hold;
    const bool timer_normal  = (timer == prev_timer + 1) || (timer == prev_timer);
    const bool reloaded = gen_changed || lvl_changed || rooms_changed || lara_changed || !timer_normal;

    prev_level_gen = level_gen;
    prev_level = level;
    prev_rooms_ptr = rooms_ptr;
    prev_lara_ptr = lara_ptr;
    prev_timer = timer;
    return reloaded;
}

bool should_recover_dismount(int game_id, bool demo, int level, bool session_active,
                             int16_t state, int16_t anim, int16_t hp, int16_t water_status,
                             int bike_anim_base) {
    if (game_id != 0 || demo || level != 0 || session_active) return false;
    if (hp <= 0 || water_status != 0) return false;
    if (state < 71 || state > 94) return false;

    const bool bike_anim = (bike_anim_base >= 0 && anim >= bike_anim_base && anim <= bike_anim_base + 28);
    const bool car_anim  = (anim >= 1214 && anim <= 1227);
    const bool cycle_anim = (anim == 1408);
    return bike_anim || car_anim || cycle_anim;
}

// ---------------------------------------------------------------------------
// Dual-Profile CAB2 & VEH2 Validation
// ---------------------------------------------------------------------------
bool parse_veh2_trailer(const uint8_t* data, size_t len, Veh2Trailer& out) {
    out = Veh2Trailer{};
    if (!data || len < 20) return false;

    // Locate "VEH2" header either at offset 0 or anywhere inside GYM.DRV trailer region
    size_t off = std::string::npos;
    for (size_t i = 0; i + 20 <= len; ++i) {
        if (data[i] == 'V' && data[i + 1] == 'E' && data[i + 2] == 'H' && data[i + 3] == '2') {
            const uint16_t ver = rd_u16(data + i + 4);
            const uint16_t cnt = rd_u16(data + i + 6);
            if (ver == 2u && cnt <= 64u && i + 20u + static_cast<size_t>(cnt) * 28u <= len) {
                off = i;
                break;
            }
        }
    }
    if (off == std::string::npos) return false;

    const uint16_t ver = rd_u16(data + off + 4);
    const uint16_t cnt = rd_u16(data + off + 6);
    if (ver != 2u || cnt == 0u || cnt > 64u) return false;
    if (off + 20u + static_cast<size_t>(cnt) * 28u > len) return false;

    out.present = true;
    out.version = ver;
    out.phd_bytes = rd_u32(data + off + 8);
    out.pdp_bytes = rd_u32(data + off + 12);
    out.flags = rd_u32(data + off + 16);
    out.entries.reserve(cnt);

    int prev_oid = -1;
    for (uint16_t i = 0; i < cnt; ++i) {
        const uint8_t* ep = data + off + 20u + static_cast<size_t>(i) * 28u;
        Veh2Entry e{};
        e.object_id      = rd_u16(ep + 0);
        e.nmeshes        = rd_u16(ep + 2);
        e.wreck_object   = rd_u16(ep + 4);
        e.entry_flags    = rd_u16(ep + 6);
        e.phd_anim       = rd_u16(ep + 8);
        e.pdp_anim       = rd_u16(ep + 10);
        e.scratch_anim   = rd_u16(ep + 12);
        e.frame_bytes    = rd_u16(ep + 14);
        e.phd_frame_off  = rd_u32(ep + 16);
        e.pdp_frame_off  = rd_u32(ep + 20);
        e.body_bone_mask = rd_u32(ep + 24);

        if (e.object_id > veh::kMaxObjectId || static_cast<int>(e.object_id) <= prev_oid) {
            out = Veh2Trailer{};
            return false;
        }
        prev_oid = e.object_id;
        out.entries.push_back(e);
    }
    return true;
}

bool validate_veh2_entry(const Veh2Entry& e, const LiveSlotView& slot,
                         uint32_t actual_phd_bytes, uint32_t actual_pdp_bytes) {
    if (e.object_id > veh::kMaxObjectId) return false;
    if (e.nmeshes < 1 || e.nmeshes > veh::kMaxBones) return false;
    if (e.frame_bytes != static_cast<uint16_t>(20 + 4 * e.nmeshes)) return false;
    if (!slot.loaded || slot.nmeshes != e.nmeshes) return false;
    if (actual_phd_bytes != 0 && e.phd_frame_off >= actual_phd_bytes) return false;
    if (actual_pdp_bytes != 0 && e.pdp_frame_off >= actual_pdp_bytes) return false;

    if (!e.is_wreck()) {
        if (e.scratch_anim == 0xFFFFu) return false;
        if (!slot.frame_ptr || !slot.next_anim_frame_ptr) return false;
        const ptrdiff_t span = slot.next_anim_frame_ptr - slot.frame_ptr;
        if (span < static_cast<ptrdiff_t>(e.frame_bytes * 2)) return false;
        if (slot.frame0_nmeshes != e.nmeshes || slot.frame1_nmeshes != e.nmeshes) return false;
    }
    return true;
}

bool validate_cab2_slot(int object_id, const LiveSlotView& slot) {
    if (!slot.loaded) return false;
    if (object_id == 140) {
        return slot.nmeshes == 6 && slot.anim_index == 1213 && slot.frame_ptr != nullptr;
    }
    if (object_id >= 137 && object_id <= 139) {
        if (slot.nmeshes != 3 || !slot.frame_ptr || !slot.next_anim_frame_ptr) return false;
        if (slot.next_anim_frame_ptr - slot.frame_ptr != 64) return false;
        return slot.frame0_nmeshes == 3 && slot.frame1_nmeshes == 3;
    }
    return false;
}

// ---------------------------------------------------------------------------
// SrfMap (DATA\GYM.SRF, SRF1 v1 format)
// ---------------------------------------------------------------------------
bool SrfMap::load_bytes(const uint8_t* data, size_t len) {
    clear();
    if (!data || len < 8) return false;
    if (data[0] != 'S' || data[1] != 'R' || data[2] != 'F' || data[3] != '1') return false;
    const uint16_t ver = rd_u16(data + 4);
    const uint16_t room_count = rd_u16(data + 6);
    if (ver != 1u || room_count > 1024u) return false;

    size_t pos = 8;
    rooms_.resize(room_count);
    for (uint16_t r = 0; r < room_count; ++r) {
        if (pos + 12 > len) { clear(); return false; }
        SrfRoom& rm = rooms_[r];
        rm.room_x = rd_i32(data + pos + 0);
        rm.room_z = rd_i32(data + pos + 4);
        rm.nx     = rd_u16(data + pos + 8);
        rm.nz     = rd_u16(data + pos + 10);
        pos += 12;
        const size_t ncells = static_cast<size_t>(rm.nx) * static_cast<size_t>(rm.nz);
        if (pos + ncells > len) { clear(); return false; }
        rm.cells.assign(data + pos, data + pos + ncells);
        pos += ncells;
    }
    loaded_ = true;
    return true;
}

bool SrfMap::load_file(const wchar_t* path) {
    clear();
    if (!path || !*path) return false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;
    std::fseek(f, 0, SEEK_END);
    const long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 8 || sz > 4 * 1024 * 1024) { std::fclose(f); return false; }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    const size_t got = std::fread(buf.data(), 1, buf.size(), f);
    std::fclose(f);
    if (got != buf.size()) return false;
    return load_bytes(buf.data(), buf.size());
}

veh::Surface SrfMap::sample(int room, float x_u, float z_u, veh::Surface fallback) const {
    if (!loaded_ || room < 0 || static_cast<size_t>(room) >= rooms_.size()) return fallback;
    const SrfRoom& rm = rooms_[static_cast<size_t>(room)];
    if (rm.nx == 0 || rm.nz == 0) return fallback;
    const int xi = static_cast<int>(std::floor((x_u - static_cast<float>(rm.room_x)) / 1024.0f));
    const int zi = static_cast<int>(std::floor((z_u - static_cast<float>(rm.room_z)) / 1024.0f));
    if (xi < 0 || xi >= rm.nx || zi < 0 || zi >= rm.nz) return fallback;
    const uint8_t id = rm.cells[static_cast<size_t>(zi) + static_cast<size_t>(xi) * rm.nz];
    if (id <= static_cast<uint8_t>(veh::Surface::Water)) return static_cast<veh::Surface>(id);
    return fallback;
}

// ---------------------------------------------------------------------------
// Pre-impact gunshot ray vs vehicles
// ---------------------------------------------------------------------------
bool find_part_local_center(const veh::VehicleDef& def, const char* part_id, veh::Vec3& out_local) {
    if (!part_id || !part_id[0]) return false;
    if (ieq(part_id, "engine") || ieq(part_id, "chassis")) {
        out_local = def.damage.engine_pos;
        return true;
    }
    if (ieq(part_id, "fuel") || ieq(part_id, "fuel_tank")) {
        out_local = def.damage.fuel_pos;
        return true;
    }
    if (ieq(part_id, "steering")) {
        const float sx = (def.seat_count > 0) ? def.seats[0].pos.x : 160.0f;
        out_local = {sx, -def.body.height * 0.60f, def.body.front * 0.32f};
        return true;
    }
    for (int i = 0; i < def.wheel_count; ++i) {
        char tbuf[16], sbuf[16];
        std::snprintf(tbuf, sizeof(tbuf), "tyre_%s", def.wheels[i].id);
        std::snprintf(sbuf, sizeof(sbuf), "susp_%s", def.wheels[i].id);
        if (ieq(part_id, tbuf) || ieq(part_id, sbuf) || ieq(part_id, def.wheels[i].id)) {
            out_local = def.wheels[i].pos;
            return true;
        }
    }
    for (int i = 0; i < def.light_count; ++i) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "light_%s", def.lights[i].id);
        if (ieq(part_id, buf) || ieq(part_id, def.lights[i].id)) {
            out_local = def.lights[i].pos;
            return true;
        }
    }
    for (int i = 0; i < def.door_count; ++i) {
        const auto& dr = def.doors[i];
        char gbuf[24];
        std::snprintf(gbuf, sizeof(gbuf), "glass_%s", dr.id);
        if (ieq(part_id, gbuf) || ((dr.kind == veh::DoorKind::Hatch || dr.kind == veh::DoorKind::Tailgate) && ieq(part_id, "glass_rear"))) {
            if (dr.kind == veh::DoorKind::Hatch || dr.kind == veh::DoorKind::Tailgate) {
                out_local = {0.0f, -def.body.height * 0.80f, -def.body.rear * 0.56f};
            } else {
                out_local = {dr.pivot.x * 0.92f, -def.body.height * 0.78f, dr.pivot.z - 160.0f};
            }
            return true;
        }
        if (ieq(part_id, dr.id) || (dr.kind == veh::DoorKind::Tailgate && ieq(part_id, "tailgate")) ||
            (dr.kind == veh::DoorKind::Hatch && ieq(part_id, "hatch"))) {
            if (dr.kind == veh::DoorKind::Bonnet) {
                out_local = {0.0f, -def.body.height * 0.62f, def.body.front * 0.68f};
            } else if (dr.kind == veh::DoorKind::Boot || dr.kind == veh::DoorKind::Tailgate || dr.kind == veh::DoorKind::Hatch) {
                out_local = {0.0f, -def.body.height * 0.55f, -def.body.rear * 0.80f};
            } else {
                out_local = {dr.pivot.x, -def.body.height * 0.45f, dr.pivot.z - 180.0f};
            }
            return true;
        }
    }
    for (int i = 0; i < def.part_count; ++i) {
        const auto& p = def.parts[i];
        const bool alias_ws = (p.kind == veh::PartKind::GlassFront && ieq(part_id, "windscreen"));
        if (!ieq(part_id, p.id) && !alias_ws) continue;
        switch (p.kind) {
        case veh::PartKind::Bumper:
            out_local = {0.0f, -170.0f, (p.zone == veh::Zone::Front) ? (def.body.front - 50.0f) : -(def.body.rear - 50.0f)};
            return true;
        case veh::PartKind::Wing:
            out_local = {(p.zone == veh::Zone::FL) ? -def.body.half_width * 0.9f : def.body.half_width * 0.9f,
                         -def.body.height * 0.50f, def.body.front * 0.65f};
            return true;
        case veh::PartKind::GlassFront:
            out_local = {0.0f, -def.body.height * 0.80f, def.body.front * 0.25f};
            return true;
        case veh::PartKind::GlassRear:
            out_local = {0.0f, -def.body.height * 0.80f, -def.body.rear * 0.52f};
            return true;
        case veh::PartKind::RoofExtra:
            out_local = {0.0f, -def.body.height - 30.0f, 0.0f};
            return true;
        }
    }
    return false;
}

GunHitResult ray_test_vehicles(const VehicleRegistry& reg,
                               float ox, float oy, float oz,
                               float dx, float dy, float dz,
                               float max_dist,
                               VehicleHandle ignore_handle) {
    GunHitResult best{};
    best.dist = max_dist;

    const veh::DefBank* bank = reg.def_bank();
    if (!bank || max_dist <= 0.0f) return best;

    const float dlen = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dlen < 1e-6f) return best;
    const float ux = dx / dlen, uy = dy / dlen, uz = dz / dlen;

    for (int i = 0; i < reg.slot_count(); ++i) {
        const VehicleInstance* inst = reg.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        if (ignore_handle.valid() && inst->handle == ignore_handle) continue;
        const veh::VehicleDef* def = bank->find(inst->def_id);
        if (!def) continue;

        // Broad-phase sphere reject
        const float relx = ox - inst->sim.x;
        const float rely = oy - inst->sim.y;
        const float relz = oz - inst->sim.z;
        const float max_rad = std::max(def->body.front, def->body.rear) + def->body.half_width + 256.0f;
        const float proj = -(relx * ux + rely * uy + relz * uz);
        if (proj < -max_rad || proj > best.dist + max_rad) continue;

        // Transform ray into vehicle local frame (yaw rotation around Y: +Z forward, +X right)
        const float c = std::cos(inst->sim.yaw);
        const float s = std::sin(inst->sim.yaw);
        const float lox = relx * c - relz * s;
        const float loy = rely;
        const float loz = relx * s + relz * c;
        const float ldx = ux * c - uz * s;
        const float ldy = uy;
        const float ldz = ux * s + uz * c;

        // Helper to test a part AABB in vehicle local space
        auto test_box = [&](const char* pid, bool is_glass,
                            float x0, float y0, float z0, float x1, float y1, float z1) {
            float t = 0.0f;
            if (ray_aabb(lox, loy, loz, ldx, ldy, ldz, x0, y0, z0, x1, y1, z1, best.dist, t)) {
                if (!best.hit || t < best.dist) {
                    best.hit = true;
                    best.handle = inst->handle;
                    best.dist = t;
                    best.local_hit = {lox + ldx * t, loy + ldy * t, loz + ldz * t};
                    copy_str(best.part_id, pid);
                    best.is_glass = is_glass;
                }
            }
        };

        // 1. Tyres (when intact)
        for (int w = 0; w < def->wheel_count; ++w) {
            const auto& wh = def->wheels[w];
            if (inst->health.tyre_hp[w] <= 0.0f && def->caps.has_tyre_bones) continue;
            char tid[16];
            std::snprintf(tid, sizeof(tid), "tyre_%s", wh.id);
            const float r = wh.radius;
            test_box(tid, false, wh.pos.x - 65.0f, wh.pos.y - r, wh.pos.z - r,
                     wh.pos.x + 65.0f, wh.pos.y + r, wh.pos.z + r);
        }

        // 2. Lights (when intact)
        for (int l = 0; l < def->light_count; ++l) {
            if (inst->health.light_hp[l] <= 0.0f) continue;
            const auto& lt = def->lights[l];
            char lid[16];
            std::snprintf(lid, sizeof(lid), "light_%s", lt.id);
            test_box(lid, false, lt.pos.x - 95.0f, lt.pos.y - 60.0f, lt.pos.z - 70.0f,
                     lt.pos.x + 95.0f, lt.pos.y + 60.0f, lt.pos.z + 70.0f);
        }

        // 3. Doors, bonnet, boot/tailgate/hatch & door/hatch glass (skip shattered glass panes!)
        for (int d = 0; d < def->door_count; ++d) {
            const auto& dr = def->doors[d];
            if (inst->health.door_hp[d] <= 0.0f) continue;
            const float belt_y = -def->body.height * 0.62f;
            if (dr.kind == veh::DoorKind::Door) {
                const float x_side = (dr.pivot.x < 0.0f) ? -def->body.half_width : def->body.half_width;
                const float x0 = (dr.pivot.x < 0.0f) ? x_side - 25.0f : x_side - 65.0f;
                const float x1 = (dr.pivot.x < 0.0f) ? x_side + 65.0f : x_side + 25.0f;
                const float z1 = dr.pivot.z;
                const float z0 = dr.pivot.z - 380.0f;
                // Lower metal door panel
                test_box(dr.id, false, x0, belt_y, z0, x1, -80.0f, z1);
                // Upper door glass pane - SKIP if shattered!
                if (dr.glass_bone >= 0 && inst->health.door_glass_hp[d] > 0.0f) {
                    char gid[24];
                    std::snprintf(gid, sizeof(gid), "glass_%s", dr.id);
                    test_box(gid, true, x0, -def->body.height * 0.96f, z0 + 15.0f, x1, belt_y, z1 - 15.0f);
                }
            } else if (dr.kind == veh::DoorKind::Bonnet) {
                const float w = def->body.half_width * 0.86f;
                test_box(dr.id, false, -w, belt_y - 30.0f, def->body.front * 0.36f,
                         w, -def->body.height * 0.36f, def->body.front - 20.0f);
            } else if (dr.kind == veh::DoorKind::Boot || dr.kind == veh::DoorKind::Tailgate || dr.kind == veh::DoorKind::Hatch) {
                const float w = def->body.half_width * 0.84f;
                // Lower metal boot / tailgate panel
                test_box(dr.id, false, -w, belt_y, -def->body.rear - 10.0f,
                         w, -160.0f, -def->body.rear * 0.60f);
                // Rear hatch / tailgate glass pane (e.g. Aldwych GT hatch or Moorland 90 tailgate) - SKIP if shattered!
                if (dr.glass_bone >= 0 && inst->health.door_glass_hp[d] > 0.0f) {
                    char gid[24];
                    std::snprintf(gid, sizeof(gid), "glass_%s", dr.id);
                    test_box(gid, true, -w * 0.95f, -def->body.height * 0.95f, -def->body.rear * 0.88f,
                             w * 0.95f, belt_y, -def->body.rear * 0.32f);
                }
            }
        }

        // 4. Body parts: bumpers, wings, roof extras, front & rear glass (skip shattered glass!)
        for (int p = 0; p < def->part_count; ++p) {
            const auto& pt = def->parts[p];
            if (inst->health.part_hp[p] <= 0.0f) continue;
            if (pt.kind == veh::PartKind::GlassFront) {
                const float w = def->body.half_width * 0.85f;
                test_box(pt.id, true, -w, -def->body.height * 0.95f, def->body.front * 0.08f,
                         w, -def->body.height * 0.62f, def->body.front * 0.42f);
            } else if (pt.kind == veh::PartKind::GlassRear) {
                const float w = def->body.half_width * 0.82f;
                test_box(pt.id, true, -w, -def->body.height * 0.95f, -def->body.rear * 0.72f,
                         w, -def->body.height * 0.62f, -def->body.rear * 0.34f);
            } else if (pt.kind == veh::PartKind::Bumper) {
                const float w = def->body.half_width * 0.98f;
                if (pt.zone == veh::Zone::Front) {
                    test_box(pt.id, false, -w, -250.0f, def->body.front - 90.0f, w, -65.0f, def->body.front + 35.0f);
                } else {
                    test_box(pt.id, false, -w, -250.0f, -def->body.rear - 35.0f, w, -65.0f, -def->body.rear + 90.0f);
                }
            } else if (pt.kind == veh::PartKind::Wing) {
                const float x_side = (pt.zone == veh::Zone::FL) ? -def->body.half_width : def->body.half_width;
                const float x0 = (pt.zone == veh::Zone::FL) ? x_side - 25.0f : x_side - 90.0f;
                const float x1 = (pt.zone == veh::Zone::FL) ? x_side + 90.0f : x_side + 25.0f;
                test_box(pt.id, false, x0, -def->body.height * 0.62f, def->body.front * 0.35f,
                         x1, -130.0f, def->body.front - 50.0f);
            } else if (pt.kind == veh::PartKind::RoofExtra) {
                const float w = def->body.half_width * 0.45f;
                test_box(pt.id, false, -w, -def->body.height - 130.0f, -260.0f, w, -def->body.height + 10.0f, 260.0f);
            }
        }

        // 5. Engine block & fuel tank target volumes
        if (def->caps.has_engine) {
            const auto& ep = def->damage.engine_pos;
            test_box("engine", false, ep.x - 190.0f, ep.y - 120.0f, ep.z - 160.0f,
                     ep.x + 190.0f, ep.y + 120.0f, ep.z + 160.0f);
        }
        if (def->caps.has_fuel) {
            const auto& fp = def->damage.fuel_pos;
            test_box("fuel_tank", false, fp.x - 180.0f, fp.y - 110.0f, fp.z - 140.0f,
                     fp.x + 180.0f, fp.y + 110.0f, fp.z + 140.0f);
        }

        // 6. Lower hull / body below beltline + solid roof pillars (keeps open greenhouse window space clear!)
        const float hw = def->body.half_width;
        const float belt_y = -def->body.height * 0.62f;
        test_box("chassis", false, -hw, belt_y, -def->body.rear, hw, -50.0f, def->body.front);
        // Roof cap
        test_box("roof", false, -hw * 0.82f, -def->body.height, -def->body.rear * 0.45f,
                 hw * 0.82f, -def->body.height * 0.92f, def->body.front * 0.12f);
    }

    return best;
}

// ---------------------------------------------------------------------------
// Compatible padded burnt-shell swapper
// ---------------------------------------------------------------------------
bool ScopedBurntShellSwap::apply(ObjectDrawSlots& intact, const ObjectDrawSlots& wreck, uint32_t& mesh_bits) {
    restore();
    // Padded-rig compatibility check: wreck must have identical mesh count
    if (wreck.nmeshes <= 0 || wreck.nmeshes != intact.nmeshes) return false;
    if (!wreck.hd_mesh_ptr && wreck.classic_mesh_idx <= 0) return false;

    target = &intact;
    item_bits = &mesh_bits;
    saved = intact;
    saved_bits = mesh_bits;

    if (wreck.hd_mesh_ptr) intact.hd_mesh_ptr = wreck.hd_mesh_ptr;
    if (wreck.hd_materials_ptr) intact.hd_materials_ptr = wreck.hd_materials_ptr;
    if (wreck.classic_mesh_idx > 0) intact.classic_mesh_idx = wreck.classic_mesh_idx;
    mesh_bits = 1u; // Only bone 0 (charred shell) visible
    swapped = true;
    return true;
}

void ScopedBurntShellSwap::restore() {
    if (!swapped) return;
    if (target) *target = saved;
    if (item_bits) *item_bits = saved_bits;
    target = nullptr;
    item_bits = nullptr;
    swapped = false;
}

// ---------------------------------------------------------------------------
// Exact Section 3 testctl `veh` command grammar parser
// ---------------------------------------------------------------------------
bool parse_veh_command(const char* args, VehCmd& out) {
    out = VehCmd{};
    if (!args) return false;
    while (*args && std::isspace(static_cast<unsigned char>(*args))) ++args;
    if (!*args) return false;

    // Extract subcommand verb
    char verb[32] = {};
    int vi = 0;
    while (*args && !std::isspace(static_cast<unsigned char>(*args)) && vi < 31) {
        verb[vi++] = static_cast<char>(std::tolower(static_cast<unsigned char>(*args++)));
    }
    verb[vi] = '\0';
    while (*args && std::isspace(static_cast<unsigned char>(*args))) ++args;

    if (std::strcmp(verb, "spawn") == 0) {
        char def_buf[32] = {};
        float x = 0, z = 0, y = 2560, yaw = 0;
        int room = 0;
        if (sscanf_s(args, "%31s %f %f %f %d %f", def_buf, static_cast<unsigned>(sizeof(def_buf)),
                     &x, &z, &y, &room, &yaw) != 6) return false;
        out.kind = VehCmdKind::Spawn;
        copy_str(out.def_id, def_buf);
        out.x_blk = x; out.z_blk = z; out.y_u = y; out.room = room; out.yaw_deg = yaw;
        return true;
    }
    if (std::strcmp(verb, "cash") == 0) {
        long long p = 0;
        if (sscanf_s(args, "%lld", &p) != 1 || p < 0 || p > 1000000000LL) return false;
        out.kind = VehCmdKind::Cash;
        out.pence = static_cast<int32_t>(p);
        return true;
    }
    if (std::strcmp(verb, "damage") == 0) {
        int id = -1;
        char part[32] = {};
        float amt = 0.0f;
        if (sscanf_s(args, "%d %31s %f", &id, part, static_cast<unsigned>(sizeof(part)), &amt) != 3 ||
            id <= 0 || amt < 0.0f) return false;
        out.kind = VehCmdKind::Damage;
        out.inst_id = id;
        copy_str(out.part_id, part);
        out.amount = amt;
        return true;
    }
    if (std::strcmp(verb, "burn") == 0) {
        int id = -1;
        if (sscanf_s(args, "%d", &id) != 1 || id <= 0) return false;
        out.kind = VehCmdKind::Burn;
        out.inst_id = id;
        return true;
    }
    if (std::strcmp(verb, "aim_shot") == 0) {
        int id = -1;
        char part[32] = {};
        if (sscanf_s(args, "%d %31s", &id, part, static_cast<unsigned>(sizeof(part))) != 2 || id <= 0) return false;
        out.kind = VehCmdKind::AimShot;
        out.inst_id = id;
        copy_str(out.part_id, part);
        return true;
    }
    if (std::strcmp(verb, "despawn") == 0) {
        int id = -1;
        if (sscanf_s(args, "%d", &id) != 1 || id <= 0) return false;
        out.kind = VehCmdKind::Despawn;
        out.inst_id = id;
        return true;
    }
    if (std::strcmp(verb, "drive") == 0) {
        int id = -1;
        char sc[128] = {};
        if (sscanf_s(args, "%d %127[^\r\n]", &id, sc, static_cast<unsigned>(sizeof(sc))) != 2 || id < 0) return false;     // 0: the one she drives
        out.kind = VehCmdKind::Drive;
        out.inst_id = id;
        copy_str(out.script, sc);
        return true;
    }
    if (std::strcmp(verb, "route") == 0) {
        int id = -1;
        float max_spd = 0.0f;
        int consumed = 0;
        if (sscanf_s(args, "%d %f%n", &id, &max_spd, &consumed) < 2 || id < 0 || max_spd <= 5.0f || max_spd > 900.0f) {
            return false;
        }
        const char* p = args + consumed;
        int cnt = 0;
        while (*p && cnt < VehicleInstance::kMaxRoutePoints) {
            while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
            if (!*p) break;
            float rx = 0.0f, rz = 0.0f;
            int step_n = 0;
            if (sscanf_s(p, "%f,%f%n", &rx, &rz, &step_n) < 2 || step_n <= 0) return false;
            out.route_x[cnt] = rx;
            out.route_z[cnt] = rz;
            ++cnt;
            p += step_n;
        }
        if (cnt <= 0) return false;
        out.kind = VehCmdKind::Route;
        out.inst_id = id;
        out.max_speed = max_spd;
        out.route_count = cnt;
        return true;
    }
    if (std::strcmp(verb, "bail") == 0) {
        out.kind = VehCmdKind::Bail;
        return true;
    }
    if (std::strcmp(verb, "exit") == 0) {
        out.kind = VehCmdKind::Exit;
        return true;
    }
    if (std::strcmp(verb, "pop") == 0) {
        out.kind = VehCmdKind::Pop;
        return true;
    }
    if (std::strcmp(verb, "state") == 0) {
        int id = -1;
        if (sscanf_s(args, "%d", &id) != 1 || id <= 0) return false;
        out.kind = VehCmdKind::State;
        out.inst_id = id;
        return true;
    }
    if (std::strcmp(verb, "garage") == 0) {
        char sub[24] = {};
        int consumed = 0;
        if (sscanf_s(args, "%23s%n", sub, static_cast<unsigned>(sizeof(sub)), &consumed) < 1) return false;
        for (char* c = sub; *c; ++c) *c = static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        const char* rest = args + consumed;
        out.kind = VehCmdKind::Garage;
        if (std::strcmp(sub, "state") == 0) {
            out.garage_op = VehGarageOp::State;
            return true;
        }
        if (std::strcmp(sub, "claim") == 0) {
            int id = -1, bay = -1;
            if (sscanf_s(rest, "%d %d", &id, &bay) != 2 || id <= 0 || bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Claim;
            out.inst_id = id;
            out.bay = bay;
            return true;
        }
        if (std::strcmp(sub, "release") == 0) {
            int bay = -1;
            if (sscanf_s(rest, "%d", &bay) != 1 || bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Release;
            out.bay = bay;
            return true;
        }
        if (std::strcmp(sub, "repair") == 0) {
            int bay = -1;
            if (sscanf_s(rest, "%d", &bay) != 1 || bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Repair;
            out.bay = bay;
            return true;
        }
        if (std::strcmp(sub, "cover") == 0) {
            int bay = -1;
            if (sscanf_s(rest, "%d", &bay) != 1 || bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Cover;
            out.bay = bay;
            return true;
        }
        if (std::strcmp(sub, "rebuild") == 0) {
            int bay = -1;
            if (sscanf_s(rest, "%d", &bay) != 1 || bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Rebuild;
            out.bay = bay;
            return true;
        }
        if (std::strcmp(sub, "upgrade") == 0) {
            int bay = -1;
            char slot_s[24] = {};
            if (sscanf_s(rest, "%d %23s", &bay, slot_s, static_cast<unsigned>(sizeof(slot_s))) != 2 ||
                bay < 0 || bay >= veh::kGarageBays) return false;
            out.garage_op = VehGarageOp::Upgrade;
            out.bay = bay;
            if (ieq(slot_s, "engine")) out.upgrade_slot = veh::UpgradeSlot::Engine;
            else if (ieq(slot_s, "brakes")) out.upgrade_slot = veh::UpgradeSlot::Brakes;
            else if (ieq(slot_s, "tyres_sport")) out.upgrade_slot = veh::UpgradeSlot::TyresSport;
            else if (ieq(slot_s, "tyres_offroad")) out.upgrade_slot = veh::UpgradeSlot::TyresOffroad;
            else if (ieq(slot_s, "susp_sport")) out.upgrade_slot = veh::UpgradeSlot::SuspensionSport;
            else if (ieq(slot_s, "susp_rally")) out.upgrade_slot = veh::UpgradeSlot::SuspensionRally;
            else if (ieq(slot_s, "armour")) out.upgrade_slot = veh::UpgradeSlot::Armour;
            else if (ieq(slot_s, "nitrous")) out.upgrade_slot = veh::UpgradeSlot::Nitrous;
            else return false;
            return true;
        }
        if (std::strcmp(sub, "trial") == 0) {
            int id = -1, idx = -1;
            if (sscanf_s(rest, "%d %d", &id, &idx) != 2 || id <= 0 || idx < 0 || idx >= veh::kMaxTrials) return false;
            out.garage_op = VehGarageOp::Trial;
            out.inst_id = id;
            out.trial_idx = idx;
            return true;
        }
        return false;
    }
    return false;
}

bool compute_route_input(VehicleInstance& inst, const veh::VehicleDef& def, veh::Input& out_in) {
    out_in = veh::Input{};
    if (!inst.route_active || inst.route_count <= 0 || inst.route_at >= inst.route_count) {
        inst.route_active = false;
        return false;
    }

    const veh::SimState& s = inst.sim;
    auto clampf = [](float v, float lo, float hi) -> float {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    };

    // Advance intermediate waypoints when reached or passed along current segment
    while (inst.route_at + 1 < inst.route_count) {
        const float wx = inst.route_x[inst.route_at];
        const float wz = inst.route_z[inst.route_at];
        const float dist = std::hypot(wx - s.x, wz - s.z);
        const float sx = wx - inst.route_seg_x0;
        const float sz = wz - inst.route_seg_z0;
        const float slen = std::hypot(sx, sz);
        const float proj = (slen > 1.0f) ? (((s.x - inst.route_seg_x0) * sx + (s.z - inst.route_seg_z0) * sz) / slen) : 0.0f;
        if (dist < 1750.0f || (slen > 256.0f && proj >= slen - 900.0f && dist < 3072.0f)) {
            inst.route_seg_x0 = wx;
            inst.route_seg_z0 = wz;
            ++inst.route_at;
        } else {
            break;
        }
    }

    const float wx = inst.route_x[inst.route_at];
    const float wz = inst.route_z[inst.route_at];
    const float dist = std::hypot(wx - s.x, wz - s.z);
    const bool is_last = (inst.route_at == inst.route_count - 1);

    // Final waypoint arrival: brake smoothly to rest
    if (is_last && dist < 1200.0f) {
        if (std::fabs(s.speed) <= 4.0f) {
            inst.route_active = false;
            return false;
        }
        out_in.gas = 0.0f;
        out_in.brake = (s.speed > 0.5f) ? 1.0f : 0.0f;
        ++inst.route_ticks;
        return true;
    }

    // Pure-pursuit lookahead point projected onto active polyline (converges smoothly onto road centerline)
    const float lookahead = clampf(1500.0f + std::fabs(s.speed) * 14.0f, 1500.0f, 5200.0f);
    float tx = wx, tz = wz;
    {
        const float sx = wx - inst.route_seg_x0;
        const float sz = wz - inst.route_seg_z0;
        const float slen = std::hypot(sx, sz);
        if (slen > 64.0f) {
            const float ux = sx / slen, uz = sz / slen;
            const float proj = clampf((s.x - inst.route_seg_x0) * ux + (s.z - inst.route_seg_z0) * uz, 0.0f, slen);
            const float adv = proj + lookahead;
            if (adv <= slen || is_last) {
                const float cadv = (adv <= slen) ? adv : slen;
                tx = inst.route_seg_x0 + ux * cadv;
                tz = inst.route_seg_z0 + uz * cadv;
            } else {
                const float rem = adv - slen;
                const float nx = inst.route_x[inst.route_at + 1] - wx;
                const float nz = inst.route_z[inst.route_at + 1] - wz;
                const float nlen = std::hypot(nx, nz);
                if (nlen > 64.0f) {
                    const float crem = (rem < nlen) ? rem : nlen;
                    tx = wx + (nx / nlen) * crem;
                    tz = wz + (nz / nlen) * crem;
                }
            }
        }
    }

    const float dx = tx - s.x;
    const float dz = tz - s.z;
    const float tdist = std::hypot(dx, dz);
    const float wb = clampf((def.body.front + def.body.rear) * 0.58f, 600.0f, 2200.0f);
    const float max_steer_rad = (std::max)(0.15f, clampf(def.handling.steer_deg, 1.0f, 75.0f) * (3.14159265f / 180.0f));

    float target_spd = clampf(inst.route_max_speed, 18.0f, def.handling.top_speed * (inst.occupied_by_player ? 1.0f : 0.85f));
    if (tdist > 32.0f) {
        const float want_yaw = std::atan2(dx, dz);
        const float err = veh::wrap_angle(want_yaw - s.yaw);
        const float kappa = (2.0f * std::sin(err)) / (std::max)(tdist, wb * 0.95f);
        float want_steer = std::atan(kappa * wb);
        if (std::fabs(err) > 0.65f) {
            want_steer = (err >= 0.0f) ? max_steer_rad : -max_steer_rad;
        }
        out_in.steer = clampf(want_steer / max_steer_rad, -1.0f, 1.0f);

        const float abs_k = std::fabs(kappa);
        if (abs_k > 1e-4f) {
            const float safe_lat = 4.2f * clampf(def.handling.grip, 0.25f, 3.0f);
            float v_curv = std::sqrt(safe_lat / abs_k);
            if (std::fabs(want_steer) > max_steer_rad * 0.60f) {
                v_curv = (std::min)(v_curv, clampf(def.handling.top_speed * 0.24f, 28.0f, 70.0f));
            }
            target_spd = (std::min)(target_spd, (std::max)(26.0f, v_curv));
        }
    }

    // Look ahead to upcoming corner angle so the car brakes BEFORE 90-degree turns
    if (!is_last) {
        const float sx0 = wx - inst.route_seg_x0;
        const float sz0 = wz - inst.route_seg_z0;
        const float sx1 = inst.route_x[inst.route_at + 1] - wx;
        const float sz1 = inst.route_z[inst.route_at + 1] - wz;
        const float l0 = std::hypot(sx0, sz0);
        const float l1 = std::hypot(sx1, sz1);
        if (l0 > 64.0f && l1 > 64.0f) {
            const float dot = clampf((sx0 * sx1 + sz0 * sz1) / (l0 * l1), -1.0f, 1.0f);
            const float turn_ang = std::acos(dot);
            if (turn_ang > 0.45f && dist < 14336.0f) {
                const float apex_spd = (turn_ang > 1.05f) ? 34.0f : 48.0f;
                const float blend = clampf((dist - 3584.0f) / 10752.0f, 0.0f, 1.0f);
                const float v_turn = apex_spd + blend * (target_spd - apex_spd);
                target_spd = (std::min)(target_spd, v_turn);
            }
        }
    } else if (dist < 12288.0f) {
        // Braking approach toward final destination
        const float v_stop = (std::max)(14.0f, std::sqrt(2.0f * 1.4f * dist));
        target_spd = (std::min)(target_spd, v_stop);
    }

    if (s.speed < target_spd - 2.0f) {
        out_in.gas = clampf((target_spd - s.speed) / 22.0f, 0.22f, 1.0f);
        out_in.brake = 0.0f;
    } else if (s.speed > target_spd + 5.0f) {
        out_in.gas = 0.0f;
        out_in.brake = clampf((s.speed - target_spd) / 28.0f, 0.20f, 0.95f);
    } else {
        out_in.gas = 0.20f;
        out_in.brake = 0.0f;
    }

    ++inst.route_ticks;
    return true;
}

// ---------------------------------------------------------------------------
// Car boarding/driving/exit pose planner, 32-bone HD meshtree FK, and activity HUD/beacon helpers
// ---------------------------------------------------------------------------
namespace {

float smoothstep01(float v, float a, float b) {
    const float span = (b - a > 1e-4f) ? (b - a) : 1.0f;
    float u = (v - a) / span;
    if (u < 0.0f) u = 0.0f;
    if (u > 1.0f) u = 1.0f;
    return u * u * (3.0f - 2.0f * u);
}

int16_t clamp_i16(int v) {
    if (v < -32767) return -32767;
    if (v > 32767) return 32767;
    return static_cast<int16_t>(v);
}

void rot_yxz_matrix(float rx, float ry, float rz, float m[9]) {
    // TR1 rotation matrix R = Ry(ry) * Rx(rx) * Rz(rz), matching rig_manifest.py & street_ragdoll.h.
    const float cx = std::cos(rx), sx = std::sin(rx);
    const float cy = std::cos(ry), sy = std::sin(ry);
    const float cz = std::cos(rz), sz = std::sin(rz);
    m[0] = cy * cz + sy * sx * sz;
    m[1] = -cy * sz + sy * sx * cz;
    m[2] = sy * cx;
    m[3] = cx * sz;
    m[4] = cx * cz;
    m[5] = -sx;
    m[6] = -sy * cz + cy * sx * sz;
    m[7] = sy * sz + cy * sx * cz;
    m[8] = cy * cx;
}

void mul3x3(const float a[9], const float b[9], float out[9]) {
    float r[9];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r[i * 3 + j] = a[i * 3 + 0] * b[0 * 3 + j] +
                           a[i * 3 + 1] * b[1 * 3 + j] +
                           a[i * 3 + 2] * b[2 * 3 + j];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

void mul3x3_vec(const float m[9], const float v[3], float out[3]) {
    const float x = m[0] * v[0] + m[1] * v[1] + m[2] * v[2];
    const float y = m[3] * v[0] + m[4] * v[1] + m[5] * v[2];
    const float z = m[6] * v[0] + m[7] * v[1] + m[8] * v[2];
    out[0] = x; out[1] = y; out[2] = z;
}

void mul3x3_transpose_a(const float a[9], const float b[9], float out[9]) {
    float r[9];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r[i * 3 + j] = a[0 * 3 + i] * b[0 * 3 + j] +
                           a[1 * 3 + i] * b[1 * 3 + j] +
                           a[2 * 3 + i] * b[2 * 3 + j];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

struct V3f {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    V3f operator+(const V3f& b) const { return {x + b.x, y + b.y, z + b.z}; }
    V3f operator-(const V3f& b) const { return {x - b.x, y - b.y, z - b.z}; }
    V3f operator*(float s) const { return {x * s, y * s, z * s}; }
};

float v3_dot(const V3f& a, const V3f& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3f   v3_cross(const V3f& a, const V3f& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float v3_len(const V3f& a) { return std::sqrt(v3_dot(a, a)); }
V3f   v3_unit(const V3f& a, const V3f& fallback = {0.0f, 1.0f, 0.0f}) {
    const float d = v3_len(a);
    return (d > 1e-5f) ? (a * (1.0f / d)) : fallback;
}
V3f   v3_lerp(const V3f& a, const V3f& b, float t) { return a * (1.0f - t) + b * t; }
V3f   m3_mul_v(const float m[9], const V3f& v) {
    return {m[0] * v.x + m[1] * v.y + m[2] * v.z,
            m[3] * v.x + m[4] * v.y + m[5] * v.z,
            m[6] * v.x + m[7] * v.y + m[8] * v.z};
}

uint32_t encode_tr1_mat(const float m[9]) {
    constexpr float kPiLocal = 3.14159265358979323846f;
    auto pack10 = [&](float a) -> uint32_t {
        return static_cast<uint32_t>(std::lround(a * (512.0f / kPiLocal))) & 1023u;
    };
    const float neg_sx = (m[5] < -1.0f) ? -1.0f : ((m[5] > 1.0f) ? 1.0f : m[5]);
    const float rx = std::asin(-neg_sx);
    float ry = 0.0f, rz = 0.0f;
    if (std::fabs(m[5]) > 0.999995f) {
        ry = std::atan2(-m[6], m[0]);
        rz = 0.0f;
    } else {
        ry = std::atan2(m[2], m[8]);
        rz = std::atan2(m[3], m[4]);
    }
    return (pack10(rx) << 20) | (pack10(ry) << 10) | pack10(rz);
}

void decode_tr1_mat(uint32_t w, float m[9]) {
    constexpr float kStep = 3.14159265358979323846f / 512.0f;
    const float rx = static_cast<float>((w >> 20) & 1023u) * kStep;
    const float ry = static_cast<float>((w >> 10) & 1023u) * kStep;
    const float rz = static_cast<float>(w & 1023u) * kStep;
    rot_yxz_matrix(rx, ry, rz, m);
}

// Build proper right-handed basis matrix with local +Y = y_dir and local +Z aligned to z_hint.
void limb_basis_from_yz(const V3f& y_dir, const V3f& z_hint, float out[9]) {
    const V3f y = v3_unit(y_dir, {0.0f, 1.0f, 0.0f});
    V3f z_proj = z_hint - y * v3_dot(z_hint, y);
    if (v3_len(z_proj) < 1e-4f) {
        const V3f alt = (std::fabs(y.z) < 0.8f) ? V3f{0.0f, 0.0f, 1.0f} : V3f{1.0f, 0.0f, 0.0f};
        z_proj = alt - y * v3_dot(alt, y);
    }
    const V3f z = v3_unit(z_proj, {0.0f, 0.0f, 1.0f});
    const V3f x = v3_unit(v3_cross(y, z), {1.0f, 0.0f, 0.0f});
    // Columns are x, y, z -> row-major m[row*3 + col]
    out[0] = x.x; out[1] = y.x; out[2] = z.x;
    out[3] = x.y; out[4] = y.y; out[5] = z.y;
    out[6] = x.z; out[7] = y.z; out[8] = z.z;
}

// Exact GYM.PHD Lara 15-joint skeleton (rig 0) parent indices and bone offsets.
constexpr int kLaraParents[15] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
constexpr float kLaraBoneOff[15][3] = {
    {  0.0f,    0.0f,   0.0f}, //  0: pelvis
    {-42.0f,   20.0f,   2.0f}, //  1: L hip
    {  9.0f,  185.0f,   3.0f}, //  2: L knee
    {  1.0f,  192.0f,  -8.0f}, //  3: L foot
    { 43.0f,   20.0f,   2.0f}, //  4: R hip
    {-10.0f,  185.0f,   2.0f}, //  5: R knee
    {  0.0f,  193.0f,  -2.0f}, //  6: R foot
    { -1.0f,  -49.0f,  11.0f}, //  7: torso
    { 59.0f, -142.0f, -12.0f}, //  8: R shoulder
    { 10.0f,   95.0f,  -2.0f}, //  9: R elbow
    {  1.0f,  101.0f,  -1.0f}, // 10: R hand
    {-57.0f, -143.0f, -12.0f}, // 11: L shoulder
    { -9.0f,   98.0f,  -2.0f}, // 12: L elbow
    { -1.0f,   99.0f,  -1.0f}, // 13: L hand
    {  2.0f, -198.0f, -23.0f}, // 14: head
};

// Analytic 2-bone limb IK solving world rotations for (j_upper, j_lower, j_end).
// z_sign = +1.0f for legs (knee bends toward +Z) and -1.0f for arms (elbow bends toward -Z).
void solve_limb_ik(const V3f& root_p, const V3f& target_p, const V3f& pole_hint,
                   int j_upper, int j_lower, int j_end, float z_sign,
                   const float end_rot_override[9],
                   float world_rot[15][9], V3f world_pos[15]) {
    const V3f b1{kLaraBoneOff[j_lower][0], kLaraBoneOff[j_lower][1], kLaraBoneOff[j_lower][2]};
    const V3f b2{kLaraBoneOff[j_end][0],   kLaraBoneOff[j_end][1],   kLaraBoneOff[j_end][2]};
    const float L1 = v3_len(b1);
    const float L2 = v3_len(b2);

    V3f d = target_p - root_p;
    float dist = v3_len(d);
    const float min_d = std::fabs(L1 - L2) + 8.0f;
    const float max_d = L1 + L2 - 4.0f;
    if (dist < 1e-4f) {
        d = {0.0f, min_d, 0.0f};
        dist = min_d;
    } else if (dist < min_d) {
        d = d * (min_d / dist);
        dist = min_d;
    } else if (dist > max_d) {
        d = d * (max_d / dist);
        dist = max_d;
    }

    const V3f dir = d * (1.0f / dist);
    V3f bend = pole_hint - dir * v3_dot(pole_hint, dir);
    if (v3_len(bend) < 1e-4f) {
        const V3f alt = (std::fabs(dir.z) < 0.8f) ? V3f{0.0f, 0.0f, z_sign} : V3f{0.0f, -z_sign, 0.0f};
        bend = alt - dir * v3_dot(alt, dir);
    }
    bend = v3_unit(bend, {0.0f, 0.0f, z_sign});

    float cos_a = (L1 * L1 + dist * dist - L2 * L2) / (2.0f * L1 * dist);
    if (cos_a < -1.0f) cos_a = -1.0f;
    if (cos_a >  1.0f) cos_a =  1.0f;
    const float sin_a = std::sqrt((std::max)(0.0f, 1.0f - cos_a * cos_a));

    const V3f mid_p = root_p + dir * (L1 * cos_a) + bend * (L1 * sin_a);
    const V3f end_p = root_p + d;
    const V3f z_hint = bend * z_sign;

    limb_basis_from_yz(mid_p - root_p, z_hint, world_rot[j_upper]);
    limb_basis_from_yz(end_p - mid_p,  z_hint, world_rot[j_lower]);
    if (end_rot_override) {
        std::memcpy(world_rot[j_end], end_rot_override, sizeof(float) * 9);
    } else {
        std::memcpy(world_rot[j_end], world_rot[j_lower], sizeof(float) * 9);
    }
    world_pos[j_upper] = root_p;
    world_pos[j_lower] = mid_p;
    world_pos[j_end]   = end_p;
}

V3f wheel_grip_point(const CarSeatRig& rig, int hand_side, float steer_rad) {
    const V3f ax = v3_unit({rig.wheel_ax, rig.wheel_ay, rig.wheel_az}, {0.0f, -0.45f, 0.89f});
    const V3f right = v3_unit(v3_cross({0.0f, -1.0f, 0.0f}, ax), {1.0f, 0.0f, 0.0f});
    const V3f up = v3_unit(v3_cross(ax, right), {0.0f, -1.0f, 0.0f});
    constexpr float kPiLocal = 3.14159265358979323846f;
    const float base = (hand_side < 0 ? kPiLocal : 0.0f) - steer_rad;
    const V3f center{rig.wheel_x, rig.wheel_y, rig.wheel_z};
    return center + (right * std::cos(base) + up * std::sin(base)) * rig.wheel_radius;
}

void pack_lara_world_to_frame(const V3f& pelvis_pos, const float world_rot[15][9], LaraRiderFrame& out) {
    out = LaraRiderFrame{};
    out.n = 15;
    out.root[0] = clamp_i16(static_cast<int>(std::lround(pelvis_pos.x)));
    out.root[1] = clamp_i16(static_cast<int>(std::lround(pelvis_pos.y)));
    out.root[2] = clamp_i16(static_cast<int>(std::lround(pelvis_pos.z)));
    out.rot[0] = encode_tr1_mat(world_rot[0]);
    for (int k = 1; k < 15; ++k) {
        float rel[9];
        mul3x3_transpose_a(world_rot[kLaraParents[k]], world_rot[k], rel);
        out.rot[k] = encode_tr1_mat(rel);
    }
    // Compute exact tight bounds from the encoded frame so TR1 culling never clips Lara
    LaraPoseEval ev{};
    eval_lara_frame_pose(out, ev);
    float lo[3] = {ev.joint[0][0], ev.joint[0][1], ev.joint[0][2]};
    float hi[3] = {ev.joint[0][0], ev.joint[0][1], ev.joint[0][2]};
    for (int k = 1; k < 15; ++k) {
        for (int a = 0; a < 3; ++a) {
            if (ev.joint[k][a] < lo[a]) lo[a] = ev.joint[k][a];
            if (ev.joint[k][a] > hi[a]) hi[a] = ev.joint[k][a];
        }
    }
    if (ev.head_crown_hd_y < lo[1]) lo[1] = ev.head_crown_hd_y;
    out.bounds[0] = clamp_i16(static_cast<int>(std::floor(lo[0])) - 110);
    out.bounds[1] = clamp_i16(static_cast<int>(std::ceil(hi[0]))  + 110);
    out.bounds[2] = clamp_i16(static_cast<int>(std::floor(lo[1])) - 40);
    out.bounds[3] = clamp_i16(static_cast<int>(std::ceil(hi[1]))  + 80);
    out.bounds[4] = clamp_i16(static_cast<int>(std::floor(lo[2])) - 110);
    out.bounds[5] = clamp_i16(static_cast<int>(std::ceil(hi[2]))  + 110);
}

} // namespace

const street::Rig& rider_contact_rig() {
    static const street::Rig rig=[] {
        street::Rig r{};
        r.n=15;
        for(int i=0;i<14;++i)r.joint[i]=uint8_t(i+(i>=7));
        for(int i=1;i<15;++i)r.bones[i]={int16_t(kLaraParents[i]),
            int16_t(kLaraBoneOff[i][0]),int16_t(kLaraBoneOff[i][1]),int16_t(kLaraBoneOff[i][2])};
        return r;
    }();
    return rig;
}

CarSeatRig car_seat_rig(int object_id, const veh::VehicleDef* def) {
    CarSeatRig r{};
    if (def && !std::strncmp(def->id, "km_", 3) && def->seat_count > 0) {   // laras_home/city/drive.py
        const veh::Vec3 p = def->seats[0].pos;
        const bool upright = p.y < -300.0f;
        r.seat_x = p.x; r.seat_y = p.y + 3.0f; r.seat_z = p.z;
        r.wheel_x = p.x; r.wheel_y = p.y - (upright ? 215.0f : 190.0f); r.wheel_z = p.z + 148.0f;
        r.wheel_ax = 0.0f; r.wheel_ay = upright ? -0.70f : -0.45f; r.wheel_az = upright ? 0.71f : 0.89f; r.wheel_radius = upright ? 88.0f : 64.0f;
        r.pedal_y = p.y + (upright ? 100.0f : 50.0f); r.pedal_z = p.z + 262.0f;
        r.entry_x = def->body.half_width + 167.0f; r.entry_z = p.z; r.sill_y = p.y + 80.0f;
        r.roof_outer_y = -def->body.height; r.roof_inner_y = -def->body.height + 24.0f; r.seat_cushion_y = p.y;
        r.pelvis_recline_deg = upright ? 5.0f : 8.0f; r.torso_recline_deg = upright ? 7.0f : 12.0f; r.head_pitch_deg = upright ? -8.0f : -14.0f;
        r.half_width = def->body.half_width; r.enter_ticks = 20;
        if (!std::strcmp(def->id, "km_tourer")) {                        // laras_home/city/tourer.py: no roof, a large thin wheel, in from the running board
            r.wheel_y = -456.6f; r.wheel_z = -195.3f; r.wheel_ay = -0.545f; r.wheel_az = 0.839f; r.wheel_radius = 88.5f;
            r.pedal_y = -198.0f; r.pedal_z = 3.5f;
            r.entry_z = -118.0f; r.sill_y = -202.0f;
            r.roof_outer_y = -1200.0f; r.roof_inner_y = -1176.0f;
            r.pelvis_recline_deg = 9.0f; r.torso_recline_deg = 12.0f; r.head_pitch_deg = -10.0f;
        }
        return r;
    }
    if (object_id == 139 || object_id == 137) {
        // Wendover 2000 & Westborough Hackney Cab (HD TRM roof_outer=-548.4, headliner=-529, seat cushion=-165)
        r.seat_x = 156.0f; r.seat_y = -162.0f; r.seat_z = 52.0f;
        r.wheel_x = 160.0f; r.wheel_y = -355.0f; r.wheel_z = 195.0f;
        r.wheel_ax = 0.0f; r.wheel_ay = -0.45f; r.wheel_az = 0.89f; r.wheel_radius = 64.0f;
        r.pedal_y = -118.0f; r.pedal_z = 320.0f;
        r.entry_x = 525.0f; r.entry_z = 45.0f; r.sill_y = -85.0f;
        r.roof_outer_y = -548.4f; r.roof_inner_y = -529.0f; r.seat_cushion_y = -165.0f;
        r.pelvis_recline_deg = 8.0f; r.torso_recline_deg = 12.0f; r.head_pitch_deg = -14.0f;
        r.half_width = 358.0f; r.enter_ticks = 20;
        return r;
    }
    if (object_id == 119) {
        // Aldwych GT / Special (HD TRM roof_outer=-555.0, inner=-526.3, low sports bucket seat=-150)
        r.seat_x = 172.0f; r.seat_y = -152.0f; r.seat_z = -32.0f;
        r.wheel_x = 172.0f; r.wheel_y = -335.0f; r.wheel_z = 110.0f;
        r.wheel_ax = 0.0f; r.wheel_ay = -0.34f; r.wheel_az = 0.94f; r.wheel_radius = 70.0f;
        r.pedal_y = -125.0f; r.pedal_z = 248.0f;
        r.entry_x = 590.0f; r.entry_z = -35.0f; r.sill_y = -70.0f;
        r.roof_outer_y = -555.0f; r.roof_inner_y = -526.3f; r.seat_cushion_y = -150.0f;
        r.pelvis_recline_deg = 10.0f; r.torso_recline_deg = 14.0f; r.head_pitch_deg = -18.0f;
        r.half_width = 428.0f; r.enter_ticks = 20;
        return r;
    }
    if (object_id == 140) {
        // Moorland 90 (HD TRM roof_outer=-894.8, inner=-865.0, upright 4x4 seat cushion=-315)
        r.seat_x = 180.0f; r.seat_y = -345.0f; r.seat_z = 12.0f;
        r.wheel_x = 180.0f; r.wheel_y = -565.0f; r.wheel_z = 165.0f;
        r.wheel_ax = 0.0f; r.wheel_ay = -0.58f; r.wheel_az = 0.81f; r.wheel_radius = 72.0f;
        r.pedal_y = -235.0f; r.pedal_z = 245.0f;
        r.entry_x = 595.0f; r.entry_z = 30.0f; r.sill_y = -185.0f;
        r.roof_outer_y = -894.8f; r.roof_inner_y = -865.0f; r.seat_cushion_y = -315.0f;
        r.pelvis_recline_deg = 5.0f; r.torso_recline_deg = 7.0f; r.head_pitch_deg = -8.0f;
        r.half_width = 432.0f; r.enter_ticks = 20;
        return r;
    }
    if (def) {
        const float hw = (def->body.half_width > 120.0f) ? def->body.half_width : 380.0f;
        const float rh = (def->body.height > 400.0f) ? def->body.height : 560.0f;
        r.half_width = hw;
        r.roof_outer_y = -rh;
        r.roof_inner_y = -(rh - 24.0f);
        r.seat_x = (def->seat_count > 0 && std::fabs(def->seats[0].pos.x) > 10.0f) ? def->seats[0].pos.x : (hw * 0.44f);
        r.seat_y = (std::max)(-(rh - 385.0f), -350.0f);
        r.seat_z = (def->seat_count > 0) ? def->seats[0].pos.z : 20.0f;
        r.seat_cushion_y = r.seat_y;
        r.wheel_x = r.seat_x;
        r.wheel_y = r.seat_y - 195.0f;
        r.wheel_z = r.seat_z + 150.0f;
        r.pedal_y = r.seat_y + 45.0f;
        r.pedal_z = r.seat_z + 255.0f;
        r.entry_x = hw + 165.0f;
        r.entry_z = r.seat_z;
        r.enter_ticks = 20;
    }
    return r;
}

float door_open_curve(float frame_f, int enter_total) {
    const int tot = (enter_total > 12) ? enter_total : 20;
    // Open cleanly over frames 0..4, hold 1.0 while Lara climbs inside (4..tot-6),
    // then close smoothly over the final 6 frames while she is seated in the cabin.
    const float open_up = smoothstep01(frame_f, 0.0f, 4.0f);
    const float close_dn = 1.0f - smoothstep01(frame_f, static_cast<float>(tot - 6), static_cast<float>(tot));
    return open_up * close_dn;
}

void shift_packed_frame_root(int16_t bounds[6], int16_t root[3], int16_t dx, int16_t dy, int16_t dz) {
    if (!bounds || !root) return;
    bounds[0] = clamp_i16(static_cast<int>(bounds[0]) + dx);
    bounds[1] = clamp_i16(static_cast<int>(bounds[1]) + dx);
    bounds[2] = clamp_i16(static_cast<int>(bounds[2]) + dy);
    bounds[3] = clamp_i16(static_cast<int>(bounds[3]) + dy);
    bounds[4] = clamp_i16(static_cast<int>(bounds[4]) + dz);
    bounds[5] = clamp_i16(static_cast<int>(bounds[5]) + dz);
    root[0]   = clamp_i16(static_cast<int>(root[0]) + dx);
    root[1]   = clamp_i16(static_cast<int>(root[1]) + dy);
    root[2]   = clamp_i16(static_cast<int>(root[2]) + dz);
}

bool eval_lara_frame_pose(const LaraRiderFrame& frame, LaraPoseEval& out) {
    out = LaraPoseEval{};
    if (frame.n != 15) return false;
    float wrot[15][9]{};
    V3f   wpos[15]{};
    wpos[0] = {static_cast<float>(frame.root[0]),
               static_cast<float>(frame.root[1]),
               static_cast<float>(frame.root[2])};
    decode_tr1_mat(frame.rot[0], wrot[0]);
    for (int k = 1; k < 15; ++k) {
        const int p = kLaraParents[k];
        float loc[9];
        decode_tr1_mat(frame.rot[k], loc);
        const V3f off{kLaraBoneOff[k][0], kLaraBoneOff[k][1], kLaraBoneOff[k][2]};
        wpos[k] = wpos[p] + m3_mul_v(wrot[p], off);
        mul3x3(wrot[p], loc, wrot[k]);
    }
    for (int k = 0; k < 15; ++k) {
        out.joint[k][0] = wpos[k].x;
        out.joint[k][1] = wpos[k].y;
        out.joint[k][2] = wpos[k].z;
    }
    const V3f crown_cl = wpos[14] + m3_mul_v(wrot[14], {0.0f, -89.0f, 0.0f});
    const V3f crown_hd = wpos[14] + m3_mul_v(wrot[14], {0.0f, -118.0f, 0.0f});
    out.head_crown_cl_y = crown_cl.y;
    out.head_crown_hd_y = crown_hd.y;
    return true;
}

void car_local_to_world(float car_x, float car_y, float car_z, float yaw, float pitch, float roll,
                        float lx, float ly, float lz, float& wx, float& wy, float& wz) {
    float r[9];
    rot_yxz_matrix(pitch, yaw, roll, r);
    const float loc[3] = {lx, ly, lz};
    float w[3];
    mul3x3_vec(r, loc, w);
    wx = car_x + w[0];
    wy = car_y + w[1];
    wz = car_z + w[2];
}

void world_to_car_local(float car_x, float car_y, float car_z, float yaw, float pitch, float roll,
                        float wx, float wy, float wz, float& lx, float& ly, float& lz) {
    float r[9];
    rot_yxz_matrix(pitch, yaw, roll, r);
    const float dx = wx - car_x;
    const float dy = wy - car_y;
    const float dz = wz - car_z;
    // Multiply by R^T (inverse of orthogonal rotation matrix)
    lx = r[0] * dx + r[3] * dy + r[6] * dz;
    ly = r[1] * dx + r[4] * dy + r[7] * dz;
    lz = r[2] * dx + r[5] * dy + r[8] * dz;
}

void compute_lara_seat_offset(float lara_x, float lara_y, float lara_z,
                              float lara_yaw, float lara_pitch, float lara_roll,
                              int16_t root_x, int16_t root_y, int16_t root_z,
                              float car_x, float car_y, float car_z,
                              float car_yaw, float car_pitch, float car_roll,
                              const CarSeatRig& rig,
                              float out_seat_w[3], float out_off_car[3]) {
    float swx = 0.0f, swy = 0.0f, swz = 0.0f;
    car_local_to_world(car_x, car_y, car_z, car_yaw, car_pitch, car_roll,
                       rig.seat_x, rig.seat_y, rig.seat_z, swx, swy, swz);
    if (out_seat_w) {
        out_seat_w[0] = swx;
        out_seat_w[1] = swy;
        out_seat_w[2] = swz;
    }
    float pwx = 0.0f, pwy = 0.0f, pwz = 0.0f;
    car_local_to_world(lara_x, lara_y, lara_z, lara_yaw, lara_pitch, lara_roll,
                       static_cast<float>(root_x), static_cast<float>(root_y), static_cast<float>(root_z),
                       pwx, pwy, pwz);
    float pcx = 0.0f, pcy = 0.0f, pcz = 0.0f;
    world_to_car_local(car_x, car_y, car_z, car_yaw, car_pitch, car_roll,
                       pwx, pwy, pwz, pcx, pcy, pcz);
    if (out_off_car) {
        out_off_car[0] = pcx - rig.seat_x;
        out_off_car[1] = pcy - rig.seat_y;
        out_off_car[2] = pcz - rig.seat_z;
    }
}

bool solve_car_walk_frame_local(float walk_phase_rad, float car_lx, float car_lz, float rel_yaw_rad,
                                LaraRiderFrame& out) {
    constexpr float kDeg = 3.14159265358979323846f / 180.0f;
    const float s = std::sin(walk_phase_rad);
    const float bob = std::fabs(std::cos(walk_phase_rad)) * 10.0f;
    const V3f pelvis_l{0.0f, -434.0f - bob, 0.0f};

    float wrot_l[15][9]{};
    V3f   wpos_l[15]{};
    wpos_l[0] = pelvis_l;
    rot_yxz_matrix(-4.0f * kDeg, s * 6.0f * kDeg, -s * 3.0f * kDeg, wrot_l[0]);
    float r_loc[9];
    rot_yxz_matrix(-3.0f * kDeg, -s * 8.0f * kDeg, s * 2.0f * kDeg, r_loc);
    mul3x3(wrot_l[0], r_loc, wrot_l[7]);
    rot_yxz_matrix(4.0f * kDeg, s * 2.0f * kDeg, 0.0f, r_loc);
    mul3x3(wrot_l[7], r_loc, wrot_l[14]);
    wpos_l[7]  = wpos_l[0] + m3_mul_v(wrot_l[0], {kLaraBoneOff[7][0], kLaraBoneOff[7][1], kLaraBoneOff[7][2]});
    wpos_l[14] = wpos_l[7] + m3_mul_v(wrot_l[7], {kLaraBoneOff[14][0], kLaraBoneOff[14][1], kLaraBoneOff[14][2]});

    // Legs swinging smoothly in opposite phase
    const V3f l_hip = wpos_l[0] + m3_mul_v(wrot_l[0], {kLaraBoneOff[1][0], kLaraBoneOff[1][1], kLaraBoneOff[1][2]});
    const V3f r_hip = wpos_l[0] + m3_mul_v(wrot_l[0], {kLaraBoneOff[4][0], kLaraBoneOff[4][1], kLaraBoneOff[4][2]});
    const float l_lift = (std::max)(0.0f, s) * 42.0f;
    const float r_lift = (std::max)(0.0f, -s) * 42.0f;
    const V3f l_foot{-44.0f, -42.0f - l_lift, s * 135.0f};
    const V3f r_foot{ 44.0f, -42.0f - r_lift, -s * 135.0f};
    float foot_id[9];
    rot_yxz_matrix(0.0f, 0.0f, 0.0f, foot_id);
    solve_limb_ik(l_hip, l_foot, {-0.1f, -0.25f, 1.0f}, 1, 2, 3, 1.0f, foot_id, wrot_l, wpos_l);
    solve_limb_ik(r_hip, r_foot, { 0.1f, -0.25f, 1.0f}, 4, 5, 6, 1.0f, foot_id, wrot_l, wpos_l);

    // Arms counter-swinging naturally
    const V3f r_sh = wpos_l[7] + m3_mul_v(wrot_l[7], {kLaraBoneOff[8][0],  kLaraBoneOff[8][1],  kLaraBoneOff[8][2]});
    const V3f l_sh = wpos_l[7] + m3_mul_v(wrot_l[7], {kLaraBoneOff[11][0], kLaraBoneOff[11][1], kLaraBoneOff[11][2]});
    const V3f r_hand{r_sh.x + 18.0f, r_sh.y + 180.0f, r_sh.z + s * 65.0f};
    const V3f l_hand{l_sh.x - 18.0f, l_sh.y + 180.0f, l_sh.z - s * 65.0f};
    solve_limb_ik(r_sh, r_hand, { 0.35f, 0.35f, -0.85f}, 8,  9, 10, -1.0f, nullptr, wrot_l, wpos_l);
    solve_limb_ik(l_sh, l_hand, {-0.35f, 0.35f, -0.85f}, 11, 12, 13, -1.0f, nullptr, wrot_l, wpos_l);

    // Transform into car-local space (root at (car_lx, pelvis_l.y, car_lz), rotated by rel_yaw_rad)
    float ry_m[9];
    rot_yxz_matrix(0.0f, rel_yaw_rad, 0.0f, ry_m);
    float wrot[15][9]{};
    for (int k = 0; k < 15; ++k) mul3x3(ry_m, wrot_l[k], wrot[k]);
    pack_lara_world_to_frame({car_lx, pelvis_l.y, car_lz}, wrot, out);
    return true;
}

bool solve_car_walk_frame(float walk_phase_rad, LaraRiderFrame& out) {
    return solve_car_walk_frame_local(walk_phase_rad, 0.0f, 0.0f, 0.0f, out);
}

bool solve_car_rider_frame(const CarSeatRig& rig, int enter_side, CarRiderPhase phase,
                           float frame_f, float steer, LaraRiderFrame& out) {
    constexpr float kDeg = 3.14159265358979323846f / 180.0f;
    const float s = (enter_side < 0) ? -1.0f : 1.0f;
    const float tot = static_cast<float>((rig.enter_ticks > 12) ? rig.enter_ticks : 20);
    const float f_clamped = (frame_f < 0.0f) ? 0.0f : ((frame_f > tot) ? tot : frame_f);
    const float st = (steer < -1.0f) ? -1.0f : ((steer > 1.0f) ? 1.0f : steer);

    const V3f seat_pelvis{rig.seat_x + ((phase == CarRiderPhase::Drive) ? st * 4.0f : 0.0f),
                          rig.seat_y, rig.seat_z};
    const V3f stand_pelvis{s * rig.entry_x, -439.0f, rig.entry_z};
    const V3f pedal_l{rig.seat_x - 46.0f, rig.pedal_y, rig.pedal_z};
    const V3f pedal_r{rig.seat_x + 46.0f, rig.pedal_y, rig.pedal_z};
    const float steer_rad = (phase == CarRiderPhase::Drive) ? (st * 48.0f * kDeg) : 0.0f;
    const V3f grip_l = wheel_grip_point(rig, -1, steer_rad);
    const V3f grip_r = wheel_grip_point(rig,  1, steer_rad);

    // Standing feet facing inward toward the car side (yaw = -s * 90 deg):
    const V3f stand_foot_l{s * rig.entry_x, -42.0f, rig.entry_z - s * 44.0f};
    const V3f stand_foot_r{s * rig.entry_x, -42.0f, rig.entry_z + s * 44.0f};

    V3f pelvis = seat_pelvis;
    float pel_pitch = rig.pelvis_recline_deg;
    float pel_yaw   = 0.0f;
    float pel_roll  = 0.0f;
    float tor_pitch = rig.torso_recline_deg;
    float tor_yaw   = 0.0f;
    float tor_roll  = (phase == CarRiderPhase::Drive) ? (st * 4.0f) : 0.0f;
    float hd_pitch  = rig.head_pitch_deg;
    float hd_yaw    = (phase == CarRiderPhase::Drive) ? (st * 10.0f) : 0.0f;

    V3f foot_l = pedal_l;
    V3f foot_r = pedal_r;
    V3f hand_l = grip_l;
    V3f hand_r = grip_r;
    float foot_in_l = 1.0f, foot_in_r = 1.0f;
    float hand_w_l  = 1.0f, hand_w_r  = 1.0f;

    if (phase != CarRiderPhase::Drive) {
        // Phase timeline over [0..tot] (20 ticks default):
        //   [0 .. 4]    : Stand upright beside door, pull handle as door swings 0 -> 1.
        //   [3 .. tot-6]: Step leading foot into footwell, glide smoothly sideways into seat while
        //                 ducking torso cleanly under roof rail (NO outside squat, NO wide splits).
        //   [tot-6..tot]: Seated inside cabin on driver seat while door closes 1 -> 0.
        const float door_end = 4.0f;
        const float seat_end = tot - 6.0f;
        const float c = smoothstep01(f_clamped, 3.0f, seat_end); // 0 outside -> 1 seated inside
        const float duck = std::sin(3.14159265f * smoothstep01(c, 0.06f, 0.84f));
        const float turn = smoothstep01(c, 0.14f, 0.80f);

        if (enter_side > 0) {
            // Right (driver) door entry: x_move leads slightly ahead of y_drop so she NEVER squats outside!
            const float x_move = smoothstep01(c, 0.00f, 0.86f);
            const float y_drop = smoothstep01(c, 0.10f, 0.86f);
            pelvis.x = stand_pelvis.x * (1.0f - x_move) + seat_pelvis.x * x_move;
            pelvis.y = stand_pelvis.y * (1.0f - y_drop) + (seat_pelvis.y + 16.0f * duck) * y_drop;
            pelvis.z = stand_pelvis.z * (1.0f - x_move) + seat_pelvis.z * x_move - 18.0f * duck;

            pel_yaw   = -90.0f * (1.0f - turn);
            pel_pitch = rig.pelvis_recline_deg * smoothstep01(c, 0.60f, 1.0f) - 16.0f * duck;
            tor_pitch = rig.torso_recline_deg  * smoothstep01(c, 0.65f, 1.0f) - 46.0f * duck;
            tor_roll  = -10.0f * duck;
            hd_pitch  = rig.head_pitch_deg     * smoothstep01(c, 0.65f, 1.0f) - 10.0f * duck;
            hd_yaw    = -10.0f * duck;

            // Near/leading leg (left leg from right door) steps into footwell first;
            // trailing (right) leg tracks smoothly right behind pelvis over the sill.
            foot_in_l = smoothstep01(c, 0.00f, 0.50f);
            foot_in_r = smoothstep01(c, 0.24f, 0.86f);
            const float arc_l = std::sin(3.14159265f * foot_in_l);
            const float arc_r = std::sin(3.14159265f * foot_in_r);
            foot_l = v3_lerp(stand_foot_l, pedal_l, foot_in_l) + V3f{0.0f, -65.0f * arc_l, 0.0f};
            const V3f step_r{rig.half_width + 95.0f, -42.0f, rig.entry_z + 10.0f};
            const float pre_r = smoothstep01(c, 0.06f, 0.28f);
            const V3f r_base = v3_lerp(stand_foot_r, step_r, pre_r);
            foot_r = v3_lerp(r_base, pedal_r, foot_in_r) + V3f{0.0f, -65.0f * arc_r, 0.0f};
        } else {
            // Left (passenger) door entry: glide into passenger seat (-seat_x) with synchronized drop & duck,
            // then slide smoothly across to RHD driver seat (+seat_x) strictly below roofline.
            const float in_cab = smoothstep01(c, 0.00f, 0.56f);
            const float y_drop = smoothstep01(c, 0.08f, 0.56f);
            const float slide  = smoothstep01(c, 0.50f, 0.96f);
            const V3f pass_seat{-rig.seat_x, rig.seat_y, rig.seat_z};
            const V3f mid_p = v3_lerp(stand_pelvis, pass_seat, in_cab);
            pelvis.x = mid_p.x * (1.0f - slide) + seat_pelvis.x * slide;
            pelvis.y = stand_pelvis.y * (1.0f - y_drop) + (seat_pelvis.y + 16.0f * duck) * y_drop;
            pelvis.z = mid_p.z * (1.0f - slide) + seat_pelvis.z * slide - 16.0f * duck;

            pel_yaw   = 90.0f * (1.0f - smoothstep01(c, 0.12f, 0.56f));
            pel_pitch = rig.pelvis_recline_deg * smoothstep01(c, 0.70f, 1.0f) - 16.0f * duck;
            tor_pitch = rig.torso_recline_deg  * smoothstep01(c, 0.75f, 1.0f) - 46.0f * duck;
            tor_roll  = 10.0f * duck;
            hd_pitch  = rig.head_pitch_deg     * smoothstep01(c, 0.75f, 1.0f) - 10.0f * duck;
            hd_yaw    = 10.0f * duck;

            const V3f pass_fl{-rig.seat_x - 40.0f, rig.pedal_y, rig.pedal_z - 15.0f};
            const V3f pass_fr{-rig.seat_x + 40.0f, rig.pedal_y, rig.pedal_z - 15.0f};
            foot_in_r = smoothstep01(c, 0.00f, 0.44f);
            foot_in_l = smoothstep01(c, 0.18f, 0.64f);
            const V3f step_l{-(rig.half_width + 95.0f), -42.0f, rig.entry_z + 10.0f};
            const V3f l_base = v3_lerp(stand_foot_l, step_l, smoothstep01(c, 0.06f, 0.26f));
            const V3f fr_in = v3_lerp(stand_foot_r, pass_fr, foot_in_r) + V3f{0.0f, -65.0f * std::sin(3.14159265f * foot_in_r), 0.0f};
            const V3f fl_in = v3_lerp(l_base,       pass_fl, foot_in_l) + V3f{0.0f, -65.0f * std::sin(3.14159265f * foot_in_l), 0.0f};
            foot_r = v3_lerp(fr_in, pedal_r, slide);
            foot_l = v3_lerp(fl_in, pedal_l, slide);
        }

        hand_w_l = smoothstep01(c, 0.56f, 0.96f);
        hand_w_r = smoothstep01(c, 0.56f, 0.96f);
        const float reach_door = std::sin(3.14159265f * smoothstep01(f_clamped, 0.0f, door_end));
        const V3f handle_pos{s * (rig.half_width + 15.0f), rig.sill_y - 215.0f, rig.entry_z - 35.0f};
        if (enter_side > 0) {
            hand_l = v3_lerp(handle_pos, grip_l, hand_w_l);
            if (reach_door < 0.01f && hand_w_l < 0.01f) hand_w_l = -1.0f;
        } else {
            hand_r = v3_lerp(handle_pos, grip_r, hand_w_r);
            if (reach_door < 0.01f && hand_w_r < 0.01f) hand_w_r = -1.0f;
        }
        if (reach_door > 0.01f) {
            if (enter_side > 0) {
                hand_l = v3_lerp({pelvis.x - 35.0f, pelvis.y + 40.0f, pelvis.z - 55.0f}, handle_pos, reach_door);
                hand_w_l = 1.0f;
            } else {
                hand_r = v3_lerp({pelvis.x + 35.0f, pelvis.y + 40.0f, pelvis.z - 55.0f}, handle_pos, reach_door);
                hand_w_r = 1.0f;
            }
        }
    }

    float wrot[15][9]{};
    V3f   wpos[15]{};
    wpos[0] = pelvis;
    rot_yxz_matrix(pel_pitch * kDeg, pel_yaw * kDeg, pel_roll * kDeg, wrot[0]);

    float r_loc[9];
    rot_yxz_matrix(tor_pitch * kDeg, tor_yaw * kDeg, tor_roll * kDeg, r_loc);
    mul3x3(wrot[0], r_loc, wrot[7]);

    rot_yxz_matrix(hd_pitch * kDeg, hd_yaw * kDeg, 0.0f, r_loc);
    mul3x3(wrot[7], r_loc, wrot[14]);

    wpos[7]  = wpos[0] + m3_mul_v(wrot[0], {kLaraBoneOff[7][0],  kLaraBoneOff[7][1],  kLaraBoneOff[7][2]});
    wpos[14] = wpos[7] + m3_mul_v(wrot[7], {kLaraBoneOff[14][0], kLaraBoneOff[14][1], kLaraBoneOff[14][2]});

    // Guarantee HD hair crown strictly clears outer roof once pelvis crosses into cabin footprint
    if (phase != CarRiderPhase::Drive && std::fabs(pelvis.x) < rig.half_width + 15.0f) {
        const V3f crown_hd = wpos[14] + m3_mul_v(wrot[14], {0.0f, -118.0f, 0.0f});
        const float roof_limit = rig.roof_outer_y + 14.0f;
        if (crown_hd.y < roof_limit) {
            const float push_dn = roof_limit - crown_hd.y;
            pelvis.y += push_dn;
            wpos[0].y += push_dn;
            wpos[7].y += push_dn;
            wpos[14].y += push_dn;
        }
    }

    // Solve both legs with forward-facing knee poles rotated by pelvis yaw
    const V3f fwd_p = m3_mul_v(wrot[0], {0.0f, 0.0f, 1.0f});
    const V3f rgt_p = m3_mul_v(wrot[0], {1.0f, 0.0f, 0.0f});
    const V3f l_hip = wpos[0] + m3_mul_v(wrot[0], {kLaraBoneOff[1][0], kLaraBoneOff[1][1], kLaraBoneOff[1][2]});
    const V3f r_hip = wpos[0] + m3_mul_v(wrot[0], {kLaraBoneOff[4][0], kLaraBoneOff[4][1], kLaraBoneOff[4][2]});
    const V3f knee_pole_l = fwd_p * 0.72f + V3f{0.0f, -0.68f, 0.0f} - rgt_p * 0.14f;
    const V3f knee_pole_r = fwd_p * 0.72f + V3f{0.0f, -0.68f, 0.0f} + rgt_p * 0.14f;
    float foot_rot_l[9], foot_rot_r[9];
    rot_yxz_matrix(-14.0f * foot_in_l * kDeg, pel_yaw * (1.0f - foot_in_l) * kDeg, 0.0f, foot_rot_l);
    rot_yxz_matrix(-14.0f * foot_in_r * kDeg, pel_yaw * (1.0f - foot_in_r) * kDeg, 0.0f, foot_rot_r);
    solve_limb_ik(l_hip, foot_l, knee_pole_l, 1, 2, 3, 1.0f, foot_rot_l, wrot, wpos);
    solve_limb_ik(r_hip, foot_r, knee_pole_r, 4, 5, 6, 1.0f, foot_rot_r, wrot, wpos);

    // Solve both arms: blend between relaxed standing hang and steering wheel / door handle targets
    const V3f r_sh = wpos[7] + m3_mul_v(wrot[7], {kLaraBoneOff[8][0],  kLaraBoneOff[8][1],  kLaraBoneOff[8][2]});
    const V3f l_sh = wpos[7] + m3_mul_v(wrot[7], {kLaraBoneOff[11][0], kLaraBoneOff[11][1], kLaraBoneOff[11][2]});
    const V3f r_hang = r_sh + m3_mul_v(wrot[7], {20.0f, 182.0f, 12.0f});
    const V3f l_hang = l_sh + m3_mul_v(wrot[7], {-20.0f, 182.0f, 12.0f});
    const V3f r_tgt = (hand_w_r >= 0.0f) ? v3_lerp(r_hang, hand_r, hand_w_r) : r_hang;
    const V3f l_tgt = (hand_w_l >= 0.0f) ? v3_lerp(l_hang, hand_l, hand_w_l) : l_hang;
    const V3f elbow_pole_r = m3_mul_v(wrot[7], { 0.55f, 0.65f, -0.52f});
    const V3f elbow_pole_l = m3_mul_v(wrot[7], {-0.55f, 0.65f, -0.52f});
    solve_limb_ik(r_sh, r_tgt, elbow_pole_r, 8,  9, 10, -1.0f, nullptr, wrot, wpos);
    solve_limb_ik(l_sh, l_tgt, elbow_pole_l, 11, 12, 13, -1.0f, nullptr, wrot, wpos);

    pack_lara_world_to_frame(pelvis, wrot, out);
    return true;
}

CarRiderPlan select_car_rider_plan(int object_id, const veh::SeatDef* seat, int enter_side,
                                   CarRiderPhase phase, int frame_idx, bool has_mot_clips) {
    CarRiderPlan plan{};
    const int side = (enter_side < 0) ? -1 : 1;
    const bool is_wendover_or_cab = (object_id == 139 || object_id == 137);
    const bool is_aldwych         = (object_id == 119);
    const bool is_moorland        = (object_id == 140);

    if ((is_aldwych || is_wendover_or_cab) && has_mot_clips) {
        plan.use_mot_clip = true;
        plan.enter_total  = 28;
        plan.pdp_anim     = (seat && seat->anim_drive >= 0) ? seat->anim_drive : 1225;
        if (phase == CarRiderPhase::Drive) {
            copy_str(plan.clip_name, "aldwych.steer");
        } else {
            copy_str(plan.clip_name, (side < 0) ? "aldwych.enter.left" : "aldwych.enter.right");
        }
        if (is_wendover_or_cab) {
            const CarSeatRig rig = car_seat_rig(object_id);
            float sit = 1.0f;
            if (phase != CarRiderPhase::Drive) {
                const float t = static_cast<float>((std::max)(0, (std::min)(27, frame_idx))) / 27.0f;
                sit = smoothstep01(t, 0.15f, 0.80f);
            }
            const float dx1 = rig.seat_x - 175.0f;
            const float dy1 = rig.seat_y - (-270.0f);
            const float dz1 = rig.seat_z - (-15.0f);
            plan.root_dx = clamp_i16(static_cast<int>(std::lround(dx1 * sit)));
            plan.root_dy = clamp_i16(static_cast<int>(std::lround(dy1 * sit)));
            plan.root_dz = clamp_i16(static_cast<int>(std::lround(dz1 * sit)));
        }
        return plan;
    }

    if (is_moorland) {
        plan.enter_total = 28;
        if (phase == CarRiderPhase::Drive) {
            plan.use_mot_clip = false;
            plan.pdp_anim = (seat && seat->anim_drive >= 0) ? seat->anim_drive : 1215;
        } else if (side < 0 && has_mot_clips) {
            plan.use_mot_clip = true;
            copy_str(plan.clip_name, (seat && seat->clip_enter_l[0]) ? seat->clip_enter_l : "moorland.enter.left");
            plan.pdp_anim = 1215;
        } else {
            plan.use_mot_clip = false;
            plan.pdp_anim = (seat && seat->anim_enter_r >= 0) ? seat->anim_enter_r : 1214;
        }
        return plan;
    }

    // Generic fallback from VehicleDef::SeatDef (bus, custom data-only vehicles, or missing GYM.MOT)
    plan.enter_total = 28;
    if (phase == CarRiderPhase::Drive) {
        if (has_mot_clips && seat && seat->clip_drive[0]) {
            plan.use_mot_clip = true;
            copy_str(plan.clip_name, seat->clip_drive);
        }
        plan.pdp_anim = (seat && seat->anim_drive >= 0) ? seat->anim_drive : 1215;
    } else {
        const char* clip = seat ? ((side < 0) ? seat->clip_enter_l : seat->clip_enter_r) : "";
        const int   anim = seat ? ((side < 0) ? seat->anim_enter_l : seat->anim_enter_r) : -1;
        if (has_mot_clips && clip[0]) {
            plan.use_mot_clip = true;
            copy_str(plan.clip_name, clip);
        }
        plan.pdp_anim = (anim >= 0) ? anim : ((seat && seat->anim_drive >= 0) ? seat->anim_drive : 1215);
    }
    return plan;
}

bool compute_vehicle_skin_matrices(float* out_matrices, int nmeshes, const int32_t* tree_words,
                                   uint32_t mesh_bits,
                                   const float local_rot[][3], const float local_trans[][3]) {
    if (!out_matrices || !tree_words || nmeshes < 2 || nmeshes > veh::kMaxBones) return false;

    // Extract bone 0 world-minus-camera transform M_0 = [R_0 | t_0]
    const float R0[9] = {
        out_matrices[0], out_matrices[1], out_matrices[2],
        out_matrices[4], out_matrices[5], out_matrices[6],
        out_matrices[8], out_matrices[9], out_matrices[10]
    };
    const float t0[3] = {out_matrices[3], out_matrices[7], out_matrices[11]};

    // Pass 1: derive exact bind-pose pivots piv[0..n-1] from TR1 meshtree stack traversal
    float piv[veh::kMaxBones][3]{};
    float piv_stack[veh::kMaxBones][3]{};
    int sp = 0;
    float cur_p[3] = {0.0f, 0.0f, 0.0f};
    for (int k = 1; k < nmeshes; ++k) {
        const int32_t fl = tree_words[(k - 1) * 4 + 0];
        const float dx = static_cast<float>(tree_words[(k - 1) * 4 + 1]);
        const float dy = static_cast<float>(tree_words[(k - 1) * 4 + 2]);
        const float dz = static_cast<float>(tree_words[(k - 1) * 4 + 3]);
        if ((fl & 1) && sp > 0) {
            --sp;
            cur_p[0] = piv_stack[sp][0];
            cur_p[1] = piv_stack[sp][1];
            cur_p[2] = piv_stack[sp][2];
        }
        if ((fl & 2) && sp < veh::kMaxBones) {
            piv_stack[sp][0] = cur_p[0];
            piv_stack[sp][1] = cur_p[1];
            piv_stack[sp][2] = cur_p[2];
            ++sp;
        }
        cur_p[0] += dx;
        cur_p[1] += dy;
        cur_p[2] += dz;
        piv[k][0] = cur_p[0];
        piv[k][1] = cur_p[1];
        piv[k][2] = cur_p[2];
    }

    // Pass 2: replay meshtree with posed rotations/translations in chassis space, then compose with M_0
    struct NodeState {
        float pos[3];
        float rot[9];
    };
    NodeState stack[veh::kMaxBones]{};
    sp = 0;
    NodeState cur{};
    cur.pos[0] = cur.pos[1] = cur.pos[2] = 0.0f;
    cur.rot[0] = cur.rot[4] = cur.rot[8] = 1.0f;

    for (int k = 1; k < nmeshes; ++k) {
        const int32_t fl = tree_words[(k - 1) * 4 + 0];
        const float off[3] = {
            static_cast<float>(tree_words[(k - 1) * 4 + 1]) + (local_trans ? local_trans[k][0] : 0.0f),
            static_cast<float>(tree_words[(k - 1) * 4 + 2]) + (local_trans ? local_trans[k][1] : 0.0f),
            static_cast<float>(tree_words[(k - 1) * 4 + 3]) + (local_trans ? local_trans[k][2] : 0.0f)
        };
        if ((fl & 1) && sp > 0) {
            cur = stack[--sp];
        }
        if ((fl & 2) && sp < veh::kMaxBones) {
            stack[sp++] = cur;
        }

        float delta[3];
        mul3x3_vec(cur.rot, off, delta);
        cur.pos[0] += delta[0];
        cur.pos[1] += delta[1];
        cur.pos[2] += delta[2];

        const float rx = local_rot ? local_rot[k][0] : 0.0f;
        const float ry = local_rot ? local_rot[k][1] : 0.0f;
        const float rz = local_rot ? local_rot[k][2] : 0.0f;
        if (std::fabs(rx) > 1e-6f || std::fabs(ry) > 1e-6f || std::fabs(rz) > 1e-6f) {
            float rloc[9];
            rot_yxz_matrix(rx, ry, rz, rloc);
            mul3x3(cur.rot, rloc, cur.rot);
        }

        float* dst = out_matrices + k * 12;
        if (((mesh_bits >> k) & 1u) == 0u) {
            // Detached / shattered bone: collapse cleanly onto its posed joint origin
            float wpos[3];
            mul3x3_vec(R0, cur.pos, wpos);
            dst[0] = dst[1] = dst[2]  = 0.0f; dst[3]  = t0[0] + wpos[0];
            dst[4] = dst[5] = dst[6]  = 0.0f; dst[7]  = t0[1] + wpos[1];
            dst[8] = dst[9] = dst[10] = 0.0f; dst[11] = t0[2] + wpos[2];
        } else {
            // Bind-pose TRM skin matrix: S_k = M_0 * [cur.rot | cur.pos - cur.rot * piv[k]]
            float rskin[9];
            mul3x3(R0, cur.rot, rskin);
            float rpiv[3];
            mul3x3_vec(cur.rot, piv[k], rpiv);
            const float cshift[3] = {
                cur.pos[0] - rpiv[0],
                cur.pos[1] - rpiv[1],
                cur.pos[2] - rpiv[2]
            };
            float wshift[3];
            mul3x3_vec(R0, cshift, wshift);
            dst[0] = rskin[0]; dst[1] = rskin[1]; dst[2]  = rskin[2]; dst[3]  = t0[0] + wshift[0];
            dst[4] = rskin[3]; dst[5] = rskin[4]; dst[6]  = rskin[5]; dst[7]  = t0[1] + wshift[1];
            dst[8] = rskin[6]; dst[9] = rskin[7]; dst[10] = rskin[8]; dst[11] = t0[2] + wshift[2];
        }
    }
    return true;
}

void stabilize_vehicle_step(veh::SimState& s, const veh::VehicleDef& def, veh::WorldQuery& world,
                            float prev_x, float prev_y, float prev_z) {
    constexpr float kPiLocal = 3.14159265358979323846f;
    // 1. Cap horizontal velocity to a physically believable envelope (prevents catapult / wall tunneling)
    const float max_v = (std::max)(60.0f, def.handling.top_speed * 1.35f);
    const float hspd = std::hypot(s.vx, s.vz);
    if (hspd > max_v) {
        const float sc = max_v / hspd;
        s.vx *= sc;
        s.vz *= sc;
        const float max_rev = (std::max)(20.0f, def.handling.reverse_speed * 1.35f);
        if (s.speed > max_v) s.speed = max_v;
        if (s.speed < -max_rev) s.speed = -max_rev;
    }

    // 2. Floor/wall containment guard: never leave vehicle center inside NO_HEIGHT wall/void
    //    or plunge > 1200 u in a single tick (impossible at max vy = 160 u/t).
    const veh::GroundSample cg = world.at(s.x, s.y, s.z);
    if (cg.wall || (s.y > prev_y + 1200.0f)) {
        s.x = prev_x;
        s.y = prev_y;
        s.z = prev_z;
        s.vx *= -0.15f;
        s.vz *= -0.15f;
        s.vy = 0.0f;
        s.speed = s.vx * std::sin(s.yaw) + s.vz * std::cos(s.yaw);
        return;
    }

    // 3. Grounded attitude & ride-height stabilization: prevents positive-feedback pitch/roll
    //    lift when wheels unload under hard acceleration or sharp cornering, and keeps all four
    //    wheels planted on road ramps (e.g. room 199 14-deg climb), while preserving real jumps,
    //    hops, and blast impulses (upward vy relative to the road slope > 24 u/t).
    int grounded_cnt = 0;
    for (int w = 0; w < 4; ++w) if (s.wheel_ground[w]) ++grounded_cnt;
    const bool overturned = (std::fabs(s.roll) > 1.2f || std::fabs(s.pitch) > 1.2f);
    if (!overturned && !s.submerged && s.vy <= 45.0f) {
        const float sn = std::sin(s.yaw), cs = std::cos(s.yaw);
        const float fz = (def.wheel_count >= 2) ? def.wheels[0].pos.z : (def.body.front * 0.63f);
        const float rz = (def.wheel_count >= 4) ? def.wheels[2].pos.z : -(def.body.rear * 0.63f);
        const float wb = (std::max)(260.0f, fz - rz);
        const float hw = (def.wheel_count >= 2) ? (std::max)(180.0f, std::fabs(def.wheels[0].pos.x))
                                                : (std::max)(180.0f, def.body.half_width * 0.80f);
        const veh::GroundSample gf = world.at(s.x + sn * fz, s.y, s.z + cs * fz);
        const veh::GroundSample gr = world.at(s.x + sn * rz, s.y, s.z + cs * rz);
        const veh::GroundSample gl = world.at(s.x - cs * hw, s.y, s.z + sn * hw);
        const veh::GroundSample gx = world.at(s.x + cs * hw, s.y, s.z - sn * hw);
        const float yf = gf.wall ? cg.floor : gf.floor;
        const float yr = gr.wall ? cg.floor : gr.floor;
        const float yl = gl.wall ? cg.floor : gl.floor;
        const float yx = gx.wall ? cg.floor : gx.floor;
        // The solver samples horizontal axle offsets and projects their
        // heights with sin(pitch). Using atan here flattens a 1:2 ramp
        // enough to lift the driven axle every tick.
        const float grade = (yr - yf) / wb;
        const bool road = def.archetype == veh::Archetype::Car && !gf.wall && !gr.wall &&
                          std::fabs(grade) <= .8f;
        const float mid_floor = road ? yf + fz*grade : 0.5f * (yf + yr);
        const float slope = std::atan2(yr - yf, wb);
        const float true_terr_pitch = road ? std::asin(grade) : slope;
        const float expected_slope_vy = -s.speed * std::sin(slope);
        const bool jump_launch = (s.vy < expected_slope_vy - 24.0f);
        const float max_lift = (std::max)(18.0f, def.handling.susp_travel * 0.35f);
        const bool was_on_floor = (std::fabs(prev_y - mid_floor) <= max_lift + 64.0f);
        const bool near_floor   = (std::fabs(s.y - mid_floor) <= 180.0f);

        if (!jump_launch && (grounded_cnt >= 1 || (def.wheel_count > 2 && was_on_floor && near_floor))) {
            const float max_dyn_pitch = ((def.handling.pitch_deg > 1.0f ? def.handling.pitch_deg : 4.0f) * kPiLocal / 180.0f) * 1.15f;
            if (def.wheel_count > 2 && std::fabs(true_terr_pitch) > 0.04f) {
                // Blend chassis pitch toward steep road ramps so driven rear wheels never unload into mid-air.
                s.pitch += (true_terr_pitch - s.pitch) * 0.50f;
                const float slope_tol = (std::min)(max_dyn_pitch, 0.025f);
                if (s.pitch < true_terr_pitch - slope_tol) s.pitch = true_terr_pitch - slope_tol;
                if (s.pitch > true_terr_pitch + slope_tol) s.pitch = true_terr_pitch + slope_tol;
            } else {
                const float lo_p = true_terr_pitch - max_dyn_pitch;
                const float hi_p = true_terr_pitch + max_dyn_pitch;
                if (s.pitch < lo_p) s.pitch = lo_p;
                if (s.pitch > hi_p) s.pitch = hi_p;
            }

            if (def.wheel_count > 2) {
                const float true_terr_roll = std::atan2(yx - yl, 2.0f * hw);
                const float max_dyn_roll = ((def.handling.roll_deg > 1.0f ? def.handling.roll_deg : 4.0f) * kPiLocal / 180.0f) * 1.15f;
                const float lo_r = true_terr_roll - max_dyn_roll;
                const float hi_r = true_terr_roll + max_dyn_roll;
                if (s.roll < lo_r) s.roll = lo_r;
                if (s.roll > hi_r) s.roll = hi_r;
            }

            if (s.y < mid_floor - max_lift || s.y > mid_floor + max_lift) {
                s.y = mid_floor;
                // Uphill travel is already applied by the tyre samples.
                // Do not add it a second time as a vertical impulse.
                s.vy = road && s.road_valid && expected_slope_vy < 0.f ? 0.f : expected_slope_vy;
                const float travel = (std::max)(12.0f, (std::min)(1000.0f, def.handling.susp_travel));
                const float stiff  = (std::max)(0.05f, (std::min)(5.0f, def.handling.susp_stiff));
                const float comp_eq = (std::min)(6.0f / stiff, travel * 0.45f);
                const int nw = (def.wheel_count > 0 && def.wheel_count <= 4) ? def.wheel_count : 4;
                for (int w = 0; w < nw; ++w) {
                    s.wheel_ground[w] = true;
                    s.wheel_comp[w] = comp_eq;
                }
            }
        }
    }
}

bool format_activity_hud(const veh::ActivityState& st, char* out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    out[0] = '\0';
    if (!st.active) return false;

    const int tenths = static_cast<int>((st.elapsed_ticks * 10) / 30);
    const int mins   = tenths / 600;
    const int secs   = (tenths / 10) % 60;
    const int frac   = tenths % 10;

    const int cp_cur = (st.next_cp < st.bound_def.checkpoint_count) ? (st.next_cp + 1) : st.bound_def.checkpoint_count;
    const int cp_tot = st.bound_def.checkpoint_count;
    const int gold_s = (st.bound_def.gold_ticks > 0) ? ((st.bound_def.gold_ticks + 15) / 30) : 0;

    if (gold_s > 0) {
        std::snprintf(out, out_cap, "%s   CP %d/%d   %d:%02d.%d   Gold %d:%02d",
                      st.bound_def.name[0] ? st.bound_def.name : "Activity",
                      cp_cur, cp_tot, mins, secs, frac, gold_s / 60, gold_s % 60);
    } else {
        std::snprintf(out, out_cap, "%s   CP %d/%d   %d:%02d.%d",
                      st.bound_def.name[0] ? st.bound_def.name : "Activity",
                      cp_cur, cp_tot, mins, secs, frac);
    }
    return true;
}

namespace {
// The built-in runs by id (vehicle_garage.cpp kBuiltInActivities).
void clock_text(int ticks, wchar_t (&buf)[24]) {
    const int tenths = ticks > 0 ? ticks / 3 : 0;
    swprintf_s(buf, L"%d:%02d.%d", tenths / 600, tenths / 10 % 60, tenths % 10);
}
}  // namespace

const wchar_t* activity_name(const veh::ActivityDef& def, bool korean, wchar_t (&buf)[96]) {
    static const wchar_t* const ko[] = {
        L"A37, \uc800\ud0dd \ubb38\uc5d0\uc11c \ud0b9\uc2a4\ubbf8\uc5b4\uae4c\uc9c0", L"\ubaa8\ub798\ud1b1\uc5d0\uc11c \ub4f1\ub300\uae4c\uc9c0 \uc9c8\uc8fc",
        L"\uc800\ud0dd, \ud574\uc548, \uc0b0\uae38 \ub300\uc9c8\uc8fc", L"\ubc29\uc557\uac04 \ubc00\uac00\ub8e8, \uc0b4\uc0b4 \ub2e4\ub8f0 \uac83",
        L"\ud53c\ud540 \ud3f4\ub4dc \uc0ac\uacfc\uc8fc \ubc30\ub2ec", L"\uad50\ud68c\uc5d0\uc11c \ubaa8\ub798\ud1b1\uae4c\uc9c0", L"\ub4f1\ub300\uc5d0\uc11c \uc800\ud0dd \uc815\ubb38\uae4c\uc9c0"};
    if (korean && def.id >= 0 && def.id < int(sizeof(ko) / sizeof(ko[0]))) return ko[def.id];
    swprintf_s(buf, L"%hs", def.name[0] ? def.name : "Activity");
    return buf;
}

bool activity_line(const veh::ActivityState& st, bool korean, wchar_t* out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    out[0] = 0;
    if (!st.active) return false;
    const auto& def = st.bound_def;
    wchar_t name[96], now[24], gold[24];
    clock_text(st.elapsed_ticks, now);
    clock_text(def.gold_ticks, gold);
    const int cp = st.next_cp < def.checkpoint_count ? st.next_cp + 1 : def.checkpoint_count;
    if (def.gold_ticks > 0)
        _snwprintf_s(out, out_cap, _TRUNCATE, korean ? L"%s   \uc9c0\uc810 %d/%d   %s   \uae08\uba54\ub2ec %s" : L"%s   CP %d/%d   %s   Gold %s",
                     activity_name(def, korean, name), cp, def.checkpoint_count, now, gold);
    else
        _snwprintf_s(out, out_cap, _TRUNCATE, korean ? L"%s   \uc9c0\uc810 %d/%d   %s" : L"%s   CP %d/%d   %s",
                     activity_name(def, korean, name), cp, def.checkpoint_count, now);
    return true;
}

bool activity_result_line(const veh::ActivityDef& def, int medal, int ticks, int best_ticks, int pence, bool korean,
                          wchar_t* out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    wchar_t name[96], time[24];
    clock_text(ticks, time);
    const wchar_t* const title = activity_name(def, korean, name);
    if (medal <= 0) {
        _snwprintf_s(out, out_cap, _TRUNCATE, korean ? L"%s   \uc2dc\uac04 \ucd08\uacfc" : L"%s   Out of time", title);
        return true;
    }
    static const wchar_t* const en_medal[] = {L"Bronze", L"Silver", L"Gold"};
    static const wchar_t* const ko_medal[] = {L"\ub3d9\uba54\ub2ec", L"\uc740\uba54\ub2ec", L"\uae08\uba54\ub2ec"};
    const bool trial = def.kind == veh::ActivityKind::TimeTrial;
    const wchar_t* const done = !trial ? (korean ? L"\uc644\ub8cc" : L"Delivered")
                                       : (korean ? ko_medal : en_medal)[(medal > 3 ? 3 : medal) - 1];
    const wchar_t* const record = trial && best_ticks > 0 && ticks < best_ticks ? (korean ? L"   \uc2e0\uae30\ub85d!" : L"   Best yet!") : L"";
    _snwprintf_s(out, out_cap, _TRUNCATE, L"%s   %s   %s   +\u00a3%d%s", title, done, time, pence / 100, record);
    return true;
}

int emit_checkpoint_beacon_billboards(const veh::ActivityState& st, uint32_t tick,
                                      FxBillboard* out, int max_out, float ground_y) {
    if (!st.active || !out || max_out <= 0) return 0;
    if (st.next_cp < 0 || st.next_cp >= st.bound_def.checkpoint_count) return 0;

    const auto& cp = st.bound_def.points[st.next_cp];
    const float cx = cp.x_blk * 1024.0f;
    const float cy = ground_y;
    const float cz = cp.z_blk * 1024.0f;
    const float pulse = 0.85f + 0.15f * std::sin(static_cast<float>(tick) * 0.22f);
    const float phase = static_cast<float>(tick) * 0.08f;

    int n = 0;
    // Tall glowing amber-gold vertical beacon column visible from down the street (6 stacked orbs)
    for (int k = 0; k < 6 && n < max_out; ++k) {
        FxBillboard& b = out[n++];
        b.x = cx;
        b.y = cy - 190.0f - static_cast<float>(k) * 195.0f;
        b.z = cz;
        b.size = (185.0f - static_cast<float>(k) * 14.0f) * pulse;
        b.r = 1.0f;
        b.g = 0.78f - static_cast<float>(k) * 0.05f;
        b.b = 0.18f;
        b.a = 0.86f - static_cast<float>(k) * 0.08f;
        b.rot = phase + static_cast<float>(k) * 0.5f;
        b.kind = FxSpriteKind::Flame;
    }

    // 4 rotating perimeter flare markers defining the checkpoint gate width
    const float rad_u = cp.radius_blk * 1024.0f;
    const float ring_r = (rad_u > 160.0f && rad_u < 460.0f) ? rad_u : 360.0f;
    for (int j = 0; j < 4 && n < max_out; ++j) {
        const float ang = phase + static_cast<float>(j) * 1.5707963f;
        FxBillboard& b = out[n++];
        b.x = cx + std::cos(ang) * ring_r;
        b.y = cy - 120.0f;
        b.z = cz + std::sin(ang) * ring_r;
        b.size = 110.0f * pulse;
        b.r = 1.0f;
        b.g = 0.88f;
        b.b = 0.32f;
        b.a = 0.82f;
        b.rot = -ang;
        b.kind = FxSpriteKind::Spark;
    }
    return n;
}

// ---------------------------------------------------------------------------
// Kimodo / animtool named car clips (MOT1 + motions.json / clip_events.json)
// ---------------------------------------------------------------------------
namespace {

struct Quat4f {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
};

Quat4f mat3_to_quat(const float m[9]) {
    Quat4f q{};
    const float tr = m[0] + m[4] + m[8];
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m[7] - m[5]) / s;
        q.y = (m[2] - m[6]) / s;
        q.z = (m[3] - m[1]) / s;
    } else if (m[0] > m[4] && m[0] > m[8]) {
        const float s = std::sqrt((std::max)(1e-12f, 1.0f + m[0] - m[4] - m[8])) * 2.0f;
        q.w = (m[7] - m[5]) / s;
        q.x = 0.25f * s;
        q.y = (m[1] + m[3]) / s;
        q.z = (m[2] + m[6]) / s;
    } else if (m[4] > m[8]) {
        const float s = std::sqrt((std::max)(1e-12f, 1.0f + m[4] - m[0] - m[8])) * 2.0f;
        q.w = (m[2] - m[6]) / s;
        q.x = (m[1] + m[3]) / s;
        q.y = 0.25f * s;
        q.z = (m[5] + m[7]) / s;
    } else {
        const float s = std::sqrt((std::max)(1e-12f, 1.0f + m[8] - m[0] - m[4])) * 2.0f;
        q.w = (m[3] - m[1]) / s;
        q.x = (m[2] + m[6]) / s;
        q.y = (m[5] + m[7]) / s;
        q.z = 0.25f * s;
    }
    const float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len > 1e-6f) { q.x /= len; q.y /= len; q.z /= len; q.w /= len; }
    else { q = Quat4f{}; }
    return q;
}

void quat_to_mat3(const Quat4f& q, float m[9]) {
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    m[0] = 1.0f - 2.0f * (yy + zz); m[1] = 2.0f * (xy - wz);        m[2] = 2.0f * (xz + wy);
    m[3] = 2.0f * (xy + wz);        m[4] = 1.0f - 2.0f * (xx + zz); m[5] = 2.0f * (yz - wx);
    m[6] = 2.0f * (xz - wy);        m[7] = 2.0f * (yz + wx);        m[8] = 1.0f - 2.0f * (xx + yy);
}

Quat4f quat_slerp(Quat4f a, Quat4f b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0.0f) {
        d = -d;
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    }
    if (d > 0.9995f) {
        Quat4f r{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
        const float len = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
        if (len > 1e-6f) { r.x /= len; r.y /= len; r.z /= len; r.w /= len; }
        return r;
    }
    if (d > 1.0f) d = 1.0f;
    const float th = std::acos(d);
    const float sn = std::sin(th);
    const float wa = std::sin((1.0f - t) * th) / sn;
    const float wb = std::sin(t * th) / sn;
    return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}

// Minimal recursive JSON scanner for `car_clips.motions.json` and `clip_events.json`
struct JsonScan {
    const char* s = nullptr;
    size_t      n = 0;
    size_t      p = 0;

    void ws() {
        while (p < n && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n')) ++p;
    }
    bool peek(char c) { ws(); return p < n && s[p] == c; }
    bool consume(char c) { ws(); if (p < n && s[p] == c) { ++p; return true; } return false; }

    bool parse_string(std::string& out) {
        ws();
        if (p >= n || s[p] != '"') return false;
        ++p;
        out.clear();
        while (p < n) {
            const char c = s[p++];
            if (c == '"') return true;
            if (c == '\\' && p < n) {
                const char e = s[p++];
                if (e == '"' || e == '\\' || e == '/') out.push_back(e);
                else if (e == 'n') out.push_back('\n');
                else if (e == 'r') out.push_back('\r');
                else if (e == 't') out.push_back('\t');
                else out.push_back(e);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parse_number(double& out) {
        ws();
        if (p >= n) return false;
        const size_t start = p;
        if (s[p] == '-') ++p;
        bool digits = false;
        while (p < n && s[p] >= '0' && s[p] <= '9') { ++p; digits = true; }
        if (p < n && s[p] == '.') {
            ++p;
            while (p < n && s[p] >= '0' && s[p] <= '9') { ++p; digits = true; }
        }
        if (p < n && (s[p] == 'e' || s[p] == 'E')) {
            ++p;
            if (p < n && (s[p] == '+' || s[p] == '-')) ++p;
            while (p < n && s[p] >= '0' && s[p] <= '9') ++p;
        }
        if (!digits) return false;
        char buf[64];
        const size_t len = (std::min)(sizeof(buf) - 1, p - start);
        std::memcpy(buf, s + start, len);
        buf[len] = '\0';
        out = std::strtod(buf, nullptr);
        return true;
    }

    bool skip_value(int depth = 0) {
        if (depth > 32) return false;
        ws();
        if (p >= n) return false;
        const char c = s[p];
        if (c == '"') { std::string tmp; return parse_string(tmp); }
        if (c == '{') {
            ++p;
            if (consume('}')) return true;
            while (p < n) {
                std::string k;
                if (!parse_string(k) || !consume(':') || !skip_value(depth + 1)) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (c == '[') {
            ++p;
            if (consume(']')) return true;
            while (p < n) {
                if (!skip_value(depth + 1)) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (c == '-' || (c >= '0' && c <= '9')) { double v = 0.0; return parse_number(v); }
        if (p + 4 <= n && std::memcmp(s + p, "true", 4) == 0)  { p += 4; return true; }
        if (p + 5 <= n && std::memcmp(s + p, "false", 5) == 0) { p += 5; return true; }
        if (p + 4 <= n && std::memcmp(s + p, "null", 4) == 0)  { p += 4; return true; }
        return false;
    }

    bool parse_events_array(CarDoorEventTiming& timing) {
        if (!consume('[')) return false;
        if (consume(']')) return true;
        while (p < n) {
            if (!consume('{')) return false;
            double ev_frame = -1.0;
            std::string ev_type, ev_door;
            if (!consume('}')) {
                while (p < n) {
                    std::string k;
                    if (!parse_string(k) || !consume(':')) return false;
                    if (k == "frame") {
                        if (!parse_number(ev_frame)) return false;
                    } else if (k == "type") {
                        if (!parse_string(ev_type)) return false;
                    } else if (k == "door") {
                        if (!parse_string(ev_door)) return false;
                    } else {
                        if (!skip_value()) return false;
                    }
                    if (consume('}')) break;
                    if (!consume(',')) return false;
                }
            }
            if (ev_frame >= 0.0) {
                if (ev_type == "door_open_start")       { timing.open_start  = static_cast<float>(ev_frame); timing.has_events = true; }
                else if (ev_type == "door_open_full")   { timing.open_full   = static_cast<float>(ev_frame); timing.has_events = true; }
                else if (ev_type == "door_close_start") { timing.close_start = static_cast<float>(ev_frame); timing.has_events = true; }
                else if (ev_type == "door_close_done")  { timing.close_done  = static_cast<float>(ev_frame); timing.has_events = true; }
                if (!ev_door.empty() && !timing.door_id[0]) {
                    copy_str(timing.door_id, ev_door.c_str());
                }
            }
            if (consume(']')) return true;
            if (!consume(',')) return false;
        }
        return false;
    }

    bool parse_clip_object(CarDoorEventTiming& timing, bool& ok_rig) {
        if (!consume('{')) return false;
        if (consume('}')) return true;
        while (p < n) {
            std::string k;
            if (!parse_string(k) || !consume(':')) return false;
            if (k == "rig") {
                double rv = 0.0;
                if (!parse_number(rv)) return false;
                if (static_cast<int>(std::lround(rv)) != 0) ok_rig = false;
            } else if (k == "events") {
                if (!parse_events_array(timing)) return false;
            } else if (k == "door_events") {
                bool sub_rig = true;
                if (!parse_clip_object(timing, sub_rig)) return false;
            } else if (k == "door_bone") {
                std::string db;
                if (!parse_string(db)) return false;
                if (!db.empty() && !timing.door_id[0]) copy_str(timing.door_id, db.c_str());
            } else if (k == "door_open_frame") {
                double v = -1.0;
                if (!parse_number(v)) return false;
                if (v >= 0.0 && timing.open_start < 0.0f) { timing.open_start = static_cast<float>(v); timing.has_events = true; }
            } else if (k == "door_full_open_frame") {
                double v = -1.0;
                if (!parse_number(v)) return false;
                if (v >= 0.0 && timing.open_full < 0.0f) { timing.open_full = static_cast<float>(v); timing.has_events = true; }
            } else if (k == "door_close_start_frame") {
                double v = -1.0;
                if (!parse_number(v)) return false;
                if (v >= 0.0 && timing.close_start < 0.0f) { timing.close_start = static_cast<float>(v); timing.has_events = true; }
            } else if (k == "door_close_frame") {
                double v = -1.0;
                if (!parse_number(v)) return false;
                if (v >= 0.0 && timing.close_done < 0.0f) { timing.close_done = static_cast<float>(v); timing.has_events = true; }
            } else {
                if (!skip_value()) return false;
            }
            if (consume('}')) return true;
            if (!consume(',')) return false;
        }
        return false;
    }

    bool parse_clip_map(std::map<std::string, CarDoorEventTiming>& out) {
        if (!consume('{')) return false;
        if (consume('}')) return true;
        while (p < n) {
            std::string key;
            if (!parse_string(key) || !consume(':')) return false;
            if (key == "clips" && peek('{')) {
                if (!parse_clip_map(out)) return false;
            } else if (peek('[')) {
                // motions.json format: "car.<...>": [ { "rig": 0, ..., "events": [...] } ]
                if (!consume('[')) return false;
                if (!consume(']')) {
                    while (p < n) {
                        CarDoorEventTiming timing{};
                        bool ok_rig = true;
                        if (!parse_clip_object(timing, ok_rig)) return false;
                        if (ok_rig && timing.has_events) out[key] = timing;
                        if (consume(']')) break;
                        if (!consume(',')) return false;
                    }
                }
            } else if (peek('{')) {
                // clip_events.json format: "car.<...>": { ..., "door_events": { ... } }
                CarDoorEventTiming timing{};
                bool ok_rig = true;
                if (!parse_clip_object(timing, ok_rig)) return false;
                if (ok_rig && timing.has_events) out[key] = timing;
            } else {
                if (!skip_value()) return false;
            }
            if (consume('}')) return true;
            if (!consume(',')) return false;
        }
        return false;
    }
};

} // namespace

void CarClipBank::clear() {
    clips_.clear();
    pending_events_.clear();
}

size_t CarClipBank::event_track_count() const {
    size_t n = 0;
    for (const auto& kv : clips_) {
        if (kv.second.door.has_events) ++n;
    }
    return n;
}

bool CarClipBank::insert_clip(const char* name, int contact, bool loop, const LaraRiderFrame* frames, int count) {
    if (!name || !name[0] || !frames || count <= 0 || count > 4096) return false;
    CarMotClip clip{};
    copy_str(clip.name, name);
    clip.contact = contact;
    clip.loop = loop;
    clip.frames.assign(frames, frames + count);
    auto ev_it = pending_events_.find(clip.name);
    if (ev_it != pending_events_.end()) clip.door = ev_it->second;
    clips_[clip.name] = std::move(clip);
    return true;
}

bool CarClipBank::load_mot_bytes(const uint8_t* data, size_t len) {
    if (!data || len < 12) return false;
    uint32_t h[3]{};
    std::memcpy(h, data, 12);
    if (h[0] != 0x31544F4Du || h[2] == 0u || h[2] > 16384u) return false;

    std::map<std::string, CarMotClip> parsed;
    size_t off = 12;
    unsigned total = 0;
    for (uint32_t j = 0; j < h[2]; ++j) {
        struct MotRecord {
            char     name[48];
            uint16_t rig, n, count;
            int16_t  contact;
            uint32_t loop;
        } r{};
        static_assert(sizeof(MotRecord) == 60, "MOT1 record must be 60 bytes");
        if (off + sizeof(r) > len) return false;
        std::memcpy(&r, data + off, sizeof(r));
        off += sizeof(r);

        if (!r.name[0] || r.name[47] != '\0' || r.rig >= 256u || r.n == 0u || r.n > 27u ||
            r.count == 0u || r.count > 4096u || r.loop > 1u || r.contact < -1 || r.contact >= static_cast<int>(r.count)) {
            return false;
        }
        total += r.count;
        if (total > 524288u) return false;

        const size_t fbytes = 20u + static_cast<size_t>(r.n) * 4u;
        const size_t cbytes = static_cast<size_t>(r.count) * fbytes;
        if (off + cbytes > len) return false;

        if (r.rig == 0u && r.n == 15u) {
            if (parsed.find(r.name) != parsed.end()) return false;
            CarMotClip clip{};
            copy_str(clip.name, r.name);
            clip.contact = r.contact;
            clip.loop = (r.loop != 0u);
            clip.frames.resize(r.count);
            for (uint16_t fi = 0; fi < r.count; ++fi) {
                LaraRiderFrame& fr = clip.frames[fi];
                std::memcpy(&fr, data + off + static_cast<size_t>(fi) * sizeof(LaraRiderFrame), sizeof(LaraRiderFrame));
                if (fr.n != 15) return false;
            }
            auto ev_it = pending_events_.find(clip.name);
            if (ev_it != pending_events_.end()) clip.door = ev_it->second;
            parsed[clip.name] = std::move(clip);
        }
        off += cbytes;
    }
    if (off != len) return false;

    for (auto& kv : parsed) {
        clips_[kv.first] = std::move(kv.second);
    }
    return !parsed.empty();
}

bool CarClipBank::load_events_json(const char* json_text, size_t len) {
    if (!json_text || len == 0) return false;
    JsonScan sc{json_text, len, 0};
    std::map<std::string, CarDoorEventTiming> parsed;
    if (!sc.parse_clip_map(parsed)) return false;

    for (const auto& kv : parsed) {
        pending_events_[kv.first] = kv.second;
        auto it = clips_.find(kv.first);
        if (it != clips_.end()) it->second.door = kv.second;
    }
    return !parsed.empty();
}

const CarMotClip* CarClipBank::find_by_name(const char* name) const {
    if (!name || !name[0]) return nullptr;
    auto it = clips_.find(name);
    return (it != clips_.end() && !it->second.frames.empty()) ? &it->second : nullptr;
}

const char* CarClipBank::canonical_clip_model(const char* def_id) {
    if (!def_id || !def_id[0]) return nullptr;
    if (ieq(def_id, "wendover") || ieq(def_id, "wendover_taxi")) return "wendover";
    if (ieq(def_id, "aldwych_gt") || ieq(def_id, "aldwych_special")) return "aldwych_gt";
    if (ieq(def_id, "moorland90")) return "moorland90";
    if (!std::strcmp(def_id, "km_tourer")) return "tourer35";          // (without its clips the pose is worked out from car_seat_rig)
    if (!std::strncmp(def_id, "km_", 3)) {
        for (const char* tall : {"van_large", "ambulance", "milk_float", "lorry", "fire_engine", "bus_"})
            if (!std::strncmp(def_id + 3, tall, std::strlen(tall))) return "moorland90";
        return "wendover";
    }
    return def_id;
}

const CarMotClip* CarClipBank::find_clip(const char* def_id, CarRiderPhase phase, int side) const {
    const char* model = canonical_clip_model(def_id);
    if (!model) return nullptr;
    const char* act = (phase == CarRiderPhase::Enter) ? "enter" :
                      (phase == CarRiderPhase::Exit)  ? "exit"  : "drive";
    const char* sname = (side < 0) ? "left" : "right";
    char key[64];
    std::snprintf(key, sizeof(key), "car.%s.%s.%s", model, act, sname);
    if (const CarMotClip* c = find_by_name(key)) return c;
    // Drive clips are both in the driver's seat; allow opposite-side drive clip if only one side exists.
    if (phase == CarRiderPhase::Drive) {
        const char* alt = (side < 0) ? "right" : "left";
        std::snprintf(key, sizeof(key), "car.%s.drive.%s", model, alt);
        return find_by_name(key);
    }
    return nullptr;
}

bool CarClipBank::drive_seat_root(const char* def_id, int side, float out_root[3]) const {
    if (!out_root) return false;
    const CarMotClip* drv = find_clip(def_id, CarRiderPhase::Drive, side);
    if (!drv || drv->frames.empty()) return false;
    const LaraRiderFrame& f0 = drv->frames.front();
    out_root[0] = static_cast<float>(f0.root[0]);
    out_root[1] = static_cast<float>(f0.root[1]);
    out_root[2] = static_cast<float>(f0.root[2]);
    return true;
}

float evaluate_clip_door_curve(float frame_f, int total_frames, const CarDoorEventTiming& timing) {
    if (!timing.has_events) {
        return door_open_curve(frame_f, total_frames);
    }
    const float os = timing.open_start;
    const float of = (timing.open_full >= os) ? timing.open_full : (os + 10.0f);
    const float cs = (timing.close_start >= of) ? timing.close_start : of;
    const float cd = (timing.close_done >= cs) ? timing.close_done : (cs + 10.0f);

    if (os < 0.0f || frame_f <= os) return 0.0f;
    if (frame_f < of) {
        return (of > os) ? smoothstep01(frame_f, os, of) : 1.0f;
    }
    if (frame_f <= cs) return 1.0f;
    if (frame_f < cd) {
        return (cd > cs) ? (1.0f - smoothstep01(frame_f, cs, cd)) : 0.0f;
    }
    return 0.0f;
}

void blend_rider_frames(const LaraRiderFrame& a, const LaraRiderFrame& b, float t, LaraRiderFrame& out) {
    if (t <= 0.0f) { out = a; return; }
    if (t >= 1.0f) { out = b; return; }
    out = LaraRiderFrame{};
    out.n = 15;
    for (int i = 0; i < 6; ++i) {
        out.bounds[i] = clamp_i16(static_cast<int>(std::lround(
            static_cast<float>(a.bounds[i]) + (static_cast<float>(b.bounds[i]) - static_cast<float>(a.bounds[i])) * t)));
    }
    for (int i = 0; i < 3; ++i) {
        out.root[i] = clamp_i16(static_cast<int>(std::lround(
            static_cast<float>(a.root[i]) + (static_cast<float>(b.root[i]) - static_cast<float>(a.root[i])) * t)));
    }
    for (int j = 0; j < 15; ++j) {
        if (a.rot[j] == b.rot[j]) {
            out.rot[j] = a.rot[j];
            continue;
        }
        float ma[9], mb[9], mr[9];
        decode_tr1_mat(a.rot[j], ma);
        decode_tr1_mat(b.rot[j], mb);
        const Quat4f q = quat_slerp(mat3_to_quat(ma), mat3_to_quat(mb), t);
        quat_to_mat3(q, mr);
        out.rot[j] = encode_tr1_mat(mr);
    }
}

void fit_rider(const CarClipBank& bank, const char* def_id, const CarSeatRig& rig, int side, LaraRiderFrame& f) {
    float seat[3];
    if (!def_id || std::strncmp(def_id, "km_", 3) || !std::strcmp(def_id, "km_tourer") || !bank.drive_seat_root(def_id, side, seat)) return;      // (the tourer's were made in it)
    const bool tall = !std::strcmp(CarClipBank::canonical_clip_model(def_id), "moorland90");
    const float flank = tall ? 432.0f : 358.0f, in = std::fabs(seat[0]);
    // By how far she is in: the flank's share of the difference outside, the seat's inside.
    const float x = static_cast<float>(f.root[0]), out = std::fabs(x);
    const float s = 1.0f - smoothstep01((x < 0) == (seat[0] < 0) ? out : 0.0f, in, flank + 60.0f);
    const float wide = (rig.half_width - flank) * (1.0f - s) + (rig.seat_x - in) * s;
    const auto put = [](int16_t& v, float by) { v = static_cast<int16_t>(std::lround((std::min)(32000.0f, (std::max)(-32000.0f, static_cast<float>(v) + by)))); };
    put(f.root[0], x < 0 ? -wide : wide);
    put(f.root[1], (rig.seat_y - seat[1]) * s);
    put(f.root[2], rig.seat_z - seat[2]);
}

// The tourer's door is as wide open as the hand on it says, frame by frame: degrees of its 72.
static float tourer_door(CarRiderPhase phase, float frame) {
    static constexpr float in_[][2] = {{30, 0}, {37, 18}, {44, 36}, {50, 50}, {58, 72}, {124, 72}, {131, 46}, {138, 20}, {144, 0}},
                           out[][2] = {{16, 0}, {23, 24}, {30, 52}, {36, 72}, {108, 72}, {122, 50}, {129, 26}, {136, 0}};
    const auto (*k)[2] = phase == CarRiderPhase::Enter ? in_ : out;
    const int n = phase == CarRiderPhase::Enter ? int(sizeof in_ / sizeof *in_) : int(sizeof out / sizeof *out);
    if (frame <= k[0][0] || frame >= k[n - 1][0]) return 0.0f;
    int i = 1;
    while (frame > k[i][0]) ++i;
    return (k[i - 1][1] + (k[i][1] - k[i - 1][1]) * (frame - k[i - 1][0]) / (k[i][0] - k[i - 1][0])) / 72.0f;
}

static bool sample_clip_unfitted(const CarClipBank& bank, const char* def_id, const CarSeatRig& rig,
                           int enter_side, CarRiderPhase phase, int phase_tick, float steer,
                           const LaraRiderFrame* exit_from_drive,
                           LaraRiderFrame& out, float* out_door_open,
                           int* out_total_ticks, bool* out_used_clip) {
    const int side = (enter_side < 0) ? -1 : 1;
    const CarMotClip* clip = bank.find_clip(def_id, phase, side);
    if (clip && clip->size() > 0) {
        const int tot = clip->size();
        const int tk = (phase_tick < 0) ? 0 : phase_tick;
        if (out_total_ticks) *out_total_ticks = tot;
        if (out_used_clip) *out_used_clip = true;
        const bool own_door = !std::strcmp(clip->name, phase == CarRiderPhase::Enter ? "car.tourer35.enter.right" : "car.tourer35.exit.right");

        if (phase == CarRiderPhase::Enter) {
            const int cl = (tk < tot) ? tk : (tot - 1);
            out = clip->at(cl);
            // Guarantee enter ends cleanly in the exact drive pose over the final 6 ticks.
            constexpr int kBlend = 6;
            const CarMotClip* drv = bank.find_clip(def_id, CarRiderPhase::Drive, side);
            if (drv && drv->size() > 0 && tot > kBlend && cl >= tot - kBlend) {
                const float bt = static_cast<float>(cl - (tot - kBlend)) / static_cast<float>(kBlend - 1);
                blend_rider_frames(out, drv->at(0), bt, out);
            }
            if (out_door_open) {
                *out_door_open = own_door ? tourer_door(phase, static_cast<float>(cl)) : evaluate_clip_door_curve(static_cast<float>(cl), tot, clip->door);
            }
            return true;
        }
        if (phase == CarRiderPhase::Drive) {
            out = clip->at(tk);
            if (out_door_open) *out_door_open = 0.0f;
            return true;
        }
        // CarRiderPhase::Exit: start in the exact drive pose and blend into exit clip over first 6 ticks.
        const int cl = (tk < tot) ? tk : (tot - 1);
        out = clip->at(cl);
        constexpr int kBlend = 6;
        const CarMotClip* drv = bank.find_clip(def_id, CarRiderPhase::Drive, side);
        const LaraRiderFrame* start_pose = exit_from_drive ? exit_from_drive
                                                           : ((drv && drv->size() > 0) ? &drv->at(0) : nullptr);
        if (start_pose && cl < kBlend) {
            const float bt = static_cast<float>(cl) / static_cast<float>(kBlend - 1);
            blend_rider_frames(*start_pose, out, bt, out);
        }
        if (out_door_open) {
            *out_door_open = own_door ? tourer_door(phase, static_cast<float>(cl)) : evaluate_clip_door_curve(static_cast<float>(cl), tot, clip->door);
        }
        return true;
    }

    // Fallback: procedural solve_car_rider_frame + door_open_curve
    const int tot = (rig.enter_ticks > 0) ? rig.enter_ticks : 20;
    if (out_total_ticks) *out_total_ticks = tot;
    if (out_used_clip) *out_used_clip = false;
    float ff = static_cast<float>(tot);
    if (phase == CarRiderPhase::Enter) {
        ff = static_cast<float>((phase_tick < 0) ? 0 : ((phase_tick > tot) ? tot : phase_tick));
        if (out_door_open) *out_door_open = door_open_curve(ff, tot);
    } else if (phase == CarRiderPhase::Exit) {
        const int rem = tot - ((phase_tick < 0) ? 0 : phase_tick);
        ff = static_cast<float>(rem > 0 ? rem : 0);
        if (out_door_open) *out_door_open = door_open_curve(ff, tot);
    } else {
        if (out_door_open) *out_door_open = 0.0f;
    }
    return solve_car_rider_frame(rig, side, phase, ff, steer, out);
}

bool sample_car_rider_clip(const CarClipBank& bank, const char* def_id, const CarSeatRig& rig,
                           int enter_side, CarRiderPhase phase, int phase_tick, float steer,
                           const LaraRiderFrame* exit_from_drive,
                           LaraRiderFrame& out, float* out_door_open,
                           int* out_total_ticks, bool* out_used_clip) {
    bool clip = false;
    const bool ok = sample_clip_unfitted(bank, def_id, rig, enter_side, phase, phase_tick, steer, exit_from_drive, out,
                                         out_door_open, out_total_ticks, &clip);
    if (out_used_clip) *out_used_clip = clip;
    if (ok && clip) fit_rider(bank, def_id, rig, enter_side < 0 ? -1 : 1, out);
    return ok;
}

}} // namespace trmod::veh_rt
