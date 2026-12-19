// Implementation of pure C++ VehicleRegistry, carrier leasing, reload detector, dismount guard,
// dual-profile CAB2/VEH2 validation, SRF1 reader, pre-impact gunfire ray-test, and testctl veh parser.
#include "vehicle_pool.h"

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

// ---------------------------------------------------------------------------
// VehicleRegistry
// ---------------------------------------------------------------------------
VehicleRegistry::VehicleRegistry() : backend_(&default_backend_) {}

void VehicleRegistry::reset(IItemReservationBackend* external_backend) {
    if (backend_) backend_->reset();
    backend_ = external_backend ? external_backend : &default_backend_;
    backend_->reset();
    for (int i = 0; i < kMaxInstances; ++i) slots_[i] = VehicleInstance{};
    for (int i = 0; i < kTrafficPoolCount; ++i) backups_[i] = CarrierBackup{};
    next_id_ = 1u;
    next_gen_ += 1u;
    if (next_gen_ == 0u) next_gen_ = 1u;
    sync_item_mask();
}

VehicleInstance* VehicleRegistry::alloc_slot(VehicleHandle& out_h) {
    for (int i = 0; i < kMaxInstances; ++i) {
        if (!slots_[i].active) {
            slots_[i] = VehicleInstance{};
            out_h.id = next_id_++;
            out_h.gen = next_gen_++;
            if (next_id_ == 0u) next_id_ = 1u;
            if (next_gen_ == 0u) next_gen_ = 1u;
            slots_[i].handle = out_h;
            slots_[i].active = true;
            return &slots_[i];
        }
    }
    return nullptr;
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
    if (bank_) {
        if (const auto* def = bank_->find(def_id)) {
            inst->wreck_object_id = def->wreck_object_id;
            veh::init_health(inst->health, *def, inst->upgrades);
            apply_livery_defaults(*inst, *def, nullptr);
        }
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
    if (bank_) {
        if (const auto* def = bank_->find(def_id)) {
            inst->wreck_object_id = def->wreck_object_id;
            veh::init_health(inst->health, *def, inst->upgrades);
            apply_livery_defaults(*inst, *def, nullptr);
        }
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

    // Require tier >= 1 (either behind camera OR >= 90 blocks away): never evict an in-view nearby car!
    int best_tier = 0; // tier 3: >=90 blk & behind cam; tier 2: >=90 blk; tier 1: behind cam
    float best_d2 = -1.0f;
    int best_idx = -1;

    constexpr float kFarThreshSq = (90.0f * 1024.0f) * (90.0f * 1024.0f);

    for (int i = 0; i < kTrafficPoolCount; ++i) {
        const CarrierBackup& bk = backups_[i];
        if (bk.item_idx < kFirstTrafficItem || bk.item_idx > kLastTrafficItem) continue;
        if (bk.leased || !bk.patrol_handle.valid()) continue;
        if (occupied_fn && occupied_fn(bk.item_idx, occupied_ctx)) continue;
        const VehicleInstance* patrol = find(bk.patrol_handle);
        if (!patrol || !patrol->active || patrol->suspended) continue;
        if (patrol->occupied_by_player || patrol->bay_index >= 0) continue;
        if (patrol->owner_npc >= 0) continue;
        if (patrol->health.fire_stage >= veh::FireStage::EngineFire) continue;
        if (backend_->owner_of(bk.item_idx) != bk.patrol_handle) continue;

        const float dx = patrol->sim.x - lara_x;
        const float dz = patrol->sim.z - lara_z;
        const float d2 = dx * dx + dz * dz;
        const bool far_enough = d2 >= kFarThreshSq;
        const float dot = dx * fx + dz * fz;
        const bool behind_cam = (dot <= 0.0f);

        int tier = 0;
        if (far_enough && behind_cam) tier = 3;
        else if (far_enough) tier = 2;
        else if (behind_cam) tier = 1;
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

    const int bk_idx = pick_farthest_carrier(lara_x, lara_z, cam_fx, cam_fz, occupied_fn, occupied_ctx);
    if (bk_idx < 0) return VehicleHandle{};

    CarrierBackup& bk = backups_[bk_idx];
    VehicleInstance* patrol = find(bk.patrol_handle);
    if (!patrol) return VehicleHandle{};

    VehicleHandle new_h{};
    VehicleInstance* inst = alloc_slot(new_h);
    if (!inst) return VehicleHandle{};

    // Atomically transfer native item reservation from suspended patrol to new leased instance
    if (!backend_->release(bk.patrol_handle, bk.item_idx)) {
        inst->active = false;
        return VehicleHandle{};
    }
    if (!backend_->reserve(new_h, bk.item_idx)) {
        backend_->reserve(bk.patrol_handle, bk.item_idx);
        inst->active = false;
        return VehicleHandle{};
    }

    patrol->suspended = true;
    patrol->native_item = -1;
    bk.leased = true;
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
    VehicleInstance* inst = find(h);
    if (!inst || !inst->leased_carrier) return false;

    const int item = inst->native_item;
    if (item < kFirstTrafficItem || item > kLastTrafficItem) return false;
    CarrierBackup& bk = backups_[item - kFirstTrafficItem];
    if (!bk.leased || bk.lease_handle != h) return false;

    if (bank_ && garage) {
        if (const auto* def = bank_->find(inst->def_id)) {
            if (def->rarity == veh::Rarity::OneOff && inst->bay_index < 0) {
                veh::set_one_off_world_live(*garage, def->id, false);
            }
        }
    }

    backend_->release(h, item);
    inst->active = false;
    inst->native_item = -1;
    inst->leased_carrier = false;

    // Restore original patrol binding cleanly
    bk.leased = false;
    bk.lease_handle = VehicleHandle{};
    if (VehicleInstance* patrol = find(bk.patrol_handle)) {
        patrol->suspended = false;
        patrol->native_item = item;
        patrol->object_id = bk.orig_object_id;
        copy_str(patrol->def_id, bk.orig_def_id);
        backend_->reserve(bk.patrol_handle, item);
    }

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
    // Preserve actual world position when claiming outside Croft Manor bay (e.g. Westborough Coachworks)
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
        release_carrier(inst->handle, &g);
        if (def && def->rarity == veh::Rarity::OneOff) {
            veh::set_one_off_world_live(g, def->id, false);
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
    for (int i = 0; i < kMaxInstances; ++i) out.slots[i] = slots_[i];
    for (int i = 0; i < kTrafficPoolCount; ++i) out.backups[i] = backups_[i];
    for (int i = 0; i < kItemBudgetLimit; ++i) {
        out.backend_owners[i] = backend_ ? backend_->owner_of(i) : VehicleHandle{};
    }
    out.next_id = next_id_;
    out.next_gen = next_gen_;
}

void VehicleRegistry::restore_snapshot(const RegistrySnapshot& snap) {
    if (backend_) {
        backend_->reset();
        for (int i = 0; i < kItemBudgetLimit; ++i) {
            if (snap.backend_owners[i].valid()) {
                backend_->reserve(snap.backend_owners[i], i);
            }
        }
    }
    for (int i = 0; i < kMaxInstances; ++i) slots_[i] = snap.slots[i];
    for (int i = 0; i < kTrafficPoolCount; ++i) backups_[i] = snap.backups[i];
    next_id_ = snap.next_id;
    next_gen_ = snap.next_gen;
    sync_item_mask();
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
            if (was && h.tyre_hp[w] <= 0.0f && def.wheels[w].tyre_bone >= 0 && def.caps.has_tyre_bones) {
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

    inst->wrecked_shell = true;
    inst->health.fire_stage = veh::FireStage::Wrecked;
    inst->health.exploded_once = true;

    if (g && inst->bay_index >= 0 && inst->bay_index < veh::kGarageBays) {
        bool perm = false;
        veh::garage_on_owned_wreck_gen(*g, inst->bay_index, inst->bay_gen, *def, &perm);
        if (out_permanent_loss) *out_permanent_loss = perm;
        if (perm) {
            inst->bay_index = -1;
            inst->bay_gen = 0u;
        }
    } else if (g && def->rarity == veh::Rarity::OneOff) {
        // Unowned one-off wrecked in the wild -> lost forever
        veh::set_one_off_state(*g, def->id, 2u);
        veh::set_one_off_world_live(*g, def->id, false);
        if (out_permanent_loss) *out_permanent_loss = true;
    }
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
           inst->script_active || inst->sim.coasting_empty || inst->wrecked_shell ||
           inst->health.fire_stage >= veh::FireStage::EngineFire;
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
            if (!patrol || patrol->suspended || patrol->native_item != bk.item_idx) {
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
    if (std::strcmp(verb, "drive") == 0) {
        int id = -1;
        char sc[128] = {};
        if (sscanf_s(args, "%d %127[^\r\n]", &id, sc, static_cast<unsigned>(sizeof(sc))) != 2 || id <= 0) return false;
        out.kind = VehCmdKind::Drive;
        out.inst_id = id;
        copy_str(out.script, sc);
        return true;
    }
    if (std::strcmp(verb, "bail") == 0) {
        out.kind = VehCmdKind::Bail;
        return true;
    }
    if (std::strcmp(verb, "state") == 0) {
        int id = -1;
        if (sscanf_s(args, "%d", &id) != 1 || id <= 0) return false;
        out.kind = VehCmdKind::State;
        out.inst_id = id;
        return true;
    }
    return false;
}

}} // namespace trmod::veh_rt
