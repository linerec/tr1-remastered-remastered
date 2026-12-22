// Pure C++ sub-stepped 30 Hz arcade-sim vehicle physics (4-wheel suspension/slip, 2-wheel lean/hop, traffic AI).
#pragma once
#include <cstdint>
#include "vehicle_def.h"
#include "vehicle_damage.h"

namespace trmod { namespace veh {

enum class Surface : uint8_t { Asphalt = 0, Cobbles, Gravel, Grass, Sand, Snow, Water };

struct GroundSample {
    float floor = 0, ceiling = -32000;
    bool wall = false, steep = false, swimmable_water = false, barrier_water = false;
    Surface surface = Surface::Asphalt;
    float wet = 0, snow = 0;
};

struct WorldQuery {
    virtual ~WorldQuery() {}
    virtual GroundSample at(float x, float y, float z) = 0;
    virtual bool solid(float x, float y, float z, float* dx, float* dz,
                       int* hit_instance, Vec3* normal, float* other_mass) = 0;
};

struct Input {
    float gas = 0, brake = 0, steer = 0;
    bool handbrake = false, nitrous = false, hop = false, horn = false;
};

struct SimState {
    float x = 0, y = 0, z = 0, yaw = 0, pitch = 0, roll = 0;
    float vx = 0, vy = 0, vz = 0, speed = 0, yaw_rate = 0, steer = 0, lean = 0;
    // Consecutive tyre samples for following a continuous uphill surface.
    float road_y[4] = {}, road_x = 0, road_z = 0;
    bool road_valid = false;
    float wheel_spin[4] = {}, wheel_comp[4] = {}, wheel_slip[4] = {};
    bool wheel_ground[4] = {true, true, true, true};
    int gear = 1, shift_ticks = 0, back_wait = 0;
    float rpm = 850, turbo_boost = 0, nitrous_charge = 100.f, slipstream = 0;
    bool nitrous_on = false, rev_cut = false, abs_active = false, locked_brakes = false, backfire_pop = false;
    bool coasting_empty = false;
    float coast_steer_drift = 0;
    int hop_charge = 0, hop_land_ticks = 0;
    float crank_angle = 0;
    float crash_dv = 0, crash_mass_ratio = 1.f, landed_vy = 0;
    float scrape_speed = 0; // sliding along a static obstacle, units/tick
    Vec3 crash_local{};
    Vec3 crash_normal{}; // toward the contacted face, in world axes
    int crash_other_instance = -1;
    bool submerged = false;
};

void place(SimState& s, WorldQuery& w, const VehicleDef& def, float x, float y, float z, float yaw);
void step(SimState& s, const Input& in, WorldQuery& w, const VehicleDef& def,
          const UpgradeLevels& upg, const DriveEffects& dmg,
          float slipstream_factor, float dt_ticks = 1.f);
void begin_empty_coast(SimState& s, float steer_bias);
void apply_blast_impulse(SimState& s, float lift_vy, float push_vx, float push_vz);
void step_traffic_ai(SimState& s, WorldQuery& w, const VehicleDef& def,
                     const UpgradeLevels& upg, const DriveEffects& dmg,
                     float target_x, float target_z, float target_speed, bool yield_stop);
// Returns the other vehicle's speed change for this contact only.
float resolve_vehicle_crash(SimState& a, float mass_a, SimState& b, float mass_b, Vec3 normal_ab);
float wrap_angle(float rad);

}} // namespace trmod::veh
