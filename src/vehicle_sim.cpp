// Sub-stepped 30 Hz vehicle physics simulation (4-wheel suspension/slip, 2-wheel lean/hop, traffic AI).
#include "vehicle_sim.h"

#include <algorithm>
#include <cmath>

namespace trmod { namespace veh {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kGravity = 6.0f; // world units / tick^2 (+Y is down)

float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

float approach(float v, float to, float step_amt) {
    return v < to ? std::min(to, v + step_amt) : std::max(to, v - step_amt);
}

int cell_of(float v) {
    const float c = clampf(std::floor(v / 1024.0f), -1e6f, 1e6f);
    return static_cast<int>(c);
}

bool state_finite(const SimState& s) {
    const float vals[] = {
        s.x, s.y, s.z, s.yaw, s.pitch, s.roll,
        s.vx, s.vy, s.vz, s.speed, s.yaw_rate, s.steer, s.lean,
        s.rpm, s.turbo_boost, s.nitrous_charge, s.slipstream
    };
    for (float f : vals) {
        if (!std::isfinite(f) || std::fabs(f) > 1e8f) return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(s.wheel_comp[i]) || !std::isfinite(s.wheel_spin[i]) || !std::isfinite(s.wheel_slip[i]))
            return false;
    }
    return true;
}

struct WheelGeom {
    int count = 4;
    Vec3 pos[4]{};
    float radius[4] = {140.f, 140.f, 140.f, 140.f};
    bool driven[4] = {false, false, true, true};
    bool steers[4] = {true, true, false, false};
    float wheelbase = 1120.f;
    float track = 660.f;
};

WheelGeom compute_wheels(const VehicleDef& def) {
    WheelGeom wg{};
    const bool two_wheel = (def.archetype == Archetype::TwoWheel || def.archetype == Archetype::Pedal);
    if (def.wheel_count >= (two_wheel ? 2 : 4)) {
        wg.count = std::min(def.wheel_count, 4);
        for (int i = 0; i < wg.count; ++i) {
            wg.pos[i] = def.wheels[i].pos;
            wg.radius[i] = clampf(std::isfinite(def.wheels[i].radius) ? def.wheels[i].radius : 140.f, 20.f, 1000.f);
            wg.driven[i] = def.wheels[i].driven;
            wg.steers[i] = def.wheels[i].steers;
        }
    } else if (two_wheel) {
        wg.count = 2;
        const float fz = clampf(def.body.front, 10.f, 10000.f) * 0.65f;
        const float rz = -clampf(def.body.rear, 10.f, 10000.f) * 0.65f;
        wg.pos[0] = {0.f, -140.f, fz};
        wg.pos[1] = {0.f, -140.f, rz};
        wg.radius[0] = wg.radius[1] = 140.f;
        wg.steers[0] = true;  wg.steers[1] = false;
        wg.driven[0] = false; wg.driven[1] = true;
    } else {
        wg.count = 4;
        const float hw = clampf(def.body.half_width, 10.f, 10000.f) * 0.80f;
        const float fz = clampf(def.body.front, 10.f, 10000.f) * 0.63f;
        const float rz = -clampf(def.body.rear, 10.f, 10000.f) * 0.63f;
        wg.pos[0] = {-hw, -140.f, fz};
        wg.pos[1] = { hw, -140.f, fz};
        wg.pos[2] = {-hw, -140.f, rz};
        wg.pos[3] = { hw, -140.f, rz};
        wg.steers[0] = wg.steers[1] = true;
        wg.steers[2] = wg.steers[3] = false;
        const bool fwd = (def.handling.drive == DriveType::FWD || def.handling.drive == DriveType::AWD);
        const bool rwd = (def.handling.drive == DriveType::RWD || def.handling.drive == DriveType::AWD);
        wg.driven[0] = wg.driven[1] = fwd;
        wg.driven[2] = wg.driven[3] = rwd;
    }

    float max_z = -1e9f, min_z = 1e9f, max_x = -1e9f, min_x = 1e9f;
    for (int i = 0; i < wg.count; ++i) {
        max_z = std::max(max_z, wg.pos[i].z);
        min_z = std::min(min_z, wg.pos[i].z);
        max_x = std::max(max_x, wg.pos[i].x);
        min_x = std::min(min_x, wg.pos[i].x);
    }
    wg.wheelbase = std::max(260.f, max_z - min_z);
    wg.track = std::max(220.f, max_x - min_x);
    return wg;
}

struct SuspParams {
    float travel = 85.f;
    float comp_eq = 24.f;
    float k_spring = 0.0625f;
    float k_damp = 0.16f;
};

SuspParams compute_susp(const VehicleDef& def, const UpgradeLevels& upg, int nwheels) {
    SuspParams sp{};
    float travel = clampf(std::isfinite(def.handling.susp_travel) ? def.handling.susp_travel : 85.f, 12.f, 1000.f);
    float stiff = clampf(std::isfinite(def.handling.susp_stiff) ? def.handling.susp_stiff : 0.25f, 0.05f, 5.f);
    float damp = clampf(std::isfinite(def.handling.susp_damp) ? def.handling.susp_damp : 0.32f, 0.f, 5.f);

    if (upg.suspension == 1) {
        travel *= 0.85f;
        stiff *= 1.25f;
        damp *= 1.15f;
    } else if (upg.suspension >= 2) {
        travel *= 1.30f;
        stiff *= 1.15f;
        damp *= 1.25f;
    }

    float comp_eq = kGravity / stiff;
    const float max_eq = travel * 0.45f;
    if (comp_eq > max_eq) {
        comp_eq = max_eq;
        stiff = kGravity / std::max(4.f, comp_eq);
    }
    const float nw = static_cast<float>(std::max(1, nwheels));
    sp.travel = travel;
    sp.comp_eq = comp_eq;
    sp.k_spring = stiff / nw;
    sp.k_damp = (damp * 1.9f * std::sqrt(stiff)) / nw;
    return sp;
}

struct SurfaceProps {
    float mu = 1.0f;
    float roll_drag = 1.0f;
    float soft_bog = 0.0f;
};

SurfaceProps surface_props(const GroundSample& g, const VehicleDef& def, const UpgradeLevels& upg) {
    const float wet = clampf(std::isfinite(g.wet) ? g.wet : 0.f, 0.f, 1.f);
    const float snow = clampf(std::isfinite(g.snow) ? g.snow : 0.f, 0.f, 1.f);

    float dry_mu = 1.0f, wet_mu = 0.72f, drag = 1.0f;
    float off_grip = 0.0f, off_drag = 0.0f, bog = 0.0f;

    switch (g.surface) {
    case Surface::Asphalt:
        dry_mu = 1.00f; wet_mu = 0.72f; drag = 1.00f + 0.05f * wet;
        off_grip = 0.06f * wet; off_drag = 0.0f; bog = 0.0f;
        break;
    case Surface::Cobbles:
        dry_mu = 0.90f; wet_mu = 0.68f; drag = 1.04f;
        off_grip = 0.05f; off_drag = 0.0f; bog = 0.0f;
        break;
    case Surface::Gravel:
        dry_mu = 0.78f; wet_mu = 0.68f; drag = 1.18f;
        off_grip = 0.14f; off_drag = 0.10f; bog = 0.12f;
        break;
    case Surface::Grass:
        dry_mu = 0.68f; wet_mu = 0.54f; drag = 1.32f;
        off_grip = 0.22f; off_drag = 0.22f; bog = 0.28f;
        break;
    case Surface::Sand:
        dry_mu = 0.56f; wet_mu = 0.56f; drag = 1.55f;
        off_grip = 0.28f; off_drag = 0.35f; bog = 0.62f;
        break;
    case Surface::Snow:
        dry_mu = 0.52f; wet_mu = 0.52f; drag = 1.40f;
        off_grip = 0.26f; off_drag = 0.25f; bog = 0.55f;
        break;
    case Surface::Water:
        dry_mu = 0.40f; wet_mu = 0.40f; drag = 2.40f;
        off_grip = 0.10f; off_drag = 0.10f; bog = 0.80f;
        break;
    }

    float mu = dry_mu + (wet_mu - dry_mu) * wet;
    if (snow > 0.f && g.surface != Surface::Snow && g.surface != Surface::Water) {
        mu = mu + (0.52f - mu) * snow;
        drag = drag + (1.40f - drag) * snow;
        off_grip = off_grip + (0.26f - off_grip) * snow;
        off_drag = off_drag + (0.25f - off_drag) * snow;
        bog = bog + (0.55f - bog) * snow;
    }

    float off_skill = clampf(def.handling.offroad_grip / 0.30f, 0.f, 1.2f);
    if (def.handling.drive == DriveType::AWD) off_skill = std::max(off_skill, 0.45f) + 0.15f;
    if (upg.tyres == 2) off_skill += 0.80f;
    off_skill = clampf(off_skill, 0.f, 1.30f);

    if (upg.tyres == 1) {
        if (g.surface == Surface::Asphalt || g.surface == Surface::Cobbles) mu += 0.14f;
        else if (g.surface == Surface::Sand || g.surface == Surface::Snow) mu -= 0.05f;
    } else if (upg.tyres == 2) {
        if (g.surface == Surface::Asphalt) mu -= 0.04f;
    }

    mu += off_grip * std::min(1.0f, off_skill);
    drag = std::max(0.85f, drag - off_drag * std::min(1.0f, off_skill));
    const float rem_bog = bog * std::max(0.f, 1.0f - off_skill);

    return {clampf(mu, 0.25f, 1.65f), drag, rem_bog};
}

struct Probe2D { float lx, lz; };

// 6 outer box probes suffice for 1024-unit TR1 wall/ceiling sector queries
int build_wall_probes(const VehicleDef& def, Probe2D out[6]) {
    const float hw = std::max(60.f, def.body.half_width - 10.f);
    const float fr = std::max(120.f, def.body.front - 15.f);
    const float rr = std::max(120.f, def.body.rear - 15.f);
    out[0] = {-hw,  fr};
    out[1] = {0.f,  fr};
    out[2] = { hw,  fr};
    out[3] = {-hw, -rr};
    out[4] = {0.f, -rr};
    out[5] = { hw, -rr};
    return 6;
}

// Dense leading-face solid probes (<= 38 u spacing on moving edges so 55 u-wide posts never slip through)
int build_solid_probes(const VehicleDef& def, float v_fwd, float v_lat, float dyaw, Probe2D out[192]) {
    const float hw = std::max(60.f, def.body.half_width - 10.f);
    const float fr = std::max(120.f, def.body.front - 15.f);
    const float rr = std::max(120.f, def.body.rear - 15.f);
    int n = 0;

    auto add_span = [&](float x0, float z0, float x1, float z1, float max_step) {
        const float len = std::hypot(x1 - x0, z1 - z0);
        const int segs = std::max(1, std::min(72, static_cast<int>(std::ceil(len / max_step))));
        for (int i = 0; i <= segs && n < 192; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            out[n++] = {x0 + (x1 - x0) * t, z0 + (z1 - z0) * t};
        }
    };

    const bool rotating = (std::fabs(dyaw) > 0.002f);
    const bool fwd = (v_fwd >= -1.0f) || rotating;
    const bool rev = (v_fwd <= 1.0f) || rotating;
    const bool right = (v_lat > 1.0f) || rotating;
    const bool left = (v_lat < -1.0f) || rotating;

    if (fwd) add_span(-hw, fr, hw, fr, 38.f);
    if (rev) add_span(-hw, -rr, hw, -rr, 38.f);
    if (right) add_span(hw, -rr, hw, fr, 38.f);
    if (left)  add_span(-hw, -rr, -hw, fr, 38.f);

    if (n == 0) {
        out[n++] = {0.f, fr};
        out[n++] = {0.f, -rr};
    }
    return n;
}

bool ground_blocked(const GroundSample& g, float ref_y, float kerb_climb, float clearance, bool on_ground) {
    if (g.wall || g.barrier_water) return true;
    if (g.floor < ref_y - kerb_climb) return true;
    if (g.steep && g.floor < ref_y - 16.f) return true;
    if (on_ground && g.floor > ref_y + 2600.f) return true;
    // Ceiling clearance check (+Y grows downward; clearance is required headroom above floor/chassis)
    const float head_ref = std::min(ref_y, g.floor);
    if (std::isfinite(g.ceiling) && g.ceiling > head_ref - clearance) return true;
    return false;
}

void shift_out_sector(WorldQuery& w, float ref_y, float kerb_climb, float clearance, bool on_ground,
                      float ox, float oz, float nx, float nz, float& sx, float& sz) {
    sx = sz = 0.f;
    const int cx = cell_of(ox), cz = cell_of(oz), dx = cell_of(nx), dz = cell_of(nz);
    const float bx = dx > cx ? (cx + 1) * 1024.0f - 2.f : cx * 1024.0f + 2.f;
    const float bz = dz > cz ? (cz + 1) * 1024.0f - 2.f : cz * 1024.0f + 2.f;
    if (dx == cx && dz == cz) {
        sx = ox - nx;
        sz = oz - nz;
    } else if (dz == cz) {
        sx = bx - nx;
    } else if (dx == cx) {
        sz = bz - nz;
    } else {
        const bool along_z = ground_blocked(w.at(ox, ref_y, nz), ref_y, kerb_climb, clearance, on_ground);
        const bool along_x = ground_blocked(w.at(nx, ref_y, oz), ref_y, kerb_climb, clearance, on_ground);
        if (along_z) sz = bz - nz;
        if (along_x) sx = bx - nx;
        if (!along_z && !along_x) {
            if (std::fabs(bx - nx) < std::fabs(bz - nz)) sx = bx - nx;
            else sz = bz - nz;
        }
    }
}

void update_transmission(SimState& s, const Input& in, const VehicleDef& def,
                         const DriveEffects& dmg, float v_eff, bool any_ground, bool burnout_hold, float dt_ticks) {
    const int max_gears = std::max(1, std::min(def.engine.gears, 8));
    if (def.archetype == Archetype::Pedal) {
        s.gear = 1;
        s.rpm = def.engine.idle_rpm + std::fabs(s.speed) * 12.f;
        s.turbo_boost = 0.f;
        s.rev_cut = false;
        s.backfire_pop = false;
        return;
    }

    if (s.shift_ticks > 0) --s.shift_ticks;
    s.rev_cut = false;
    s.backfire_pop = false;

    if (dmg.stalled || dmg.fire_stage >= FireStage::FullFire) {
        s.rpm = approach(s.rpm, 0.f, 450.f * dt_ticks);
        s.turbo_boost = approach(s.turbo_boost, 0.f, 0.25f * dt_ticks);
        return;
    }

    const float idle = clampf(def.engine.idle_rpm, 50.f, 5000.f);
    const float red = std::max(idle + 500.f, clampf(def.engine.redline_rpm, 500.f, 25000.f));
    const float span = red - idle;

    if (burnout_hold) {
        s.gear = 1;
        const float want = idle + span * (0.65f + 0.30f * in.gas);
        s.rpm = approach(s.rpm, want, 750.f * dt_ticks);
        s.turbo_boost = approach(s.turbo_boost, def.engine.turbo * in.gas, 0.12f * dt_ticks);
        return;
    }

    if (s.speed < -2.f) {
        s.gear = 0;
        const float rev_cap = std::max(10.f, def.handling.reverse_speed);
        const float rev_frac = clampf(std::fabs(s.speed) / rev_cap, 0.f, 1.f);
        const float want = idle + span * 0.55f * rev_frac;
        s.rpm = approach(s.rpm, want, 550.f * dt_ticks);
        s.turbo_boost = approach(s.turbo_boost, 0.f, 0.15f * dt_ticks);
        return;
    }

    if (s.gear < 1) s.gear = 1;
    if (s.gear > max_gears) s.gear = max_gears;

    auto gear_top_frac = [&](int g) -> float {
        if (max_gears == 1) return 1.09f;
        const float t = static_cast<float>(g - 1) / static_cast<float>(max_gears - 1);
        return 0.24f + 0.85f * std::pow(t, 1.15f);
    };

    const float v_norm = clampf(std::fabs(s.speed) / std::max(20.f, v_eff), 0.f, 1.35f);
    const float cur_top = gear_top_frac(s.gear);

    if (s.shift_ticks == 0 && (v_norm > 0.02f || in.gas > 0.05f)) {
        if (s.gear < max_gears && v_norm / cur_top > 0.93f) {
            ++s.gear;
            s.shift_ticks = 4;
        } else if (s.gear > 1 && v_norm / gear_top_frac(s.gear - 1) < 0.72f) {
            --s.gear;
            s.shift_ticks = 3;
        }
    }

    float want_rpm = idle + span * clampf(v_norm / gear_top_frac(s.gear), 0.f, 1.06f);
    if (s.gear == 1) want_rpm = std::max(want_rpm, idle + span * 0.35f * in.gas);
    if (!any_ground && in.gas > 0.1f) want_rpm += span * 0.28f * in.gas;

    if (want_rpm >= red * 0.985f && in.gas > 0.25f) {
        s.rev_cut = true;
        want_rpm = red * (0.94f + 0.04f * std::sin(s.wheel_spin[0] * 0.05f));
    }

    const float prev_rpm = s.rpm;
    s.rpm = approach(s.rpm, clampf(want_rpm, idle, red * 1.02f), 620.f * dt_ticks);

    if (def.engine.turbo > 0.f) {
        const float rpm_frac = clampf((s.rpm - idle) / span, 0.f, 1.f);
        const float want_boost = (in.gas > 0.15f && s.shift_ticks == 0)
            ? def.engine.turbo * clampf((rpm_frac - 0.25f) / 0.65f, 0.f, 1.f) * in.gas
            : 0.f;
        const float rate = (want_boost > s.turbo_boost) ? 0.09f : 0.22f;
        s.turbo_boost = approach(s.turbo_boost, want_boost, rate * dt_ticks);
    } else {
        s.turbo_boost = 0.f;
    }

    if (def.engine.backfire > 0.05f) {
        const float rpm_frac = (prev_rpm - idle) / span;
        if (rpm_frac > 0.55f && ((in.gas < 0.08f && s.speed > 40.f) || s.shift_ticks == 3)) {
            const float mix = clampf(std::fabs(s.x) * 0.01f + std::fabs(s.z) * 0.01f + s.rpm, 0.f, 1e6f);
            const unsigned h = static_cast<unsigned>(mix) & 15u;
            if (h < static_cast<unsigned>(def.engine.backfire * 10.f + 1.f)) {
                s.backfire_pop = true;
            }
        }
    }
}

void step_one_tick(SimState& s, const Input& in, WorldQuery& w, const VehicleDef& def,
                   const UpgradeLevels& upg, const DriveEffects& dmg,
                   float slipstream_factor, float tick_dt) {
    const WheelGeom wg = compute_wheels(def);
    const SuspParams sp = compute_susp(def, upg, wg.count);
    const bool two_wheel = (def.archetype == Archetype::TwoWheel || def.archetype == Archetype::Pedal);

    const float safe_top = clampf(std::isfinite(def.handling.top_speed) ? def.handling.top_speed : 215.f, 5.f, 1000.f);
    const float safe_rev = clampf(std::isfinite(def.handling.reverse_speed) ? def.handling.reverse_speed : 48.f, 0.f, 300.f);
    const float safe_accel = clampf(std::isfinite(def.handling.accel) ? def.handling.accel : 4.2f, 0.1f, 100.f);
    const float safe_brake = clampf(std::isfinite(def.handling.brake) ? def.handling.brake : 7.0f, 0.1f, 100.f);
    const float safe_coast = clampf(std::isfinite(def.handling.coast) ? def.handling.coast : 0.55f, 0.f, 20.f);
    const float safe_aero = clampf(std::isfinite(def.handling.aero_drag) ? def.handling.aero_drag : 0.25f, 0.01f, 2.f);
    const float safe_sdrop = clampf(std::isfinite(def.handling.steer_speed_drop) ? def.handling.steer_speed_drop : 0.55f, 0.f, 5.f);
    const float safe_steer_deg = clampf(std::isfinite(def.handling.steer_deg) ? def.handling.steer_deg : 30.f, 1.f, 75.f);
    const float safe_grip = clampf(std::isfinite(def.handling.grip) ? def.handling.grip : 0.95f, 0.1f, 5.f);
    const float safe_clearance = clampf(std::isfinite(def.body.clearance) ? def.body.clearance : def.body.height, 10.f, 10000.f);
    const float safe_height = clampf(std::isfinite(def.body.height) ? def.body.height : 700.f, 10.f, 10000.f);
    const float safe_mass = clampf(std::isfinite(def.body.mass_kg) ? def.body.mass_kg : 1400.f, 5.f, 200000.f);

    // Slipstream & Nitrous with recharge hysteresis (>= 20% to re-engage) and proportional final tick
    s.slipstream = approach(s.slipstream, clampf(std::isfinite(slipstream_factor) ? slipstream_factor : 0.f, 0.f, 1.f), 0.15f * tick_dt);

    const bool can_nitrous = (upg.nitrous > 0 && def.caps.can_upgrade_power &&
                              !dmg.stalled && dmg.fire_stage < FireStage::FullFire && !s.coasting_empty);
    float nitrous_frac = 0.f;
    const float n_drain = (25.0f / 30.0f) * tick_dt;
    const bool n_want = can_nitrous && in.nitrous && in.gas > 0.20f;
    if (n_want && ((s.nitrous_on && s.nitrous_charge > 1e-4f) || (!s.nitrous_on && s.nitrous_charge >= 20.f))) {
        s.nitrous_on = true;
        nitrous_frac = clampf(s.nitrous_charge / std::max(1e-4f, n_drain), 0.f, 1.f);
        s.nitrous_charge = std::max(0.f, s.nitrous_charge - n_drain);
    } else {
        s.nitrous_on = false;
        if (upg.nitrous > 0) {
            s.nitrous_charge = std::min(100.f, s.nitrous_charge + (6.0f / 30.0f) * tick_dt);
        }
    }

    // Bunny-hop charge & release (bicycle / 2-wheeler)
    bool any_ground_init = false;
    for (int i = 0; i < wg.count; ++i) any_ground_init = any_ground_init || s.wheel_ground[i];
    if (s.hop_land_ticks > 0) --s.hop_land_ticks;

    if (def.handling.hop_impulse > 0.f && def.handling.hop_charge_ticks > 0) {
        if (any_ground_init && std::fabs(s.roll) <= 1.25f) {
            if (in.hop) {
                if (s.hop_charge < def.handling.hop_charge_ticks) ++s.hop_charge;
            } else if (s.hop_charge > 0) {
                const float frac = static_cast<float>(s.hop_charge) / static_cast<float>(def.handling.hop_charge_ticks);
                const float impulse = def.handling.hop_impulse * (0.5f + 0.5f * frac);
                s.vy = -impulse;
                for (int i = 0; i < 4; ++i) {
                    s.wheel_ground[i] = false;
                    s.wheel_comp[i] = 0.f;
                }
                s.hop_charge = 0;
            }
        } else {
            s.hop_charge = 0;
        }
    }

    // Upgrade multipliers
    float upg_power = 1.0f;
    float upg_top = 1.0f;
    if (def.caps.can_upgrade_power) {
        if (upg.engine == 1) { upg_power = 1.12f; upg_top = 1.12f; }
        else if (upg.engine >= 2) { upg_power = 1.24f; upg_top = 1.24f; }
    }
    const float nitrous_top = 1.0f + 0.14f * nitrous_frac;
    const float nitrous_accel = 1.0f + 0.30f * nitrous_frac;
    const float brake_upg = (upg.brakes == 0) ? 1.0f : (upg.brakes == 1 ? 1.14f : 1.28f);
    const bool has_abs = def.handling.abs || (upg.brakes >= 1);
    const float v_eff = std::max(10.f, safe_top * clampf(dmg.top_mul, 0.05f, 2.f) * upg_top * nitrous_top);

    // Subdivide by BOTH horizontal and vertical travel (keeps travel <= 30 u per substep, up to 960 u a tick)
    const float v_horiz = std::max(std::fabs(s.speed), std::hypot(s.vx, s.vz));
    const float v_vert = std::fabs(s.vy) + kGravity;
    const float travel_est = std::max(v_horiz, v_vert) * tick_dt;
    const int substeps = std::max(1, std::min(32, static_cast<int>(std::ceil(travel_est / 30.0f))));
    const float dt_sub = tick_dt / static_cast<float>(substeps);

    Probe2D wall_probes[6];
    const int wall_probe_count = build_wall_probes(def, wall_probes);
    bool any_burnout_hold = false;

    for (int sub = 0; sub < substeps; ++sub) {
        const float old_yaw = s.yaw;
        const float sn = std::sin(old_yaw);
        const float cs = std::cos(old_yaw);
        const bool overturned = (std::fabs(s.roll) > 1.25f || std::fabs(s.pitch) > 1.25f);

        bool was_airborne = true;
        for (int i = 0; i < wg.count; ++i) {
            if (s.wheel_ground[i]) { was_airborne = false; break; }
        }
        // Separate the rise of the road from spring compression. Otherwise
        // the front bump stops launch the body and unload the driven axle
        // before the pitch spring can follow even a continuous ramp.
        GroundSample tyres[4]{};
        const bool car = def.archetype == Archetype::Car;
        bool support = car && !overturned && wg.count == 4 && !s.submerged;
        const float road_step = support ? std::hypot(s.x - s.road_x, s.z - s.road_z) : 0.f;
        bool follow = support && s.road_valid && road_step > .01f && road_step <= 40.f;
        float rise[4]{};
        if (!overturned) {
            for (int i = 0; i < wg.count; ++i) {
                const float lx = wg.pos[i].x, lz = wg.pos[i].z;
                const float py = s.y - lz * std::sin(s.pitch) + lx * std::sin(s.roll);
                const auto& g = tyres[i] = w.at(s.x + lx*cs + lz*sn, py, s.z - lx*sn + lz*cs);
                support &= !g.wall && !g.steep && !g.barrier_water && !g.swimmable_water &&
                           std::fabs(py - g.floor) <= sp.travel;
                rise[i] = s.road_y[i] - g.floor;
                follow &= s.wheel_ground[i] && rise[i] >= -1.f && rise[i] <= .55f*road_step + 1.f;
                s.road_y[i] = g.floor;
            }
        }
        s.road_valid = support;
        s.road_x = s.x;
        s.road_z = s.z;
        if (follow && support) {
            const float front = .5f*(rise[0]+rise[1]), rear = .5f*(rise[2]+rise[3]);
            const float delta = (front-rear) / wg.wheelbase;
            if (front+rear > 0.f && std::fabs(rise[0]-rise[1]) <= 3.f && std::fabs(rise[2]-rise[3]) <= 3.f) {
                s.y -= front - wg.pos[0].z*delta;
                s.pitch = std::asin(clampf(std::sin(s.pitch)+delta, -.9f, .9f));
            }
        }
        const float prev_y = s.y;
        const float prev_vy = s.vy;

        // 1. Sample wheels (or roof when overturned)
        float fz_w[4] = {};
        float mu_w[4] = {};
        float drag_w[4] = {};
        float bog_w[4] = {};
        float eff_floor_w[4] = {};
        float sum_fz = 0.f;
        int grounded_cnt = 0;
        float yf = 0.f, yr = 0.f, yl = 0.f, yright = 0.f;
        int nf = 0, nr = 0, nl = 0, nright = 0;
        bool any_swim_water = false;
        float min_ceiling = -1e9f;
        bool has_ceiling = false;

        if (!overturned) {
            for (int i = 0; i < wg.count; ++i) {
                const float lx = wg.pos[i].x;
                const float lz = wg.pos[i].z;
                const float plane_y = prev_y - lz * std::sin(s.pitch) + lx * std::sin(s.roll);
                const GroundSample& g = tyres[i];
                if (g.swimmable_water) any_swim_water = true;
                if (!g.wall && std::isfinite(g.ceiling)) {
                    min_ceiling = has_ceiling ? std::max(min_ceiling, g.ceiling) : g.ceiling;
                    has_ceiling = true;
                }

                // Detect a crossed/landing floor BEFORE kerb rejection so fast vertical falls never tunnel
                const bool landing_onto = (!g.wall && s.vy >= 0.f && prev_y <= g.floor + sp.travel + 48.f);
                const bool climbable = (!g.wall && g.floor >= plane_y - def.handling.kerb_climb - sp.travel);
                const float floor_y = (landing_onto || climbable) ? g.floor : plane_y;

                // Damaged/flat tyres have shorter reach -> effective contact floor shifts downward (+Y) by wheel_drop[i]
                const float eff_floor = floor_y + std::max(0.f, dmg.wheel_drop[i]);
                eff_floor_w[i] = eff_floor;

                const float raw_comp = sp.comp_eq + (plane_y - eff_floor);
                const float prev_comp = s.wheel_comp[i];
                const float new_comp = clampf(raw_comp, 0.f, sp.travel);
                const float dcomp_dt = clampf((new_comp - prev_comp) / dt_sub, -18.f, 18.f);

                if (raw_comp > 0.f) {
                    const float fz = std::max(0.f, sp.k_spring * new_comp + sp.k_damp * dcomp_dt);
                    fz_w[i] = fz;
                    sum_fz += fz;
                    s.wheel_ground[i] = true;
                    ++grounded_cnt;
                    const SurfaceProps sprop = surface_props(g, def, upg);
                    mu_w[i] = sprop.mu * clampf(dmg.wheel_grip[i], 0.05f, 2.f);
                    drag_w[i] = sprop.roll_drag;
                    bog_w[i] = sprop.soft_bog;
                } else {
                    s.wheel_ground[i] = false;
                }
                s.wheel_comp[i] = new_comp;

                // A lightly unloaded tyre still has a road underneath it.
                // Feeding its body height back as ground height turns
                // acceleration squat into a steeper hill every substep.
                const bool nearby = def.archetype != Archetype::Pedal && !g.wall &&
                                    eff_floor - plane_y <= sp.travel;
                const float track_y = (s.wheel_ground[i] || nearby) ? eff_floor : plane_y;
                if (lz >= 0.f) { yf += track_y; ++nf; } else { yr += track_y; ++nr; }
                if (lx < 0.f)  { yl += track_y; ++nl; } else if (lx > 0.f) { yright += track_y; ++nright; }
            }
            for (int i = wg.count; i < 4; ++i) {
                s.wheel_ground[i] = false;
                s.wheel_comp[i] = 0.f;
                s.wheel_slip[i] = 0.f;
            }
        } else {
            // Overturned hull rests on roof/side: wheels do not contact or drive
            for (int i = 0; i < 4; ++i) {
                s.wheel_ground[i] = false;
                s.wheel_comp[i] = 0.f;
                s.wheel_slip[i] = 0.f;
            }
        }

        // Check center sample for deep water / ceiling / overturned roof floor
        bool center_sampled = false;
        GroundSample center_g{};
        auto get_center = [&]() -> const GroundSample& {
            if (!center_sampled) {
                center_g = w.at(s.x, prev_y, s.z);
                center_sampled = true;
            }
            return center_g;
        };

        if (overturned || grounded_cnt == 0 || s.vy < -1.f || any_swim_water) {
            const GroundSample& cg = get_center();
            if (cg.swimmable_water) any_swim_water = true;
            if (!cg.wall && std::isfinite(cg.ceiling)) {
                min_ceiling = has_ceiling ? std::max(min_ceiling, cg.ceiling) : cg.ceiling;
                has_ceiling = true;
            }
        }

        const bool any_ground = (grounded_cnt > 0);
        if (was_airborne && any_ground && prev_vy > 14.f) {
            s.landed_vy = std::max(s.landed_vy, prev_vy);
            if (def.archetype == Archetype::Pedal) s.hop_land_ticks = 6;
        }

        // Integrate vertical motion with hard bump-stop floor projection & ceiling clamp
        float ay = kGravity - sum_fz;
        if (any_swim_water) {
            s.submerged = true;
            ay -= s.vy * 0.28f;
        }
        s.vy = clampf(s.vy + ay * dt_sub, -160.f, 160.f);
        s.y += s.vy * dt_sub;

        if (!overturned) {
            // Project out of floor crossing / suspension bottoming so high-vy falls never tunnel
            float max_pen = 0.f;
            bool touched_floor = false;
            const float bump_margin = std::max(4.f, sp.travel - sp.comp_eq);
            for (int i = 0; i < wg.count; ++i) {
                const float lx = wg.pos[i].x, lz = wg.pos[i].z;
                const float new_plane_y = s.y - lz * std::sin(s.pitch) + lx * std::sin(s.roll);
                const float prev_plane_y = prev_y - lz * std::sin(s.pitch) + lx * std::sin(s.roll);
                const float ef = eff_floor_w[i];
                const bool crossed = (prev_plane_y <= ef + bump_margin && new_plane_y > ef + bump_margin);
                const float pen = new_plane_y - (ef + bump_margin);
                if (crossed || (s.wheel_ground[i] && pen > 0.f)) {
                    max_pen = std::max(max_pen, pen);
                    touched_floor = true;
                    s.wheel_ground[i] = true;
                    s.wheel_comp[i] = sp.travel;
                }
            }
            if (touched_floor && max_pen > 0.f) {
                s.y -= max_pen;
                if (was_airborne && prev_vy > 14.f) {
                    s.landed_vy = std::max(s.landed_vy, prev_vy);
                    if (def.archetype == Archetype::Pedal) s.hop_land_ticks = 6;
                }
                if (s.vy > 0.f) s.vy = 0.f; // consume landing velocity once on bump-stop
            }
        } else {
            const GroundSample& cg = get_center();
            if (!cg.wall && s.y > cg.floor) {
                if (prev_vy > 14.f) s.landed_vy = std::max(s.landed_vy, prev_vy);
                s.y = cg.floor;
                if (s.vy > 0.f) s.vy = 0.f;
            }
        }

        // Ceiling clamp on upward motion (hops / blast lift)
        if (has_ceiling && (s.y - safe_height) < min_ceiling) {
            s.y = min_ceiling + safe_height;
            if (s.vy < 0.f) s.vy = 0.f;
        }

        const float grade = (nf && nr) ? std::atan2(yr/nr - yf/nf, wg.wheelbase) : 0.f;
        const float bank = (nl && nright) ? std::atan2(yright/nright - yl/nl, wg.track) : 0.f;
        // Wheel probes use horizontal offsets, but the plane uses sin(pitch).
        const float road_pitch = car && nf && nr
            ? std::asin(clampf((yr/nr - yf/nf) / wg.wheelbase, -.8f, .8f)) : grade;
        // Stationary parked fast path: settled on flat ground with zero input -> skip hull sweeps
        const bool stationary_idle =
            any_ground && !was_airborne && !overturned && !s.submerged &&
            std::hypot(s.vx, s.vz) < 0.05f && std::fabs(s.vy) < 0.5f &&
            std::fabs(s.yaw_rate) < 1e-4f && in.gas < 0.02f && in.brake < 0.02f &&
            !in.hop && !in.handbrake && std::fabs(in.steer) < 0.02f;
        if (stationary_idle) {
            s.vx = s.vz = s.speed = s.yaw_rate = 0.f;
            for (int i = 0; i < 4; ++i) s.wheel_slip[i] = 0.f;
            const float att_blend = 1.0f - std::pow(0.74f, dt_sub);
            s.pitch += (road_pitch - s.pitch) * att_blend;
            if (!two_wheel) s.roll += (bank - s.roll) * att_blend;
            break;
        }

        // Apply deep-water horizontal drag regardless of tyre contact
        if (s.submerged) {
            const float spd = std::hypot(s.vx, s.vz);
            if (spd > 0.1f) {
                const float decel = std::min(spd, (spd * 0.14f + 2.5f) * dt_sub);
                const float scale = (spd - decel) / spd;
                s.vx *= scale;
                s.vz *= scale;
            }
        }

        // Overturned roof slide: disable wheel drive/steering and preserve inverted attitude
        if (overturned) {
            const float spd = std::hypot(s.vx, s.vz);
            const GroundSample& cg = get_center();
            const bool roof_on_ground = (!cg.wall && s.y >= cg.floor - 20.f);
            if (roof_on_ground && spd > 0.05f) {
                const float decel = std::min(spd, 2.4f * dt_sub);
                const float keep = (spd - decel) / spd;
                s.vx *= keep;
                s.vz *= keep;
            }
            s.yaw_rate *= std::pow(0.92f, dt_sub);
            s.yaw = wrap_angle(s.yaw + s.yaw_rate * dt_sub);
            s.speed = s.vx * std::sin(s.yaw) + s.vz * std::cos(s.yaw);
            // Settle onto inverted/side resting angle (never auto-righting to 0)
            const float rest_roll = (std::fabs(s.roll) > 2.0f)
                ? (s.roll >= 0.f ? kPi : -kPi)
                : (s.roll >= 0.f ? kPi * 0.5f : -kPi * 0.5f);
            const float att_b = 1.0f - std::pow(0.85f, dt_sub);
            s.roll += (rest_roll - s.roll) * att_b;
            s.x += s.vx * dt_sub;
            s.z += s.vz * dt_sub;
            continue;
        }

        // 2. Per-wheel load shares, steering, longitudinal drive/brakes & lateral cornering
        const float nom_fz = kGravity / static_cast<float>(wg.count);
        float load_w[4] = {};
        float total_load = 0.f;
        float driven_load_mu = 0.f;
        int driven_total_cnt = 0;
        float avg_mu = 0.f, avg_drag = 0.f, avg_bog = 0.f;
        float left_mu_sum = 0.f, right_mu_sum = 0.f;
        float left_load = 0.f, right_load = 0.f;

        for (int i = 0; i < wg.count; ++i) {
            if (wg.driven[i]) ++driven_total_cnt;
            if (!s.wheel_ground[i]) continue;
            load_w[i] = clampf(fz_w[i] / std::max(0.1f, nom_fz), 0.15f, 2.2f);
            total_load += load_w[i];
            avg_mu += mu_w[i] * load_w[i];
            avg_drag += drag_w[i] * load_w[i];
            avg_bog += bog_w[i] * load_w[i];
            if (wg.driven[i]) driven_load_mu += load_w[i] * mu_w[i];
            if (wg.pos[i].x < 0.f) {
                left_mu_sum += load_w[i] * mu_w[i];
                left_load += load_w[i];
            } else if (wg.pos[i].x > 0.f) {
                right_mu_sum += load_w[i] * mu_w[i];
                right_load += load_w[i];
            }
        }
        if (total_load > 1e-4f) {
            avg_mu /= total_load;
            avg_drag /= total_load;
            avg_bog /= total_load;
        } else {
            avg_drag = 1.0f;
        }
        const float load_share = clampf(total_load / static_cast<float>(wg.count), 0.f, 1.15f);
        const float driven_share = (driven_total_cnt > 0)
            ? clampf(driven_load_mu / static_cast<float>(driven_total_cnt), 0.f, 1.45f)
            : 0.f;

        const float steer_rate = (std::fabs(in.steer) > std::fabs(s.steer) && in.steer * s.steer >= 0.f) ? 0.16f : 0.28f;
        const float slop_mul = 1.0f - clampf(dmg.steer_slop, 0.f, 0.75f);
        // At speed the wheel goes over more slowly: a tap of a key is a lane, not a ditch. Back to the middle as quick as ever.
        const float calm = in.steer * s.steer >= 0.f && std::fabs(in.steer) > std::fabs(s.steer)
            ? 1.f - 0.45f * clampf((std::hypot(s.vx, s.vz) - 180.f) / 260.f, 0.f, 1.f) : 1.f;
        s.steer = approach(s.steer, in.steer, steer_rate * calm * slop_mul * dt_sub);

        const float v_fwd_0 = s.vx * sn + s.vz * cs;
        const float v_lat_0 = s.vx * cs - s.vz * sn;
        float v_fwd = v_fwd_0;
        float v_lat = v_lat_0;

        float wheel_slip_sub[4] = {};
        bool wheel_locked[4] = {};
        float wheel_spin_extra[4] = {};

        const bool engine_alive = (!dmg.stalled && !dmg.misfire_cut && dmg.fire_stage < FireStage::FullFire &&
                                   dmg.fire_stage != FireStage::Flooded && dmg.fire_stage != FireStage::Wrecked);
        const bool burnout_hold = (any_ground && driven_share > 0.05f && engine_alive &&
                                   def.archetype != Archetype::Pedal && in.handbrake && in.gas > 0.45f &&
                                   std::fabs(v_fwd) < 22.f);
        if (burnout_hold) any_burnout_hold = true;

        if (any_ground) {
            // Normalized drag matching docs/VEHICLES.md:153: (coast + accel * 0.85 * aero_drag * (v/v_eff)^2) * surface_drag
            const float slip_drag_mul = 1.0f - 0.12f * s.slipstream;
            const float drag_at_top = safe_coast + safe_accel * 0.85f * safe_aero;
            const float v_ratio = std::fabs(v_fwd) / v_eff;
            const float a_roll = safe_coast + dmg.drag_add * 2.5f;
            const float a_aero = (safe_accel * 0.85f * safe_aero) * (v_ratio * v_ratio) * slip_drag_mul;
            const float a_bog = avg_bog * safe_accel * (0.55f + 1.85f * (std::fabs(v_fwd) / 150.f));
            const float a_long_drag = (a_roll + a_aero) * avg_drag + a_bog;

            bool braking = false;
            if (in.brake > 0.05f) {
                if (v_fwd > 1.5f) {
                    braking = true;
                    s.back_wait = 0;
                    const float grip_cap = safe_brake * brake_upg * dmg.brake_mul * std::max(0.25f, avg_mu * safe_grip) * load_share;
                    const float req = safe_brake * brake_upg * dmg.brake_mul * in.brake * (0.78f + 0.22f * avg_mu) * load_share;
                    float decel = req;
                    if (has_abs) {
                        if (in.brake > 0.72f && v_fwd > 14.f) s.abs_active = true;
                        decel = std::min(req, grip_cap * 0.96f);
                    } else if (in.brake > 0.85f && v_fwd > 16.f) {
                        s.locked_brakes = true;
                        decel = std::min(req, grip_cap * 0.76f);
                        for (int i = 0; i < wg.count; ++i) {
                            if (wg.steers[i] && s.wheel_ground[i]) {
                                wheel_locked[i] = true;
                                wheel_slip_sub[i] = 0.88f;
                            }
                        }
                    } else {
                        decel = std::min(req, grip_cap * 0.92f);
                    }
                    v_fwd = std::max(0.f, v_fwd - decel * dt_sub);
                } else if (in.gas < 0.05f && engine_alive && driven_share > 0.05f) {
                    if (sub == 0 && s.back_wait < 60) ++s.back_wait;
                    if (s.back_wait >= 6 && safe_rev > 0.f) {
                        const float rev_accel = std::min(2.4f, safe_accel * 0.65f) * dmg.power_mul * in.brake * std::min(1.f, driven_share);
                        v_fwd = std::max(-safe_rev * dmg.top_mul, v_fwd - rev_accel * dt_sub);
                    }
                }
            } else if (sub == 0) {
                s.back_wait = 0;
            }

            if (burnout_hold) {
                // Holding gas + handbrake at low speed holds chassis via brakes while spinning driven tyres
                v_fwd = approach(v_fwd, 0.f, (safe_brake * 0.85f + def.handling.handbrake) * dt_sub);
                for (int i = 0; i < wg.count; ++i) {
                    if (wg.driven[i] && s.wheel_ground[i]) {
                        wheel_slip_sub[i] = 0.95f;
                        wheel_spin_extra[i] = 85.f * in.gas;
                    } else if (s.wheel_ground[i]) {
                        wheel_locked[i] = true;
                    }
                }
            } else {
                if (in.handbrake && def.archetype != Archetype::Pedal) {
                    v_fwd = approach(v_fwd, 0.f, def.handling.handbrake * std::max(0.30f, avg_mu) * load_share * dt_sub);
                    for (int i = 0; i < wg.count; ++i) {
                        if (!wg.steers[i]) {
                            wheel_locked[i] = true;
                            if (s.wheel_ground[i] && std::fabs(v_fwd) > 12.f) wheel_slip_sub[i] = 0.95f;
                        }
                    }
                }

                // Drive force strictly gated by grounded driven-wheel load & grip
                if (in.gas > 0.02f && !braking && engine_alive && driven_share > 0.01f) {
                    float drive_dt = dt_sub;
                    if (v_fwd < -0.5f) {
                        const float braking_rate = safe_brake * load_share * in.gas;
                        // If a rollback was arrested early, use the remainder
                        // of this step to pull away. Otherwise gravity undoes
                        // the stop every tick and gas never engages first gear.
                        drive_dt = car && grade > 0.f && braking_rate > 0.f
                            ? std::max(0.f,dt_sub + v_fwd/braking_rate) : 0.f;
                        v_fwd = std::min(0.f, v_fwd + braking_rate * dt_sub);
                    }
                    if (drive_dt > 0.f) {
                        const float t_u = clampf(v_fwd / v_eff, 0.f, 1.0f);
                        // A shorter first ratio and fuller midrange. Fade out
                        // smoothly before top gear. Traction and damage still
                        // cap the force at the driven wheels.
                        const float low = clampf(1.f - t_u / .85f, 0.f, 1.f);
                        const float torque = car ? 1.f + .31f * low * low * (3.f - 2.f*low) : 1.f;
                        const float a_launch = safe_accel * upg_power * nitrous_accel * torque;
                        float base_thrust = a_launch * (1.0f - t_u * t_u) + drag_at_top * (t_u * t_u);
                        if (v_fwd > v_eff * 1.08f) {
                            const float over = (v_fwd - v_eff * 1.08f) / v_eff;
                            base_thrust = drag_at_top * std::max(0.f, 1.0f - 2.5f * over);
                        }
                        if (s.shift_ticks > 2) base_thrust *= car ? .62f : .25f;
                        if (s.rev_cut) base_thrust *= 0.15f;

                        float a_drive = base_thrust * dmg.power_mul * in.gas;

                        // Per-axle traction cap based on grounded driven-wheel load and grip
                        const float drive_share = (def.handling.drive == DriveType::AWD) ? 1.25f : 0.92f;
                        const float traction_cap = safe_accel * 1.40f * safe_grip * driven_share * drive_share;
                        if (a_drive > traction_cap) {
                            const float excess = clampf((a_drive - traction_cap) / std::max(0.5f, traction_cap), 0.f, 1.f);
                            for (int i = 0; i < wg.count; ++i) {
                                if (wg.driven[i] && s.wheel_ground[i]) {
                                    wheel_slip_sub[i] = std::max(wheel_slip_sub[i], 0.45f + 0.55f * excess);
                                    wheel_spin_extra[i] = std::max(wheel_spin_extra[i], 45.f * excess);
                                }
                            }
                            a_drive = traction_cap + (a_drive - traction_cap) * 0.20f;
                        }
                        v_fwd += a_drive * drive_dt;
                    }
                }
            }

            if (std::fabs(v_fwd) > 0.01f) {
                v_fwd = approach(v_fwd, 0.f, a_long_drag * dt_sub);
            }
            const float hill = kGravity * 0.65f * std::sin(def.archetype == Archetype::Pedal ? s.pitch : grade);
            if (std::fabs(v_fwd) > 1.5f || in.gas > 0.02f || std::fabs(hill) > 1.8f) {
                v_fwd -= hill * dt_sub;
            }
            v_fwd = clampf(v_fwd, -safe_rev * 1.25f, v_eff * 1.25f);

            // Ackermann steering, lateral tyre force & corrected counter-steer drift assist
            const float abs_v = std::fabs(v_fwd);
            const float spd_norm = clampf(abs_v / safe_top, 0.f, 1.5f);
            const float spd_hi = std::max(0.f, spd_norm - 0.25f) / 0.75f;
            const float drop = 1.0f / (1.0f + safe_sdrop * spd_hi * spd_hi);
            float steer_eff = clampf(s.steer + dmg.steer_pull, -1.f, 1.f);
            if (s.locked_brakes) steer_eff *= 0.35f;
            const float steer_rad = steer_eff * (safe_steer_deg * kDegToRad) * drop;

            float eff_grip = safe_grip * std::max(0.20f, avg_mu) * load_share;
            if (abs_v > 0.70f * safe_top) eff_grip *= dmg.aero_rear_mul;
            const bool drifting = (in.handbrake && !burnout_hold && def.archetype != Archetype::Pedal && abs_v > 25.f);
            const float rear_grip_mul = drifting ? clampf(def.handling.handbrake_grip, 0.15f, 0.9f) : 1.0f;

            // Split-mu yaw nudge when left/right tyres have unequal grip under drive or braking
            float split_yaw = 0.f;
            if (wg.count >= 4 && (in.gas > 0.2f || in.brake > 0.2f)) {
                // Compare surface grip, not body roll. Equal surfaces must
                // never feed a turn back into yaw after releasing the wheel.
                const float asym = left_load > 0 && right_load > 0 ?
                    .5f * (left_mu_sum / left_load - right_mu_sum / right_load) : 0.f;
                split_yaw = asym * (in.brake > 0.2f ? -0.012f : 0.008f) * clampf(abs_v / 60.f, 0.f, 1.f);
            }

            float yaw_kin = (v_fwd / wg.wheelbase) * std::tan(steer_rad) + split_yaw;
            const bool powered = def.archetype != Archetype::Pedal;
            const bool cornering = powered && !drifting && !s.locked_brakes && !s.coasting_empty;
            const float lateral = def.archetype == Archetype::Heavy ? 10.5f : 12.4f;
            const float lat_grip_max = (cornering ? lateral : 9.5f) * eff_grip * (drifting ? 0.72f : 1.0f);
            if (abs_v > 12.f) {
                // Keep a little grip in reserve for catching an existing slide.
                // Leave steering proportional even at maximum road speed.
                const float max_yaw = lat_grip_max / abs_v * (cornering ? 0.88f : 1.f);
                if (cornering) {
                    const float response = 0.28f + 0.72f * std::fabs(steer_eff);
                    yaw_kin = clampf(yaw_kin,-max_yaw*response,max_yaw*response);
                }
                if (std::fabs(yaw_kin) > max_yaw) {
                    const float over = clampf((std::fabs(yaw_kin) - max_yaw) / std::max(0.01f, max_yaw), 0.f, 1.f);
                    for (int i = 0; i < wg.count; ++i) {
                        if (s.wheel_ground[i]) wheel_slip_sub[i] = std::max(wheel_slip_sub[i], 0.30f + 0.55f * over);
                    }
                    yaw_kin = (yaw_kin >= 0.f ? max_yaw : -max_yaw);
                }
            }

            // Counter-steer detection: right slide => v_lat < 0; steering into the skid => steer_eff < 0 (v_lat * steer_eff > 0)
            const bool opposite_lock = (v_fwd > 12.f && std::fabs(v_lat) > 0.5f && (v_lat * steer_eff > 0.f));
            const float assist = clampf(def.handling.drift_assist, 0.f, 1.f);
            if (drifting && !opposite_lock) {
                yaw_kin *= 1.45f; // entry kick brings the tail out
            }

            if (opposite_lock && assist > 0.f) {
                // Arrest spin-out faster and taper counter-yaw with remaining slip to prevent snap-oversteer
                const float slip_now = std::atan2(v_lat, std::max(12.f, abs_v));
                const float align_yaw = clampf(slip_now * 0.14f, -std::fabs(yaw_kin), std::fabs(yaw_kin));
                const float want_yaw = yaw_kin * (1.0f - assist) + align_yaw * assist;
                const float rec_blend = 1.0f - std::pow(0.55f - 0.30f * assist, dt_sub);
                s.yaw_rate += (want_yaw - s.yaw_rate) * rec_blend;
            } else {
                const float yaw_blend = 1.0f - std::pow(0.62f, dt_sub);
                s.yaw_rate += (yaw_kin - s.yaw_rate) * yaw_blend;
            }

            const float dyaw = s.yaw_rate * dt_sub;
            s.yaw = wrap_angle(s.yaw + dyaw);

            const float cdy = std::cos(dyaw), sdy = std::sin(dyaw);
            const float vf_rot = v_fwd * cdy + v_lat * sdy;
            const float vl_rot = -v_fwd * sdy + v_lat * cdy;
            v_fwd = vf_rot;
            v_lat = vl_rot;

            const float slip_angle = std::atan2(v_lat, std::max(12.f, cornering ? std::fabs(v_fwd) : abs_v));
            const float assist_rec = opposite_lock ? (1.0f + 0.65f * assist) : 1.0f;
            const float corner_stiff = 3.2f * (0.45f + 0.55f * rear_grip_mul) * assist_rec;
            const float fy_max = lat_grip_max * (0.35f + 0.65f * rear_grip_mul) * assist_rec;
            if (cornering && v_fwd>12.f && std::fabs(slip_angle)<0.78f) {
                // Cornering force acts across the velocity vector. Rotate the
                // momentum into the turn, spending only tyre scrub as heat.
                // Previously cancelling the lateral component each substep
                // also removed much of the car's forward energy in a bend.
                const float speed = std::hypot(v_fwd,v_lat);
                const float lock = clampf(std::fabs(s.yaw_rate)*speed / std::max(1.f,lat_grip_max),0.f,1.f);
                const float rate = (0.24f + 0.12f*clampf(avg_mu,0.f,1.f))*assist_rec;
                const float limit = fy_max*dt_sub/speed;
                const float correction = clampf(slip_angle*(1.f-std::exp(-rate*dt_sub)),-limit,limit);
                const float angle = slip_angle-correction;
                const float scrub = lock*lock*(0.0065f+0.0025f*spd_norm) +
                                    0.035f*std::max(0.f,std::fabs(slip_angle)-0.16f);
                const float retained = speed*std::max(0.f,1.f-scrub*dt_sub);
                v_fwd = retained*std::cos(angle);
                v_lat = retained*std::sin(angle);
            } else {
                // Lock-up, reverse, pedal cycles, broadside slides and the
                // handbrake retain dissipative friction and a loose rear axle.
                const float fy = -fy_max * std::tanh(slip_angle * corner_stiff);
                const float prev_vlat = v_lat;
                v_lat += fy * dt_sub;
                if (prev_vlat * v_lat < 0.f && !drifting) v_lat = 0.f;
                if (abs_v < 2.5f && std::fabs(v_lat) < 2.f) v_lat = 0.f;
                v_fwd *= (1.0f - 0.025f * std::fabs(std::sin(slip_angle)) * dt_sub);
            }
            const float lat_slip_mag = clampf(std::fabs(slip_angle) * 1.4f, 0.f, 1.f);
            if (lat_slip_mag > 0.12f) {
                for (int i = 0; i < wg.count; ++i) {
                    if (s.wheel_ground[i]) wheel_slip_sub[i] = std::max(wheel_slip_sub[i], lat_slip_mag);
                }
            }

            const float sn2 = std::sin(s.yaw), cs2 = std::cos(s.yaw);
            s.vx = v_fwd * sn2 + v_lat * cs2;
            s.vz = v_fwd * cs2 - v_lat * sn2;
            s.speed = v_fwd;
        } else {
            // Airborne: preserve purely inertial world XZ velocity while yaw continues spinning freely
            s.yaw_rate *= std::pow(0.97f, dt_sub);
            s.yaw = wrap_angle(s.yaw + s.yaw_rate * dt_sub);
            const float sn2 = std::sin(s.yaw), cs2 = std::cos(s.yaw);
            s.speed = s.vx * sn2 + s.vz * cs2;
        }

        // 3. Swept horizontal hull movement & collision (separate static walls/posts from dynamic vehicles)
        const float old_x = s.x, old_z = s.z;
        const float new_yaw = s.yaw;
        const float sn_old = std::sin(old_yaw), cs_old = std::cos(old_yaw);
        const float sn_new = std::sin(new_yaw), cs_new = std::cos(new_yaw);
        const float flat = std::cos(s.pitch);
        const float cand_x = old_x + s.vx * flat * dt_sub;
        const float cand_z = old_z + s.vz * flat * dt_sub;

        float stat_mx = 0.f, stat_mz = 0.f;
        Vec3 stat_local_sum{};
        int stat_hits = 0;

        float dyn_mx = 0.f, dyn_mz = 0.f;
        Vec3 dyn_local_sum{}, dyn_normal_sum{};
        int dyn_hits = 0;
        int dyn_inst = -1;
        float dyn_mass = safe_mass;

        // 3a. Wall / kerb / ceiling probes (6 outer box corners + midpoints)
        for (int i = 0; i < wall_probe_count; ++i) {
            const float ox = old_x + wall_probes[i].lx * cs_old + wall_probes[i].lz * sn_old;
            const float oz = old_z - wall_probes[i].lx * sn_old + wall_probes[i].lz * cs_old;
            const float nx = cand_x + wall_probes[i].lx * cs_new + wall_probes[i].lz * sn_new;
            const float nz = cand_z - wall_probes[i].lx * sn_new + wall_probes[i].lz * cs_new;
            const float py = s.y - wall_probes[i].lz * std::sin(s.pitch) + wall_probes[i].lx * std::sin(s.roll);

            const GroundSample g_new = w.at(nx, py, nz);
            if (!ground_blocked(g_new, py, def.handling.kerb_climb, safe_clearance, any_ground)) continue;

            // Only query old cell if it differs from new cell (allows escaping a bad starting overlap)
            bool old_in = false;
            if (cell_of(ox) == cell_of(nx) && cell_of(oz) == cell_of(nz)) {
                old_in = true;
            } else {
                old_in = ground_blocked(w.at(ox, py, oz), py, def.handling.kerb_climb, safe_clearance, any_ground);
            }
            if (old_in) continue;

            float dx = 0.f, dz = 0.f;
            shift_out_sector(w, py, def.handling.kerb_climb, safe_clearance, any_ground, ox, oz, nx, nz, dx, dz);
            if (dx != 0.f || dz != 0.f) {
                if (std::fabs(dx) > std::fabs(stat_mx)) stat_mx = dx;
                if (std::fabs(dz) > std::fabs(stat_mz)) stat_mz = dz;
                stat_local_sum.x += wall_probes[i].lx;
                stat_local_sum.y += -220.f;
                stat_local_sum.z += wall_probes[i].lz;
                ++stat_hits;
            }
        }

        // 3b. Leading-face solid probes (catches narrow posts & moving vehicles at any offset/direction)
        const float dyaw_sub = wrap_angle(new_yaw - old_yaw);
        const float v_fwd_sub = s.vx * sn_new + s.vz * cs_new;
        const float v_lat_sub = s.vx * cs_new - s.vz * sn_new;
        Probe2D solid_probes[192];
        const int solid_count = build_solid_probes(def, v_fwd_sub, v_lat_sub, dyaw_sub, solid_probes);

        for (int i = 0; i < solid_count; ++i) {
            const float nx = cand_x + solid_probes[i].lx * cs_new + solid_probes[i].lz * sn_new;
            const float nz = cand_z - solid_probes[i].lx * sn_new + solid_probes[i].lz * cs_new;
            const float py = s.y - solid_probes[i].lz * std::sin(s.pitch) + solid_probes[i].lx * std::sin(s.roll);

            float pdx = 0.f, pdz = 0.f;
            int inst = -1;
            Vec3 nrm{};
            float omass = safe_mass;
            if (!w.solid(nx, py, nz, &pdx, &pdz, &inst, &nrm, &omass)) continue;
            if (!std::isfinite(pdx) || !std::isfinite(pdz)) continue;

            if (inst >= 0) {
                // Dynamic vehicle contact: record separation & averaged face point; defer impulse to resolve_vehicle_crash
                if (dyn_inst < 0 || dyn_inst == inst) {
                    dyn_inst = inst;
                    if (std::isfinite(omass) && omass > 0.f) dyn_mass = clampf(omass, 5.f, 200000.f);
                    if (std::fabs(pdx) > std::fabs(dyn_mx)) dyn_mx = pdx;
                    if (std::fabs(pdz) > std::fabs(dyn_mz)) dyn_mz = pdz;
                    dyn_local_sum.x += solid_probes[i].lx;
                    dyn_local_sum.y += -220.f;
                    dyn_local_sum.z += solid_probes[i].lz;
                    // The query reports the outward face of B. Average the
                    // sampled normals so a rear corner cannot turn an entire
                    // passing car's forward speed into a sideways impact.
                    if (std::isfinite(nrm.x) && std::isfinite(nrm.z)) {
                        dyn_normal_sum.x -= nrm.x;
                        dyn_normal_sum.z -= nrm.z;
                    }
                    ++dyn_hits;
                }
            } else {
                // A post that has come in between two probes of the bumper shows its flank and would only push us aside, and
                // past it we go. In the middle of a face nothing but something thin can do that: it is square before us.
                const float ahead = v_fwd_sub >= 0.f ? solid_probes[i].lz : -solid_probes[i].lz;
                const float reach = v_fwd_sub >= 0.f ? def.body.front : def.body.rear;
                const float going = std::hypot(s.vx, s.vz);
                if (going > 6.f && ahead > reach - 60.f && std::fabs(solid_probes[i].lx) < def.body.half_width - 40.f &&
                    pdx * s.vx + pdz * s.vz > -0.35f * std::hypot(pdx, pdz) * going) {
                    const float back = going * dt_sub + 1.f;
                    pdx = -s.vx / going * back;
                    pdz = -s.vz / going * back;
                }
                if (std::fabs(pdx) > std::fabs(stat_mx)) stat_mx = pdx;
                if (std::fabs(pdz) > std::fabs(stat_mz)) stat_mz = pdz;
                stat_local_sum.x += solid_probes[i].lx;
                stat_local_sum.y += -220.f;
                stat_local_sum.z += solid_probes[i].lz;
                ++stat_hits;
            }
        }

        s.x = cand_x + stat_mx + dyn_mx;
        s.z = cand_z + stat_mz + dyn_mz;

        // Dynamic contact: preserve pre-impact velocities so pair solver performs single true momentum transfer
        if (dyn_hits > 0) {
            const float inv = 1.0f / static_cast<float>(dyn_hits);
            s.crash_other_instance = dyn_inst;
            const float len = std::hypot(dyn_normal_sum.x, dyn_normal_sum.z);
            if (len > 1e-4f) s.crash_normal = {dyn_normal_sum.x / len, 0.f, dyn_normal_sum.z / len};
            s.crash_mass_ratio = dyn_mass / safe_mass;
            s.crash_local = {dyn_local_sum.x * inv, dyn_local_sum.y * inv, dyn_local_sum.z * inv};
        }

        // Static obstacle contact: glancing slide or static bounce
        if (stat_hits > 0) {
            const float inv = 1.0f / static_cast<float>(stat_hits);
            const Vec3 avg_loc = {stat_local_sum.x * inv, stat_local_sum.y * inv, stat_local_sum.z * inv};
            const float plen = std::hypot(stat_mx, stat_mz);
            const float speed_before = std::hypot(s.vx, s.vz);
            if (plen > 1e-3f && speed_before > 0.5f) {
                const float nx = stat_mx / plen;
                const float nz = stat_mz / plen;
                const float into = std::max(0.f, -(s.vx * nx + s.vz * nz));
                const float square = into / speed_before;
                const float tx = s.vx + nx * into;
                const float tz = s.vz + nz * into;
                if (square > 0.72f) {
                    s.vx = -s.vx * 0.16f + tx * 0.35f;
                    s.vz = -s.vz * 0.16f + tz * 0.35f;
                    s.yaw_rate *= 0.25f;
                } else {
                    if (into > 1.f) s.scrape_speed = std::max(s.scrape_speed, std::hypot(tx, tz));
                    const float slide_keep = 1.0f - 0.20f * square;
                    s.vx = tx * slide_keep;
                    s.vz = tz * slide_keep;
                }
                s.speed = s.vx * sn_new + s.vz * cs_new;
                if (into > s.crash_dv) {
                    s.crash_dv = into;
                    s.crash_local = avg_loc;
                    if (dyn_hits == 0) {
                        s.crash_other_instance = -1;
                        s.crash_mass_ratio = 1.f;
                    }
                }
            } else {
                s.vx *= 0.2f;
                s.vz *= 0.2f;
                s.speed = s.vx * sn_new + s.vz * cs_new;
            }
        }

        // Stop remaining substeps once a dynamic contact is registered so pair solver sees the contact pose & speed
        if (dyn_hits > 0) break;

        // 4. Pitch, roll, two-wheel lean, wheel spin (respecting lock-up & spin-up) & crank
        const float pitch_lim = clampf(def.handling.pitch_deg, 0.f, 45.f) * kDegToRad;
        const float roll_lim = clampf(def.handling.roll_deg, 0.f, 45.f) * kDegToRad;
        const float accel = (s.speed - v_fwd_0) / dt_sub;
        float dyn_pitch = clampf(accel * 0.014f, -pitch_lim, pitch_lim);
        float dyn_roll = clampf(-(s.speed * s.yaw_rate) * 0.015f, -roll_lim, roll_lim);
        if (def.archetype != Archetype::Pedal) {
            // Reserve some suspension extension for bumps. Braking and
            // cornering share the travel at the unloaded inside wheel.
            const float squat = clampf(accel / std::max(1.f, safe_accel), -1.f, 1.f);
            dyn_pitch = squat * std::min(pitch_lim, 1.60f * sp.comp_eq / wg.wheelbase);
            if (!two_wheel) {
                const float lateral_g = clampf(-s.speed * s.yaw_rate / 11.f, -1.f, 1.f);
                dyn_roll = lateral_g * std::min(roll_lim, 1.65f * sp.comp_eq / wg.track);
                const float travel = std::fabs(dyn_pitch)*wg.wheelbase + std::fabs(dyn_roll)*wg.track;
                const float scale = std::min(1.f, 1.78f * sp.comp_eq / std::max(1.f, travel));
                dyn_pitch *= scale;
                dyn_roll *= scale;
            }
        }
        const float att_blend = 1.0f - std::pow(0.74f, dt_sub);
        s.pitch += ((road_pitch + dyn_pitch) - s.pitch) * att_blend;

        if (two_wheel) {
            const float lean_max = std::max(0.10f, clampf(def.handling.lean_max_deg, 0.f, 70.f) * kDegToRad);
            const float want_lean = clampf(std::atan((s.speed * s.yaw_rate) / 11.0f), -lean_max, lean_max);
            s.lean += (want_lean - s.lean) * att_blend;
            s.roll = s.lean;
        } else {
            s.lean = 0.f;
            s.roll += ((bank + dyn_roll) - s.roll) * att_blend;
        }

        for (int i = 0; i < wg.count; ++i) {
            if (wheel_locked[i]) {
                // Locked wheel stops rotating relative to the hub
            } else if (s.wheel_ground[i]) {
                const float eff_v = (burnout_hold && wg.driven[i]) ? wheel_spin_extra[i] : (s.speed + wheel_spin_extra[i]);
                s.wheel_spin[i] += (eff_v / wg.radius[i]) * dt_sub;
            } else if (wg.driven[i] && in.gas > 0.05f && engine_alive) {
                s.wheel_spin[i] += ((std::max(0.f, s.speed) + 45.f * in.gas) / wg.radius[i]) * dt_sub;
            }
            s.wheel_slip[i] = std::max(s.wheel_slip[i] * (sub == 0 ? 0.f : 1.f), wheel_slip_sub[i]);
        }

        if (def.archetype == Archetype::Pedal && in.gas > 0.05f) {
            s.crank_angle = std::fmod(s.crank_angle + std::max(0.08f, std::fabs(s.speed) * 0.0045f) * dt_sub, 2.0f * kPi);
        }

        if (s.coasting_empty && std::hypot(s.vx, s.vz) < 0.45f) {
            s.vx = s.vz = s.speed = 0.f;
        }
    }

    bool any_ground_end = false;
    for (int i = 0; i < wg.count; ++i) any_ground_end = any_ground_end || s.wheel_ground[i];
    update_transmission(s, in, def, dmg, v_eff, any_ground_end, any_burnout_hold, tick_dt);
}

} // namespace

float wrap_angle(float rad) {
    if (!std::isfinite(rad)) return 0.f;
    rad = std::fmod(rad + kPi, 2.0f * kPi);
    if (rad < 0.f) rad += 2.0f * kPi;
    return rad - kPi;
}

void place(SimState& s, WorldQuery& w, const VehicleDef& def, float x, float y, float z, float yaw) {
    s = SimState{};
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(yaw)) return;
    s.x = x;
    s.z = z;
    s.yaw = wrap_angle(yaw);
    s.rpm = clampf(def.engine.idle_rpm, 50.f, 5000.f);
    s.gear = 1;
    s.nitrous_charge = 100.f;

    const WheelGeom wg = compute_wheels(def);
    const SuspParams sp = compute_susp(def, UpgradeLevels{}, wg.count);
    const float sn = std::sin(s.yaw), cs = std::cos(s.yaw);

    float y_sum = 0.f;
    int y_cnt = 0;
    float yf = 0.f, yr = 0.f, yl = 0.f, yright = 0.f;
    int nf = 0, nr = 0, nl = 0, nright = 0;

    for (int i = 0; i < wg.count; ++i) {
        const float wx = x + wg.pos[i].x * cs + wg.pos[i].z * sn;
        const float wz = z - wg.pos[i].x * sn + wg.pos[i].z * cs;
        const GroundSample g = w.at(wx, y, wz);
        const float fy = g.wall ? y : g.floor;
        y_sum += fy;
        ++y_cnt;
        if (wg.pos[i].z >= 0.f) { yf += fy; ++nf; } else { yr += fy; ++nr; }
        if (wg.pos[i].x < 0.f)  { yl += fy; ++nl; } else if (wg.pos[i].x > 0.f) { yright += fy; ++nright; }
        s.wheel_comp[i] = sp.comp_eq;
        s.wheel_ground[i] = true;
    }

    s.y = (y_cnt > 0) ? (y_sum / static_cast<float>(y_cnt)) : y;
    if (nf > 0 && nr > 0) {
        const float dy = yr/nr - yf/nf;
        s.pitch = std::atan2(dy, wg.wheelbase);
        if (def.archetype == Archetype::Car && std::fabs(dy) <= .8f*wg.wheelbase) {
            const float slope = dy / wg.wheelbase;
            s.pitch = std::asin(slope);
            s.y = yf/nf + slope * wg.pos[0].z;
        }
    }
    if (nl > 0 && nright > 0) s.roll = std::atan2((yright / nright) - (yl / nl), wg.track);
}

void begin_empty_coast(SimState& s, float steer_bias) {
    s.coasting_empty = true;
    s.coast_steer_drift = std::isfinite(steer_bias) ? clampf(steer_bias, -0.35f, 0.35f) : 0.f;
    s.nitrous_on = false;
}

void apply_blast_impulse(SimState& s, float lift_vy, float push_vx, float push_vz) {
    if (!std::isfinite(lift_vy)) lift_vy = 0.f;
    if (!std::isfinite(push_vx)) push_vx = 0.f;
    if (!std::isfinite(push_vz)) push_vz = 0.f;
    s.vy = clampf(s.vy - std::fabs(lift_vy), -160.f, 160.f);
    s.vx += push_vx;
    s.vz += push_vz;
    for (int i = 0; i < 4; ++i) {
        s.wheel_ground[i] = false;
        s.wheel_comp[i] = 0.f;
    }
    s.pitch = clampf(s.pitch + 0.14f, -0.8f, 0.8f);
    s.roll = clampf(s.roll + 0.12f, -0.8f, 0.8f);
    s.speed = s.vx * std::sin(s.yaw) + s.vz * std::cos(s.yaw);
}

float resolve_vehicle_crash(SimState& a, float mass_a, SimState& b, float mass_b, Vec3 normal_ab) {
    if (!state_finite(a) || !state_finite(b)) return 0.f;
    double nx = std::isfinite(normal_ab.x) ? static_cast<double>(normal_ab.x) : 0.0;
    double nz = std::isfinite(normal_ab.z) ? static_cast<double>(normal_ab.z) : 0.0;
    double len = std::sqrt(nx * nx + nz * nz);
    if (len < 1e-4) {
        nx = static_cast<double>(b.x) - static_cast<double>(a.x);
        nz = static_cast<double>(b.z) - static_cast<double>(a.z);
        len = std::sqrt(nx * nx + nz * nz);
    }
    if (len < 1e-4) { nx = 0.0; nz = 1.0; }
    else { nx /= len; nz /= len; }

    const double v_rel = (static_cast<double>(a.vx) - static_cast<double>(b.vx)) * nx +
                         (static_cast<double>(a.vz) - static_cast<double>(b.vz)) * nz;
    if (v_rel <= 0.0) return 0.f;

    // Bounded mass ratios in double prevent overflow/underflow even for extreme masses (e.g., 1e38)
    const double ma = std::isfinite(mass_a) ? std::max(1.0, std::min(1e9, static_cast<double>(mass_a))) : 1400.0;
    const double mb = std::isfinite(mass_b) ? std::max(1.0, std::min(1e9, static_cast<double>(mass_b))) : 1400.0;
    const double sum_m = ma + mb;
    const double restitution = 0.20;
    const double dv_a = (1.0 + restitution) * v_rel * (mb / sum_m);
    const double dv_b = (1.0 + restitution) * v_rel * (ma / sum_m);

    a.vx = static_cast<float>(static_cast<double>(a.vx) - dv_a * nx);
    a.vz = static_cast<float>(static_cast<double>(a.vz) - dv_a * nz);
    b.vx = static_cast<float>(static_cast<double>(b.vx) + dv_b * nx);
    b.vz = static_cast<float>(static_cast<double>(b.vz) + dv_b * nz);

    a.speed = a.vx * std::sin(a.yaw) + a.vz * std::cos(a.yaw);
    b.speed = b.vx * std::sin(b.yaw) + b.vz * std::cos(b.yaw);

    a.crash_dv = std::max(a.crash_dv, static_cast<float>(dv_a));
    a.crash_mass_ratio = static_cast<float>(clampf(static_cast<float>(mb / ma), 0.05f, 20.f));
    b.crash_dv = std::max(b.crash_dv, static_cast<float>(dv_b));
    b.crash_mass_ratio = static_cast<float>(clampf(static_cast<float>(ma / mb), 0.05f, 20.f));

    // Preserve averaged contact point from step() if already recorded; otherwise derive from normal_ab
    if (a.crash_local.x == 0.f && a.crash_local.y == 0.f && a.crash_local.z == 0.f) {
        const float sa = std::sin(a.yaw), ca = std::cos(a.yaw);
        a.crash_local = {static_cast<float>(nx * ca - nz * sa) * 500.f, -220.f,
                         static_cast<float>(nx * sa + nz * ca) * 900.f};
    }
    // B may still have the previous tick's contact. Transform the actual
    // hit point into B's frame instead of damaging that old panel again.
    if (a.crash_other_instance >= 0) {
        const float sa = std::sin(a.yaw), ca = std::cos(a.yaw);
        const float sb = std::sin(b.yaw), cb = std::cos(b.yaw);
        const float dx = (a.x-b.x) + ca*a.crash_local.x + sa*a.crash_local.z;
        const float dz = (a.z-b.z) - sa*a.crash_local.x + ca*a.crash_local.z;
        b.crash_local = {cb*dx - sb*dz, -220.f, sb*dx + cb*dz};
    } else {
        const float sb = std::sin(b.yaw), cb = std::cos(b.yaw);
        b.crash_local = {static_cast<float>(-nx * cb + nz * sb) * 500.f, -220.f,
                         static_cast<float>(-nx * sb - nz * cb) * 900.f};
    }
    return static_cast<float>(dv_b);
}

void step(SimState& s, const Input& raw_in, WorldQuery& w, const VehicleDef& def,
          const UpgradeLevels& upg, const DriveEffects& dmg,
          float slipstream_factor, float dt_ticks) {
    if (!state_finite(s) || !std::isfinite(dt_ticks) || dt_ticks <= 0.f) return;

    Input in = raw_in;
    if (s.coasting_empty) {
        in.gas = 0.f;
        in.brake = 0.f;
        in.handbrake = false;
        in.nitrous = false;
        in.hop = false;
        in.horn = false;
        in.steer = clampf(s.coast_steer_drift, -1.f, 1.f);
    } else {
        in.gas = std::isfinite(in.gas) ? clampf(in.gas, 0.f, 1.f) : 0.f;
        in.brake = std::isfinite(in.brake) ? clampf(in.brake, 0.f, 1.f) : 0.f;
        in.steer = std::isfinite(in.steer) ? clampf(in.steer, -1.f, 1.f) : 0.f;
    }

    s.crash_dv = s.scrape_speed = 0.f;
    s.crash_mass_ratio = 1.f;
    s.crash_other_instance = -1;
    s.crash_local = {};
    s.crash_normal = {};
    s.landed_vy = 0.f;
    s.abs_active = false;
    s.locked_brakes = false;
    s.submerged = false;

    // Run bounded fixed ticks (<= 1.0 tick each, capped at 10 ticks per call)
    const float total_dt = clampf(dt_ticks, 0.f, 10.f);
    const int outer = std::max(1, static_cast<int>(std::ceil(total_dt)));
    const float tick_dt = total_dt / static_cast<float>(outer);
    for (int k = 0; k < outer; ++k) {
        step_one_tick(s, in, w, def, upg, dmg, slipstream_factor, tick_dt);
        if (s.crash_other_instance >= 0) break;
    }
}

void step_traffic_ai(SimState& s, WorldQuery& w, const VehicleDef& def,
                     const UpgradeLevels& upg, const DriveEffects& dmg,
                     float target_x, float target_z, float target_speed, bool yield_stop) {
    if (!state_finite(s) || !std::isfinite(target_x) || !std::isfinite(target_z) || !std::isfinite(target_speed)) return;

    const WheelGeom wg = compute_wheels(def);
    const float dx = target_x - s.x;
    const float dz = target_z - s.z;
    const float dist = std::hypot(dx, dz);

    Input in{};
    const float max_steer_rad = std::max(0.15f, clampf(def.handling.steer_deg, 1.f, 75.f) * kDegToRad);
    float corner_speed = std::max(0.f, target_speed);

    if (dist > 10.f && corner_speed > 0.5f) {
        const float want_yaw = std::atan2(dx, dz);
        const float err = wrap_angle(want_yaw - s.yaw);

        const float lookahead = std::max(dist, wg.wheelbase * 0.95f);
        const float kappa = (2.0f * std::sin(err)) / lookahead;
        float want_steer_rad = std::atan(kappa * wg.wheelbase);
        if (std::fabs(err) > 0.75f) {
            want_steer_rad = (err >= 0.f) ? max_steer_rad : -max_steer_rad;
        }
        in.steer = clampf(want_steer_rad / max_steer_rad, -1.f, 1.f);

        const float abs_k = std::fabs(kappa);
        if (abs_k > 1e-4f) {
            const float r_est = 1.0f / abs_k;
            const float safe_lat = 5.5f * clampf(def.handling.grip, 0.1f, 5.f);
            float v_corner = std::sqrt(safe_lat * r_est);
            if (std::fabs(want_steer_rad) > max_steer_rad * 0.65f) {
                v_corner = std::min(v_corner, clampf(def.handling.top_speed * 0.30f, 30.f, 85.f));
            }
            corner_speed = std::min(corner_speed, std::max(28.f, v_corner));
        }
    }

    // Zero target_speed or yield_stop brakes cleanly to rest without creeping or reversing
    if (corner_speed <= 0.5f || yield_stop || dmg.stalled || dmg.fire_stage >= FireStage::FullFire) {
        in.gas = 0.f;
        in.brake = (s.speed > 0.5f) ? 1.0f : 0.f;
    } else {
        if (s.speed < corner_speed - 1.5f) {
            in.gas = clampf((corner_speed - s.speed) / 20.f, 0.18f, 1.0f);
            in.brake = 0.f;
        } else if (s.speed > corner_speed + 6.f) {
            in.gas = 0.f;
            in.brake = clampf((s.speed - corner_speed) / 30.f, 0.15f, 0.85f);
        } else {
            in.gas = 0.18f;
            in.brake = 0.f;
        }
    }

    step(s, in, w, def, upg, dmg, 0.0f, 1.0f);
}

}} // namespace trmod::veh
