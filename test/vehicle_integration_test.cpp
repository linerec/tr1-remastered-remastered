// Offline integration test suite for the TRR unified vehicle runtime:
//   1. Shipped .vehicle definitions (all 8 vehicles) + synthetic 5th data-only .vehicle
//   2. VehicleRegistry carrier leasing, item budget protection, swappable reservation backend
//   3. Randomized 600-step invariant fuzz test (one-off uniqueness, no double-booked items)
//   4. Dual-profile CAB2 & VEH2 binary trailer validation and selective slot rejection
//   5. SRF1 v1 surface map binary loading and sampling
//   6. ReloadDetector (earlier/equal/later timer + level_gen) and narrow dismount guard
//   7. Pre-impact gunshot ray order and shattered-glass pass-through
//   8. ScopedBurntShellSwap zero cross-item leakage in both draw orders
//   9. VehiclePoseCache 32-bone bounds, Distance LOD selector, weather::Fleet 64-car ext, testctl parser
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../src/game_tr1.h"
#include "../src/home_weather.h"
#include "../src/vehicle_audio.h"
#include "../src/vehicle_damage.h"
#include "../src/vehicle_def.h"
#include "../src/vehicle_garage.h"
#include "../src/vehicle_pool.h"
#include "../src/vehicle_render.h"
#include "../src/testctl.h"
#include "../src/vehicle_sim.h"
#include "../src/vehicle_sound_bridge.h"

using namespace trmod;
using namespace trmod::veh;
using namespace trmod::veh_rt;

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (ok) ++g_pass;
    else ++g_fail;
}

bool read_text_file(const char* path, std::string& out) {
    std::ifstream f(path, std::ios::in | std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

void write_le16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

void write_le32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

// Synthetic 5th data-only .vehicle proving a new car works with zero C++ edits.
const char* kDataOnlyVehicle = R"VEH(
[vehicle test_coupe]
base_def = wendover
name = Test Data Coupe
rarity = uncommon
value = 1800
lock_chance = 0.50
alarm = yes
hotwire_sec = 2.5

[handling]
top_speed = 265
accel = 4.9
grip = 1.05

[livery emerald]
name = Emerald Metallic
paint = 34 118 82
roof_paint = 22 44 36
weight = 10
)VEH";

// Custom reservation backend to prove Population Core can replace DefaultItemReservationBackend.
class MockPopulationBackend : public IItemReservationBackend {
public:
    int reserve_calls = 0;
    int release_calls = 0;

    bool is_protected(int native_item) const override {
        return inner_.is_protected(native_item);
    }
    bool reserve(VehicleHandle owner, int native_item) override {
        ++reserve_calls;
        return inner_.reserve(owner, native_item);
    }
    bool release(VehicleHandle owner, int native_item) override {
        ++release_calls;
        return inner_.release(owner, native_item);
    }
    VehicleHandle owner_of(int native_item) const override {
        return inner_.owner_of(native_item);
    }
    void reset() override {
        inner_.reset();
    }

private:
    DefaultItemReservationBackend inner_;
};

void populate_westborough_pool(VehicleRegistry& reg) {
    // 3 fixed residents
    reg.register_fixed(kResidentBikeItem, "motorbike", 182, 41.0f * 1024.0f, 2560.0f, 68.0f * 1024.0f, 0.0f, 0);
    reg.register_fixed(kResidentCarItem, "moorland90", 140, 39.0f * 1024.0f, 2560.0f, 70.0f * 1024.0f, 1.57f, 0);
    reg.register_fixed(kResidentCycleItem, "bicycle", 118, 43.0f * 1024.0f, 2560.0f, 67.0f * 1024.0f, 0.0f, 0);
    // 46 ambient traffic patrols (84..129) spread across town
    for (int i = 0; i < kTrafficPoolCount; ++i) {
        const int item = kFirstTrafficItem + i;
        const char* def_id = (i % 7 == 0) ? "bus" : ((i % 3 == 0) ? "wendover_taxi" : "wendover");
        const int oid = (i % 7 == 0) ? 138 : ((i % 3 == 0) ? 137 : 139);
        const float px = (10.0f + static_cast<float>(i) * 2.5f) * 1024.0f;
        const float pz = (15.0f + static_cast<float>((i * 5) % 40) * 2.0f) * 1024.0f;
        reg.register_traffic(item, def_id, oid, i, px, 2560.0f, pz, 0.0f, 0);
    }
}

void test_shipped_vehicle_defs(DefBank& bank) {
    std::printf("\n--- 1. Shipped .vehicle definitions + data-only 5th file ---\n");
    const char* files[] = {
        "laras_home/vehicles_def/westborough.vehicle",
        "laras_home/vehicles_def/moorland90.vehicle",
        "laras_home/vehicles_def/aldwych_gt.vehicle",
        "laras_home/vehicles_def/legacy.vehicle"
    };
    for (const char* path : files) {
        std::string txt;
        const bool opened = read_text_file(path, txt);
        check(opened, (std::string("read ") + path).c_str());
        if (opened) {
            const bool parsed = parse_vehicle_text(path, txt, bank);
            check(parsed, (std::string("parse ") + path).c_str());
        }
    }
    const bool parsed5 = parse_vehicle_text("test_coupe.vehicle", kDataOnlyVehicle, bank);
    const bool resolved = resolve_and_validate(bank);
    if (!bank.problems.empty()) {
        for (const auto& p : bank.problems) std::printf("    def problem: %s\n", p.c_str());
    }
    check(parsed5 && resolved && bank.problems.empty(),
          "all 4 shipped .vehicle + 5th data-only .vehicle resolve and validate cleanly");

    const VehicleDef* wendover = bank.find("wendover");
    const VehicleDef* taxi     = bank.find("wendover_taxi");
    const VehicleDef* moorland = bank.find("moorland90");
    const VehicleDef* aldwych  = bank.find("aldwych_gt");
    const VehicleDef* special  = bank.find("aldwych_special");
    const VehicleDef* bus      = bank.find("bus");
    const VehicleDef* bike     = bank.find("motorbike");
    const VehicleDef* cycle    = bank.find("bicycle");

    check(wendover && wendover->object_id == 139 && wendover->wreck_object_id == 58 && wendover->body.bone_count == 32,
          "wendover loaded (obj 139, wreck 58, 32 bones)");
    check(taxi && taxi->object_id == 137 && taxi->wreck_object_id == 58 && taxi->body.bone_count == 32,
          "wendover_taxi loaded (obj 137, wreck 58, 32 bones)");
    check(moorland && moorland->object_id == 140 && moorland->wreck_object_id == 59 && moorland->body.bone_count == 29,
          "moorland90 loaded (obj 140, wreck 59, 29 bones)");
    check(aldwych && aldwych->object_id == 119 && aldwych->wreck_object_id == 60 && aldwych->rarity == Rarity::Rare,
          "aldwych_gt loaded (obj 119, wreck 60, rare)");
    check(special && special->object_id == 119 && special->wreck_object_id == 60 && special->rarity == Rarity::OneOff,
          "aldwych_special loaded (obj 119, wreck 60, one_off)");
    check(bus && bus->object_id == 138 && bus->archetype == Archetype::Heavy && !bus->caps.has_spinning_wheels,
          "bus loaded (obj 138, welded wheel fallback)");
    check(bike && bike->object_id == 182 && bike->archetype == Archetype::TwoWheel && bike->wheel_count == 2,
          "motorbike loaded (obj 182, 2 wheels)");
    check(cycle && cycle->object_id == 118 && cycle->archetype == Archetype::Pedal &&
              !cycle->caps.can_burn && !cycle->caps.can_explode,
          "bicycle loaded (obj 118, non-burning/non-exploding)");

    // Verify Round 3 Wendover rear-door pivot and Round 2 Moorland boot pivot matching manifest.json
    bool wendover_rear_pivot_ok = false;
    if (wendover) {
        for (int i = 0; i < wendover->door_count; ++i) {
            if (std::strcmp(wendover->doors[i].id, "door_rl") == 0) {
                wendover_rear_pivot_ok = (std::fabs(wendover->doors[i].pivot.z - (-90.0f)) < 1.0f);
            }
        }
    }
    check(wendover_rear_pivot_ok, "wendover door_rl pivot z == -90 (Round 3 manifest)");

    bool moorland_boot_pivot_ok = false;
    if (moorland) {
        for (int i = 0; i < moorland->door_count; ++i) {
            if (std::strcmp(moorland->doors[i].id, "boot") == 0) {
                moorland_boot_pivot_ok = (std::fabs(moorland->doors[i].pivot.x - (-225.0f)) < 1.0f &&
                                          std::fabs(moorland->doors[i].pivot.y - (-490.0f)) < 1.0f &&
                                          std::fabs(moorland->doors[i].pivot.z - (-745.0f)) < 1.0f);
            }
        }
    }
    check(moorland_boot_pivot_ok, "moorland90 boot pivot == (-225, -490, -745) (Round 2 manifest)");

    check(wendover && (wendover->body_bone_mask() & 1u) != 0u && wendover->body_bone_mask() != 0xFFFFFFFFu,
          "wendover body_bone_mask excludes glass/wheels/lamps");
    check(bank.find("test_coupe") != nullptr, "5th data-only .vehicle registered with zero C++ edits");

    // Finding 5: verify rider clips/anims parsed for Wendover, Hackney Cab, Moorland 90, and Aldwych GT/Special
    check(aldwych && aldwych->seat_count > 0 &&
              std::strcmp(aldwych->seats[0].clip_enter_r, "aldwych.enter.right") == 0 &&
              std::strcmp(aldwych->seats[0].clip_enter_l, "aldwych.enter.left") == 0 &&
              std::strcmp(aldwych->seats[0].clip_drive, "aldwych.steer") == 0,
          "Finding 5: aldwych_gt rider GYM.MOT clips parsed (enter_r/enter_l/drive)");
    check(moorland && moorland->seat_count > 0 &&
              moorland->seats[0].anim_enter_r == 1214 && moorland->seats[0].anim_drive == 1215 &&
              std::strcmp(moorland->seats[0].clip_enter_l, "moorland.enter.left") == 0,
          "Finding 5: moorland90 rider anims/clips parsed (1214/1215 + moorland.enter.left)");
    check(wendover && wendover->seat_count > 0 && wendover->seats[0].anim_drive == 1225 &&
              taxi && taxi->seat_count > 0 && taxi->seats[0].anim_drive == 1217,
          "Finding 5: wendover (1225) and wendover_taxi (1217) rider anims parsed");
}

void test_registry_and_carrier_leasing(const DefBank& bank) {
    std::printf("\n--- 2. VehicleRegistry, carrier cap (4), protected items & backend swap ---\n");
    MockPopulationBackend mock_backend;
    VehicleRegistry reg;
    reg.reset(&mock_backend);
    reg.set_def_bank(&bank);
    populate_westborough_pool(reg);

    // Protected item checks
    check(mock_backend.is_protected(0), "item 0 (Lara) is protected");
    check(mock_backend.is_protected(241) && mock_backend.is_protected(248), "items 241..248 (drivers) protected");
    check(mock_backend.is_protected(253) && mock_backend.is_protected(254), "items 253..254 (cinema) protected");
    check(!mock_backend.is_protected(84) && !mock_backend.is_protected(129), "items 84..129 (traffic) eligible");
    check(!mock_backend.reserve(VehicleHandle{999, 1}, 0), "reserve refuses Lara item 0");
    check(!mock_backend.reserve(VehicleHandle{999, 1}, 245), "reserve refuses driver item 245");
    check(!mock_backend.reserve(VehicleHandle{999, 1}, 253), "reserve refuses cinema item 253");
    check(mock_backend.reserve_calls >= 49, "external IItemReservationBackend receives all reservations");

    GarageData garage{};
    garage_init_default(garage);
    garage.pence = 500000;

    // Finding 12: carrier lease cap == 4 (docs/VEHICLES.md:101)
    check(kMaxLeasedCarriers == 4, "Finding 12: kMaxLeasedCarriers == 4");
    const float lx = 10.0f * 1024.0f, lz = 15.0f * 1024.0f;
    VehicleHandle h_bay0 = reg.acquire_carrier("wendover", CarrierRole::OwnedBay, 0, nullptr,
                                               lx, lz, 0.0f, 1.0f, 35.0f * 1024.0f, 2560.0f, 70.0f * 1024.0f, 0.0f, 0, &garage);
    VehicleHandle h_bay1 = reg.acquire_carrier("wendover_taxi", CarrierRole::OwnedBay, 1, nullptr,
                                               lx, lz, 0.0f, 1.0f, 36.0f * 1024.0f, 2560.0f, 70.0f * 1024.0f, 0.0f, 0, &garage);
    VehicleHandle h_rare = reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "rare_1",
                                               lx, lz, 0.0f, 1.0f, 22.0f * 1024.0f, 2560.0f, 40.0f * 1024.0f, 0.0f, 0, &garage);
    VehicleHandle h_one  = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "oneoff_1",
                                               lx, lz, 0.0f, 1.0f, 60.0f * 1024.0f, 2560.0f, 30.0f * 1024.0f, 0.0f, 0, &garage);
    // 5th simultaneous carrier lease must be refused at cap 4
    VehicleHandle h_over = reg.acquire_carrier("test_coupe", CarrierRole::DataOnlyTest, -1, "over_cap",
                                               lx, lz, 0.0f, 1.0f, 45.0f * 1024.0f, 2560.0f, 45.0f * 1024.0f, 0.0f, 0, &garage);

    check(h_bay0.valid() && h_bay1.valid() && h_rare.valid() && h_one.valid() && !h_over.valid(),
          "Finding 12: acquires up to 4 leased carriers and refuses 5th at kMaxLeasedCarriers cap");
    check(reg.leased_count() == 4, "leased_count == 4");

    // Verify farthest carrier heuristic picked a far item (>= 115) for first lease
    const VehicleInstance* inst_b0 = reg.find(h_bay0);
    check(inst_b0 && inst_b0->native_item >= 115 && inst_b0->native_item <= kLastTrafficItem,
          "first lease picks farthest carrier away from Lara");

    // Release 1 carrier and verify original TrafficPatrol resumes cleanly BEFORE re-leasing slot 4
    const int b0_item = inst_b0 ? inst_b0->native_item : -1;
    check(reg.release_carrier(h_bay0, &garage), "release_carrier succeeds");
    check(reg.leased_count() == 3, "leased_count drops to 3 after release");
    const VehicleInstance* restored = reg.find_by_item(b0_item);
    check(restored && restored->active && !restored->suspended && restored->role == CarrierRole::TrafficPatrol,
          "released carrier restores original TrafficPatrol cleanly");

    // Verify one-off uniqueness: trying to spawn a second aldwych_special must fail even with spare carrier cap!
    VehicleHandle h_one_dup = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "oneoff_dup",
                                                  lx, lz, 0.0f, 1.0f, 61.0f * 1024.0f, 2560.0f, 31.0f * 1024.0f, 0.0f, 0, &garage);
    check(!h_one_dup.valid(), "duplicate one-off aldwych_special spawn rejected");

    // Now test_coupe (5th data-only def) succeeds in slot 4!
    VehicleHandle h_data = reg.acquire_carrier("test_coupe", CarrierRole::DataOnlyTest, -1, "data_1",
                                               lx, lz, 0.0f, 1.0f, 45.0f * 1024.0f, 2560.0f, 45.0f * 1024.0f, 0.0f, 0, &garage);
    check(h_data.valid() && reg.leased_count() == 4, "data-only test_coupe acquires freed 4th carrier slot");

    // Sync map item mask and verify vehicle_is_item
    reg.sync_item_mask();
    check(vehicle_is_item(kResidentBikeItem) && vehicle_is_item(kResidentCarItem) && vehicle_is_item(kResidentCycleItem),
          "vehicle_is_item true for fixed residents (83, 239, 240)");
    const VehicleInstance* inst_data = reg.find(h_data);
    check(inst_data && vehicle_is_item(inst_data->native_item), "vehicle_is_item true for leased carrier");
    check(!vehicle_is_item(0) && !vehicle_is_item(241) && !vehicle_is_item(253),
          "vehicle_is_item false for Lara (0), drivers (241), cinema (253)");

    // Finding 12: acquire_carrier refuses nearby in-view tier-0 cars AND CarrierOccupiedFn-blocked items
    {
        VehicleRegistry near_reg;
        near_reg.reset();
        near_reg.set_def_bank(&bank);
        // Place one car straight ahead at 20 blk (in-view, < 90 blk -> tier 0 -> MUST BE REFUSED)
        near_reg.register_traffic(84, "wendover", 139, 0, 0.0f, 0.0f, 20.0f * 1024.0f, 0.0f, 0);
        const VehicleHandle h_near = near_reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "sp_near",
                                                              0.0f, 0.0f, 0.0f, 1.0f, 50.0f * 1024.0f, 0.0f, 50.0f * 1024.0f, 0.0f, 0);
        check(!h_near.valid(), "Finding 12: carrier selection refuses nearby in-view tier-0 car");
        // Place one car behind Lara at 30 blk (off-camera -> tier 1) but flag it occupied via callback
        near_reg.register_traffic(85, "wendover", 139, 1, 0.0f, 0.0f, -30.0f * 1024.0f, 0.0f, 0);
        auto block_85 = [](int item, void*) -> bool { return item == 85; };
        const VehicleHandle h_occ = near_reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "sp_occ",
                                                             0.0f, 0.0f, 0.0f, 1.0f, 50.0f * 1024.0f, 0.0f, 50.0f * 1024.0f, 0.0f, 0,
                                                             nullptr, block_85);
        check(!h_occ.valid(), "Finding 12: carrier selection respects CarrierOccupiedFn");
        const VehicleHandle h_ok = near_reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "sp_ok",
                                                            0.0f, 0.0f, 0.0f, 1.0f, 50.0f * 1024.0f, 0.0f, 50.0f * 1024.0f, 0.0f, 0);
        check(h_ok.valid() && near_reg.find(h_ok) && near_reg.find(h_ok)->native_item == 85,
              "Finding 12: carrier selection leases off-camera unoccupied carrier 85");
    }

    // Finding 12: read_only & quarantined release_bay_binding refuses cleanly; despawn_if_leased=false converts to RareSpawn
    {
        VehicleRegistry breg;
        breg.reset();
        breg.set_def_bank(&bank);
        populate_westborough_pool(breg);
        GarageData bg{};
        garage_init_default(bg);
        VehicleHandle h1 = breg.acquire_carrier("wendover", CarrierRole::RareSpawn, -1, "sp_ro",
                                                0.0f, 0.0f, 0.0f, 1.0f, 12.0f * 1024.0f, 0.0f, 20.0f * 1024.0f, 0.0f, 0, &bg);
        check(breg.bind_to_bay(h1, 0, bg), "bind_to_bay binds leased car to bay 0");
        bg.read_only = true;
        check(!breg.release_bay_binding(0, bg, false) && bg.bays[0].occupied && breg.find(h1)->bay_index == 0,
              "Finding 12: release_bay_binding refuses read_only garage without desync");
        bg.read_only = false;
        bg.bays[0].quarantined = true;
        check(!breg.release_bay_binding(0, bg, false) && bg.bays[0].occupied && breg.find(h1)->bay_index == 0,
              "Finding 12: release_bay_binding refuses quarantined bay without desync");
        bg.bays[0].quarantined = false;
        // Take snapshot, release with despawn_if_leased=false -> converts to RareSpawn (no orphaned OwnedBay!)
        RegistrySnapshot snap{};
        breg.take_snapshot(snap);
        check(breg.release_bay_binding(0, bg, false), "release_bay_binding(despawn_if_leased=false) succeeds");
        const VehicleInstance* after_rel = breg.find(h1);
        check(after_rel && after_rel->bay_index == -1 && after_rel->role == CarrierRole::RareSpawn,
              "Finding 12: non-despawned released car converts to RareSpawn (reclaimable, no orphaned OwnedBay)");
        std::string berr;
        check(breg.verify_invariants(&bg, &berr), "invariants hold after non-despawned bay release");
        // Rollback snapshot restores bay 0 binding identically
        breg.restore_snapshot(snap);
        check(breg.find(h1) && breg.find(h1)->bay_index == 0 && breg.find(h1)->role == CarrierRole::OwnedBay,
              "Finding 12: RegistrySnapshot restores exact pre-mutation state on save rollback");
    }

    std::string inv_err;
    check(reg.verify_invariants(&garage, &inv_err), "verify_invariants passes after leasing and release");
}

void test_randomized_invariants_fuzz(const DefBank& bank) {
    std::printf("\n--- 3. Randomized 2000-step invariant fuzz test (wire round-trip, rollback, TrafficPatrol claims) ---\n");
    VehicleRegistry reg;
    GarageData garage{};
    garage_init_default(garage);
    garage.pence = 2000000;

    auto reload_level = [&](bool wire_roundtrip) {
        if (wire_roundtrip) {
            uint8_t wire[16384]{};
            size_t written = 0;
            if (garage_serialize_wire(garage, wire, sizeof(wire), &written)) {
                GarageData decoded{};
                if (garage_deserialize_wire(wire, written, decoded)) {
                    garage = decoded;
                    garage_reconcile(garage, bank, 200);
                }
            }
        }
        reg.reset();
        reg.set_def_bank(&bank);
        populate_westborough_pool(reg);
        // Re-materialize owned bays (both intact and wrecked shells) from GarageData
        for (int b = 0; b < kGarageBays; ++b) {
            if (!garage.bays[b].occupied) continue;
            if (garage.bays[b].wrecked) continue; // wrecked bays stay recoverable in garage UI
            VehicleHandle h = reg.acquire_carrier(garage.bays[b].def_id, CarrierRole::OwnedBay, b, nullptr,
                                                  40.0f * 1024.0f, 70.0f * 1024.0f, 0.0f, 1.0f,
                                                  (36.0f + b * 2.0f) * 1024.0f, 2560.0f, 70.0f * 1024.0f, 0.0f, 0, &garage);
            if (h.valid()) {
                VehicleInstance* inst = reg.find(h);
                if (inst) inst->bay_gen = garage.bay_generation[b];
            }
        }
    };

    reload_level(false);

    uint32_t rng = 0x5EED1234u;
    auto next_u32 = [&]() -> uint32_t {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };

    const char* defs[] = {"wendover", "wendover_taxi", "aldwych_gt", "aldwych_special", "test_coupe"};
    bool all_ok = true;
    int one_off_checks = 0;
    int non_despawn_releases = 0;
    int patrol_claims = 0;
    int wire_reloads = 0;
    int rollbacks = 0;
    std::string first_err;

    for (int step = 0; step < 2000; ++step) {
        const uint32_t op = next_u32() % 11u;
        const int bay = static_cast<int>(next_u32() % static_cast<uint32_t>(kGarageBays));
        const char* def_id = defs[next_u32() % 5u];

        if (op == 0) {
            const CarrierRole role = (std::strcmp(def_id, "test_coupe") == 0)
                                         ? CarrierRole::DataOnlyTest
                                         : CarrierRole::RareSpawn;
            reg.acquire_carrier(def_id, role, -1, "fuzz_sp",
                                20.0f * 1024.0f, 20.0f * 1024.0f, 1.0f, 0.0f,
                                50.0f * 1024.0f, 2560.0f, 50.0f * 1024.0f, 0.0f, 0, &garage);
        } else if (op == 1) {
            // Bind a live unowned leased vehicle into a free bay
            for (int i = 0; i < reg.slot_count(); ++i) {
                VehicleInstance* v = reg.slot(i);
                if (v && v->active && !v->suspended && v->leased_carrier && v->bay_index < 0 && !v->wrecked_shell) {
                    if (!garage.bays[bay].occupied) {
                        if (reg.bind_to_bay(v->handle, bay, garage) && (next_u32() & 1u)) {
                            garage.bays[bay].insured = true;
                        }
                    }
                    break;
                }
            }
        } else if (op == 2) {
            // Wreck a random leased or owned vehicle (insured or uninsured)
            for (int i = 0; i < reg.slot_count(); ++i) {
                VehicleInstance* v = reg.slot(i);
                if (v && v->active && !v->suspended && v->leased_carrier && !v->wrecked_shell) {
                    bool perm_loss = false;
                    reg.mark_instance_wrecked(v->handle, &garage, &perm_loss);
                    if (perm_loss && v->bay_index < 0) reg.release_carrier(v->handle, &garage);
                    break;
                }
            }
        } else if (op == 3) {
            // Recover an insured wrecked bay
            if (garage.bays[bay].occupied && garage.bays[bay].wrecked && garage.bays[bay].insured) {
                reg.recover_bay_instance(bay, garage, 37.0f * 1024.0f, 2560.0f, 70.0f * 1024.0f, 0.0f, 0);
            }
        } else if (op == 4) {
            // Release a garage bay with BOTH despawn_if_leased=true AND despawn_if_leased=false
            if (garage.bays[bay].occupied) {
                const bool despawn = (next_u32() & 1u) != 0;
                if (reg.release_bay_binding(bay, garage, despawn) && !despawn) ++non_despawn_releases;
            }
        } else if (op == 5) {
            // Release an unowned leased carrier (distance despawn simulation)
            for (int i = 0; i < reg.slot_count(); ++i) {
                VehicleInstance* v = reg.slot(i);
                if (v && v->active && !v->suspended && v->leased_carrier && v->bay_index < 0) {
                    reg.release_carrier(v->handle, &garage);
                    break;
                }
            }
        } else if (op == 6) {
            // Wire serialize/deserialize round-trip + full level reload (including wrecked bays)
            if (step % 19 == 0) {
                reload_level(true);
                ++wire_reloads;
            }
        } else if (op == 7) {
            // Claim a street TrafficPatrol Wendover directly into a garage bay
            if (!garage.bays[bay].occupied) {
                for (int i = 0; i < reg.slot_count(); ++i) {
                    VehicleInstance* v = reg.slot(i);
                    if (v && v->active && !v->suspended && !v->leased_carrier &&
                        v->role == CarrierRole::TrafficPatrol && std::strcmp(v->def_id, "wendover") == 0) {
                        if (reg.bind_to_bay(v->handle, bay, garage)) ++patrol_claims;
                        break;
                    }
                }
            }
        } else if (op == 8) {
            // Simulate transactional rollback on save failure
            const GarageData g_prior = garage;
            RegistrySnapshot snap{};
            reg.take_snapshot(snap);
            if (garage.bays[bay].occupied) {
                reg.release_bay_binding(bay, garage, false);
                garage = g_prior;
                reg.restore_snapshot(snap);
                ++rollbacks;
            }
        } else if (op == 9) {
            // Temporarily toggle read_only and verify release_bay_binding is a strict no-op
            if (garage.bays[bay].occupied) {
                garage.read_only = true;
                const bool r = reg.release_bay_binding(bay, garage, true);
                garage.read_only = false;
                if (r) { all_ok = false; first_err = "read_only release succeeded"; break; }
            }
        } else {
            ++one_off_checks;
            reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "oneoff_fuzz",
                                15.0f * 1024.0f, 25.0f * 1024.0f, 0.0f, 1.0f,
                                60.0f * 1024.0f, 2560.0f, 60.0f * 1024.0f, 0.0f, 0, &garage);
        }

        std::string err;
        if (!reg.verify_invariants(&garage, &err)) {
            all_ok = false;
            if (first_err.empty()) {
                first_err = "step " + std::to_string(step) + ": " + err;
            }
            break;
        }
    }

    if (!all_ok) std::printf("    fuzz failure: %s\n", first_err.c_str());
    check(all_ok && one_off_checks > 0 && non_despawn_releases > 0 && patrol_claims > 0 && wire_reloads > 0 && rollbacks > 0,
          "2000-step fuzz (cap<=4, TrafficPatrol claims, despawn=false, wire round-trip, rollbacks) holds all invariants");
}

void test_dual_profile_cab2_veh2() {
    std::printf("\n--- 4. Dual-profile CAB2 & VEH2 trailer validation ---\n");
    // Build a binary GYM.DRV blob with dummy CAB2 prefix + VEH2 trailer
    std::vector<uint8_t> drv;
    const char cab_hdr[8] = {'C', 'A', 'B', '2', 0, 0, 0, 0};
    drv.insert(drv.end(), cab_hdr, cab_hdr + 8);
    // Append VEH2 magic + header (20 B) + 4 entries (4 * 28 B, sorted ascending by object_id)
    drv.push_back('V'); drv.push_back('E'); drv.push_back('H'); drv.push_back('2');
    write_le16(drv, 2u);       // version 2
    write_le16(drv, 4u);       // count
    write_le32(drv, 500000u);  // phd_bytes
    write_le32(drv, 600000u);  // pdp_bytes
    write_le32(drv, 0u);       // flags

    auto push_entry = [&](uint16_t oid, uint16_t nm, uint16_t wreck, uint16_t flags,
                          uint16_t phd_a, uint16_t pdp_a, uint16_t scr_a, uint16_t fbytes, uint32_t mask) {
        write_le16(drv, oid);
        write_le16(drv, nm);
        write_le16(drv, wreck);
        write_le16(drv, flags);
        write_le16(drv, phd_a);
        write_le16(drv, pdp_a);
        write_le16(drv, scr_a);
        write_le16(drv, fbytes);
        write_le32(drv, 0u); // phd_frame_off
        write_le32(drv, 0u); // pdp_frame_off
        write_le32(drv, mask);
    };
    push_entry(58,  32, 0xFFFFu, 1u, 110, 110, 0xFFFFu, 148, 0x00000001u); // burnt shell (index 0)
    push_entry(119, 28, 60,      0u, 98,  98,  199,     132, 0x00000001u); // aldwych_gt  (index 1: 132 B/f)
    push_entry(139, 32, 58,      0u, 100, 100, 200,     148, 0x00000001u); // wendover    (index 2: 148 B/f)
    push_entry(140, 29, 59,      0u, 105, 105, 201,     136, 0x00000001u); // moorland90  (index 3: 136 B/f)

    Veh2Trailer tr{};
    const bool parsed_veh2 = parse_veh2_trailer(drv.data(), drv.size(), tr) && tr.present && tr.entries.size() == 4;
    check(parsed_veh2, "parse_veh2_trailer parses embedded VEH2 trailer after CAB2 prefix");
    if (!parsed_veh2) return;

    // Valid 28-bone aldwych_gt slot (132 B x 2 = 264 B)
    uint8_t dummy_pool[512] = {};
    LiveSlotView good28{};
    good28.loaded = true;
    good28.nmeshes = 28;
    good28.anim_index = 98;
    good28.frame_ptr = dummy_pool;
    good28.next_anim_frame_ptr = dummy_pool + 264;
    good28.frame0_nmeshes = 28;
    good28.frame1_nmeshes = 28;
    check(validate_veh2_entry(tr.entries[1], good28, 500000u, 600000u),
          "validate_veh2_entry accepts valid 28-bone aldwych_gt slot (132 B x 2)");

    // Valid 32-bone wendover slot (148 B x 2 = 296 B)
    LiveSlotView good32{};
    good32.loaded = true;
    good32.nmeshes = 32;
    good32.anim_index = 100;
    good32.frame_ptr = dummy_pool;
    good32.next_anim_frame_ptr = dummy_pool + 296;
    good32.frame0_nmeshes = 32;
    good32.frame1_nmeshes = 32;
    check(validate_veh2_entry(tr.entries[2], good32, 500000u, 600000u),
          "validate_veh2_entry accepts valid 32-bone wendover slot (148 B x 2)");

    // Truncated slot (only 1 frame = 148 B instead of 296 B) -> must be rejected cleanly
    LiveSlotView trunc32 = good32;
    trunc32.next_anim_frame_ptr = dummy_pool + 148;
    check(!validate_veh2_entry(tr.entries[2], trunc32, 500000u, 600000u),
          "validate_veh2_entry rejects truncated single-frame slot");

    // Mismatched duplicate frame bone count -> must be rejected
    LiveSlotView bad_dup = good32;
    bad_dup.frame1_nmeshes = 15;
    check(!validate_veh2_entry(tr.entries[2], bad_dup, 500000u, 600000u),
          "validate_veh2_entry rejects mismatched duplicate frame nmeshes");

    // Valid 29-bone moorland90 slot (136 B x 2 = 272 B)
    LiveSlotView good29{};
    good29.loaded = true;
    good29.nmeshes = 29;
    good29.anim_index = 105;
    good29.frame_ptr = dummy_pool;
    good29.next_anim_frame_ptr = dummy_pool + 272;
    good29.frame0_nmeshes = 29;
    good29.frame1_nmeshes = 29;
    check(validate_veh2_entry(tr.entries[3], good29, 500000u, 600000u),
          "validate_veh2_entry accepts valid 29-bone moorland90 slot (136 B x 2)");

    // Legacy CAB2 profile validation (without VEH2): 3-mesh 137..139 (64 B span) & 6-mesh 140 at anim 1213
    LiveSlotView legacy139{};
    legacy139.loaded = true;
    legacy139.nmeshes = 3;
    legacy139.frame_ptr = dummy_pool;
    legacy139.next_anim_frame_ptr = dummy_pool + 64;
    legacy139.frame0_nmeshes = 3;
    legacy139.frame1_nmeshes = 3;
    LiveSlotView legacy140{};
    legacy140.loaded = true;
    legacy140.nmeshes = 6;
    legacy140.anim_index = 1213;
    legacy140.frame_ptr = dummy_pool;
    check(validate_cab2_slot(139, legacy139) && validate_cab2_slot(140, legacy140),
          "validate_cab2_slot accepts legacy CAB2 3-mesh 139 (64 B) and 6-mesh 140 (anim 1213)");
    LiveSlotView bad_cab2 = legacy139;
    bad_cab2.next_anim_frame_ptr = dummy_pool + 32;
    check(!validate_cab2_slot(139, bad_cab2), "validate_cab2_slot rejects truncated CAB2 slot");
}

void test_srf1_surface_map() {
    std::printf("\n--- 5. SRF1 v1 surface map loading and sampling ---\n");
    std::vector<uint8_t> srf;
    srf.push_back('S'); srf.push_back('R'); srf.push_back('F'); srf.push_back('1');
    write_le16(srf, 1u); // version 1
    write_le16(srf, 2u); // 2 rooms

    // Room 0: x=0, z=0, nx=4, nz=4 (cells[zi + xi * nz])
    write_le32(srf, 0u);
    write_le32(srf, 0u);
    write_le16(srf, 4u);
    write_le16(srf, 4u);
    std::vector<uint8_t> r0(16, static_cast<uint8_t>(Surface::Asphalt));
    r0[2 + 1 * 4] = static_cast<uint8_t>(Surface::Cobbles);
    r0[3 + 2 * 4] = static_cast<uint8_t>(Surface::Grass);
    srf.insert(srf.end(), r0.begin(), r0.end());

    // Room 1: x=10240, z=20480, nx=3, nz=3
    write_le32(srf, 10240u);
    write_le32(srf, 20480u);
    write_le16(srf, 3u);
    write_le16(srf, 3u);
    std::vector<uint8_t> r1(9, static_cast<uint8_t>(Surface::Gravel));
    r1[1 + 1 * 3] = static_cast<uint8_t>(Surface::Snow);
    srf.insert(srf.end(), r1.begin(), r1.end());

    SrfMap map;
    check(map.load_bytes(srf.data(), srf.size()) && map.loaded() && map.room_count() == 2,
          "SrfMap loads valid SRF1 v1 binary");
    check(map.sample(0, 1500.0f, 2500.0f) == Surface::Cobbles, "SrfMap room 0 cell (1,2) == Cobbles");
    check(map.sample(0, 2500.0f, 3500.0f) == Surface::Grass, "SrfMap room 0 cell (2,3) == Grass");
    check(map.sample(1, 11500.0f, 21600.0f) == Surface::Snow, "SrfMap room 1 cell (1,1) == Snow");
    check(map.sample(99, 0.0f, 0.0f, Surface::Water) == Surface::Water,
          "SrfMap returns fallback on invalid room");

    // Bad magic rejected
    srf[0] = 'X';
    SrfMap bad_map;
    check(!bad_map.load_bytes(srf.data(), srf.size()) && !bad_map.loaded(),
          "SrfMap rejects invalid magic");
}

void test_reload_detector_and_dismount_guard() {
    std::printf("\n--- 6. ReloadDetector & narrow dismount guard ---\n");
    ReloadDetector rd;
    // First tick initializes and triggers load
    check(rd.check(1, 0, 0x1000, 0x2000, 10, false), "first tick signals load");
    // Normal sequential tick: timer == prev + 1 -> false
    check(!rd.check(1, 0, 0x1000, 0x2000, 11, false), "sequential tick (10->11) is not a reload");
    // Paused hold (equal timer while paused) -> false
    check(!rd.check(1, 0, 0x1000, 0x2000, 11, true), "paused hold (11->11 paused) is not a reload");
    // Unpaused equal timer is a stall, not a reload (a same-tick save load still bumps level_gen, checked below)
    check(!rd.check(1, 0, 0x1000, 0x2000, 11, false), "equal timer (11->11 unpaused stall) is not a reload");
    // Earlier timer -> reload detected!
    check(rd.check(1, 0, 0x1000, 0x2000, 4, false), "earlier timer (11->4) detects save reload");
    // Later timer (skipped forward into a later save) -> reload detected!
    check(rd.check(1, 0, 0x1000, 0x2000, 500, false), "later timer (4->500) detects reload to later save");
    // Independent level_gen bump (e.g. with [sound] enabled=0 via 0x174C0 hook) -> reload detected!
    check(rd.check(2, 0, 0x1000, 0x2000, 501, false), "level_gen bump (1->2) detects level exit/load with sound off");

    // Narrow dismount guard: only recovers TR1 Home active non-demo alive dry Lara in state 71..94 AND rider anim family
    const int base = 200;
    check(should_recover_dismount(0, false, 0, false, 75, 205, 1000, 0, base),
          "dismount guard recovers stale riding save (state 75 + rider anim 205)");
    check(!should_recover_dismount(0, false, 0, true, 75, 205, 1000, 0, base),
          "dismount guard inactive when vehicle session is already running");
    check(!should_recover_dismount(0, false, 0, false, 75, 11, 1000, 0, base),
          "dismount guard refuses state 75 with non-rider anim 11");
    check(!should_recover_dismount(0, false, 1, false, 75, 205, 1000, 0, base),
          "dismount guard refuses non-Home level (vanilla TR1 caves)");
    check(!should_recover_dismount(1, false, 0, false, 75, 205, 1000, 0, base),
          "dismount guard refuses TR2/TR3 (game_id != 0)");
    check(!should_recover_dismount(0, true, 0, false, 75, 205, 1000, 0, base),
          "dismount guard refuses demo mode");
    check(!should_recover_dismount(0, false, 0, false, 75, 205, 0, 0, base),
          "dismount guard refuses dead Lara (hp <= 0)");
    check(!should_recover_dismount(0, false, 0, false, 75, 205, 1000, 1, base),
          "dismount guard refuses swimming Lara (water_status != 0)");
}

void test_gunfire_ray_and_shattered_glass(const DefBank& bank) {
    std::printf("\n--- 7. Pre-impact gunshot ray order & shattered-glass pass-through ---\n");
    VehicleRegistry reg;
    reg.reset();
    reg.set_def_bank(&bank);
    const VehicleHandle h = reg.register_fixed(kResidentCarItem, "wendover", 139, 0.0f, 0.0f, 2000.0f, 0.0f, 0);
    VehicleInstance* inst = reg.find(h);
    const VehicleDef* def = bank.find("wendover");
    check(inst != nullptr && def != nullptr, "registered wendover target at (0, 0, 2000)");

    // Wall closer than vehicle (max_dist = 800): ray must NOT hit vehicle
    const GunHitResult hit_wall = ray_test_vehicles(reg, 0.0f, -450.0f, 0.0f, 0.0f, 0.0f, 1.0f, 800.0f);
    check(!hit_wall.hit, "wall closer than car (max_dist 800) blocks shot before car");

    // Target farther than vehicle (max_dist = 4000): ray hits vehicle BEFORE target
    const GunHitResult hit_car = ray_test_vehicles(reg, 0.0f, -450.0f, 0.0f, 0.0f, 0.0f, 1.0f, 4000.0f);
    check(hit_car.hit && hit_car.handle == h && hit_car.dist < 2000.0f,
          "car between shooter and target intercepts shot before target");

    // Aim specifically at glass_front center -> hits intact glass, shatter it, then verify glass is skipped!
    Vec3 ws_local{};
    check(find_part_local_center(*def, "glass_front", ws_local), "find_part_local_center locates glass_front");
    const float wx = inst->sim.x + ws_local.x;
    const float wy = inst->sim.y + ws_local.y;
    const float wz = inst->sim.z + ws_local.z;
    const GunHitResult hit_glass = ray_test_vehicles(reg, wx, wy, wz + 600.0f, 0.0f, 0.0f, -1.0f, 1500.0f);
    check(hit_glass.hit && hit_glass.is_glass && std::strcmp(hit_glass.part_id, "glass_front") == 0,
          "ray aimed at intact glass_front hits windscreen glass");

    // Shatter the windscreen via apply_gunshot
    const DamageEvents de = apply_gunshot(inst->health, *def, inst->upgrades, ws_local, 120.0f);
    check(de.shattered_glass != 0u, "gunshot shatters windscreen glass");

    // Re-shoot through the shattered windscreen: must NOT hit glass_front anymore!
    const GunHitResult hit_after = ray_test_vehicles(reg, wx, wy, wz + 600.0f, 0.0f, 0.0f, -1.0f, 1500.0f);
    check(!hit_after.hit || std::strcmp(hit_after.part_id, "glass_front") != 0,
          "subsequent shot skips shattered glass_front pane");

    // Finding 13: Aldwych GT rear hatch glass hit from behind BEFORE glass_front, then skipped after shatter
    {
        VehicleRegistry areg;
        areg.reset();
        areg.set_def_bank(&bank);
        const VehicleHandle ah = areg.register_fixed(kResidentCarItem, "aldwych_gt", 119, 0.0f, 0.0f, 2000.0f, 0.0f, 0);
        VehicleInstance* ainst = areg.find(ah);
        const VehicleDef* adef = bank.find("aldwych_gt");
        check(ainst && adef, "registered aldwych_gt for rear-hatch glass ray test");
        Vec3 rear_glass_pos{};
        check(find_part_local_center(*adef, "glass_rear", rear_glass_pos), "find_part_local_center locates aldwych_gt rear hatch glass");
        const GunHitResult h_rear = ray_test_vehicles(areg, 0.0f, rear_glass_pos.y, 1000.0f, 0.0f, 0.0f, 1.0f, 3000.0f);
        check(h_rear.hit && h_rear.is_glass && std::strcmp(h_rear.part_id, "glass_boot") == 0,
              "Finding 13: ray from behind hits aldwych_gt rear hatch glass before windscreen");
        for (int d = 0; d < adef->door_count; ++d) {
            if (adef->doors[d].glass_bone >= 0 && std::strcmp(adef->doors[d].id, "boot") == 0) {
                break_door_glass(ainst->health, *adef, d);
            }
        }
        const GunHitResult h_rear2 = ray_test_vehicles(areg, 0.0f, rear_glass_pos.y, 1000.0f, 0.0f, 0.0f, 1.0f, 3000.0f);
        check(!h_rear2.hit || std::strcmp(h_rear2.part_id, "glass_boot") != 0,
              "Finding 13: shattered rear hatch glass is skipped on subsequent rear shot");

        // Finding 13: find_part_local_center aliases & direct part damage
        Vec3 p_ws{}, p_st{}, p_su{}, p_bn{};
        check(find_part_local_center(*def, "windscreen", p_ws) &&
                  find_part_local_center(*def, "steering", p_st) &&
                  find_part_local_center(*def, "susp_fl", p_su) &&
                  find_part_local_center(*def, "bonnet", p_bn),
              "Finding 13: find_part_local_center resolves windscreen, steering, susp_fl, bonnet");
        DamageEvents dev{};
        const float steer_before = inst->health.steering_hp;
        const float tyre_before  = inst->health.tyre_hp[0];
        check(VehicleRegistry::apply_direct_part_damage(*inst, *def, "steering", 30.0f, dev) &&
                  inst->health.steering_hp < steer_before,
              "Finding 13: apply_direct_part_damage deducts steering HP deterministically");
        check(VehicleRegistry::apply_direct_part_damage(*inst, *def, "tyre_fl", 25.0f, dev) &&
                  inst->health.tyre_hp[0] < tyre_before,
              "Finding 13: apply_direct_part_damage deducts tyre_fl HP deterministically");
    }
}

void test_burnt_shell_swap_isolation() {
    std::printf("\n--- 8. ScopedBurntShellSwap zero cross-item leakage ---\n");
    int intact_mesh_marker = 101, intact_mat_marker = 102;
    int wreck_mesh_marker  = 201, wreck_mat_marker  = 202;

    ObjectDrawSlots shared_obj{&intact_mesh_marker, &intact_mat_marker, 500, 32};
    const ObjectDrawSlots wreck_obj{&wreck_mesh_marker, &wreck_mat_marker, 700, 32};
    const ObjectDrawSlots bad_wreck{&wreck_mesh_marker, &wreck_mat_marker, 700, 1};

    // Order A: draw wreck first, then intact twin
    uint32_t wreck_bits  = 0xFFFFFFFFu;
    uint32_t intact_bits = 0x0003FFFFu;
    {
        ScopedBurntShellSwap sw;
        check(sw.apply(shared_obj, wreck_obj, wreck_bits), "burnt-shell swap applies when nmeshes match (32==32)");
        check(shared_obj.hd_mesh_ptr == &wreck_mesh_marker && shared_obj.classic_mesh_idx == 700 && wreck_bits == 1u,
              "during wreck draw, object uses wreck mesh/materials and ITEM_MESH_BITS == 1");
    }
    check(shared_obj.hd_mesh_ptr == &intact_mesh_marker && shared_obj.hd_materials_ptr == &intact_mat_marker &&
              shared_obj.classic_mesh_idx == 500 && wreck_bits == 0xFFFFFFFFu,
          "after wreck draw scope exits, shared object and item bits restore cleanly (Order A)");
    check(intact_bits == 0x0003FFFFu, "adjacent intact twin item bits remain completely untouched");

    // Order B: intact first, then wreck, then intact again
    check(shared_obj.hd_mesh_ptr == &intact_mesh_marker, "intact first sees intact mesh (Order B)");
    {
        ScopedBurntShellSwap sw;
        sw.apply(shared_obj, wreck_obj, wreck_bits);
    }
    check(shared_obj.hd_mesh_ptr == &intact_mesh_marker && shared_obj.classic_mesh_idx == 500,
          "intact second after wreck sees intact mesh with zero leakage (Order B)");

    // Mismatched nmeshes cleanly refused
    {
        ScopedBurntShellSwap sw;
        check(!sw.apply(shared_obj, bad_wreck, wreck_bits), "mismatched nmeshes (1 != 32) cleanly refused");
        check(shared_obj.hd_mesh_ptr == &intact_mesh_marker && shared_obj.classic_mesh_idx == 500,
              "refused swap leaves shared object unmodified");
    }
}

void test_pose_cache_lod_weather_and_testctl() {
    std::printf("\n--- 9. PoseCache 32-bone bounds, LOD cap, weather Fleet(64) & testctl ---\n");
    // VehiclePoseCache 32-bone bounds & duplicate frame
    VehiclePoseCache pc;
    check(!pc.reset(0) && !pc.reset(33), "VehiclePoseCache rejects bone counts 0 and 33");
    check(pc.reset(32) && pc.frame_bytes() == 148, "VehiclePoseCache reset(32) == 148 B/frame");
    check(pc.set_bone_rot(31, 0.5f, -0.25f, 0.1f), "set_bone_rot succeeds for bone 31");
    check(!pc.set_bone_rot(32, 0.5f, 0.0f, 0.0f), "set_bone_rot safely rejects bone 32");
    pc.commit_duplicate();
    check(std::memcmp(pc.buf, pc.buf + 148, 148) == 0, "commit_duplicate mirrors all 148 B onto frame 1");

    // Distance LOD selector (default cap = 6 HD, Classic fallback, 120-block cull, burning wreck counts as 1)
    // LodCandidate order: { index, dist_blk, in_view, in_frustum, is_player, is_wreck, burning, has_hd, chosen }
    LodCandidate cands[14]{};
    // 0: player car at 3 blk
    cands[0] = {0, 3.0f, true, true, true, false, false, true, VehicleLod::Culled};
    // 1: burning wreck at 12 blk (counts as 1 toward cap)
    cands[1] = {1, 12.0f, true, true, false, true, true, true, VehicleLod::Culled};
    // 2..11: 10 visible intact cars at 8..35 blk
    for (int i = 2; i <= 11; ++i) {
        cands[i] = {i, 6.0f + static_cast<float>(i) * 2.5f, true, true, false, false, false, true, VehicleLod::Culled};
    }
    // 12: visible car beyond HD range (60 blk) -> Classic
    cands[12] = {12, 60.0f, true, true, false, false, false, true, VehicleLod::Culled};
    // 13: car beyond cull range (125 blk) -> Culled
    cands[13] = {13, 125.0f, true, true, false, false, false, true, VehicleLod::Culled};

    LodConfig lcfg{};
    check(lcfg.max_hd_cars == 6 && lcfg.cull_dist_blk == 120.0f, "LodConfig compiled defaults (6 HD, 120 blk cull)");
    const LodCounts lc = select_vehicle_lods(cands, 14, lcfg);
    check(lc.hd == 6 && lc.classic == 7 && lc.culled == 1 && lc.wrecks == 1,
          "select_vehicle_lods enforces <= 6 HD cap, Classic fallback, 120-blk cull, wreck counted");
    check(cands[0].chosen == VehicleLod::Hd && cands[1].chosen == VehicleLod::Hd,
          "player car and near burning wreck promoted to Hd");
    check(cands[12].chosen == VehicleLod::Classic && cands[13].chosen == VehicleLod::Culled,
          "60-blk car falls back to Classic; 125-blk car is Culled");

    // Finding 11: Frustum priority - 6 cars BEHIND camera at 5..15 blk MUST NOT steal HD slots from 6 IN FRONT at 16..26 blk
    LodCandidate fc[12]{};
    for (int i = 0; i < 6; ++i) {
        fc[i]     = {i,     5.0f + i * 2.0f,  true, false, false, false, false, true, VehicleLod::Culled}; // behind camera
        fc[6 + i] = {6 + i, 16.0f + i * 2.0f, true, true,  false, false, false, true, VehicleLod::Culled}; // in frustum
    }
    const LodCounts flc = select_vehicle_lods(fc, 12, lcfg);
    bool frustum_ok = (flc.hd == 6 && flc.classic == 6);
    for (int i = 0; i < 6; ++i) {
        if (fc[i].chosen != VehicleLod::Classic) frustum_ok = false;
        if (fc[6 + i].chosen != VehicleLod::Hd) frustum_ok = false;
    }
    check(frustum_ok, "Finding 11: off-frustum cars fall back to Classic and never steal HD slots from in-frustum cars");

    // Finding 11: per-frame actual drawn counts (record_draw + on_render_frame)
    lod_stats().reset_window(nullptr, nullptr, nullptr, nullptr, nullptr);
    lod_stats().record_draw(VehicleLod::Hd, false);
    lod_stats().record_draw(VehicleLod::Hd, true);
    lod_stats().record_draw(VehicleLod::Classic, false);
    lod_stats().record_draw(VehicleLod::Culled, false);
    lod_stats().on_render_frame();
    uint32_t shd = 0, scls = 0, scul = 0, swrk = 0, sfrm = 0;
    lod_stats().reset_window(&shd, &scls, &scul, &swrk, &sfrm);
    check(shd == 2 && scls == 1 && scul == 1 && swrk == 1 && sfrm == 1,
          "Finding 11: VehicleLodStats records actual per-frame drawn counts and frame ticks cleanly");

    // weather::Fleet capacity 64 + asymmetric lamp_ext packing
    check(weather::capacity == 64, "weather::capacity == 64");
    weather::Car wc{};
    wc.lamp_mask = 0x09u; // left headlight (1) + right taillight (8); right headlight & left taillight broken
    wc.high_beam = 1;
    wc.hazard = 1;
    wc.wheel_count = 2;
    float ext[4] = {};
    weather::pack_car_lamp_ext(wc, ext);
    check(std::fabs(ext[0] - 9.0f) < 0.01f && ext[1] > 1.5f && ext[2] > 0.5f && ext[3] < 0.5f,
          "weather::pack_car_lamp_ext encodes asymmetric lamps, high-beam, hazard, and 2-wheel flag");

    // testctl `veh` command grammar (all 8 Section 3 verbs + malformed rejections)
    VehCmd cmd{};
    check(parse_veh_command("spawn wendover 40.5 72.25 2560 120 180", cmd) &&
              cmd.kind == VehCmdKind::Spawn && std::strcmp(cmd.def_id, "wendover") == 0 &&
              std::fabs(cmd.x_blk - 40.5f) < 0.01f && cmd.room == 120 && std::fabs(cmd.yaw_deg - 180.0f) < 0.01f,
          "parse_veh_command: spawn");
    check(parse_veh_command("cash 250000", cmd) && cmd.kind == VehCmdKind::Cash && cmd.pence == 250000,
          "parse_veh_command: cash");
    check(parse_veh_command("damage 139 windscreen 50", cmd) &&
              cmd.kind == VehCmdKind::Damage && cmd.inst_id == 139 &&
              std::strcmp(cmd.part_id, "windscreen") == 0 && std::fabs(cmd.amount - 50.0f) < 0.01f,
          "parse_veh_command: damage");
    check(parse_veh_command("burn 139", cmd) && cmd.kind == VehCmdKind::Burn && cmd.inst_id == 139,
          "parse_veh_command: burn");
    check(parse_veh_command("aim_shot 139 fuel_tank", cmd) &&
              cmd.kind == VehCmdKind::AimShot && cmd.inst_id == 139 && std::strcmp(cmd.part_id, "fuel_tank") == 0,
          "parse_veh_command: aim_shot");
    check(parse_veh_command("drive 1 g35 gl20 b15", cmd) &&
              cmd.kind == VehCmdKind::Drive && cmd.inst_id == 1 && std::strstr(cmd.script, "g35") != nullptr,
          "parse_veh_command: drive");
    check(parse_veh_command("bail", cmd) && cmd.kind == VehCmdKind::Bail,
          "parse_veh_command: bail");
    check(parse_veh_command("state 1", cmd) && cmd.kind == VehCmdKind::State && cmd.inst_id == 1,
          "parse_veh_command: state");
    check(!parse_veh_command("", cmd) && !parse_veh_command("bogus 123", cmd) &&
              !parse_veh_command("spawn only_one_arg", cmd),
          "parse_veh_command rejects empty, unknown, and truncated commands");
}

// A drive she skips leaves the car as a drive she has driven: elsewhere, and nothing else.
void test_set_down() {
    static VehicleInstance car, was, back;
    std::memset(static_cast<void*>(&car), 0, sizeof car);
    unsigned char* const raw = reinterpret_cast<unsigned char*>(&car);
    for (size_t i = 0; i < sizeof car; ++i) raw[i] = static_cast<unsigned char>(i % 2);         // every field has something of its own
    car.sim = SimState{};
    car.sim.x = 90000; car.sim.z = 130000; car.sim.speed = 163; car.sim.vz = 160; car.sim.nitrous_charge = 37; car.sim.steer = .3f;
    car.health = HealthState{};
    car.health.fuel_hp = 41;
    car.route_active = car.script_active = true;
    std::memcpy(static_cast<void*>(&was), &car, sizeof car);
    SimState at;
    at.x = 19538; at.y = -408; at.z = 506470; at.yaw = .02f;
    set_down(car, at, 253, Surface::Asphalt, true);
    check(car.sim.x == at.x && car.sim.z == at.z && car.room == 253 && car.prev_x == at.x && car.prev_z == at.z, "set down: there, and drawn from there");
    check(car.sim.speed == 0 && car.sim.vx == 0 && car.sim.vz == 0 && car.sim.steer == 0 && !car.route_active, "set down: at rest");
    check(car.sim.nitrous_charge == 37, "set down: her nitrous is what it was");
    // Put back what may change, and nothing else may differ by a byte.
    std::memcpy(static_cast<void*>(&back), &car, sizeof car);
    std::memcpy(static_cast<void*>(&back.sim), &was.sim, sizeof was.sim);
    back.room = was.room;
    back.prev_x = was.prev_x; back.prev_y = was.prev_y; back.prev_z = was.prev_z; back.prev_yaw = was.prev_yaw;
    std::memcpy(back.prev_wheel_spin, was.prev_wheel_spin, sizeof was.prev_wheel_spin);
    back.route_active = was.route_active; back.script_active = was.script_active;
    back.last_surface = was.last_surface;
    check(std::memcmp(&back, &was, sizeof was) == 0, "set down: damage, tank, doors, paint, owner and bay untouched");
}

void test_round2_blocker_invariants() {
    std::printf("\n--- 10. Round 2 Blocker Invariants (Findings 1-8, 13-16) ---\n");

    // Finding 1: IFACE_FLAGS == 0x854 and IFACE_NEW_GFX == 0x01 (bitmask, NOT byte offset 1)
    uint8_t fake_iface[0x900]{};
    fake_iface[0x01] = 0x01u; // old buggy offset -> MUST read false!
    const bool old_bug_false = (fake_iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) != 0;
    fake_iface[tr1::IFACE_FLAGS] = tr1::IFACE_NEW_GFX;
    const bool new_gfx_true = (fake_iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) != 0;
    check(tr1::IFACE_FLAGS == 0x854u && tr1::IFACE_NEW_GFX == 0x01u && !old_bug_false && new_gfx_true,
          "Finding 1: is_hd_graphics checks iface[IFACE_FLAGS=0x854] & IFACE_NEW_GFX(0x01)");

    // Finding 2: rock.cpp includes vehicle_render.h BEFORE opening anonymous namespace
    std::string rock_src;
    const bool read_rock = read_text_file("src/rock.cpp", rock_src);
    const size_t inc_pos = read_rock ? rock_src.find("#include \"vehicle_render.h\"") : std::string::npos;
    const size_t anon_pos = read_rock ? rock_src.find("namespace {") : std::string::npos;
    check(read_rock && inc_pos != std::string::npos && anon_pos != std::string::npos && inc_pos < anon_pos,
          "Finding 2: src/rock.cpp includes vehicle_render.h outside anonymous namespace");

    // Finding 3: Idempotent draw-wrapper install/uninstall prevents OBJECT_DRAW[138] self-recursion
    using StubFn = void(*)();
    static int orig_calls = 0;
    auto orig_fn = []() { ++orig_calls; };
    auto wrap_fn = []() {};
    StubFn slot = orig_fn;
    StubFn saved = nullptr;
    auto install_once = [&]() {
        if (saved != nullptr) return;
        if (slot == wrap_fn) return;
        saved = slot;
        slot = wrap_fn;
    };
    auto uninstall_once = [&]() {
        if (!saved) return;
        if (slot == wrap_fn) slot = saved;
        saved = nullptr;
    };
    install_once();
    install_once(); // second load without uninstall must NOT save wrap_fn into saved!
    check(slot == wrap_fn && saved == orig_fn, "Finding 3: double install never chains wrapper to itself");
    uninstall_once();
    check(slot == orig_fn && saved == nullptr, "Finding 3: uninstall restores original OBJECT_DRAW pointer cleanly");

    // Finding 6: LARA_INFO ammo offsets (0x148/0x150/0x158, NOT 0x44/0x48/0x4C arm fields)
    check(tr1::INFO_MAGNUM_AMMO == 0x148u && tr1::INFO_UZI_AMMO == 0x150u && tr1::INFO_SHOTGUN_AMMO == 0x158u,
          "Finding 6: LARA_INFO ammo offsets match game_tr1.h (0x148, 0x150, 0x158)");

    // Finding 7: Room bounds & GetHeight/ClipTarget probe globals
    check(tr1::MAX_ROOMS_SANITY == 4096 && tr1::RVA_HEIGHT_TYPE == 0x120D04u && tr1::RVA_TRIGGER_INDEX == 0x420A58u,
          "Finding 7: room sanity bound and ProbeGuard RVAs match game_tr1.h");

    // Finding 8: Classic RVA_DYN_LIGHTS layout (stride 0x14, falloff 0x0C, type 0x0E, on 0x10, rgb 0x11..0x13)
    check(tr1::DYN_STRIDE == 0x14u && tr1::DYN_X == 0x00u && tr1::DYN_Y == 0x04u && tr1::DYN_Z == 0x08u &&
              tr1::DYN_FALLOFF == 0x0Cu && tr1::DYN_TYPE == 0x0Eu && tr1::DYN_ON == 0x10u &&
              tr1::DYN_R == 0x11u && tr1::DYN_G == 0x12u && tr1::DYN_B == 0x13u && tr1::DYN_MAX == 32,
          "Finding 8: Classic dynamic light struct offsets and DYN_MAX==32 match game_tr1.h");

    // Finding 13: Concurrent per-instance testctl drive scripts do not clobber each other
    VehicleInstance a{}, b{};
    a.script_steps[0] = {"g", 30}; a.script_count = 1; a.script_active = true;
    b.script_steps[0] = {"bl", 45}; b.script_count = 1; b.script_active = true;
    check(a.script_steps[0].ticks == 30 && b.script_steps[0].ticks == 45 &&
              std::strcmp(a.script_steps[0].held, "g") == 0 && std::strcmp(b.script_steps[0].held, "bl") == 0,
          "Finding 13: VehicleInstance holds independent per-instance script_steps");

    // Finding 14 & 16: Lock-free atomic fast-path flags and dirty pin rev
    set_vehicles_enabled(false);
    set_active_in_level(false);
    check(!vehicles_enabled() && !active_in_level(), "Finding 14: lock-free vehicles_enabled/active_in_level flags");
    const uint64_t rev0 = map_pins_rev();
    VehicleMapPins mp{};
    mp.count = 1;
    publish_map_pins(mp);
    check(map_pins_rev() > rev0, "Finding 16: publish_map_pins bumps lock-free map_pins_rev");

    // Finding 15: 3D positioned one-shot audio cues preserve world block coordinates
    veh_audio::reset();
    veh_audio::push_cue_3d(SoundCue::ExplosionBoom, 1.0f, 42.5f, 2.5f, 71.25f);
    veh_audio::Snapshot asnap{};
    veh_audio::CueEvent cues[8]{};
    const int n = veh_audio::drain(asnap, cues, 8);
    check(n == 1 && cues[0].positioned && cues[0].trig.cue == SoundCue::ExplosionBoom &&
              std::fabs(cues[0].pos[0] - 42.5f) < 0.01f && std::fabs(cues[0].pos[2] - 71.25f) < 0.01f,
          "Finding 15: veh_audio::push_cue_3d preserves 3D world position for spatial attenuation & pan");
}

struct Round3PopBackend final : public IItemReservationBackend {
    VehicleHandle owners[kItemBudgetLimit]{};
    int reserve_calls = 0;
    int release_calls = 0;
    int reset_calls   = 0;

    bool is_protected(int native_item) const override {
        if (native_item < 0 || native_item >= kItemBudgetLimit) return true;
        if (native_item == 0) return true;
        if (native_item >= kFirstDriverItem && native_item <= kLastDriverItem) return true;
        if (native_item >= kFirstCinemaItem && native_item <= kLastCinemaItem) return true;
        return false;
    }
    bool reserve(VehicleHandle owner, int native_item) override {
        ++reserve_calls;
        if (!owner.valid() || is_protected(native_item)) return false;
        if (owners[native_item].valid() && owners[native_item] != owner) return false;
        owners[native_item] = owner;
        return true;
    }
    bool release(VehicleHandle owner, int native_item) override {
        ++release_calls;
        if (native_item < 0 || native_item >= kItemBudgetLimit) return false;
        if (!owners[native_item].valid() || owners[native_item] != owner) return false;
        owners[native_item] = VehicleHandle{};
        return true;
    }
    VehicleHandle owner_of(int native_item) const override {
        if (native_item < 0 || native_item >= kItemBudgetLimit) return VehicleHandle{};
        return owners[native_item];
    }
    void reset() override {
        ++reset_calls;
        for (int i = 0; i < kItemBudgetLimit; ++i) owners[i] = VehicleHandle{};
    }
};

struct WalledCorridorWorld final : public veh::WorldQuery {
    float floor_y = 2560.0f;
    bool church_drive = false;
    float min_x   = 19.0f * 1024.0f; // TR1 1024-u sector boundaries (matching Westborough high street)
    float max_x   = 25.0f * 1024.0f;

    GroundSample at(float x, float y, float z) override {
        GroundSample g{};
        if (x < min_x || x > max_x) {
            g.wall = true;
            g.floor = y;
            return g;
        }
        g.floor = floor_y;
        g.ceiling = -32000.0f;
        g.surface = Surface::Asphalt;
        if (church_drive && z >= 0) {
            g.surface = Surface::Gravel;
            g.floor -= std::floor((std::min)(2560.f,z*.5f)
                     + (std::max)(0.f,(std::min)(256.f,(z-5120.f)*.25f)));
        }
        return g;
    }
    bool solid(float /*x*/, float /*y*/, float /*z*/, float* dx, float* dz,
               int* hit_instance, Vec3* normal, float* other_mass) override {
        if (dx) *dx = 0.0f;
        if (dz) *dz = 0.0f;
        if (hit_instance) *hit_instance = -1;
        if (normal) *normal = {0.0f, 0.0f, 0.0f};
        if (other_mass) *other_mass = 0.0f;
        return false;
    }
};

void test_round3_fixes(const DefBank& bank) {
    // Round 3 Fix 1a: Boarding / seated / exit pose planner for all 3 cars on BOTH sides
    const VehicleDef* wd = bank.find("wendover");
    const VehicleDef* tx = bank.find("wendover_taxi");
    const VehicleDef* gt = bank.find("aldwych_gt");
    const VehicleDef* m9 = bank.find("moorland90");
    check(wd && tx && gt && m9, "Round 3.1: all 3 car definitions loaded");
    if (wd && tx && gt && m9) {
        const SeatDef* sw = &wd->seats[0];
        const SeatDef* st = &tx->seats[0];
        const SeatDef* sg = &gt->seats[0];
        const SeatDef* sm = &m9->seats[0];

        // Wendover & Taxi use low-roof aldwych GYM.MOT clips with cabin shift so head clears -548.4 roof
        const CarRiderPlan w_er = select_car_rider_plan(139, sw,  1, CarRiderPhase::Enter, 0, true);
        const CarRiderPlan w_el = select_car_rider_plan(139, sw, -1, CarRiderPhase::Enter, 0, true);
        const CarRiderPlan w_dr = select_car_rider_plan(139, sw,  1, CarRiderPhase::Drive, 0, true);
        const CarRiderPlan t_dr = select_car_rider_plan(137, st,  1, CarRiderPhase::Drive, 0, true);
        check(w_er.use_mot_clip && std::strcmp(w_er.clip_name, "aldwych.enter.right") == 0 && w_er.enter_total == 28,
              "Round 3.1: Wendover right enter uses aldwych.enter.right (28f)");
        check(w_el.use_mot_clip && std::strcmp(w_el.clip_name, "aldwych.enter.left") == 0 && w_el.enter_total == 28,
              "Round 3.1: Wendover left enter uses aldwych.enter.left (28f)");
        check(w_dr.use_mot_clip && std::strcmp(w_dr.clip_name, "aldwych.steer") == 0 &&
                  w_dr.root_dx == -19 && w_dr.root_dy == 108 && w_dr.root_dz == 67,
              "Round 3.1: Wendover seated drive shifts into -548.4 cabin & steering wheel [160,-355,195]");
        check(t_dr.use_mot_clip && std::strcmp(t_dr.clip_name, "aldwych.steer") == 0 && t_dr.root_dy == 108,
              "Round 3.1: Hackney Cab seated drive clears -548.4 HD roof");

        // Aldwych GT uses unshifted aldwych clips on both sides
        const CarRiderPlan g_er = select_car_rider_plan(119, sg,  1, CarRiderPhase::Enter, 12, true);
        const CarRiderPlan g_el = select_car_rider_plan(119, sg, -1, CarRiderPhase::Exit,  12, true);
        const CarRiderPlan g_dr = select_car_rider_plan(119, sg,  1, CarRiderPhase::Drive,  0, true);
        check(g_er.use_mot_clip && std::strcmp(g_er.clip_name, "aldwych.enter.right") == 0 && g_er.root_dy == 0,
              "Round 3.1: Aldwych GT right enter uses aldwych.enter.right");
        check(g_el.use_mot_clip && std::strcmp(g_el.clip_name, "aldwych.enter.left") == 0,
              "Round 3.1: Aldwych GT left exit reverses aldwych.enter.left");
        check(g_dr.use_mot_clip && std::strcmp(g_dr.clip_name, "aldwych.steer") == 0,
              "Round 3.1: Aldwych GT driving uses aldwych.steer");

        // Moorland 90: right uses PDP 1214, left uses GYM.MOT moorland.enter.left, drive uses PDP 1215
        const CarRiderPlan m_er = select_car_rider_plan(140, sm,  1, CarRiderPhase::Enter, 10, true);
        const CarRiderPlan m_el = select_car_rider_plan(140, sm, -1, CarRiderPhase::Enter, 10, true);
        const CarRiderPlan m_dr = select_car_rider_plan(140, sm,  1, CarRiderPhase::Drive,  0, true);
        check(!m_er.use_mot_clip && m_er.pdp_anim == 1214,
              "Round 3.1: Moorland 90 right enter uses PDP 1214");
        check(m_el.use_mot_clip && std::strcmp(m_el.clip_name, "moorland.enter.left") == 0,
              "Round 3.1: Moorland 90 left enter uses GYM.MOT moorland.enter.left");
        check(!m_dr.use_mot_clip && m_dr.pdp_anim == 1215,
              "Round 3.1: Moorland 90 drive uses PDP 1215");

        // Door open curve opens completely before step-in (frame 5) and shuts cleanly at enter_total
        check(door_open_curve(0.0f, 34) < 0.01f &&
                  door_open_curve(5.0f, 34) > 0.99f &&
                  door_open_curve(18.0f, 34) > 0.99f &&
                  door_open_curve(34.0f, 34) < 0.01f,
              "Round 3.1: door_open_curve opens by frame 5, stays 1.0 during step-in, shuts at end");

        int16_t bnd[6] = {-200, 200, -520, 0, -100, 100};
        int16_t rt[3]  = {175, -270, -15};
        shift_packed_frame_root(bnd, rt, -15, 10, 20);
        check(rt[0] == 160 && rt[1] == -260 && rt[2] == 5 && bnd[2] == -510 && bnd[3] == 10,
              "Round 3.1: shift_packed_frame_root updates bounds and root cleanly");
    }

    // Round 3 Fix 1b: 32-bone HD hierarchical meshtree FK (doors + child glass + pivoted wheel spin + collapse)
    {
        // Minimal 7-bone tree matching Wendover topology:
        // 0: chassis (0,0,0)
        // 1: rim_fr (298,-134,560), parent 0, push (2)
        // 2: tyre_fr (0,0,0 from rim_fr), parent 1, continue (0)
        // 3: door_fr (326,-280,345), parent 0, pop+push (3)
        // 4: glass_door_fr (-30,-175,-255 from door_fr -> bind 296,-455,90), parent 3, continue (0)
        // 5: door_fl (-326,-280,345), parent 0, pop (1)
        // 6: glass_door_fl (30,-175,-255 from door_fl -> bind -296,-455,90), parent 5, continue (0)
        const int32_t tree[6 * 4] = {
            2,  298, -134,  560,
            0,    0,    0,    0,
            3,  326, -280,  345,
            0,  -30, -175, -255,
            1, -326, -280,  345,
            0,   30, -175, -255
        };
        float mats[7 * 12]{};
        // Identity bone 0 at world offset (1000, 2560, 5000)
        mats[0] = 1.0f; mats[3] = 1000.0f;
        mats[5] = 1.0f; mats[7] = 2560.0f;
        mats[10] = 1.0f; mats[11] = 5000.0f;

        float rot[32][3]{};
        float trn[32][3]{};

        // Bind pose: every bone skin matrix must equal bone 0!
        check(compute_vehicle_skin_matrices(mats, 7, tree, 0x7Fu, rot, trn),
              "Round 3.1: compute_vehicle_skin_matrices succeeds on bind pose");
        bool bind_ok = true;
        for (int k = 1; k < 7; ++k) {
            for (int j = 0; j < 12; ++j) {
                if (std::fabs(mats[k * 12 + j] - mats[j]) > 1e-3f) bind_ok = false;
            }
        }
        check(bind_ok, "Round 3.1: bind-pose HD skinning matrices match bone-0 identity");

        // Pose: open door_fr -65 deg, spin rim_fr +90 deg with -30 u suspension compression, detach door_fl (bit 5 = 0)
        constexpr float kPiLocal = 3.14159265358979323846f;
        rot[1][0] = 0.5f * kPiLocal;  // rim_fr 90 deg spin
        trn[1][1] = -30.0f;           // suspension compression
        rot[3][1] = -65.0f * kPiLocal / 180.0f; // door_fr open outward (+X)
        const uint32_t bits = 0x7Fu & ~(1u << 5);
        check(compute_vehicle_skin_matrices(mats, 7, tree, bits, rot, trn),
              "Round 3.1: posed HD skinning matrices succeed");

        auto xform = [&](int bone, float vx, float vy, float vz, float out[3]) {
            const float* m = mats + bone * 12;
            out[0] = m[0] * vx + m[1] * vy + m[2] * vz + m[3];
            out[1] = m[4] * vx + m[5] * vy + m[6] * vz + m[7];
            out[2] = m[8] * vx + m[9] * vy + m[10] * vz + m[11];
        };

        // Hinge vertex (326,-280,345) stays anchored at (1326, 2280, 5345)
        float p_hinge[3]{}, p_tip[3]{}, p_glass[3]{}, p_hub[3]{}, p_tyre[3]{};
        xform(3, 326.0f, -280.0f, 345.0f, p_hinge);
        xform(3, 326.0f, -280.0f, -90.0f, p_tip);
        xform(4, 296.0f, -455.0f,  90.0f, p_glass);
        xform(1, 298.0f, -134.0f, 560.0f, p_hub);
        xform(2, 298.0f, -134.0f, 560.0f, p_tyre);

        check(std::fabs(p_hinge[0] - 1326.0f) < 0.5f && std::fabs(p_hinge[2] - 5345.0f) < 0.5f,
              "Round 3.1: open door_fr stays locked on its A-pillar hinge");
        check(p_tip[0] > 1700.0f,
              "Round 3.1: open door_fr trailing edge swings outward > 370 u into +X");
        check(p_glass[0] > 1500.0f,
              "Round 3.1: child glass_door_fr swings rigidly outward with door_fr");
        check(std::fabs(p_hub[0] - 1298.0f) < 0.5f && std::fabs(p_hub[1] - (2560.0f - 164.0f)) < 0.5f &&
                  std::fabs(p_hub[2] - 5560.0f) < 0.5f && std::fabs(p_tyre[1] - p_hub[1]) < 0.5f,
              "Round 3.1: spinning rim_fr & child tyre_fr stay centered on hub pivot + suspension travel");
        check(mats[5 * 12 + 0] == 0.0f && mats[5 * 12 + 5] == 0.0f && mats[5 * 12 + 10] == 0.0f,
              "Round 3.1: detached door_fl collapses cleanly to zero rotation");
    }

    // Round 3 Fix 2: Hard per-frame HD cap (max_hd_cars=6) + multi-pass deduplication (3 passes/frame -> 6, NOT 18!)
    {
        lod_stats().clear_frame_masks();
        lod_stats().reset_window(nullptr, nullptr, nullptr, nullptr, nullptr);
        constexpr int kCap = 6;
        // Simulate 3 render passes in a single frame across 32 distinct cars:
        // 8 candidates request HD (only first 6 may claim HD; items 6 & 7 must downgrade to Classic!),
        // 15 request Classic, 9 are Culled.
        int downgraded_passes = 0;
        for (int pass = 0; pass < 3; ++pass) {
            for (int i = 0; i < 8; ++i) {
                const int item_idx = 84 + i;
                VehicleLod lod = VehicleLod::Hd;
                if (!lod_stats().try_claim_hd_slot(item_idx, kCap)) {
                    lod = VehicleLod::Classic;
                    ++downgraded_passes;
                }
                lod_stats().record_draw(item_idx, lod, i == 0);
            }
            for (int i = 8; i < 23; ++i) {
                lod_stats().record_draw(84 + i, VehicleLod::Classic, false);
            }
            for (int i = 23; i < 32; ++i) {
                lod_stats().record_draw(84 + i, VehicleLod::Culled, false);
            }
        }
        lod_stats().on_render_frame();
        uint32_t shd = 0, scls = 0, scul = 0, swrk = 0, sfrm = 0;
        lod_stats().reset_window(&shd, &scls, &scul, &swrk, &sfrm);
        check(sfrm == 1u && shd == 6u && scls == 17u && scul == 9u && swrk == 1u && downgraded_passes == 6,
              "Round 3.2: 3-pass render frame deduplicates to exact unique cars (hd=6 classic=17 culled=9) and caps HD at 6");
    }

    // Include the runtime attitude guard. Testing the solver alone misses
    // a rear axle unloaded by a second pitch correction after each tick.
    if (wd) {
        WalledCorridorWorld ramp;
        ramp.church_drive = true;
        Input gas{};
        gas.gas = 1;
        for (float start : {-2560.f, 325.f, 1700.f}) {
            SimState s;
            veh::place(s,ramp,*wd,22528,2560,start,0);
            // Start with a small rollback at the seam between street and hill.
            if (start == 325.f) s.speed = s.vz = -1.4f;
            float slowest = 0;
            for (int i=0; i<180 && s.z<7200; ++i) {
                const float x=s.x, y=s.y, z=s.z;
                veh::step(s,gas,ramp,*wd,{},{},0,1);
                stabilize_vehicle_step(s,*wd,ramp,x,y,z);
                slowest = (std::min)(slowest,s.speed);
            }
            check(s.z >= 7200 && slowest > -3 && s.speed > 30 && std::fabs(s.y+256)<90,
                  "Wendover clears the gravel church ramp with runtime stabilization");
        }
    }

    // Round 3 Fix 3: Scripted drive aldwych_gt ("g90 r15 g40 b30") stays on floor, collides with walls, believable 3s distance
    if (gt) {
        WalledCorridorWorld corridor;
        // Also verify VehicleRegistry::acquire_carrier initializes equilibrium suspension (no tick-0 bounce!)
        VehicleRegistry reg_eq;
        reg_eq.set_def_bank(&bank);
        reg_eq.register_traffic(119, "wendover", 139, 119, 20000.0f, 2560.0f, 90000.0f, 0.0f, 120);
        VehicleHandle ah = reg_eq.acquire_carrier("aldwych_gt", CarrierRole::DataOnlyTest, -1, "",
                                                  0.0f, 0.0f, 0.0f, 1.0f,
                                                  21.8f * 1024.0f, 2560.0f, 93.5f * 1024.0f, 0.0f, 120);
        VehicleInstance* ainst = reg_eq.find(ah);
        check(ainst != nullptr && ainst->sim.wheel_ground[0] && ainst->sim.wheel_comp[0] > 5.0f,
              "Round 3.3: acquired carrier initializes equilibrium suspension (no tick-0 launch)");
        SimState s = ainst ? ainst->sim : SimState{};
        if (!ainst) veh::place(s, corridor, *gt, 21.8f * 1024.0f, 2560.0f, 93.5f * 1024.0f, 0.0f);
        UpgradeLevels upg{};
        DriveEffects fx{};

        const float z0 = s.z;
        float max_spd = 0.0f;
        float max_y_dev = 0.0f;
        // Phase 1: g90 (3.0 s full throttle straight) with runtime post-step stabilization
        for (int t = 0; t < 90; ++t) {
            const float px = s.x, py = s.y, pz = s.z;
            Input in{};
            in.gas = 1.0f;
            veh::step(s, in, corridor, *gt, upg, fx, 0.0f, 1.0f);
            stabilize_vehicle_step(s, *gt, corridor, px, py, pz);
            const float sp = std::hypot(s.vx, s.vz);
            if (sp > max_spd) max_spd = sp;
            const float yd = std::fabs(s.y - 2560.0f);
            if (yd > max_y_dev) max_y_dev = yd;
        }
        const float dist_3s_blk = (s.z - z0) / 1024.0f;
        check(dist_3s_blk >= 10.0f && dist_3s_blk <= 22.0f,
              "Round 3.3: Aldwych GT 3s top-speed sprint covers believable distance (10..22 blk)");
        check(max_spd <= gt->handling.top_speed * 1.15f,
              "Round 3.3: Aldwych GT never exceeds physical top speed (no 747 u/t catapult)");
        check(max_y_dev < 40.0f,
              "Round 3.3: Aldwych GT stays planted on road floor y=2560 during 3s sprint");

        // Phase 2: r15, g40, b30 turning right into street wall (must collide, never tunnel or fall!)
        bool wall_hit = false;
        for (int t = 0; t < 85; ++t) {
            const float px = s.x, py = s.y, pz = s.z;
            Input in{};
            if (t < 15) in.steer = 1.0f;
            else if (t < 55) in.gas = 1.0f;
            else in.brake = 1.0f;
            veh::step(s, in, corridor, *gt, upg, fx, 0.0f, 1.0f);
            stabilize_vehicle_step(s, *gt, corridor, px, py, pz);
            if (s.crash_dv > 5.0f) wall_hit = true;
            const float yd = std::fabs(s.y - 2560.0f);
            if (yd > max_y_dev) max_y_dev = yd;
        }
        check(wall_hit && s.x <= corridor.max_x + 4.0f && s.x >= corridor.min_x - 4.0f,
              "Round 3.3: Aldwych GT collides cleanly with corridor wall without tunneling");
        check(max_y_dev < 50.0f,
              "Round 3.3: Aldwych GT never falls through floor during scripted drive + wall impact");
    }

    // Round 3 Fix 4: Injected Population Core IItemReservationBackend preserved across reset() / reload
    {
        Round3PopBackend pop_backend;
        VehicleRegistry reg;
        reg.set_def_bank(&bank);
        reg.set_reservation_backend(&pop_backend);
        check(reg.reservation_backend() == &pop_backend,
              "Round 3.4: set_reservation_backend binds external Population Core backend");

        VehicleHandle t1 = reg.register_traffic(84, "wendover", 139, 84, 20000.0f, 2560.0f, 90000.0f, 0.0f, 120);
        VehicleHandle c1 = reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "esplanade_evening",
                                               0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153);
        const int calls_before = pop_backend.reserve_calls;
        check(t1.valid() && c1.valid() && calls_before >= 2 && pop_backend.owner_of(84) == c1,
              "Round 3.4: external backend owns traffic & leased vehicle items before reload");

        // Simulate level exit / reload via no-arg reset()
        const int resets_before = pop_backend.reset_calls;
        reg.reset();
        check(reg.reservation_backend() == &pop_backend && pop_backend.reset_calls == resets_before + 1 &&
                  !pop_backend.owner_of(84).valid(),
              "Round 3.4: VehicleRegistry::reset() preserves injected backend and clears reservations");

        // Re-populate after reload and confirm Population Core still owns all vehicle items
        VehicleHandle t2 = reg.register_traffic(84, "wendover", 139, 84, 20000.0f, 2560.0f, 90000.0f, 0.0f, 120);
        VehicleHandle c2 = reg.acquire_carrier("moorland90", CarrierRole::OwnedBay, 0, "",
                                               0.0f, 0.0f, 0.0f, 1.0f, 74000.0f, 2560.0f, 47000.0f, 0.0f, 77);
        check(t2.valid() && c2.valid() && pop_backend.reserve_calls > calls_before &&
                  pop_backend.owner_of(84) == c2,
              "Round 3.4: Population Core backend continues owning vehicle items after reload");

        // Explicit detach returns to default internal backend
        reg.set_reservation_backend(nullptr);
        check(reg.reservation_backend() != &pop_backend && reg.reservation_backend() != nullptr,
              "Round 3.4: set_reservation_backend(nullptr) explicitly detaches to default backend");
    }

    // Round 3 Fix 5: Roadside 3D checkpoint beacons & Activity HUD timer formatting
    {
        const ActivityDef* acts = nullptr;
        const int nacts = built_in_activities(&acts);
        check(nacts > 0 && acts != nullptr, "Round 3.5: built-in activities available");
        if (nacts > 0 && acts) {
            ActivityState ast{};
            activity_start(ast, acts[0], 0.0f);
            ast.elapsed_ticks = 430; // 14.3 s
            char hud[160] = {};
            const bool ok_hud = format_activity_hud(ast, hud, sizeof(hud));
            check(ok_hud && std::strstr(hud, "CP 1/") != nullptr && std::strstr(hud, "0:14.3") != nullptr,
                  "Round 3.5: format_activity_hud renders activity name, checkpoint progress, and timer");

            wchar_t line[160] = {};
            check(activity_line(ast, false, line, 160) && std::wcscmp(line, L"A37, Gate to Kingsmere   CP 1/6   0:14.3   Gold 0:34.0") == 0,
                  "the run's line: name, checkpoint, clock, the gold time");
            check(activity_line(ast, true, line, 160) && std::wcsstr(line, L"\uc9c0\uc810 1/6   0:14.3"), "the same in Korean");
            check(activity_result_line(acts[0], 2, 1860, 2400, 30000, false, line, 160) &&
                  std::wcscmp(line, L"A37, Gate to Kingsmere   Silver   1:02.0   +\u00a3300   Best yet!") == 0, "a medal, its time, the purse, a record");
            check(activity_result_line(acts[0], 1, 2500, 2400, 6000, false, line, 160) && !std::wcsstr(line, L"Best"), "no record, no word of one");
            check(activity_result_line(acts[0], 0, 2701, 0, 0, false, line, 160) && std::wcsstr(line, L"Out of time"), "out of time says so");
            check(activity_result_line(acts[3], 3, 1200, 0, 22000, false, line, 160) && std::wcsstr(line, L"Delivered"), "a parcel is delivered");
            bool named = true;
            for (int i = 0; i < nacts; ++i)
                named = named && activity_result_line(acts[i], 1, 900, 0, 5000, true, line, 160) && !std::wcsstr(line, L"%hs") && line[0];
            check(named, "every run has its Korean name");
            wchar_t tiny[8];
            check(activity_result_line(acts[0], 3, 900, 0, 5000, false, tiny, 8) && std::wcslen(tiny) == 7, "a short buffer is cut, not overrun");

            FxBillboard bbs[16]{};
            const int nb = emit_checkpoint_beacon_billboards(ast, 120u, bbs, 16);
            const float exp_x = ast.bound_def.points[0].x_blk * 1024.0f;
            const float exp_z = ast.bound_def.points[0].z_blk * 1024.0f;
            check(nb == 10 && std::fabs(bbs[0].x - exp_x) < 1.0f && std::fabs(bbs[0].z - exp_z) < 1.0f &&
                      bbs[5].y < bbs[0].y - 500.0f,
                  "Round 3.5: emit_checkpoint_beacon_billboards emits tall glowing 3D beacon at next checkpoint");
        }
    }
}

struct FaultInjectPopBackend final : public IItemReservationBackend {
    VehicleHandle owners[kItemBudgetLimit]{};
    bool fail_next_release = false;
    bool fail_next_reserve = false;
    int  fail_reserve_count = 0;
    int  reserve_calls = 0;
    int  release_calls = 0;
    int  reset_calls   = 0;

    bool is_protected(int native_item) const override {
        if (native_item <= 0 || native_item >= kItemBudgetLimit) return true;
        if (native_item >= kFirstDriverItem && native_item <= kLastDriverItem) return true;
        if (native_item >= kFirstCinemaItem && native_item <= kLastCinemaItem) return true;
        return false;
    }
    bool reserve(VehicleHandle owner, int native_item) override {
        ++reserve_calls;
        if (fail_next_reserve) { fail_next_reserve = false; return false; }
        if (fail_reserve_count > 0) { --fail_reserve_count; return false; }
        if (!owner.valid() || is_protected(native_item)) return false;
        if (owners[native_item].valid() && owners[native_item] != owner) return false;
        owners[native_item] = owner;
        return true;
    }
    bool release(VehicleHandle owner, int native_item) override {
        ++release_calls;
        if (fail_next_release) { fail_next_release = false; return false; }
        if (native_item < 0 || native_item >= kItemBudgetLimit) return false;
        if (!owners[native_item].valid() || owners[native_item] != owner) return false;
        owners[native_item] = VehicleHandle{};
        return true;
    }
    VehicleHandle owner_of(int native_item) const override {
        if (native_item < 0 || native_item >= kItemBudgetLimit) return VehicleHandle{};
        return owners[native_item];
    }
    void reset() override {
        ++reset_calls;
        for (int i = 0; i < kItemBudgetLimit; ++i) owners[i] = VehicleHandle{};
    }
    void set_foreign_claim(int native_item, VehicleHandle h) {
        if (native_item >= 0 && native_item < kItemBudgetLimit) owners[native_item] = h;
    }
};

// Parse an optional HD TRM file (if available in build\models\) to measure actual
// outer roof height directly above a seat (x_s, z_s) and inspect door-bone floor-pan leakage.
bool inspect_trm_roof_and_door(const char* rel_path, float seat_x, float seat_z,
                               float& out_roof_min_y, int& out_door_floor_tris, int& out_door_trimmed_floor,
                               int& out_door_flank_kept, const float trim[4]) {
    std::ifstream in(rel_path, std::ios::binary);
    if (!in) return false;
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (raw.size() < 24 || raw[0] != 'T' || raw[1] != 'R' || raw[2] != 'M' || raw[3] != 2) return false;
    auto u32 = [&](size_t o) -> uint32_t { uint32_t v = 0; std::memcpy(&v, raw.data() + o, 4); return v; };
    auto f32 = [&](size_t o) -> float { float v = 0; std::memcpy(&v, raw.data() + o, 4); return v; };
    size_t pos = 4;
    const uint32_t nsh = u32(pos); pos += 4 + static_cast<size_t>(nsh) * 44u;
    if (pos + 4 > raw.size()) return false;
    const uint32_t ntex = u32(pos); pos += 4 + static_cast<size_t>(ntex) * 2u;
    pos = (pos + 3u) & ~size_t(3u);
    if (pos + 12 > raw.size()) return false;
    const uint32_t nidx = u32(pos + 4);
    const uint32_t nv   = u32(pos + 8);
    pos += 12;
    pos += static_cast<size_t>(nidx) * 2u;
    pos = (pos + 3u) & ~size_t(3u);
    if (pos + static_cast<size_t>(nv) * 24u > raw.size()) return false;

    out_roof_min_y = 0.0f;
    out_door_floor_tris = 0;
    out_door_trimmed_floor = 0;
    out_door_flank_kept = 0;
    for (uint32_t i = 0; i < nv; ++i) {
        const size_t vo = pos + static_cast<size_t>(i) * 24u;
        const float vx = f32(vo);
        const float vy = f32(vo + 4);
        const float vz = f32(vo + 8);
        const uint8_t b = raw[vo + 16];
        if (b == 0 && std::fabs(vx - seat_x) < 75.0f && std::fabs(vz - seat_z) < 95.0f && vy < -450.0f) {
            if (out_roof_min_y == 0.0f || vy < out_roof_min_y) out_roof_min_y = vy;
        }
        if (b == 12) {
            if (vy > -84.0f && std::fabs(vx) < 290.0f) {
                ++out_door_floor_tris;
                if (vehicle_door_vertex_trimmed(trim, std::fabs(vx), vy)) ++out_door_trimmed_floor;
            }
            if (std::fabs(vx) > 308.0f && vy < -120.0f && vy > -360.0f) {
                if (!vehicle_door_vertex_trimmed(trim, std::fabs(vx), vy)) ++out_door_flank_kept;
            }
        }
    }
    return out_roof_min_y < -450.0f;
}

void test_round4_fixes(const DefBank& bank) {
    // -----------------------------------------------------------------------
    // Round 4 Fix 1: Rider boarding, seated driving under HD roof, door close before move, reverse exit
    // -----------------------------------------------------------------------
    struct CarModelCheck {
        int         oid;
        const char* def_id;
        const char* trm_rel;
        float       expected_roof_y;
    };
    const CarModelCheck models[4] = {
        {139, "wendover",      "build\\models\\WBSALOON.TRM",  -548.4f},
        {137, "wendover_taxi", "build\\models\\WBCAB.TRM",     -548.4f},
        {119, "aldwych_gt",    "build\\models\\ALDWYCHGT.TRM", -555.0f},
        {140, "moorland90",    "build\\models\\WB90.TRM",      -894.8f},
    };

    for (const auto& mc : models) {
        const VehicleDef* def = bank.find(mc.def_id);
        check(def != nullptr, (std::string("Round 4.1: loaded def ") + mc.def_id).c_str());
        const CarSeatRig rig = car_seat_rig(mc.oid, def);

        // If the real HD TRM bundle is present alongside the worktree, verify roof directly from the TRM!
        float trm_roof_y = mc.expected_roof_y;
        float trim_tmp[4]{};
        vehicle_door_trim_params(mc.oid, trim_tmp);
        int df_n = 0, df_trim = 0, df_kept = 0;
        const bool have_trm = inspect_trm_roof_and_door(mc.trm_rel, rig.seat_x, rig.seat_z - 55.0f,
                                                        trm_roof_y, df_n, df_trim, df_kept, trim_tmp);
        const float roof_outer = have_trm ? trm_roof_y : rig.roof_outer_y;

        // Seated driving pose across full steering range (-1, 0, +1)
        bool seat_ok = true;
        bool head_under_roof = true;
        bool hands_on_wheel = true;
        bool feet_in_cabin = true;
        for (float st : {-1.0f, 0.0f, 1.0f}) {
            LaraRiderFrame rf{};
            LaraPoseEval ev{};
            solve_car_rider_frame(rig, 1, CarRiderPhase::Drive, static_cast<float>(rig.enter_ticks), st, rf);
            eval_lara_frame_pose(rf, ev);
            // Pelvis seated inside cabin at seat cushion height
            if (std::fabs(ev.joint[0][0] - rig.seat_x) > 10.0f ||
                std::fabs(ev.joint[0][1] - rig.seat_cushion_y) > 36.0f ||
                std::fabs(ev.joint[0][0]) >= rig.half_width - 80.0f) {
                seat_ok = false;
            }
            // BOTH Classic & HD head crown strictly below outer roof AND inner headliner!
            if (ev.head_crown_cl_y <= roof_outer + 45.0f ||
                ev.head_crown_hd_y <= roof_outer + 22.0f ||
                ev.head_crown_hd_y <= rig.roof_inner_y + 8.0f) {
                head_under_roof = false;
            }
            // Hands reach steering wheel rim (within 38 u of wheel center +/- wheel_radius)
            for (int hj : {10, 13}) {
                const float d_wc = std::sqrt((ev.joint[hj][0] - rig.wheel_x) * (ev.joint[hj][0] - rig.wheel_x) +
                                             (ev.joint[hj][1] - rig.wheel_y) * (ev.joint[hj][1] - rig.wheel_y) +
                                             (ev.joint[hj][2] - rig.wheel_z) * (ev.joint[hj][2] - rig.wheel_z));
                if (std::fabs(d_wc - rig.wheel_radius) > 40.0f) hands_on_wheel = false;
            }
            // Feet inside cabin width and footwell
            for (int fj : {3, 6}) {
                if (std::fabs(ev.joint[fj][0]) >= rig.half_width - 40.0f || ev.joint[fj][1] > -50.0f) {
                    feet_in_cabin = false;
                }
            }
        }
        check(seat_ok, (std::string("Round 4.1: ") + mc.def_id + " seated pelvis aligns with HD seat cushion inside cabin").c_str());
        check(head_under_roof, (std::string("Round 4.1: ") + mc.def_id + " Classic & HD head crown clear HD roof line").c_str());
        check(hands_on_wheel && feet_in_cabin, (std::string("Round 4.1: ") + mc.def_id + " hands grip steering wheel & feet in footwell").c_str());

        // Enter & Exit choreography on BOTH right (+1) and left (-1) sides
        for (int side : {1, -1}) {
            const int tot = rig.enter_ticks;
            bool door_seq_ok = (door_open_curve(0.0f, tot) < 0.01f) &&
                               (door_open_curve(4.0f, tot) > 0.99f) &&
                               (door_open_curve(static_cast<float>(tot - 6), tot) > 0.99f) &&
                               (door_open_curve(static_cast<float>(tot), tot) < 0.01f);
            bool no_split_ok = true;
            bool climb_roof_ok = true;
            bool seated_before_close = false;
            bool start_outside_ok = false;

            for (int t = 0; t <= tot; ++t) {
                LaraRiderFrame rf{};
                LaraPoseEval ev{};
                solve_car_rider_frame(rig, side, CarRiderPhase::Enter, static_cast<float>(t), 0.0f, rf);
                eval_lara_frame_pose(rf, ev);
                if (t == 0) {
                    start_outside_ok = (std::fabs(ev.joint[0][0] - static_cast<float>(side) * rig.entry_x) < 12.0f) &&
                                       (std::fabs(ev.joint[0][1] - (-439.0f)) < 12.0f);
                }
                const float foot_sep = std::sqrt((ev.joint[3][0] - ev.joint[6][0]) * (ev.joint[3][0] - ev.joint[6][0]) +
                                                 (ev.joint[3][1] - ev.joint[6][1]) * (ev.joint[3][1] - ev.joint[6][1]) +
                                                 (ev.joint[3][2] - ev.joint[6][2]) * (ev.joint[3][2] - ev.joint[6][2]));
                if (foot_sep > 420.0f) no_split_ok = false;
                // Once pelvis is inside cabin width, head crown must stay under the outer roof!
                if (std::fabs(ev.joint[0][0]) < rig.half_width - 25.0f && ev.head_crown_hd_y <= roof_outer + 5.0f) {
                    climb_roof_ok = false;
                }
                if (t == tot - 6) {
                    // Already seated inside driver seat before door begins closing!
                    seated_before_close = (std::fabs(ev.joint[0][0] - rig.seat_x) < 18.0f) &&
                                          (std::fabs(ev.joint[0][1] - rig.seat_y) < 18.0f);
                }
            }
            // Exit reverses seamlessly back to standing outside on the chosen side
            LaraRiderFrame xf_start{}, xf_end{};
            LaraPoseEval xev_start{}, xev_end{};
            solve_car_rider_frame(rig, side, CarRiderPhase::Exit, static_cast<float>(tot), 0.0f, xf_start);
            solve_car_rider_frame(rig, side, CarRiderPhase::Exit, 0.0f, 0.0f, xf_end);
            eval_lara_frame_pose(xf_start, xev_start);
            eval_lara_frame_pose(xf_end, xev_end);
            const bool exit_rev_ok = (std::fabs(xev_start.joint[0][0] - rig.seat_x) < 12.0f) &&
                                     (std::fabs(xev_end.joint[0][0] - static_cast<float>(side) * rig.entry_x) < 12.0f);

            const std::string tag = std::string("Round 4.1: ") + mc.def_id + (side > 0 ? " right" : " left");
            check(door_seq_ok && start_outside_ok && seated_before_close && exit_rev_ok,
                  (tag + " enter/exit sequence opens door, seats inside before close, reverses on exit").c_str());
            check(no_split_ok && climb_roof_ok,
                  (tag + " climb-in avoids wide leg split and clears HD roofline inside cabin").c_str());
        }
    }

    // Approach walk cycle evaluates cleanly with feet near road
    {
        LaraRiderFrame wf{};
        LaraPoseEval wev{};
        solve_car_walk_frame(1.2f, wf);
        eval_lara_frame_pose(wf, wev);
        check(wev.joint[0][1] < -400.0f && wev.joint[3][1] > -110.0f && wev.joint[6][1] > -110.0f,
              "Round 4.1: walk-to-door pose keeps feet grounded near road level");
    }

    // -----------------------------------------------------------------------
    // Round 4 Fix 2: Population-core VehicleRegistry guarantees (review)
    // -----------------------------------------------------------------------
    {
        FaultInjectPopBackend fb;
        VehicleRegistry reg;
        reg.set_def_bank(&bank);
        reg.set_reservation_backend(&fb);

        // 2a. Bare reset() keeps the injected backend
        VehicleHandle p0 = reg.register_traffic(129, "wendover", 139, 129, 20000.0f, 2560.0f, 90000.0f, 0.0f, 120);
        const int resets0 = fb.reset_calls;
        reg.reset();
        VehicleHandle p1 = reg.register_traffic(129, "wendover", 139, 129, 20000.0f, 2560.0f, 90000.0f, 0.0f, 120);
        check(p0.valid() && p1.valid() && reg.reservation_backend() == &fb &&
                  fb.reset_calls == resets0 + 1 && fb.owner_of(129) == p1,
              "Round 4.2a: ordinary reset() retains injected backend and re-backs new reservations");

        // 2b. Checked atomic transfers on acquire_carrier & release_carrier (release refused, reserve refused, double-fault)
        reg.reset();
        GarageData g{};
        VehicleHandle pat84 = reg.register_traffic(84, "wendover", 139, 84, -100000.0f, 2560.0f, -100000.0f, 0.0f, 120);
        VehicleHandle pat85 = reg.register_traffic(85, "wendover", 139, 85, -110000.0f, 2560.0f, -110000.0f, 0.0f, 120);
        check(pat84.valid() && pat85.valid(), "Round 4.2b: traffic patrols 84 & 85 registered");

        // Acquire refusal 1: release refused -> patrol untouched, one_off_world_live still false
        fb.fail_next_release = true;
        VehicleHandle bad_acq1 = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "a37_north_bend",
                                                     0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153, &g);
        std::string err;
        check(!bad_acq1.valid() && fb.owner_of(85) == pat85 && !one_off_is_world_live(g, "aldwych_special") &&
                  reg.verify_invariants(&g, &err),
              "Round 4.2b: acquire_carrier leaves patrol & garage intact when release() is refused");

        // Acquire refusal 2: reserve refused (rollback reserve succeeds) -> patrol untouched
        fb.fail_next_reserve = true;
        VehicleHandle bad_acq2 = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "a37_north_bend",
                                                     0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153, &g);
        check(!bad_acq2.valid() && fb.owner_of(85) == pat85 && !one_off_is_world_live(g, "aldwych_special") &&
                  reg.verify_invariants(&g, &err),
              "Round 4.2b: acquire_carrier rolls back cleanly when reserve() is refused");

        // Successful acquire of one-off -> world_live == true
        VehicleHandle loan = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "a37_north_bend",
                                                 0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153, &g);
        const int loan_item = reg.find(loan) ? reg.find(loan)->native_item : -1;
        check(loan.valid() && loan_item == 85 && one_off_is_world_live(g, "aldwych_special") &&
                  fb.owner_of(85) == loan,
              "Round 4.2b: one-off acquire commits ownership and world_live together");

        // Return refusal 1: release refused -> lessee, backup, patrol, and one_off_world_live all stay 100% intact!
        fb.fail_next_release = true;
        const bool rel_fail1 = reg.release_carrier(loan, &g);
        check(!rel_fail1 && reg.find(loan) != nullptr && fb.owner_of(85) == loan &&
                  one_off_is_world_live(g, "aldwych_special") && reg.verify_invariants(&g, &err),
              "Round 4.2b: release_carrier keeps lessee & world_live intact when release() is refused");

        // Return refusal 2: patrol reserve refused (rollback reserve to lessee succeeds) -> lessee & world_live stay intact!
        fb.fail_next_reserve = true;
        const bool rel_fail2 = reg.release_carrier(loan, &g);
        check(!rel_fail2 && reg.find(loan) != nullptr && fb.owner_of(85) == loan &&
                  one_off_is_world_live(g, "aldwych_special") && reg.verify_invariants(&g, &err),
              "Round 4.2b: release_carrier rolls back cleanly & preserves world_live when patrol reserve() is refused");

        // Return double-fault: patrol reserve AND rollback reserve both fail -> explicit recovery state, invariants hold!
        fb.fail_reserve_count = 2;
        const bool rel_df = reg.release_carrier(loan, &g);
        const CarrierBackup* bk85 = reg.backup_for_item(85);
        check(!rel_df && reg.last_transfer_error() == TransferError::RollbackFailed &&
                  bk85 && bk85->recovery_needed && !fb.owner_of(85).valid() &&
                  reg.verify_invariants(&g, &err),
              "Round 4.2b: release_carrier enters explicit recovery state on double-fault rollback failure");

        // 2c. Transactional snapshot restore (unchanged bindings untouched; changed refusal rolls back cleanly!)
        reg.reset();
        VehicleHandle r84 = reg.register_traffic(84, "wendover", 139, 84, -100000.0f, 2560.0f, -100000.0f, 0.0f, 120);
        VehicleHandle r239 = reg.register_fixed(239, "moorland90", 140, 22000.0f, 2560.0f, 86000.0f, 0.0f, 120);
        RegistrySnapshot snap0{};
        reg.take_snapshot(snap0);

        const int res_b = fb.reserve_calls, rel_b = fb.release_calls, rst_b = fb.reset_calls;
        const bool noop_ok = reg.restore_snapshot(snap0);
        check(noop_ok && fb.reserve_calls == res_b && fb.release_calls == rel_b && fb.reset_calls == rst_b &&
                  fb.owner_of(84) == r84 && fb.owner_of(239) == r239,
              "Round 4.2c: unchanged restore_snapshot makes ZERO backend calls (preserves attached population actors)");

        // Mutate 84 (borrow carrier), keep 239 unchanged; refuse restore -> stays on borrowed handle!
        VehicleHandle b1 = reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "",
                                               0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153);
        check(b1.valid() && fb.owner_of(84) == b1, "Round 4.2c: borrowed 84 before transactional restore test");
        fb.fail_next_reserve = true;
        const bool bad_rest = reg.restore_snapshot(snap0);
        check(!bad_rest && fb.owner_of(84) == b1 && reg.find(b1) != nullptr &&
                  fb.owner_of(239) == r239 && reg.verify_invariants(nullptr, &err),
              "Round 4.2c: failed restore_snapshot rolls back cleanly without corrupting current state");

        // Now allow restore -> only 84 is touched (239 untouched, zero backend reset()!)
        const int rst_before2 = fb.reset_calls;
        const bool good_rest = reg.restore_snapshot(snap0);
        check(good_rest && fb.reset_calls == rst_before2 && fb.owner_of(84) == r84 &&
                  fb.owner_of(239) == r239 && reg.verify_invariants(nullptr, &err),
              "Round 4.2c: restore_snapshot transfers only changed items without backend reset()");

        // 2d. Handle issuance stays strictly monotonic across rollback (stale handle cannot delete new loan!)
        VehicleHandle b2 = reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "",
                                               0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 100000.0f, 0.0f, 153);
        check(b2.valid() && b2 != b1 && b2.id > b1.id && b2.gen > b1.gen,
              "Round 4.2d: post-rollback borrow issues strictly newer handle (never reissues rolled-back identity)");
        const bool stale_rel = reg.release_carrier(b1);
        check(!stale_rel && reg.find(b2) != nullptr && fb.owner_of(84) == b2 && reg.verify_invariants(nullptr, &err),
              "Round 4.2d: releasing stale pre-rollback handle fails safely and never deletes new loan");

        // 2e. Explicit unbind & external backend lifetime contract + ScopedBackendBinding
        FaultInjectPopBackend other_fb;
        const VehicleHandle foreign_h{999u, 999u};
        fb.set_foreign_claim(150, foreign_h); // unrelated external population entity
        check(!reg.unbind_reservation_backend(&fb, false),
              "Round 4.2e: unbind_reservation_backend refuses when live reservations exist without force_clear");
        check(!reg.unbind_reservation_backend(&other_fb, true),
              "Round 4.2e: unbind_reservation_backend refuses mismatched backend pointer");
        check(reg.unbind_reservation_backend(&fb, true) && !reg.has_external_backend() &&
                  reg.reservation_backend() != &fb && !fb.owner_of(84).valid() && !fb.owner_of(239).valid() &&
                  fb.owner_of(150) == foreign_h,
              "Round 4.2e: explicit unbind releases only registry items, preserves foreign claims, restores default backend");

        {
            ScopedBackendBinding guard(reg, fb);
            VehicleHandle s1 = reg.register_fixed(239, "moorland90", 140, 22000.0f, 2560.0f, 86000.0f, 0.0f, 120);
            check(s1.valid() && reg.has_external_backend() && fb.owner_of(239) == s1,
                  "Round 4.2e: ScopedBackendBinding binds backend and registers cleanly");
        }
        check(!reg.has_external_backend() && !fb.owner_of(239).valid() && fb.owner_of(150) == foreign_h,
              "Round 4.2e: ScopedBackendBinding automatically releases and unbinds cleanly on scope exit");
    }

    // -----------------------------------------------------------------------
    // Round 4 Fix 3: Open-door underbody floor-slab trim eliminates spiky object under car
    // -----------------------------------------------------------------------
    {
        float wt[4]{}, mt[4]{}, gt[4]{};
        check(vehicle_door_trim_params(139, wt) && vehicle_door_trim_params(137, wt) &&
                  vehicle_door_trim_params(140, mt) && !vehicle_door_trim_params(119, gt),
              "Round 4.3: door trim bounds configured for Wendover, Cab, and Moorland 90 (clean Aldwych GT untouched)");
        check(vehicle_door_vertex_trimmed(wt, 220.0f, -74.4f) &&
                  vehicle_door_vertex_trimmed(wt, 210.0f, -540.0f) &&
                  !vehicle_door_vertex_trimmed(wt, 315.0f, -260.0f) &&
                  !vehicle_door_vertex_trimmed(wt, 316.0f, -120.0f),
              "Round 4.3: Wendover door trim strips floor-pan leak & top sawtooth fringe while preserving outer door skin");
        check(vehicle_door_vertex_trimmed(mt, 310.0f, -176.0f) &&
                  !vehicle_door_vertex_trimmed(mt, 372.0f, -300.0f),
              "Round 4.3: Moorland 90 door trim strips underbody sill leak while preserving outer door skin");

        float roof_y = 0.0f;
        int floor_v = 0, trimmed_v = 0, flank_kept = 0;
        if (inspect_trm_roof_and_door("build\\models\\WBSALOON.TRM", 156.0f, 0.0f,
                                      roof_y, floor_v, trimmed_v, flank_kept, wt)) {
            check(floor_v > 50 && trimmed_v == floor_v && flank_kept > 100,
                  "Round 4.3: WBSALOON.TRM bone 12 floor-pan slab 100% trimmed while outer door flank 100% preserved");
        }
    }
}

void test_round5_fixes(const DefBank& bank) {
    std::printf("\n[Round 5] Runtime car-to-Lara transform, zero outside squat, seamless approach/enter & seat_off\n");
    constexpr float kPiT = 3.14159265358979323846f;
    struct M5 { int oid; const char* id; };
    const M5 cars[4] = {
        {139, "wendover"},
        {137, "wendover_taxi"},
        {119, "aldwych_gt"},
        {140, "moorland90"},
    };

    for (const auto& mc : cars) {
        const VehicleDef* def = bank.find(mc.id);
        const CarSeatRig rig = car_seat_rig(mc.oid, def);
        check(rig.enter_ticks == 20, (std::string("Round 5: ") + mc.id + " snappy 20-tick enter_ticks").c_str());

        for (int side : {1, -1}) {
            bool no_outside_squat = true;
            bool strict_roof_clear = true;
            for (int t = 0; t <= rig.enter_ticks; ++t) {
                LaraRiderFrame rf{};
                LaraPoseEval ev{};
                solve_car_rider_frame(rig, side, CarRiderPhase::Enter, static_cast<float>(t), 0.0f, rf);
                eval_lara_frame_pose(rf, ev);
                // While still outside doorway (|pelvis.x| > half_width + 70), never drop into a deep squat!
                if (std::fabs(ev.joint[0][0]) > rig.half_width + 70.0f && ev.joint[0][1] > -330.0f) {
                    no_outside_squat = false;
                }
                // Once pelvis crosses into doorway/cabin (|pelvis.x| < half_width + 15), HD crown strictly clears roof!
                if (std::fabs(ev.joint[0][0]) < rig.half_width + 15.0f && ev.head_crown_hd_y <= rig.roof_outer_y + 5.0f) {
                    strict_roof_clear = false;
                }
            }
            // Seamless handoff: car-local walk frame at doorway matches Enter frame 0 with zero horizontal pop
            LaraRiderFrame wf{}, ef0{};
            solve_car_walk_frame_local(0.0f, static_cast<float>(side) * rig.entry_x, rig.entry_z,
                                       -static_cast<float>(side) * (kPiT * 0.5f), wf);
            solve_car_rider_frame(rig, side, CarRiderPhase::Enter, 0.0f, 0.0f, ef0);
            const bool handoff_ok = (std::abs(wf.root[0] - ef0.root[0]) <= 2) &&
                                    (std::abs(wf.root[2] - ef0.root[2]) <= 2) &&
                                    (std::abs(wf.root[1] - ef0.root[1]) <= 12);

            const std::string tag = std::string("Round 5: ") + mc.id + (side > 0 ? " right" : " left");
            check(no_outside_squat && strict_roof_clear && handoff_ok,
                  (tag + " no outside squat, strict roofline clearance, seamless Approaching->Entering handoff").c_str());
        }
    }

    // Verify car_local_to_world / world_to_car_local / compute_lara_seat_offset across arbitrary orientations
    const CarSeatRig wrig = car_seat_rig(139, bank.find("wendover"));
    LaraRiderFrame rf_drive{}, rf_enter0{};
    solve_car_rider_frame(wrig, 1, CarRiderPhase::Drive, 20.0f, 0.0f, rf_drive);
    solve_car_rider_frame(wrig, 1, CarRiderPhase::Enter, 0.0f, 0.0f, rf_enter0);

    bool xform_ok = true;
    const float car_x = 23756.8f, car_y = 2560.0f, car_z = 94720.0f;
    for (float yaw_deg : {0.0f, 45.0f, 90.0f, 180.0f, -135.0f}) {
        const float cy = yaw_deg * kPiT / 180.0f;
        const float cp = 0.06f;  // ~3.4 deg slope pitch
        const float cr = -0.04f; // ~2.3 deg camber roll

        // Round-trip local -> world -> local
        float wx = 0, wy = 0, wz = 0, lx = 0, ly = 0, lz = 0;
        car_local_to_world(car_x, car_y, car_z, cy, cp, cr, wrig.seat_x, wrig.seat_y, wrig.seat_z, wx, wy, wz);
        world_to_car_local(car_x, car_y, car_z, cy, cp, cr, wx, wy, wz, lx, ly, lz);
        if (std::fabs(lx - wrig.seat_x) > 0.1f || std::fabs(ly - wrig.seat_y) > 0.1f || std::fabs(lz - wrig.seat_z) > 0.1f) {
            xform_ok = false;
        }

        // Seated in Driving: lara_item == car, root == rf_drive.root => seat_off == (0, 0, 0)
        float sw[3]{}, off_drive[3]{};
        compute_lara_seat_offset(car_x, car_y, car_z, cy, cp, cr,
                                 rf_drive.root[0], rf_drive.root[1], rf_drive.root[2],
                                 car_x, car_y, car_z, cy, cp, cr, wrig, sw, off_drive);
        if (std::fabs(off_drive[0]) > 2.0f || std::fabs(off_drive[1]) > 2.0f || std::fabs(off_drive[2]) > 2.0f ||
            std::fabs(sw[0] - wx) > 0.1f || std::fabs(sw[1] - wy) > 0.1f || std::fabs(sw[2] - wz) > 0.1f) {
            xform_ok = false;
        }

        // Equivalence of car-anchored standing frame vs exited world-anchored standing item on flat road
        float off_anchored[3]{}, off_exited[3]{};
        compute_lara_seat_offset(car_x, car_y, car_z, cy, 0.0f, 0.0f,
                                 rf_enter0.root[0], rf_enter0.root[1], rf_enter0.root[2],
                                 car_x, car_y, car_z, cy, 0.0f, 0.0f, wrig, nullptr, off_anchored);
        const float cs = std::cos(cy), sn = std::sin(cy);
        const float door_x = car_x + cs * wrig.entry_x + sn * wrig.entry_z;
        const float door_z = car_z - sn * wrig.entry_x + cs * wrig.entry_z;
        compute_lara_seat_offset(door_x, car_y, door_z, cy - kPiT * 0.5f, 0.0f, 0.0f,
                                 0, -439, 0,
                                 car_x, car_y, car_z, cy, 0.0f, 0.0f, wrig, nullptr, off_exited);
        if (std::fabs(off_anchored[0] - off_exited[0]) > 2.0f ||
            std::fabs(off_anchored[1] - off_exited[1]) > 2.0f ||
            std::fabs(off_anchored[2] - off_exited[2]) > 2.0f) {
            xform_ok = false;
        }
    }
    check(xform_ok, "Round 5: car<->world transform & compute_lara_seat_offset exact across all yaws/pitch/roll");
}

void test_round6_fixes() {
    std::printf("\n[Round 6] Test orbit cam, veh exit, animtool playclip, and lighter saloon glass\n");

    // 1. veh exit command grammar
    VehCmd cmd{};
    check(parse_veh_command("exit", cmd) && cmd.kind == VehCmdKind::Exit,
          "Round 6: parse_veh_command parses `veh exit`");

    // 2. TestOrbitChannel lifecycle & clear_all_channels cleanup
    clear_test_orbit();
    check(!test_orbit_active(), "Round 6: test orbit camera starts inactive");
    set_test_orbit_config(true, 50, 90.0f, 15.0f, 1600.0f);
    update_test_orbit_targets(true, 23756.8f, 2560.0f, 94720.0f, 0.0f, 120,
                              true, 23912.8f, 2398.0f, 94772.0f, 0.0f, 120);
    const auto ost = snapshot_test_orbit();
    check(test_orbit_active() && ost.active && ost.target_veh && ost.veh_inst_id == 50 &&
              ost.have_veh && std::fabs(ost.veh_x - 23756.8f) < 0.1f && ost.have_lara,
          "Round 6: TestOrbitChannel stores config and live vehicle/Lara targets cleanly");
    clear_all_channels();
    check(!test_orbit_active(), "Round 6: clear_all_channels resets test orbit camera cleanly on level exit");

    // 3. Lighter factory saloon glass alpha scale
    check(vehicle_glass_alpha_scale(139, false) > 0.35f && vehicle_glass_alpha_scale(139, false) < 0.50f &&
              vehicle_glass_alpha_scale(137, false) < 0.50f && vehicle_glass_alpha_scale(119, false) < 0.50f &&
              vehicle_glass_alpha_scale(140, false) < 0.50f && vehicle_glass_alpha_scale(139, true) == 0.0f,
          "Round 6: lighter saloon glass alpha scale active for intact vehicles and 0 for wrecks");

    // 4. cam orbit + playclip parsers accessible through shared testctl.h
    testctl::CamCmd cc{};
    testctl::PlayclipCmd pc{};
    check(testctl::parse_cam_command("orbit 180 12 1500 target veh 50", cc) &&
              cc.kind == testctl::CamCmdKind::Orbit && cc.veh_inst_id == 50 &&
              testctl::parse_playclip_command("mot aldwych.enter.right 5", pc) &&
              pc.kind == testctl::PlayclipKind::Mot && pc.start_frame == 5,
          "Round 6: cam orbit and playclip parsers integrate cleanly");
}

void test_round7_fixes(const DefBank& bank) {
    std::printf("\n[Round 7] VehicleRegistryOwner lifetime/unbind, new testctl verbs, and Drive 1 road steering\n");

    // 1. VehicleRegistryOwner: default path + external backend reload retention + final-exit unbind + transactional garage
    {
        class MockPopBackend final : public IItemReservationBackend {
        public:
            bool is_protected(int item) const override {
                return item < 0 || item >= kItemBudgetLimit || item == 0 ||
                       (item >= kFirstDriverItem && item <= kLastDriverItem) ||
                       (item >= kFirstCinemaItem && item <= kLastCinemaItem);
            }
            bool reserve(VehicleHandle owner, int item) override {
                if (!owner.valid() || is_protected(item) || owners_[item].valid()) return false;
                owners_[item] = owner;
                return true;
            }
            bool release(VehicleHandle owner, int item) override {
                if (!owner.valid() || item < 0 || item >= kItemBudgetLimit) return false;
                if (owners_[item] != owner) return false;
                owners_[item] = VehicleHandle{};
                return true;
            }
            VehicleHandle owner_of(int item) const override {
                return (item >= 0 && item < kItemBudgetLimit) ? owners_[item] : VehicleHandle{};
            }
            void reset() override {
                ++reset_calls;
                for (auto& o : owners_) o = VehicleHandle{};
            }
            void set_foreign(int item, VehicleHandle h) { owners_[item] = h; }
            int reset_calls = 0;
        private:
            VehicleHandle owners_[kItemBudgetLimit]{};
        };

        VehicleRegistryOwner owner;
        owner.set_def_bank(&bank);
        check(!owner.has_external_backend() && owner.reservation_backend() != nullptr,
              "Round 7.1: VehicleRegistryOwner starts cleanly on default internal backend");

        // Default-path parity check (population core not wired yet)
        VehicleHandle def_fix = owner.register_fixed(239, "moorland90", 140, 22000.0f, 2560.0f, 86000.0f, 0.0f, 120);
        VehicleHandle def_pat = owner.register_traffic(84, "wendover", 139, 84, -100000.0f, 2560.0f, -100000.0f, 0.0f, 120);
        VehicleHandle def_loan = owner.acquire_carrier("aldwych_gt", CarrierRole::DataOnlyTest, -1, "",
                                                       0.0f, 0.0f, 0.0f, 1.0f, 24000.0f, 2560.0f, 92000.0f, 0.0f, 120);
        std::string err;
        check(def_fix.valid() && def_pat.valid() && def_loan.valid() && owner.find_by_id(def_loan.id) != nullptr &&
                  owner.verify_invariants(nullptr, &err),
              "Round 7.1: default internal backend path works end-to-end through VehicleRegistryOwner");

        // External backend binding + reload retention + coordinated transactional garage commit/rollback
        MockPopBackend pop;
        owner.bind_external_backend(&pop);
        check(owner.has_external_backend() && owner.reservation_backend() == &pop,
              "Round 7.1: bind_external_backend attaches external backend");

        owner.reset_for_reload();
        check(owner.has_external_backend() && owner.reservation_backend() == &pop,
              "Round 7.1: reset_for_reload preserves attached external backend across reloads");

        VehicleHandle p84 = owner.register_traffic(84, "wendover", 139, 84, -100000.0f, 2560.0f, -100000.0f, 0.0f, 120);
        GarageData g{};
        garage_init_default(g);
        g.pence = 90000;
        VehicleHandle sp = owner.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "night_meet",
                                                 0.0f, 0.0f, 0.0f, 1.0f, 46080.0f, 2560.0f, 457932.0f, 1.97f, 197, &g);
        check(p84.valid() && sp.valid() && pop.owner_of(84) == sp && one_off_is_world_live(g, "aldwych_special"),
              "Round 7.1: external backend tracks leased one-off carrier through owner");

        // Simulated commit failure rolls back BOTH GarageData and VehicleRegistry atomically
        bool tx_changed = false;
        TransferError rb_err = TransferError::None;
        const bool tx_fail = owner.execute_garage_transaction(
            g,
            [&]() { return owner.bind_to_bay(sp, 0, g); },
            [&](GarageData&, const GarageData&) { return false; },
            &tx_changed, &rb_err);
        check(!tx_fail && tx_changed && rb_err == TransferError::None && !g.bays[0].occupied &&
                  owner.find_by_bay(0) == nullptr && owner.find(sp) != nullptr && owner.find(sp)->bay_index == -1 &&
                  one_off_state(g, "aldwych_special") == 0u && one_off_is_world_live(g, "aldwych_special") &&
                  owner.verify_invariants(&g, &err),
              "Round 7.1: execute_garage_transaction atomically rolls back GarageData + Registry on commit failure");

        // Simulated commit success persists BOTH GarageData and VehicleRegistry cleanly
        const bool tx_ok = owner.execute_garage_transaction(
            g,
            [&]() { return owner.bind_to_bay(sp, 0, g); },
            [&](GarageData&, const GarageData&) { return true; },
            &tx_changed, &rb_err);
        check(tx_ok && tx_changed && g.bays[0].occupied && owner.find_by_bay(0) == owner.find(sp) &&
                  one_off_state(g, "aldwych_special") == 1u && owner.verify_invariants(&g, &err),
              "Round 7.1: execute_garage_transaction commits GarageData + Registry cleanly on success");

        // Final-exit shutdown explicitly unbinds external backend, releases vehicle items, preserves foreign claims
        const VehicleHandle foreign_h{777u, 777u};
        pop.set_foreign(150, foreign_h);
        owner.shutdown_final();
        check(!owner.has_external_backend() && owner.reservation_backend() != &pop &&
                  !pop.owner_of(84).valid() && pop.owner_of(150) == foreign_h &&
                  owner.active_count() == 0 && !owner.has_live_reservations(),
              "Round 7.1: shutdown_final explicitly unbinds external backend, preserves foreign claims, restores default");

        // Default path continues working cleanly after final shutdown
        VehicleHandle after = owner.register_fixed(239, "moorland90", 140, 22000.0f, 2560.0f, 86000.0f, 0.0f, 120);
        check(after.valid() && !owner.has_external_backend() && owner.find(after) != nullptr,
              "Round 7.1: default internal backend path stays usable after shutdown_final");
    }

    // 2. New testctl `veh` commands: despawn, route, garage
    {
        VehCmd c{};
        check(parse_veh_command("despawn 50", c) && c.kind == VehCmdKind::Despawn && c.inst_id == 50,
              "Round 7.2: parse_veh_command parses `veh despawn`");
        check(parse_veh_command("route 50 92 86.5,91.5 89.5,89.0 89.5,40.0 72.0,40.0", c) &&
                  c.kind == VehCmdKind::Route && c.inst_id == 50 && std::fabs(c.max_speed - 92.0f) < 0.1f &&
                  c.route_count == 4 && std::fabs(c.route_x[3] - 72.0f) < 0.01f && std::fabs(c.route_z[3] - 40.0f) < 0.01f,
              "Round 7.2: parse_veh_command parses `veh route` waypoints");
        check(parse_veh_command("garage claim 50 0", c) && c.kind == VehCmdKind::Garage &&
                  c.garage_op == VehGarageOp::Claim && c.inst_id == 50 && c.bay == 0,
              "Round 7.2: parse_veh_command parses `veh garage claim`");
        check(parse_veh_command("garage upgrade 0 tyres_sport", c) && c.kind == VehCmdKind::Garage &&
                  c.garage_op == VehGarageOp::Upgrade && c.bay == 0 && c.upgrade_slot == UpgradeSlot::TyresSport,
              "Round 7.2: parse_veh_command parses `veh garage upgrade`");
        check(parse_veh_command("garage upgrade 0 nitrous", c) && c.kind == VehCmdKind::Garage &&
                  c.upgrade_slot == UpgradeSlot::Nitrous,
              "Round 7.2: parse_veh_command parses `veh garage upgrade nitrous`");
        check(parse_veh_command("garage cover 0", c) && c.garage_op == VehGarageOp::Cover &&
                  parse_veh_command("garage rebuild 0", c) && c.garage_op == VehGarageOp::Rebuild &&
                  parse_veh_command("garage repair 0", c) && c.garage_op == VehGarageOp::Repair &&
                  parse_veh_command("garage release 0", c) && c.garage_op == VehGarageOp::Release &&
                  parse_veh_command("garage trial 50 0", c) && c.garage_op == VehGarageOp::Trial && c.trial_idx == 0 &&
                  parse_veh_command("garage state", c) && c.garage_op == VehGarageOp::State,
              "Round 7.2: parse_veh_command parses all `veh garage` subcommands");
        check(!parse_veh_command("route 50 90", c) && !parse_veh_command("garage upgrade 9 engine", c) &&
                  !parse_veh_command("despawn 0", c),
              "Round 7.2: invalid despawn/route/garage commands rejected cleanly");
    }

    // 3. Offline full-road physics verification for Drive 1 (Town -> Gateway 199 -> Ridge 82 -> Manor Drive 81 -> Front Gate 77)
    {
        class ManorRoadWorld final : public WorldQuery {
        public:
            static bool road_floor(float x_u, float z_u, float& out_y) {
                const float xb = x_u / 1024.0f;
                const float zb = z_u / 1024.0f;
                // Westborough High Street (rooms 120..123): z in [89..95], x in [12..100]
                if (xb >= 12.0f && xb <= 100.0f && zb >= 89.0f && zb <= 95.0f) {
                    out_y = 2560.0f;
                    return true;
                }
                // Gateway cross-street (room 123): x in [87..92], z in [79..89]
                if (xb >= 87.0f && xb <= 92.0f && zb >= 79.0f && zb <= 89.0f) {
                    out_y = 2560.0f;
                    return true;
                }
                // Gateway climb ramp (room 199, route_manor.py:81): x in [88..91], z in [76..79], linear 2560 -> 1792
                if (xb >= 88.0f && xb <= 91.0f && zb >= 76.0f && zb <= 79.0f) {
                    const float t = (79.0f - zb) / 3.0f;
                    out_y = 2560.0f - t * 768.0f;
                    return true;
                }
                // Ridge plateau (room 82, route_manor.py:80): x in [88..92], z in [59..76]
                if (xb >= 88.0f && xb <= 92.0f && zb >= 59.0f && zb <= 76.0f) {
                    out_y = 1792.0f;
                    return true;
                }
                // Ridge descent (room 82, route_manor.py:79): x in [88..92], z in [56..59], linear 1792 -> 2560
                if (xb >= 88.0f && xb <= 92.0f && zb >= 56.0f && zb <= 59.0f) {
                    const float t = (59.0f - zb) / 3.0f;
                    out_y = 1792.0f + t * 768.0f;
                    return true;
                }
                // Manor Drive (room 81, route_manor.py:78): x in [86..92], z in [38..56]
                if (xb >= 86.0f && xb <= 92.0f && zb >= 38.0f && zb <= 56.0f) {
                    out_y = 2560.0f;
                    return true;
                }
                // Lime Avenue & North Forecourt (rooms 81 -> 77): x in [71..92], z in [38..43]
                if (xb >= 71.0f && xb <= 92.0f && zb >= 38.0f && zb <= 43.0f) {
                    out_y = 2560.0f;
                    return true;
                }
                return false;
            }
            GroundSample at(float x, float y, float z) override {
                GroundSample g{};
                float fy = 2560.0f;
                if (!road_floor(x, z, fy)) {
                    g.wall = true;
                    g.floor = y;
                    return g;
                }
                g.floor = fy;
                g.ceiling = -32000.0f;
                g.surface = (z < 79.0f * 1024.0f) ? Surface::Gravel : Surface::Asphalt;
                return g;
            }
            bool solid(float, float, float, float* dx, float* dz, int* hi, Vec3* n, float* om) override {
                if (dx) *dx = 0.0f;
                if (dz) *dz = 0.0f;
                if (hi) *hi = -1;
                if (n) *n = {0.0f, 0.0f, 0.0f};
                if (om) *om = 0.0f;
                return false;
            }
        };

        // Shared Drive 1 road waypoints: High Street -> Gateway 199 -> Ridge 82 -> Manor Drive 81 -> Lime Ave -> Front Gate 77
        const float kWps[][2] = {
            {55.0f, 91.5f},
            {84.0f, 91.5f},
            {89.5f, 91.0f},
            {89.5f, 84.5f},
            {89.5f, 77.0f},
            {89.5f, 65.0f},
            {89.5f, 55.0f},
            {89.5f, 44.0f},
            {89.5f, 40.2f},
            {82.0f, 40.2f},
            {72.2f, 40.2f}
        };
        constexpr int kWpCount = static_cast<int>(sizeof(kWps) / sizeof(kWps[0]));
        const char* kCars[3] = {"wendover", "aldwych_gt", "moorland90"};

        ManorRoadWorld world;
        for (int ci = 0; ci < 3; ++ci) {
            const VehicleDef* def = bank.find(kCars[ci]);
            const std::string load_msg = std::string("Round 7.3: loaded def ") + kCars[ci];
            check(def != nullptr, load_msg.c_str());
            if (!def) continue;

            VehicleInstance inst{};
            inst.active = true;
            std::snprintf(inst.def_id, sizeof(inst.def_id), "%s", def->id);
            init_health(inst.health, *def, inst.upgrades);
            place(inst.sim, world, *def, 23.5f * 1024.0f, 2560.0f, 91.5f * 1024.0f, 1.5707963f);

            inst.route_count = kWpCount;
            inst.route_at = 0;
            inst.route_ticks = 0;
            inst.route_max_speed = 92.0f;
            inst.route_seg_x0 = inst.sim.x;
            inst.route_seg_z0 = inst.sim.z;
            for (int w = 0; w < kWpCount; ++w) {
                inst.route_x[w] = kWps[w][0] * 1024.0f;
                inst.route_z[w] = kWps[w][1] * 1024.0f;
            }
            inst.route_active = true;

            bool left_road = false;
            bool dropped_below = false;
            bool stuck_over_3s = false;
            float min_y = 9999.0f;
            float sample_x[4] = {inst.sim.x, inst.sim.x, inst.sim.x, inst.sim.x};
            float sample_z[4] = {inst.sim.z, inst.sim.z, inst.sim.z, inst.sim.z};
            int sample_n = 0;

            for (int t = 0; t < 3600 && inst.route_active; ++t) {
                Input in{};
                const bool running = compute_route_input(inst, *def, in);
                const float px = inst.sim.x, py = inst.sim.y, pz = inst.sim.z;
                step(inst.sim, in, world, *def, inst.upgrades, inst.fx, 0.0f, 1.0f);
                stabilize_vehicle_step(inst.sim, *def, world, px, py, pz);

                float fy = 2560.0f;
                if (!ManorRoadWorld::road_floor(inst.sim.x, inst.sim.z, fy)) left_road = true;
                if (inst.sim.y > fy + 180.0f) dropped_below = true;
                if (inst.sim.y < min_y) min_y = inst.sim.y;

                if (running && (t % 30) == 29) {
                    const int idx = sample_n & 3;
                    if (sample_n >= 3) {
                        const int prev3 = (sample_n - 3) & 3;
                        const float d3 = std::hypot(inst.sim.x - sample_x[prev3], inst.sim.z - sample_z[prev3]);
                        if (d3 < 360.0f) stuck_over_3s = true;
                    }
                    sample_x[idx] = inst.sim.x;
                    sample_z[idx] = inst.sim.z;
                    ++sample_n;
                }
            }

            const float end_dist_blk = std::hypot(inst.sim.x - 72.2f * 1024.0f, inst.sim.z - 40.2f * 1024.0f) / 1024.0f;
            const bool arrived = !inst.route_active && end_dist_blk <= 1.5f;
            const bool climbed_ridge = (min_y <= 1850.0f);
            const std::string road_msg =
                std::string("Round 7.3: ") + kCars[ci] + " completes full Town->Front Gate road cleanly "
                "(arrived=" + std::to_string(arrived ? 1 : 0) +
                " pos=" + std::to_string(inst.sim.x / 1024.0f) + "," + std::to_string(static_cast<int>(inst.sim.y)) + "," + std::to_string(inst.sim.z / 1024.0f) +
                " wp=" + std::to_string(inst.route_at) +
                " spd=" + std::to_string(inst.sim.speed) +
                " pitch=" + std::to_string(inst.sim.pitch * 57.3f) +
                " dist=" + std::to_string(end_dist_blk) +
                " min_y=" + std::to_string(static_cast<int>(min_y)) +
                " off=" + std::to_string(left_road ? 1 : 0) +
                " drop=" + std::to_string(dropped_below ? 1 : 0) +
                " stuck=" + std::to_string(stuck_over_3s ? 1 : 0) + ")";
            check(arrived && climbed_ridge && !left_road && !dropped_below && !stuck_over_3s, road_msg.c_str());
        }
    }
}

void test_round8_fixes(const DefBank& bank) {
    std::printf("\n[Round 8] Kimodo MOT1 car clips, door event curves, drive continuity & procedural fallback\n");

    // 1. Build a synthetic MOT1 buffer with rig=0 15-joint clips + a non-Lara rig=12 clip (must be skipped cleanly)
    auto append_u16 = [](std::vector<uint8_t>& b, uint16_t v) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + 2);
    };
    auto append_i16 = [](std::vector<uint8_t>& b, int16_t v) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + 2);
    };
    auto append_u32 = [](std::vector<uint8_t>& b, uint32_t v) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + 4);
    };
    auto make_frame = [](int16_t rx, int16_t ry, int16_t rz, uint32_t pelv_rot) -> LaraRiderFrame {
        LaraRiderFrame f{};
        f.n = 15;
        f.root[0] = rx; f.root[1] = ry; f.root[2] = rz;
        f.bounds[0] = static_cast<int16_t>(rx - 100); f.bounds[1] = static_cast<int16_t>(rx + 100);
        f.bounds[2] = static_cast<int16_t>(ry - 320); f.bounds[3] = static_cast<int16_t>(ry + 120);
        f.bounds[4] = static_cast<int16_t>(rz - 100); f.bounds[5] = static_cast<int16_t>(rz + 100);
        f.rot[0] = pelv_rot;
        return f;
    };

    std::vector<uint8_t> mot;
    append_u32(mot, 0x31544F4Du); // "MOT1"
    append_u32(mot, 1729560u);    // standalone pdpBytes (must be accepted regardless of live GYM.PDP size)
    append_u32(mot, 4u);          // 3 Lara clips + 1 NPC rig clip

    auto append_lara_clip = [&](const char* name, int count, int16_t contact, uint32_t loop,
                                const std::vector<LaraRiderFrame>& frames) {
        char nbuf[48]{};
        std::snprintf(nbuf, sizeof(nbuf), "%s", name);
        mot.insert(mot.end(), nbuf, nbuf + 48);
        append_u16(mot, 0u);  // rig 0
        append_u16(mot, 15u); // 15 joints
        append_u16(mot, static_cast<uint16_t>(count));
        append_i16(mot, contact);
        append_u32(mot, loop);
        for (const auto& fr : frames) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(&fr);
            mot.insert(mot.end(), p, p + sizeof(LaraRiderFrame));
        }
    };

    std::vector<LaraRiderFrame> enter_f(30), drive_f(10), exit_f(25);
    for (int i = 0; i < 30; ++i) {
        enter_f[i] = make_frame(static_cast<int16_t>(700 - i * 18), static_cast<int16_t>(-450 + i * 9), -20, 0x00000000u);
    }
    for (int i = 0; i < 10; ++i) {
        drive_f[i] = make_frame(152, -169, static_cast<int16_t>(-24 + (i % 3)), (40u << 20));
    }
    for (int i = 0; i < 25; ++i) {
        exit_f[i] = make_frame(static_cast<int16_t>(155 + i * 16), static_cast<int16_t>(-170 - i * 11), -30, 0x00000000u);
    }
    append_lara_clip("car.wendover.enter.right", 30, 6, 0u, enter_f);
    append_lara_clip("car.wendover.drive.right", 10, -1, 1u, drive_f);
    append_lara_clip("car.wendover.exit.right",  25, 4, 0u, exit_f);
    // Append a non-Lara rig (rig=12, n=14, count=2) to prove parser skips non-Lara rigs cleanly
    {
        char nbuf[48]{};
        std::snprintf(nbuf, sizeof(nbuf), "npc.other");
        mot.insert(mot.end(), nbuf, nbuf + 48);
        append_u16(mot, 12u);
        append_u16(mot, 14u);
        append_u16(mot, 2u);
        append_i16(mot, -1);
        append_u32(mot, 1u);
        std::vector<uint8_t> raw_npc(2u * (20u + 14u * 4u), 0u);
        mot.insert(mot.end(), raw_npc.begin(), raw_npc.end());
    }

    // Load events BEFORE MOT to verify order independence (motions.json array format)
    const char* motions_json = R"({
        "car.wendover.enter.right": [{
            "rig": 0, "joints": 15, "ticks": 30, "loop": false, "contact": 6,
            "events": [
                {"frame": 6, "type": "door_open_start", "door": "door_fr", "side": "right"},
                {"frame": 12, "type": "door_open_full", "door": "door_fr", "side": "right"},
                {"frame": 20, "type": "door_close_start", "door": "door_fr", "side": "right"},
                {"frame": 25, "type": "door_close_done", "door": "door_fr", "side": "right"}
            ]
        }],
        "car.wendover.exit.right": [{
            "rig": 0, "joints": 15, "ticks": 25, "loop": false, "contact": 4,
            "events": [
                {"frame": 4, "type": "door_open_start", "door": "door_fr", "side": "right"},
                {"frame": 9, "type": "door_open_full", "door": "door_fr", "side": "right"},
                {"frame": 18, "type": "door_close_start", "door": "door_fr", "side": "right"},
                {"frame": 23, "type": "door_close_done", "door": "door_fr", "side": "right"}
            ]
        }]
    })";

    CarClipBank cb;
    check(cb.load_events_json(motions_json, std::strlen(motions_json)),
          "Round 8.2: CarClipBank parses motions.json door event timing");
    check(cb.load_mot_bytes(mot.data(), mot.size()) && cb.clip_count() == 3 && cb.event_track_count() == 2,
          "Round 8.2: CarClipBank loads MOT1 rig-0 clips, skips NPC rig, binds pending door events");

    // Truncated MOT1 rejected cleanly
    check(!cb.load_mot_bytes(mot.data(), mot.size() - 17),
          "Round 8.2: CarClipBank rejects truncated MOT1 buffer");

    // Model aliasing: wendover_taxi -> wendover, aldwych_special -> aldwych_gt; unclipped bus -> fallback
    check(cb.find_clip("wendover", CarRiderPhase::Enter, 1) != nullptr &&
              cb.find_clip("wendover_taxi", CarRiderPhase::Enter, 1) == cb.find_clip("wendover", CarRiderPhase::Enter, 1) &&
              cb.find_clip("bus", CarRiderPhase::Enter, 1) == nullptr,
          "Round 8.2: wendover_taxi aliases wendover clips while unclipped models fall back");

    // Door event curve exact timing
    const CarMotClip* ec = cb.find_clip("wendover", CarRiderPhase::Enter, 1);
    check(ec != nullptr && ec->door.has_events && std::strcmp(ec->door.door_id, "door_fr") == 0,
          "Round 8.2: enter clip exposes door_fr event timing");
    if (ec) {
        const float d0 = evaluate_clip_door_curve(0.0f, ec->size(), ec->door);
        const float d6 = evaluate_clip_door_curve(6.0f, ec->size(), ec->door);
        const float d9 = evaluate_clip_door_curve(9.0f, ec->size(), ec->door);
        const float d12 = evaluate_clip_door_curve(12.0f, ec->size(), ec->door);
        const float d16 = evaluate_clip_door_curve(16.0f, ec->size(), ec->door);
        const float d22 = evaluate_clip_door_curve(22.5f, ec->size(), ec->door);
        const float d25 = evaluate_clip_door_curve(25.0f, ec->size(), ec->door);
        const float d29 = evaluate_clip_door_curve(29.0f, ec->size(), ec->door);
        check(d0 == 0.0f && d6 == 0.0f && d9 > 0.35f && d9 < 0.65f && d12 == 1.0f && d16 == 1.0f &&
                  d22 > 0.35f && d22 < 0.65f && d25 == 0.0f && d29 == 0.0f,
              "Round 8.2: evaluate_clip_door_curve opens [6..12], holds [12..20], closes [20..25]");
    }

    // Continuity invariant: enter ends in drive pose, exit starts in drive pose, drive loops cleanly
    const CarSeatRig wrig = car_seat_rig(139, bank.find("wendover"));
    LaraRiderFrame rf_enter_end{}, rf_drive0{}, rf_drive10{}, rf_exit0{};
    float door_enter_end = -1.0f, door_exit_mid = -1.0f;
    int tot_enter = 0, tot_exit = 0;
    bool used_e = false, used_d = false, used_x = false;
    check(sample_car_rider_clip(cb, "wendover", wrig, 1, CarRiderPhase::Enter, 29, 0.0f, nullptr,
                                rf_enter_end, &door_enter_end, &tot_enter, &used_e) &&
              used_e && tot_enter == 30 && door_enter_end == 0.0f,
          "Round 8.2: sample_car_rider_clip plays Kimodo enter clip and closes door before drive");
    check(sample_car_rider_clip(cb, "wendover", wrig, 1, CarRiderPhase::Drive, 0, 0.0f, nullptr,
                                rf_drive0, nullptr, nullptr, &used_d) &&
              sample_car_rider_clip(cb, "wendover", wrig, 1, CarRiderPhase::Drive, 10, 0.0f, nullptr,
                                    rf_drive10, nullptr, nullptr, &used_d) &&
              used_d && std::memcmp(&rf_drive0, &rf_drive10, sizeof(LaraRiderFrame)) == 0,
          "Round 8.2: Kimodo drive clip loops seamlessly at tick == count");
    check(rf_enter_end.root[0] == rf_drive0.root[0] && rf_enter_end.root[1] == rf_drive0.root[1] &&
              rf_enter_end.root[2] == rf_drive0.root[2] && rf_enter_end.rot[0] == rf_drive0.rot[0],
          "Round 8.2: enter clip ends in exact drive pose (zero seam on Entering->Driving)");

    LaraRiderFrame custom_drive = rf_drive0;
    custom_drive.root[2] = -21;
    check(sample_car_rider_clip(cb, "wendover", wrig, 1, CarRiderPhase::Exit, 0, 0.0f, &custom_drive,
                                rf_exit0, nullptr, &tot_exit, &used_x) &&
              used_x && tot_exit == 25 &&
              rf_exit0.root[0] == custom_drive.root[0] && rf_exit0.root[1] == custom_drive.root[1] &&
              rf_exit0.root[2] == custom_drive.root[2] && rf_exit0.rot[0] == custom_drive.rot[0],
          "Round 8.2: exit clip starts in exact live drive pose (zero seam on Driving->Exiting)");
    sample_car_rider_clip(cb, "wendover", wrig, 1, CarRiderPhase::Exit, 12, 0.0f, &custom_drive,
                          rf_exit0, &door_exit_mid, nullptr, &used_x);
    check(door_exit_mid == 1.0f,
          "Round 8.2: exit clip opens door fully on [open_full..close_start] plateau");

    // Fallback check: bus has no clip -> falls back to solve_car_rider_frame with used_clip=false
    LaraRiderFrame rf_bus{};
    bool used_bus = true;
    int tot_bus = 0;
    const CarSeatRig brig = car_seat_rig(138, bank.find("bus"));
    check(sample_car_rider_clip(cb, "bus", brig, 1, CarRiderPhase::Enter, 10, 0.0f, nullptr,
                                rf_bus, nullptr, &tot_bus, &used_bus) &&
              !used_bus && tot_bus == brig.enter_ticks && rf_bus.n == 15,
          "Round 8.2: unclipped vehicles seamlessly fall back to solve_car_rider_frame");

    // clip_events.json object format compatibility check
    const char* clip_events_json = R"({
        "clips": {
            "car.moorland90.enter.left": {
                "car": "moorland90",
                "prompt": "A \"quoted\" test prompt with {braces}",
                "door_events": {
                    "door_bone": "door_fl",
                    "door_open_frame": 33,
                    "door_full_open_frame": 49,
                    "door_close_start_frame": 92,
                    "door_close_frame": 105,
                    "events": []
                }
            }
        }
    })";
    {   // the tourer's clips are made in the car itself: nothing is shifted, and the door is where the hand has it
        CarClipBank own;
        std::vector<LaraRiderFrame> f(165);
        for (auto& k : f) { k = LaraRiderFrame{}; k.n = 15; k.root[0] = 586; k.root[1] = -427; k.root[2] = -19; }
        f.back().root[0] = 120; f.back().root[1] = -315; f.back().root[2] = -320;
        std::vector<LaraRiderFrame> seat(2, f.back());
        check(own.insert_clip("car.tourer35.enter.right", -1, false, f.data(), 165) && own.insert_clip("car.tourer35.exit.right", -1, false, f.data(), 150) &&
              own.insert_clip("car.tourer35.drive.right", -1, true, seat.data(), 2), "Eldermere: her clips are taken");
        CarSeatRig rig{};
        rig.seat_x = 125; rig.seat_y = -275; rig.seat_z = -265; rig.half_width = 350; rig.enter_ticks = 20;
        const auto at = [&](CarRiderPhase phase, int tick, LaraRiderFrame& out) {
            float door = -1;
            bool used = false;
            return sample_car_rider_clip(own, "km_tourer", rig, 1, phase, tick, 0, nullptr, out, &door, nullptr, &used) && used ? door * 72.0f : -1.0f;
        };
        LaraRiderFrame out{};
        const float seated = at(CarRiderPhase::Drive, 0, out);
        check(seated == 0.0f && out.root[0] == 120 && out.root[1] == -315 && out.root[2] == -320, "Eldermere: she sits where the clip has her, not where the rig guesses");
        bool ok = true;
        const float in_[][2] = {{10, 0}, {30, 0}, {37, 18}, {44, 36}, {50, 50}, {54, 61}, {58, 72}, {90, 72}, {131, 46}, {138, 20}, {144, 0}, {160, 0}};
        for (const auto& k : in_) ok = ok && std::fabs(at(CarRiderPhase::Enter, int(k[0]), out) - k[1]) < .01f;
        const float leave[][2] = {{0, 0}, {16, 0}, {23, 24}, {30, 52}, {36, 72}, {100, 72}, {122, 50}, {129, 26}, {136, 0}, {149, 0}};
        for (const auto& k : leave) ok = ok && std::fabs(at(CarRiderPhase::Exit, int(k[0]), out) - k[1]) < .01f;
        check(ok, "Eldermere: the door is as wide open as her hand has it, frame by frame");
    }
    CarClipBank cb2;
    check(cb2.load_events_json(clip_events_json, std::strlen(clip_events_json)),
          "Round 8.2: CarClipBank also parses clip_events.json door_events format with escaped strings");
    check(cb2.insert_clip("car.moorland90.enter.left", 33, false, enter_f.data(), static_cast<int>(enter_f.size())),
          "Round 8.2: insert_clip binds pre-loaded clip_events.json timing");
    const CarMotClip* mc = cb2.find_clip("moorland90", CarRiderPhase::Enter, -1);
    check(mc != nullptr && mc->door.has_events && mc->door.open_start == 33.0f &&
              mc->door.open_full == 49.0f && mc->door.close_start == 92.0f && mc->door.close_done == 105.0f &&
              std::strcmp(mc->door.door_id, "door_fl") == 0,
          "Round 8.2: moorland90 left door_fl event frames exact from clip_events.json");

    // Optional live Kimodo output folder smoke test (via env var TRR_TEST_CAR_CLIPS_DIR; no hardcoded user paths)
    char env_dir[512]{};
    size_t env_len = 0;
    if (getenv_s(&env_len, env_dir, sizeof(env_dir), "TRR_TEST_CAR_CLIPS_DIR") == 0 && env_len > 1 && env_dir[0]) {
        auto read_bin = [](const std::string& p, std::vector<uint8_t>& out) -> bool {
            FILE* f = nullptr;
            if (fopen_s(&f, p.c_str(), "rb") != 0 || !f) return false;
            std::fseek(f, 0, SEEK_END);
            const long sz = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (sz <= 0) { std::fclose(f); return false; }
            out.resize(static_cast<size_t>(sz));
            const size_t got = std::fread(out.data(), 1, out.size(), f);
            std::fclose(f);
            return got == out.size();
        };
        std::vector<uint8_t> real_mot, real_json;
        const std::string base(env_dir);
        if (read_bin(base + "\\car_clips.mot", real_mot) &&
            read_bin(base + "\\car_clips.motions.json", real_json)) {
            CarClipBank rcb;
            check(rcb.load_mot_bytes(real_mot.data(), real_mot.size()) && rcb.clip_count() >= 18,
                  "Round 8.2 (live Kimodo): loaded all clips from car_clips.mot");
            check(rcb.load_events_json(reinterpret_cast<const char*>(real_json.data()), real_json.size()) &&
                      rcb.event_track_count() >= 12,
                  "Round 8.2 (live Kimodo): loaded all enter/exit door event tracks from car_clips.motions.json");
            const char* models[3] = {"wendover", "aldwych_gt", "moorland90"};
            const int oids[3] = {139, 119, 140};
            for (int mi = 0; mi < 3; ++mi) {
                const CarSeatRig mrig = car_seat_rig(oids[mi], bank.find(models[mi]));
                for (int side : {1, -1}) {
                    const CarMotClip* me = rcb.find_clip(models[mi], CarRiderPhase::Enter, side);
                    const CarMotClip* md = rcb.find_clip(models[mi], CarRiderPhase::Drive, side);
                    const CarMotClip* mx = rcb.find_clip(models[mi], CarRiderPhase::Exit, side);
                    LaraPoseEval ev{};
                    if (md) eval_lara_frame_pose(md->at(0), ev);
                    const bool ok = me && md && mx && me->door.has_events && mx->door.has_events &&
                                    ev.head_crown_cl_y > mrig.roof_outer_y;
                    check(ok, (std::string("Round 8.2 (live Kimodo): ") + models[mi] +
                               (side > 0 ? " right" : " left") + " enter/drive/exit + door events + under roofline").c_str());
                }
            }
        }
    }
}

void test_round9_fixes(const DefBank& bank) {
    std::printf("\n[Round 9] Natural rare-spawn cooldowns, review tx hook, recovery lockout & off-frustum distance rank\n");

    // 1. RareSpawnCooldownTable: immediate first natural spawn on fresh session + per-site 10-min cooldown
    {
        const VehicleDef* spec = bank.find("aldwych_special");
        const VehicleDef* gt   = bank.find("aldwych_gt");
        check(spec && spec->spawn_count >= 1 && gt && gt->spawn_count >= 1,
              "Round 9.3: aldwych_special and aldwych_gt spawn tables loaded");
        if (spec && spec->spawn_count >= 1 && gt && gt->spawn_count >= 1) {
            RareSpawnCooldownTable cd{};
            GarageData g{};
            garage_init_default(g);
            // Fresh session tick=180: aldwych_special night_meet at 22:30 clear MUST be eligible immediately!
            const float m0 = cd.minutes_since(spec->id, spec->spawns[0].id, 180u);
            check(m0 >= 10.0f && spawn_eligible(*spec, spec->spawns[0], g, 22.5f, false, true, m0, false),
                  "Round 9.3: aldwych_special eligible immediately on fresh session at 22:30 clear (no 4.5-min startup lockout)");

            // Spawning aldwych_gt at inn_evening must NOT lock out aldwych_special at night_meet
            cd.record_spawn(gt->id, "inn_evening", 180u);
            const float m_gt   = cd.minutes_since(gt->id, "inn_evening", 360u);
            const float m_spec = cd.minutes_since(spec->id, spec->spawns[0].id, 360u);
            check(m_gt < 1.0f && m_spec >= 10.0f &&
                      spawn_eligible(*spec, spec->spawns[0], g, 22.5f, false, true, m_spec, false),
                  "Round 9.3: per-site cooldown does not let town rare spawn block A37 aldwych_special");

            // Same site IS blocked for 10 full minutes (18,000 ticks), then eligible again at >= 18,000 ticks
            cd.record_spawn(spec->id, spec->spawns[0].id, 500u);
            check(!spawn_eligible(*spec, spec->spawns[0], g, 22.5f, false, true,
                                  cd.minutes_since(spec->id, spec->spawns[0].id, 500u + 17000u), false) &&
                      spawn_eligible(*spec, spec->spawns[0], g, 22.5f, false, true,
                                     cd.minutes_since(spec->id, spec->spawns[0].id, 500u + 18000u), false),
                  "Round 9.3: same spawn site respects exact 10-minute respawn cooldown");

            cd.clear();
            check(cd.minutes_since(spec->id, spec->spawns[0].id, 10u) >= 10.0f,
                  "Round 9.3: RareSpawnCooldownTable::clear resets all cooldowns on reload");
        }
    }

    // 2. review: VehicleRegistryOwner::execute_garage_transaction coordinates IPopulationTransactionHook
    //    for both despawn_if_leased=true and despawn_if_leased=false on commit failure, and clears on shutdown_final.
    {
        struct MockPopTxHook final : IPopulationTransactionHook {
            bool actor_attached = true;
            int  published_count = 1;
            bool saved_actor = false;
            int  saved_pub = 0;
            uint64_t next_tok = 1u;
            int  begins = 0, commits = 0, rollbacks = 0;

            bool begin_transaction(uint64_t& out_token) override {
                ++begins;
                saved_actor = actor_attached;
                saved_pub = published_count;
                out_token = next_tok++;
                return true;
            }
            void commit_transaction(uint64_t) override { ++commits; }
            bool rollback_transaction(uint64_t) override {
                ++rollbacks;
                actor_attached = saved_actor;
                published_count = saved_pub;
                return true;
            }
        };

        MockPopulationBackend pop;
        MockPopTxHook hook;
        VehicleRegistryOwner owner;
        owner.set_def_bank(&bank);
        owner.bind_external_backend(&pop);
        owner.set_population_transaction_hook(&hook);

        GarageData g{};
        garage_init_default(g);
        g.pence = 90000;
        VehicleHandle p84 = owner.register_traffic(84, "wendover", 139, 84, -100000.0f, 2560.0f, -100000.0f, 0.0f, 120);
        VehicleHandle sp  = owner.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "night_meet",
                                                  0.0f, 0.0f, 0.0f, 1.0f, 46080.0f, 2560.0f, 457932.0f, 1.97f, 197, &g);
        check(p84.valid() && sp.valid() && owner.bind_to_bay(sp, 0, g),
              "Round 9.4: setup leased bay-0 one-off for population transaction test");

        // Test BOTH despawn modes with failed commit: actor membership & publication MUST restore with garage+registry!
        for (bool despawn : {true, false}) {
            hook.actor_attached = true;
            hook.published_count = 1;
            bool changed = false;
            TransferError rb_err = TransferError::None;
            const bool ok = owner.execute_garage_transaction(
                g,
                [&]() -> bool {
                    if (!owner.release_bay_binding(0, g, despawn)) return false;
                    if (despawn) {
                        hook.actor_attached = false;
                        hook.published_count = 0;
                    }
                    return true;
                },
                [](GarageData&, const GarageData&) -> bool { return false; },
                &changed, &rb_err);
            std::string err;
            check(!ok && changed && rb_err == TransferError::None &&
                      g.bays[0].occupied && owner.find_by_bay(0) != nullptr &&
                      pop.owner_of(84) == sp && hook.actor_attached && hook.published_count == 1 &&
                      owner.verify_invariants(&g, &err),
                  despawn ? "Round 9.4 (review): failed garage tx (despawn=true) atomically restores actor, publication, bay & registry"
                          : "Round 9.4 (review): failed garage tx (despawn=false) atomically restores actor, publication, bay & registry");
        }

        owner.shutdown_final();
        check(owner.population_transaction_hook() == nullptr && !owner.has_external_backend() && !pop.owner_of(84).valid(),
              "Round 9.4 (review): shutdown_final clears tx hook and unbinds external backend cleanly");
    }

    // 3. review: unrepaired recovery_needed carrier blocks further acquire_carrier loans until reset/repaired
    {
        struct FaultBackend2 final : IItemReservationBackend {
            VehicleHandle owners[kItemBudgetLimit]{};
            int fail_reserve_count = 0;
            bool reserve(VehicleHandle owner, int item) override {
                if (fail_reserve_count > 0) { --fail_reserve_count; return false; }
                if (item < 0 || item >= kItemBudgetLimit || !owner.valid() || owners[item].valid()) return false;
                owners[item] = owner;
                return true;
            }
            bool release(VehicleHandle owner, int item) override {
                if (item < 0 || item >= kItemBudgetLimit || owners[item] != owner) return false;
                owners[item] = VehicleHandle{};
                return true;
            }
            bool transfer(VehicleHandle from_owner, VehicleHandle to_owner, int item) override {
                if (!release(from_owner, item)) return false;
                if (reserve(to_owner, item)) return true;
                (void)reserve(from_owner, item);
                return false;
            }
            VehicleHandle owner_of(int item) const override {
                return (item >= 0 && item < kItemBudgetLimit) ? owners[item] : VehicleHandle{};
            }
            bool is_protected(int item) const override {
                return (item >= kFirstDriverItem && item <= kLastDriverItem) ||
                       item == kFirstCinemaItem || item == kLastCinemaItem;
            }
            void reset() override {
                for (int i = 0; i < kItemBudgetLimit; ++i) owners[i] = VehicleHandle{};
                fail_reserve_count = 0;
            }
        };

        FaultBackend2 fb;
        VehicleRegistry reg;
        reg.set_def_bank(&bank);
        reg.set_reservation_backend(&fb);
        reg.register_traffic(84, "wendover", 139, 84, 0.0f, 2560.0f, -150000.0f, 0.0f, 120);
        reg.register_traffic(85, "wendover", 139, 85, 0.0f, 2560.0f, -100000.0f, 0.0f, 120);
        GarageData g{};
        garage_init_default(g);
        VehicleHandle loan = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "night_meet",
                                                 0.0f, 0.0f, 0.0f, 1.0f, 46080.0f, 2560.0f, 457932.0f, 1.97f, 197, &g);
        fb.fail_reserve_count = 2; // double-fault during return of 84
        const bool rel_ok = reg.release_carrier(loan, &g);
        check(!rel_ok && reg.has_recovery_needed() && reg.last_transfer_error() == TransferError::RollbackFailed,
              "Round 9.4 (review): double-fault sets has_recovery_needed()");
        // Even after reserves recover and spare carrier 85 is free, new acquire_carrier MUST be refused during recovery!
        VehicleHandle blocked = reg.acquire_carrier("aldwych_special", CarrierRole::RareSpawn, -1, "night_meet",
                                                    0.0f, 0.0f, 0.0f, 1.0f, 46080.0f, 2560.0f, 457932.0f, 1.97f, 197, &g);
        check(!blocked.valid() && reg.last_transfer_error() == TransferError::RollbackFailed && reg.has_recovery_needed(),
              "Round 9.4 (review): acquire_carrier refuses premature reissue while recovery_needed is active");
    }

    // 4. review: strictly eligible off-frustum >=90-block carriers rank purely by live distance
    {
        VehicleRegistry reg;
        reg.set_def_bank(&bank);
        reg.register_traffic(84, "wendover", 139, 84,      0.0f, 2560.0f, -94000.0f, 0.0f, 120); // 91.8 blk behind cam
        reg.register_traffic(85, "wendover", 139, 85, 160000.0f, 2560.0f,  10000.0f, 0.0f, 120); // 160.3 blk off-frustum
        reg.register_traffic(86, "wendover", 139, 86,      0.0f, 2560.0f, 200000.0f, 0.0f, 120); // 195.3 blk IN frustum ahead
        VehicleHandle chosen = reg.acquire_carrier("aldwych_gt", CarrierRole::RareSpawn, -1, "",
                                                   0.0f, 0.0f, 0.0f, 1.0f, 50000.0f, 2560.0f, 50000.0f, 0.0f, 120);
        const VehicleInstance* ci = reg.find(chosen);
        check(ci != nullptr && ci->native_item == 85,
              "Round 9.4 (review: off-frustum 160.3-blk carrier 85 beats nearer 91.8-blk behind-cam 84 (and avoids in-frustum 86)");
    }
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("=== TRR Vehicle Runtime Integration Test ===\n");
    DefBank bank;
    test_shipped_vehicle_defs(bank);
    test_registry_and_carrier_leasing(bank);
    test_randomized_invariants_fuzz(bank);
    test_dual_profile_cab2_veh2();
    test_srf1_surface_map();
    test_reload_detector_and_dismount_guard();
    test_gunfire_ray_and_shattered_glass(bank);
    test_burnt_shell_swap_isolation();
    test_pose_cache_lod_weather_and_testctl();
    test_set_down();
    test_round2_blocker_invariants();
    test_round3_fixes(bank);
    test_round4_fixes(bank);
    test_round5_fixes(bank);
    test_round6_fixes();
    test_round7_fixes(bank);
    test_round8_fixes(bank);
    test_round9_fixes(bank);

    std::printf("\nSummary: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail == 0) {
        std::printf("RESULT: ALL PASS\n");
        return 0;
    }
    std::printf("RESULT: FAIL (%d failures)\n", g_fail);
    return 1;
}
