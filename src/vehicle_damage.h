// Per-part vehicle health, 8-stage GTA V fire/explosion lifecycle, fuel leak trail, and driving effects.
#pragma once
#include <cstdint>
#include "vehicle_def.h"

namespace trmod { namespace veh {

enum class FireStage : uint8_t {
    Clean = 0, SteamWhite, SmokeGrey, SmokeBlack, EngineFire, FullFire, Wrecked, Flooded
};

struct DentSpot { Vec3 local_pos{}; float depth = 0; };

struct FuelTrailNode { float x = 0, y = 0, z = 0, life = 0; bool burning = false; };

struct UpgradeLevels {
    uint8_t engine = 0;     // 0 stock, 1 sport, 2 race
    uint8_t brakes = 0;     // 0 stock, 1 vented (+ABS), 2 carbon
    uint8_t tyres = 0;      // 0 stock, 1 sport, 2 offroad
    uint8_t suspension = 0; // 0 stock, 1 sport lowered, 2 rally heavy
    uint8_t armour = 0;     // 0 stock, 1 reinforced, 2 heavy (+puncture-resistant)
    uint8_t nitrous = 0;    // 0 none, 1 installed
};

struct DriveEffects {
    float power_mul = 1, top_mul = 1, steer_pull = 0, steer_slop = 0, drag_add = 0;
    float wobble_amp = 0, brake_mul = 1, aero_rear_mul = 1, cabin_injury_mul = 0.46f;
    float wheel_grip[4] = {1, 1, 1, 1};
    float wheel_drop[4] = {};
    float wheel_camber[4] = {};
    bool tyre_flat[4] = {};
    bool tyre_shredded[4] = {};
    bool misfire_cut = false, stalled = false, emergency_bail = false;
    uint8_t lamp_mask = 0x0F;         // bits 0..3: fl, fr, rl, rr working
    uint8_t lamp_flicker_mask = 0;    // bits 0..3: intermittent flicker
    FireStage fire_stage = FireStage::Clean;
    float fire_intensity = 0, shudder = 0;
};

struct DamageEvents {
    uint32_t detached_bones = 0;   // runtime spawns OBJ_BODY_PART BEFORE clearing these bits!
    uint32_t shattered_glass = 0;
    bool started_engine_fire = false, started_full_fire = false, exploded = false;
    bool extinguished = false, flooded = false, sparks = false, fuel_ignited = false;
    float blast_lift = 0, blast_radius = 0, blast_damage = 0;
    Vec3 blast_local{};
    bool tyre_burst = false, glass_cracked = false;
};

struct HealthState {
    float engine_hp = 180, fuel_hp = 90, steering_hp = 120;
    float tyre_hp[4] = {50,50,50,50}, susp_hp[4] = {130,130,130,130};
    int tyre_flat_ticks[4] = {}, wheel_burnout_ticks[4] = {};
    float door_hp[8] = {}, door_glass_hp[8] = {}, part_hp[16] = {}, light_hp[6] = {};
    float door_flap[8] = {}, door_flap_vel[8] = {};
    float dirt = 0, scorch = 0, burn_timer = 0, smoulder_timer = 0, upside_down_sec = 0;
    int misfire_ticks = 0, stall_crank = 0;
    bool fuel_leaking = false, exploded_once = false;
    FireStage fire_stage = FireStage::Clean;
    DentSpot dents[6]{};
    int dent_count = 0;
    FuelTrailNode fuel_trail[16]{};
    int fuel_trail_count = 0;
    uint32_t mesh_bits = 0xFFFFFFFFu;
};

float armour_hp_scale(const UpgradeLevels& upg);
void init_health(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg = {});
void repair_full(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg = {});
void rescale_for_armour(HealthState& h, const UpgradeLevels& old_upg, const UpgradeLevels& new_upg);
DamageEvents apply_impact(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                          Vec3 local_hit, float speed_loss, float mass_ratio);
DamageEvents apply_gunshot(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                           Vec3 local_hit, float calibre_dmg);
DamageEvents apply_fall(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float land_vy);
DamageEvents apply_blast(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float dist_blocks);
DamageEvents apply_blast_source(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                                float dist_blocks, float src_blast_radius, float src_blast_damage);
DamageEvents apply_water(HealthState& h, const VehicleDef& def, bool submerged);
void restore_inert_wreck(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg = {});
bool ignite_fuel_trail(HealthState& h, float wx, float wz, float radius_u);
void break_door_glass(HealthState& h, const VehicleDef& def, int door_idx);
DamageEvents step_damage(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                         float speed, float turn_rate, float roll_rad, float pitch_rad,
                         const float wheel_slip[4], float wx, float wy, float wz,
                         bool rain, bool backfire_spark, float dt_sec, DriveEffects& out_fx);
float overall_damage_ratio(const HealthState& h, const VehicleDef& def, const UpgradeLevels& upg);
void export_named_health(const HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float out_norm[32]);
void import_named_health(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, const float in_norm[32]);

}} // namespace trmod::veh
