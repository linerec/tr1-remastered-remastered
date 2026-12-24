#pragma once
#include <cstdint>
#include <cstddef>
#include "vehicle_def.h"
#include "vehicle_damage.h"
#include "vehicle_events.h"

namespace trmod { namespace veh {

constexpr int      kGarageBays         = 4;
constexpr int      kMaxTrials          = 8;
constexpr int      kMaxOneOffs         = 16;
constexpr uint32_t kGarageMagic        = 0x31484556u; // 'VEH1'
constexpr uint32_t kGarageVer          = 1u;
constexpr int32_t  kStartPence         = 25000;       // GBP 250
constexpr int32_t  kWashPence          = 1500;        // GBP 15
constexpr int32_t  kRebuildPence       = 25000;       // GBP 250
constexpr int32_t  kOneOffCoverPence   = 40000;       // GBP 400
constexpr int32_t  kOneOffRebuildPence = 35000;       // GBP 350
constexpr int32_t  kFloodDrainPence    = 4500;        // GBP 45 flood drain service
constexpr int32_t  kFloodTowPence      = 5000;        // GBP 50 dry-bay flood tow
constexpr int32_t  kResprayPence       = 6000;        // GBP 60 solid paint
constexpr int32_t  kLiveryPence        = 14000;       // GBP 140 authored livery

struct BaySpot { float x_blk, z_blk, y_u, yaw_deg; int room; };
// Verified obstacle-free North Forecourt Carriage House (rooms 77 + 81)
extern const BaySpot kManorBays[kGarageBays];
// The coachworks: the forecourt of the coach house at the manor (room 77), before its bays
extern const BaySpot kCoachworksBay;

enum class TheftPhase : uint8_t { None, SmashWindow, Hotwire, Complete, Aborted };

struct TheftState {
    TheftPhase phase = TheftPhase::None;
    int vehicle_instance = -1, owner_npc = -1;
    int ticks_left = 0, alarm_ticks = 0, alarm_pulse_cd = 0;
    bool window_broken = false, alarm_active = false;
};

struct OwnedSlot {
    bool occupied = false, wrecked = false, insured = false, outside_garage = false, quarantined = false;
    char def_id[32] = {};
    char livery_id[24] = {};
    uint8_t paint[3] = {200, 200, 200}, roof_paint[3] = {200, 200, 200};
    bool has_roof_paint = false, show_extra = false;
    UpgradeLevels upgrades{};
    // stable PartSlotId normalized HP (0..1), initialized to 1.0f
    float part_norm[32] = {
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f,
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f,
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f,
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f
    };
    float dirt = 0;
    float parked_x = 0, parked_y = 2560, parked_z = 0, parked_yaw = 0;
    int parked_room = 77;
    // Extended per-part and flood persistence (covers secondary roof extras like spare_wheel, hatch panes, taxi signs)
    bool flooded = false;
    bool has_aux_health = false;
    float aux_part_norm[16] = {
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f,
        1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f
    };
    float aux_door_glass_norm[8] = {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f};
    float aux_light_norm[6] = {1.f, 1.f, 1.f, 1.f, 1.f, 1.f};
};

struct OneOffRecord {
    char def_id[32] = {};
    uint8_t state = 0; // 0 unseen, 1 owned, 2 lost_forever
};

struct GarageData {
    int32_t pence = kStartPence;
    OwnedSlot bays[kGarageBays]{};
    OneOffRecord one_offs[kMaxOneOffs]{};
    int one_off_count = 0;
    int32_t best_trial_ticks[kMaxTrials] = {};
    uint8_t trial_medals[kMaxTrials] = {}; // 0 none, 1 bronze, 2 silver, 3 gold
    mutable bool read_only = false;        // latched true on corrupt / unreadable / newer / conflicted file
    // Transient runtime tracking (never serialized to VEH1)
    uint32_t bay_generation[kGarageBays] = {1u, 1u, 1u, 1u};
    char live_one_offs[kMaxOneOffs][32] = {};
    int live_one_off_count = 0;
    mutable bool disk_tracked = false;
    mutable bool disk_existed = false;
    mutable uint32_t disk_checksum = 0;
    mutable uint32_t disk_size = 0;
};

enum class UpgradeSlot : uint8_t {
    Engine, Brakes, TyresSport, TyresOffroad, SuspensionSport, SuspensionRally, Armour, Nitrous
};
enum class ActivityKind : uint8_t { None, TimeTrial, Courier, TaxiFare };

struct Checkpoint { float x_blk, z_blk, radius_blk; };
struct ActivityDef {
    int id = 0;
    ActivityKind kind = ActivityKind::TimeTrial;
    char name[40] = {};
    int checkpoint_count = 0;
    Checkpoint points[12]{};
    int bronze_ticks = 0, silver_ticks = 0, gold_ticks = 0;
    int32_t bronze_pence = 15000, silver_pence = 30000, gold_pence = 50000;
};
struct ActivityState {
    ActivityKind kind = ActivityKind::None;
    int def_id = -1, next_cp = 0, elapsed_ticks = 0, limit_ticks = 0;
    float start_damage = 0;
    bool active = false;
    int bound_vehicle_instance = -1;
    char bound_vehicle_def_id[32] = {};
    ActivityDef bound_def{};
};

// Explicit fixed-width wire codec (no raw struct memcpy!)
void garage_init_default(GarageData& g);
bool garage_serialize_wire(const GarageData& g, uint8_t* out, size_t cap, size_t* written);
bool garage_deserialize_wire(const uint8_t* data, size_t len, GarageData& out, bool* read_only_newer = nullptr);
// File helpers: testing suppresses production writes; test_override_path must NOT match production path!
bool garage_load_file(const wchar_t* prod_path, GarageData& out, bool testing, const wchar_t* test_override_path = nullptr);
bool garage_save_file(const wchar_t* prod_path, const GarageData& g, bool testing, const wchar_t* test_override_path = nullptr);
bool garage_commit_or_rollback(const wchar_t* prod_path, GarageData& g, const GarageData& prior,
                               bool testing, const wchar_t* test_override_path = nullptr);
void garage_reconcile(GarageData& g, const DefBank& bank, int level_room_count = 200);
void garage_restore_health(const OwnedSlot& slot, const VehicleDef& def, HealthState& out_h);

// Rarity & Spawning
uint8_t one_off_state(const GarageData& g, const char* def_id);
bool set_one_off_state(GarageData& g, const char* def_id, uint8_t state);
bool one_off_is_world_live(const GarageData& g, const char* def_id);
bool set_one_off_world_live(GarageData& g, const char* def_id, bool live);
bool spawn_eligible(const VehicleDef& def, const SpawnDef& sp, const GarageData& g,
                    float borough_hour, bool raining, bool clear_sky,
                    float minutes_since_last_spawn, bool site_occupied);

// Theft & Alarm
void theft_begin(TheftState& t, int vehicle_instance, int owner_npc, const VehicleDef& def,
                 bool locked, bool driver_glass_already_broken, float x, float y, float z, EventQueue& ev);
void theft_abort(TheftState& t);
void theft_step(TheftState& t, const VehicleDef& def, float x, float y, float z, EventQueue& ev);

// Garage Bays, Care & Economy
int garage_find_free_bay(const GarageData& g);
int garage_bay_at(float x_u, float z_u, int room);     // 0..3 or -1
bool at_coachworks_bay(float x_u, float z_u, int room);
bool garage_claim_bay(GarageData& g, int bay, const VehicleDef& def, const OwnedSlot& car_state, const HealthState& h);
void garage_release_bay(GarageData& g, int bay); // releasing an intact one_off returns it unowned (state -> 0, live-reserved!)
void garage_sync_deployed(GarageData& g, int bay, const VehicleDef& def, const HealthState& h,
                          float x, float y, float z, float yaw, int room, bool outside);
void garage_sync_deployed_gen(GarageData& g, int bay, uint32_t expected_gen, const VehicleDef& def,
                              const HealthState& h, float x, float y, float z, float yaw, int room, bool outside);
int32_t garage_repair_cost(const VehicleDef& def, const HealthState& h, const UpgradeLevels& upg);
bool garage_apply_repair(GarageData& g, int bay, const VehicleDef& def, HealthState& h);
bool garage_apply_wash(GarageData& g, int bay, HealthState& h);
int32_t garage_upgrade_cost(UpgradeSlot slot, const UpgradeLevels& cur);
bool garage_apply_upgrade(GarageData& g, int bay, const VehicleDef& def, UpgradeSlot slot, HealthState& h);
bool garage_apply_paint(GarageData& g, int bay, const uint8_t rgb[3], const char* livery_id, bool show_extra, int32_t cost_pence);
bool garage_apply_livery(GarageData& g, int bay, const VehicleDef& def, const char* livery_id, int32_t cost_pence = kLiveryPence);
bool garage_tow_flooded(GarageData& g, int bay, const VehicleDef& def, HealthState& h, int32_t tow_pence = kFloodTowPence);
// A one-off that was hers all along: into the bay `want`, or the next free one, once in a garage's life (its record among the
// one-offs says so). Covered, so a wreck is rebuilt and never lost. False: she has it, had it, or every bay is taken.
bool garage_heirloom(GarageData& g, const VehicleDef& def, int want, const uint8_t paint[3]);
bool garage_buy_one_off_cover(GarageData& g, int bay, const VehicleDef& def);
bool garage_on_owned_wreck(GarageData& g, int bay, const VehicleDef& def); // false => invalid/stale OR one-off lost permanently!
bool garage_on_owned_wreck_gen(GarageData& g, int bay, uint32_t expected_gen, const VehicleDef& def,
                               bool* out_permanent_loss = nullptr);
bool garage_recover_wreck(GarageData& g, int bay, const VehicleDef& def, HealthState& h);

// Built-in Westborough Time Trials, Couriers & Taxi Fares
int built_in_activities(const ActivityDef** out_list);
void activity_start(ActivityState& a, const ActivityDef& def, float current_damage_ratio);
void activity_start_for_vehicle(ActivityState& a, const ActivityDef& def, float current_damage_ratio,
                                int vehicle_instance, const VehicleDef& car_def);
void activity_cancel(ActivityState& a);
bool activity_tick(ActivityState& a, const ActivityDef& def, float car_x_u, float car_z_u,
                   float current_damage_ratio, GarageData& g, int32_t* out_payout,
                   uint8_t* out_medal, EventQueue& ev);
bool activity_tick(ActivityState& a, const ActivityDef& def, float car_x_u, float car_y_u, float car_z_u,
                   int vehicle_instance, float current_damage_ratio, GarageData& g,
                   int32_t* out_payout, uint8_t* out_medal, EventQueue& ev);

}} // namespace trmod::veh
