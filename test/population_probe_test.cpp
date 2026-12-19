// Unweakened Round 2 & Round 3 adversarial probe suite for the cut-scope population core:
//   - IItemReservationBackend adapter on PopulationManager's single native item table
//   - Blocker 5: rebase & config changes pass through the single hostile admission gate (<= 64 always)
//   - Blocker 6: synchronous bridge quiesce on deferred releases (<= 64 active, 0 duplicate owners)
//   - Blocker 7: role validation on every path (partial manifest fixed car 248, preleased object mismatch)
//   - Finding 8: zero starvation for engaged & closest hostiles under ped/hostile/border pressure
//   - Finding 9: atomic vehicle role/pose transitions & automatic route pose capture before suspend/clear
//   - Finding 10: exact oriented vehicle footprint clearance & non-stacking staged Classic sites
//   - Finding 11 & P: O(1) bounded work across 20,000 distinct routes, 50k churn, 20k sync crossings, 20k due events
//   - Findings G, J, L, M, O, Q: rebase cleanup, >90b traffic-only eviction, ambient sleeper retirement,
//     SpatialGrid clear/release handle safety, Classic/no-rock staging, and 51k oversized zone shifts.
#include "../src/scale_cfg.h"
#include "../src/population.h"
#include "../src/population_vehicle.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace {
std::atomic<uint64_t> g_alloc_calls{0};
std::atomic<uint64_t> g_alloc_bytes{0};
}  // namespace

void* operator new(std::size_t sz) {
    g_alloc_calls.fetch_add(1, std::memory_order_relaxed);
    g_alloc_bytes.fetch_add(static_cast<uint64_t>(sz), std::memory_order_relaxed);
    void* p = std::malloc(sz ? sz : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](std::size_t sz) { return ::operator new(sz); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

using namespace trmod::scale;
using trmod::veh_rt::IItemReservationBackend;
using trmod::veh_rt::VehicleHandle;
using Clock = std::chrono::steady_clock;

namespace {

int g_fail = 0;

void check(bool ok, const char* msg) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) ++g_fail;
}

WorldPos blk(int64_t x, int64_t z = 0, int64_t y = 0) {
    return WorldPos{x * BLOCK_UNITS, y, z * BLOCK_UNITS};
}

double ms_since(Clock::time_point t0, Clock::time_point t1) {
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

ActorSpawnDesc make_threat(EntityId id, WorldPos pos, bool fixed = false,
                           int16_t fixed_item = -1, bool engaged = false) {
    ActorSpawnDesc a{};
    a.entity_id = id;
    a.kind = ActorKind::HostileCreature;
    a.pool_kind = fixed ? SlotPoolKind::StorySpare : SlotPoolKind::Pedestrian;
    a.pos = pos;
    a.object_id = 10;
    if (fixed) {
        a.fixed_native = true;
        a.fixed_item_index = fixed_item;
    }
    if (engaged) a.pin_flags = PIN_HOSTILE_ENGAGED;
    return a;
}

struct CounterBridge : NativeSlotBridge {
    int active = 0;
    int peak = 0;
    int last_obj = -1;
    int last_item = -1;
    int acquires = 0;
    int draw_invalidations = 0;
    int owners[256]{};
    int duplicates = 0;

    void clear() {
        active = peak = acquires = draw_invalidations = duplicates = 0;
        last_obj = last_item = -1;
        std::memset(owners, 0, sizeof(owners));
    }

    void on_acquire(int16_t item, EntityId id, int16_t obj, WorldPos, float, uint16_t, float) override {
        last_item = item;
        last_obj = obj;
        ++acquires;
        if (id < 256 && ++owners[id] > 1) ++duplicates;
        ++active;
        if (active > peak) peak = active;
    }
    void quiesce_callbacks(int16_t, EntityId id) override {
        --active;
        if (id < 256) --owners[id];
    }
    void invalidate_draw_cache(int16_t) override {
        ++draw_invalidations;
    }
};

// ============================================================================
// Probe 1: IItemReservationBackend adapter on PopulationManager ownership table
// ============================================================================
void probe_item_reservation_backend() {
    std::printf("--- probe_item_reservation_backend ---\n");
    std::unique_ptr<PopulationManager> pop_up_1(new PopulationManager()); PopulationManager& pop = *pop_up_1;
    check(pop.init({}, make_default_pool_manifest()), "backend: init default disjoint manifest");
    PopulationItemReservationBackend adapter(pop);
    IItemReservationBackend& be = adapter;

    // Protected item enforcement: Lara (0), drivers (241..248), cinema (253..254), OOB, ped/spare pools.
    check(be.is_protected(0) && be.is_protected(-1) && be.is_protected(255) &&
          be.is_protected(241) && be.is_protected(248) &&
          be.is_protected(253) && be.is_protected(254) &&
          be.is_protected(1) && be.is_protected(82) && be.is_protected(144),
          "backend: protects Lara, drivers 241..248, cinema 253..254, OOB, and non-vehicle pools");
    check(!be.is_protected(83) && !be.is_protected(84) && !be.is_protected(129) &&
          !be.is_protected(239) && !be.is_protected(240),
          "backend: permits approved fixed cars (83,239,240) and traffic carriers (84..129)");

    const VehicleHandle h0{9, 1};
    const VehicleHandle h1{10, 1};
    const VehicleHandle h1_stale{10, 2};
    const VehicleHandle h2{11, 1};
    check(!be.reserve(h1, 0) && !be.reserve(h1, 241) && !be.reserve(h1, 248) &&
          !be.reserve(h1, 253) && !be.reserve(h1, 1) && !be.reserve(VehicleHandle{}, 84),
          "backend: refuses reserving protected, driver, ped, or invalid-handle items");

    check(be.reserve(h0, 83) && be.reserve(h1, 84) && be.reserve(h1, 84) &&
          !be.reserve(h1, 85) &&
          be.owner_of(83) == h0 && be.owner_of(84) == h1 &&
          !be.reserve(h2, 84) && !be.reserve(h1_stale, 84) && !be.release(h2, 84) && !be.release(h1_stale, 84),
          "backend: exclusive reserve/idempotency/1-item-per-handle/owner_of and stale-gen rejection work");

    // External vehicle registered on reserved carrier 84 binds cleanly; wrong gen rejected; ambient cannot steal 84!
    ExternalVehicleDesc vd{};
    vd.handle = h1;
    vd.role = VehicleRoleKind::OwnedOrOneOff;
    vd.reserved_native_item = 84;
    vd.object_id = 119;
    vd.pos = blk(4);
    const EntityId eid = register_external_vehicle(pop, vd);
    check(eid != INVALID_ID && pop.find_actor(eid)->pin_flags == PIN_OWNED_VEHICLE &&
          !pop.find_actor(eid)->carrier_evictable && !pop.find_actor(eid)->ambient,
          "backend: external OwnedOrOneOff vehicle binds to reserved item 84 as pinned non-evictable");

    ExternalVehicleDesc bad_gen = vd;
    bad_gen.handle = h1_stale;
    bad_gen.entity_id = 777777;
    check(register_external_vehicle(pop, bad_gen) == INVALID_ID,
          "backend: rejects registering actor on item 84 with mismatched handle generation");

    // Lease all remaining 45 vehicle slots (85..129); item 84 must NEVER be handed out to ambient!
    bool leaked_84 = false;
    int leased_count = 0;
    for (int i = 0; i < 46; ++i) {
        const SlotHandle sh = pop.lease_slot(SlotPoolKind::Vehicle, 5000 + i, 139, blk(10 + i), 0.0f, 0, 0.0f, false);
        if (sh.valid()) {
            ++leased_count;
            if (pop.native_item_of(sh) == 84) leaked_84 = true;
        }
    }
    check(leased_count == 45 && !leaked_84,
          "backend: reserving carrier 84 removes it from ambient vehicle pool (45 remaining, 0 double-booking)");

    // Cannot reserve an item already leased to an ambient vehicle!
    check(!be.reserve(h2, 85),
          "backend: refuses reserving carrier 85 currently leased by PopulationManager");

    // Unregistering with stale gen fails; valid unregister preserves backend reservation until backend.release!
    check(!unregister_external_vehicle(pop, eid, h1_stale) &&
          unregister_external_vehicle(pop, eid, h1) &&
          be.owner_of(84) == h1 &&
          be.release(h1, 84) && !be.owner_of(84).valid(),
          "backend: unregister preserves external reservation until VehicleRegistry calls release()");

    // Now slot 84 is back in the ambient vehicle pool and immediately leasable!
    const SlotHandle reclaimed = pop.lease_slot(SlotPoolKind::Vehicle, 6000, 139, blk(2), 0.0f, 0, 0.0f, false);
    check(reclaimed.valid() && pop.native_item_of(reclaimed) == 84,
          "backend: releasing item 84 returns carrier cleanly to PopulationManager vehicle pool");

    // Register a pedestrian and hostile, then verify backend.reset() clears ONLY external vehicle reservations.
    ActorSpawnDesc ped{}; ped.entity_id = 9001; ped.pos = blk(1);
    check(pop.register_actor(ped) && pop.register_actor(make_threat(9002, blk(2), true, 152, true)),
          "backend: register ped and fixed hostile");
    check(be.reserve(h2, 239) && be.owner_of(239) == h2, "backend: reserve fixed car 239");
    be.reset();
    check(!be.owner_of(239).valid() && !be.owner_of(83).valid() &&
          pop.find_actor(9001) != nullptr && pop.find_actor(9002) != nullptr &&
          pop.item_owner(152).kind == ItemOwnerKind::FixedResident,
          "backend: reset() clears external vehicle reservations without disturbing peds or hostiles");
}

// ============================================================================
// Probe 2: Blocker 5 - Rebase & config changes pass through single hostile gate
//          (gate.cpp:17-32 UNWEAKENED)
// ============================================================================
void probe_blocker5_rebase_hostile_gate() {
    std::printf("--- probe_blocker5_rebase_hostile_gate (Blocker 5) ---\n");
    std::unique_ptr<PopulationManager> p_up_2(new PopulationManager()); PopulationManager& p = *p_up_2;
    check(p.init({}, make_default_pool_manifest()), "B5: init");
    bool reg65_ok = true;
    for (int i = 1; i <= 65; ++i) {
        if (!p.register_actor(make_threat(i, {}, true, static_cast<int16_t>(151 + i), true))) {
            reg65_ok = false;
        }
    }
    check(reg65_ok, "B5: register 65 fixed engaged hostiles");
    p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
    const size_t before_tick = p.snapshot().native_items.size();
    p.tick({}, 1);
    const size_t after_tick1 = p.snapshot().native_items.size();
    auto cfg = p.config();
    cfg.max_active_hostiles = 20;
    p.set_config(cfg);
    p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
    const size_t lower_rebase = p.snapshot().native_items.size();
    p.tick({}, 2);
    const size_t lower_tick = p.snapshot().native_items.size();
    check(before_tick <= 64 && after_tick1 == 64 && lower_rebase == 20 && lower_tick == 20,
          "B5a: rebase before tick <= 64, tick1 == 64, lower-to-20 + rebase == 20 immediately");

    // 65th fixed engaged registered BETWEEN ticks + rebase before next tick must NEVER publish 65!
    check(p.init({}, make_default_pool_manifest()), "B5b: re-init");
    p.tick({}, 1);
    for (int i = 1; i <= 64; ++i) {
        p.register_actor(make_threat(i, {}, true, static_cast<int16_t>(151 + i), true));
    }
    p.tick({}, 2);
    check(p.snapshot().native_items.size() == 64, "B5b: 64 fixed engaged published at tick 2");
    check(p.register_actor(make_threat(65, {}, true, 216, true)), "B5b: register 65th between ticks");
    p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
    check(p.snapshot().native_items.size() == 64 && p.grid().indexed_count() == 64,
          "B5b: 65th registered between ticks + rebase still publishes strictly 64 and indexes 64");
}

// ============================================================================
// Probe 3: Blocker 6 - Synchronous quiesce on deferred releases & no duplicate owners
//          (gate.cpp:33-49 + probes2 burst UNWEAKENED)
// ============================================================================
void probe_blocker6_synchronous_quiesce() {
    std::printf("--- probe_blocker6_synchronous_quiesce (Blocker 6) ---\n");
    CounterBridge b;
    std::unique_ptr<PopulationManager> p_up_3(new PopulationManager()); PopulationManager& p = *p_up_3;
    check(p.init({}, make_default_pool_manifest(), &b), "B6: init");
    for (int i = 1; i <= 64; ++i) p.register_actor(make_threat(i, blk(6)));
    for (uint64_t t = 1; t <= 6; ++t) p.tick({}, t);
    for (int i = 1; i <= 32; ++i) {
        p.register_actor(make_threat(64 + i, blk(1), true, static_cast<int16_t>(151 + i), true));
    }
    p.tick({}, 7);
    check(p.snapshot().native_items.size() == 64 && b.active == 32 && (b.active + 32) == 64,
          "B6a: 64 pooled + 32 fixed engaged leaves strictly 32 pooled unquiesced (32+32=64, never 80)");

    p.reset();
    b.clear();
    check(p.init({}, make_default_pool_manifest(), &b), "B6b: init");
    for (int i = 1; i <= 64; ++i) p.register_actor(make_threat(i, blk(6)));
    for (uint64_t t = 1; t <= 6; ++t) p.tick({}, t);
    auto cfg = p.config();
    cfg.max_active_hostiles = 20;
    p.set_config(cfg);
    p.tick({}, 7);
    check(p.snapshot().native_items.size() == 20 && b.active == 20,
          "B6b: cap drop 64->20 synchronously quiesces 44 excess hostiles (active=20, never 48)");

    p.reset();
    b.clear();
    check(p.init({}, make_default_pool_manifest(), &b), "B6c: init");
    for (int i = 1; i <= 96; ++i) {
        ActorSpawnDesc a{}; a.entity_id = i; a.object_id = 1;
        p.register_actor(a);
    }
    for (uint64_t t = 1; t <= 8; ++t) p.tick({}, t);
    CameraView cv{}; cv.focus_layer = 1;
    p.tick(cv, 9);
    const int after_switch_owner50 = b.owners[50];
    const SlotHandle h50 = p.ensure_actor_slot(50, false);
    const int after_ensure_owner50 = b.owners[50];
    p.tick({}, 10);
    check(after_switch_owner50 == 0 && h50.valid() && after_ensure_owner50 == 1 && b.duplicates == 0,
          "B6c: layer switch quiesces owner 50 synchronously; rapid ensure_actor_slot causes 0 duplicate owners");

    // 96-ped burst still throttles physical acquires and draw invalidations to <= 16/tick!
    p.reset();
    b.clear();
    check(p.init({}, make_default_pool_manifest(), &b), "B6d: init");
    for (int i = 1; i <= 96; ++i) {
        ActorSpawnDesc d{}; d.entity_id = i; d.ambient = true; d.object_id = 1;
        p.register_actor(d);
    }
    p.tick({}, 1);
    const int acq1 = b.acquires;
    CameraView jump{}; jump.eye_pos = jump.focus_pos = blk(0, 60);
    p.tick(jump, 2);
    check(acq1 <= 16 && b.draw_invalidations <= 16 && p.snapshot().retires_this_tick == 96,
          "B6d: 96-ped burst throttles physical acquires and draw invalidations to <= 16/tick");
    for (uint64_t t = 3; t <= 12; ++t) p.tick(jump, t);
    check(p.total_ambient_slots_used() == 0 && b.active == 0,
          "B6d: deferred physical releases drain cleanly to 0 used slots");
}

// ============================================================================
// Probe 4: Blocker 7 - Role validation on every path (fixed, preleased, direct)
//          (gate.cpp:69-76 + edges3.cpp UNWEAKENED)
// ============================================================================
void probe_blocker7_role_validation() {
    std::printf("--- probe_blocker7_role_validation (Blocker 7) ---\n");
    CounterBridge b;
    std::unique_ptr<PopulationManager> p_up_4(new PopulationManager()); PopulationManager& p = *p_up_4;
    PoolManifest partial{};
    check(partial.add_slot(84, SlotPoolKind::Vehicle, 139), "B7: build partial manifest with item 84");
    check(p.init({}, partial, &b), "B7: init partial manifest");

    // Partial manifest must STILL reject fixed Vehicle on driver items 241..248, Lara 0, cinema 253..254, ped slots!
    ActorSpawnDesc bad_car{};
    bad_car.entity_id = 1;
    bad_car.kind = ActorKind::Vehicle;
    bad_car.pool_kind = SlotPoolKind::Vehicle;
    bad_car.object_id = 119;
    bad_car.fixed_native = true;
    bad_car.fixed_item_index = 248;
    const bool ok_248 = p.register_actor(bad_car);
    bad_car.fixed_item_index = 241;
    const bool ok_241 = p.register_actor(bad_car);
    bad_car.fixed_item_index = 10;
    const bool ok_10 = p.register_actor(bad_car);
    p.tick({}, 1);
    check(!ok_248 && !ok_241 && !ok_10 && p.snapshot().native_items.empty(),
          "B7a: partial manifest rejects fixed Vehicle on drivers 241/248 and non-vehicle item 10");

    // Approved fixed cars 83, 239, 240 ARE accepted!
    ActorSpawnDesc good_fixed = bad_car;
    good_fixed.entity_id = 2; good_fixed.fixed_item_index = 83;
    const bool ok_83 = p.register_actor(good_fixed);
    good_fixed.entity_id = 3; good_fixed.fixed_item_index = 239;
    const bool ok_239 = p.register_actor(good_fixed);
    good_fixed.entity_id = 4; good_fixed.fixed_item_index = 240;
    const bool ok_240 = p.register_actor(good_fixed);
    check(ok_83 && ok_239 && ok_240, "B7a: approved fixed vehicle items 83, 239, 240 accepted");

    // Preleased slot with object_id=139 must reject register_actor with mismatched object_id=119!
    b.clear();
    check(p.init({}, partial, &b), "B7b: re-init partial manifest");
    const SlotHandle h = p.lease_slot(SlotPoolKind::Vehicle, 1, 139, {}, 0.0f);
    check(h.valid() && b.last_obj == 139, "B7b: prelease item 84 as object 139");
    ActorSpawnDesc mismatch{};
    mismatch.entity_id = 1;
    mismatch.kind = ActorKind::Vehicle;
    mismatch.pool_kind = SlotPoolKind::Vehicle;
    mismatch.object_id = 119;
    check(!p.register_actor(mismatch), "B7b: rejects register_actor with mismatched preleased object 119 != 139");
    mismatch.object_id = 139;
    check(p.register_actor(mismatch), "B7b: accepts register_actor when object_id matches preleased 139");
    p.tick({}, 1);
    check(p.snapshot().native_items.size() == 1 && p.snapshot().native_items[0].object_id == 139,
          "B7b: bridge object_id and published snapshot object_id agree (139)");

    // Registered Vehicle + direct DriverHandover lease rejected; Vehicle stays on 84..129!
    check(p.init({}, make_default_pool_manifest()), "B7c: init default manifest");
    ActorSpawnDesc car{};
    car.entity_id = 1; car.kind = ActorKind::Vehicle; car.pool_kind = SlotPoolKind::Vehicle; car.object_id = 119;
    check(p.register_actor(car), "B7c: register Vehicle");
    const SlotHandle bad_drv = p.lease_slot(SlotPoolKind::DriverHandover, 1, 7, {}, 0.0f);
    p.tick({}, 1);
    check(!bad_drv.valid() && p.snapshot().native_items.size() == 1 &&
          p.snapshot().native_items[0].native_item >= 84 && p.snapshot().native_items[0].native_item <= 129,
          "B7c: rejects direct DriverHandover lease on Vehicle; publishes exclusively on 84..129");

    // Raw driver slot 241 injected into PoolManifest rejected before bridge callback!
    b.clear();
    PoolManifest bad_m{};
    check(!bad_m.add_slot(241, SlotPoolKind::Vehicle, 139), "B7d: add_slot rejects driver 241 in Vehicle pool");
    bad_m.slots.push_back(PoolSlotDesc{241, 139, SlotPoolKind::Vehicle});
    check(!p.init({}, bad_m, &b) && b.last_item == -1,
          "B7d: init() rejects raw driver slot 241 before any bridge callback");
}

// ============================================================================
// Probe 5: Finding 8 - Nearby & engaged enemies never starved asleep
//          (gate.cpp:50-68 + edges3.cpp UNWEAKENED)
// ============================================================================
void probe_finding8_hostile_starvation() {
    std::printf("--- probe_finding8_hostile_starvation (Finding 8) ---\n");
    std::unique_ptr<PopulationManager> p_up_5(new PopulationManager()); PopulationManager& p = *p_up_5;

    // 8a: 96 threats at (-4,-4) + 32 at (-6,0), then ordinary unengaged threat 129 at (0,0)!
    check(p.init({}, make_default_pool_manifest()), "F8a: init");
    for (int i = 1; i <= 128; ++i) {
        p.register_actor(make_threat(i, i <= 96 ? blk(-4, -4) : blk(-6, 0)));
    }
    for (uint64_t t = 1; t <= 8; ++t) p.tick({}, t);
    check(p.register_actor(make_threat(129, blk(0))), "F8a: register ordinary threat at origin");
    int shown = 0;
    for (uint64_t t = 9; t <= 308; ++t) {
        p.tick({}, t);
        if (p.find_actor(129)->tier != SimTier::Tier3) ++shown;
    }
    check(shown == 300 && p.snapshot().native_items.size() == 64,
          "F8a: origin unengaged threat admitted 300/300 ahead of dense negative-cell threats (cap=64)");

    // 8b: 1-carrier manifest, 5-block unengaged threat 1 vs origin engaged threat 2!
    PoolManifest one_ped{};
    check(one_ped.add_slot(1, SlotPoolKind::Pedestrian, 7) && p.init({}, one_ped), "F8b: 1-slot ped manifest");
    check(p.register_actor(make_threat(1, blk(5))), "F8b: register 5-block unengaged threat");
    p.tick({}, 1);
    check(p.register_actor(make_threat(2, blk(0), false, -1, true)), "F8b: register origin engaged threat");
    shown = 0;
    for (uint64_t t = 2; t <= 301; ++t) {
        p.tick({}, t);
        if (p.find_actor(2)->tier != SimTier::Tier3) ++shown;
    }
    check(shown == 300 && p.find_actor(1)->tier == SimTier::Tier3,
          "F8b: 1-carrier manifest preempts 5-block unengaged threat for origin engaged threat (300/300)");

    // 8c: 96 warmed pedestrians occupy full default ped pool -> origin engaged pooled hostile preempts 1 ped to Tier 2!
    check(p.init({}, make_default_pool_manifest()), "F8c: init default manifest");
    for (int i = 1; i <= 96; ++i) {
        ActorSpawnDesc a{}; a.entity_id = i; a.object_id = 1;
        p.register_actor(a);
    }
    for (uint64_t t = 1; t <= 8; ++t) p.tick({}, t);
    check(p.register_actor(make_threat(97, blk(0), false, -1, true)), "F8c: register engaged pooled threat");
    shown = 0;
    for (uint64_t t = 9; t <= 308; ++t) {
        p.tick({}, t);
        if (p.find_actor(97)->tier != SimTier::Tier3) ++shown;
    }
    check(shown == 300 && p.snapshot().native_items.size() == 96 && p.snapshot().tier2_crowd.size() >= 1,
          "F8c: full 96-ped pool demotes 1 unpinned ped to Tier 2 crowd; engaged threat runs 300/300");

    // 8d: Fallback when all carriers are pinned (PIN_DIALOGUE) -> never steals pinned dialogue ped!
    check(p.init({}, one_ped), "F8d: 1-slot pinned fallback test");
    ActorSpawnDesc dlg{}; dlg.entity_id = 1; dlg.object_id = 1; dlg.pin_flags = PIN_DIALOGUE;
    check(p.register_actor(dlg), "F8d: register pinned dialogue ped");
    p.tick({}, 1);
    check(p.register_actor(make_threat(2, blk(0), false, -1, true)), "F8d: register engaged hostile");
    p.tick({}, 2);
    check(p.find_actor(1)->slot_handle.valid() && p.find_actor(2)->tier == SimTier::Tier3,
          "F8d: refuses to steal carrier from pinned dialogue actor");

    // 8e: edges3.cpp UNWEAKENED - 1,000 peds + 64 fixed hostiles + engaged fixed at origin; stock 20 12b; border ped 300 ticks!
    check(p.init({}, make_default_pool_manifest()), "F8e: init");
    for (int i = 1; i <= 1000; ++i) {
        ActorSpawnDesc a{}; a.entity_id = i; a.pos = blk(4); a.object_id = 1;
        p.register_actor(a);
    }
    for (int i = 1; i <= 64; ++i) {
        p.register_actor(make_threat(1000 + i, blk(5), true, static_cast<int16_t>(151 + i), false));
    }
    for (uint64_t t = 1; t <= 10; ++t) p.tick({}, t);
    check(p.register_actor(make_threat(1065, blk(0), true, 216, true)), "F8e: register 65th engaged fixed at origin");
    shown = 0;
    for (uint64_t t = 11; t <= 310; ++t) {
        p.tick({}, t);
        if (p.find_actor(1065)->tier != SimTier::Tier3) ++shown;
    }
    check(shown == 300, "F8e: engaged fixed threat at origin runs 300/300 behind 1,000-ped crowd + 64 fixed");

    const PopulationConfig stock20 = make_population_config(
        resolve_scale_config(true, "high", "high", 0, 64, true, 32768), false, true, 20);
    check(p.init(stock20, make_default_pool_manifest()), "F8e: stock 20 config");
    p.register_actor(make_threat(1065, blk(12), true, 216, false));
    for (uint64_t t = 1; t <= 30; ++t) p.tick({}, t);
    check(p.find_actor(1065)->tier == SimTier::Tier1 && stock20.max_tier1_hostiles == 20,
          "F8e: stock 20 AI slots admits 12-block enemy at Tier 1");

    check(p.init({}, make_default_pool_manifest()), "F8e: border ped 300-tick test");
    ActorSpawnDesc near_p{}; near_p.entity_id = 1; near_p.pos = blk(-1); near_p.object_id = 1;
    p.register_actor(near_p);
    for (int i = 2; i <= 1001; ++i) {
        ActorSpawnDesc far_p{}; far_p.entity_id = i; far_p.pos = blk(7); far_p.object_id = 1;
        p.register_actor(far_p);
    }
    for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
    check(p.find_actor(1)->tier == SimTier::Tier0,
          "F8e: 1-block neighbor across cell border stays Tier 0 over full 300 ticks behind 1,000 peds at +7b");
}

// ============================================================================
// Probe 6: Finding 9 & J - Atomic role/pose transitions, route pose capture, >90b traffic-only eviction
//          (gate.cpp:77-84, takeover.cpp:4-15, carriers3.cpp UNWEAKENED)
// ============================================================================
void probe_finding9_atomic_role_pose_and_eviction() {
    std::printf("--- probe_finding9_atomic_role_pose_and_eviction (Finding 9 & J) ---\n");
    PoolManifest one_car{};
    check(one_car.add_slot(84, SlotPoolKind::Vehicle, 139), "F9: 1-car manifest");

    // 9a: Ex-traffic vehicle transitioned to OwnedOrOneOff -> ParkedCommon clears carrier_evictable!
    {
        std::unique_ptr<PopulationManager> p_up_6(new PopulationManager()); PopulationManager& p = *p_up_6;
        check(p.init({}, one_car), "F9a: init");
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{1, 1};
        vd.role = VehicleRoleKind::Traffic;
        vd.pos = blk(0, 5);
        const EntityId id = register_external_vehicle(p, vd);
        check(id != INVALID_ID && p.ensure_actor_slot(id, false).valid(), "F9a: spawn Traffic on carrier 84");
        p.tick({}, 100);
        check(update_external_vehicle_role(p, id, vd.handle, VehicleRoleKind::OwnedOrOneOff),
              "F9a: transition Traffic -> OwnedOrOneOff");
        const WorldPos far_back = blk(0, -91);
        check(update_external_vehicle_role(p, id, vd.handle, VehicleRoleKind::ParkedCommon, &far_back, 0, 0.0f),
              "F9a: transition OwnedOrOneOff -> ParkedCommon at -91 blocks atomically");
        const WorldActor* a = p.find_actor(id);
        CameraView cv{};
        const SlotHandle steal = p.lease_slot(SlotPoolKind::Vehicle, 999, 119, blk(0, 1), 0.0f, 0, 0.0f, true, &cv);
        check(a != nullptr && a->vehicle_role == VehicleRoleKind::ParkedCommon &&
              !a->carrier_evictable && !steal.valid() && a->slot_handle.valid(),
              "F9a: ex-traffic ParkedCommon clears carrier_evictable and cannot have carrier stolen");
    }

    // 9b: ParkedCommon at -89/-90/-91 never evicted; OwnedOrOneOff at -120 never evicted/retired; Traffic evicted ONLY >90b!
    for (int z : {-89, -90, -91}) {
        std::unique_ptr<PopulationManager> p_up_7(new PopulationManager()); PopulationManager& p = *p_up_7;
        p.init({}, one_car);
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{2, 1};
        vd.role = VehicleRoleKind::ParkedCommon;
        vd.pos = blk(0, 5);
        const EntityId id = register_external_vehicle(p, vd);
        p.ensure_actor_slot(id, false);
        p.tick({}, 100);
        update_external_vehicle_pose(p, id, vd.handle, blk(0, z), 0, 0.0f);
        CameraView cv{};
        const SlotHandle steal = p.lease_slot(SlotPoolKind::Vehicle, 999, 119, blk(0, 1), 0.0f, 0, 0.0f, true, &cv);
        check(!steal.valid() && p.find_actor(id) != nullptr && p.find_actor(id)->slot_handle.valid(),
              "F9b: ParkedCommon never evicted at -89/-90/-91 blocks");
    }
    {
        std::unique_ptr<PopulationManager> p_up_8(new PopulationManager()); PopulationManager& p = *p_up_8;
        p.init({}, one_car);
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{20, 1};
        vd.role = VehicleRoleKind::OwnedOrOneOff;
        vd.pos = blk(0, -120);
        const EntityId id = register_external_vehicle(p, vd);
        p.ensure_actor_slot(id, false);
        for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
        CameraView cv{};
        const SlotHandle steal = p.lease_slot(SlotPoolKind::Vehicle, 999, 119, blk(0, 1), 0.0f, 0, 0.0f, true, &cv);
        check(!steal.valid() && p.find_actor(id) != nullptr && p.find_actor(id)->slot_handle.valid(),
              "F9b: OwnedOrOneOff vehicle at -120 blocks is permanently pinned and never evicted or retired");
    }
    for (int z : {-90, -91}) {
        std::unique_ptr<PopulationManager> p_up_9(new PopulationManager()); PopulationManager& p = *p_up_9;
        p.init({}, one_car);
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{3, 1};
        vd.role = VehicleRoleKind::Traffic;
        vd.pos = blk(0, 5);
        const EntityId id = register_external_vehicle(p, vd);
        p.ensure_actor_slot(id, false);
        p.tick({}, 100);
        update_external_vehicle_pose(p, id, vd.handle, blk(0, z), 0, 0.0f);
        CameraView cv{};
        const SlotHandle steal = p.lease_slot(SlotPoolKind::Vehicle, 999, 119, blk(0, 1), 0.0f, 0, 0.0f, true, &cv);
        const bool expect_evict = (z == -91);
        check(steal.valid() == expect_evict,
              z == -90 ? "F9b: off-camera Traffic at <=90 blocks preserved"
                       : "F9b: off-camera Traffic at 91 blocks (>90) cleanly evicted");
    }

    // 9c: Route pose captured atomically BEFORE pin/suspend/role-change (takeover.cpp:4-15 UNWEAKENED)!
    for (int mode = 0; mode < 3; ++mode) {
        std::unique_ptr<PopulationManager> p_up_10(new PopulationManager()); PopulationManager& p = *p_up_10;
        p.init({}, make_default_pool_manifest());
        ActorRoute rt{};
        rt.waypoints = {{{0, 0, 0}}, {{0, 0, 4096}}};
        rt.speed_u_per_tick = 32.0f;
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{10 + static_cast<uint32_t>(mode), 1};
        vd.role = VehicleRoleKind::Traffic;
        vd.route_id = p.add_route(rt);
        const EntityId id = register_external_vehicle(p, vd);
        p.tick({}, 10);
        const int64_t expected_z = p.find_actor(id)->pos.z;
        if (mode == 0) {
            p.add_pin_flags(id, PIN_PLAYER_VEHICLE);
        } else if (mode == 1) {
            update_external_vehicle_role(p, id, vd.handle, VehicleRoleKind::PlayerDriven);
        } else {
            update_external_vehicle_role(p, id, vd.handle, VehicleRoleKind::OwnedOrOneOff);
        }
        p.tick({}, 25);
        check(expected_z == 320 && p.find_actor(id)->pos.z == 320,
              "F9c: route pose z=320 captured atomically on pin/PlayerDriven/OwnedOrOneOff without prior sync");
    }

    // 9d: Stale VehicleHandle generation rejected on role, pose, and unregister!
    {
        std::unique_ptr<PopulationManager> p_up_11(new PopulationManager()); PopulationManager& p = *p_up_11;
        p.init({}, make_default_pool_manifest());
        ExternalVehicleDesc vd{};
        vd.handle = VehicleHandle{50, 7};
        vd.role = VehicleRoleKind::OwnedOrOneOff;
        vd.pos = blk(5);
        const EntityId id = register_external_vehicle(p, vd);
        const VehicleHandle stale{50, 6};
        check(!update_external_vehicle_role(p, id, stale, VehicleRoleKind::Traffic) &&
              !update_external_vehicle_pose(p, id, stale, blk(99), 0, 0.0f) &&
              !unregister_external_vehicle(p, id, stale) &&
              p.find_actor(id)->pos == blk(5) &&
              p.find_actor(id)->vehicle_role == VehicleRoleKind::OwnedOrOneOff,
              "F9d: stale VehicleHandle generation rejected across role, pose, and unregister");
    }
}

// ============================================================================
// Probe 7: Finding 10 & O - Oriented vehicle footprint clearance & Classic non-stacking
//          (gate.cpp:85-95 + edges3.cpp UNWEAKENED)
// ============================================================================
void probe_finding10_clearance_and_classic() {
    std::printf("--- probe_finding10_clearance_and_classic (Finding 10 & O) ---\n");
    std::unique_ptr<PopulationManager> p_up_12(new PopulationManager()); PopulationManager& p = *p_up_12;
    check(p.init({}, make_default_pool_manifest()), "F10: init");

    // 10a: Vehicle half_z=1900 at (0,-24) blocks with static wall (half=100) 1500 units ahead -> 0 spawns!
    AmbientSpawnSite vs{};
    vs.site_id = 1;
    vs.kind = ActorKind::Vehicle;
    vs.pool_kind = SlotPoolKind::Vehicle;
    vs.pos = blk(0, -24);
    vs.half_x = 410;
    vs.half_z = 1900;
    vs.object_id = 119;
    check(p.add_spawn_site(vs), "F10a: add long vehicle site (half_z=1900)");
    WorldPos wall = vs.pos;
    wall.z += 1500;
    const GridNodeId wn = p.mutable_grid().insert(GridCategory::StaticProxies, 999, 999, wall, 100, 100, 100);
    p.tick({}, 1);
    check(p.snapshot().spawns_this_tick == 0,
          "F10a: vehicle with half_z=1900 blocked by wall 1500 units ahead (even at speed=0)");
    p.mutable_grid().remove(wn);
    p.tick({}, 2);
    check(p.snapshot().spawns_this_tick == 1,
          "F10a: removing wall allows long vehicle to spawn cleanly");

    // 10b: Routed vehicle with init_speed_u=0 checks braking sweep against wall 3 blocks ahead!
    check(p.init({}, make_default_pool_manifest()), "F10b: init");
    ActorRoute fast_rt{};
    fast_rt.waypoints = {{blk(0, -24)}, {blk(0, 24)}};
    fast_rt.speed_u_per_tick = 240.0f;
    AmbientSpawnSite rs{};
    rs.site_id = 1; rs.kind = ActorKind::Vehicle; rs.pool_kind = SlotPoolKind::Vehicle;
    rs.pos = blk(0, -24); rs.half_x = 410; rs.half_z = 910; rs.object_id = 139;
    rs.route_id = p.add_route(fast_rt);
    p.add_spawn_site(rs);
    p.mutable_grid().insert(GridCategory::StaticProxies, 998, 998, blk(0, -21), 200, 200, 200);
    p.tick({}, 1);
    check(p.snapshot().spawns_this_tick == 0,
          "F10b: routed vehicle checks actual route speed braking sweep against wall 3 blocks ahead");

    // 10c: 8 wrong-layer blockers + 9th same-layer blocker -> zero-truncation clearance blocks spawn!
    check(p.init({}, make_default_pool_manifest()), "F10c: init");
    for (int i = 1; i <= 9; ++i) {
        ActorSpawnDesc b{};
        b.entity_id = i; b.pos = blk(0, -24); b.layer = static_cast<int16_t>(i == 9 ? 0 : 1);
        b.pin_flags = PIN_DIALOGUE; b.object_id = 1;
        p.register_actor(b);
    }
    AmbientSpawnSite ps{}; ps.site_id = 1; ps.pos = blk(0, -24); ps.object_id = 1;
    p.add_spawn_site(ps);
    p.tick({}, 1);
    check(p.snapshot().spawns_this_tick == 0,
          "F10c: zero-truncation clearance detects 9th same-layer blocker behind 8 wrong-layer actors");

    // 10d: Two Classic sites at the SAME hidden point never stack staged actors (gate.cpp:91-95 UNWEAKENED)!
    PopulationConfig ccfg{}; ccfg.classic_mode = true;
    check(p.init(ccfg, make_default_pool_manifest()), "F10d: init Classic");
    for (int i = 1; i <= 2; ++i) {
        AmbientSpawnSite s{}; s.site_id = i; s.pos = blk(0, -24); s.object_id = 1;
        p.add_spawn_site(s);
    }
    for (uint64_t t = 1; t <= 100; ++t) p.tick({}, t);
    const uint32_t staged = p.alive_actor_count();
    CameraView arrive{}; arrive.focus_pos = arrive.eye_pos = blk(0, -24);
    p.tick(arrive, 101);
    check(staged == 1 && p.snapshot().native_items.size() == 1,
          "F10d: duplicate Classic sites at same point stage 1 actor and publish 1 native on arrival");

    // 10e: Stationary 9 sites across HD / Classic / [rock] enabled=0 + 60 Classic sites exact cap 48!
    for (int mode = 0; mode < 3; ++mode) {
        PopulationConfig pc{}; pc.classic_mode = (mode == 1); pc.rock_enabled = (mode != 2);
        p.init(pc, make_default_pool_manifest());
        for (int z = 19; z <= 35; z += 2) {
            AmbientSpawnSite s{}; s.site_id = z; s.pos = blk(0, -z); s.object_id = 1;
            p.add_spawn_site(s);
        }
        for (uint64_t t = 1; t <= 60; ++t) p.tick({}, t);
        const bool ok_mode = (p.alive_actor_count() == 9) &&
                             (mode == 0 ? p.snapshot().tier2_crowd.size() == 9
                                        : p.snapshot().tier2_crowd.empty());
        check(ok_mode, mode == 0 ? "F10e: HD spawns 9 hidden sites into Tier 2"
                                 : (mode == 1 ? "F10e: Classic stages 9 hidden sites with 0 Tier 2"
                                              : "F10e: no-rock stages 9 hidden sites with 0 Tier 2"));
    }
    ccfg.classic_mode = true;
    p.init(ccfg, make_default_pool_manifest());
    for (int i = 0; i < 60; ++i) {
        AmbientSpawnSite s{}; s.site_id = i + 1;
        s.pos = blk((i % 12 - 6) * 2, -20 - (i / 12) * 3);
        s.object_id = 1;
        p.add_spawn_site(s);
    }
    for (uint64_t t = 1; t <= 80; ++t) p.tick({}, t);
    check(p.alive_actor_count() == ccfg.classic_max_peds && p.snapshot().tier2_crowd.empty(),
          "F10e: 60 Classic hidden sites cap strictly at classic_max_peds (48) with 0 Tier 2");
}

// ============================================================================
// Probe 8: Findings G1 & L - Unpinned rebase, sleeping carriers, ambient retirement
//          (carriers3.cpp, pressure3.cpp, edges3.cpp UNWEAKENED)
// ============================================================================
void probe_retirement_and_rebase() {
    std::printf("--- probe_retirement_and_rebase (Findings G1 & L) ---\n");
    std::unique_ptr<PopulationManager> p_up_13(new PopulationManager()); PopulationManager& p = *p_up_13;

    // Unpinned rebase strips slot, sleeps actor, unlinks grid, publishes 0!
    check(p.init({}, make_default_pool_manifest()), "FL1: init");
    ActorSpawnDesc a{}; a.entity_id = 1; a.object_id = 1;
    p.register_actor(a);
    p.tick({}, 1);
    p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
    check(p.snapshot().tier0_count == 0 && p.snapshot().native_items.empty() && p.grid().indexed_count() == 0,
          "FL1: unpinned rebase strips slot, sleeps actor, unlinks grid, and publishes T0=0");

    // Invisible traffic on sole carrier 84 at -60b retires cleanly within 300 ticks, admitting new car!
    PoolManifest one_car{};
    one_car.add_slot(84, SlotPoolKind::Vehicle, 139);
    check(p.init({}, one_car), "FL2: init 1-car manifest");
    ExternalVehicleDesc td{};
    td.handle = VehicleHandle{1, 1}; td.role = VehicleRoleKind::Traffic; td.pos = blk(0, -60);
    const EntityId tid = register_external_vehicle(p, td);
    check(tid != INVALID_ID && p.ensure_actor_slot(tid, false).valid(), "FL2: far traffic on carrier 84");
    for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
    const SlotHandle repl = p.lease_slot(SlotPoolKind::Vehicle, 999, 119, blk(0, 1), 0.0f);
    check(p.find_actor(tid) == nullptr && repl.valid() && p.native_item_of(repl) == 84,
          "FL2: invisible traffic at -60b retires cleanly, freeing sole carrier 84 for incoming car");

    // Visible while leaving, then hidden 300 ticks -> ambient retires while permanent sleeper survives!
    check(p.init({}, make_default_pool_manifest()), "FL3: init");
    ActorSpawnDesc amb{}; amb.entity_id = 1; amb.pos = blk(0, -24); amb.ambient = true; amb.object_id = 1;
    ActorSpawnDesc perm{}; perm.entity_id = 2; perm.pos = blk(0, -24); perm.ambient = false; perm.object_id = 1;
    p.register_actor(amb); p.register_actor(perm);
    p.tick({}, 1);
    CameraView cv{}; cv.focus_pos = cv.eye_pos = blk(0, 36); cv.forward_z = -1.0f;
    p.tick(cv, 2);
    cv.forward_z = 1.0f;
    for (uint64_t t = 3; t <= 302; ++t) p.tick(cv, t);
    check(p.find_actor(1) == nullptr && p.find_actor(2) != nullptr && p.active_actor_count() == 0,
          "FL3: visible-then-hidden ambient actor retires cleanly within 300 ticks; permanent sleeper preserved");

    // Hazard-clear approach route (pressure3.cpp): add & clear PIN_VEHICLE_HAZARD still arrives at x=0 on tick 2048!
    check(p.init({}, make_default_pool_manifest()), "FL4: init");
    ActorRoute rt{}; rt.waypoints = {{blk(64)}, {blk(0)}}; rt.speed_u_per_tick = 32.0f;
    ActorSpawnDesc app{}; app.entity_id = 1; app.route_id = p.add_route(rt); app.object_id = 1;
    p.register_actor(app);
    p.add_pin_flags(1, PIN_VEHICLE_HAZARD);
    p.clear_pin_flags(1, PIN_VEHICLE_HAZARD);
    for (uint64_t t = 1; t <= 2048; ++t) p.tick({}, t);
    check(p.find_actor(1)->pos.x == 0 && p.find_actor(1)->tier == SimTier::Tier0,
          "FL4: hazard-clear approach route still wakes and arrives at x=0 Tier 0 on tick 2048");
}

// ============================================================================
// Probe 9: Findings M, P, Q, 11 - Grid clear, macro-OOB, 20k distinct routes,
//          50k churn (reserve 1!), 20k sync crossings, 20k due events
//          (cost.cpp:30-40, motion.cpp, uncapped.cpp UNWEAKENED)
// ============================================================================
void probe_scale_routes_due_and_grid() {
    std::printf("--- probe_scale_routes_due_and_grid (Findings M, P, Q, 11) ---\n");

    // M: Grid clear & release_storage never alias prior GridNodeId.
    {
        SpatialGrid g; g.set_center({});
        const GridNodeId h1 = g.insert(GridCategory::Pedestrians, 1, 0, {});
        g.clear();
        const GridNodeId h2 = g.insert(GridCategory::Pedestrians, 2, 0, {});
        g.release_storage();
        const GridNodeId h3 = g.insert(GridCategory::Pedestrians, 3, 0, {});
        check(h1 != h2 && h2 != h3 && h1 != h3 && !g.remove(h1) && !g.remove(h2) && g.get(h3) != nullptr,
              "FM: SpatialGrid::clear() and release_storage() never alias prior GridNodeId");
    }

    // Finding 11 (cost.cpp:30-40 UNWEAKENED): 200 vs 20,000 DISTINCT approaching routes over 120 ticks!
    auto run_distinct_routes = [](int n, uint64_t& out_allocs, double& out_avg_ms, double& out_max_ms) {
        std::unique_ptr<PopulationManager> p_up_14(new PopulationManager()); PopulationManager& p = *p_up_14;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(21000, 21000, 1);
        for (int i = 1; i <= n; ++i) {
            ActorRoute rt{}; rt.speed_u_per_tick = 22.0f;
            rt.waypoints = {{{70000 + i, 0, 0}}, {{0, 0, i}}};
            ActorSpawnDesc d{}; d.entity_id = i; d.route_id = p.add_route(rt); d.object_id = 1;
            p.register_actor(d);
        }
        double sum = 0.0, mx = 0.0;
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        for (uint64_t t = 1; t <= 120; ++t) {
            const auto t0 = Clock::now();
            p.tick({}, t);
            const double dt = ms_since(t0, Clock::now());
            sum += dt; if (dt > mx) mx = dt;
        }
        out_allocs = g_alloc_calls.load(std::memory_order_relaxed) - c0;
        out_avg_ms = sum / 120.0;
        out_max_ms = mx;
        return p.active_actor_count() == 0;
    };
    uint64_t a200 = 0, a20k = 0;
    double avg200 = 0, max200 = 0, avg20k = 0, max20k = 0;
    const bool ok_r200 = run_distinct_routes(200, a200, avg200, max200);
    const bool ok_r20k = run_distinct_routes(20000, a20k, avg20k, max20k);
    std::printf("  F11 distinct routes: 200=%.4f/%.4f ms (alloc=%llu), 20k=%.4f/%.4f ms (alloc=%llu)\n",
                avg200, max200, static_cast<unsigned long long>(a200),
                avg20k, max20k, static_cast<unsigned long long>(a20k));
#if defined(NDEBUG)
    check(ok_r200 && ok_r20k && a200 == 0 && a20k == 0 && max20k < 0.5,
          "F11: 20,000 distinct approaching routes stay < 0.5 ms max with 0 allocations (release)");
#else
    check(ok_r200 && ok_r20k && a200 == 0 && a20k == 0 && max20k < 5.0,
          "F11: 20,000 distinct approaching routes run with 0 allocations within debug ceiling");
#endif

    // P1 (uncapped.cpp): 512 steady routed peds t31..330 make 0 allocations!
    {
        std::unique_ptr<PopulationManager> p_up_15(new PopulationManager()); PopulationManager& p = *p_up_15;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(600, 64, 1);
        ActorRoute rt{}; rt.speed_u_per_tick = 24.0f;
        rt.waypoints = {{blk(-8, 0)}, {blk(8, 0)}};
        const uint32_t rid = p.add_route(rt);
        for (int i = 1; i <= 512; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.route_id = rid;
            d.route_phase = static_cast<double>(i * 7); d.object_id = 1;
            p.register_actor(d);
        }
        for (uint64_t t = 1; t <= 30; ++t) p.tick({}, t);
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        for (uint64_t t = 31; t <= 330; ++t) p.tick({}, t);
        const uint64_t da = g_alloc_calls.load(std::memory_order_relaxed) - c0;
        check(da == 0 && p.active_actor_count() > 0,
              "FP1: 512 steady routed peds make 0 heap allocations over 300 ticks");
    }

    // P2 (motion.cpp:142-148 UNWEAKENED): 50,000 routed churn cycles with reserve_world(1, 1, 1)!
    {
        std::unique_ptr<PopulationManager> p_up_16(new PopulationManager()); PopulationManager& p = *p_up_16;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(1, 1, 1);
        ActorRoute rt{}; rt.speed_u_per_tick = 24.0f;
        rt.waypoints = {{blk(64)}, {blk(0)}};
        const uint32_t rid = p.add_route(rt);
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        for (int i = 1; i <= 50000; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.route_id = rid; d.object_id = 1;
            p.register_actor(d);
            p.unregister_actor(i);
        }
        const auto t0 = Clock::now();
        p.tick({}, 1);
        const double drain_ms = ms_since(t0, Clock::now());
        const uint64_t da = g_alloc_calls.load(std::memory_order_relaxed) - c0;
        check(da == 0 && p.alive_actor_count() == 0 && drain_ms < 2.0,
              "FP2: 50,000 routed churn cycles (reserve 1,1,1) make 0 allocations and drain cleanly");
    }

    // P3 (motion.cpp UNWEAKENED): 20k synchronized distant & local route crossings (150 ticks each)!
    for (int local_mode = 0; local_mode < 2; ++local_mode) {
        std::unique_ptr<PopulationManager> p_up_17(new PopulationManager()); PopulationManager& p = *p_up_17;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(21000, 256, 1);
        ActorRoute rt{}; rt.speed_u_per_tick = 64.0f;
        if (local_mode == 0) rt.waypoints = {{blk(120, 0)}, {blk(150, 0)}};
        else rt.waypoints = {{blk(2, 0)}, {blk(12, 0)}};
        const uint32_t rid = p.add_route(rt);
        for (int i = 1; i <= 20000; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.route_id = rid; d.object_id = 1;
            p.register_actor(d);
        }
        if (local_mode == 1) {
            for (int i = 20001; i <= 20384; ++i) {
                ActorSpawnDesc d{}; d.entity_id = i; d.pos = blk(0); d.object_id = 1;
                p.register_actor(d);
            }
        }
        p.tick({}, 1);
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        double max_ms = 0.0;
        for (uint64_t t = 2; t <= 151; ++t) {
            const auto t0 = Clock::now();
            p.tick({}, t);
            const double dt = ms_since(t0, Clock::now());
            if (dt > max_ms) max_ms = dt;
        }
        const uint64_t da = g_alloc_calls.load(std::memory_order_relaxed) - c0;
        const bool ok_sync = (da == 0) &&
                             (local_mode == 0 ? p.active_actor_count() == 0
                                              : p.active_actor_count() <= 400) &&
#if defined(NDEBUG)
                             (max_ms < 1.0);
#else
                             (max_ms < 15.0);
#endif
        check(ok_sync, local_mode == 0 ? "FP3: 20k synchronized distant route crossing (150t): 0 allocs, 0 active"
                                       : "FP3: 20k synchronized local route crossing (150t): 0 allocs, bounded active");
    }

    // P4 (motion.cpp UNWEAKENED): 20,000 simultaneous due events + full retirement within 300 ticks!
    {
        std::unique_ptr<PopulationManager> p_up_18(new PopulationManager()); PopulationManager& p = *p_up_18;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(21000, 256, 1);
        for (int i = 1; i <= 20000; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.ambient = true; d.pos = blk(0); d.object_id = 1;
            p.register_actor(d);
            p.schedule_event(10, i, 1);
        }
        p.tick({}, 1);
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        p.tick({}, 10);
        const uint64_t da = g_alloc_calls.load(std::memory_order_relaxed) - c0;
        const size_t fired = p.fired_events_this_tick().size();
        const uint32_t act10 = p.active_actor_count();
        CameraView away{}; away.focus_pos = away.eye_pos = blk(0, 100);
        for (uint64_t t = 11; t <= 310; ++t) p.tick(away, t);
        check(fired == 20000 && act10 <= 400 && da == 0 && p.alive_actor_count() == 0 && p.active_actor_count() == 0,
              "FP4: 20,000 due events fire on tick 10 (0 allocs, bounded active) and retire completely in 300 ticks");
    }

    // Q (uncapped.cpp UNWEAKENED): 1k vs 51k distant 20-block oversized zone window shifts!
    auto run_zone_shift = [](int extra) -> double {
        SpatialGrid g;
        g.reserve(static_cast<size_t>(1000 + extra + 16), 2048);
        g.set_window_origin({});
        const int32_t ext = 20 * BLOCK_UNITS;
        for (int i = 0; i < 1000; ++i) {
            g.insert(GridCategory::Zones, i + 1, i,
                     WorldPos{((i % 40) - 20) * 16ll * BLOCK_UNITS, 0, ((i / 40) - 12) * 16ll * BLOCK_UNITS},
                     ext, 512, ext);
        }
        for (int i = 0; i < extra; ++i) {
            g.insert(GridCategory::Zones, 10000 + i, 10000 + i,
                     WorldPos{(200 + (i % 250) * 24) * BLOCK_UNITS, 0, (200 + (i / 250) * 24) * BLOCK_UNITS},
                     ext, 512, ext);
        }
        double mx = 0.0;
        for (int t = 0; t < 150; ++t) {
            const auto t0 = Clock::now();
            g.set_window_origin(WorldPos{(t & 1) ? 0 : CELL_UNITS, 0, 0});
            const double dt = ms_since(t0, Clock::now());
            if (dt > mx) mx = dt;
        }
        return mx;
    };
    const double z1k = run_zone_shift(0);
    const double z51k = run_zone_shift(50000);
    std::printf("  FQ oversized 20b zone shift max: 1k=%.4f ms, 51k=%.4f ms\n", z1k, z51k);
#if defined(NDEBUG)
    check(z51k < 0.15, "FQ: 51k distant 20-block oversized zone shifts stay < 0.15 ms max (release)");
#else
    check(z51k < 2.0, "FQ: 51k distant 20-block oversized zone shifts stay within debug ceiling");
#endif
}

// ============================================================================
// Probe 10: Round 5 Wiring Blockers 1-6 and Findings 7, 9, 10, 11, 12
//           (round-4 edge, burst, and registry probes UNWEAKENED)
// ============================================================================
void probe_round5_wiring_and_edges() {
    std::printf("--- probe_round5_wiring_and_edges (Round 5 Blockers 1-6 & Findings 7,9-12) ---\n");

    struct PeakBridge : NativeSlotBridge {
        int live = 0, peak = 0, last_item = -1, last_obj = -1, clears = 0;
        void on_acquire(int16_t item, EntityId, int16_t obj, WorldPos, float, uint16_t, float) override {
            last_item = item;
            last_obj = obj;
            ++live;
            if (live > peak) peak = live;
        }
        void quiesce_callbacks(int16_t, EntityId) override { --live; }
        void invalidate_draw_cache(int16_t) override { ++clears; }
    };

    auto make_hostile = [](EntityId id, int64_t x, bool engaged) {
        ActorSpawnDesc a{};
        a.entity_id = id;
        a.kind = ActorKind::HostileCreature;
        a.pool_kind = SlotPoolKind::Pedestrian;
        a.object_id = 10;
        a.pos = WorldPos{x, 0, 0};
        if (engaged) a.pin_flags = PIN_HOSTILE_ENGAGED;
        return a;
    };

    // Blocker 1: pop.reset() preserves active ExternalVehicle reservations (no double-booking item 129);
    //            ScopedExternalReservationGuard cleans up deterministically on scope exit.
    {
        std::unique_ptr<PopulationManager> p_up_19(new PopulationManager()); PopulationManager& p = *p_up_19;
        check(p.init({}, make_default_pool_manifest()), "R5-B1: init");
        PopulationItemReservationBackend be(p);
        const VehicleHandle h{7, 1};
        check(be.reserve(h, 129), "R5-B1: reserve item 129");
        ExternalVehicleDesc vd{};
        vd.handle = h; vd.role = VehicleRoleKind::OwnedOrOneOff; vd.reserved_native_item = 129; vd.object_id = 119;
        check(register_external_vehicle(p, vd) != INVALID_ID, "R5-B1: attach external vehicle on 129");

        p.reset();  // Independent reset MUST NOT split ownership of 129!
        check(be.owner_of(129) == h && p.has_external_vehicle_reservations(),
              "R5-B1: pop.reset() preserves external reservation on item 129");
        const SlotHandle sh = p.lease_slot(SlotPoolKind::Vehicle, 99, 139, {}, 0.0f);
        check(sh.valid() && p.native_item_of(sh) != 129,
              "R5-B1: post-reset vehicle lease never double-books reserved item 129");
        check(p.release_slot(sh), "R5-B1: release non-129 lease");
        check(be.release(h, 129) && !be.owner_of(129).valid(), "R5-B1: explicit backend release clears 129");

        {
            ScopedExternalReservationGuard guard(be);
            check(be.reserve(VehicleHandle{8, 1}, 84), "R5-B1: guarded reserve 84");
        }
        check(!be.owner_of(84).valid() && p.slots_used(SlotPoolKind::Vehicle) == 0,
              "R5-B1: ScopedExternalReservationGuard releases reservations cleanly on scope exit");
    }

    // Blocker 2: Bi-directional external handle uniqueness, stale fixed replay rejection, external_vehicles_only.
    {
        std::unique_ptr<PopulationManager> p_up_20(new PopulationManager()); PopulationManager& p = *p_up_20;
        check(p.init({}, make_default_pool_manifest()), "R5-B2: init");
        PopulationItemReservationBackend be(p);
        const VehicleHandle h{10, 1};
        check(be.reserve(h, 84), "R5-B2: reserve 84 for h");
        check(!be.reserve(h, 85), "R5-B2: second backend reservation for same handle rejected");
        ExternalVehicleDesc d1{};
        d1.handle = h; d1.role = VehicleRoleKind::OwnedOrOneOff; d1.reserved_native_item = 84; d1.object_id = 119;
        const EntityId e1 = register_external_vehicle(p, d1);
        check(e1 != INVALID_ID, "R5-B2: attach h on 84");

        ExternalVehicleDesc d2{};
        d2.handle = h; d2.entity_id = 555; d2.role = VehicleRoleKind::OwnedOrOneOff;
        d2.reserved_native_item = -1; d2.object_id = 119;
        check(register_external_vehicle(p, d2) == INVALID_ID,
              "R5-B2: duplicate pooled actor on same external handle with alternate entity_id 555 rejected");
        check(be.release(h, 84) && p.find_actor(e1) == nullptr && p.alive_actor_count() == 0,
              "R5-B2: release detaches actor cleanly with zero stale pooled actors");

        // Stale fixed descriptor replay on 239 after backend reset must NOT claim Free item 239!
        const VehicleHandle old_fix{20, 1};
        check(be.reserve(old_fix, 239), "R5-B2: reserve 239");
        be.reset();
        ExternalVehicleDesc stale_fix{};
        stale_fix.handle = old_fix; stale_fix.role = VehicleRoleKind::FixedResident;
        stale_fix.reserved_native_item = 239; stale_fix.object_id = 139;
        check(register_external_vehicle(p, stale_fix) == INVALID_ID,
              "R5-B2: stale fixed external descriptor replay on Free item 239 rejected");
        const VehicleHandle fresh_fix{21, 1};
        check(be.reserve(fresh_fix, 239), "R5-B2: fresh reservation on 239 still succeeds");
        be.reset();

        // external_vehicles_only mode blocks local/ambient vehicles while allowing external vehicles & peds.
        PopulationConfig ext_cfg = p.config();
        ext_cfg.external_vehicles_only = true;
        p.set_config(ext_cfg);
        ActorSpawnDesc local_car{};
        local_car.entity_id = 9001; local_car.kind = ActorKind::Vehicle;
        local_car.pool_kind = SlotPoolKind::Vehicle; local_car.object_id = 139;
        check(!p.register_actor(local_car), "R5-B2: external_vehicles_only rejects local vehicle registration");
        AmbientSpawnSite veh_site{};
        veh_site.site_id = 1; veh_site.kind = ActorKind::Vehicle; veh_site.pool_kind = SlotPoolKind::Vehicle;
        veh_site.object_id = 139; veh_site.pos = blk(0, -24);
        check(p.add_spawn_site(veh_site), "R5-B2: add vehicle site");
        p.tick({}, 1);
        check(p.alive_actor_count() == 0, "R5-B2: external_vehicles_only skips ambient vehicle site spawning");
    }

    // Blocker 3: Raw lease object validation (zero sentinel + vehicle object on DriverHandover + external eid).
    {
        PeakBridge b;
        std::unique_ptr<PopulationManager> p_up_21(new PopulationManager()); PopulationManager& p = *p_up_21;
        check(p.init({}, make_default_pool_manifest(), &b), "R5-B3: init");
        ExternalVehicleDesc d{}; d.handle = VehicleHandle{1, 1}; d.object_id = 119;
        const EntityId e = register_external_vehicle(p, d);
        check(e != INVALID_ID, "R5-B3: register external car");
        const SlotHandle z = p.lease_slot(SlotPoolKind::Vehicle, e, 0, {}, 0.0f);
        check(!z.valid() && b.last_obj == -1, "R5-B3: lease_slot(Vehicle, e, 0) rejected without touching bridge");
        p.tick({}, 1);
        check(b.last_obj == 119 && p.snapshot().native_items.size() == 1 &&
              p.snapshot().native_items[0].object_id == 119,
              "R5-B3: subsequent tick activates vehicle with true object_id 119");

        // Zero object_id on ExternalVehicleDesc rejected directly.
        ExternalVehicleDesc bad_zero{}; bad_zero.handle = VehicleHandle{2, 1}; bad_zero.object_id = 0;
        check(register_external_vehicle(p, bad_zero) == INVALID_ID, "R5-B3: ExternalVehicleDesc object_id=0 rejected");

        // Raw DriverHandover lease with vehicle object 139 or reserved external vehicle eid rejected!
        p.reset();
        b = PeakBridge{};
        PopulationItemReservationBackend be(p);
        const VehicleHandle pat{3, 1};
        check(be.reserve(pat, 84), "R5-B3: reserve 84");
        const EntityId peid = external_vehicle_entity_id(pat);
        const SlotHandle raw_drv = p.lease_slot(SlotPoolKind::DriverHandover, peid, 139, {}, 0.0f);
        const SlotHandle raw_drv_obj = p.lease_slot(SlotPoolKind::DriverHandover, 77777, 139, {}, 0.0f);
        const SlotHandle raw_drv_ok_obj_ext_eid = p.lease_slot(SlotPoolKind::DriverHandover, peid, 7, {}, 0.0f);
        check(!raw_drv.valid() && !raw_drv_obj.valid() && !raw_drv_ok_obj_ext_eid.valid() &&
              b.last_item == -1 && b.last_obj == -1,
              "R5-B3: raw DriverHandover lease with vehicle object 139 or reserved vehicle eid rejected before bridge");
        ExternalVehicleDesc ok_pat{}; ok_pat.handle = pat; ok_pat.reserved_native_item = 84; ok_pat.object_id = 139;
        check(register_external_vehicle(p, ok_pat) != INVALID_ID, "R5-B3: attaching pat on 84 succeeds cleanly");
        be.reset();
    }

    // Blocker 4: Hostile bridge activation peak <= 64, direct ensure cap, preleased distant hostiles cap 20.
    {
        PeakBridge b;
        std::unique_ptr<PopulationManager> p_up_22(new PopulationManager()); PopulationManager& p = *p_up_22;
        check(p.init({}, make_default_pool_manifest(), &b), "R5-B4: init");
        bool reg_ok = true;
        for (int i = 1; i <= 64; ++i) reg_ok = reg_ok && p.register_actor(make_hostile(i, 5120, false));
        check(reg_ok, "R5-B4: reg 64 unengaged");
        for (uint64_t t = 1; t <= 6; ++t) p.tick({}, t);
        check(b.live == 64 && b.peak == 64, "R5-B4: warm 64 unengaged");
        for (int i = 65; i <= 96; ++i) reg_ok = reg_ok && p.register_actor(make_hostile(i, 0, true));
        check(reg_ok, "R5-B4: reg 32 engaged");
        p.tick({}, 7);
        check(b.peak == 64 && b.live == 64 && p.snapshot().native_items.size() == 64 && p.grid().indexed_count() == 64,
              "R5-B4: 32 engaged entrants replace 32 incumbents with bridge peak==64 (never 96)");

        check(p.register_actor(make_hostile(97, 0, true)), "R5-B4: reg 97th engaged");
        const SlotHandle h97 = p.ensure_actor_slot(97, false);
        check(!h97.valid() && b.live == 64 && p.grid().indexed_count() == 64,
              "R5-B4: ensure_actor_slot(97, false) rejected at hostile cap 64");
        p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
        check(b.live == 32 && p.snapshot().native_items.size() == 32 && p.grid().indexed_count() == 32,
              "R5-B4: rebase keeps 32 engaged and drops 32 unengaged cleanly");

        p.reset();
        b = PeakBridge{};
        bool pre_ok = true;
        for (int i = 1; i <= 96; ++i) {
            pre_ok = pre_ok && p.lease_slot(SlotPoolKind::Pedestrian, i, 10, {}, 0.0f).valid();
            pre_ok = pre_ok && p.register_actor(make_hostile(i, 100000, false));
        }
        check(pre_ok, "R5-B4: prelease & adopt 96 far hostiles");
        PopulationConfig c20 = p.config(); c20.max_active_hostiles = 20; p.set_config(c20);
        for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
        check(b.live == 0 && p.grid().indexed_count() == 0 && p.snapshot().native_items.empty(),
              "R5-B4: 96 preleased distant hostiles cap 20 release cleanly to 0 live/grid/published");
    }

    // Blocker 5: Generation rollover inside live preemption (0 cycles vs 65534 cycles identical).
    for (int cycles : {0, 65534}) {
        PeakBridge b;
        std::unique_ptr<PopulationManager> p_up_23(new PopulationManager()); PopulationManager& p = *p_up_23;
        PoolManifest m{}; m.add_slot(1, SlotPoolKind::Pedestrian, 1);
        check(p.init({}, m, &b), "R5-B5: init 1-slot");
        for (int i = 0; i < cycles; ++i) {
            const SlotHandle th = p.lease_slot(SlotPoolKind::Pedestrian, 10, 1, {}, 0.0f);
            if (!th.valid() || !p.release_slot(th)) { check(false, "R5-B5: cycle lease/release"); break; }
        }
        check(p.register_actor(make_hostile(1, 5120, false)), "R5-B5: reg incumbent");
        p.tick({}, 1);
        const SlotHandle old = p.find_actor(1)->slot_handle;
        check(old.valid(), "R5-B5: incumbent slotted");
        check(p.register_actor(make_hostile(2, 0, true)), "R5-B5: reg engaged preemptor");
        p.tick({}, 2);
        const WorldActor* a2 = p.find_actor(2);
        const bool ok_pre = (b.live == 1 && p.grid().indexed_count() == 1 &&
                             p.snapshot().native_items.size() == 1 && p.active_actor_count() == 1 &&
                             a2 != nullptr && a2->tier == SimTier::Tier0 && a2->slot_handle.valid() &&
                             !a2->in_sleep_list && !p.resolve_slot(old));
        p.tick({}, 3);
        check(ok_pre && p.snapshot().native_items.size() == 1,
              cycles == 0 ? "R5-B5: preemption at gen=1 coherent on same & next tick"
                          : "R5-B5: preemption at gen=65535 rollover coherent on same & next tick");
    }

    // Blocker 6: Ordinary local route supercell lookup + global route fairness under 256 local routes.
    for (int local_n : {-1, 0, 256}) {
        std::unique_ptr<PopulationManager> p_up_24(new PopulationManager()); PopulationManager& p = *p_up_24;
        check(p.init({}, make_default_pool_manifest()), "R5-B6: init");
        ActorRoute rt{}; rt.speed_u_per_tick = 256.0f;
        rt.waypoints = {{{81920, 0, 0}}, {{0, 0, 0}, 120}};
        if (local_n >= 0) rt.waypoints.push_back({{5000000, 0, 0}});
        ActorSpawnDesc a{}; a.entity_id = 1; a.route_id = p.add_route(rt); a.object_id = 1;
        check(p.register_actor(a), "R5-B6: reg arriving actor");
        bool decoy_ok = true;
        for (int i = 0; i < local_n; ++i) {
            ActorRoute q{}; q.waypoints = {{{56000 + i, 0, 0}}, {{61000 + i, 0, 0}}};
            ActorSpawnDesc la{}; la.entity_id = static_cast<EntityId>(i + 2);
            la.route_id = p.add_route(q); la.object_id = 1;
            decoy_ok = decoy_ok && p.register_actor(la);
        }
        check(decoy_ok, "R5-B6: reg local decoys");
        int seen = 0;
        for (uint64_t t = 1; t <= 440; ++t) {
            p.tick({}, t);
            if (t >= 320 && p.find_actor(1)->tier != SimTier::Tier3) ++seen;
        }
        check(seen == 121 && p.find_actor(1)->pos.x == 0,
              local_n < 0 ? "R5-B6: ordinary local approaching route arrives 121/121"
                          : (local_n == 0 ? "R5-B6: global approaching route arrives 121/121"
                                          : "R5-B6: global route arrives 121/121 despite 256 busy local routes"));
    }

    // Finding 7: Ordinary close unengaged threat & 64 engaged threats behind 96 peds (300/300).
    for (int eng_mode = 0; eng_mode < 2; ++eng_mode) {
        const bool eng = (eng_mode == 1);
        PeakBridge b;
        std::unique_ptr<PopulationManager> p_up_25(new PopulationManager()); PopulationManager& p = *p_up_25;
        check(p.init({}, make_default_pool_manifest(), &b), "R5-F7: init");
        bool ped_ok = true;
        for (int i = 1; i <= 96; ++i) {
            ActorSpawnDesc a{}; a.entity_id = i; a.pos = WorldPos{5120, 0, 0}; a.object_id = 1;
            ped_ok = ped_ok && p.register_actor(a);
        }
        check(ped_ok, "R5-F7: reg 96 peds");
        for (uint64_t t = 1; t <= 8; ++t) p.tick({}, t);
        check(b.live == 96, "R5-F7: 96 peds live");
        const int n_h = eng ? 64 : 1;
        bool hos_ok = true;
        for (int i = 1; i <= n_h; ++i) hos_ok = hos_ok && p.register_actor(make_hostile(96 + i, 0, eng));
        check(hos_ok, "R5-F7: reg hostiles");
        b.clears = 0;
        int shown_all = 0, phys_rel_t9 = 0;
        for (uint64_t t = 9; t <= 308; ++t) {
            p.tick({}, t);
            if (t == 9) phys_rel_t9 = b.clears;
            bool all_ok = true;
            for (int i = 1; i <= n_h; ++i) {
                const WorldActor* ha = p.find_actor(static_cast<EntityId>(96 + i));
                if (!ha || ha->tier == SimTier::Tier3) { all_ok = false; break; }
            }
            if (all_ok) ++shown_all;
        }
        check(shown_all == 300 && (!eng ? phys_rel_t9 == 1 : phys_rel_t9 <= 64),
              eng ? "R5-F7: ALL 64 engaged hostiles behind 96 peds visible 300/300"
                  : "R5-F7: ordinary close unengaged threat behind 96 peds preempts ped and stays visible 300/300");
    }

    // Finding 9: ParkedCommon->Traffic retirement, Traffic->ParkedCommon velocity zeroing, PlayerDriven pin persistence.
    {
        std::unique_ptr<PopulationManager> p_up_26(new PopulationManager()); PopulationManager& p = *p_up_26;
        check(p.init({}, make_default_pool_manifest()), "R5-F9: init");
        ExternalVehicleDesc d{}; d.handle = VehicleHandle{1, 1}; d.object_id = 119; d.pos = blk(0, -120);
        EntityId id = register_external_vehicle(p, d);
        check(id != INVALID_ID && update_external_vehicle_role(p, id, d.handle, VehicleRoleKind::Traffic),
              "R5-F9: parked->traffic transition");
        for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
        check(p.find_actor(id) == nullptr, "R5-F9: sleeping parked->traffic at -120b retires cleanly within 300 ticks");

        p.reset();
        ActorRoute rt{}; rt.waypoints = {{{0, 0, 0}}, {{0, 0, 4096}}}; rt.speed_u_per_tick = 32.0f;
        d.pos = {}; d.role = VehicleRoleKind::Traffic; d.route_id = p.add_route(rt);
        id = register_external_vehicle(p, d);
        check(id != INVALID_ID, "R5-F9: reg moving traffic");
        p.tick({}, 10);
        check(update_external_vehicle_role(p, id, d.handle, VehicleRoleKind::ParkedCommon), "R5-F9: park traffic");
        p.tick({}, 25);
        const WorldActor* ap = p.find_actor(id);
        check(ap != nullptr && ap->pos.z == 320 && ap->vz == 0.0f &&
              !p.snapshot().native_items.empty() && p.snapshot().native_items[0].vz == 0.0f,
              "R5-F9: Traffic->ParkedCommon zeroes velocity in actor and snapshot at z=320");

        p.reset();
        d.route_id = p.add_route(rt);
        id = register_external_vehicle(p, d);
        check(id != INVALID_ID, "R5-F9: reg traffic for player");
        p.tick({}, 10);
        check(update_external_vehicle_role(p, id, d.handle, VehicleRoleKind::PlayerDriven), "R5-F9: player driven");
        check(p.set_pin_flags(id, PIN_NONE), "R5-F9: clear generic pins");
        p.tick({}, 25);
        ap = p.find_actor(id);
        check(ap != nullptr && (ap->pin_flags & PIN_PLAYER_VEHICLE) != 0u && ap->pos.z == 320,
              "R5-F9: PlayerDriven preserves PIN_PLAYER_VEHICLE and stays parked at z=320 after clear");
    }

    // Finding 10: Dormant Classic reserved ParkedCommon + HD sideways yaw-rotated car + 2,000 stacked Classic sites.
    {
        std::unique_ptr<PopulationManager> p_up_27(new PopulationManager()); PopulationManager& p = *p_up_27;
        PopulationConfig c{}; c.classic_mode = true;
        check(p.init(c, make_default_pool_manifest()), "R5-F10: init Classic");
        ExternalVehicleDesc d{}; d.handle = VehicleHandle{1, 1}; d.role = VehicleRoleKind::ParkedCommon;
        d.pos = WorldPos{0, 0, -24576};
        check(p.reserve_external_vehicle_item(1, 1, 84), "R5-F10: reserve 84");
        d.reserved_native_item = 84;
        check(register_external_vehicle(p, d) != INVALID_ID, "R5-F10: reg dormant Classic car");
        AmbientSpawnSite s{}; s.site_id = 1; s.object_id = 1; s.pos = d.pos;
        check(p.add_spawn_site(s), "R5-F10: add same-point ped site");
        p.tick({}, 1);
        CameraView arrive{}; arrive.eye_pos = arrive.focus_pos = d.pos;
        p.tick(arrive, 2);
        check(p.snapshot().native_items.size() == 1,
              "R5-F10: dormant Classic reserved ParkedCommon blocks same-point ped spawn");
        // Blocker A: raw init() must reject while item 84 external reservation is still live!
        check(!p.init({}, make_default_pool_manifest()),
              "R6-BA: init() rejected while external reservation 84 is live");
        p.reset_external_vehicle_reservations();

        check(p.init({}, make_default_pool_manifest()), "R5-F10: init HD");
        d.reserved_native_item = -1; d.yaw_rad = 1.5707963f; d.half_z = 1900; d.pos.x = 1500;
        check(register_external_vehicle(p, d) != INVALID_ID && p.add_spawn_site(s), "R5-F10: reg sideways car");
        p.tick({}, 1);
        check(p.snapshot().spawns_this_tick == 0 && p.snapshot().tier2_crowd.size() == 1,
              "R5-F10: HD sideways yaw=pi/2 half_z=1900 vehicle at x=1500 blocks ped spawn at x=0");

        check(p.init(c, make_default_pool_manifest()), "R5-F10: init Classic 2000 sites");
        AmbientSpawnSite st{}; st.pos = WorldPos{0, 0, -24576}; st.object_id = 1;
        for (int i = 1; i <= 2000; ++i) { st.site_id = i; p.add_spawn_site(st); }
        p.tick({}, 1);
        double mx = 0.0;
        for (uint64_t t = 2; t <= 11; ++t) {
            const auto t0 = Clock::now();
            p.tick({}, t);
            const double dt = ms_since(t0, Clock::now());
            if (dt > mx) mx = dt;
        }
#if defined(NDEBUG)
        check(p.alive_actor_count() == 1 && mx < 0.25,
              "R5-F10: 2,000 stacked Classic sites stay live==1 and < 0.25 ms max (release)");
#else
        check(p.alive_actor_count() == 1 && mx < 5.0,
              "R5-F10: 2,000 stacked Classic sites stay live==1 within debug ceiling");
#endif
    }

    // Finding 11: Switching to Classic via set_config and rebase drops Tier 2 immediately!
    {
        std::unique_ptr<PopulationManager> p_up_28(new PopulationManager()); PopulationManager& p = *p_up_28;
        check(p.init({}, make_default_pool_manifest()), "R5-F11: init");
        ActorSpawnDesc a{}; a.entity_id = 1; a.pos = WorldPos{24576, 0, 0}; a.object_id = 1;
        check(p.register_actor(a), "R5-F11: reg Tier 2 ped");
        p.tick({}, 1);
        check(p.snapshot().tier2_crowd.size() == 1, "R5-F11: HD publishes 1 Tier 2 ped");
        PopulationConfig c = p.config(); c.classic_mode = true; p.set_config(c);
        const bool ok_cfg = p.snapshot().classic_or_no_rock && p.snapshot().tier2_crowd.empty();
        p.on_origin_rebase(origin_for_world({}), p.epoch() + 1);
        const bool ok_reb = p.snapshot().tier2_crowd.empty();
        p.tick({}, 2);
        check(ok_cfg && ok_reb && p.snapshot().tier2_crowd.empty(),
              "R5-F11: Classic switch via set_config and rebase immediately publishes 0 Tier 2");
    }

    // Finding 12: Extreme 20,000 all-engaged hostiles in 1 bucket (0 cold & steady allocs, < 0.5 ms release!).
    for (int n : {64, 2000, 20000}) {
        std::unique_ptr<PopulationManager> p_up_29(new PopulationManager()); PopulationManager& p = *p_up_29;
        check(p.init({}, make_default_pool_manifest()), "R5-F12: init");
        p.reserve_world(static_cast<size_t>(n), 512, 1);
        for (int i = 1; i <= n; ++i) {
            ActorSpawnDesc d{}; d.kind = ActorKind::HostileCreature; d.entity_id = i; d.object_id = 10;
            d.pos = WorldPos{(i % 140) * 24, 0, (i / 140) * 24};
            d.pin_flags = PIN_HOSTILE_ENGAGED;
            p.register_actor(d);
        }
        const uint64_t c0 = g_alloc_calls.load(std::memory_order_relaxed);
        const auto ct0 = Clock::now();
        p.tick({}, 1);
        const double cold_ms = ms_since(ct0, Clock::now());
        const uint64_t cold_allocs = g_alloc_calls.load(std::memory_order_relaxed) - c0;

        const uint64_t s0 = g_alloc_calls.load(std::memory_order_relaxed);
        double max_ms = 0.0;
        uint64_t nat_sum = 0;
        for (uint64_t t = 2; t <= 41; ++t) {
            const auto st0 = Clock::now();
            p.tick({}, t);
            const double dt = ms_since(st0, Clock::now());
            if (dt > max_ms) max_ms = dt;
            nat_sum += p.snapshot().native_items.size();
        }
        const uint64_t steady_allocs = g_alloc_calls.load(std::memory_order_relaxed) - s0;
        if (n == 20000) {
            std::printf("  R5-F12 20k all-engaged: cold=%.4f ms (alloc=%llu), steady_max=%.4f ms (alloc=%llu), avg_nat=%llu\n",
                        cold_ms, static_cast<unsigned long long>(cold_allocs),
                        max_ms, static_cast<unsigned long long>(steady_allocs),
                        static_cast<unsigned long long>(nat_sum / 40));
        }
#if defined(NDEBUG)
        check(cold_allocs == 0 && steady_allocs == 0 && (nat_sum / 40) == 64 && cold_ms < 0.5 && max_ms < 0.5,
              n == 20000 ? "R5-F12: 20,000 all-engaged hostiles: 0 cold/steady allocs, 64 nat, < 0.5 ms (release)"
                         : "R5-F12: engaged burst: 0 cold/steady allocs, 64 nat, < 0.5 ms (release)");
#else
        check(cold_allocs == 0 && steady_allocs == 0 && (nat_sum / 40) == 64 && max_ms < 5.0,
              n == 20000 ? "R5-F12: 20,000 all-engaged hostiles: 0 cold/steady allocs, 64 nat (debug)"
                         : "R5-F12: engaged burst: 0 cold/steady allocs, 64 nat (debug)");
#endif
    }
}

static bool probe_obb_hit_2d(WorldPos a, float ya, double hxa, double hza,
                             WorldPos b, float yb, double hxb, double hzb) {
    const double dx = static_cast<double>(b.x - a.x);
    const double dz = static_cast<double>(b.z - a.z);
    const double ca = std::cos(static_cast<double>(ya));
    const double sa = std::sin(static_cast<double>(ya));
    const double cb = std::cos(static_cast<double>(yb));
    const double sb = std::sin(static_cast<double>(yb));
    const double axes[4][2] = {{ca, -sa}, {sa, ca}, {cb, -sb}, {sb, cb}};
    for (int k = 0; k < 4; ++k) {
        const double ax = axes[k][0], az = axes[k][1];
        const double dist = std::fabs(dx * ax + dz * az);
        const double ra = hxa * std::fabs(ca * ax - sa * az) + hza * std::fabs(sa * ax + ca * az);
        const double rb = hxb * std::fabs(cb * ax - sb * az) + hzb * std::fabs(sb * ax + cb * az);
        if (dist >= ra + rb) return false;
    }
    return true;
}

// ============================================================================
// Round 6 Ported Probes (traffic, staging, scheduling, and wiring invariants)
// ============================================================================
void probe_round6_traffic_and_blockers() {
    std::printf("--- probe_round6_traffic_and_blockers (traffic, staging, wiring invariants) ---\n");

    // Blocker A & B: external_vehicles_only rejects -1 pooled replay & raw vehicle leases; init() rejects live loan.
    {
        std::unique_ptr<PopulationManager> p_up_30(new PopulationManager()); PopulationManager& p = *p_up_30;
        PopulationConfig cfg{}; cfg.external_vehicles_only = true;
        check(p.init(cfg, make_default_pool_manifest()), "R6-AB: init external_vehicles_only");
        PopulationItemReservationBackend be(p);
        const VehicleHandle h{11, 1};
        check(be.reserve(h, 129), "R6-AB: reserve 129");
        check(!p.init(cfg, make_default_pool_manifest()), "R6-BA: raw init() rejected while 129 is reserved");
        check(p.config().external_vehicles_only && be.owner_of(129) == h,
              "R6-BA: failed init() leaves config and live reservation untouched");

        ExternalVehicleDesc stale_pool{};
        stale_pool.handle = VehicleHandle{99, 1};
        stale_pool.role = VehicleRoleKind::OwnedOrOneOff;
        stale_pool.reserved_native_item = -1;
        stale_pool.object_id = 119;
        check(register_external_vehicle(p, stale_pool) == INVALID_ID,
              "R6-BB: external_vehicles_only rejects unreserved -1 pooled vehicle replay");
        check(!p.lease_slot(SlotPoolKind::Vehicle, 777, 139, {}, 0.0f).valid(),
              "R6-BB: external_vehicles_only rejects raw SlotPoolKind::Vehicle lease");

        ExternalVehicleDesc ok_ext{};
        ok_ext.handle = h; ok_ext.role = VehicleRoleKind::OwnedOrOneOff;
        ok_ext.reserved_native_item = 129; ok_ext.object_id = 119;
        const EntityId eid = register_external_vehicle(p, ok_ext);
        uint32_t seen_live = 0;
        p.for_each_live_vehicle([](const WorldActor& a, void* ctx) -> bool {
            if (a.fixed_native && a.fixed_item_index == 129 && a.external_id == 11u) {
                ++(*static_cast<uint32_t*>(ctx));
            }
            return true;
        }, &seen_live);
        check(eid != INVALID_ID && p.live_vehicle_count() == 1u && seen_live == 1u,
              "R6-BB: valid reserved external vehicle registers and enumerates via for_each_live_vehicle");
        be.reset();
        check(p.init(cfg, make_default_pool_manifest()), "R6-BA: init() succeeds cleanly once loans released");
    }

    // Blocker C (more.cpp:driver): DriverHandover accepts ONLY CAB2 driver objects {7, 148}.
    {
        struct DrvBridge : NativeSlotBridge {
            int acq = 0;
            void on_acquire(int16_t, EntityId, int16_t, WorldPos, float, uint16_t, float) override { ++acq; }
        };
        const int16_t objs[8] = {0, 1, 7, 10, 119, 139, 148, 189};
        bool all_ok = true;
        for (int16_t obj : objs) {
            DrvBridge b;
            std::unique_ptr<PopulationManager> p_up_31(new PopulationManager()); PopulationManager& p = *p_up_31;
            p.init({}, make_default_pool_manifest(), &b);
            const SlotHandle h = p.lease_slot(SlotPoolKind::DriverHandover, 77, obj, {}, 0.0f);
            const bool expect = (obj == POP_DRIVER_OBJ_ALT_A || obj == POP_DRIVER_OBJ_ALT_B);
            if (expect) {
                // Raw DriverHandover prelease stays inert (b.acq == 0) until authorized actor binds!
                if (!h.valid() || b.acq != 0 || p.native_item_of(h) < POP_DRIVER_FIRST_ITEM ||
                    p.native_item_of(h) > POP_DRIVER_LAST_ITEM) all_ok = false;
                ActorSpawnDesc drv{}; drv.entity_id = 77; drv.kind = ActorKind::Pedestrian;
                drv.pool_kind = SlotPoolKind::DriverHandover; drv.object_id = obj;
                drv.pin_flags = PIN_DRIVER_HANDOVER;
                if (!p.register_actor(drv) || b.acq != 1) all_ok = false;
            } else {
                if (h.valid() || b.acq != 0) all_ok = false;
            }
        }
        check(all_ok, "R6-BC: DriverHandover keeps raw preleases inert and restricts slots to authorized {7, 148}");
    }

    // Blocker D1 (more.cpp:prelease): raw Pedestrian preleases stay inert until hostile admission (peak == 64).
    for (int batch = 0; batch < 2; ++batch) {
        struct PeakHostileBridge : NativeSlotBridge {
            int live = 0, peak = 0;
            void on_acquire(int16_t, EntityId, int16_t, WorldPos, float, uint16_t, float) override {
                if (++live > peak) peak = live;
            }
            void quiesce_callbacks(int16_t, EntityId) override { --live; }
        } b;
        std::unique_ptr<PopulationManager> p_up_32(new PopulationManager()); PopulationManager& p = *p_up_32;
        p.init({}, make_default_pool_manifest(), &b);
        bool ok = true;
        auto reg_h = [&](int i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.kind = ActorKind::HostileCreature;
            d.pool_kind = SlotPoolKind::Pedestrian; d.object_id = 10;
            d.pin_flags = PIN_HOSTILE_ENGAGED;
            return p.register_actor(d);
        };
        if (batch == 0) {
            for (int i = 1; i <= 96; ++i) {
                ok = ok && p.lease_slot(SlotPoolKind::Pedestrian, i, 10, {}, 0.0f).valid() && reg_h(i);
            }
        } else {
            for (int i = 1; i <= 96; ++i) ok = ok && p.lease_slot(SlotPoolKind::Pedestrian, i, 10, {}, 0.0f).valid();
            for (int i = 1; i <= 96; ++i) ok = ok && reg_h(i);
        }
        check(ok && b.peak == 64 && b.live == 64 && p.grid().indexed_count() == 64,
              batch == 0 ? "R6-BD1: interleaved 96 raw preleases + hostile register keep bridge peak==64"
                         : "R6-BD1: batched 96 raw preleases + hostile register keep bridge peak==64");
    }

    // Blocker D2 (more.cpp:mixed): mixed fixed->pooled hostile replacement activates same-tick (no 1-tick delay).
    {
        struct PeakB : NativeSlotBridge {
            int live = 0, peak = 0;
            void on_acquire(int16_t, EntityId, int16_t, WorldPos, float, uint16_t, float) override {
                if (++live > peak) peak = live;
            }
            void quiesce_callbacks(int16_t, EntityId) override { --live; }
        } b;
        std::unique_ptr<PopulationManager> p_up_33(new PopulationManager()); PopulationManager& p = *p_up_33;
        p.init({}, make_default_pool_manifest(), &b);
        for (int i = 1; i <= 32; ++i) {
            ActorSpawnDesc f{}; f.entity_id = i; f.kind = ActorKind::HostileCreature;
            f.pool_kind = SlotPoolKind::StorySpare; f.object_id = 10;
            f.fixed_native = true; f.fixed_item_index = static_cast<int16_t>(151 + i);
            f.pos = WorldPos{5120, 0, 0};
            p.register_actor(f);
        }
        for (int i = 33; i <= 64; ++i) {
            ActorSpawnDesc u{}; u.entity_id = i; u.kind = ActorKind::HostileCreature;
            u.pool_kind = SlotPoolKind::Pedestrian; u.object_id = 10;
            u.pos = WorldPos{4096, 0, 0};
            p.register_actor(u);
        }
        p.tick({}, 1);
        for (int i = 65; i <= 96; ++i) {
            ActorSpawnDesc e{}; e.entity_id = i; e.kind = ActorKind::HostileCreature;
            e.pool_kind = SlotPoolKind::Pedestrian; e.object_id = 10;
            e.pin_flags = PIN_HOSTILE_ENGAGED;
            p.register_actor(e);
        }
        p.tick({}, 2);
        int eng = 0;
        for (const auto& nv : p.snapshot().native_items) {
            if (nv.entity_id >= 65 && nv.entity_id <= 96) ++eng;
        }
        check(eng == 32 && p.snapshot().native_items.size() == 64 && b.peak <= 64,
              "R6-BD2: mixed fixed->pooled hostile replacement publishes all 32 engaged & 64 total on tick 2");
    }

    // Blocker E (more.cpp:roll): cap reduction inside generation 65535 rollover does not re-enter scratch.
    for (int cycles : {0, 65534}) {
        struct RollBridge : NativeSlotBridge {
            int live = 0, depth = 0, max_depth = 0;
            void on_acquire(int16_t, EntityId, int16_t, WorldPos, float, uint16_t, float) override { ++live; }
            void quiesce_callbacks(int16_t, EntityId) override {
                --live;
                if (++depth > max_depth) max_depth = depth;
            }
            void invalidate_draw_cache(int16_t) override { --depth; }
        } b;
        std::unique_ptr<PopulationManager> p_up_34(new PopulationManager()); PopulationManager& p = *p_up_34;
        p.init({}, make_default_pool_manifest(), &b);
        for (int i = 0; i < cycles; ++i) {
            const SlotHandle h = p.lease_slot(SlotPoolKind::Pedestrian, 999, 10, {}, 0.0f);
            p.release_slot(h);
        }
        for (int i = 1; i <= 22; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.kind = ActorKind::HostileCreature;
            d.pool_kind = SlotPoolKind::Pedestrian; d.object_id = 10;
            d.pin_flags = PIN_HOSTILE_ENGAGED;
            d.pos.x = (i == 1) ? 21 : ((i == 2) ? 22 : (23 - i));
            p.register_actor(d);
            p.ensure_actor_slot(i, false);
        }
        const uint32_t ep0 = p.epoch();
        PopulationConfig c = p.config(); c.max_active_hostiles = 20; p.set_config(c);
        check(b.max_depth == 1 && b.live == 20 && p.grid().indexed_count() == 20 &&
              p.active_actor_count() == 20 && (cycles == 0 || p.epoch() > ep0),
              cycles == 0 ? "R6-BE: cap reduction at gen=1 coherent with release depth 1"
                          : "R6-BE: cap reduction across gen=65535 rollover advances epoch with release depth 1");
    }

    // Blocker F (more.cpp:shared): shared multi-actor routes (2x64 local & global) arrive 121/121.
    auto run_shared = [](const char* label, int routes_n, int actors_per, bool global_rt) {
        std::unique_ptr<PopulationManager> p_up_35(new PopulationManager()); PopulationManager& p = *p_up_35;
        p.init({}, make_default_pool_manifest());
        ActorRoute rt{}; rt.speed_u_per_tick = 256.0f;
        rt.waypoints = {{{81920, 0, 0}}, {{0, 0, 0}, 120}};
        if (global_rt) rt.waypoints.push_back({{5000000, 0, 0}});
        uint32_t last_rid = POP_INVALID_ROUTE;
        EntityId next_id = 1;
        for (int r = 0; r < routes_n; ++r) {
            last_rid = p.add_route(rt);
            for (int j = 0; j < actors_per; ++j) {
                ActorSpawnDesc d{}; d.entity_id = next_id++; d.object_id = 1;
                d.route_id = last_rid;
                if (r == routes_n - 1 && j == actors_per - 1) d.route_phase = 0.0;
                else d.route_phase = 100000.0;
                p.register_actor(d);
            }
        }
        const EntityId target = next_id - 1;
        int seen = 0;
        for (uint64_t t = 1; t <= 440; ++t) {
            p.tick({}, t);
            if (t >= 320 && p.find_actor(target)->tier != SimTier::Tier3) ++seen;
        }
        check(seen == 121 && p.find_actor(target)->pos.x == 0, label);
    };
    run_shared("R6-BF: shared local 1x64 route arrives 121/121",  1, 64, false);
    run_shared("R6-BF: shared local 2x63 routes arrive 121/121", 2, 63, false);
    run_shared("R6-BF: shared local 2x64 routes arrive 121/121", 2, 64, false);
    run_shared("R6-BF: shared global 2x64 routes arrive 121/121", 2, 64, true);

    // Finding H (more.cpp:suspended): manual route suspension survives hazard pin set/clear.
    {
        std::unique_ptr<PopulationManager> p_up_36(new PopulationManager()); PopulationManager& p = *p_up_36;
        p.init({}, make_default_pool_manifest());
        ActorRoute rt{}; rt.speed_u_per_tick = 32.0f;
        rt.waypoints = {{{0, 0, 0}}, {{0, 0, 4096}}};
        ActorSpawnDesc d{}; d.entity_id = 1; d.kind = ActorKind::Vehicle; d.pool_kind = SlotPoolKind::Vehicle;
        d.vehicle_role = VehicleRoleKind::Traffic; d.object_id = 139; d.route_id = p.add_route(rt);
        p.register_actor(d);
        p.tick({}, 10);
        check(p.set_route_suspended(1, true), "R6-FH: manual route suspend");
        check(p.set_pin_flags(1, PIN_VEHICLE_HAZARD), "R6-FH: set hazard pin");
        check(p.set_pin_flags(1, PIN_NONE), "R6-FH: clear hazard pin");
        p.tick({}, 25);
        const WorldActor* a = p.find_actor(1);
        check(a != nullptr && a->route_suspended && a->manual_route_suspended && a->pos.z == 320,
              "R6-FH: manual route suspension persists across hazard pin clear (z==320)");
    }

    // Finding I (traffic.cpp UNWEAKENED exact layouts + forward progress assertions!):
    {
        constexpr int64_t kZ = -24576;
        auto pt = [=](int64_t x, int64_t z) -> WorldPos { return WorldPos{x, 0, kZ + z}; };

        auto run_street = [&](const char* name, bool close,
                              const std::vector<std::vector<WorldPos>>& paths,
                              const std::vector<float>& spds, int frames, int expected,
                              int* out_spawns = nullptr,
                              std::vector<WorldPos>* out_final_pos = nullptr) {
            std::unique_ptr<PopulationManager> p_up_37(new PopulationManager()); PopulationManager& p = *p_up_37;
            p.init({}, make_default_pool_manifest());
            for (size_t i = 0; i < paths.size(); ++i) {
                AmbientSpawnSite s{}; s.kind = ActorKind::Vehicle; s.pool_kind = SlotPoolKind::Vehicle;
                s.half_x = 410; s.half_z = 910; s.object_id = 139;
                s.site_id = static_cast<uint32_t>(i + 1);
                s.pos = paths[i][0];
                if (paths[i].size() > 1) {
                    ActorRoute rt{}; rt.speed_u_per_tick = spds[i];
                    for (const auto& wp : paths[i]) rt.waypoints.push_back(RouteWaypoint{wp});
                    s.route_id = p.add_route(rt);
                }
                p.add_spawn_site(s);
            }
            int obb_overlaps = 0, spawns = 0;
            bool count_ok = true;
            CameraView v{};
            for (int t = 1; t <= frames; ++t) {
                if (t == 3 && close) v.focus_pos = v.eye_pos = pt(0, 0);
                p.tick(v, static_cast<uint64_t>(t));
                const auto& snap = p.snapshot();
                spawns += static_cast<int>(snap.spawns_this_tick);
                struct Pose { WorldPos pos; float yaw; };
                std::vector<Pose> cars;
                for (const auto& nv : snap.native_items) {
                    if (nv.kind == ActorKind::Vehicle) cars.push_back({nv.pos, nv.yaw_rad});
                }
                for (const auto& t2 : snap.tier2_crowd) {
                    if (t2.kind == ActorKind::Vehicle) cars.push_back({t2.pos, t2.yaw});
                }
                if (t >= 2 && static_cast<int>(cars.size()) != expected) count_ok = false;
                for (size_t i = 0; i < cars.size(); ++i) {
                    for (size_t j = i + 1; j < cars.size(); ++j) {
                        if (probe_obb_hit_2d(cars[i].pos, cars[i].yaw, 410.0, 910.0,
                                             cars[j].pos, cars[j].yaw, 410.0, 910.0)) {
                            ++obb_overlaps;
                        }
                    }
                }
                if (t == frames && out_final_pos) {
                    out_final_pos->clear();
                    for (const auto& c : cars) out_final_pos->push_back(c.pos);
                }
            }
            if (out_spawns) *out_spawns = spawns;
            check(obb_overlaps == 0 && count_ok && spawns == expected, name);
        };

        std::vector<WorldPos> fp;
        // Reviewer traffic.cpp exact layouts (BOTH close=0 ambient & close=1 near-view native, 0 OBB overlaps + progress!)
        run_street("R6-FI: cross (close=0) 0 OBB overlaps", false,
                   {{pt(-6144,0),pt(6144,0)}, {pt(0,-6144),pt(0,6144)}}, {128.0f, 128.0f}, 90, 2);
        run_street("R6-FI: cross (close=1) 0 OBB overlaps + progress", true,
                   {{pt(-6144,0),pt(6144,0)}, {pt(0,-6144),pt(0,6144)}}, {128.0f, 128.0f}, 110, 2, nullptr, &fp);
        {
            bool crossed_x = false, crossed_z = false;
            for (const auto& pos : fp) {
                if (pos.x > 500) crossed_x = true;
                if (pos.z > kZ + 500) crossed_z = true;
            }
            check(crossed_x && crossed_z, "R6-FI: cross cars both cleared intersection forward");
        }

        run_street("R6-FI: merge (close=0) 0 OBB overlaps", false,
                   {{pt(-4096,-4096),pt(0,0),pt(0,10240)}, {pt(4096,-4096),pt(0,0),pt(0,10240)}}, {128.0f, 128.0f}, 110, 2);
        run_street("R6-FI: merge (close=1) 0 OBB overlaps + progress", true,
                   {{pt(-4096,-4096),pt(0,0),pt(0,10240)}, {pt(4096,-4096),pt(0,0),pt(0,10240)}}, {128.0f, 128.0f}, 110, 2, nullptr, &fp);
        check(fp.size() == 2 && fp[0].x == 0 && fp[1].x == 0 && fp[0].z > kZ + 2000 && fp[1].z > kZ + 2000,
              "R6-FI: merge cars both merged onto x=0 and progressed into +Z");

        run_street("R6-FI: jam (close=0) 0 OBB overlaps", false,
                   {{pt(0,6144)}, {pt(0,2048),pt(0,10240)}, {pt(0,-2048),pt(0,10240)}, {pt(0,-6144),pt(0,10240)}},
                   {0.0f, 96.0f, 96.0f, 96.0f}, 150, 4);
        run_street("R6-FI: jam (close=1) 0 OBB overlaps + clean queue", true,
                   {{pt(0,6144)}, {pt(0,2048),pt(0,10240)}, {pt(0,-2048),pt(0,10240)}, {pt(0,-6144),pt(0,10240)}},
                   {0.0f, 96.0f, 96.0f, 96.0f}, 150, 4, nullptr, &fp);
        {
            std::vector<int64_t> zs;
            for (const auto& pos : fp) zs.push_back(pos.z);
            std::sort(zs.begin(), zs.end());
            check(zs.size() == 4 && zs[3] == kZ + 6144 && zs[0] > kZ - 3000 &&
                  zs[3] - zs[2] >= 1820 && zs[2] - zs[1] >= 1820 && zs[1] - zs[0] >= 1820,
                  "R6-FI: jam followers advanced and queued cleanly behind stopped leader");
        }

        run_street("R6-FI: narrow (close=0) 0 OBB overlaps", false,
                   {{pt(-360,-6144),pt(-360,6144)}, {pt(360,6144),pt(360,-6144)}}, {128.0f, 128.0f}, 90, 2);
        run_street("R6-FI: narrow (close=1) 0 OBB overlaps + pass", true,
                   {{pt(-360,-6144),pt(-360,6144)}, {pt(360,6144),pt(360,-6144)}}, {128.0f, 128.0f}, 110, 2, nullptr, &fp);
        {
            bool pass_n = false, pass_s = false;
            for (const auto& pos : fp) {
                if (pos.x < 0 && pos.z > kZ + 500) pass_n = true;
                if (pos.x > 0 && pos.z < kZ - 500) pass_s = true;
            }
            check(pass_n && pass_s, "R6-FI: narrow oncoming cars pulled aside and passed each other cleanly");
        }

        run_street("R6-FI: wide (close=0) 0 OBB overlaps", false,
                   {{pt(-512,-6144),pt(-512,6144)}, {pt(512,6144),pt(512,-6144)}}, {128.0f, 128.0f}, 90, 2);
        run_street("R6-FI: wide (close=1) 0 OBB overlaps + pass", true,
                   {{pt(-512,-6144),pt(-512,6144)}, {pt(512,6144),pt(512,-6144)}}, {128.0f, 128.0f}, 110, 2, nullptr, &fp);
        {
            bool pass_n = false, pass_s = false;
            for (const auto& pos : fp) {
                if (pos.x == -512 && pos.z > kZ + 500) pass_n = true;
                if (pos.x ==  512 && pos.z < kZ - 500) pass_s = true;
            }
            check(pass_n && pass_s, "R6-FI: wide parallel oncoming cars passed cleanly without swerving");
        }

        // Order-independent stopping-corridor spawn check: stop-first AND move-first BOTH spawn 1!
        int sp_stop = 0, sp_move = 0;
        run_street("R6-FI: stop-first spawns==1 & 0 overlaps", false,
                   {{pt(0,0),pt(0,6144)}, {pt(0,2560)}}, {128.0f, 0.0f}, 10, 1, &sp_stop);
        run_street("R6-FI: move-first spawns==1 & 0 overlaps", false,
                   {{pt(0,2560)}, {pt(0,0),pt(0,6144)}}, {0.0f, 128.0f}, 10, 1, &sp_move);
        check(sp_stop == 1 && sp_move == 1, "R6-FI: bidirectional stopping corridor is order-independent");

        run_street("R6-FI: stack spawns==1", false, {{pt(0,0)}, {pt(0,0)}}, {0.0f, 0.0f}, 20, 1);
        run_street("R6-FI: parallel spawns==2 & 0 overlaps", false,
                   {{pt(0,0)}, {pt(0,3072)}}, {0.0f, 0.0f}, 20, 2);

        // Local Classic ParkedCommon (unreserved, non-fixed) blocks same-point ped spawn!
        std::unique_ptr<PopulationManager> pc_up_38(new PopulationManager()); PopulationManager& pc = *pc_up_38;
        PopulationConfig ccfg{}; ccfg.classic_mode = true;
        pc.init(ccfg, make_default_pool_manifest());
        ActorSpawnDesc parked{}; parked.entity_id = 1; parked.kind = ActorKind::Vehicle;
        parked.pool_kind = SlotPoolKind::Vehicle; parked.vehicle_role = VehicleRoleKind::ParkedCommon;
        parked.object_id = 139; parked.pos = pt(0, 0);
        pc.register_actor(parked);
        AmbientSpawnSite psite{}; psite.site_id = 1; psite.object_id = 1; psite.pos = parked.pos;
        pc.add_spawn_site(psite);
        pc.tick({}, 1);
        const uint32_t sp_t1 = pc.snapshot().spawns_this_tick;
        CameraView arr{}; arr.focus_pos = arr.eye_pos = parked.pos;
        pc.tick(arr, 2);
        check(sp_t1 == 0 && pc.snapshot().native_items.size() == 1,
              "R6-FI: dormant local Classic ParkedCommon blocks same-point ped spawn");
    }

    // Finding J (traffic.cpp:cooldown): outer cell scan cursor rotates so 64/128 busy sites never starve neighbor.
    for (int busy_n : {0, 64, 128}) {
        std::unique_ptr<PopulationManager> p_up_39(new PopulationManager()); PopulationManager& p = *p_up_39;
        p.init({}, make_default_pool_manifest());
        for (int i = 0; i < busy_n; ++i) {
            AmbientSpawnSite s{}; s.site_id = static_cast<uint32_t>(i + 1); s.object_id = 1;
            s.pos = WorldPos{-20 * BLOCK_UNITS, 0, -20 * BLOCK_UNITS}; s.cooldown_ticks = 10000;
            p.add_spawn_site(s);
        }
        AmbientSpawnSite target{}; target.site_id = 999; target.object_id = 1;
        target.pos = WorldPos{0, 0, -24 * BLOCK_UNITS}; target.cooldown_ticks = 10000;
        p.add_spawn_site(target);
        for (uint64_t t = 1; t <= 300; ++t) p.tick({}, t);
        bool spawned_target = false;
        for (const auto& nv : p.snapshot().native_items) {
            if (nv.pos == target.pos) spawned_target = true;
        }
        for (const auto& t2 : p.snapshot().tier2_crowd) {
            if (t2.pos == target.pos) spawned_target = true;
        }
        check(spawned_target,
              busy_n == 0 ? "R6-FJ: eligible site spawns with 0 busy sites"
                          : (busy_n == 64 ? "R6-FJ: eligible site spawns despite 64 cooldown sites in earlier cell"
                                          : "R6-FJ: eligible site spawns despite 128 cooldown sites in earlier cell"));
    }

    // Finding K1 (more.cpp:nearest): nearest engaged threat wakes to Tier 0 on tick 1 even among 20,000 engaged!
    for (int n : {128, 2000, 20000}) {
        std::unique_ptr<PopulationManager> p_up_40(new PopulationManager()); PopulationManager& p = *p_up_40;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(static_cast<size_t>(n + 64), 512, 1);
        for (int i = 1; i <= n; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.kind = ActorKind::HostileCreature;
            d.pool_kind = SlotPoolKind::Pedestrian; d.object_id = 10;
            d.pin_flags = PIN_HOSTILE_ENGAGED;
            d.pos = (i == 1) ? WorldPos{0, 0, 0} : WorldPos{16 * BLOCK_UNITS + (i % 1024), 0, (i / 1024) * 32};
            p.register_actor(d);
        }
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        p.tick({}, 1);
        const uint64_t a_cold = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        const WorldActor* a1 = p.find_actor(1);
        check(a1 != nullptr && a1->tier == SimTier::Tier0 && a_cold == 0,
              n == 20000 ? "R6-FK1: nearest engaged threat among 20,000 wakes to Tier 0 on tick 1 with 0 allocs"
                         : "R6-FK1: nearest engaged threat wakes to Tier 0 on tick 1 with 0 allocs");
    }

    // Finding K2 (stage.cpp exact): 200 ambient spawn sites fill across 110 ticks with 0 heap allocations.
    {
        std::unique_ptr<PopulationManager> p_up_41(new PopulationManager()); PopulationManager& p = *p_up_41;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(512, 128, 512);
        for (int i = 0; i < 200; ++i) {
            AmbientSpawnSite s{}; s.site_id = static_cast<uint32_t>(i + 1); s.object_id = 1;
            s.pos = WorldPos{512 + (i % 15) * 900, 0, -32000 + (i / 15) * 900};
            p.add_spawn_site(s);
        }
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        for (uint64_t t = 1; t <= 110; ++t) p.tick({}, t);
        const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        check(allocs == 0 && p.alive_actor_count() == 200,
              "R6-FK2: 200 staged ambient spawn sites fill with 0 heap allocations across 110 ticks");
    }

    // Raised-cap safety bound (highcap.cpp): max_tier2_peds=20000 clamps cleanly to POP_MAX_TIER2_PEDS (512).
    {
        std::unique_ptr<PopulationManager> p_up_42(new PopulationManager()); PopulationManager& p = *p_up_42;
        PopulationConfig hc{}; hc.max_tier2_peds = 20000;
        check(p.init(hc, make_default_pool_manifest()), "R6-HC: init raised-cap");
        check(p.config().max_tier2_peds == POP_MAX_TIER2_PEDS,
              "R6-HC: max_tier2_peds=20000 clamped cleanly to POP_MAX_TIER2_PEDS (512)");
        p.reserve_world(21000, 512, 64);
        for (int i = 1; i <= 20000; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.object_id = 1;
            d.pos = WorldPos{(i % 128) * 32, 2560, (i / 128) * 24};
            p.register_actor(d);
        }
        CameraView cv{}; cv.focus_pos = cv.eye_pos = WorldPos{0, 2560, 0};
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        p.tick(cv, 1);
        for (uint64_t t = 2; t <= 10; ++t) p.tick(cv, t);
        const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        check(allocs == 0 && p.snapshot().tier2_count <= POP_MAX_TIER2_PEDS && p.grid().indexed_count() <= 700,
              "R6-HC: raised-cap 20,000 one-cell crowd stays bounded with 0 cold/steady allocs");
    }
}

// ============================================================================
// Round 7 Regression Probes (20-minute zero-gridlock endurance on
// busy street, roundabout & jam; forced standstill cycle breaker; unweakened
// driver/dwell/high-speed/local-route/dense/raised-cap/binding probes)
// ============================================================================
void probe_round7_long_traffic_and_blockers() {
    std::printf("--- Probe: Round 7 (20-min endurance traffic + wiring & scheduling hardening) ---\n");

    // 1. extra.cpp:drivers() - DriverHandover cannot bypass 64-hostile cap, rejects HostileCreature,
    //    enforces per-row orig_object_id matching, and admits authorized PIN_DRIVER_HANDOVER peds!
    {
        struct DrvPeakBridge : NativeSlotBridge {
            int active = 0, peak = 0;
            void on_acquire(int16_t, EntityId, int16_t, WorldPos, float, uint16_t, float) override {
                if (++active > peak) peak = active;
            }
            void quiesce_callbacks(int16_t, EntityId) override { --active; }
        } b;
        std::unique_ptr<PopulationManager> p_up_43(new PopulationManager()); PopulationManager& p = *p_up_43;
        p.init({}, make_default_pool_manifest(), &b);
        ActorSpawnDesc h{}; h.kind = ActorKind::HostileCreature; h.object_id = 10; h.pin_flags = PIN_HOSTILE_ENGAGED;
        for (int i = 1; i <= 64; ++i) { h.entity_id = i; p.register_actor(h); }
        p.tick({}, 1);
        int pre_ok = 0, hostiles_on_drv = 0;
        for (int i = 65; i <= 72; ++i) {
            const int16_t dobj = (i < 69) ? POP_DRIVER_OBJ_ALT_A : POP_DRIVER_OBJ_ALT_B;
            if (p.lease_slot(SlotPoolKind::DriverHandover, i, dobj, {}, 0.0f).valid()) ++pre_ok;
            ActorSpawnDesc dh{}; dh.entity_id = i; dh.kind = ActorKind::HostileCreature;
            dh.pool_kind = SlotPoolKind::DriverHandover; dh.object_id = dobj;
            dh.pin_flags = PIN_HOSTILE_ENGAGED | PIN_DRIVER_HANDOVER;
            if (p.register_actor(dh)) ++hostiles_on_drv;
        }
        check(pre_ok == 8 && hostiles_on_drv == 0 && b.peak == 64 && b.active == 64,
              "R7-CD: raw DriverHandover preleases stay inert (peak==64) and reject HostileCreature");

        // Positive authorized driver handover control (both 7 and 148).
        p.reset();
        DrvPeakBridge b2;
        p.init({}, make_default_pool_manifest(), &b2);
        ActorSpawnDesc d7{}; d7.entity_id = 1; d7.kind = ActorKind::Pedestrian;
        d7.pool_kind = SlotPoolKind::DriverHandover; d7.object_id = POP_DRIVER_OBJ_ALT_A;
        d7.pin_flags = PIN_DRIVER_HANDOVER;
        ActorSpawnDesc d148 = d7; d148.entity_id = 2; d148.object_id = POP_DRIVER_OBJ_ALT_B;
        ActorSpawnDesc unauth = d7; unauth.entity_id = 3; unauth.pin_flags = PIN_NONE;
        const bool ok7 = p.register_actor(d7);
        const bool ok148 = p.register_actor(d148);
        const bool ok_unauth = p.register_actor(unauth);
        p.tick({}, 1);
        check(ok7 && ok148 && !ok_unauth && b2.active == 2 && p.snapshot().native_items.size() == 2,
              "R7-CD: authorized PIN_DRIVER_HANDOVER drivers {7,148} activate cleanly; unpinned rejected");

        // Single manifest row 241 orig_object_id=7 rejects 148 (per-row rig check).
        PoolManifest single{};
        check(single.add_slot(241, SlotPoolKind::DriverHandover, 7), "R7-CD: single driver row 241 obj 7");
        p.reset();
        p.init({}, single, &b2);
        check(!p.lease_slot(SlotPoolKind::DriverHandover, 99, 148, {}, 0.0f).valid(),
              "R7-CD: single row 241 obj=7 rejects lease for object 148");
    }

    // 2. extra.cpp:delay() - exact scheduled waypoint dwell wait (30 ticks zero velocity, exact phase).
    {
        std::unique_ptr<PopulationManager> p_up_44(new PopulationManager()); PopulationManager& p = *p_up_44;
        p.init({}, make_default_pool_manifest());
        ActorRoute rt{}; rt.speed_u_per_tick = 128.0f;
        rt.waypoints = {{{0, 0, 0}}, {{0, 0, 4096}, 30}, {{0, 0, 16384}}};
        ActorSpawnDesc d{}; d.entity_id = 1; d.kind = ActorKind::Vehicle; d.pool_kind = SlotPoolKind::Vehicle;
        d.vehicle_role = VehicleRoleKind::Traffic; d.half_x = 410; d.half_z = 910; d.object_id = 139;
        d.route_id = p.add_route(rt);
        p.register_actor(d);
        bool dwell_ok = true;
        for (int t = 1; t <= 70; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const WorldActor* a = p.find_actor(1);
            if (!a) { dwell_ok = false; break; }
            if (t >= 32 && t <= 62) {
                if (a->pos.z != 4096 || std::fabs(a->vz) > 0.01f || std::fabs(a->route_phase - double(t)) > 0.01) {
                    dwell_ok = false;
                }
            }
            if (t == 63 && !(a->pos.z > 4096 && a->vz > 0.0f && a->vz <= 16.0f)) dwell_ok = false;
            if (t == 70 && !(a->pos.z > 4300 && a->vz >= 56.0f)) dwell_ok = false;
        }
        check(dwell_ok, "R7-I: scheduled waypoint dwell holds exact 30 ticks at vz==0 and accelerates cleanly");
    }

    // 3. extra.cpp:fast() - high-speed (310 u/t, 6144u gap) & 128 u/t spawn order parity & smooth decel.
    for (int sc = 0; sc < 4; ++sc) {
        const bool moving_first = (sc & 1) != 0;
        const float spd = (sc >= 2) ? 310.0f : 128.0f;
        const int64_t gap = (sc >= 2) ? 6144 : 2560;
        constexpr int64_t kZ = -24576;
        std::unique_ptr<PopulationManager> p_up_45(new PopulationManager()); PopulationManager& p = *p_up_45;
        p.init({}, make_default_pool_manifest());
        auto add_s = [&](uint32_t id, const std::vector<WorldPos>& wps, float s) {
            AmbientSpawnSite site{}; site.site_id = id; site.kind = ActorKind::Vehicle;
            site.pool_kind = SlotPoolKind::Vehicle; site.half_x = 410; site.half_z = 910;
            site.object_id = 139; site.pos = wps[0];
            if (wps.size() > 1) {
                ActorRoute rt{}; rt.speed_u_per_tick = s;
                for (const auto& w : wps) rt.waypoints.push_back(RouteWaypoint{w});
                site.route_id = p.add_route(rt);
            }
            p.add_spawn_site(site);
        };
        if (moving_first) add_s(1, {WorldPos{0, 0, kZ}, WorldPos{0, 0, kZ + 12288}}, spd);
        add_s(2, {WorldPos{0, 0, kZ + gap}}, 0.0f);
        if (!moving_first) add_s(3, {WorldPos{0, 0, kZ}, WorldPos{0, 0, kZ + 12288}}, spd);

        int sp25 = 0, hits = 0;
        double max_dv = 0.0, prev_v = 0.0;
        bool has_prev = false;
        for (int t = 1; t <= 40; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            if (t <= 25) sp25 += static_cast<int>(p.snapshot().spawns_this_tick);
            const auto& snap = p.snapshot();
            std::vector<std::pair<WorldPos, float>> cars;
            for (const auto& nv : snap.native_items) if (nv.kind == ActorKind::Vehicle) cars.push_back({nv.pos, nv.yaw_rad});
            for (const auto& t2 : snap.tier2_crowd) if (t2.kind == ActorKind::Vehicle) cars.push_back({t2.pos, t2.yaw});
            for (size_t i = 0; i < cars.size(); ++i) {
                for (size_t j = i + 1; j < cars.size(); ++j) {
                    if (probe_obb_hit_2d(cars[i].first, cars[i].second, 410.0, 910.0,
                                         cars[j].first, cars[j].second, 410.0, 910.0)) ++hits;
                }
            }
            if (const WorldActor* a1 = p.find_actor((EntityId(1) << 63) + 1)) {
                const double v = std::hypot(static_cast<double>(a1->vx), static_cast<double>(a1->vz));
                if (has_prev && prev_v - v > max_dv) max_dv = prev_v - v;
                prev_v = v; has_prev = true;
            }
        }
        check(sp25 == 1 && hits == 0 && max_dv <= 16.0,
              sc >= 2 ? "R7-I: high-speed 310u/t spawn order symmetric (spawns==1 approaching, 0 overlaps, maxDV<=16)"
                      : "R7-I: 128u/t spawn order symmetric (spawns==1 approaching, 0 overlaps, maxDV<=16)");
    }

    // 4. local.cpp:crowded() - 0/7/8/9 busy local groups in supercell (0,0) never starve adjacent (-1,0)!
    for (int groups : {0, 7, 8, 9}) {
        std::unique_ptr<PopulationManager> p_up_46(new PopulationManager()); PopulationManager& p = *p_up_46;
        p.init({}, make_default_pool_manifest());
        ActorRoute busy{}; busy.speed_u_per_tick = 256.0f;
        busy.waypoints = {{{81920, 0, 0}}, {{0, 0, 0}, 120}};
        EntityId id = 1;
        for (int g = 0; g < groups; ++g) {
            const uint32_t rid = p.add_route(busy);
            for (int j = 0; j < 16; ++j) {
                ActorSpawnDesc d{}; d.entity_id = id++; d.object_id = 1; d.route_id = rid; d.route_phase = 100000.0;
                p.register_actor(d);
            }
        }
        ActorRoute adj{}; adj.speed_u_per_tick = 256.0f;
        adj.waypoints = {{{-81921, 0, 0}}, {{-1, 0, 0}, 120}};
        ActorSpawnDesc tgt{}; tgt.entity_id = id; tgt.object_id = 1; tgt.route_id = p.add_route(adj);
        p.register_actor(tgt);
        int seen = 0;
        for (uint64_t t = 1; t <= 440; ++t) {
            p.tick({}, t);
            if (t >= 320 && p.find_actor(id)->tier != SimTier::Tier3) ++seen;
        }
        check(seen == 121 && p.find_actor(id)->pos.x == -1,
              groups == 9 ? "R7-F: adjacent local supercell (-1,0) arrives 121/121 under 9 busy groups in (0,0)"
                          : "R7-F: adjacent local supercell (-1,0) arrives 121/121");
    }

    // 5. dense.cpp:nearest() - 19,999 engaged hostiles at x=1500 vs origin target at x=0 wakes on tick 1!
    for (int n : {128, 2000, 20000}) {
        std::unique_ptr<PopulationManager> p_up_47(new PopulationManager()); PopulationManager& p = *p_up_47;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(static_cast<size_t>(n + 64), 512, 1);
        for (int i = 1; i <= n; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i; d.kind = ActorKind::HostileCreature;
            d.pool_kind = SlotPoolKind::Pedestrian; d.object_id = 10; d.pin_flags = PIN_HOSTILE_ENGAGED;
            d.pos = (i == n) ? WorldPos{0, 0, 0} : WorldPos{1500, 0, 0};
            p.register_actor(d);
        }
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        p.tick({}, 1);
        const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        check(p.find_actor(static_cast<EntityId>(n))->tier == SimTier::Tier0 && allocs == 0,
              n == 20000 ? "R7-K: origin target wakes to Tier 0 on tick 1 among 19,999 same-cell engaged (0 allocs)"
                         : "R7-K: origin target wakes to Tier 0 on tick 1 among same-cell engaged (0 allocs)");
    }

    // 6. Raised-cap 240-tick one-cell test (max_tier2_peds=20000 -> 512, max_tier2_vehicles=200 -> 64)
    //    exercising BOTH pedestrians and vehicles with per-kind cap checks, consumed query hash sink,
    //    and 0 cold/steady allocations (mirrors limits.cpp!).
    {
        std::unique_ptr<PopulationManager> p_up_48(new PopulationManager()); PopulationManager& p = *p_up_48;
        PopulationConfig c{}; c.max_tier2_peds = 20000; c.max_tier2_vehicles = 200;
        p.init(c, make_default_pool_manifest());
        p.reserve_world(20500, 512, 16);
        ActorRoute rt{}; rt.speed_u_per_tick = 16.0f;
        rt.waypoints = {{{0, 0, 0}}, {{4096, 0, 0}}};
        const uint32_t rid = p.add_route(rt);
        for (int i = 1; i <= 20000; ++i) {
            ActorSpawnDesc d{}; d.entity_id = i;
            if (i <= 96) {
                d.kind = ActorKind::Vehicle; d.pool_kind = SlotPoolKind::Vehicle;
                d.vehicle_role = VehicleRoleKind::Traffic; d.half_x = 410; d.half_z = 910; d.object_id = 139;
                d.pos = WorldPos{(i % 8) * 512, 0, (i / 8) * 512};
            } else {
                d.object_id = 1; d.route_id = rid; d.route_phase = static_cast<double>(i % 256);
            }
            p.register_actor(d);
        }
        GridHit gh[16]{};
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        bool cap_ok = true;
        bool saw_t2_ped = false, saw_t2_veh = false;
        uint64_t qhash = 0;
        for (uint64_t t = 1; t <= 240; ++t) {
            p.tick({}, t);
            uint32_t t2p = 0, t2v = 0;
            for (const auto& ce : p.snapshot().tier2_crowd) {
                if (ce.kind == ActorKind::Pedestrian) ++t2p;
                else if (ce.kind == ActorKind::Vehicle) ++t2v;
            }
            if (t2p > 0) saw_t2_ped = true;
            if (t2v > 0) saw_t2_veh = true;
            if (t2p > POP_MAX_TIER2_PEDS || t2v > POP_MAX_TIER2_VEHICLES) cap_ok = false;
            for (int q = 0; q < 264; ++q) {
                const uint32_t k = p.grid().query_radius(GridCategory::Pedestrians, WorldPos{(q % 8) * 128, 0, 0}, 512, 512, gh, 8);
                qhash = qhash * 31ull + k;
                for (uint32_t j = 0; j < k; ++j) qhash = qhash * 131ull + gh[j].stable_id;
            }
        }
        const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        check(cap_ok && saw_t2_ped && saw_t2_veh && qhash != 0 && allocs == 0 &&
              p.config().max_tier2_peds == POP_MAX_TIER2_PEDS &&
              p.config().max_tier2_vehicles == POP_MAX_TIER2_VEHICLES,
              "R7-LONGCAP: 240-tick raised-cap 20,000 mixed peds+vehicles stays capped per-kind (<=512/<=64) with 0 allocs");
    }

    // 7. Standalone external-vehicle configuration & reservation lifecycle checks (coordinator-only
    //    lock/bound-registration/restore entry points are private to ScopedVehicleRegistryBinding).
    {
        std::unique_ptr<PopulationManager> p_up_49(new PopulationManager()); PopulationManager& p = *p_up_49;
        PopulationConfig cfg{}; cfg.external_vehicles_only = true; cfg.carrier_evict_min_blocks = 1.0f;
        p.init(cfg, make_default_pool_manifest());
        check(p.config().external_vehicles_only && p.config().carrier_evict_min_blocks >= POP_MIN_CARRIER_EVICT_BLOCKS,
              "R7-BG: external_vehicles_only enabled and >=90b eviction floor enforced across init/set_config");
        check(p.reserve_external_vehicle_item(1, 1, 84), "R7-B: reserve item 84 for {1,1}");
        // Unreserved/pooled vehicle rejected in external_vehicles_only mode; re-init refused while reserved.
        ActorSpawnDesc pooled_v{}; pooled_v.entity_id = 777; pooled_v.kind = ActorKind::Vehicle;
        pooled_v.pool_kind = SlotPoolKind::Vehicle; pooled_v.object_id = 139;
        check(!p.register_actor(pooled_v), "R7-B: pooled vehicle rejected in external_vehicles_only mode");
        check(!p.init(cfg, make_default_pool_manifest()),
              "R7-A3: PopulationManager::init refused while live external reservations exist");
        ExternalVehicleDesc vd{}; vd.handle = {1, 1}; vd.reserved_native_item = 84;
        vd.role = VehicleRoleKind::Traffic; vd.object_id = 139; vd.pos = WorldPos{1000, 0, 2000};
        const EntityId veid = register_external_vehicle(p, vd);
        check(veid != INVALID_ID, "R7-B: register_external_vehicle succeeds for reserved item 84");
        p.tick({}, 1);
        check(p.set_actor_pose_checked(veid, 1, 1, WorldPos{3333, 0, 4444}, 0, 1.5f, 11.0f, 0.0f, 22.0f),
              "R7-A2: set_actor_pose_checked updates external vehicle pose/velocity");
        p.publish_snapshot_now();
        check(p.snapshot().native_items.size() == 1 && p.snapshot().native_items[0].pos == WorldPos{3333, 0, 4444},
              "R7-A2: publish_snapshot_now exposes updated pose immediately before next tick");
        p.reset_external_vehicle_reservations();
        p.reset();
    }

    // 8. Forced 4-way standstill cycle test: resolve_vehicle_deadlocks breaks mutual cycle with 0 overlaps!
    {
        std::unique_ptr<PopulationManager> p_up_50(new PopulationManager()); PopulationManager& p = *p_up_50;
        p.init({}, make_default_pool_manifest());
        // 4 crossing loops forming a tight 4-way mutual-block box around (+-920, +-920)
        // where all 4 cars arrive simultaneously at the central box (while return legs stay clear).
        const WorldPos pts[4][4] = {
            {{ -2400, 0,   920}, {  4000, 0,   920}, {  4000, 0,  6000}, { -2400, 0,  6000}},
            {{   920, 0,  2400}, {   920, 0, -4000}, {  6000, 0, -4000}, {  6000, 0,  2400}},
            {{  2400, 0,  -920}, { -4000, 0,  -920}, { -4000, 0, -6000}, {  2400, 0, -6000}},
            {{  -920, 0, -2400}, {  -920, 0,  4000}, { -6000, 0,  4000}, { -6000, 0, -2400}},
        };
        for (int i = 0; i < 4; ++i) {
            ActorRoute rt{}; rt.speed_u_per_tick = 96.0f;
            for (int w = 0; w < 4; ++w) rt.waypoints.push_back(RouteWaypoint{pts[i][w]});
            ActorSpawnDesc d{}; d.entity_id = 10 + i; d.kind = ActorKind::Vehicle;
            d.pool_kind = SlotPoolKind::Vehicle; d.vehicle_role = VehicleRoleKind::Traffic;
            d.half_x = 410; d.half_z = 910; d.object_id = 139;
            d.route_id = p.add_route(rt);
            p.register_actor(d);
        }
        int hits = 0;
        double dist[4]{};
        WorldPos prev[4]{};
        for (int t = 1; t <= 600; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const auto& snap = p.snapshot();
            for (size_t i = 0; i < snap.native_items.size(); ++i) {
                for (size_t j = i + 1; j < snap.native_items.size(); ++j) {
                    if (probe_obb_hit_2d(snap.native_items[i].pos, snap.native_items[i].yaw_rad, 410.0, 910.0,
                                         snap.native_items[j].pos, snap.native_items[j].yaw_rad, 410.0, 910.0)) ++hits;
                }
            }
            for (int i = 0; i < 4; ++i) {
                const WorldActor* a = p.find_actor(10 + i);
                if (t > 1) dist[i] += std::hypot(double(a->pos.x - prev[i].x), double(a->pos.z - prev[i].z));
                prev[i] = a->pos;
            }
        }
        double min_d = dist[0];
        for (int i = 1; i < 4; ++i) if (dist[i] < min_d) min_d = dist[i];
        std::printf("  R7-CYCLE 4-way box (600t): hits=%d dist=%.0f/%.0f/%.0f/%.0f\n",
                    hits, dist[0], dist[1], dist[2], dist[3]);
        check(hits == 0 && min_d > 20000.0,
              "R7-CYCLE: 4-way mutual crossing box resolves cleanly with 0 OBB overlaps & all 4 cars flowing");
    }

    // 9. extra.cpp:unjam() + 20-MINUTE (36,000-tick) Cyclic Jam & Release endurance test!
    {
        // Exact unjam() check first
        constexpr int64_t kZ = -24576;
        auto pt = [=](int64_t x, int64_t z) -> WorldPos { return WorldPos{x, 0, kZ + z}; };
        std::unique_ptr<PopulationManager> p_up_51(new PopulationManager()); PopulationManager& p = *p_up_51;
        p.init({}, make_default_pool_manifest());
        auto add_v = [&](uint32_t sid, const std::vector<WorldPos>& wps, float spd) {
            AmbientSpawnSite s{}; s.site_id = sid; s.kind = ActorKind::Vehicle;
            s.pool_kind = SlotPoolKind::Vehicle; s.half_x = 410; s.half_z = 910;
            s.object_id = 139; s.pos = wps[0];
            if (wps.size() > 1) {
                ActorRoute rt{}; rt.speed_u_per_tick = spd;
                for (const auto& w : wps) rt.waypoints.push_back(RouteWaypoint{w});
                s.route_id = p.add_route(rt);
            }
            p.add_spawn_site(s);
        };
        add_v(1, {pt(0, 6144)}, 0.0f);
        add_v(2, {pt(0, 2048), pt(0, 10240)}, 96.0f);
        add_v(3, {pt(0, -2048), pt(0, 10240)}, 96.0f);
        add_v(4, {pt(0, -6144), pt(0, 10240)}, 96.0f);
        CameraView v{};
        for (int t = 1; t <= 150; ++t) {
            if (t == 3) v.focus_pos = v.eye_pos = pt(0, 0);
            p.tick(v, static_cast<uint64_t>(t));
        }
        const auto old_items = p.snapshot().native_items;
        bool removed_leader = false;
        for (const auto& a : old_items) {
            if (a.pos == pt(0, 6144)) removed_leader = p.unregister_actor(a.entity_id);
        }
        for (int t = 151; t <= 181; ++t) p.tick(v, static_cast<uint64_t>(t));
        int moved = 0;
        for (const auto& a : old_items) {
            if (const WorldActor* b = p.find_actor(a.entity_id)) {
                if (b->pos.z > a.pos.z) ++moved;
            }
        }
        check(old_items.size() == 4 && removed_leader && moved == 3,
              "R7-JAM: unjam() resumes all 3/3 queued followers promptly when stopped leader clears");

        // 20-minute (36,000 ticks @ 30 Hz) cyclic jam/release loop: leader pauses for 90 ticks
        // every 360 ticks via route dwell while 5 followers queue cleanly and resume every cycle!
        std::unique_ptr<PopulationManager> pj_up_52(new PopulationManager()); PopulationManager& pj = *pj_up_52;
        pj.init({}, make_default_pool_manifest());
        ActorRoute lrt{}; lrt.speed_u_per_tick = 96.0f;
        lrt.waypoints = {{{0, 0, -14000}}, {{0, 0, 0}, 90}, {{0, 0, 14000}},
                         {{4096, 0, 14000}}, {{4096, 0, -14000}}};
        const uint32_t lrid = pj.add_route(lrt);
        ActorRoute frt{}; frt.speed_u_per_tick = 96.0f;
        frt.waypoints = {{{0, 0, -14000}}, {{0, 0, 0}}, {{0, 0, 14000}},
                         {{4096, 0, 14000}}, {{4096, 0, -14000}}};
        const uint32_t frid = pj.add_route(frt);
        for (int i = 0; i < 6; ++i) {
            ActorSpawnDesc d{}; d.entity_id = 200 + i; d.kind = ActorKind::Vehicle;
            d.pool_kind = SlotPoolKind::Vehicle; d.vehicle_role = VehicleRoleKind::Traffic;
            d.half_x = 410; d.half_z = 910; d.object_id = 139;
            d.route_id = (i == 0) ? lrid : frid;
            d.route_phase = (i == 0) ? 100.0 : static_cast<double>(100 - i * 32);
            if (d.route_phase < 0.0) d.route_phase += pj.get_route(frid)->total_period_ticks;
            pj.register_actor(d);
        }
        int jam_hits = 0;
        uint32_t jam_worst_stop = 0, jam_stop[6]{};
        double follower_max_drop = 0.0, jam_prev_spd[6]{}, jam_dist[6]{};
        WorldPos jam_prev_pos[6]{};
        for (int t = 1; t <= 36000; ++t) {
            pj.tick({}, static_cast<uint64_t>(t));
            const auto& snap = pj.snapshot();
            for (size_t i = 0; i < snap.native_items.size(); ++i) {
                for (size_t j = i + 1; j < snap.native_items.size(); ++j) {
                    if (probe_obb_hit_2d(snap.native_items[i].pos, snap.native_items[i].yaw_rad, 410.0, 910.0,
                                         snap.native_items[j].pos, snap.native_items[j].yaw_rad, 410.0, 910.0)) {
                        ++jam_hits;
                    }
                }
            }
            for (int i = 0; i < 6; ++i) {
                const WorldActor* a = pj.find_actor(200 + i);
                const double spd = std::hypot(double(a->vx), double(a->vz));
                if (t > 1) {
                    jam_dist[i] += std::hypot(double(a->pos.x - jam_prev_pos[i].x), double(a->pos.z - jam_prev_pos[i].z));
                    // Measure follower (i=1..5) braking smoothness; leader (i=0) halts at scheduled dwell waypoint.
                    if (i > 0 && jam_prev_spd[i] - spd > follower_max_drop) follower_max_drop = jam_prev_spd[i] - spd;
                }
                if (spd < 1.0) { if (++jam_stop[i] > jam_worst_stop) jam_worst_stop = jam_stop[i]; }
                else jam_stop[i] = 0;
                jam_prev_pos[i] = a->pos; jam_prev_spd[i] = spd;
            }
        }
        double jam_min_dist = jam_dist[0];
        for (int i = 1; i < 6; ++i) if (jam_dist[i] < jam_min_dist) jam_min_dist = jam_dist[i];
        std::printf("  LONG jam_20min (36000t, 6 cars, 90t periodic dwell): hits=%d worst_stop=%ut follower_max_drop=%.1f min_dist=%.0f\n",
                    jam_hits, jam_worst_stop, follower_max_drop, jam_min_dist);
        check(jam_hits == 0 && jam_worst_stop <= 150u && follower_max_drop <= 28.0 && jam_min_dist > 1500000.0,
              "R7-LONG-JAM: 20-minute (36,000t) cyclic jam/release has 0 OBB overlaps, bounded stops & smooth follower braking");
    }

    // 10. 20-MINUTE (36,000-tick) Roundabout endurance test (exact trace.cpp:ring() 10 cars, 24-gon R=6000)!
    {
        std::unique_ptr<PopulationManager> p_up_53(new PopulationManager()); PopulationManager& p = *p_up_53;
        p.init({}, make_default_pool_manifest());
        std::vector<RouteWaypoint> wps;
        for (int i = 0; i < 24; ++i) {
            const double ang = 2.0 * 3.14159265358979323846 * i / 24.0;
            wps.push_back(RouteWaypoint{WorldPos{
                static_cast<int64_t>(std::llround(6000.0 * std::cos(ang))), 0,
                static_cast<int64_t>(std::llround(6000.0 * std::sin(ang)))
            }});
        }
        uint32_t rids[4]{};
        const float spds[4] = {80.0f, 96.0f, 112.0f, 128.0f};
        for (int s = 0; s < 4; ++s) {
            ActorRoute rt{}; rt.waypoints = wps; rt.speed_u_per_tick = spds[s];
            rids[s] = p.add_route(rt);
        }
        for (int i = 0; i < 10; ++i) {
            const uint32_t rid = rids[i % 4];
            ActorSpawnDesc d{}; d.entity_id = 1 + i; d.kind = ActorKind::Vehicle;
            d.pool_kind = SlotPoolKind::Vehicle; d.vehicle_role = VehicleRoleKind::Traffic;
            d.half_x = 410; d.half_z = 910; d.object_id = 139;
            d.route_id = rid; d.route_phase = p.get_route(rid)->total_period_ticks * i / 10.0;
            p.register_actor(d);
        }
        int hits = 0, stopped = 0, dips10 = 0;
        double max_drop = 0.0, prev_spd[10]{}, dist[10]{};
        WorldPos prev_pos[10]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const auto& snap = p.snapshot();
            for (size_t i = 0; i < snap.native_items.size(); ++i) {
                for (size_t j = i + 1; j < snap.native_items.size(); ++j) {
                    if (probe_obb_hit_2d(snap.native_items[i].pos, snap.native_items[i].yaw_rad, 410.0, 910.0,
                                         snap.native_items[j].pos, snap.native_items[j].yaw_rad, 410.0, 910.0)) {
                        ++hits;
                    }
                }
            }
            for (int i = 0; i < 10; ++i) {
                const WorldActor* a = p.find_actor(1 + i);
                const double spd = std::hypot(double(a->vx), double(a->vz));
                if (spd < 1.0) ++stopped;
                if (t > 1) {
                    dist[i] += std::hypot(double(a->pos.x - prev_pos[i].x), double(a->pos.z - prev_pos[i].z));
                    if (prev_spd[i] - spd > max_drop) max_drop = prev_spd[i] - spd;
                }
                if (t > 300 && spd < 70.0) ++dips10;
                prev_pos[i] = a->pos; prev_spd[i] = spd;
            }
        }
        double min_d = dist[0];
        for (int i = 1; i < 10; ++i) if (dist[i] < min_d) min_d = dist[i];
        std::printf("  LONG ring_20min (36000t, 10 cars): hits=%d stopped=%d dips>=10=%d max_drop=%.1f min_dist=%.0f\n",
                    hits, stopped, dips10, max_drop, min_d);
        check(hits == 0 && stopped == 0 && dips10 == 0 && max_drop <= 16.0 && min_d > 2500000.0,
              "R7-LONG-RING: 20-minute (36,000t) roundabout has 0 overlaps, 0 stops, 0 speed dips & smooth motion");
    }

    // 11. 20-MINUTE (36,000-tick) FULL MIXED Busy Street endurance test (ORIGINAL tight Round 4
    //     loops + 200 tight-sidewalk pedestrians at X=+-1920..+-2816 + 64 hostiles + continuous camera)!
    {
        std::unique_ptr<PopulationManager> p_up_54(new PopulationManager()); PopulationManager& p = *p_up_54;
        PopulationConfig cfg{};
        cfg.max_tier0_peds = 32; cfg.max_tier1_peds = 64; cfg.max_tier2_peds = 104;
        cfg.max_tier0_vehicles = 12; cfg.max_tier1_vehicles = 24; cfg.max_tier2_vehicles = 12;
        cfg.max_active_hostiles = 64; cfg.max_tier0_hostiles = 32; cfg.max_tier1_hostiles = 32;
        p.init(cfg, make_default_pool_manifest(195));
        p.reserve_world(1200, 256, 32);

        uint32_t ped_rids[8]{};
        for (int r = 0; r < 8; ++r) {
            ActorRoute rt{}; rt.mode = RouteMode::Back;
            rt.speed_u_per_tick = 24.0f + static_cast<float>(r) * 2.0f;
            const int64_t lx = (r < 4) ? (-2816 + r * 298) : (1920 + (r - 4) * 298);
            rt.waypoints = {{{lx, 2560, -10 * BLOCK_UNITS}, 5, 0.0f, true},
                            {{lx, 2560,  10 * BLOCK_UNITS}, 5, 3.14f, true}};
            ped_rids[r] = p.add_route(rt);
        }
        uint32_t rids[2]{};
        for (int l = 0; l < 2; ++l) {
            ActorRoute rt{}; rt.speed_u_per_tick = 128.0f;
            const int64_t xw = (l == 0) ? -1536 : -512;
            const int64_t xe = (l == 0) ?  1536 :  512;
            rt.waypoints = {{{xw, 2560, -18 * BLOCK_UNITS}}, {{xw, 2560, 18 * BLOCK_UNITS}},
                            {{xe, 2560,  18 * BLOCK_UNITS}}, {{xe, 2560, -18 * BLOCK_UNITS}}};
            rids[l] = p.add_route(rt);
        }
        uint32_t hos_rids[4]{};
        for (int r = 0; r < 4; ++r) {
            ActorRoute rt{}; rt.mode = RouteMode::Back; rt.speed_u_per_tick = 30.0f;
            const int64_t lx = (r - 2) * 1280 + 640;
            rt.waypoints = {{{lx, 2560, -9 * BLOCK_UNITS}}, {{lx, 2560, 9 * BLOCK_UNITS}}};
            hos_rids[r] = p.add_route(rt);
        }
        for (int i = 0; i < 200; ++i) {
            ActorSpawnDesc d{}; d.entity_id = 1 + i; d.kind = ActorKind::Pedestrian;
            d.pool_kind = SlotPoolKind::Pedestrian; d.object_id = 1;
            d.route_id = ped_rids[i & 7]; d.route_phase = static_cast<double>(i * 11);
            p.register_actor(d);
        }
        for (int i = 0; i < 48; ++i) {
            const int l = i & 1, s = i / 2;
            const double per = p.get_route(rids[l])->total_period_ticks;
            ActorSpawnDesc d{}; d.entity_id = 1001 + i; d.kind = ActorKind::Vehicle;
            d.pool_kind = SlotPoolKind::Vehicle; d.vehicle_role = VehicleRoleKind::Traffic;
            d.half_x = 410; d.half_z = 910; d.object_id = 139;
            d.route_id = rids[l]; d.route_phase = (per * s) / 24.0;
            p.register_actor(d);
        }
        for (int i = 0; i < 64; ++i) {
            ActorSpawnDesc d{}; d.entity_id = 1049 + i; d.kind = ActorKind::HostileCreature;
            d.pool_kind = SlotPoolKind::StorySpare; d.object_id = 10;
            d.fixed_native = true; d.fixed_item_index = static_cast<int16_t>(152 + i);
            d.route_id = hos_rids[i & 3]; d.route_phase = static_cast<double>(i * 13);
            p.register_actor(d);
        }
        CameraView cv{}; cv.focus_pos = cv.eye_pos = WorldPos{0, 2560, 0}; cv.forward_z = 1.0f;
        for (uint64_t t = 1; t <= 10; ++t) p.tick(cv, t);

        int hits = 0, mid_hits = 0, ped_hits = 0, rv_turns = 0, flips = 0, fake_frames = 0, backs = 0, last_move = 0;
        size_t min_pub = 999;
        uint32_t stop_run[48]{}, worst_stop = 0;
        double dist[48]{}, prev_spd[48]{}, max_drop = 0.0;
        WorldPos prev_pos[48]{};
        float prev_yaw[48]{};
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        for (int step = 1; step <= 36000; ++step) {
            const int tri_p = (step - 1) % 160;
            const int tri = (tri_p < 80) ? tri_p : (160 - tri_p);
            cv.focus_pos.z = static_cast<int64_t>(tri - 40) * 64;
            cv.eye_pos = cv.focus_pos;
            p.tick(cv, static_cast<uint64_t>(10 + step));
            const auto& snap = p.snapshot();
            struct P { WorldPos pos; float yaw; int idx; };
            P cars[48]{}; int nc = 0;
            WorldPos peds[256]{}; int np = 0;
            for (const auto& nv : snap.native_items) {
                if (nv.kind == ActorKind::Vehicle && nc < 48) {
                    cars[nc++] = {nv.pos, nv.yaw_rad, static_cast<int>(nv.entity_id) - 1001};
                } else if (nv.kind == ActorKind::Pedestrian && np < 256) {
                    peds[np++] = nv.pos;
                }
            }
            for (const auto& t2 : snap.tier2_crowd) {
                if (t2.kind == ActorKind::Vehicle && nc < 48) {
                    cars[nc++] = {t2.pos, t2.yaw, static_cast<int>(t2.entity_id) - 1001};
                } else if (t2.kind == ActorKind::Pedestrian && np < 256) {
                    peds[np++] = t2.pos;
                }
            }
            if (static_cast<size_t>(nc) < min_pub) min_pub = static_cast<size_t>(nc);
            for (int i = 0; i < nc; ++i) {
                for (int j = i + 1; j < nc; ++j) {
                    if (std::llabs(cars[i].pos.x - cars[j].pos.x) > 2500 ||
                        std::llabs(cars[i].pos.z - cars[j].pos.z) > 2500) continue;
                    if (probe_obb_hit_2d(cars[i].pos, cars[i].yaw, 410.0, 910.0,
                                         cars[j].pos, cars[j].yaw, 410.0, 910.0)) ++hits;
                    if (step > 1 && (cars[i].yaw != prev_yaw[cars[i].idx] || cars[j].yaw != prev_yaw[cars[j].idx])) {
                        const double dyi = std::remainder(double(cars[i].yaw) - double(prev_yaw[cars[i].idx]), 6.28318530718);
                        const double dyj = std::remainder(double(cars[j].yaw) - double(prev_yaw[cars[j].idx]), 6.28318530718);
                        for (double f : {0.25, 0.50, 0.75}) {
                            const WorldPos pi{
                                static_cast<int64_t>(std::llround(double(prev_pos[cars[i].idx].x) + double(cars[i].pos.x - prev_pos[cars[i].idx].x) * f)),
                                cars[i].pos.y,
                                static_cast<int64_t>(std::llround(double(prev_pos[cars[i].idx].z) + double(cars[i].pos.z - prev_pos[cars[i].idx].z) * f))
                            };
                            const WorldPos pj{
                                static_cast<int64_t>(std::llround(double(prev_pos[cars[j].idx].x) + double(cars[j].pos.x - prev_pos[cars[j].idx].x) * f)),
                                cars[j].pos.y,
                                static_cast<int64_t>(std::llround(double(prev_pos[cars[j].idx].z) + double(cars[j].pos.z - prev_pos[cars[j].idx].z) * f))
                            };
                            if (probe_obb_hit_2d(pi, float(prev_yaw[cars[i].idx] + dyi * f), 410.0, 910.0,
                                                 pj, float(prev_yaw[cars[j].idx] + dyj * f), 410.0, 910.0)) {
                                ++mid_hits;
                                break;
                            }
                        }
                    }
                }
                const double co = std::cos(double(cars[i].yaw));
                const double si = std::sin(double(cars[i].yaw));
                for (int pi = 0; pi < np; ++pi) {
                    const double dx = double(peds[pi].x - cars[i].pos.x);
                    const double dz = double(peds[pi].z - cars[i].pos.z);
                    if (std::fabs(dx) > 1000.0 || std::fabs(dz) > 1000.0) continue;
                    if (std::fabs(dx * co - dz * si) < 410.0 && std::fabs(dx * si + dz * co) < 910.0) {
                        ++ped_hits;
                    }
                }
            }
            bool any_mv = false;
            for (int i = 0; i < 48; ++i) {
                const WorldActor* a = p.find_actor(1001 + i);
                const double spd = std::hypot(double(a->vx), double(a->vz));
                if (step > 1) {
                    const double d = std::hypot(double(a->pos.x - prev_pos[i].x), double(a->pos.z - prev_pos[i].z));
                    dist[i] += d;
                    if (d > 0.5) any_mv = true;
                    else if (spd > 1.0) ++fake_frames;
                    if (prev_spd[i] - spd > max_drop) max_drop = prev_spd[i] - spd;
                    const double ang_deg = std::fabs(std::remainder(double(a->yaw_rad) - double(prev_yaw[i]), 6.28318530718)) * 57.295779513;
                    if (ang_deg > 175.0) ++flips;
                    const bool is_rev = (a->vx * std::sin(a->yaw_rad) + a->vz * std::cos(a->yaw_rad)) < -1.0f;
                    if (is_rev) {
                        ++backs;
                        if (ang_deg > 30.0) ++rv_turns;
                    }
                }
                if (spd < 1.0) { if (++stop_run[i] > worst_stop) worst_stop = stop_run[i]; }
                else stop_run[i] = 0;
                prev_pos[i] = a->pos; prev_yaw[i] = a->yaw_rad; prev_spd[i] = spd;
            }
            if (any_mv) last_move = step;
        }
        const uint64_t busy_allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        double min_d = dist[0], max_d = dist[0];
        for (int i = 1; i < 48; ++i) {
            if (dist[i] < min_d) min_d = dist[i];
            if (dist[i] > max_d) max_d = dist[i];
        }
        std::printf("  LONG busy_20min_mixed (36000t, 48 cars+200 peds+64 hos): hits=%d mid=%d ped=%d flips=%d rvturns=%d fake=%d backs=%d min_pub=%zu last_move=%d worst_stop=%ut max_drop=%.1f dist=%.0f..%.0f allocs=%llu\n",
                    hits, mid_hits, ped_hits, flips, rv_turns, fake_frames, backs, min_pub, last_move, worst_stop, max_drop, min_d, max_d,
                    static_cast<unsigned long long>(busy_allocs));
        check(hits == 0 && mid_hits == 0 && ped_hits == 0 && flips == 0 && rv_turns == 0 && fake_frames == 0 &&
              backs <= 6000 && min_pub == 48 && last_move == 36000 && worst_stop <= 300u &&
              max_drop <= 36.0 && min_d >= 380000.0 && busy_allocs == 0,
              "R7-LONG-BUSY: 20-minute (36,000t) full mixed tight busy street flows continuously (0 car/ped/swept hits, 0 flips, drop<=36, 0 allocs)");
    }
}

void probe_round8_traffic_density_and_wiring() {
    std::printf("\n=== Probe: Single-Lane Progress, Swept Turns, Ped Crossing, Same-Cell & Wiring ===\n");

    auto swept_hit_2d = [](WorldPos pa0, float ya0, WorldPos pa1, float ya1,
                           WorldPos pb0, float yb0, WorldPos pb1, float yb1) -> bool {
        const double dya = std::remainder(double(ya1) - double(ya0), 6.28318530718);
        const double dyb = std::remainder(double(yb1) - double(yb0), 6.28318530718);
        for (double f : {0.25, 0.50, 0.75}) {
            const WorldPos pa{
                static_cast<int64_t>(std::llround(double(pa0.x) + double(pa1.x - pa0.x) * f)), 0,
                static_cast<int64_t>(std::llround(double(pa0.z) + double(pa1.z - pa0.z) * f))
            };
            const WorldPos pb{
                static_cast<int64_t>(std::llround(double(pb0.x) + double(pb1.x - pb0.x) * f)), 0,
                static_cast<int64_t>(std::llround(double(pb0.z) + double(pb1.z - pb0.z) * f))
            };
            if (probe_obb_hit_2d(pa, float(ya0 + dya * f), 410.0, 910.0,
                                 pb, float(yb0 + dyb * f), 410.0, 910.0)) {
                return true;
            }
        }
        return false;
    };

    // 1. Opposing single-lane corridor (36,000t): X=0, Z in [-16384,+16384], private returns X=+-6144,
    //    in-view camera (eye_pos.z=-40000). Must resolve head-on conflict to refuge, alternate via
    //    pre-entry corridor reservation, and record dozens of real exits/laps with 0 livelock!
    {
        std::unique_ptr<PopulationManager> p_up_55(new PopulationManager()); PopulationManager& p = *p_up_55;
        p.init({}, make_default_pool_manifest());
        for (int s : {-1, 1}) {
            ActorRoute rt{}; rt.speed_u_per_tick = 96.0f;
            rt.waypoints = {
                {{0, 0, -16384 * s}}, {{0, 0, 16384 * s}},
                {{6144 * s, 0, 16384 * s}}, {{6144 * s, 0, -16384 * s}}
            };
            ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(2 + s);
            a.kind = ActorKind::Vehicle; a.pool_kind = SlotPoolKind::Vehicle;
            a.vehicle_role = VehicleRoleKind::Traffic; a.ambient = true;
            a.half_x = 410; a.half_z = 910; a.object_id = 139;
            a.route_id = p.add_route(rt); a.route_phase = 128.0;
            p.register_actor(a);
        }
        CameraView v{}; v.eye_pos.z = -40000;
        int hits = 0, mid = 0, rvturns = 0, fakes = 0, exits[2]{};
        bool on_return[2]{};
        WorldPos prev_p[2]{}; float prev_y[2]{}; double prev_s[2]{}; double max_drop = 0.0;
        for (int t = 1; t <= 36000; ++t) {
            p.tick(v, static_cast<uint64_t>(t));
            const WorldActor* a0 = p.find_actor(1);
            const WorldActor* a1 = p.find_actor(3);
            if (!a0 || !a1) break;
            if (probe_obb_hit_2d(a0->pos, a0->yaw_rad, 410.0, 910.0, a1->pos, a1->yaw_rad, 410.0, 910.0)) ++hits;
            if (t > 1 && swept_hit_2d(prev_p[0], prev_y[0], a0->pos, a0->yaw_rad,
                                      prev_p[1], prev_y[1], a1->pos, a1->yaw_rad)) ++mid;
            const WorldActor* arr[2] = {a0, a1};
            for (int k = 0; k < 2; ++k) {
                const bool ret = std::llabs(arr[k]->pos.x) > 4000;
                if (ret && !on_return[k]) ++exits[k];
                on_return[k] = ret;
                const double spd = std::hypot(double(arr[k]->vx), double(arr[k]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(arr[k]->pos.x - prev_p[k].x), double(arr[k]->pos.z - prev_p[k].z));
                    if (d < 0.5 && spd > 1.0) ++fakes;
                    if (prev_s[k] - spd > max_drop) max_drop = prev_s[k] - spd;
                    const double ang = std::fabs(std::remainder(double(arr[k]->yaw_rad) - double(prev_y[k]), 6.28318530718)) * 57.295779513;
                    const bool rev = (arr[k]->vx * std::sin(arr[k]->yaw_rad) + arr[k]->vz * std::cos(arr[k]->yaw_rad)) < -1.0f;
                    if (rev && ang > 30.0) ++rvturns;
                }
                prev_p[k] = arr[k]->pos; prev_y[k] = arr[k]->yaw_rad; prev_s[k] = spd;
            }
        }
        const WorldActor* c1 = p.find_actor(1);
        const WorldActor* c3 = p.find_actor(3);
        std::printf("  R8-SINGLELANE (36000t): hits=%d mid=%d rvturns=%d fakes=%d max_drop=%.1f exits=%d/%d phase=%.0f/%.0f\n",
                    hits, mid, rvturns, fakes, max_drop, exits[0], exits[1],
                    c1 ? c1->route_phase : 0.0, c3 ? c3->route_phase : 0.0);
        check(c1 && c3 && hits == 0 && mid == 0 && rvturns == 0 && fakes == 0 &&
              max_drop <= 32.0 && exits[0] >= 25 && exits[1] >= 25 &&
              c1->route_phase > 25000.0 && c3->route_phase > 25000.0,
              "R8-SINGLELANE: opposing single-lane corridor resolves head-on conflict with >=25 exits each, 0 overlaps, 0 swept hits");
    }

    // 2. Pedestrian-vehicle T-junction crossing (36,000t): 0 car-car overlaps, 0 ped-in-car OBB overlaps,
    //    and continuous progress for both vehicles and both crossing walkers!
    {
        std::unique_ptr<PopulationManager> p_up_56(new PopulationManager()); PopulationManager& p = *p_up_56;
        p.init({}, make_default_pool_manifest());
        for (int i = 0; i < 4; ++i) {
            ActorRoute rt{}; rt.speed_u_per_tick = (i == 0) ? 128.0f : ((i == 1) ? 96.0f : 32.0f);
            if (i == 0) rt.waypoints = {{{-8192, 0, 0}}, {{8192, 0, 0}}, {{8192, 0, 5120}}, {{-8192, 0, 5120}}};
            if (i == 1) rt.waypoints = {{{0, 0, -6144}}, {{0, 0, 0}}, {{8192, 0, 0}}, {{8192, 0, -6144}}};
            if (i == 2) rt.waypoints = {{{2048, 0, -2048}}, {{2048, 0, 2048}}};
            if (i == 3) rt.waypoints = {{{-2048, 0, -2048}}, {{2048, 0, -2048}}};
            ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(1 + i);
            a.route_id = p.add_route(rt); a.object_id = 1;
            if (i < 2) {
                a.kind = ActorKind::Vehicle; a.pool_kind = SlotPoolKind::Vehicle;
                a.vehicle_role = VehicleRoleKind::Traffic;
                a.half_x = 410; a.half_z = 910; a.object_id = 139;
            }
            p.register_actor(a);
        }
        int car_hits = 0, mid = 0, ped_in_car = 0;
        uint32_t worst_stop = 0, stop_run[2]{};
        double dist[2]{}, prev_s[2]{}, max_drop = 0.0;
        WorldPos prev_p[2]{}; float prev_y[2]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const WorldActor* c0 = p.find_actor(1);
            const WorldActor* c1 = p.find_actor(2);
            const WorldActor* w0 = p.find_actor(3);
            const WorldActor* w1 = p.find_actor(4);
            if (probe_obb_hit_2d(c0->pos, c0->yaw_rad, 410.0, 910.0, c1->pos, c1->yaw_rad, 410.0, 910.0)) ++car_hits;
            if (t > 1 && swept_hit_2d(prev_p[0], prev_y[0], c0->pos, c0->yaw_rad,
                                      prev_p[1], prev_y[1], c1->pos, c1->yaw_rad)) ++mid;
            const WorldActor* cs[2] = {c0, c1};
            const WorldActor* ws[2] = {w0, w1};
            for (int ci = 0; ci < 2; ++ci) {
                const double co = std::cos(double(cs[ci]->yaw_rad));
                const double si = std::sin(double(cs[ci]->yaw_rad));
                for (int wi = 0; wi < 2; ++wi) {
                    const double dx = double(ws[wi]->pos.x - cs[ci]->pos.x);
                    const double dz = double(ws[wi]->pos.z - cs[ci]->pos.z);
                    if (std::fabs(dx * co - dz * si) < 410.0 && std::fabs(dx * si + dz * co) < 910.0) {
                        ++ped_in_car;
                    }
                }
                const double spd = std::hypot(double(cs[ci]->vx), double(cs[ci]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(cs[ci]->pos.x - prev_p[ci].x), double(cs[ci]->pos.z - prev_p[ci].z));
                    dist[ci] += d;
                    if (d < 0.5) { if (++stop_run[ci] > worst_stop) worst_stop = stop_run[ci]; }
                    else stop_run[ci] = 0;
                    if (prev_s[ci] - spd > max_drop) max_drop = prev_s[ci] - spd;
                }
                prev_p[ci] = cs[ci]->pos; prev_y[ci] = cs[ci]->yaw_rad; prev_s[ci] = spd;
            }
        }
        const WorldActor* w0 = p.find_actor(3);
        const WorldActor* w1 = p.find_actor(4);
        std::printf("  R8-PED-TEE (36000t): car_hits=%d mid=%d ped_in_car=%d worst_stop=%ut max_drop=%.1f car_dist=%.0f/%.0f ped_phase=%.0f/%.0f\n",
                    car_hits, mid, ped_in_car, worst_stop, max_drop, dist[0], dist[1],
                    w0->route_phase, w1->route_phase);
        check(car_hits == 0 && mid == 0 && ped_in_car == 0 && worst_stop <= 120u &&
              max_drop <= 32.0 && dist[0] > 2000000.0 && dist[1] > 2000000.0 &&
              w0->route_phase > 20000.0 && w1->route_phase > 20000.0,
              "R8-PED-TEE: 36,000-tick pedestrian T-crossing has 0 ped-in-car overlaps, 0 car overlaps & continuous motion");
    }

    // 3. Rear-obstacle 4-way box (36,000t): 4 parked rear obstacles 1900u behind each approach corner.
    //    Asserts 0 overlaps, 0 swept mid-tick hits, 0 reverse turns > 30 deg, and continuous flow!
    {
        std::unique_ptr<PopulationManager> p_up_57(new PopulationManager()); PopulationManager& p = *p_up_57;
        p.init({}, make_default_pool_manifest());
        const WorldPos pts[4][4] = {
            {{ -2400, 0,   920}, {  4000, 0,   920}, {  4000, 0,  6000}, { -2400, 0,  6000}},
            {{   920, 0,  2400}, {   920, 0, -4000}, {  6000, 0, -4000}, {  6000, 0,  2400}},
            {{  2400, 0,  -920}, { -4000, 0,  -920}, { -4000, 0, -6000}, {  2400, 0, -6000}},
            {{  -920, 0, -2400}, {  -920, 0,  4000}, { -6000, 0,  4000}, { -6000, 0, -2400}},
        };
        for (int i = 0; i < 4; ++i) {
            ActorRoute rt{}; rt.speed_u_per_tick = 96.0f;
            for (int w = 0; w < 4; ++w) rt.waypoints.push_back(RouteWaypoint{pts[i][w]});
            ActorSpawnDesc d{}; d.entity_id = static_cast<EntityId>(10 + i);
            d.kind = ActorKind::Vehicle; d.pool_kind = SlotPoolKind::Vehicle;
            d.vehicle_role = VehicleRoleKind::Traffic;
            d.half_x = 410; d.half_z = 910; d.object_id = 139;
            d.route_id = p.add_route(rt);
            p.register_actor(d);

            WorldPos ppos = pts[i][0];
            ppos.x += 1900 * (ppos.x / 2400);
            ppos.z += 1900 * (ppos.z / 2400);
            ActorSpawnDesc pd{}; pd.entity_id = static_cast<EntityId>(20 + i);
            pd.kind = ActorKind::Vehicle; pd.pool_kind = SlotPoolKind::Vehicle;
            pd.vehicle_role = VehicleRoleKind::ParkedCommon;
            pd.pos = ppos; pd.yaw_rad = static_cast<float>(1 - i) * 1.570796327f;
            pd.half_x = 410; pd.half_z = 910; pd.object_id = 139;
            p.register_actor(pd);
        }
        int hits = 0, mid = 0, rvturns = 0;
        uint32_t worst_stop = 0, stop_run[4]{};
        double dist[4]{}, prev_s[4]{}, max_drop = 0.0;
        WorldPos prev_p[8]{}; float prev_y[8]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const WorldActor* all[8]{};
            for (int i = 0; i < 4; ++i) { all[i] = p.find_actor(10 + i); all[4 + i] = p.find_actor(20 + i); }
            for (int i = 0; i < 8; ++i) {
                for (int j = i + 1; j < 8; ++j) {
                    if (probe_obb_hit_2d(all[i]->pos, all[i]->yaw_rad, 410.0, 910.0,
                                         all[j]->pos, all[j]->yaw_rad, 410.0, 910.0)) ++hits;
                    if (t > 1 && (i < 4 || j < 4) &&
                        (all[i]->yaw_rad != prev_y[i] || all[j]->yaw_rad != prev_y[j])) {
                        if (swept_hit_2d(prev_p[i], prev_y[i], all[i]->pos, all[i]->yaw_rad,
                                         prev_p[j], prev_y[j], all[j]->pos, all[j]->yaw_rad)) ++mid;
                    }
                }
            }
            for (int i = 0; i < 4; ++i) {
                const double spd = std::hypot(double(all[i]->vx), double(all[i]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(all[i]->pos.x - prev_p[i].x), double(all[i]->pos.z - prev_p[i].z));
                    dist[i] += d;
                    if (d < 0.5) { if (++stop_run[i] > worst_stop) worst_stop = stop_run[i]; }
                    else stop_run[i] = 0;
                    if (prev_s[i] - spd > max_drop) max_drop = prev_s[i] - spd;
                    const double ang = std::fabs(std::remainder(double(all[i]->yaw_rad) - double(prev_y[i]), 6.28318530718)) * 57.295779513;
                    const bool rev = (all[i]->vx * std::sin(all[i]->yaw_rad) + all[i]->vz * std::cos(all[i]->yaw_rad)) < -1.0f;
                    if (rev && ang > 30.0) ++rvturns;
                }
                prev_s[i] = spd;
            }
            for (int i = 0; i < 8; ++i) { prev_p[i] = all[i]->pos; prev_y[i] = all[i]->yaw_rad; }
        }
        double min_d = dist[0];
        for (int i = 1; i < 4; ++i) if (dist[i] < min_d) min_d = dist[i];
        std::printf("  R8-BOX-REAR (36000t): hits=%d mid=%d rvturns=%d worst_stop=%ut max_drop=%.1f min_dist=%.0f\n",
                    hits, mid, rvturns, worst_stop, max_drop, min_d);
        check(hits == 0 && mid == 0 && rvturns == 0 && worst_stop <= 240u &&
              max_drop <= 32.0 && min_d > 2000000.0,
              "R8-BOX-REAR: 4-way box with rear parked obstacles flows continuously (0 overlaps, 0 swept hits, 0 reverse snaps)");
    }

    // 4. Same-cell extreme-density engaged hostiles (x=240 vs origin x=0): tick-1 Tier 0 wake with 0 allocs!
    for (int n : {128, 2000, 20000}) {
        std::unique_ptr<PopulationManager> p_up_58(new PopulationManager()); PopulationManager& p = *p_up_58;
        p.init({}, make_default_pool_manifest());
        p.reserve_world(static_cast<size_t>(n));
        for (int i = 1; i <= n; ++i) {
            ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(i);
            a.kind = ActorKind::HostileCreature; a.object_id = 10;
            a.pos.x = (i == n / 2) ? 0 : 240;
            a.pin_flags = PIN_HOSTILE_ENGAGED;
            p.register_actor(a);
        }
        const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
        int first_t0 = 0;
        for (int t = 1; t <= 10; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            if (!first_t0 && p.find_actor(static_cast<EntityId>(n / 2))->tier == SimTier::Tier0) first_t0 = t;
        }
        const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
        check(first_t0 == 1 && allocs == 0,
              n == 20000 ? "R8-SAMECELL: origin engaged hostile wakes on tick 1 among 20,000 at x=240 (0 allocs)"
                         : "R8-SAMECELL: origin engaged hostile wakes on tick 1 among same-microcell crowd (0 allocs)");
    }

}

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
static void probe_round8_wired_cases() {
    // 5. Linked VehicleRegistry coordination regression suite (runs when built against real vehicle_pool.h):
    //    verifies single refusal, multi-item journal rollback, double-fault recovery state, pre-flight
    //    EntityId collision, role-downgrade rejection, full surviving/sleeping snapshot restore,
    //    release_level_storage refusal under live reservations, live patrol pose ranking, and explicit unbind.
    using namespace trmod::veh_rt;
    using Role = VehicleRoleKind;
    using Wire = ScopedVehicleRegistryBinding;

    struct ScriptedBackend : PopulationItemReservationBackend {
        int refuse_once_item = 0;
        bool refuse_all = false;
        bool reserve(VehicleHandle h, int item) override {
            if (refuse_all) return false;
            if (item == refuse_once_item) { refuse_once_item = 0; return false; }
            return PopulationItemReservationBackend::reserve(h, item);
        }
    };

    auto make_bank = [](trmod::veh::DefBank& bank, bool oneoff) {
        bank.defs.clear();
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
        bank.defs.back().object_id = 119;
        bank.defs.back().rarity = oneoff ? trmod::veh::Rarity::OneOff : trmod::veh::Rarity::Common;
    };

    // 5a. Single refusal on release_carrier_coordinated & 2-item journal rollback on restore_snapshot_coordinated
    for (int mode = 0; mode < 3; ++mode) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        ScriptedBackend b;
        std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
        VehicleRegistry& r = *rp;
        trmod::veh::DefBank bank;
        make_bank(bank, mode != 2); r.set_def_bank(&bank);
        Wire w(p, b, r);
        auto pat84 = r.register_traffic(84, "traffic", 139, -1, 0, 0, -100000, 0, 0);
        check(w.attach_from_registry(pat84, Role::Traffic) != INVALID_ID, "R8-WIRED: attach pat84");
        if (mode == 2) {
            auto pat85 = r.register_traffic(85, "traffic", 139, -1, 0, 0, -100000, 0, 0);
            check(w.attach_from_registry(pat85, Role::Traffic) != INVALID_ID, "R8-WIRED: attach pat85");
        }
        std::unique_ptr<WiredRegistrySnapshot> snp(new WiredRegistrySnapshot());
        w.take_snapshot_coordinated(*snp);
        std::unique_ptr<trmod::veh::GarageData> gp(new trmod::veh::GarageData());
        trmod::veh::GarageData& g = *gp;
        auto loan = (mode == 2)
            ? w.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t", {}, 0, 0, Role::OwnedOrOneOff)
            : w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
        check(loan.valid(), "R8-WIRED: acquire loan");
        if (mode == 2) {
            check(w.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t", {}, 0, 0, Role::OwnedOrOneOff).valid(),
                  "R8-WIRED: acquire second loan");
        }
        p.tick({}, 1);
        b.refuse_once_item = (mode == 2) ? 85 : 84;
        const bool ok = mode ? w.restore_snapshot_coordinated(*snp) : w.release_carrier_coordinated(loan, &g);
        const size_t want_n = (mode == 2) ? 2u : 1u;
        check(!ok && p.alive_actor_count() == want_n && p.snapshot().native_items.size() == want_n &&
              w.verify_wired_invariants(),
              "R8-WIRED: single-refusal release/restore/2-item rollback preserves actors, snapshot & invariants");
    }

    // 5b. Double-fault surfaces RollbackFailed + needs_recovery()
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        ScriptedBackend b;
        std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
        VehicleRegistry& r = *rp;
        trmod::veh::DefBank bank;
        make_bank(bank, true); r.set_def_bank(&bank);
        Wire w(p, b, r);
        auto pat = r.register_traffic(84, "traffic", 139, -1, 0, 0, -100000, 0, 0);
        w.attach_from_registry(pat, Role::Traffic);
        std::unique_ptr<trmod::veh::GarageData> gp(new trmod::veh::GarageData());
        trmod::veh::GarageData& g = *gp;
        auto loan = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
        b.refuse_all = true;
        const bool ok = w.release_carrier_coordinated(loan, &g);
        check(!ok && w.last_op_status() == WiredOpStatus::RollbackFailed && w.needs_recovery() &&
              r.backup_for_item(84)->recovery_needed && !w.verify_wired_invariants(&g),
              "R8-WIRED: double-fault surfaces RollbackFailed and explicit recovery_needed state");
        b.refuse_all = false;
    }

    // 5c. Checked role validation (OneOff -> PlayerDriven ok, -> Traffic rejected with pins intact)
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        PopulationItemReservationBackend b(p);
        std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
        VehicleRegistry& r = *rp;
        trmod::veh::DefBank bank;
        make_bank(bank, true); r.set_def_bank(&bank);
        Wire w(p, b, r);
        w.attach_from_registry(r.register_traffic(84, "traffic", 139, -1, 0, 0, -100000, 0, 0), Role::Traffic);
        std::unique_ptr<trmod::veh::GarageData> gp(new trmod::veh::GarageData());
        trmod::veh::GarageData& g = *gp;
        auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
        const EntityId eid = external_vehicle_entity_id(h);
        const bool drive_ok = p.set_vehicle_role(eid, Role::PlayerDriven, h.id, h.gen);
        const bool down_ok  = p.set_vehicle_role(eid, Role::Traffic, h.id, h.gen);
        check(drive_ok && !down_ok && (p.find_actor(eid)->pin_flags & PIN_OWNED_VEHICLE) != 0u &&
              w.verify_wired_invariants(&g),
              "R8-WIRED: OneOff role allows PlayerDriven and rejects downgrade to Traffic");
    }

    // 5d. Full surviving-actor restore (role, pins, route, half_z, pose) + sleep/active restore + storage guard
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        PopulationItemReservationBackend b(p);
        std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
        VehicleRegistry& r = *rp;
        trmod::veh::DefBank bank;
        make_bank(bank, false); r.set_def_bank(&bank);
        Wire w(p, b, r);
        auto pat = r.register_traffic(84, "traffic", 139, -1, 0, 0, 0, 0, 0);
        ActorRoute rt{}; rt.waypoints = {{{0, 0, 0}}, {{0, 0, 20000}}};
        const uint32_t rid = p.add_route(rt);
        const EntityId e = w.attach_from_registry(pat, Role::Traffic, 0, 410, 380, 1900, rid);
        p.tick({}, 1);
        std::unique_ptr<WiredRegistrySnapshot> sp(new WiredRegistrySnapshot());
        w.take_snapshot_coordinated(*sp);
        p.set_vehicle_role(e, Role::ParkedCommon, pat.id, pat.gen);
        check(w.restore_snapshot_coordinated(*sp), "R8-WIRED: survivor restore succeeds");
        const WorldActor* a = p.find_actor(e);
        p.tick({}, 2);
        check(a && a->vehicle_role == Role::Traffic && a->pin_flags == PIN_NONE &&
              a->route_id == rid && a->half_z == 1900 && a->pos.z == 64 && w.verify_wired_invariants(),
              "R8-WIRED: surviving actor restore restores role, pins, route, half_z & motion");
        // Unordered release_level_storage must refuse while locked with live reservations!
        p.release_level_storage();
        check(p.alive_actor_count() == 1 && p.find_actor(e) != nullptr && w.verify_wired_invariants(),
              "R8-WIRED: release_level_storage refused when locked with live reservations");
        w.reload();
        p.release_level_storage();
        check(p.alive_actor_count() == 0 && p.grid().indexed_count() == 0 && w.verify_wired_invariants(),
              "R8-WIRED: ordered reload then release_level_storage frees storage cleanly");
    }

    // 5e. Sleep restore, live patrol pose ranking (item 85), pre-flight EntityId collision & explicit unbind
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        PopulationItemReservationBackend b(p);
        std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
        VehicleRegistry& r = *rp;
        trmod::veh::DefBank bank;
        make_bank(bank, false); r.set_def_bank(&bank);
        {
            Wire w(p, b, r);
            auto a = r.register_traffic(84, "traffic", 139, -1, 0, 0, -120000, 0, 0);
            auto b2 = r.register_traffic(85, "traffic", 139, -1, 0, 0, -100000, 0, 0);
            const EntityId ea = w.attach_from_registry(a, Role::Traffic);
            const EntityId eb = w.attach_from_registry(b2, Role::Traffic);
            p.tick({}, 1);
            std::unique_ptr<WiredRegistrySnapshot> sleep_snap(new WiredRegistrySnapshot());
            w.take_snapshot_coordinated(*sleep_snap);
            CameraView cv{}; cv.focus_pos = cv.eye_pos = WorldPos{0, 0, -100000};
            for (int t = 2; t <= 10; ++t) p.tick(cv, static_cast<uint64_t>(t));
            check(p.active_actor_count() >= 1 && w.restore_snapshot_coordinated(*sleep_snap) &&
                  p.active_actor_count() == 0 && p.snapshot().native_items.empty() &&
                  p.find_actor(ea)->tier == SimTier::Tier3,
                  "R8-WIRED: restore_snapshot_coordinated demotes active actor back to Tier3 sleep");

            p.set_actor_pose_checked(ea, a.id, a.gen, WorldPos{0, 0, -94000}, 0, 0.0f);
            p.set_actor_pose_checked(eb, b2.id, b2.gen, WorldPos{0, 0, -150000}, 0, 0.0f);
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t", {}, 0, 0, Role::OwnedOrOneOff);
            check(h.valid() && r.find(h)->native_item == 85,
                  "R8-WIRED: live patrol pose sync selects farthest population patrol (item 85)");

            // Pre-flight EntityId collision blocks release without mutating registry!
            ActorSpawnDesc ped{}; ped.entity_id = eb; ped.object_id = 1;
            check(p.register_actor(ped), "R8-WIRED: register colliding EntityId pedestrian");
            check(!w.release_carrier_coordinated(h) &&
                  w.last_op_status() == WiredOpStatus::PreFlightConflict &&
                  r.find(h) != nullptr && b.owner_of(85) == h && w.verify_wired_invariants(),
                  "R8-WIRED: pre-flight EntityId collision aborts release with zero registry mutation");
        }
        check(!r.has_external_backend() && !r.has_live_reservations(),
              "R8-WIRED: ~ScopedVehicleRegistryBinding explicitly unbinds backend on scope exit");
    }
}
#endif

void probe_round9_regressions() {
    std::printf("\n=== Probe: Convoy Refuge, Crossing Starvation, Smooth Hairpins, Closer Density & Coordinator ===\n");

    auto swept_hit_2d = [](WorldPos pa0, float ya0, WorldPos pa1, float ya1,
                           WorldPos pb0, float yb0, WorldPos pb1, float yb1) -> bool {
        const double dya = std::remainder(double(ya1) - double(ya0), 6.28318530718);
        const double dyb = std::remainder(double(yb1) - double(yb0), 6.28318530718);
        for (double f : {0.25, 0.50, 0.75}) {
            const WorldPos pa{
                static_cast<int64_t>(std::llround(double(pa0.x) + double(pa1.x - pa0.x) * f)), 0,
                static_cast<int64_t>(std::llround(double(pa0.z) + double(pa1.z - pa0.z) * f))
            };
            const WorldPos pb{
                static_cast<int64_t>(std::llround(double(pb0.x) + double(pb1.x - pb0.x) * f)), 0,
                static_cast<int64_t>(std::llround(double(pb0.z) + double(pb1.z - pb0.z) * f))
            };
            if (probe_obb_hit_2d(pa, float(ya0 + dya * f), 410.0, 910.0,
                                 pb, float(yb0 + dyb * f), 410.0, 910.0)) {
                return true;
            }
        }
        return false;
    };

    // 1. Three-car refuge convoy (adverse.cpp:convoy(32, 64, 96) - 36,000 ticks each!):
    //    ID 4 follows northbound ID 3 opposing southbound ID 1; must propagate retreat cleanly
    //    through the refuge corner and produce >= 25 forward exits per car with bounded stops!
    for (int gap : {32, 64, 96}) {
        std::unique_ptr<PopulationManager> p_up_59(new PopulationManager()); PopulationManager& p = *p_up_59;
        p.init({}, make_default_pool_manifest());
        const int ids[3] = {1, 3, 4};
        for (int k = 0; k < 3; ++k) {
            const int id = ids[k];
            const int s = (id == 1) ? -1 : 1;
            ActorRoute rt{}; rt.speed_u_per_tick = 96.0f;
            rt.waypoints = {
                {{0, 0, -16384 * s}}, {{0, 0, 16384 * s}},
                {{6144 * s, 0, 16384 * s}}, {{6144 * s, 0, -16384 * s}}
            };
            ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(id);
            a.kind = ActorKind::Vehicle; a.pool_kind = SlotPoolKind::Vehicle;
            a.vehicle_role = VehicleRoleKind::Traffic; a.ambient = true;
            a.half_x = 410; a.half_z = 910; a.object_id = 139;
            a.route_id = p.add_route(rt);
            a.route_phase = (id == 4) ? static_cast<double>(128 - gap) : 128.0;
            p.register_actor(a);
        }
        CameraView v{}; v.eye_pos.z = -40000;
        int hits = 0, mid = 0, rvturns = 0, fakes = 0, exits[3]{}, last_abs_x[3]{};
        uint32_t stop_run[3]{}, max_stop = 0;
        WorldPos prev_p[3]{}; float prev_y[3]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick(v, static_cast<uint64_t>(t));
            const WorldActor* arr[3] = {p.find_actor(1), p.find_actor(3), p.find_actor(4)};
            if (!arr[0] || !arr[1] || !arr[2]) { hits = 999; break; }
            for (int i = 0; i < 3; ++i) {
                for (int j = i + 1; j < 3; ++j) {
                    if (probe_obb_hit_2d(arr[i]->pos, arr[i]->yaw_rad, 410.0, 910.0,
                                         arr[j]->pos, arr[j]->yaw_rad, 410.0, 910.0)) ++hits;
                    if (t > 1 && swept_hit_2d(prev_p[i], prev_y[i], arr[i]->pos, arr[i]->yaw_rad,
                                              prev_p[j], prev_y[j], arr[j]->pos, arr[j]->yaw_rad)) ++mid;
                }
            }
            for (int k = 0; k < 3; ++k) {
                const int s = (ids[k] == 1) ? -1 : 1;
                const int ax = static_cast<int>(std::llabs(arr[k]->pos.x));
                if (t > 1 && last_abs_x[k] < 2048 && ax >= 2048 && s * arr[k]->pos.z > 15000) {
                    ++exits[k];
                }
                last_abs_x[k] = ax;
                const double spd = std::hypot(double(arr[k]->vx), double(arr[k]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(arr[k]->pos.x - prev_p[k].x), double(arr[k]->pos.z - prev_p[k].z));
                    if (d < 0.5 && spd > 1.0) ++fakes;
                    if (d < 0.5) { if (++stop_run[k] > max_stop) max_stop = stop_run[k]; }
                    else stop_run[k] = 0;
                    const double ang = std::fabs(std::remainder(double(arr[k]->yaw_rad) - double(prev_y[k]), 6.28318530718)) * 57.295779513;
                    const bool rev = (arr[k]->vx * std::sin(arr[k]->yaw_rad) + arr[k]->vz * std::cos(arr[k]->yaw_rad)) < -1.0f;
                    if (rev && ang > 30.0) ++rvturns;
                }
                prev_p[k] = arr[k]->pos; prev_y[k] = arr[k]->yaw_rad;
            }
        }
        std::printf("  R9-CONVOY (gap=%d, 36000t): hits=%d mid=%d rvturns=%d fakes=%d max_stop=%ut exits=%d/%d/%d\n",
                    gap, hits, mid, rvturns, fakes, max_stop, exits[0], exits[1], exits[2]);
        check(hits == 0 && mid == 0 && rvturns == 0 && fakes == 0 && max_stop <= 400u &&
              exits[0] >= 25 && exits[1] >= 25 && exits[2] >= 25,
              "R9-CONVOY: 3-car refuge convoy resolves cleanly with >=25 forward exits each & bounded stops");
    }

    // 2. Continuous pedestrian crossing starvation (stream.cpp - 36,000 ticks, interval=16 & 32):
    //    car must receive fair bounded crosswalk turns while walkers also maintain high throughput!
    for (int iv : {16, 32}) {
        std::unique_ptr<PopulationManager> p_up_60(new PopulationManager()); PopulationManager& p = *p_up_60;
        p.init({}, make_default_pool_manifest());
        ActorRoute road{}; road.speed_u_per_tick = 96.0f;
        road.waypoints = {{{-8192, 0, 0}}, {{8192, 0, 0}}, {{8192, 0, 6144}}, {{-8192, 0, 6144}}};
        ActorSpawnDesc car{}; car.entity_id = 1; car.object_id = 139; car.route_id = p.add_route(road);
        car.kind = ActorKind::Vehicle; car.pool_kind = SlotPoolKind::Vehicle;
        car.vehicle_role = VehicleRoleKind::Traffic; car.half_x = 410; car.half_z = 910;
        p.register_actor(car);
        ActorRoute walk{}; walk.speed_u_per_tick = 32.0f;
        walk.waypoints = {{{0, 0, -2048}}, {{0, 0, 3072}}};
        const uint32_t wrid = p.add_route(walk);
        std::vector<EntityId> wids;
        int passed = 0, done = 0, ped_hits = 0;
        uint32_t stop_run = 0, max_stop = 0;
        int64_t last_x = -8192;
        WorldPos prev_cp{}; double prev_cs = 0.0, max_drop = 0.0;
        for (int t = 1; t <= 36000; ++t) {
            if ((t - 1) % iv == 0) {
                ActorSpawnDesc w{}; w.entity_id = static_cast<EntityId>(10 + t);
                w.object_id = 1; w.route_id = wrid;
                p.register_actor(w);
                wids.push_back(w.entity_id);
            }
            p.tick({}, static_cast<uint64_t>(t));
            const WorldActor* v = p.find_actor(1);
            if (!v) break;
            if (last_x < 0 && v->pos.x >= 0 && v->pos.z == 0) ++passed;
            last_x = v->pos.x;
            const double spd = std::hypot(double(v->vx), double(v->vz));
            if (t > 1) {
                if (prev_cs - spd > max_drop) max_drop = prev_cs - spd;
                const double d = std::hypot(double(v->pos.x - prev_cp.x), double(v->pos.z - prev_cp.z));
                if (d < 0.5) { if (++stop_run > max_stop) max_stop = stop_run; }
                else stop_run = 0;
            }
            prev_cp = v->pos; prev_cs = spd;
            const double co = std::cos(double(v->yaw_rad));
            const double si = std::sin(double(v->yaw_rad));
            for (size_t j = wids.size(); j-- > 0;) {
                const WorldActor* wa = p.find_actor(wids[j]);
                if (!wa) continue;
                const double dx = double(wa->pos.x - v->pos.x);
                const double dz = double(wa->pos.z - v->pos.z);
                if (std::fabs(dx * co - dz * si) < 410.0 && std::fabs(dx * si + dz * co) < 910.0) ++ped_hits;
                if (wa->pos.z >= 2048) {
                    p.unregister_actor(wids[j]);
                    wids.erase(wids.begin() + static_cast<ptrdiff_t>(j));
                    ++done;
                }
            }
        }
        const int want_done = (iv == 16) ? 2000 : 1000;
        std::printf("  R9-STREAM (interval=%d, 36000t): ped_hits=%d passed=%d done=%d max_stop=%ut max_drop=%.1f\n",
                    iv, ped_hits, passed, done, max_stop, max_drop);
        check(ped_hits == 0 && passed >= 40 && done >= want_done && max_stop <= 150u && max_drop <= 28.0,
              "R9-STREAM: continuous pedestrian stream gives car fair bounded turns with 0 overlaps & full walker flow");
    }

    // 3. Smooth forward hairpin turns (36,000t cross & merge - zero 164..180 deg single-tick snaps!):
    for (int mode = 0; mode < 2; ++mode) {
        std::unique_ptr<PopulationManager> p_up_61(new PopulationManager()); PopulationManager& p = *p_up_61;
        p.init({}, make_default_pool_manifest());
        if (mode == 0) {
            ActorRoute r0{}; r0.speed_u_per_tick = 128.0f; r0.waypoints = {{{-6144, 0, 0}}, {{6144, 0, 0}}};
            ActorRoute r1{}; r1.speed_u_per_tick = 128.0f; r1.waypoints = {{{0, 0, -6144}}, {{0, 0, 6144}}};
            ActorSpawnDesc a0{}; a0.entity_id = 1; a0.kind = ActorKind::Vehicle; a0.pool_kind = SlotPoolKind::Vehicle;
            a0.vehicle_role = VehicleRoleKind::Traffic; a0.half_x = 410; a0.half_z = 910; a0.object_id = 139;
            a0.route_id = p.add_route(r0); p.register_actor(a0);
            ActorSpawnDesc a1 = a0; a1.entity_id = 2; a1.route_id = p.add_route(r1); p.register_actor(a1);
        } else {
            for (int k = 0; k < 2; ++k) {
                const int64_t x0 = (k == 0) ? -4096 : 4096;
                ActorRoute r{}; r.speed_u_per_tick = 128.0f;
                r.waypoints = {{{x0, 0, -4096}}, {{0, 0, 0}}, {{0, 0, 10240}}};
                ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(k + 1);
                a.kind = ActorKind::Vehicle; a.pool_kind = SlotPoolKind::Vehicle;
                a.vehicle_role = VehicleRoleKind::Traffic; a.half_x = 410; a.half_z = 910; a.object_id = 139;
                a.route_id = p.add_route(r); p.register_actor(a);
            }
        }
        int hits = 0, mid = 0, flips = 0, fakes = 0;
        double max_turn = 0.0, max_drop = 0.0;
        WorldPos prev_p[2]{}; float prev_y[2]{}; double prev_s[2]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick({}, static_cast<uint64_t>(t));
            const WorldActor* a0 = p.find_actor(1);
            const WorldActor* a1 = p.find_actor(2);
            if (!a0 || !a1) break;
            if (probe_obb_hit_2d(a0->pos, a0->yaw_rad, 410.0, 910.0, a1->pos, a1->yaw_rad, 410.0, 910.0)) ++hits;
            if (t > 1 && swept_hit_2d(prev_p[0], prev_y[0], a0->pos, a0->yaw_rad,
                                      prev_p[1], prev_y[1], a1->pos, a1->yaw_rad)) ++mid;
            const WorldActor* arr[2] = {a0, a1};
            for (int k = 0; k < 2; ++k) {
                const double spd = std::hypot(double(arr[k]->vx), double(arr[k]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(arr[k]->pos.x - prev_p[k].x), double(arr[k]->pos.z - prev_p[k].z));
                    if (d < 0.5 && spd > 1.0) ++fakes;
                    if (prev_s[k] - spd > max_drop) max_drop = prev_s[k] - spd;
                    const double ang = std::fabs(std::remainder(double(arr[k]->yaw_rad) - double(prev_y[k]), 6.28318530718)) * 57.295779513;
                    if (ang > max_turn) max_turn = ang;
                    if (ang > 175.0) ++flips;
                }
                prev_p[k] = arr[k]->pos; prev_y[k] = arr[k]->yaw_rad; prev_s[k] = spd;
            }
        }
        std::printf("  R9-HAIRPIN (%s, 36000t): hits=%d mid=%d flips=%d fakes=%d max_turn=%.1f max_drop=%.1f\n",
                    mode == 0 ? "cross" : "merge", hits, mid, flips, fakes, max_turn, max_drop);
        check(hits == 0 && mid == 0 && flips == 0 && fakes == 0 && max_turn <= 30.0 && max_drop <= 28.0,
              "R9-HAIRPIN: 36,000t forward hairpin turns stay <=30 deg/tick with 0 flips, 0 overlaps & smooth drop");
    }

    // 4. Extreme same-microcell engaged density (closer.cpp: x=60 AND x=1, up to 20,000 engaged!):
    for (int sep : {60, 1}) {
        for (int n : {128, 2000, 20000}) {
            std::unique_ptr<PopulationManager> p_up_62(new PopulationManager()); PopulationManager& p = *p_up_62;
            p.init({}, make_default_pool_manifest());
            p.reserve_world(static_cast<size_t>(n) + 64u);
            for (int i = 1; i <= n; ++i) {
                ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(i);
                a.kind = ActorKind::HostileCreature; a.object_id = 10;
                a.pos.x = (i == n / 2) ? 0 : sep;
                a.pin_flags = PIN_HOSTILE_ENGAGED;
                p.register_actor(a);
            }
            const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
            int first_t0 = 0;
            for (int t = 1; t <= 10; ++t) {
                p.tick({}, static_cast<uint64_t>(t));
                if (!first_t0 && p.find_actor(static_cast<EntityId>(n / 2))->tier == SimTier::Tier0) first_t0 = t;
            }
            const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
            check(first_t0 == 1 && allocs == 0,
                  "R9-CLOSER: origin engaged threat wakes on tick 1 inside overcrowded 64u microcell (0 allocs)");
        }
    }

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
    // 5. Round 9 linked wiring regression suite (rollback.cpp bypass, guard.cpp, wire8.cpp, bay.cpp,
    //    PopulationVehicleCoordinator, persistent recovery & checked repair).
    {
        using namespace trmod::veh_rt;
        using Role = VehicleRoleKind;
        using Wire = ScopedVehicleRegistryBinding;
        using Coord = PopulationVehicleCoordinator;

        struct ScriptedBack : PopulationItemReservationBackend {
            VehicleHandle refuse_handle{};
            bool refuse_all = false;
            int refused = 0;
            bool reserve(VehicleHandle h, int i) override {
                if (refuse_all) return false;
                if (h == refuse_handle && !refused++) return false;
                return PopulationItemReservationBackend::reserve(h, i);
            }
        };

        auto make_bank = [](trmod::veh::DefBank& bank, bool oneoff) {
            bank.defs.clear();
            bank.defs.emplace_back();
            std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
            bank.defs.back().object_id = 119;
            bank.defs.back().rarity = oneoff ? trmod::veh::Rarity::OneOff : trmod::veh::Rarity::Common;
        };

        // 5a. Public register_bound_external_vehicle bypass (unmodified rollback.cpp:bypass())!
        {
            std::unique_ptr<PopulationManager> p_up_63(new PopulationManager()); PopulationManager& p = *p_up_63; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, false); r.set_def_bank(&bank);
            Wire w(p, b, r);
            auto h = r.register_fixed(239, "fixed", 139, 0, 0, 0, 0, 0);
            ActorSpawnDesc bad{}; bad.kind = ActorKind::Vehicle; bad.entity_id = external_vehicle_entity_id(h);
            bad.pool_kind = SlotPoolKind::Vehicle; bad.fixed_native = true; bad.fixed_item_index = 239;
            bad.external_id = h.id; bad.external_gen = h.gen; bad.object_id = 119;
            bad.vehicle_role = Role::FixedResident;
            const bool bad_ok = p.register_bound_external_vehicle(bad);
            ActorSpawnDesc rogue = bad; rogue.object_id = 139;
            const bool rogue_ok = p.register_bound_external_vehicle(rogue);
            p.tick({}, 1);
            check(!bad_ok && !rogue_ok && p.snapshot().native_items.empty() && w.verify_wired_invariants(),
                  "R9-WIRED: public register_bound_external_vehicle rejects mismatched and uncoordinated calls");
        }

        // 5b. guard.cpp:conflict(false/true) prospective EntityId preflight + guard.cpp:far() live distance!
        for (bool fault : {false, true}) {
            std::unique_ptr<PopulationManager> p_up_64(new PopulationManager()); PopulationManager& p = *p_up_64; p.init({}, make_default_pool_manifest());
            ScriptedBack b;
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, true); r.set_def_bank(&bank);
            Wire w(p, b, r);
            auto pat = r.register_traffic(84, "patrol", 139, -1, 0, 0, -100000, 0, 0);
            const EntityId pe = w.attach_from_registry(pat, Role::Traffic);
            std::unique_ptr<trmod::veh::GarageData> g_up_1(new trmod::veh::GarageData()); trmod::veh::GarageData& g = *g_up_1;
            std::unique_ptr<WiredRegistrySnapshot> snap(new WiredRegistrySnapshot());
            w.take_snapshot_coordinated(*snap);
            VehicleHandle next_h{snap->reg_snap.next_id, snap->reg_snap.next_gen};
            ActorSpawnDesc ped{}; ped.entity_id = external_vehicle_entity_id(next_h); ped.object_id = 1;
            check(p.register_actor(ped), "R9-WIRED: register prospective colliding ped");
            if (fault) b.refuse_handle = pat;
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(!h.valid() && w.last_op_status() == WiredOpStatus::PreFlightConflict &&
                  !w.needs_recovery() && b.owner_of(84) == pat && !trmod::veh::one_off_is_world_live(g, "testcar") &&
                  p.find_actor(pe) != nullptr && w.verify_wired_invariants(&g),
                  "R9-WIRED: prospective EntityId collision aborts before registry/garage mutation");
        }
        {
            std::unique_ptr<PopulationManager> p_up_65(new PopulationManager()); PopulationManager& p = *p_up_65; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, false); r.set_def_bank(&bank);
            Wire w(p, b, r);
            auto a = r.register_traffic(84, "patrol", 139, -1, 0, 0, -94000, 0, 0);
            auto b2 = r.register_traffic(85, "patrol", 139, -1, 0, 0, -110000, 0, 0);
            w.attach_from_registry(a, Role::Traffic);
            const EntityId eb = w.attach_from_registry(b2, Role::Traffic);
            p.set_actor_pose_checked(eb, b2.id, b2.gen, WorldPos{160000, 0, 10000}, 0, 0.0f);
            auto loan = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t", {}, 0, 0, Role::OwnedOrOneOff);
            check(loan.valid() && r.find(loan)->native_item == 85,
                  "R9-WIRED: live distance ranks farther lateral off-frustum carrier 85 (160k) over 84 (94k)");
        }

        // 5c. wire8.cpp:recover() (double fault blocks spare item 85) + Layer 2 compensation failure & checked repair!
        {
            std::unique_ptr<PopulationManager> p_up_66(new PopulationManager()); PopulationManager& p = *p_up_66; p.init({}, make_default_pool_manifest());
            ScriptedBack b;
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, true); r.set_def_bank(&bank);
            Wire w(p, b, r);
            w.attach_from_registry(r.register_traffic(84, "patrol", 139, -1, 0, 0, -150000, 0, 0), Role::Traffic);
            w.attach_from_registry(r.register_traffic(85, "patrol", 139, -1, 0, 0, -100000, 0, 0), Role::Traffic);
            std::unique_ptr<trmod::veh::GarageData> g_up_2(new trmod::veh::GarageData()); trmod::veh::GarageData& g = *g_up_2;
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            b.refuse_all = true;
            check(!w.release_carrier_coordinated(h, &g) &&
                  w.last_op_status() == WiredOpStatus::RollbackFailed && w.needs_recovery(),
                  "R9-WIRED: double-fault release enters persistent recovery");
            b.refuse_all = false;
            auto h2 = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(!h2.valid() && w.last_op_status() == WiredOpStatus::RecoveryBlocked &&
                  w.needs_recovery() && !w.verify_wired_invariants(&g),
                  "R9-WIRED: persistent recovery bars premature reissue on spare carrier 85");
        }
        {
            std::unique_ptr<PopulationManager> p_up_67(new PopulationManager()); PopulationManager& p = *p_up_67; p.init({}, make_default_pool_manifest());
            ScriptedBack b;
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, true); r.set_def_bank(&bank);
            Wire w(p, b, r);
            auto pat84 = r.register_traffic(84, "patrol", 139, -1, 0, 0, -150000, 0, 0);
            auto pat85 = r.register_traffic(85, "patrol", 139, -1, 0, 0, -100000, 0, 0);
            w.attach_from_registry(pat84, Role::Traffic);
            w.attach_from_registry(pat85, Role::Traffic);
            std::unique_ptr<trmod::veh::GarageData> g_up_3(new trmod::veh::GarageData()); trmod::veh::GarageData& g = *g_up_3;
            std::unique_ptr<WiredRegistrySnapshot> pre(new WiredRegistrySnapshot());
            w.take_snapshot_coordinated(*pre);
            VehicleHandle next_h{pre->reg_snap.next_id, pre->reg_snap.next_gen};
            struct InjectCtx { PopulationManager* p; EntityId eid; bool done; } ictx{&p, external_vehicle_entity_id(next_h), false};
            auto inject_fn = [](int, void* raw) -> bool {
                InjectCtx* c = static_cast<InjectCtx*>(raw);
                if (!c->done) {
                    c->done = true;
                    ActorSpawnDesc ped{}; ped.entity_id = c->eid; ped.object_id = 1;
                    (void)c->p->register_actor(ped);
                }
                return false;
            };
            b.refuse_handle = pat84;
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                                   Role::OwnedOrOneOff, &g, inject_fn, &ictx);
            check(!h.valid() && w.last_op_status() == WiredOpStatus::RollbackFailed &&
                  w.needs_recovery() && w.recovery_record_count() >= 1 &&
                  w.recovery_record(0)->loan_handle == next_h && !w.verify_wired_invariants(&g),
                  "R9-WIRED: post-acquire compensation failure records persistent recovery with orphaned loan");
            auto blocked = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(!blocked.valid() && w.last_op_status() == WiredOpStatus::RecoveryBlocked && w.needs_recovery(),
                  "R9-WIRED: failed compensation recovery persists across rejected acquire");
            p.unregister_actor(ictx.eid);
            check(w.try_repair_recovery(&g) && !w.needs_recovery() && w.verify_wired_invariants(&g) &&
                  p.find_entity_by_external_handle(next_h.id, next_h.gen) != INVALID_ID,
                  "R9-WIRED: checked try_repair_recovery reconciles orphaned loan and restores invariants");
        }

        // 5d. wire8.cpp:absent() & guard.cpp:amend() (exact attachment-set restore including saved absences!)
        for (int64_t zpos : {int64_t(0), int64_t(-100000)}) {
            std::unique_ptr<PopulationManager> p_up_68(new PopulationManager()); PopulationManager& p = *p_up_68; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            VehicleRegistry& r = *rp;
            trmod::veh::DefBank bank; make_bank(bank, false); r.set_def_bank(&bank);
            Wire w(p, b, r);
            auto pat = r.register_traffic(84, "patrol", 139, -1, 0, 0, static_cast<float>(zpos), 0, 0);
            std::unique_ptr<WiredRegistrySnapshot> s(new WiredRegistrySnapshot());
            w.take_snapshot_coordinated(*s);
            const EntityId e = w.attach_from_registry(pat, Role::Traffic);
            p.tick({}, 1);
            const bool ok = w.restore_snapshot_coordinated(*s);
            const size_t pub_now = p.snapshot().native_items.size();
            p.tick({}, 2);
            const size_t pub_next = p.snapshot().native_items.size();
            const EntityId re = w.attach_from_registry(pat, Role::Traffic);
            check(ok && pub_now == 0 && pub_next == 0 && re == e && w.verify_wired_invariants(),
                  "R9-WIRED: restore_snapshot_coordinated restores exact saved absence (near & distant) & permits reattach");
        }

        // 5e. wire8.cpp:order() (cleared publication on scope exit) & bay.cpp(false/true) + wire8.cpp:owner()
        //     via unified PopulationVehicleCoordinator!
        for (bool despawn : {false, true}) {
            std::unique_ptr<PopulationManager> p_up_69(new PopulationManager()); PopulationManager& p = *p_up_69; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            trmod::veh::DefBank bank; make_bank(bank, true);
            std::unique_ptr<trmod::veh::GarageData> g_up_4(new trmod::veh::GarageData()); trmod::veh::GarageData& g = *g_up_4;
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            VehicleRegistryOwner& o = *op;
            o.set_def_bank(&bank);
            {
                Coord c(p, b, o);
                check(c.register_traffic_coordinated(84, "traffic", 139, -1, {0, 0, -100000}, 0.0f, 0).valid(),
                      "R9-COORD: register patrol via coordinator");
                EntityId e = INVALID_ID;
                auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0.0f, 0,
                                                       Role::OwnedOrOneOff, &g, nullptr, nullptr, 0, &e);
                check(h.valid() && e != INVALID_ID && c.bind_to_bay_coordinated(h, 0, g),
                      "R9-COORD: acquire & bind bay 0 via coordinator");
                p.tick({}, 1);
                bool changed = false; TransferError err{};
                const bool ok = c.execute_garage_transaction_coordinated(
                    g, [&]() { return c.release_bay_binding_coordinated(0, g, despawn); },
                    [](auto&, auto&) { return false; }, &changed, &err);
                const size_t pub_now = p.snapshot().native_items.size();
                p.tick({}, 2);
                const size_t pub_next = p.snapshot().native_items.size();
                check(!ok && changed && err == TransferError::None &&
                      b.owner_of(84) == h && g.bays[0].occupied &&
                      p.find_actor(e) != nullptr && pub_now == 1 && pub_next == 1 &&
                      c.verify_wired_invariants(&g),
                      "R9-COORD: failed bay release commit restores garage, registry, actor & publication (both despawn modes)");
            }
            check(!o.has_external_backend() && !b.owner_of(84).valid() &&
                  p.snapshot().native_items.empty() && !p.is_external_vehicle_binding_locked(),
                  "R9-COORD: coordinator scope exit unbinds backend and clears snapshot immediately");
        }
        {
            std::unique_ptr<PopulationManager> p_up_70(new PopulationManager()); PopulationManager& p = *p_up_70; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            trmod::veh::DefBank bank; make_bank(bank, false);
            std::unique_ptr<trmod::veh::GarageData> g_up_5(new trmod::veh::GarageData()); trmod::veh::GarageData& g = *g_up_5;
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            VehicleRegistryOwner& o = *op;
            o.set_def_bank(&bank);
            Coord c(p, b, o);
            c.reload();
            EntityId pe = INVALID_ID;
            auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -2048}, 0.0f, 0,
                                                      0, 410, 380, 910, POP_INVALID_ROUTE, 0.0, &pe);
            p.tick({}, 1);
            check(!c.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t", {}, 0, 0,
                                                Role::OwnedOrOneOff, &g).valid(),
                  "R9-COORD: strict lending rejects hidden -2b patrol on runtime owner");
            p.set_actor_pose_checked(pe, pat.id, pat.gen, WorldPos{0, 0, -100000}, 0, 0.0f);
            bool changed = false; TransferError err{};
            const bool ok = c.execute_garage_transaction_coordinated(
                g, [&]() {
                    return c.acquire_carrier_coordinated({}, "testcar", CarrierRole::DataOnlyTest, -1, "t",
                                                         {}, 0, 0, Role::OwnedOrOneOff, &g).valid();
                }, [](auto&, auto&) { return false; }, &changed, &err);
            check(!ok && changed && err == TransferError::None && b.owner_of(84) == pat &&
                  p.find_actor(pe) != nullptr && c.verify_wired_invariants(&g),
                  "R9-COORD: failed acquire inside garage transaction restores patrol actor & invariants");
        }
    }
#endif
}

static bool swept_hit_2d_r10(WorldPos pa0, float ya0, WorldPos pa1, float ya1,
                             WorldPos pb0, float yb0, WorldPos pb1, float yb1) {
    const double dya = std::remainder(double(ya1) - double(ya0), 6.283185307179586);
    const double dyb = std::remainder(double(yb1) - double(yb0), 6.283185307179586);
    for (int s = 1; s <= 3; ++s) {
        const double f = 0.25 * s;
        const WorldPos pa{
            static_cast<int64_t>(std::llround(double(pa0.x) + double(pa1.x - pa0.x) * f)), 0,
            static_cast<int64_t>(std::llround(double(pa0.z) + double(pa1.z - pa0.z) * f))
        };
        const WorldPos pb{
            static_cast<int64_t>(std::llround(double(pb0.x) + double(pb1.x - pb0.x) * f)), 0,
            static_cast<int64_t>(std::llround(double(pb0.z) + double(pb1.z - pb0.z) * f))
        };
        if (probe_obb_hit_2d(pa, float(ya0 + dya * f), 410.0, 910.0,
                             pb, float(yb0 + dyb * f), 410.0, 910.0)) {
            return true;
        }
    }
    return false;
}

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
// Snapshot-capable VehicleRegistryOwner test adapter verifying automatic SFINAE exact-handle
// repair once VehicleRegistryOwner exposes take_snapshot / restore_snapshot.
struct R10SnapshotCapableOwner {
    trmod::veh_rt::VehicleRegistry reg{};
    trmod::veh_rt::IItemReservationBackend* bound_ext = nullptr;
    trmod::veh_rt::IPopulationTransactionHook* hook = nullptr;

    void bind_external_backend(trmod::veh_rt::IItemReservationBackend* b) {
        if (bound_ext || reg.has_external_backend()) {
            (void)reg.unbind_reservation_backend(bound_ext, true);
            bound_ext = nullptr;
        }
        if (b) { reg.set_reservation_backend(b); bound_ext = b; }
    }
    void set_population_transaction_hook(trmod::veh_rt::IPopulationTransactionHook* h) { hook = h; }
    const trmod::veh_rt::IPopulationTransactionHook* population_transaction_hook() const { return hook; }
    void reset_for_reload() { reg.reset(); }
    void shutdown_final() {
        hook = nullptr;
        if (bound_ext || reg.has_external_backend()) {
            (void)reg.unbind_reservation_backend(bound_ext, true);
            bound_ext = nullptr;
        }
        reg.reset(nullptr);
    }
    void set_def_bank(const trmod::veh::DefBank* b) { reg.set_def_bank(b); }
    const trmod::veh::DefBank* def_bank() const { return reg.def_bank(); }
    const trmod::veh_rt::IItemReservationBackend* reservation_backend() const { return reg.reservation_backend(); }
    bool has_external_backend() const { return reg.has_external_backend(); }
    bool has_recovery_needed() const { return reg.has_recovery_needed(); }
    trmod::veh_rt::TransferError last_transfer_error() const { return reg.last_transfer_error(); }
    void take_snapshot(trmod::veh_rt::RegistrySnapshot& out) const { reg.take_snapshot(out); }
    bool restore_snapshot(const trmod::veh_rt::RegistrySnapshot& s) { return reg.restore_snapshot(s); }
    trmod::veh_rt::VehicleHandle register_fixed(int i, const char* d, int o, float x, float y, float z, float yaw, int rm) {
        return reg.register_fixed(i, d, o, x, y, z, yaw, rm);
    }
    trmod::veh_rt::VehicleHandle register_traffic(int i, const char* d, int o, int q, float x, float y, float z, float yaw, int rm) {
        return reg.register_traffic(i, d, o, q, x, y, z, yaw, rm);
    }
    trmod::veh_rt::VehicleHandle acquire_carrier(
        const char* d, trmod::veh_rt::CarrierRole r, int b, const char* s,
        float lx, float lz, float fx, float fz,
        float sx, float sy, float sz, float syaw, int srm,
        trmod::veh::GarageData* g = nullptr,
        trmod::veh_rt::CarrierOccupiedFn fn = nullptr, void* ctx = nullptr) {
        return reg.acquire_carrier(d, r, b, s, lx, lz, fx, fz, sx, sy, sz, syaw, srm, g, fn, ctx);
    }
    bool release_carrier(trmod::veh_rt::VehicleHandle h, trmod::veh::GarageData* g = nullptr) { return reg.release_carrier(h, g); }
    bool bind_to_bay(trmod::veh_rt::VehicleHandle h, int b, trmod::veh::GarageData& g) { return reg.bind_to_bay(h, b, g); }
    bool release_bay_binding(int b, trmod::veh::GarageData& g, bool d = true) { return reg.release_bay_binding(b, g, d); }
    bool mark_instance_wrecked(trmod::veh_rt::VehicleHandle h, trmod::veh::GarageData* g, bool* p = nullptr) { return reg.mark_instance_wrecked(h, g, p); }
    bool recover_bay_instance(int b, trmod::veh::GarageData& g, float x, float y, float z, float yaw, int rm) {
        return reg.recover_bay_instance(b, g, x, y, z, yaw, rm);
    }
    template <class A, class C>
    bool execute_garage_transaction(trmod::veh::GarageData& garage, A&& action, C&& commit,
                                    bool* out_changed = nullptr, trmod::veh_rt::TransferError* out_rb = nullptr) {
        if (out_changed) *out_changed = false;
        if (out_rb) *out_rb = trmod::veh_rt::TransferError::None;
        uint64_t tok = 0u;
        const bool have_hook = (hook != nullptr);
        if (have_hook && !hook->begin_transaction(tok)) {
            if (out_rb) *out_rb = trmod::veh_rt::TransferError::RollbackFailed;
            return false;
        }
        std::unique_ptr<trmod::veh::GarageData> prior_p(new trmod::veh::GarageData(garage));
        const trmod::veh::GarageData& prior = *prior_p;
        std::unique_ptr<trmod::veh_rt::RegistrySnapshot> rprior(new trmod::veh_rt::RegistrySnapshot());
        reg.take_snapshot(*rprior);
        const bool ch = action();
        if (out_changed) *out_changed = ch;
        if (!ch) { if (have_hook) hook->commit_transaction(tok); return true; }
        if (commit(garage, prior)) { if (have_hook) hook->commit_transaction(tok); return true; }
        garage = prior;
        const bool rok = reg.restore_snapshot(*rprior);
        const bool pok = have_hook ? hook->rollback_transaction(tok) : true;
        if ((!rok || !pok) && out_rb) {
            *out_rb = !rok ? reg.last_transfer_error() : trmod::veh_rt::TransferError::RollbackFailed;
        }
        return false;
    }
    trmod::veh_rt::VehicleInstance* find(trmod::veh_rt::VehicleHandle h) { return reg.find(h); }
    const trmod::veh_rt::VehicleInstance* find(trmod::veh_rt::VehicleHandle h) const { return reg.find(h); }
    trmod::veh_rt::VehicleInstance* find_by_item(int i) { return reg.find_by_item(i); }
    const trmod::veh_rt::VehicleInstance* find_by_item(int i) const { return reg.find_by_item(i); }
    trmod::veh_rt::VehicleInstance* find_by_bay(int b) { return reg.find_by_bay(b); }
    const trmod::veh_rt::VehicleInstance* find_by_bay(int b) const { return reg.find_by_bay(b); }
    bool is_leased_carrier(int i) const { return reg.is_leased_carrier(i); }
    const trmod::veh_rt::CarrierBackup* backup_for_item(int i) const { return reg.backup_for_item(i); }
    int slot_count() const { return reg.slot_count(); }
    trmod::veh_rt::VehicleInstance* slot(int i) { return reg.slot(i); }
    const trmod::veh_rt::VehicleInstance* slot(int i) const { return reg.slot(i); }
    bool verify_invariants(const trmod::veh::GarageData* g = nullptr) const { return reg.verify_invariants(g); }
};
#endif

static void probe_round10_regressions() {
    std::printf("\n[Probe R10] Opposed-pairs traffic, 50k density, recovery/repair, tx hook & G fallback\n");

    // 1. Four-car opposed-pairs single-lane corridor (pairs9.cpp exact layout - 36,000t x gaps 32/64/96):
    for (int gap : {32, 64, 96}) {
        std::unique_ptr<PopulationManager> p_up_71(new PopulationManager()); PopulationManager& p = *p_up_71;
        p.init({}, make_default_pool_manifest());
        const EntityId ids[4] = {1, 2, 3, 4};
        for (int k = 0; k < 4; ++k) {
            const int s = (ids[k] <= 2) ? -1 : 1;
            ActorRoute r{};
            r.speed_u_per_tick = 96.0f;
            r.waypoints = {
                {{0, 0, -16384 * s}}, {{0, 0, 16384 * s}},
                {{6144 * s, 0, 16384 * s}}, {{6144 * s, 0, -16384 * s}}
            };
            ActorSpawnDesc a{};
            a.entity_id = ids[k]; a.ambient = true; a.object_id = 139;
            a.kind = ActorKind::Vehicle; a.pool_kind = SlotPoolKind::Vehicle;
            a.vehicle_role = VehicleRoleKind::Traffic; a.half_x = 410; a.half_z = 910;
            a.route_id = p.add_route(r);
            a.route_phase = (ids[k] % 2 == 0) ? static_cast<double>(128 - gap) : 128.0;
            check(p.register_actor(a), "R10-PAIRS: register opposed-pair car");
        }
        CameraView v{}; v.eye_pos.z = -40000;
        int exits[4]{}, last_abs_x[4]{};
        int hits = 0, mid = 0, rvturns = 0, flips = 0, fakes = 0;
        uint32_t stop_run[4]{}, max_stop = 0;
        double max_drop = 0.0;
        WorldPos prev_p[4]{}; float prev_y[4]{}; double prev_s[4]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick(v, static_cast<uint64_t>(t));
            const WorldActor* arr[4] = {p.find_actor(1), p.find_actor(2), p.find_actor(3), p.find_actor(4)};
            if (!arr[0] || !arr[1] || !arr[2] || !arr[3]) break;
            for (int i = 0; i < 4; ++i) {
                for (int j = i + 1; j < 4; ++j) {
                    if (probe_obb_hit_2d(arr[i]->pos, arr[i]->yaw_rad, 410.0, 910.0,
                                         arr[j]->pos, arr[j]->yaw_rad, 410.0, 910.0)) ++hits;
                    if (t > 1 && swept_hit_2d_r10(prev_p[i], prev_y[i], arr[i]->pos, arr[i]->yaw_rad,
                                                  prev_p[j], prev_y[j], arr[j]->pos, arr[j]->yaw_rad)) ++mid;
                }
            }
            for (int k = 0; k < 4; ++k) {
                const int s = (ids[k] <= 2) ? -1 : 1;
                const int ax = static_cast<int>(std::llabs(arr[k]->pos.x));
                if (t > 1 && last_abs_x[k] < 2048 && ax >= 2048 && s * arr[k]->pos.z > 15000) {
                    ++exits[k];
                }
                last_abs_x[k] = ax;
                const double spd = std::hypot(double(arr[k]->vx), double(arr[k]->vz));
                if (t > 1) {
                    const double d = std::hypot(double(arr[k]->pos.x - prev_p[k].x), double(arr[k]->pos.z - prev_p[k].z));
                    if (d < 0.5 && spd > 1.0) ++fakes;
                    if (d < 0.5) { if (++stop_run[k] > max_stop) max_stop = stop_run[k]; }
                    else stop_run[k] = 0;
                    if (prev_s[k] - spd > max_drop) max_drop = prev_s[k] - spd;
                    const double ang = std::fabs(std::remainder(double(arr[k]->yaw_rad) - double(prev_y[k]), 6.28318530718)) * 57.295779513;
                    const bool rev = (arr[k]->vx * std::sin(arr[k]->yaw_rad) + arr[k]->vz * std::cos(arr[k]->yaw_rad)) < -1.0f;
                    if (rev && ang > 30.0) ++rvturns;
                    if (ang > 175.0) ++flips;
                }
                prev_p[k] = arr[k]->pos; prev_y[k] = arr[k]->yaw_rad; prev_s[k] = spd;
            }
        }
        std::printf("  R10-PAIRS (gap=%d, 36000t): hits=%d mid=%d rvturns=%d flips=%d fakes=%d max_stop=%ut max_drop=%.1f exits=%d/%d/%d/%d\n",
                    gap, hits, mid, rvturns, flips, fakes, max_stop, max_drop, exits[0], exits[1], exits[2], exits[3]);
        check(hits == 0 && mid == 0 && rvturns == 0 && flips == 0 && fakes == 0 &&
              max_stop <= 240u && max_drop <= 28.0 &&
              exits[0] >= 25 && exits[1] >= 25 && exits[2] >= 25 && exits[3] >= 25,
              "R10-PAIRS: 4-car opposed pairs alternate cleanly for 36,000t with >=25 exits each & bounded stops");
    }

    // 2. High-density engaged microcell admission through 50,000 actors (density9.cpp exact):
    for (int n : {30000, 50000}) {
        const int target_k = (n == 30000) ? 3000 : (n / 2);
        for (int tx : {0, -1}) {
            std::unique_ptr<PopulationManager> p_up_72(new PopulationManager()); PopulationManager& p = *p_up_72;
            p.init({}, make_default_pool_manifest());
            p.reserve_world(static_cast<size_t>(n) + 64u);
            for (int i = 1; i <= n; ++i) {
                ActorSpawnDesc a{}; a.entity_id = static_cast<EntityId>(i);
                a.kind = ActorKind::HostileCreature; a.object_id = 10;
                a.pos.x = (i == target_k) ? tx : 60;
                a.pin_flags = PIN_HOSTILE_ENGAGED;
                p.register_actor(a);
            }
            const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
            int first_t0 = 0;
            for (int t = 1; t <= 10; ++t) {
                p.tick({}, static_cast<uint64_t>(t));
                if (!first_t0 && p.find_actor(static_cast<EntityId>(target_k))->tier == SimTier::Tier0) {
                    first_t0 = t;
                }
            }
            const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
            const int want_max = (tx == 0) ? 1 : 2;
            check(first_t0 > 0 && first_t0 <= want_max && allocs == 0,
                  "R10-DENSITY: closest engaged threat in 30k/50k crowd wakes by tick 1..2 with 0 allocs");
        }
    }

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
    // 3. Linked Round 10 wiring regressions (repair9, owner9, absence9, bay tx-hook, snapshot-capable owner):
    {
        using namespace trmod::veh_rt;
        using Role = VehicleRoleKind;
        using Wire = ScopedVehicleRegistryBinding;
        using Coord = PopulationVehicleCoordinator;
        using Garage = trmod::veh::GarageData;

        struct GateBack : PopulationItemReservationBackend {
            int reject = 0;
            bool reserve(VehicleHandle h, int i) override {
                if (reject > 0) { --reject; return false; }
                return PopulationItemReservationBackend::reserve(h, i);
            }
        };

        using SnapshotCapableOwner = R10SnapshotCapableOwner;

        auto make_oneoff_bank = [](trmod::veh::DefBank& bank) {
            bank.defs.clear();
            bank.defs.emplace_back();
            std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
            bank.defs.back().object_id = 119;
            bank.defs.back().rarity = trmod::veh::Rarity::OneOff;
        };

        // 3a. repair9.cpp:scoped() - recovery preserves exact loan handle/def, refuses null garage,
        //     repairs garage world-live + reservation + actor + publication, and is idempotent!
        {
            std::unique_ptr<PopulationManager> p_up_73(new PopulationManager()); PopulationManager& p = *p_up_73; p.init({}, make_default_pool_manifest());
            GateBack b;
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            trmod::veh::DefBank bank; make_oneoff_bank(bank); rp->set_def_bank(&bank);
            Wire w(p, b, *rp);
            auto p84 = rp->register_traffic(84, "patrol", 139, -1, 0, 0, -150000, 0, 0);
            auto p85 = rp->register_traffic(85, "patrol", 139, -1, 0, 0, -100000, 0, 0);
            w.attach_from_registry(p84, Role::Traffic);
            w.attach_from_registry(p85, Role::Traffic);
            std::unique_ptr<Garage> g_up_6(new Garage()); Garage& g = *g_up_6;
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            p.tick({}, 1);
            b.reject = 2;
            check(!w.release_carrier_coordinated(h, &g) && b.reject == 0,
                  "R10-REPAIR-SCOPED: double-fault release fails cleanly into recovery");
            const WiredRecoveryRecord* rec = w.recovery_record(0);
            check(rec != nullptr && rec->native_item == 84 && rec->loan_handle == h &&
                  rec->patrol_handle == p84 && std::strcmp(rec->def_id, "testcar") == 0 &&
                  rec->garage_dirty && rec->actor_missing && w.recovery_record_count() == 1,
                  "R10-REPAIR-SCOPED: recovery record preserves exact loan handle, patrol & def_id across backup merge");
            check(!w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g).valid() &&
                  w.last_op_status() == WiredOpStatus::RecoveryBlocked,
                  "R10-REPAIR-SCOPED: reissue remains blocked while recovery pending");
            check(!w.try_repair_recovery(nullptr) && w.needs_recovery(),
                  "R10-REPAIR-SCOPED: repair refuses null garage when garage state is dirty");
            for (int iter = 0; iter < 2; ++iter) {
                const bool ok = w.try_repair_recovery(&g);
                const size_t pub_now = p.snapshot().native_items.size();
                p.tick({}, static_cast<uint64_t>(2 + iter));
                const size_t pub_next = p.snapshot().native_items.size();
                check(ok && !w.needs_recovery() && w.recovery_record_count() == 0 &&
                      b.owner_of(84) == h && p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                      trmod::veh::one_off_is_world_live(g, "testcar") &&
                      w.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                      "R10-REPAIR-SCOPED: checked repair restores reservation, actor, world-live garage & publication idempotently");
            }
        }

        // 3b. repair9.cpp:coord() on raw VehicleRegistryOwner (honest identity-preserving recovery)
        //     AND on SnapshotCapableOwner (full SFINAE exact-handle restoration + idempotence)!
        {
            std::unique_ptr<PopulationManager> p_up_74(new PopulationManager()); PopulationManager& p = *p_up_74; p.init({}, make_default_pool_manifest());
            GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            auto p84 = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -150000}, 0, 0);
            auto p85 = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            std::unique_ptr<Garage> g_up_7(new Garage()); Garage& g = *g_up_7;
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            p.tick({}, 1);
            b.reject = 2;
            check(!c.release_carrier_coordinated(h, &g) && p84.valid() && p85.valid(),
                  "R10-REPAIR-OWNER: double-fault release on raw owner fails into recovery");
            const WiredRecoveryRecord* rec = c.recovery_record(0);
            const bool can_snap = trmod::scale::detail::has_owner_snapshot<VehicleRegistryOwner>::value;
            check(rec != nullptr && rec->native_item == 84 && rec->loan_handle == h &&
                  rec->patrol_handle == p84 && std::strcmp(rec->def_id, "testcar") == 0 &&
                  rec->garage_dirty && rec->actor_missing,
                  "R10-REPAIR-OWNER: owner preserves full recovery identity");
            if (can_snap) {
                for (int iter = 0; iter < 2; ++iter) {
                    const bool ok = c.try_repair_recovery(&g);
                    const size_t pub_now = p.snapshot().native_items.size();
                    p.tick({}, static_cast<uint64_t>(2 + iter));
                    const size_t pub_next = p.snapshot().native_items.size();
                    check(ok && !c.needs_recovery() && c.recovery_record_count() == 0 &&
                          b.owner_of(84) == h && p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                          trmod::veh::one_off_is_world_live(g, "testcar") &&
                          c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                          "R10-REPAIR-OWNER: snapshot-capable VehicleRegistryOwner repairs exact handle & publication idempotently");
                }
            } else {
                check(!c.try_repair_recovery(&g) && c.needs_recovery() && !c.verify_wired_invariants(&g),
                      "R10-REPAIR-OWNER: owner without snapshot support never lies on incomplete repair");
            }
        }
        {
            std::unique_ptr<PopulationManager> p_up_75(new PopulationManager()); PopulationManager& p = *p_up_75; p.init({}, make_default_pool_manifest());
            GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<SnapshotCapableOwner> op(new SnapshotCapableOwner());
            op->set_def_bank(&bank);
            PopulationVehicleCoordinatorT<SnapshotCapableOwner> c(p, b, *op);
            auto p84 = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -150000}, 0, 0);
            auto p85 = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            std::unique_ptr<Garage> g_up_8(new Garage()); Garage& g = *g_up_8;
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            p.tick({}, 1);
            b.reject = 2;
            check(!c.release_carrier_coordinated(h, &g) && p84.valid() && p85.valid(),
                  "R10-REPAIR-SNAPOWNER: double-fault release enters recovery");
            for (int iter = 0; iter < 2; ++iter) {
                const bool ok = c.try_repair_recovery(&g);
                const size_t pub_now = p.snapshot().native_items.size();
                p.tick({}, static_cast<uint64_t>(2 + iter));
                const size_t pub_next = p.snapshot().native_items.size();
                check(ok && !c.needs_recovery() && c.recovery_record_count() == 0 &&
                      b.owner_of(84) == h && p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                      trmod::veh::one_off_is_world_live(g, "testcar") &&
                      c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                      "R10-REPAIR-SNAPOWNER: SFINAE snapshot-capable owner repairs exact handle, world-live & publication idempotently");
            }
        }

        // 3c. repair9.cpp:55-73 - ALL 6 bay(refuses=0/1/2, commit=false/true) combinations!
        for (int refuses : {0, 1, 2}) {
            for (bool do_commit : {false, true}) {
                std::unique_ptr<PopulationManager> p_up_76(new PopulationManager()); PopulationManager& p = *p_up_76; p.init({}, make_default_pool_manifest());
                GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
                std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
                op->set_def_bank(&bank);
                Coord c(p, b, *op);
                std::unique_ptr<Garage> g_up_9(new Garage()); Garage& g = *g_up_9;
                auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -150000}, 0, 0);
                auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
                check(pat.valid() && h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R10-BAY: setup");
                p.tick({}, 1);
                bool changed = false; TransferError err{}; int calls = 0;
                b.reject = refuses;
                const bool ok = c.execute_garage_transaction_coordinated(
                    g, [&]() { return c.release_bay_binding_coordinated(0, g, true); },
                    [&](auto&, auto&) { ++calls; return do_commit; }, &changed, &err);
                const size_t pub_now = p.snapshot().native_items.size();
                p.tick({}, 2);
                const size_t pub_next = p.snapshot().native_items.size();
                const bool has_actor = (p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID);
                if (refuses == 0 && do_commit) {
                    check(ok && calls == 1 && !g.bays[0].occupied && b.owner_of(84) == pat &&
                          !has_actor && !trmod::veh::one_off_is_world_live(g, "testcar") &&
                          c.verify_wired_invariants(&g) && pub_now == 0 && pub_next == 0,
                          "R10-BAY(0,1): clean bay release despawns loan and resumes patrol");
                } else if (refuses == 1 && do_commit) {
                    check(ok && calls == 1 && !g.bays[0].occupied && b.owner_of(84) == h &&
                          op->find(h) != nullptr && trmod::veh::one_off_is_world_live(g, "testcar") &&
                          has_actor && c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                          "R10-BAY(1,1): fallback to live loan restores exact actor & publication before commit");
                } else {
                    const int want_calls = (refuses == 2) ? 0 : 1;
                    check(!ok && calls == want_calls && err == TransferError::None &&
                          !c.needs_recovery() && c.recovery_record_count() == 0 &&
                          g.bays[0].occupied && b.owner_of(84) == h && op->find(h) != nullptr &&
                          !trmod::veh::one_off_is_world_live(g, "testcar") &&
                          has_actor && c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                          "R10-BAY: rejected commit or double-fault action rolls back atomically with 0 leaked state");
                }
            }
        }

        // 3d. owner9.cpp:27-37 - registration ID collision preflight + retry exact handle (traffic & fixed)!
        for (bool is_fixed : {false, true}) {
            std::unique_ptr<PopulationManager> p_up_77(new PopulationManager()); PopulationManager& p = *p_up_77; p.init({}, make_default_pool_manifest());
            GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            auto a = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            VehicleHandle next{a.id + 1u, a.gen + 1u};
            ActorSpawnDesc ped{}; ped.entity_id = external_vehicle_entity_id(next); ped.object_id = 1;
            check(p.register_actor(ped), "R10-OWNER-COLLISION: plant colliding ped");
            const int item = is_fixed ? 239 : 85;
            auto add = [&]() {
                return is_fixed
                    ? c.register_fixed_coordinated(239, "resident", 139, {}, 0, 0)
                    : c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            };
            auto h = add();
            check(!h.valid() && c.last_op_status() == WiredOpStatus::PreFlightConflict &&
                  !b.owner_of(item).valid() && op->find(next) == nullptr &&
                  c.verify_wired_invariants() && !c.needs_recovery(),
                  "R10-OWNER-COLLISION: registration preflight leaves item unreserved and owner clean");
            check(p.unregister_actor(ped.entity_id), "R10-OWNER-COLLISION: clear ped");
            auto h2 = add();
            p.tick({}, 1);
            check(h2 == next && c.last_op_status() == WiredOpStatus::Ok &&
                  p.find_entity_by_external_handle(next.id, next.gen) != INVALID_ID &&
                  c.verify_wired_invariants(),
                  "R10-OWNER-COLLISION: retry after clearing ped succeeds with exact predicted handle");
        }

        // 3e. owner9.cpp:45-65 - patrol-blocked preflight, unchanged no-op distinction, and failed undo recovery!
        {
            std::unique_ptr<PopulationManager> p_up_78(new PopulationManager()); PopulationManager& p = *p_up_78; p.init({}, make_default_pool_manifest());
            GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            std::unique_ptr<Garage> g_up_10(new Garage()); Garage& g = *g_up_10;
            auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(c.bind_to_bay_coordinated(h, 0, g), "R10-OWNER-TXN: bind bay 0");
            p.tick({}, 1);
            // Genuine unchanged no-op -> returns true, changed=false, commits=0, status=Ok!
            bool changed = true; TransferError err{}; int commits = 0;
            const bool noop_ok = c.execute_garage_transaction_coordinated(
                g, [&]() { return false; }, [&](auto&, auto&) { ++commits; return true; }, &changed, &err);
            check(noop_ok && !changed && commits == 0 && c.last_op_status() == WiredOpStatus::Ok,
                  "R10-OWNER-TXN: genuine unchanged action returns true with changed=false");
            // Pedestrian blocks resumed patrol -> preflight returns false (NOT unchanged!), commits=0, bay & loan intact!
            ActorSpawnDesc ped{}; ped.object_id = 1; ped.entity_id = external_vehicle_entity_id(pat);
            check(p.register_actor(ped), "R10-OWNER-TXN: plant colliding patrol ped");
            const bool blk_ok = c.execute_garage_transaction_coordinated(
                g, [&]() { return c.release_bay_binding_coordinated(0, g, true); },
                [&](auto&, auto&) { ++commits; return false; }, &changed, &err);
            const size_t pub_now = p.snapshot().native_items.size();
            p.unregister_actor(ped.entity_id);
            p.tick({}, 2);
            const size_t pub_next = p.snapshot().native_items.size();
            check(!blk_ok && !changed && commits == 0 && c.last_op_status() == WiredOpStatus::PreFlightConflict &&
                  !c.needs_recovery() && g.bays[0].occupied && b.owner_of(84) == h &&
                  p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                  c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                  "R10-OWNER-TXN: patrol ID collision fails preflight cleanly without mutating bay or loan");
        }
        {
            // Snapshot-capable owner: failed undo reserve (owner9.cpp txn(true,true,false)) records full recovery
            // AND try_repair_recovery(&g) restores exact loan h, bay 0, actor & publication!
            std::unique_ptr<PopulationManager> p_up_79(new PopulationManager()); PopulationManager& p = *p_up_79; p.init({}, make_default_pool_manifest());
            GateBack b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<SnapshotCapableOwner> op(new SnapshotCapableOwner());
            op->set_def_bank(&bank);
            PopulationVehicleCoordinatorT<SnapshotCapableOwner> c(p, b, *op);
            std::unique_ptr<Garage> g_up_11(new Garage()); Garage& g = *g_up_11;
            auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            c.bind_to_bay_coordinated(h, 0, g);
            p.tick({}, 1);
            bool changed = false; TransferError err{};
            const bool ok = c.execute_garage_transaction_coordinated(
                g, [&]() { return c.release_bay_binding_coordinated(0, g, true); },
                [&](auto&, auto&) { b.reject = 1; return false; }, &changed, &err);
            check(!ok && changed && err == TransferError::ReserveRefused &&
                  c.needs_recovery() && c.recovery_record_count() == 1 &&
                  c.recovery_record(0)->loan_handle == h && !c.verify_wired_invariants(&g),
                  "R10-OWNER-TXN-UNDO: failed undo records full recovery identity and fails invariants");
            const bool rep = c.try_repair_recovery(&g);
            const size_t pub_now = p.snapshot().native_items.size();
            p.tick({}, 2);
            const size_t pub_next = p.snapshot().native_items.size();
            check(rep && !c.needs_recovery() && c.verify_wired_invariants(&g) &&
                  g.bays[0].occupied && op->find(h) != nullptr &&
                  p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                  p.find_entity_by_external_handle(pat.id, pat.gen) == INVALID_ID &&
                  pub_now == 1 && pub_next == 1,
                  "R10-OWNER-TXN-UNDO: snapshot-capable owner repairs failed undo back to exact prior loan & bay");
        }

        // 3f. Single transaction boundary: raw-owner execute_garage_transaction WITH
        //     PopulationVehicleCoordinator installed as IPopulationTransactionHook!
        for (bool despawn : {false, true}) {
            std::unique_ptr<PopulationManager> p_up_80(new PopulationManager()); PopulationManager& p = *p_up_80; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<Garage> g_up_12(new Garage()); Garage& g = *g_up_12;
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            VehicleRegistryOwner& o = *op;
            o.bind_external_backend(&b);
            o.set_def_bank(&bank);
            check(o.register_traffic(84, "traffic", 139, -1, 0, 0, -100000, 0, 0).valid(), "R10-TXHOOK: pat");
            auto h = o.acquire_carrier("testcar", CarrierRole::RareSpawn, -1, "test", 0, 0, 0, 1, 0, 0, 0, 0, 0, &g);
            check(h.valid() && o.bind_to_bay(h, 0, g), "R10-TXHOOK: bay");
            ExternalVehicleDesc d{}; d.handle = h; d.object_id = 119; d.reserved_native_item = 84;
            d.role = Role::OwnedOrOneOff;
            const EntityId e = register_external_vehicle(p, d);
            p.tick({}, 1);
            // Attach coordinator onto live owner (reset_on_bind=false): installs IPopulationTransactionHook!
            Coord c(p, b, o, true, false);
            check(c.transaction_hook_installed(), "R10-TXHOOK: IPopulationTransactionHook installed on VehicleRegistryOwner");
            bool changed = false; TransferError err{};
            const bool ok = o.execute_garage_transaction(
                g, [&]() { return o.release_bay_binding(0, g, despawn); },
                [](auto&, auto&) { return false; }, &changed, &err);
            const size_t pub_now = p.snapshot().native_items.size();
            p.tick({}, 2);
            const size_t pub_next = p.snapshot().native_items.size();
            check(!ok && changed && err == TransferError::None && b.owner_of(84) == h &&
                  g.bays[0].occupied && trmod::veh::one_off_state(g, "testcar") == 1u &&
                  p.find_actor(e) != nullptr && c.verify_wired_invariants(&g) &&
                  pub_now == 1 && pub_next == 1,
                  "R10-TXHOOK: raw owner execute_garage_transaction restores bay actor & publication via installed hook");
        }

        // 3g. Finding G fallback (absence9.cpp & owner9.cpp:38-44 - farther car owner_npc=1 or on fire falls back to 84!):
        for (int reason : {0, 1}) {
            std::unique_ptr<PopulationManager> p_up_81(new PopulationManager()); PopulationManager& p = *p_up_81; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
            trmod::veh::DefBank bank; make_oneoff_bank(bank); rp->set_def_bank(&bank);
            Wire w(p, b, *rp);
            auto a = rp->register_traffic(84, "patrol", 139, -1, 0, 0, -94000, 0, 0);
            auto b2 = rp->register_traffic(85, "patrol", 139, -1, 0, 0, -150000, 0, 0);
            w.attach_from_registry(a, Role::Traffic);
            w.attach_from_registry(b2, Role::Traffic);
            if (reason == 0) rp->find(b2)->owner_npc = 1;
            else rp->find(b2)->health.fire_stage = trmod::veh::FireStage::EngineFire;
            std::unique_ptr<Garage> g_up_13(new Garage()); Garage& g = *g_up_13;
            auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(h.valid() && rp->find(h)->native_item == 84 && w.verify_wired_invariants(&g),
                  "R10-G-FALLBACK: Scoped binding falls back from ineligible (npc/fire) 85 to 84");
        }
        {
            std::unique_ptr<PopulationManager> p_up_82(new PopulationManager()); PopulationManager& p = *p_up_82; p.init({}, make_default_pool_manifest());
            PopulationItemReservationBackend b(p);
            trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            auto a = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -94000}, 0, 0);
            auto b2 = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            p.set_actor_pose_checked(external_vehicle_entity_id(b2), b2.id, b2.gen, {160000, 0, 10000}, 0, 0.0f);
            op->find(b2)->owner_npc = 1;
            std::unique_ptr<Garage> g_up_14(new Garage()); Garage& g = *g_up_14;
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(a.valid() && h.valid() && op->find(h)->native_item == 84 && c.verify_wired_invariants(&g),
                  "R10-G-FALLBACK: Coordinator falls back from owner_npc=1 lateral 85 to 84");
        }
    }
#endif
}

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
// Control owner explicitly lacking take_snapshot/restore_snapshot so honest refusal stays tested
// even when VehicleRegistryOwner adds snapshot forwarding.
struct R11IncapableOwner {
    trmod::veh_rt::VehicleRegistryOwner inner{};
    void bind_external_backend(trmod::veh_rt::IItemReservationBackend* b) { inner.bind_external_backend(b); }
    void set_population_transaction_hook(trmod::veh_rt::IPopulationTransactionHook* h) { inner.set_population_transaction_hook(h); }
    const trmod::veh_rt::IPopulationTransactionHook* population_transaction_hook() const { return inner.population_transaction_hook(); }
    void reset_for_reload() { inner.reset_for_reload(); }
    void shutdown_final() { inner.shutdown_final(); }
    void set_def_bank(const trmod::veh::DefBank* b) { inner.set_def_bank(b); }
    const trmod::veh::DefBank* def_bank() const { return inner.def_bank(); }
    const trmod::veh_rt::IItemReservationBackend* reservation_backend() const { return inner.reservation_backend(); }
    bool has_external_backend() const { return inner.has_external_backend(); }
    bool has_recovery_needed() const { return inner.has_recovery_needed(); }
    trmod::veh_rt::TransferError last_transfer_error() const { return inner.last_transfer_error(); }
    trmod::veh_rt::VehicleHandle register_fixed(int i, const char* d, int o, float x, float y, float z, float yaw, int rm) {
        return inner.register_fixed(i, d, o, x, y, z, yaw, rm);
    }
    trmod::veh_rt::VehicleHandle register_traffic(int i, const char* d, int o, int q, float x, float y, float z, float yaw, int rm) {
        return inner.register_traffic(i, d, o, q, x, y, z, yaw, rm);
    }
    trmod::veh_rt::VehicleHandle acquire_carrier(
        const char* d, trmod::veh_rt::CarrierRole r, int b, const char* s,
        float lx, float lz, float fx, float fz,
        float sx, float sy, float sz, float syaw, int srm,
        trmod::veh::GarageData* g = nullptr,
        trmod::veh_rt::CarrierOccupiedFn fn = nullptr, void* ctx = nullptr) {
        return inner.acquire_carrier(d, r, b, s, lx, lz, fx, fz, sx, sy, sz, syaw, srm, g, fn, ctx);
    }
    bool release_carrier(trmod::veh_rt::VehicleHandle h, trmod::veh::GarageData* g = nullptr) { return inner.release_carrier(h, g); }
    bool bind_to_bay(trmod::veh_rt::VehicleHandle h, int b, trmod::veh::GarageData& g) { return inner.bind_to_bay(h, b, g); }
    bool release_bay_binding(int b, trmod::veh::GarageData& g, bool d = true) { return inner.release_bay_binding(b, g, d); }
    bool mark_instance_wrecked(trmod::veh_rt::VehicleHandle h, trmod::veh::GarageData* g, bool* p = nullptr) { return inner.mark_instance_wrecked(h, g, p); }
    bool recover_bay_instance(int b, trmod::veh::GarageData& g, float x, float y, float z, float yaw, int rm) {
        return inner.recover_bay_instance(b, g, x, y, z, yaw, rm);
    }
    template <class A, class C>
    bool execute_garage_transaction(trmod::veh::GarageData& garage, A&& action, C&& commit,
                                    bool* out_changed = nullptr, trmod::veh_rt::TransferError* out_rb = nullptr) {
        return inner.execute_garage_transaction(garage, std::forward<A>(action), std::forward<C>(commit), out_changed, out_rb);
    }
    trmod::veh_rt::VehicleInstance* find(trmod::veh_rt::VehicleHandle h) { return inner.find(h); }
    const trmod::veh_rt::VehicleInstance* find(trmod::veh_rt::VehicleHandle h) const { return inner.find(h); }
    trmod::veh_rt::VehicleInstance* find_by_item(int i) { return inner.find_by_item(i); }
    const trmod::veh_rt::VehicleInstance* find_by_item(int i) const { return inner.find_by_item(i); }
    trmod::veh_rt::VehicleInstance* find_by_bay(int b) { return inner.find_by_bay(b); }
    const trmod::veh_rt::VehicleInstance* find_by_bay(int b) const { return inner.find_by_bay(b); }
    bool is_leased_carrier(int i) const { return inner.is_leased_carrier(i); }
    const trmod::veh_rt::CarrierBackup* backup_for_item(int i) const { return inner.backup_for_item(i); }
    int slot_count() const { return inner.slot_count(); }
    trmod::veh_rt::VehicleInstance* slot(int i) { return inner.slot(i); }
    const trmod::veh_rt::VehicleInstance* slot(int i) const { return inner.slot(i); }
    bool verify_invariants(const trmod::veh::GarageData* g = nullptr) const { return inner.verify_invariants(g); }
};
#endif

static void probe_round11_regressions() {
    std::printf("\n[Probe R11] Multi-retry recovery, pending block, tx hook, bidirectional pose, focus lag & 6-car convoys\n");

    // 1. Small focus-movement and alternating focus admission across 2k/20k/50k engaged hostiles (focus10 exact):
    for (int n : {2000, 20000, 50000}) {
        struct Case { int x; bool alt; int want_first; int want_seen; };
        const Case cases[3] = {
            {15, false, 16, 225},
            {17, false, 16, 225},
            {32, true,  2,  120},
        };
        for (const auto& tc : cases) {
            std::unique_ptr<PopulationManager> p_up_83(new PopulationManager()); PopulationManager& p = *p_up_83;
            check(p.init({}, make_default_pool_manifest()), "R11-FOCUS: init");
            p.reserve_world(static_cast<size_t>(n) + 64u);
            bool all_reg = true;
            for (int i = 1; i <= n; ++i) {
                ActorSpawnDesc a{};
                a.entity_id = static_cast<EntityId>(i);
                a.object_id = 10;
                a.kind = ActorKind::HostileCreature;
                a.pin_flags = PIN_HOSTILE_ENGAGED;
                a.pos.x = (i == n / 2) ? tc.x : 0;
                if (!p.register_actor(a)) all_reg = false;
            }
            check(all_reg, "R11-FOCUS: reg all");
            CameraView v{};
            int first = 0, seen = 0;
            const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
            for (int t = 1; t <= 240; ++t) {
                v.focus_pos.x = (tc.alt ? (t % 2 == 0) : (t > 15)) ? tc.x : 0;
                p.tick(v, static_cast<uint64_t>(t));
                if (v.focus_pos.x == tc.x && p.find_actor(static_cast<EntityId>(n / 2))->tier == SimTier::Tier0) {
                    ++seen;
                    if (!first) first = t;
                }
            }
            const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
            check(first == tc.want_first && seen == tc.want_seen && allocs == 0,
                  "R11-FOCUS: small/alternating focus move admits closest threat on exact tick with 0 allocs");
        }
    }

    // 2. Six-car opposed-triples single-lane corridor (triples10 exact - 36,000t x gaps 32/48/64):
    for (int gap : {32, 48, 64}) {
        std::unique_ptr<PopulationManager> p_up_84(new PopulationManager()); PopulationManager& p = *p_up_84;
        p.init({}, make_default_pool_manifest());
        for (int id = 1; id <= 6; ++id) {
            const int s = (id <= 3) ? -1 : 1;
            ActorRoute r{};
            r.speed_u_per_tick = 96.0f;
            r.waypoints = {
                {{0, 0, -16384 * s}},
                {{0, 0,  16384 * s}},
                {{6144 * s, 0,  16384 * s}},
                {{6144 * s, 0, -16384 * s}},
            };
            ActorSpawnDesc a{};
            a.entity_id = static_cast<EntityId>(id);
            a.ambient = true;
            a.object_id = 139;
            a.kind = ActorKind::Vehicle;
            a.pool_kind = SlotPoolKind::Vehicle;
            a.vehicle_role = VehicleRoleKind::Traffic;
            a.half_x = 410;
            a.half_z = 910;
            a.route_id = p.add_route(r);
            a.route_phase = 128.0 - static_cast<double>((id - 1) % 3 * gap);
            check(p.register_actor(a), "R11-TRIPLES: reg car");
        }
        CameraView v{};
        v.eye_pos.z = -40000;
        int exits[6] = {};
        int last_x[6] = {};
        int hits = 0, mid = 0, rvturns = 0, flips = 0, fakes = 0;
        uint32_t stop_run[6]{}, max_stop = 0;
        double max_drop = 0.0;
        WorldPos prev_p[6]{};
        float prev_y[6]{};
        double prev_s[6]{};
        for (int t = 1; t <= 36000; ++t) {
            p.tick(v, static_cast<uint64_t>(t));
            const WorldActor* arr[6]{};
            for (int k = 0; k < 6; ++k) arr[k] = p.find_actor(static_cast<EntityId>(k + 1));
            for (int i = 0; i < 6; ++i) {
                for (int j = i + 1; j < 6; ++j) {
                    if (probe_obb_hit_2d(arr[i]->pos, arr[i]->yaw_rad, 410.0, 910.0,
                                         arr[j]->pos, arr[j]->yaw_rad, 410.0, 910.0)) ++hits;
                    if (t > 1 && swept_hit_2d_r10(prev_p[i], prev_y[i], arr[i]->pos, arr[i]->yaw_rad,
                                                  prev_p[j], prev_y[j], arr[j]->pos, arr[j]->yaw_rad)) ++mid;
                }
            }
            for (int k = 0; k < 6; ++k) {
                const int s = (k < 3) ? -1 : 1;
                const int ax = static_cast<int>(std::llabs(arr[k]->pos.x));
                if (t > 1 && last_x[k] < 2048 && ax >= 2048 && s * arr[k]->pos.z > 15000) ++exits[k];
                last_x[k] = ax;
                const double spd = std::hypot(double(arr[k]->vx), double(arr[k]->vz));
                if (t > 1) {
                    const double step_d = std::hypot(static_cast<double>(arr[k]->pos.x - prev_p[k].x),
                                                     static_cast<double>(arr[k]->pos.z - prev_p[k].z));
                    if (step_d < 0.5 && spd > 1.0) ++fakes;
                    if (step_d < 0.5) { if (++stop_run[k] > max_stop) max_stop = stop_run[k]; }
                    else stop_run[k] = 0;
                    const double drop = prev_s[k] - spd;
                    if (drop > max_drop) max_drop = drop;
                    const double ang = std::fabs(std::remainder(double(arr[k]->yaw_rad) - double(prev_y[k]), 6.28318530718)) * 57.295779513;
                    const bool rev = (arr[k]->vx * std::sin(arr[k]->yaw_rad) + arr[k]->vz * std::cos(arr[k]->yaw_rad)) < -1.0f;
                    if (rev && ang > 30.0) ++rvturns;
                    if (ang > 175.0) ++flips;
                }
                prev_p[k] = arr[k]->pos; prev_y[k] = arr[k]->yaw_rad; prev_s[k] = spd;
            }
        }
        std::printf("  R11-TRIPLES (gap=%d, 36000t): hits=%d mid=%d rvturns=%d flips=%d fakes=%d max_stop=%ut max_drop=%.1f exits=%d/%d/%d/%d/%d/%d\n",
                    gap, hits, mid, rvturns, flips, fakes, max_stop, max_drop,
                    exits[0], exits[1], exits[2], exits[3], exits[4], exits[5]);
        check(hits == 0 && mid == 0 && rvturns == 0 && flips == 0 && fakes == 0 &&
              max_stop <= 360u && max_drop <= 28.0 &&
              exits[0] >= 20 && exits[1] >= 20 && exits[2] >= 20 &&
              exits[3] >= 20 && exits[4] >= 20 && exits[5] >= 20,
              "R11-TRIPLES: 6-car opposed triples clear for 36,000t with >=20 exits each & zero overlaps");
    }

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
    // 3. Linked Round 11 wiring regressions (retry10, undo10, guide10 pose10/life10/pending10, hook10, incapable owner):
    {
        using namespace trmod::veh_rt;
        using Role = VehicleRoleKind;
        using Wire = ScopedVehicleRegistryBinding;
        using Coord = PopulationVehicleCoordinator;
        using Garage = trmod::veh::GarageData;

        struct GateBack11 : PopulationItemReservationBackend {
            int refuse = 0;
            bool reserve(VehicleHandle h, int i) override {
                if (refuse > 0) { --refuse; return false; }
                return PopulationItemReservationBackend::reserve(h, i);
            }
        };

        auto make_oneoff_bank = [](trmod::veh::DefBank& bank) {
            bank.defs.clear();
            bank.defs.emplace_back();
            std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
            bank.defs.back().object_id = 119;
            bank.defs.back().rarity = trmod::veh::Rarity::OneOff;
        };

        auto loan_shown = [](const PopulationManager& p, EntityId eid) {
            for (const auto& a : p.snapshot().native_items) {
                if (a.kind == ActorKind::Vehicle && a.entity_id == eid &&
                    a.native_item == 84 && a.object_id == 119) return true;
            }
            return false;
        };

        // 3a. retry10: interrupted 1st/2nd repair retries on ScopedVehicleRegistryBinding & SnapshotCapableOwner (+ undo10)!
        for (int blocked : {0, 1, 2}) {
            // ScopedVehicleRegistryBinding:
            {
                std::unique_ptr<PopulationManager> p_up_85(new PopulationManager()); PopulationManager& p = *p_up_85; p.init({}, make_default_pool_manifest());
                GateBack11 b;
                std::unique_ptr<VehicleRegistry> rp(new VehicleRegistry());
                trmod::veh::DefBank bank; make_oneoff_bank(bank); rp->set_def_bank(&bank);
                Wire w(p, b, *rp);
                std::unique_ptr<Garage> g_up_15(new Garage()); Garage& g = *g_up_15;
                auto pat = rp->register_traffic(84, "patrol", 139, -1, 0, 0, -100000, 0, 0);
                check(w.attach_from_registry(pat, Role::Traffic) != INVALID_ID, "R11-RETRY-SCOPED: pat");
                auto h = w.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
                check(h.valid(), "R11-RETRY-SCOPED: loan");
                p.tick({}, 1);
                b.refuse = 2;
                check(!w.release_carrier_coordinated(h, &g) && w.needs_recovery() &&
                      w.recovery_record(0) && w.recovery_record(0)->loan_handle == h,
                      "R11-RETRY-SCOPED: double-fault recovery");
                ActorSpawnDesc ped{}; ped.entity_id = external_vehicle_entity_id(h); ped.object_id = 1;
                if (blocked > 0) check(p.register_actor(ped), "R11-RETRY-SCOPED: block ped");
                for (int i = 1; i <= 3; ++i) {
                    if (blocked > 0 && i == blocked + 1) check(p.unregister_actor(ped.entity_id), "R11-RETRY-SCOPED: unblock");
                    const bool ok = w.try_repair_recovery(&g);
                    const bool pub_now = loan_shown(p, ped.entity_id);
                    p.tick({}, static_cast<uint64_t>(i + 1));
                    const bool pub_next = loan_shown(p, ped.entity_id);
                    if (i <= blocked) {
                        check(!ok && w.needs_recovery() && w.recovery_record_count() == 1 && !pub_now,
                              "R11-RETRY-SCOPED: blocked retry refuses cleanly without corrupting recovery target");
                    } else {
                        check(ok && !w.needs_recovery() && w.recovery_record_count() == 0 &&
                              b.owner_of(84) == h && p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                              trmod::veh::one_off_is_world_live(g, "testcar") &&
                              w.verify_wired_invariants(&g) && pub_now && pub_next,
                              "R11-RETRY-SCOPED: unblocked retry restores handle, world-live garage & publication");
                    }
                }
            }
            // SnapshotCapableOwner retry10 + undo10:
            {
                std::unique_ptr<PopulationManager> p_up_86(new PopulationManager()); PopulationManager& p = *p_up_86; p.init({}, make_default_pool_manifest());
                GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
                std::unique_ptr<R10SnapshotCapableOwner> op(new R10SnapshotCapableOwner());
                op->set_def_bank(&bank);
                PopulationVehicleCoordinatorT<R10SnapshotCapableOwner> c(p, b, *op);
                std::unique_ptr<Garage> g_up_16(new Garage()); Garage& g = *g_up_16;
                check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R11-UNDO: pat");
                auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
                check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R11-UNDO: bay0");
                p.tick({}, 1);
                check(!c.execute_garage_transaction_coordinated(
                          g, [&]() { return c.release_bay_binding_coordinated(0, g, true); },
                          [&](auto&, auto&) { b.refuse = 1; return false; }) && c.needs_recovery(),
                      "R11-UNDO: failed undo enters recovery");
                ActorSpawnDesc ped{}; ped.entity_id = external_vehicle_entity_id(h); ped.object_id = 1;
                if (blocked > 0) check(p.register_actor(ped), "R11-UNDO: block ped");
                for (int i = 1; i <= 3; ++i) {
                    if (blocked > 0 && i == blocked + 1) check(p.unregister_actor(ped.entity_id), "R11-UNDO: unblock");
                    const bool ok = c.try_repair_recovery(&g);
                    p.tick({}, static_cast<uint64_t>(i + 1));
                    if (i <= blocked) {
                        check(!ok && c.needs_recovery() && c.recovery_record_count() == 1 && g.bays[0].occupied,
                              "R11-UNDO: blocked retry preserves bay and never drops recovery");
                    } else {
                        check(ok && !c.needs_recovery() && c.recovery_record_count() == 0 &&
                              b.owner_of(84) == h && g.bays[0].occupied && op->find_by_bay(0) != nullptr &&
                              op->find(h) != nullptr && p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID &&
                              c.verify_wired_invariants(&g),
                              "R11-UNDO: unblocked retry restores bay 0 instance, loan handle & actor completely");
                    }
                }
            }
        }

        // 3b. R11-INCAPABLE-OWNER control: owner without take_snapshot/restore_snapshot never clears incomplete repair!
        {
            std::unique_ptr<PopulationManager> p_up_87(new PopulationManager()); PopulationManager& p = *p_up_87; p.init({}, make_default_pool_manifest());
            GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<R11IncapableOwner> op(new R11IncapableOwner());
            op->set_def_bank(&bank);
            PopulationVehicleCoordinatorT<R11IncapableOwner> c(p, b, *op);
            std::unique_ptr<Garage> g_up_17(new Garage()); Garage& g = *g_up_17;
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R11-INCAP: pat");
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            p.tick({}, 1);
            b.refuse = 2;
            check(!c.release_carrier_coordinated(h, &g) && c.needs_recovery() &&
                  !c.try_repair_recovery(&g) && c.needs_recovery() && !c.verify_wired_invariants(&g),
                  "R11-INCAPABLE-OWNER: owner lacking snapshot support honestly refuses repair and stays pending");
        }

        // 3c. guide10:pose10 (bidirectional pose sync) + pending10 (refuse second release while recovery pending) + life10!
        for (bool sync : {false, true}) {
            for (bool starts_far : {false, true}) {
                std::unique_ptr<PopulationManager> p_up_88(new PopulationManager()); PopulationManager& p = *p_up_88; p.init({}, make_default_pool_manifest());
                GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
                std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
                op->set_def_bank(&bank);
                Coord c(p, b, *op);
                std::unique_ptr<Garage> g_up_18(new Garage()); Garage& g = *g_up_18;
                const int64_t start = starts_far ? -150000 : 1024;
                const int64_t end   = starts_far ? -2048   : -150000;
                auto a = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, start}, 0, 0);
                auto b2 = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -94000}, 0, 0);
                check(a.valid() && b2.valid(), "R11-POSE: reg");
                op->find(a)->sim.z = static_cast<float>(end);
                if (sync) check(p.set_actor_pose_checked(external_vehicle_entity_id(a), a.id, a.gen, {0, 0, end}, 0, 0), "R11-POSE: sync");
                auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
                const int want_item = starts_far ? 85 : 84;
                check(h.valid() && op->find(h)->native_item == want_item &&
                      c.last_op_status() == WiredOpStatus::Ok && c.verify_wired_invariants(&g),
                      "R11-POSE: external sim motion and population lending agree bidirectionally");
            }
        }
        {
            std::unique_ptr<PopulationManager> p_up_89(new PopulationManager()); PopulationManager& p = *p_up_89; p.init({}, make_default_pool_manifest());
            GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            bank.defs.emplace_back();
            std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "car2");
            bank.defs.back().object_id = 119;
            std::unique_ptr<R10SnapshotCapableOwner> op(new R10SnapshotCapableOwner());
            op->set_def_bank(&bank);
            PopulationVehicleCoordinatorT<R10SnapshotCapableOwner> c(p, b, *op);
            std::unique_ptr<Garage> g_up_19(new Garage()); Garage& g = *g_up_19;
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid() &&
                  c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -94000}, 0, 0).valid(),
                  "R11-PENDING: reg");
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            auto k = c.acquire_carrier_coordinated({}, "car2", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(h.valid() && k.valid(), "R11-PENDING: two loans");
            b.refuse = 2;
            check(!c.release_carrier_coordinated(h, &g) && c.needs_recovery(), "R11-PENDING: first fault");
            const bool rel2 = c.release_carrier_coordinated(k, &g);
            check(!rel2 && op->find(k) != nullptr && c.last_op_status() == WiredOpStatus::RecoveryBlocked &&
                  c.needs_recovery(),
                  "R11-PENDING: second release refused with RecoveryBlocked while recovery pending");
            check(c.try_repair_recovery(&g) && op->find(h) != nullptr && op->find(k) != nullptr &&
                  c.verify_wired_invariants(&g),
                  "R11-PENDING: repair restores first loan without reversing second loan");
        }
        {
            std::unique_ptr<PopulationManager> p_up_90(new PopulationManager()); PopulationManager& p = *p_up_90; p.init({}, make_default_pool_manifest());
            GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            std::unique_ptr<Garage> g_up_20(new Garage()); Garage& g = *g_up_20;
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R11-LIFE: pat");
            check(c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g).valid(), "R11-LIFE: loan");
            ActorSpawnDesc ped{}; ped.entity_id = 100; ped.object_id = 1;
            check(p.register_actor(ped), "R11-LIFE: ped");
            p.tick({}, 1);
            check(p.alive_actor_count() == 2 && p.snapshot().native_items.size() == 2, "R11-LIFE: pre reload");
            c.reload();
            check(p.alive_actor_count() == 0 && p.snapshot().native_items.empty() &&
                  c.transaction_hook_installed() && p.is_external_vehicle_binding_locked(),
                  "R11-LIFE: reload clears whole manager and keeps hook + lock");
            g = Garage{};
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R11-LIFE: pat2");
            check(c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g).valid(), "R11-LIFE: loan2");
            check(p.register_actor(ped), "R11-LIFE: ped2");
            p.tick({}, 2);
            c.shutdown_final();
            check(p.alive_actor_count() == 1 && !c.transaction_hook_installed() &&
                  !p.is_external_vehicle_binding_locked() && !op->has_external_backend(),
                  "R11-LIFE: shutdown_final detaches vehicles and unbinds hook/lock/backend");
        }

        // 3d. hook10: ALL 11 cases (mode 0 raw execute_garage_transaction via hook, mode 1 coordinated, mode 2 compound)!
        auto run_hook11 = [&](int mode, int refuses, bool accept, bool despawn) {
            std::unique_ptr<PopulationManager> p_up_91(new PopulationManager()); PopulationManager& p = *p_up_91; p.init({}, make_default_pool_manifest());
            GateBack11 b; trmod::veh::DefBank bank; make_oneoff_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            Coord c(p, b, *op);
            std::unique_ptr<Garage> g_up_21(new Garage()); Garage& g = *g_up_21;
            check(c.transaction_hook_installed(), "R11-HOOK: hook installed");
            auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0, Role::OwnedOrOneOff, &g);
            check(pat.valid() && h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R11-HOOK: setup");
            p.tick({}, 1);
            int calls = 0; bool changed = false; TransferError err{};
            b.refuse = refuses;
            auto action = [&]() {
                if (mode == 0) return op->release_bay_binding(0, g, despawn);
                if (!c.release_bay_binding_coordinated(0, g, despawn)) return false;
                if (mode == 2) return c.release_bay_binding_coordinated(0, g, despawn);
                return true;
            };
            auto commit = [&](auto&, auto&) { ++calls; return accept; };
            const bool ok = (mode != 0)
                ? c.execute_garage_transaction_coordinated(g, action, commit, &changed, &err)
                : op->execute_garage_transaction(g, action, commit, &changed, &err);
            const size_t pub_now = p.snapshot().native_items.size();
            p.tick({}, 2);
            const size_t pub_next = p.snapshot().native_items.size();
            const bool loan_actor = (p.find_entity_by_external_handle(h.id, h.gen) != INVALID_ID);
            const bool pat_actor  = (p.find_entity_by_external_handle(pat.id, pat.gen) != INVALID_ID);

            if (mode == 2) {
                check(!ok && !changed && calls == 0 && err == TransferError::None &&
                      c.last_op_status() == WiredOpStatus::InvalidArgs && g.bays[0].occupied &&
                      b.owner_of(84) == h && op->find(h) != nullptr && loan_actor && !pat_actor &&
                      !c.needs_recovery() && c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                      "R11-HOOK(mode2): compound action failing after mutation rolls back without calling commit");
            } else if (!accept) {
                check(!ok && changed && calls == 1 && err == TransferError::None && g.bays[0].occupied &&
                      b.owner_of(84) == h && op->find(h) != nullptr && loan_actor && !pat_actor &&
                      !c.needs_recovery() && c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                      "R11-HOOK: rejected commit rolls back bay, loan & actor cleanly");
            } else if (refuses == 0) {
                check(ok && changed && calls == 1 && !g.bays[0].occupied && b.owner_of(84) == pat &&
                      op->find(h) == nullptr && !loan_actor && pat_actor &&
                      !c.needs_recovery() && c.verify_wired_invariants(&g),
                      "R11-HOOK(refuse0): committed bay despawn reconciles resumed patrol actor cleanly");
            } else if (refuses == 1) {
                check(ok && changed && calls == 1 && !g.bays[0].occupied && b.owner_of(84) == h &&
                      op->find(h) != nullptr && trmod::veh::one_off_is_world_live(g, "testcar") &&
                      loan_actor && !pat_actor && !c.needs_recovery() && c.verify_wired_invariants(&g) &&
                      pub_now == 1 && pub_next == 1,
                      "R11-HOOK(refuse1): live-loan fallback reconciles exact loan actor & publication before commit");
            } else {
                const bool has_pre = trmod::scale::detail::has_pre_commit_hook<IPopulationTransactionHook>::value;
                if (mode == 1 || has_pre) {
                    check(!ok && !changed && calls == 0 && err == TransferError::None && g.bays[0].occupied &&
                          b.owner_of(84) == h && op->find(h) != nullptr && loan_actor && !pat_actor &&
                          !c.needs_recovery() && c.verify_wired_invariants(&g) && pub_now == 1 && pub_next == 1,
                          "R11-HOOK(refuse2): double-fault vetoed before commit and rolled back cleanly");
                } else {
                    check(c.needs_recovery() && c.recovery_record_count() >= 1 && !c.verify_wired_invariants(&g),
                          "R11-HOOK(refuse2-legacy): raw hook without pre_commit records recovery instead of silent commit");
                }
            }
        };
        for (int mode : {0, 1}) {
            run_hook11(mode, 0, false, false);
            run_hook11(mode, 0, false, true);
            for (int n : {0, 1, 2}) run_hook11(mode, n, true, true);
        }
        run_hook11(2, 0, true, false);
    }
#endif
}

static void probe_round12_regressions() {
    std::printf("\n[Probe R12] 1-unit focus admission boundary, recovery freeze, compound rollback & sealed facade\n");

    // 1. 1-unit and 2-unit focus-movement exact admission across 2k/20k/50k engaged hostiles:
    for (int n : {2000, 20000, 50000}) {
        for (int shift_x : {1, 2}) {
            std::unique_ptr<PopulationManager> pp(new PopulationManager());
            PopulationManager& p = *pp;
            check(p.init({}, make_default_pool_manifest()), "R12-FOCUS1: init");
            p.reserve_world(static_cast<size_t>(n) + 64u);
            for (int i = 1; i <= n; ++i) {
                ActorSpawnDesc a{};
                a.entity_id = static_cast<EntityId>(i);
                a.kind = ActorKind::HostileCreature;
                a.pool_kind = SlotPoolKind::Pedestrian;
                a.object_id = 10;
                a.pin_flags = PIN_HOSTILE_ENGAGED;
                a.pos.x = (i == n / 2) ? shift_x : 0;
                p.register_actor(a);
            }
            const EntityId target = static_cast<EntityId>(n / 2);
            CameraView cv{};
            int first = 0;
            int seen = 0;
            const uint64_t a0 = g_alloc_calls.load(std::memory_order_relaxed);
            for (int t = 1; t <= 240; ++t) {
                cv.focus_pos.x = (t > 15) ? shift_x : 0;
                p.tick(cv, static_cast<uint64_t>(t));
                if (cv.focus_pos.x == shift_x && p.find_actor(target)->tier == SimTier::Tier0) {
                    ++seen;
                    if (!first) first = t;
                }
            }
            const uint64_t allocs = g_alloc_calls.load(std::memory_order_relaxed) - a0;
            check(first == 16 && seen == 225 && allocs == 0,
                  "R12-FOCUS1: 1-unit/2-unit focus shift admits uniquely nearest hostile on exact tick 16 (225/225, 0 allocs)");
        }
    }
}

#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
template <typename Owner>
static bool r12_call_raw_restore(Owner& o, const trmod::veh_rt::RegistrySnapshot& s, std::true_type) {
    return o.restore_snapshot(s);
}
template <typename Owner>
static bool r12_call_raw_restore(Owner&, const trmod::veh_rt::RegistrySnapshot&, std::false_type) {
    return false;
}
template <typename Owner>
static bool r12_call_hook_restore(Owner& o, uint64_t nonce,
                                  const trmod::veh_rt::RegistrySnapshot& s, std::true_type) {
    return o.restore_snapshot_from_hook(nonce, s);
}
template <typename Owner>
static bool r12_call_hook_restore(Owner&, uint64_t,
                                  const trmod::veh_rt::RegistrySnapshot&, std::false_type) {
    return false;
}

static void probe_round12_wired_cases() {
    using namespace trmod::veh_rt;
    using Role = VehicleRoleKind;
    using Coord = PopulationVehicleCoordinator;
    using Garage = trmod::veh::GarageData;

    struct GateBack12 : PopulationItemReservationBackend {
        int refuse = 0;
        bool reserve(VehicleHandle h, int i) override {
            if (refuse > 0) { --refuse; return false; }
            return PopulationItemReservationBackend::reserve(h, i);
        }
    };

    auto make_oneoff_bank = [](trmod::veh::DefBank& bank) {
        bank.defs.clear();
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
        bank.defs.back().object_id = 119;
        bank.defs.back().rarity = trmod::veh::Rarity::OneOff;
    };

    // 1. Recovery freeze on checked pose sync + normal velocity sync + repair restoration:
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        static_assert(std::is_const<std::remove_reference<decltype(c.owner())>::type>::value,
                      "PopulationVehicleCoordinator::owner() must remain const");
        auto p84 = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        auto k = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -94000}, 0, 0);
        check(p84.valid() && k.valid(), "R12-FREEZE-MOTION: reg patrols");
        // Verify non-recovery sync_pose_from_owner propagates velocity (vx, vy, vz)!
        op->find(k)->sim.z = -94010.0f;
        op->find(k)->sim.vz = -10.0f;
        check(c.sync_pose_from_owner(k, 0) &&
              p.find_actor(external_vehicle_entity_id(k))->pos.z == -94010 &&
              p.find_actor(external_vehicle_entity_id(k))->vz == -10.0f,
              "R12-FREEZE-MOTION: normal sync_pose_from_owner propagates position and velocity");
        op->find(k)->sim.z = -94000.0f;
        op->find(k)->sim.vz = 0.0f;
        check(c.sync_pose_from_owner(k, 0), "R12-FREEZE-MOTION: reset patrol 85 pose");

        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && op->find(h)->native_item == 84, "R12-FREEZE-MOTION: loan on 84");
        b.refuse = 2;
        check(!c.release_carrier_coordinated(h, &g) && c.needs_recovery(), "R12-FREEZE-MOTION: enter recovery");
        const bool role_ok = c.set_vehicle_role_coordinated(k, Role::ParkedCommon);
        op->find(k)->sim.z = -2048.0f;
        op->find(k)->sim.vz = 31.0f;
        const bool wrote = c.sync_pose_from_owner(k, 0);
        const WorldActor* ak = p.find_actor(external_vehicle_entity_id(k));
        check(!role_ok && !wrote && ak && ak->pos.z == -94000 && ak->vz == 0.0f &&
              c.last_op_status() == WiredOpStatus::RecoveryBlocked,
              "R12-FREEZE-MOTION: pending recovery refuses role change and sync_pose_from_owner");
        if (trmod::scale::detail::has_owner_snapshot<VehicleRegistryOwner>::value) {
            const bool rep = c.try_repair_recovery(&g);
            ak = p.find_actor(external_vehicle_entity_id(k));
            check(rep && !c.needs_recovery() && op->find(k)->sim.z == -94000.0f &&
                  ak && ak->pos.z == -94000 && c.verify_wired_invariants(&g),
                  "R12-FREEZE-MOTION: repair restores exact pre-fault registry & actor pose");
        }
    }

    // 2. Failed compound actions (modes 0..3) roll back GarageData, VehicleRegistry, and PopulationManager:
    for (int mode = 0; mode < 4; ++mode) {
        if (mode == 0 && !trmod::scale::detail::has_garage_pre_commit_hook<IPopulationTransactionHook>::value) {
            continue;
        }
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R12-COMPOUND: pat");
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R12-COMPOUND: bay0");
        bool changed = false;
        int calls = 0;
        const int prior_pence = g.pence;
        auto action = [&]() -> bool {
            if (mode == 0) {
                check(op->release_bay_binding(0, g, false), "R12-COMPOUND(0): first raw release");
                return op->release_bay_binding(0, g, false);
            }
            if (mode == 1) {
                check(c.set_vehicle_role_coordinated(h, Role::PlayerDriven), "R12-COMPOUND(1): role change");
                return false;
            }
            if (mode == 2) {
                g.pence += 1;
                return false;
            }
            check(c.release_bay_binding_coordinated(0, g, false), "R12-COMPOUND(3): bay release");
            return false;
        };
        auto commit = [&](auto&, auto&) { ++calls; return true; };
        const bool ok = (mode != 0)
            ? c.execute_garage_transaction_coordinated(g, action, commit, &changed)
            : op->execute_garage_transaction(g, action, commit, &changed);
        const WorldActor* ah = p.find_actor(external_vehicle_entity_id(h));
        check(!ok && !changed && calls == 0 && g.bays[0].occupied &&
              ah && ah->vehicle_role != Role::PlayerDriven &&
              g.pence == prior_pence && !c.needs_recovery() && c.verify_wired_invariants(&g),
              "R12-COMPOUND: failing action after partial garage/registry/population mutation rolls back all layers");
    }

    // 3. Unified eye + focus frustum carrier selection (with/without item 84):
    for (bool with84 : {true, false}) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        CameraView v{};
        v.eye_pos.x = -3000;
        v.cos_half_fov = 0.5736f;
        const WorldPos pos{90000, 0, 64000};
        if (with84) {
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, pos, 0, 0).valid(), "R12-CHOICE: reg 84");
        }
        check(c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -94000}, 0, 0).valid(), "R12-CHOICE: reg 85");
        auto h = c.acquire_carrier_coordinated(v, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(!v.in_frustum(pos, 512.0f) && h.valid() && op->find(h)->native_item == 85 &&
              c.last_op_status() == WiredOpStatus::Ok && c.verify_wired_invariants(&g),
              "R12-CHOICE: carrier selector skips focus-cone item 84 and selects eligible item 85");
    }

    // 4. Sealed raw restore_snapshot & unforgeable hook-authorized restore:
    if (trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        std::unique_ptr<RegistrySnapshot> old(new RegistrySnapshot());
        check(trmod::scale::detail::owner_take_snapshot(*op, *old), "R12-SEALED: take snapshot");
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && c.transaction_hook_installed(), "R12-SEALED: loan");
        const bool raw_ok = r12_call_raw_restore(
            *op, *old, trmod::scale::detail::has_owner_plain_snapshot<VehicleRegistryOwner>{});
        const bool forged_ok = r12_call_hook_restore(
            *op, 0x12345678ull, *old, trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>{});
        check(!raw_ok && !forged_ok && op->find(h) != nullptr &&
              p.find_entity_by_external_handle(pat.id, pat.gen) == INVALID_ID &&
              c.verify_wired_invariants(&g) && !c.needs_recovery(),
              "R12-SEALED: direct restore_snapshot and forged hook restore are both refused cleanly");
    }

    // 5. Uninsured & insured owned OneOff wreck + subsequent garage transaction:
    for (bool insured : {false, true}) {
        if (!insured && !trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value) {
            continue;
        }
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R12-WRECK: pat");
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R12-WRECK: bay0");
        g.bays[0].insured = insured;
        bool perm = false;
        const bool wok = c.mark_instance_wrecked_coordinated(h, &g, &perm);
        bool changed = false;
        int calls = 0;
        const bool next_ok = c.execute_garage_transaction_coordinated(
            g, [&]() { ++g.pence; return true; }, [&](auto&, auto&) { ++calls; return true; }, &changed);
        const VehicleInstance* inst = op->find(h);
        check(wok && perm == !insured &&
              trmod::veh::one_off_state(g, "testcar") == (insured ? 1u : 2u) &&
              inst && inst->bay_index == (insured ? 0 : -1) &&
              (inst->role == CarrierRole::OwnedBay) == insured &&
              op->verify_invariants(&g) && c.verify_wired_invariants(&g) && !c.needs_recovery() &&
              next_ok && changed && calls == 1,
              "R12-WRECK: insured & uninsured OneOff bay wreck keep valid invariants and allow subsequent transactions");
    }

    // 6. Active controller lending exclusion (modes 0..4):
    for (int mode = 0; mode < 5; ++mode) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        auto h = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        VehicleInstance* inst = op->find(h);
        if (mode == 1) { inst->route_active = true; inst->route_count = 1; }
        if (mode == 2) { inst->script_active = true; inst->script_count = 1; }
        if (mode == 3) inst->sim.coasting_empty = true;
        if (mode == 4) inst->occupied_by_player = true;
        const bool controlled = op->is_runtime_controlled(84);
        auto loan = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                                  Role::OwnedOrOneOff, &g);
        const bool ctrl_expected = (mode != 0);
        const bool ctrl_ok = (mode == 1 && !trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value)
                           ? true : (controlled == ctrl_expected);
        check(ctrl_ok && loan.valid() == (mode == 0) && c.verify_wired_invariants(&g),
              "R12-ACTIVE: route/script/coasting/player-controlled patrols are never lent");
    }

    // 7. Repeated backend-refusal repair retries:
    if (trmod::scale::detail::has_owner_snapshot<VehicleRegistryOwner>::value) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R12-RETRY: pat");
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R12-RETRY: bay0");
        p.tick({}, 1);
        check(!c.execute_garage_transaction_coordinated(
                  g, [&]() { return c.release_bay_binding_coordinated(0, g, true); },
                  [&](auto&, auto&) { b.refuse = 1; return false; }) && c.needs_recovery(),
              "R12-RETRY: trigger recovery");
        const int seq[4] = {2, 1, 0, 0};
        for (int idx = 0; idx < 4; ++idx) {
            b.refuse = seq[idx];
            const bool ok = c.try_repair_recovery(&g);
            const VehicleInstance* by = op->find_by_bay(0);
            if (idx < 2) {
                check(!ok && c.needs_recovery() && g.bays[0].occupied,
                      "R12-RETRY: failed backend retry keeps recovery pending without losing target");
            } else {
                check(ok && !c.needs_recovery() && b.owner_of(84) == h && g.bays[0].occupied &&
                      by && by->handle == h && p.find_actor(external_vehicle_entity_id(h)) != nullptr &&
                      c.verify_wired_invariants(&g),
                      "R12-RETRY: cleared retry restores exact bay loan, actor & invariants idempotently");
            }
        }
    }

    // 8. Single-shot shutdown_final() idempotence (explicit shutdown + destructor):
    {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack12 b;
        trmod::veh::DefBank bank; make_oneoff_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        {
            Coord c(p, b, *op);
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R12-SHUT: pat");
            c.shutdown_final();
            ActorSpawnDesc ped{}; ped.entity_id = 555; ped.object_id = 1;
            check(p.register_actor(ped), "R12-SHUT: ped after shutdown");
            p.tick({}, 1);
            const size_t pub_before_second = p.snapshot().native_items.size();
            p.unregister_actor(555);
            c.shutdown_final();
            check(pub_before_second == 1 && p.snapshot().native_items.size() == 1 &&
                  !c.transaction_hook_installed() && !op->has_external_backend(),
                  "R12-SHUT: explicit shutdown_final is single-shot and does not republish on second call");
        }
    }
}

static void probe_round13_wired_cases() {
    using namespace trmod::veh_rt;
    using Role = VehicleRoleKind;
    using Coord = PopulationVehicleCoordinator;
    using Garage = trmod::veh::GarageData;

    struct GateBack13 : PopulationItemReservationBackend {
        int refuse = 0;
        bool reserve(VehicleHandle h, int item) override {
            if (refuse > 0) { --refuse; return false; }
            return PopulationItemReservationBackend::reserve(h, item);
        }
    };

    auto make_bank = [](trmod::veh::DefBank& bank) {
        bank.defs.clear();
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
        bank.defs.back().object_id = 119;
        bank.defs.back().rarity = trmod::veh::Rarity::OneOff;
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "patrol");
        bank.defs.back().object_id = 139;
        bank.defs.back().rarity = trmod::veh::Rarity::Common;
    };

    // 1. Generic full snapshot/restore on every failed action (sim.vz, health.mesh_bits, synced pose,
    //    synced pose+role) vs genuine unchanged no-op (mode 4), across both raw hooked and coordinated APIs:
    const bool has_generic_eq = trmod::scale::detail::has_owner_equals_snapshot<VehicleRegistryOwner>::value;
    for (int mode = 0; mode <= 4; ++mode) {
        for (bool raw : {false, true}) {
            if ((mode == 0 || mode == 1) && !has_generic_eq) continue;
            if (raw && mode <= 3 && !trmod::scale::detail::has_garage_pre_commit_hook<IPopulationTransactionHook>::value) {
                continue;
            }
            std::unique_ptr<PopulationManager> pp(new PopulationManager());
            PopulationManager& p = *pp;
            p.init({}, make_default_pool_manifest());
            GateBack13 b;
            trmod::veh::DefBank bank; make_bank(bank);
            std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
            op->set_def_bank(&bank);
            std::unique_ptr<Garage> gp(new Garage());
            Garage& g = *gp;
            Coord c(p, b, *op);
            check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(),
                  "R13-FAIL: reg patrol");
            auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                                   Role::OwnedOrOneOff, &g);
            check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R13-FAIL: loan + bay0");
            p.tick({}, 1);

            const uint32_t orig_mesh = op->find(h)->health.mesh_bits;
            bool changed = false;
            int calls = 0;
            WiredTxOutcome outcome = WiredTxOutcome::Committed;
            auto action = [&]() -> bool {
                VehicleInstance* i = op->find(h);
                if (mode == 0) i->sim.vz = 73.0f;
                if (mode == 1) i->health.mesh_bits = 3u;
                if (mode == 2) {
                    i->sim.vz = 73.0f;
                    check(c.sync_pose_from_owner(h), "R13-FAIL(2): sync");
                }
                if (mode == 3) {
                    i->sim.z = 901.0f;
                    check(c.sync_pose_from_owner(h), "R13-FAIL(3): sync");
                    check(c.set_vehicle_role_coordinated(h, Role::PlayerDriven), "R13-FAIL(3): role");
                }
                return false;
            };
            auto commit = [&](auto&, auto&) -> bool { ++calls; return true; };
            const bool ok = raw
                ? op->execute_garage_transaction(g, action, commit, &changed)
                : c.execute_garage_transaction_coordinated(g, action, commit, &changed, nullptr, &outcome);
            const VehicleInstance* i = op->find(h);
            const WorldActor* a = p.find_actor(external_vehicle_entity_id(h));
            const bool want_ok = (mode == 4);
            const bool outcome_ok = raw ||
                (outcome == (want_ok ? WiredTxOutcome::UnchangedNoOp : WiredTxOutcome::ActionFailed));
            check(ok == want_ok && !changed && calls == 0 && outcome_ok &&
                  i && a &&
                  i->health.mesh_bits == orig_mesh &&
                  i->sim.vz == 0.0f && a->vz == 0.0f &&
                  i->sim.z == 0.0f && a->pos.z == 0 &&
                  a->vehicle_role != Role::PlayerDriven &&
                  c.verify_wired_invariants(&g),
                  "R13-FAIL: failed action restores full generic snapshot while empty no-op succeeds unchanged");
        }
    }

    // 2. Refused carrier acquisition never overwrites a runtime-controlled patrol's velocity:
    for (bool explicit_sync : {false, true}) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack13 b;
        trmod::veh::DefBank bank; make_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        VehicleInstance* pi = op->find(pat);
        pi->route_active = true;
        pi->route_count = 1;
        pi->sim.vz = 41.0f;
        pi->sim.vy = -9.0f;
        if (explicit_sync) check(c.sync_pose_from_owner(pat), "R13-VEL: explicit sync");
        auto denied = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                                    Role::OwnedOrOneOff, &g);
        const WorldActor* a = p.find_actor(external_vehicle_entity_id(pat));
        check(!denied.valid() && a &&
              pi->sim.vz == 41.0f && pi->sim.vy == -9.0f &&
              a->vz == (explicit_sync ? 41.0f : 0.0f) &&
              a->vy == (explicit_sync ? -9.0f : 0.0f) &&
              c.verify_wired_invariants(&g),
              "R13-VEL: refused acquisition preserves controlled patrol velocity with or without explicit sync");
    }

    // 3. Sealed hook restore during transaction, during pending recovery, and after repair + stale-gen shell wreck:
    if (trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack13 b;
        trmod::veh::DefBank bank; make_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(), "R13-SEAL: pat");
        std::unique_ptr<RegistrySnapshot> old(new RegistrySnapshot());
        check(trmod::scale::detail::owner_take_snapshot(*op, *old), "R13-SEAL: snap");
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid(), "R13-SEAL: loan");
        bool during = true;
        const bool committed = c.execute_garage_transaction_coordinated(
            g,
            [&]() {
                during = r12_call_hook_restore(
                    *op, 1ull, *old, trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>{});
                return c.bind_to_bay_coordinated(h, 0, g);
            },
            [](auto&, auto&) { return false; });
        b.refuse = 2;
        check(!c.release_carrier_coordinated(h, &g) && c.needs_recovery(), "R13-SEAL: enter recovery");
        int calls = 0;
        bool changed = false;
        const bool pending_txn = op->execute_garage_transaction(
            g, [&]() { ++calls; return true; }, [](auto&, auto&) { return true; }, &changed);
        const bool pending_restore = r12_call_hook_restore(
            *op, 1ull, *old, trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>{});
        const bool repaired = c.try_repair_recovery(&g);
        const bool after_restore = r12_call_hook_restore(
            *op, 1ull, *old, trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>{});
        check(!during && !committed && !g.bays[0].occupied &&
              !pending_txn && calls == 0 && !pending_restore &&
              repaired && !after_restore && op->find(h) != nullptr && c.verify_wired_invariants(&g),
              "R13-SEAL: hook restore stays sealed across active tx, pending recovery, and post-repair");

        // Native repair pending hold blocks direct coordinator repair, transactions, and mutations until cleared:
        c.set_native_repair_pending(true);
        check(c.needs_recovery() && c.native_repair_pending() && !c.logical_recovery_pending() &&
              !c.try_repair_recovery(&g) &&
              !c.sync_pose_from_owner(h) &&
              !c.verify_wired_invariants(&g),
              "R13-NATIVE-HOLD: coordinator native repair hold blocks direct logical repair, sync & verification");
        c.set_native_repair_pending(false);
        check(!c.needs_recovery() && c.verify_wired_invariants(&g),
              "R13-NATIVE-HOLD: clearing native repair hold restores normal verified state");
    }

    // 4. Stale bay generation refuses uninsured OneOff wreck; matching generation wrecks & releases cleanly:
    if (trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack13 b;
        trmod::veh::DefBank bank; make_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                               Role::OwnedOrOneOff, &g);
        check(h.valid() && c.bind_to_bay_coordinated(h, 0, g), "R13-SHELL: bay0");
        g.bays[0].insured = false;
        ++g.bay_generation[0];
        bool perm = false;
        const bool stale = c.mark_instance_wrecked_coordinated(h, &g, &perm);
        check(!stale && !perm && !op->find(h)->wrecked_shell && g.bays[0].occupied,
              "R13-SHELL: stale bay generation refuses wreck cleanly");
        --g.bay_generation[0];
        check(c.mark_instance_wrecked_coordinated(h, &g, &perm) && perm, "R13-SHELL: matching gen wrecks");
        const bool rel = c.release_carrier_coordinated(h, &g);
        auto again = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t", {}, 0, 0,
                                                   Role::OwnedOrOneOff, &g);
        check(rel && trmod::veh::one_off_state(g, "testcar") == 2u &&
              op->find(pat) != nullptr && !again.valid() && c.verify_wired_invariants(&g),
              "R13-SHELL: released destroyed OneOff shell restores patrol and prevents reacquisition");
    }
}

template <class Owner, class ActionFn, class CommitFn>
static bool r14_call_raw_tx_outcome(Owner& o, trmod::veh::GarageData& g,
                                    ActionFn&& action, CommitFn&& commit,
                                    bool* out_changed,
                                    trmod::veh_rt::TransferError* out_err,
                                    int* out_outcome,
                                    std::true_type) {
    trmod::veh_rt::TransactionOutcome oc = trmod::veh_rt::TransactionOutcome::ActionFailed;
    const bool ok = o.execute_garage_transaction(g, action, commit, out_changed, out_err, &oc);
    if (out_outcome) *out_outcome = static_cast<int>(oc);
    return ok;
}

template <class Owner, class ActionFn, class CommitFn>
static bool r14_call_raw_tx_outcome(Owner& o, trmod::veh::GarageData& g,
                                    ActionFn&& action, CommitFn&& commit,
                                    bool* out_changed,
                                    trmod::veh_rt::TransferError* out_err,
                                    int* out_outcome,
                                    std::false_type) {
    if (out_outcome) *out_outcome = 0;
    return o.execute_garage_transaction(g, action, commit, out_changed, out_err);
}

static void probe_round14_wired_cases() {
    using namespace trmod::veh_rt;
    using Role = VehicleRoleKind;
    using Coord = PopulationVehicleCoordinator;
    using Garage = trmod::veh::GarageData;

    struct GateBack14 : PopulationItemReservationBackend {
        int refuse = 0;
        bool reserve(VehicleHandle h, int item) override {
            if (refuse > 0) { --refuse; return false; }
            return PopulationItemReservationBackend::reserve(h, item);
        }
    };

    auto make_bank = [](trmod::veh::DefBank& bank) {
        bank.defs.clear();
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "testcar");
        bank.defs.back().object_id = 119;
        bank.defs.back().rarity = trmod::veh::Rarity::OneOff;
        bank.defs.emplace_back();
        std::snprintf(bank.defs.back().id, sizeof(bank.defs.back().id), "%s", "patrol");
        bank.defs.back().object_id = 139;
        bank.defs.back().rarity = trmod::veh::Rarity::Common;
    };

    const bool has_hook_restore =
        trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>::value;

    // 1. Compound failed transaction under 2/3/4 refusals + garage file round-trip:
    //    repair target MUST remain the immutable transaction-entry state, never an intermediate
    //    snapshot staged before an inner bay release.
    if (has_hook_restore) {
        int file_seq = 0;
        for (bool raw : {false, true}) {
            for (bool bind_in_tx : {false, true}) {
                for (int refuse_n : {2, 3, 4}) {
                    wchar_t rel_name[64]{};
                    wchar_t tmp_path[512]{};
                    std::swprintf(rel_name, 64, L"_probe_r14_g%d.bin", ++file_seq);
                    const bool got_path = (::_wfullpath(tmp_path, rel_name, 512) != nullptr);
                    check(got_path, "R14-COMPOUND: resolve full temp garage path");
                    ::_wremove(tmp_path);
                    std::unique_ptr<PopulationManager> pp(new PopulationManager());
                    PopulationManager& p = *pp;
                    p.init({}, make_default_pool_manifest());
                    GateBack14 b;
                    trmod::veh::DefBank bank; make_bank(bank);
                    std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
                    op->set_def_bank(&bank);
                    std::unique_ptr<Garage> gp(new Garage());
                    Garage& g = *gp;
                    Coord c(p, b, *op);
                    check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(),
                          "R14-COMPOUND: reg patrol");
                    auto h = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t",
                                                           {}, 0, 0, Role::OwnedOrOneOff, &g);
                    check(h.valid(), "R14-COMPOUND: loan");
                    if (!bind_in_tx) {
                        check(c.bind_to_bay_coordinated(h, 0, g), "R14-COMPOUND: initial bind");
                    }
                    p.tick({}, 1);
                    const int start_pence = g.pence;
                    const bool orig_bay = !bind_in_tx;
                    const uint8_t orig_one_off = trmod::veh::one_off_state(g, "testcar");
                    check(trmod::veh::garage_save_file(tmp_path, g, false), "R14-COMPOUND: save baseline");

                    b.refuse = refuse_n;
                    int commits = 0;
                    bool changed = false;
                    TransferError err = TransferError::None;
                    auto action = [&]() -> bool {
                        if (bind_in_tx && !c.bind_to_bay_coordinated(h, 0, g)) return false;
                        g.pence += 17;
                        VehicleInstance* inst = op->find(h);
                        if (!inst) return false;
                        inst->script_tick = 17;
                        inst->sim.vz = 73.0f;
                        if (!c.sync_pose_from_owner(h)) return false;
                        return c.release_bay_binding_coordinated(0, g, true);
                    };
                    auto commit = [&](Garage&, const Garage&) -> bool { ++commits; return false; };
                    const bool ok = raw
                        ? op->execute_garage_transaction(g, action, commit, &changed, &err)
                        : c.execute_garage_transaction_coordinated(g, action, commit, &changed, &err);
                    const bool expect_pending = (refuse_n >= 3);
                    check(!ok && !changed && commits == 0 &&
                          c.needs_recovery() == expect_pending &&
                          g.bays[0].occupied == orig_bay &&
                          g.pence == start_pence,
                          "R14-COMPOUND: failed compound tx leaves zero commits and pre-tx bay/pence");

                    for (int attempt = 0; attempt < 2; ++attempt) {
                        const bool repaired = c.try_repair_recovery(&g);
                        const bool expect_repaired = (refuse_n < 4 || attempt >= 1);
                        const VehicleInstance* inst = op->find(h);
                        const WorldActor* act = p.find_actor(external_vehicle_entity_id(h));
                        if (expect_repaired) {
                            check(repaired && !c.needs_recovery() &&
                                  g.bays[0].occupied == orig_bay &&
                                  trmod::veh::one_off_is_world_live(g, "testcar") == !orig_bay &&
                                  g.pence == start_pence &&
                                  inst != nullptr && inst->script_tick == 0 &&
                                  std::fabs(inst->sim.vz) < 1e-4f &&
                                  act != nullptr && std::fabs(act->vz) < 1e-4f &&
                                  c.verify_wired_invariants(&g),
                                  "R14-COMPOUND: repair restores immutable tx-entry state across retries");
                            check(trmod::veh::garage_save_file(tmp_path, g, false), "R14-COMPOUND: save post-repair");
                        } else {
                            check(!repaired && c.needs_recovery() &&
                                  g.bays[0].occupied == orig_bay && g.pence == start_pence,
                                  "R14-COMPOUND: 4th refusal keeps recovery pending without applying intermediate edits");
                        }
                        std::unique_ptr<Garage> diskp(new Garage());
                        check(trmod::veh::garage_load_file(tmp_path, *diskp, false) &&
                              diskp->bays[0].occupied == orig_bay &&
                              trmod::veh::one_off_state(*diskp, "testcar") == orig_one_off &&
                              diskp->pence == start_pence,
                              "R14-COMPOUND: garage file on disk matches starting state");
                    }
                    ::_wremove(tmp_path);
                }
            }
        }
    }

    // 2. Whole-object rollback with nested transaction refusal, distinct outcomes, unrelated patrol
    //    byte-equality, and monotonic handle issuance:
    if (has_hook_restore) {
        for (bool raw : {false, true}) {
            for (bool reject_commit : {false, true}) {
                std::unique_ptr<PopulationManager> pp(new PopulationManager());
                PopulationManager& p = *pp;
                p.init({}, make_default_pool_manifest());
                GateBack14 b;
                trmod::veh::DefBank bank; make_bank(bank);
                std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
                op->set_def_bank(&bank);
                std::unique_ptr<Garage> gp(new Garage());
                Garage& g = *gp;
                Coord c(p, b, *op);
                check(c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0).valid(),
                      "R14-MORE: reg 84");
                auto other = c.register_traffic_coordinated(85, "patrol", 139, -1, {0, 0, -400}, 0, 0);
                check(other.valid(), "R14-MORE: reg 85");
                VehicleInstance* othercar = op->find(other);
                othercar->alarm_ticks = 42;
                othercar->route_ticks = 47;
                othercar->script_tick = 8;
                othercar->sim.vz = 13.0f;
                check(c.sync_pose_from_owner(other), "R14-MORE: sync other");
                p.tick({}, 17);
                const VehicleInstance prior_other = *othercar;

                VehicleHandle issued{};
                int commits = 0;
                int nested_runs = 0;
                auto action = [&]() -> bool {
                    issued = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t",
                                                           {}, 0, 0, Role::OwnedOrOneOff, &g);
                    if (!issued.valid()) return false;
                    VehicleInstance* car = op->find(issued);
                    car->script_tick = 91;
                    car->health.burn_timer = 2.25f;
                    ++g.best_trial_ticks[0];
                    const bool nested_ok = op->execute_garage_transaction(
                        g, [&]() { ++nested_runs; return true; },
                        [](Garage&, const Garage&) { return true; });
                    if (nested_ok) return false;
                    return reject_commit;
                };
                auto commit = [&](Garage&, const Garage&) -> bool { ++commits; return false; };
                bool changed = false;
                int outcome_i = -1;
                WiredTxOutcome woc = WiredTxOutcome::ActionFailed;
                const bool ok = raw
                    ? r14_call_raw_tx_outcome(*op, g, action, commit, &changed, nullptr, &outcome_i,
                                              trmod::scale::detail::has_owner_hook_restore<VehicleRegistryOwner>{})
                    : c.execute_garage_transaction_coordinated(g, action, commit, &changed, nullptr, &woc);
                if (!raw) outcome_i = static_cast<int>(woc);
                const VehicleInstance* stale = op->find(issued);
                auto next = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t",
                                                          {}, 0, 0, Role::OwnedOrOneOff, &g);
                check(!ok && changed == reject_commit &&
                      outcome_i == (reject_commit ? 3 : 2) &&
                      commits == (reject_commit ? 1 : 0) &&
                      nested_runs == 0 && g.best_trial_ticks[0] == 0 &&
                      std::memcmp(&prior_other, othercar, sizeof(prior_other)) == 0 &&
                      stale == nullptr && next.valid() &&
                      next.id > issued.id && next.gen > issued.gen &&
                      c.verify_wired_invariants(&g),
                      "R14-MORE: nested tx refused, distinct outcome, full patrol equality & monotonic next handle");
            }
        }
    }

    // 3. Unsynced idle patrol velocity survives unrelated empty/failed transactions & denied lending,
    //    and scripted/coasting/player-controlled patrols retain velocity cleanly:
    for (int mode = 0; mode < 6; ++mode) {
        std::unique_ptr<PopulationManager> pp(new PopulationManager());
        PopulationManager& p = *pp;
        p.init({}, make_default_pool_manifest());
        GateBack14 b;
        trmod::veh::DefBank bank; make_bank(bank);
        std::unique_ptr<VehicleRegistryOwner> op(new VehicleRegistryOwner());
        op->set_def_bank(&bank);
        std::unique_ptr<Garage> gp(new Garage());
        Garage& g = *gp;
        Coord c(p, b, *op);
        auto pat = c.register_traffic_coordinated(84, "patrol", 139, -1, {0, 0, -100000}, 0, 0);
        check(pat.valid(), "R14-MOTION: reg pat");
        VehicleInstance* inst = op->find(pat);
        inst->sim.z = -1500.0f;
        check(c.sync_pose_from_owner(pat), "R14-MOTION: sync near");
        inst->sim.vy = -11.0f;
        inst->sim.vz = 49.0f;
        if (mode == 3) { inst->script_active = true; inst->script_count = 1; }
        if (mode == 4) inst->sim.coasting_empty = true;
        if (mode == 5) inst->occupied_by_player = true;
        if (mode != 0) {
            (void)c.execute_garage_transaction_coordinated(
                g, [&]() { if (mode != 1) ++g.pence; return false; },
                [](Garage&, const Garage&) { return false; });
        }
        auto loan = c.acquire_carrier_coordinated({}, "testcar", CarrierRole::RareSpawn, -1, "t",
                                                  {}, 0, 0, Role::OwnedOrOneOff, &g);
        const WorldActor* act = p.find_actor(external_vehicle_entity_id(pat));
        const bool idle_expect_actor = (mode <= 2);
        check(!loan.valid() &&
              std::fabs(inst->sim.vz - 49.0f) < 1e-4f &&
              std::fabs(inst->sim.vy + 11.0f) < 1e-4f &&
              act != nullptr &&
              (!idle_expect_actor || (std::fabs(act->vz - 49.0f) < 1e-4f &&
                                      std::fabs(act->vy + 11.0f) < 1e-4f)) &&
              c.verify_wired_invariants(&g),
              "R14-MOTION: idle & controlled patrol velocities preserved across unrelated transactions");
    }
}
#endif

}  // namespace

int main() {
    probe_item_reservation_backend();
    probe_blocker5_rebase_hostile_gate();
    probe_blocker6_synchronous_quiesce();
    probe_blocker7_role_validation();
    probe_finding8_hostile_starvation();
    probe_finding9_atomic_role_pose_and_eviction();
    probe_finding10_clearance_and_classic();
    probe_retirement_and_rebase();
    probe_scale_routes_due_and_grid();
    probe_round5_wiring_and_edges();
    probe_round6_traffic_and_blockers();
    probe_round7_long_traffic_and_blockers();
    probe_round8_traffic_density_and_wiring();
#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
    probe_round8_wired_cases();
#endif
    probe_round9_regressions();
    probe_round10_regressions();
    probe_round11_regressions();
    probe_round12_regressions();
#if defined(TRMOD_POP_HAS_VEHICLE_POOL_H)
    probe_round12_wired_cases();
    probe_round13_wired_cases();
    probe_round14_wired_cases();
#endif
    std::printf("\nPROBE RESULT: %s (%d failed)\n", g_fail == 0 ? "ALL PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}
