// Per-part vehicle damage, GTA V 8-stage fire/explosion lifecycle, fuel trail, and driving effect modifiers.
#include "vehicle_damage.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace veh {

namespace {

constexpr float kTimeEps = 1e-4f;
constexpr float kMaxHpCap = 1000000.f;

float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

void wear_tyre(float& hp, float amount, DamageEvents& ev) {
    if (hp > 0.f && amount >= hp) ev.tyre_burst = true;
    hp = std::max(0.f, hp - amount);
}

float dist3(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool safe_clear_bone(HealthState& h, int8_t bone, uint32_t* ev_mask = nullptr) {
    if (bone <= 0 || bone >= kMaxBones) return false;
    const uint32_t bit = 1u << bone;
    if ((h.mesh_bits & bit) != 0) {
        h.mesh_bits &= ~bit;
        if (ev_mask) *ev_mask |= bit;
        return true;
    }
    return false;
}

void safe_set_bone(HealthState& h, int8_t bone) {
    if (bone >= 0 && bone < kMaxBones) h.mesh_bits |= (1u << bone);
}

void add_dent(HealthState& h, const Vec3& local_hit, float depth) {
    depth = clampf(depth, 0.05f, 1.0f);
    for (int i = 0; i < h.dent_count; ++i) {
        if (dist3(h.dents[i].local_pos, local_hit) < 220.f) {
            h.dents[i].depth = std::min(1.0f, h.dents[i].depth + depth * 0.55f);
            return;
        }
    }
    if (h.dent_count < 6) {
        h.dents[h.dent_count++] = {local_hit, depth};
    } else {
        int weakest = 0;
        for (int i = 1; i < 6; ++i) {
            if (h.dents[i].depth < h.dents[weakest].depth) weakest = i;
        }
        if (depth > h.dents[weakest].depth) {
            h.dents[weakest] = {local_hit, depth};
        }
    }
}

int wheel_count_effective(const VehicleDef& def) {
    if (def.wheel_count > 0) return std::min(def.wheel_count, 4);
    return (def.archetype == Archetype::TwoWheel || def.archetype == Archetype::Pedal) ? 2 : 4;
}

bool is_two_wheel(const VehicleDef& def) {
    return def.archetype == Archetype::TwoWheel || def.archetype == Archetype::Pedal;
}

// Resolves canonical corner slot (0=FL/Front, 1=FR, 2=RL/Rear, 3=RR) to declared wheel index (or -1 if unused).
int wheel_idx_for_slot(const VehicleDef& def, int slot, bool map_two_wheel_both_sides = false) {
    const int n = wheel_count_effective(def);
    if (def.wheel_count == 0) {
        if (is_two_wheel(def)) {
            if (slot == 0) return 0;
            if (slot == 2) return 1;
            if (map_two_wheel_both_sides) return (slot == 1) ? 0 : 1;
            return -1;
        }
        return (slot >= 0 && slot < n) ? slot : -1;
    }

    if (is_two_wheel(def)) {
        const bool want_front = (slot == 0 || slot == 1);
        if (!map_two_wheel_both_sides && (slot == 1 || slot == 3)) return -1;
        const char* want_id = want_front ? "front" : "rear";
        for (int i = 0; i < def.wheel_count && i < 4; ++i) {
            if (std::strcmp(def.wheels[i].id, want_id) == 0) return i;
        }
        int best = 0;
        for (int i = 1; i < def.wheel_count && i < 4; ++i) {
            if (want_front ? (def.wheels[i].pos.z > def.wheels[best].pos.z)
                           : (def.wheels[i].pos.z < def.wheels[best].pos.z)) {
                best = i;
            }
        }
        return best;
    }

    const char* ids[4] = {"fl", "fr", "rl", "rr"};
    if (slot >= 0 && slot < 4) {
        for (int i = 0; i < def.wheel_count && i < 4; ++i) {
            if (std::strcmp(def.wheels[i].id, ids[slot]) == 0) return i;
        }
    }
    const bool want_front = (slot == 0 || slot == 1);
    const bool want_left = (slot == 0 || slot == 2);
    for (int i = 0; i < def.wheel_count && i < 4; ++i) {
        const bool is_f = def.wheels[i].pos.z >= 0.f;
        const bool is_l = def.wheels[i].pos.x <= 0.f;
        if (is_f == want_front && is_l == want_left) return i;
    }
    return (slot >= 0 && slot < n) ? slot : -1;
}

float wheel_side_sign(const VehicleDef& def, int idx) {
    if (idx < def.wheel_count) {
        if (def.wheels[idx].pos.x < -10.f) return -1.f;
        if (def.wheels[idx].pos.x > 10.f) return 1.f;
        return 0.f;
    }
    if (is_two_wheel(def)) return 0.f;
    return (idx == 0 || idx == 2) ? -1.f : 1.f;
}

bool wheel_is_driven(const VehicleDef& def, int idx) {
    if (idx < def.wheel_count) return def.wheels[idx].driven;
    if (is_two_wheel(def)) return idx == 1;
    if (def.handling.drive == DriveType::AWD) return true;
    if (def.handling.drive == DriveType::FWD) return idx == 0 || idx == 1;
    return idx == 2 || idx == 3;
}

int lamp_bit_for(const LightDef& l) {
    if (l.kind == LightKind::TaxiSign) return -1;
    if (std::strcmp(l.id, "fl") == 0) return 0;
    if (std::strcmp(l.id, "fr") == 0) return 1;
    if (std::strcmp(l.id, "rl") == 0) return 2;
    if (std::strcmp(l.id, "rr") == 0) return 3;
    if (l.kind == LightKind::Headlight) return l.pos.x < 0.f ? 0 : 1;
    if (l.kind == LightKind::Taillight) return l.pos.x < 0.f ? 2 : 3;
    return -1;
}

int find_door_slot(const VehicleDef& def, PartSlotId slot) {
    const char* exact = nullptr;
    DoorKind kind = DoorKind::Door;
    bool want_left = false, want_front = true;
    switch (slot) {
    case PartSlotId::Bonnet: exact = "bonnet"; kind = DoorKind::Bonnet; break;
    case PartSlotId::Boot:   exact = "boot";   kind = DoorKind::Boot;   break;
    case PartSlotId::DoorFL: exact = "door_fl"; want_left = true;  want_front = true;  break;
    case PartSlotId::DoorFR: exact = "door_fr"; want_left = false; want_front = true;  break;
    case PartSlotId::DoorRL: exact = "door_rl"; want_left = true;  want_front = false; break;
    case PartSlotId::DoorRR: exact = "door_rr"; want_left = false; want_front = false; break;
    default: return -1;
    }
    for (int i = 0; i < def.door_count; ++i) {
        if (exact && std::strcmp(def.doors[i].id, exact) == 0) return i;
    }
    for (int i = 0; i < def.door_count; ++i) {
        const DoorDef& d = def.doors[i];
        if (slot == PartSlotId::Bonnet && d.kind == DoorKind::Bonnet) return i;
        if (slot == PartSlotId::Boot &&
            (d.kind == DoorKind::Boot || d.kind == DoorKind::Hatch || d.kind == DoorKind::Tailgate)) return i;
        if (kind == DoorKind::Door && d.kind == DoorKind::Door) {
            const bool is_left = d.pivot.x < 0.f;
            const bool is_front = d.pivot.z >= 0.f;
            if (is_left == want_left && is_front == want_front) return i;
        }
    }
    return -1;
}

int find_part_slot(const VehicleDef& def, PartSlotId slot) {
    const char* exact = nullptr;
    PartKind kind = PartKind::Bumper;
    Zone zone = Zone::Front;
    bool check_zone = true;
    switch (slot) {
    case PartSlotId::BumperF:    exact = "bumper_f";    kind = PartKind::Bumper;     zone = Zone::Front; break;
    case PartSlotId::BumperR:    exact = "bumper_r";    kind = PartKind::Bumper;     zone = Zone::Rear;  break;
    case PartSlotId::WingFL:     exact = "wing_fl";     kind = PartKind::Wing;       zone = Zone::FL;    break;
    case PartSlotId::WingFR:     exact = "wing_fr";     kind = PartKind::Wing;       zone = Zone::FR;    break;
    case PartSlotId::GlassFront: exact = "glass_front"; kind = PartKind::GlassFront; check_zone = false; break;
    case PartSlotId::GlassRear:  exact = "glass_rear";  kind = PartKind::GlassRear;  check_zone = false; break;
    case PartSlotId::RoofExtra:  exact = "roof_extra";  kind = PartKind::RoofExtra;  check_zone = false; break;
    default: return -1;
    }
    for (int i = 0; i < def.part_count; ++i) {
        if (exact && std::strcmp(def.parts[i].id, exact) == 0) return i;
    }
    for (int i = 0; i < def.part_count; ++i) {
        if (def.parts[i].kind == kind && (!check_zone || def.parts[i].zone == zone)) return i;
    }
    return -1;
}

int find_light_slot(const VehicleDef& def, int bit) {
    for (int i = 0; i < def.light_count; ++i) {
        if (lamp_bit_for(def.lights[i]) == bit) return i;
    }
    return -1;
}

// Keep shared-bone TaxiSign light and RoofExtra part HP synchronized (e.g., Wendover Taxi bone 31)
void sync_shared_accessory_bone(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, int8_t bone, float new_frac) {
    if (bone <= 0) return;
    const float s = armour_hp_scale(upg);
    const float f = clampf(new_frac, 0.f, 1.f);
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        if (def.parts[i].bone == bone) {
            h.part_hp[i] = std::min(h.part_hp[i], def.parts[i].hp * s * f);
        }
    }
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        if (def.lights[i].bone == bone) {
            h.light_hp[i] = std::min(h.light_hp[i], def.lights[i].hp * s * f);
        }
    }
}

void sync_parts_and_fire(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                         DamageEvents& ev, bool allow_ignite) {
    const float scale = armour_hp_scale(upg);

    // Doors and their child door glass panes
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        const DoorDef& d = def.doors[i];
        if (h.door_hp[i] <= 0.f) {
            h.door_hp[i] = 0.f;
            safe_clear_bone(h, d.bone, &ev.detached_bones);
            if (d.glass_bone > 0) {
                h.door_glass_hp[i] = 0.f;
                safe_clear_bone(h, d.glass_bone, &ev.shattered_glass);
            }
        } else if (d.glass_bone > 0 && h.door_glass_hp[i] <= 0.f) {
            h.door_glass_hp[i] = 0.f;
            safe_clear_bone(h, d.glass_bone, &ev.shattered_glass);
        }
    }

    // Parts (bumpers, wings, windscreen cracked alt_bone swap, rear glass, roof_extra)
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        const PartDef& p = def.parts[i];
        const float max_hp = std::max(1.f, p.hp * scale);
        const float frac = h.part_hp[i] / max_hp;
        if (p.kind == PartKind::GlassFront || p.kind == PartKind::GlassRear) {
            if (h.part_hp[i] <= 0.f) {
                h.part_hp[i] = 0.f;
                safe_clear_bone(h, p.bone, &ev.shattered_glass);
                safe_clear_bone(h, p.alt_bone, &ev.shattered_glass);
            } else if (frac < 0.60f && p.alt_bone > 0) {
                if (safe_clear_bone(h, p.bone, nullptr)) ev.glass_cracked = true;
                safe_set_bone(h, p.alt_bone);
            }
        } else if (h.part_hp[i] <= 0.f) {
            h.part_hp[i] = 0.f;
            if (p.detachable) safe_clear_bone(h, p.bone, &ev.detached_bones);
        }
    }

    // Lights
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        if (h.light_hp[i] <= 0.f) {
            h.light_hp[i] = 0.f;
            safe_clear_bone(h, def.lights[i].bone, &ev.shattered_glass);
        }
    }

    h.mesh_bits |= 1u;

    // Pedal exemption: no engine/fuel/flood/fire/explosion
    if (!def.caps.has_engine) {
        h.fire_stage = FireStage::Clean;
        h.fuel_leaking = false;
        return;
    }
    if (h.fire_stage == FireStage::Wrecked || h.fire_stage == FireStage::Flooded) return;

    const float max_eng = std::max(1.f, def.damage.engine_hp * scale);
    const float max_fuel = std::max(1.f, def.damage.fuel_hp * scale);
    const float eng_frac = clampf(h.engine_hp / max_eng, 0.f, 1.f);
    const float fuel_frac = clampf(h.fuel_hp / max_fuel, 0.f, 1.f);

    // Powered vehicle with can_burn = false still suffers smoke & engine stall, never fire/explosion
    if (!def.caps.can_burn) {
        h.fuel_leaking = false;
        if (eng_frac < 0.25f) h.fire_stage = FireStage::SmokeBlack;
        else if (eng_frac < 0.45f) h.fire_stage = FireStage::SmokeGrey;
        else if (eng_frac < 0.70f) h.fire_stage = FireStage::SteamWhite;
        else h.fire_stage = FireStage::Clean;
        return;
    }

    if (def.caps.has_fuel) {
        if (h.fuel_hp <= 0.f) {
            h.fuel_hp = 0.f;
            if (allow_ignite && h.fire_stage < FireStage::FullFire) {
                h.fire_stage = FireStage::FullFire;
                h.burn_timer = def.damage.burn_sec;
                ev.started_full_fire = true;
            }
            if (h.fire_stage == FireStage::FullFire) return;
        } else if (fuel_frac < 0.35f) {
            h.fuel_leaking = true;
        }
    }

    if (h.fire_stage == FireStage::FullFire) return;

    if (h.engine_hp <= 0.f) {
        h.engine_hp = 0.f;
        if (allow_ignite) {
            h.fire_stage = FireStage::FullFire;
            h.burn_timer = def.damage.burn_sec;
            ev.started_full_fire = true;
        } else {
            h.fire_stage = FireStage::SmokeBlack;
        }
        return;
    }

    if (h.fire_stage == FireStage::EngineFire) return;

    if (eng_frac < 0.12f) {
        if (allow_ignite) {
            h.fire_stage = FireStage::EngineFire;
            h.burn_timer = 0.f;
            ev.started_engine_fire = true;
        } else {
            h.fire_stage = FireStage::SmokeBlack;
        }
    } else if (eng_frac < 0.25f) {
        h.fire_stage = FireStage::SmokeBlack;
    } else if (eng_frac < 0.45f) {
        h.fire_stage = FireStage::SmokeGrey;
    } else if (eng_frac < 0.70f) {
        h.fire_stage = FireStage::SteamWhite;
    } else {
        h.fire_stage = FireStage::Clean;
    }
}

void trigger_explosion(HealthState& h, const VehicleDef& def, DamageEvents& ev) {
    if (!h.exploded_once && def.caps.can_explode) {
        h.exploded_once = true;
        ev.exploded = true;
        ev.blast_lift = def.damage.blast_lift;
        ev.blast_radius = def.damage.blast_radius;
        ev.blast_damage = def.damage.blast_damage;
        ev.blast_local = def.damage.fuel_pos;

        for (int i = 0; i < def.door_count && i < 8; ++i) {
            h.door_hp[i] = 0.f;
            h.door_glass_hp[i] = 0.f;
            safe_clear_bone(h, def.doors[i].bone, &ev.detached_bones);
            safe_clear_bone(h, def.doors[i].glass_bone, &ev.shattered_glass);
        }
        for (int i = 0; i < def.part_count && i < 16; ++i) {
            h.part_hp[i] = 0.f;
            if (def.parts[i].kind == PartKind::GlassFront || def.parts[i].kind == PartKind::GlassRear) {
                safe_clear_bone(h, def.parts[i].bone, &ev.shattered_glass);
                safe_clear_bone(h, def.parts[i].alt_bone, &ev.shattered_glass);
            } else if (def.parts[i].detachable) {
                safe_clear_bone(h, def.parts[i].bone, &ev.detached_bones);
            }
        }
        for (int i = 0; i < def.light_count && i < 6; ++i) {
            h.light_hp[i] = 0.f;
            safe_clear_bone(h, def.lights[i].bone, &ev.shattered_glass);
        }
        for (int i = 0; i < 4; ++i) {
            h.tyre_hp[i] = 0.f;
            h.tyre_flat_ticks[i] = std::max(h.tyre_flat_ticks[i], 90);
            if (def.caps.has_tyre_bones && i < def.wheel_count) {
                const int8_t tb = def.wheels[i].tyre_bone;
                if (tb > 0 && tb != def.wheels[i].rim_bone) safe_clear_bone(h, tb, &ev.detached_bones);
            }
        }
    }

    h.mesh_bits |= 1u;
    h.engine_hp = 0.f;
    h.fuel_hp = 0.f;
    h.scorch = 1.0f;
    h.fuel_leaking = false;
    h.fuel_trail_count = 0;
    h.burn_timer = 0.f;
    h.smoulder_timer = def.damage.smoulder_sec;
    h.fire_stage = FireStage::Wrecked;
}

void compute_drive_effects(const HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                           float abs_speed, DriveEffects& out_fx) {
    out_fx = DriveEffects{};
    out_fx.cabin_injury_mul = def.damage.cabin_protect;

    const float scale = armour_hp_scale(upg);
    const int nwheels = wheel_count_effective(def);

    for (int i = 0; i < nwheels; ++i) {
        const float side = wheel_side_sign(def, i);
        if (h.tyre_hp[i] <= 0.f) {
            out_fx.tyre_flat[i] = true;
            if (h.tyre_flat_ticks[i] >= 90) {
                out_fx.tyre_shredded[i] = true;
                out_fx.wheel_grip[i] = 0.28f;
                out_fx.wheel_drop[i] += 42.f;
                out_fx.top_mul *= 0.78f;
                out_fx.wobble_amp += 0.14f;
            } else {
                out_fx.wheel_grip[i] = 0.38f;
                out_fx.wheel_drop[i] += 28.f;
                out_fx.top_mul *= 0.82f;
                out_fx.wobble_amp += 0.08f;
            }
            out_fx.steer_pull += side * 0.14f;
        }

        const float susp_max = std::max(1.f, def.damage.susp_hp * scale);
        const float susp_frac = clampf(h.susp_hp[i] / susp_max, 0.f, 1.f);
        if (susp_frac < 0.50f) {
            const float sev = (0.50f - susp_frac) / 0.50f;
            out_fx.wheel_camber[i] = side * (0.14f + 0.14f * sev);
            out_fx.wheel_drop[i] += 35.f * (0.40f + 0.60f * sev);
            out_fx.wheel_grip[i] *= (1.f - 0.25f * sev);
            out_fx.steer_pull += side * 0.08f * sev;
            out_fx.wobble_amp += 0.06f * sev;
        }
    }

    const float steer_max = std::max(1.f, def.damage.steering_hp * scale);
    const float steer_frac = clampf(h.steering_hp / steer_max, 0.f, 1.f);
    if (steer_frac < 0.50f) {
        out_fx.steer_pull += 0.12f * (0.50f - steer_frac) / 0.50f;
    }
    if (steer_frac < 0.20f) {
        out_fx.steer_slop = 0.35f * (0.20f - steer_frac) / 0.20f;
    }

    bool any_missing_door = false;
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        const DoorDef& dr = def.doors[i];
        const float max_dhp = std::max(1.f, dr.hp * scale);
        const float dfrac = h.door_hp[i] / max_dhp;
        if (h.door_hp[i] <= 0.f) {
            if (dr.kind == DoorKind::Door) any_missing_door = true;
        } else if (dfrac < 0.30f) {
            out_fx.drag_add += 0.03f;
        }
    }
    if (any_missing_door) {
        out_fx.cabin_injury_mul = std::max(out_fx.cabin_injury_mul, 0.75f);
    }

    for (int i = 0; i < def.part_count && i < 16; ++i) {
        const PartDef& p = def.parts[i];
        const float max_php = std::max(1.f, p.hp * scale);
        const float pfrac = h.part_hp[i] / max_php;
        if (p.kind == PartKind::Wing && h.part_hp[i] > 0.f && pfrac < 0.25f) {
            out_fx.top_mul *= 0.95f;
            out_fx.steer_pull += (p.zone == Zone::FL ? -0.05f : 0.05f);
        }
        if (p.kind == PartKind::RoofExtra && h.part_hp[i] <= 0.f && def.handling.top_speed >= 260.f) {
            out_fx.aero_rear_mul = 0.88f;
        }
    }

    // Lamps derived AFTER all fire/explosion transitions so destroyed lamps go dark on the exact detonation tick
    out_fx.lamp_mask = 0x0Fu;
    out_fx.lamp_flicker_mask = 0u;
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        const int bit = lamp_bit_for(def.lights[i]);
        if (bit < 0) continue;
        const float max_lhp = std::max(1.f, def.lights[i].hp * scale);
        const float lfrac = h.light_hp[i] / max_lhp;
        if (lfrac <= 0.f) {
            out_fx.lamp_mask &= static_cast<uint8_t>(~(1u << bit));
        } else if (lfrac <= 0.35f) {
            out_fx.lamp_flicker_mask |= static_cast<uint8_t>(1u << bit);
        }
    }

    if (!def.caps.has_engine) {
        out_fx.fire_stage = FireStage::Clean;
        return;
    }

    switch (h.fire_stage) {
    case FireStage::Clean:
        break;
    case FireStage::SteamWhite:
        out_fx.power_mul *= 0.90f;
        break;
    case FireStage::SmokeGrey:
        out_fx.power_mul *= 0.78f;
        break;
    case FireStage::SmokeBlack:
        if (h.engine_hp <= 0.f || (def.caps.has_fuel && h.fuel_hp <= 0.f)) {
            out_fx.power_mul = 0.f;
            out_fx.stalled = true;
        } else {
            out_fx.power_mul *= 0.62f;
            if ((h.misfire_ticks % 42) < 8) out_fx.misfire_cut = true;
            if (abs_speed < 15.f && h.stall_crank > 0) out_fx.stalled = true;
        }
        break;
    case FireStage::EngineFire:
        out_fx.power_mul *= 0.45f;
        out_fx.fire_intensity = 0.55f;
        out_fx.shudder = 0.25f;
        if ((h.misfire_ticks % 24) < 8) out_fx.misfire_cut = true;
        if (abs_speed < 20.f && (h.misfire_ticks % 45) < 18) out_fx.stalled = true;
        break;
    case FireStage::FullFire:
        out_fx.power_mul = 0.f;
        out_fx.stalled = true;
        out_fx.emergency_bail = true;
        out_fx.fire_intensity = 1.0f;
        out_fx.shudder = 0.65f;
        break;
    case FireStage::Wrecked:
        out_fx.power_mul = 0.f;
        out_fx.top_mul = 0.f;
        out_fx.stalled = true;
        out_fx.emergency_bail = false;
        out_fx.fire_intensity = (def.damage.smoulder_sec > 0.f)
            ? 0.15f * clampf(h.smoulder_timer / def.damage.smoulder_sec, 0.f, 1.f)
            : 0.f;
        break;
    case FireStage::Flooded:
        out_fx.power_mul = 0.f;
        out_fx.stalled = true;
        break;
    }

    // Stored/dead fuel tank stalls powered engines cleanly even when Clean
    if (def.caps.has_fuel && h.fuel_hp <= 0.f && h.fire_stage < FireStage::FullFire) {
        out_fx.power_mul = 0.f;
        out_fx.stalled = true;
    }

    out_fx.fire_stage = h.fire_stage;
}

DamageEvents apply_blast_impl(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                              float dist_blocks, float radius, float blast_damage) {
    DamageEvents ev{};
    if (h.fire_stage == FireStage::Wrecked || !std::isfinite(dist_blocks) ||
        !std::isfinite(radius) || !std::isfinite(blast_damage)) {
        return ev;
    }
    const float d = std::max(0.f, dist_blocks);
    const float r = clampf(radius, 0.f, 32.f);
    if (r <= 1e-4f || d >= r) return ev;

    const float falloff = 1.f - d / r;
    const float peak = clampf(blast_damage, 0.f, 10000.f) * 0.58f;
    const float dmg = peak * falloff * falloff;
    h.scorch = std::min(1.0f, h.scorch + 0.55f * falloff);
    ev.sparks = true;

    if (def.caps.has_engine) h.engine_hp = std::max(0.f, h.engine_hp - dmg * 0.85f);
    if (def.caps.has_fuel)   h.fuel_hp = std::max(0.f, h.fuel_hp - dmg * 0.55f);
    h.steering_hp = std::max(0.f, h.steering_hp - dmg * 0.45f);
    const int nwheels = wheel_count_effective(def);
    for (int i = 0; i < nwheels; ++i) {
        wear_tyre(h.tyre_hp[i], dmg * 0.45f, ev);
        h.susp_hp[i] = std::max(0.f, h.susp_hp[i] - dmg * 0.45f);
    }
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        h.door_hp[i] = std::max(0.f, h.door_hp[i] - dmg * 0.65f);
        h.door_glass_hp[i] = std::max(0.f, h.door_glass_hp[i] - dmg * 0.90f);
    }
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        h.part_hp[i] = std::max(0.f, h.part_hp[i] - dmg * 0.70f);
    }
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        h.light_hp[i] = std::max(0.f, h.light_hp[i] - dmg * 0.80f);
    }

    sync_parts_and_fire(h, def, upg, ev, true);
    return ev;
}

} // namespace

float armour_hp_scale(const UpgradeLevels& upg) {
    if (upg.armour >= 2) return 1.85f;
    if (upg.armour == 1) return 1.40f;
    return 1.0f;
}

void init_health(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg) {
    h = HealthState{};
    const float s = armour_hp_scale(upg);
    auto hp = [&](float v) { return clampf(std::isfinite(v) ? v : 100.f, 1.f, 100000.f) * s; };
    h.engine_hp = hp(def.damage.engine_hp);
    h.fuel_hp = hp(def.damage.fuel_hp);
    h.steering_hp = hp(def.damage.steering_hp);
    for (int i = 0; i < 4; ++i) {
        h.tyre_hp[i] = hp(def.damage.tyre_hp);
        h.susp_hp[i] = hp(def.damage.susp_hp);
    }
    for (int i = 0; i < 8; ++i) {
        h.door_hp[i] = hp(i < def.door_count ? def.doors[i].hp : 110.f);
        h.door_glass_hp[i] = hp(def.damage.door_glass_hp);
    }
    for (int i = 0; i < 16; ++i) {
        h.part_hp[i] = hp(i < def.part_count ? def.parts[i].hp : 100.f);
    }
    for (int i = 0; i < 6; ++i) {
        h.light_hp[i] = hp(i < def.light_count ? def.lights[i].hp : 40.f);
    }

    h.mesh_bits = 0xFFFFFFFFu;
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        if (def.parts[i].alt_bone > 0 && def.parts[i].alt_bone < kMaxBones) {
            h.mesh_bits &= ~(1u << def.parts[i].alt_bone);
        }
    }
    h.mesh_bits |= 1u;
}

void repair_full(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg) {
    const bool was_wrecked = (h.fire_stage == FireStage::Wrecked);
    const float keep_dirt = h.dirt;
    init_health(h, def, upg);
    h.dirt = was_wrecked ? 0.f : keep_dirt;
}

void restore_inert_wreck(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg) {
    init_health(h, def, upg);
    DamageEvents ignored{};
    h.exploded_once = false;
    trigger_explosion(h, def, ignored);
    h.exploded_once = true;
    h.smoulder_timer = 0.f;
    h.burn_timer = 0.f;
    h.scorch = 1.0f;
    h.fire_stage = FireStage::Wrecked;
}

void rescale_for_armour(HealthState& h, const UpgradeLevels& old_upg, const UpgradeLevels& new_upg) {
    const double ratio = static_cast<double>(armour_hp_scale(new_upg)) / static_cast<double>(armour_hp_scale(old_upg));
    if (!std::isfinite(ratio) || ratio <= 0.0) return;
    auto mul = [&](float& v) {
        if (!std::isfinite(v)) { v = 0.f; return; }
        v = static_cast<float>(std::min(static_cast<double>(kMaxHpCap), std::max(0.0, static_cast<double>(v) * ratio)));
    };
    mul(h.engine_hp);
    mul(h.fuel_hp);
    mul(h.steering_hp);
    for (int i = 0; i < 4; ++i) { mul(h.tyre_hp[i]); mul(h.susp_hp[i]); }
    for (int i = 0; i < 8; ++i) { mul(h.door_hp[i]); mul(h.door_glass_hp[i]); }
    for (int i = 0; i < 16; ++i) mul(h.part_hp[i]);
    for (int i = 0; i < 6; ++i) mul(h.light_hp[i]);
}

DamageEvents apply_impact(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                          Vec3 local_hit, float speed_loss, float mass_ratio) {
    DamageEvents ev{};
    if (h.fire_stage == FireStage::Wrecked) return ev;
    if (!std::isfinite(speed_loss) || speed_loss < 18.f) return ev;

    const float mr = std::isfinite(mass_ratio) ? clampf(mass_ratio, 0.35f, 3.5f) : 1.0f;
    const float dmg = (speed_loss - 14.f) * 1.45f * mr;
    add_dent(h, local_hit, dmg / 120.f);
    if (speed_loss > 32.f) ev.sparks = true;

    const bool is_front = local_hit.z > def.body.front * 0.30f;
    const bool is_rear  = local_hit.z < -def.body.rear * 0.30f;
    const bool is_left  = local_hit.x < -def.body.half_width * 0.25f;
    const bool is_right = local_hit.x >  def.body.half_width * 0.25f;
    const bool is_roof  = local_hit.y < -def.body.height * 0.65f;

    auto hit_part = [&](PartKind k, Zone z, bool any_zone, float amount) -> bool {
        bool intact_before = false;
        const float s = armour_hp_scale(upg);
        for (int i = 0; i < def.part_count && i < 16; ++i) {
            if (def.parts[i].kind == k && (any_zone || def.parts[i].zone == z)) {
                if (h.part_hp[i] > 0.f) intact_before = true;
                h.part_hp[i] = std::max(0.f, h.part_hp[i] - amount);
                if (k == PartKind::RoofExtra) {
                    sync_shared_accessory_bone(h, def, upg, def.parts[i].bone, h.part_hp[i] / std::max(1.f, def.parts[i].hp * s));
                }
            }
        }
        return intact_before;
    };

    auto dmg_wheel_slot = [&](int slot, float susp_dmg, float tyre_dmg) {
        const int idx = wheel_idx_for_slot(def, slot, true);
        if (idx < 0 || idx >= 4) return;
        if (susp_dmg > 0.f) h.susp_hp[idx] = std::max(0.f, h.susp_hp[idx] - susp_dmg);
        if (tyre_dmg > 0.f) wear_tyre(h.tyre_hp[idx], tyre_dmg, ev);
    };

    if (is_front) {
        const bool had_bumper = hit_part(PartKind::Bumper, Zone::Front, false, dmg * 0.90f);
        const float absorb = had_bumper ? clampf(def.damage.bumper_absorb, 0.f, 0.85f) : 0.f;
        const float rem = dmg * (1.f - absorb);

        if (def.caps.has_engine) h.engine_hp = std::max(0.f, h.engine_hp - rem * 0.65f);
        h.steering_hp = std::max(0.f, h.steering_hp - rem * 0.35f);

        for (int i = 0; i < def.door_count && i < 8; ++i) {
            if (def.doors[i].kind == DoorKind::Bonnet) {
                h.door_hp[i] = std::max(0.f, h.door_hp[i] - rem * 0.55f);
            }
        }
        if (is_left || !is_right) hit_part(PartKind::Wing, Zone::FL, false, rem * (is_left ? 0.70f : 0.30f));
        if (is_right || !is_left) hit_part(PartKind::Wing, Zone::FR, false, rem * (is_right ? 0.70f : 0.30f));

        for (int i = 0; i < def.light_count && i < 6; ++i) {
            if (def.lights[i].kind != LightKind::Headlight) continue;
            const bool lside = def.lights[i].pos.x < 0.f;
            if ((is_left && lside) || (is_right && !lside) || (!is_left && !is_right)) {
                h.light_hp[i] = std::max(0.f, h.light_hp[i] - rem * 0.55f);
            }
        }
        if (rem > 32.f) hit_part(PartKind::GlassFront, Zone::Front, true, (rem - 28.f) * 0.55f);

        if (is_left)  dmg_wheel_slot(0, rem * 0.45f, rem > 40.f ? (rem - 35.f) * 0.45f : 0.f);
        if (is_right) dmg_wheel_slot(1, rem * 0.45f, rem > 40.f ? (rem - 35.f) * 0.45f : 0.f);
    } else if (is_rear) {
        const bool had_bumper = hit_part(PartKind::Bumper, Zone::Rear, false, dmg * 0.90f);
        const float absorb = had_bumper ? clampf(def.damage.bumper_absorb, 0.f, 0.85f) : 0.f;
        const float rem = dmg * (1.f - absorb);

        for (int i = 0; i < def.door_count && i < 8; ++i) {
            if (def.doors[i].kind == DoorKind::Boot || def.doors[i].kind == DoorKind::Hatch ||
                def.doors[i].kind == DoorKind::Tailgate) {
                h.door_hp[i] = std::max(0.f, h.door_hp[i] - rem * 0.60f);
                if (def.doors[i].glass_bone > 0 && rem > 25.f) {
                    h.door_glass_hp[i] = std::max(0.f, h.door_glass_hp[i] - rem * 0.65f);
                }
            }
        }
        for (int i = 0; i < def.light_count && i < 6; ++i) {
            if (def.lights[i].kind != LightKind::Taillight) continue;
            const bool lside = def.lights[i].pos.x < 0.f;
            if ((is_left && lside) || (is_right && !lside) || (!is_left && !is_right)) {
                h.light_hp[i] = std::max(0.f, h.light_hp[i] - rem * 0.55f);
            }
        }
        if (rem > 28.f) hit_part(PartKind::GlassRear, Zone::Rear, true, (rem - 24.f) * 0.55f);
        if (def.caps.has_fuel && rem > 28.f) {
            h.fuel_hp = std::max(0.f, h.fuel_hp - (rem - 20.f) * 0.55f);
        }
        if (is_left)  dmg_wheel_slot(2, rem * 0.40f, 0.f);
        if (is_right) dmg_wheel_slot(3, rem * 0.40f, 0.f);
    } else {
        const bool hit_left_side = local_hit.x < 0.f;
        for (int i = 0; i < def.door_count && i < 8; ++i) {
            const DoorDef& dr = def.doors[i];
            if (dr.kind != DoorKind::Door) continue;
            if ((dr.pivot.x < 0.f) == hit_left_side) {
                const float z_dist = std::fabs(local_hit.z - dr.pivot.z);
                const float w = z_dist < 420.f ? 0.75f : 0.35f;
                h.door_hp[i] = std::max(0.f, h.door_hp[i] - dmg * w);
                if (dr.glass_bone > 0) {
                    h.door_glass_hp[i] = std::max(0.f, h.door_glass_hp[i] - dmg * w * 0.55f);
                }
            }
        }
        if (local_hit.z >= 0.f) {
            dmg_wheel_slot(hit_left_side ? 0 : 1, dmg * 0.45f, 0.f);
            h.steering_hp = std::max(0.f, h.steering_hp - dmg * 0.30f);
        } else {
            dmg_wheel_slot(hit_left_side ? 2 : 3, dmg * 0.45f, 0.f);
        }
    }

    if (is_roof) {
        hit_part(PartKind::RoofExtra, Zone::Roof, true, dmg * 0.85f);
        hit_part(PartKind::GlassFront, Zone::Front, true, dmg * 0.50f);
        hit_part(PartKind::GlassRear, Zone::Rear, true, dmg * 0.50f);
    }

    sync_parts_and_fire(h, def, upg, ev, true);
    return ev;
}

DamageEvents apply_gunshot(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                           Vec3 local_hit, float calibre_dmg) {
    DamageEvents ev{};
    if (h.fire_stage == FireStage::Wrecked || !std::isfinite(calibre_dmg) || calibre_dmg <= 0.f) return ev;

    const float scale = armour_hp_scale(upg);

    // 1. Check intact wheels (tyres)
    const int nwheels = wheel_count_effective(def);
    for (int i = 0; i < nwheels && i < def.wheel_count; ++i) {
        const WheelDef& w = def.wheels[i];
        if (dist3(local_hit, w.pos) <= w.radius * 1.45f) {
            const float mul = (upg.armour >= 2) ? 0.12f : 3.5f;
            wear_tyre(h.tyre_hp[i], calibre_dmg * mul, ev);
            ev.sparks = (h.tyre_hp[i] <= 0.f);
            sync_parts_and_fire(h, def, upg, ev, true);
            return ev;
        }
    }

    // 2. Check intact lights (including TaxiSign synced with RoofExtra on shared bone)
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        if (h.light_hp[i] <= 0.f) continue;
        if (dist3(local_hit, def.lights[i].pos) <= 210.f) {
            h.light_hp[i] = std::max(0.f, h.light_hp[i] - calibre_dmg * 3.0f);
            if (def.lights[i].kind == LightKind::TaxiSign) {
                const float frac = h.light_hp[i] / std::max(1.f, def.lights[i].hp * scale);
                sync_shared_accessory_bone(h, def, upg, def.lights[i].bone, frac);
            }
            sync_parts_and_fire(h, def, upg, ev, true);
            return ev;
        }
    }

    // 3. Check intact side door glass panes
    if (std::fabs(local_hit.x) > def.body.half_width * 0.55f && local_hit.y < -def.body.height * 0.38f) {
        int best_d = -1;
        float best_dist = 1e9f;
        for (int i = 0; i < def.door_count && i < 8; ++i) {
            const DoorDef& dr = def.doors[i];
            if (dr.kind != DoorKind::Door || dr.glass_bone <= 0 || h.door_glass_hp[i] <= 0.f) continue;
            if ((local_hit.x < 0.f) != (dr.pivot.x < 0.f)) continue;
            const float dz = std::fabs(local_hit.z - (dr.pivot.z - 160.f));
            if (dz < best_dist) { best_dist = dz; best_d = i; }
        }
        if (best_d >= 0 && best_dist < 420.f) {
            h.door_glass_hp[best_d] = std::max(0.f, h.door_glass_hp[best_d] - calibre_dmg * 2.6f);
            sync_parts_and_fire(h, def, upg, ev, true);
            return ev;
        }
    }

    // 4. Check intact windscreen, rear glass part, OR hatch/tailgate rear glass pane
    if (local_hit.y < -def.body.height * 0.42f && std::fabs(local_hit.x) <= def.body.half_width * 0.80f) {
        if (local_hit.z > 0.f && local_hit.z < def.body.front * 0.70f) {
            const int p = find_part_slot(def, PartSlotId::GlassFront);
            if (p >= 0 && h.part_hp[p] > 0.f) {
                h.part_hp[p] = std::max(0.f, h.part_hp[p] - calibre_dmg * 2.2f);
                sync_parts_and_fire(h, def, upg, ev, true);
                return ev;
            }
        } else if (local_hit.z <= 0.f && local_hit.z > -def.body.rear * 0.98f) {
            const int p = find_part_slot(def, PartSlotId::GlassRear);
            if (p >= 0 && h.part_hp[p] > 0.f) {
                h.part_hp[p] = std::max(0.f, h.part_hp[p] - calibre_dmg * 2.2f);
                sync_parts_and_fire(h, def, upg, ev, true);
                return ev;
            }
            const int boot = find_door_slot(def, PartSlotId::Boot);
            if (boot >= 0 && def.doors[boot].glass_bone > 0 && h.door_glass_hp[boot] > 0.f) {
                h.door_glass_hp[boot] = std::max(0.f, h.door_glass_hp[boot] - calibre_dmg * 2.4f);
                sync_parts_and_fire(h, def, upg, ev, true);
                return ev;
            }
        }
    }

    ev.sparks = true;

    // 5. Fuel tank proximity
    if (def.caps.has_fuel && dist3(local_hit, def.damage.fuel_pos) <= 360.f) {
        h.fuel_hp = std::max(0.f, h.fuel_hp - calibre_dmg * 1.9f);
        sync_parts_and_fire(h, def, upg, ev, true);
        return ev;
    }

    // 6. Engine bay proximity
    if (def.caps.has_engine && dist3(local_hit, def.damage.engine_pos) <= 440.f) {
        h.engine_hp = std::max(0.f, h.engine_hp - calibre_dmg * 1.35f);
        sync_parts_and_fire(h, def, upg, ev, true);
        return ev;
    }

    // 7. Nearest intact door / hatch / bonnet / boot panel in 3D (skips detached panels, never grabs unrelated doors)
    int best_door = -1;
    float best_d3 = 1e9f;
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        if (h.door_hp[i] <= 0.f) continue;
        const DoorDef& dr = def.doors[i];
        Vec3 center = dr.pivot;
        if (dr.kind == DoorKind::Door) center.z -= 160.f;
        const float d = dist3(local_hit, center);
        if (d < best_d3) { best_d3 = d; best_door = i; }
    }
    if (best_door >= 0 && best_d3 < 520.f) {
        h.door_hp[best_door] = std::max(0.f, h.door_hp[best_door] - calibre_dmg * 0.8f);
    } else if (local_hit.z > def.body.front * 0.4f && def.caps.has_engine) {
        h.engine_hp = std::max(0.f, h.engine_hp - calibre_dmg * 0.65f);
    } else if (local_hit.z < -def.body.rear * 0.4f && def.caps.has_fuel) {
        h.fuel_hp = std::max(0.f, h.fuel_hp - calibre_dmg * 0.65f);
    } else if (best_door >= 0) {
        h.door_hp[best_door] = std::max(0.f, h.door_hp[best_door] - calibre_dmg * 0.8f);
    }

    sync_parts_and_fire(h, def, upg, ev, true);
    return ev;
}

DamageEvents apply_fall(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float land_vy) {
    DamageEvents ev{};
    if (h.fire_stage == FireStage::Wrecked || !std::isfinite(land_vy) || land_vy <= 75.f) return ev;

    const float dmg = (land_vy - 75.f) * 1.85f;
    const int n = wheel_count_effective(def);
    for (int i = 0; i < n; ++i) {
        h.susp_hp[i] = std::max(0.f, h.susp_hp[i] - dmg);
        if (land_vy > 105.f) {
            wear_tyre(h.tyre_hp[i], (land_vy - 105.f) * 0.9f, ev);
        }
    }
    if (land_vy > 110.f && def.caps.has_engine) {
        h.engine_hp = std::max(0.f, h.engine_hp - (land_vy - 110.f) * 0.8f);
    }
    sync_parts_and_fire(h, def, upg, ev, true);
    return ev;
}

DamageEvents apply_blast(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float dist_blocks) {
    return apply_blast_impl(h, def, upg, dist_blocks, def.damage.blast_radius, def.damage.blast_damage);
}

DamageEvents apply_blast_source(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                                float dist_blocks, float src_blast_radius, float src_blast_damage) {
    return apply_blast_impl(h, def, upg, dist_blocks, src_blast_radius, src_blast_damage);
}

DamageEvents apply_water(HealthState& h, const VehicleDef& def, bool submerged) {
    DamageEvents ev{};
    if (!submerged || !def.caps.has_engine) return ev;
    if (h.fire_stage == FireStage::Wrecked || h.fire_stage == FireStage::Flooded) return ev;
    if (h.fire_stage == FireStage::FullFire) return ev;

    if (h.fire_stage == FireStage::EngineFire) {
        ev.extinguished = true;
    }
    h.fire_stage = FireStage::Flooded;
    h.fuel_leaking = false;
    h.fuel_trail_count = 0;
    ev.flooded = true;
    return ev;
}

bool ignite_fuel_trail(HealthState& h, float wx, float wz, float radius_u) {
    if (!std::isfinite(wx) || !std::isfinite(wz) || !std::isfinite(radius_u) || radius_u <= 0.f || h.fuel_trail_count <= 0)
        return false;
    const float r2 = radius_u * radius_u;
    bool hit = false;
    for (int i = 0; i < h.fuel_trail_count && i < 16; ++i) {
        FuelTrailNode& n = h.fuel_trail[i];
        if (n.life <= 0.f) continue;
        const float dx = n.x - wx, dz = n.z - wz;
        if (dx * dx + dz * dz <= r2) {
            n.burning = true;
            hit = true;
        }
    }
    return hit;
}

void break_door_glass(HealthState& h, const VehicleDef& def, int door_idx) {
    if (door_idx < 0 || door_idx >= def.door_count || door_idx >= 8) return;
    h.door_glass_hp[door_idx] = 0.f;
    safe_clear_bone(h, def.doors[door_idx].glass_bone, nullptr);
    h.mesh_bits |= 1u;
}

DamageEvents step_damage(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg,
                         float speed, float turn_rate, float roll_rad, float pitch_rad,
                         const float wheel_slip[4], float wx, float wy, float wz,
                         bool rain, bool backfire_spark, float dt_sec, DriveEffects& out_fx) {
    DamageEvents ev{};
    const float abs_speed = std::isfinite(speed) ? std::fabs(speed) : 0.f;

    // Skip advancing any state on zero/negative/non-finite elapsed time, but still derive DriveEffects cleanly
    if (!std::isfinite(dt_sec) || dt_sec <= 0.f) {
        compute_drive_effects(h, def, upg, abs_speed, out_fx);
        return ev;
    }

    const float dt = clampf(dt_sec, 0.f, 10.f);
    const float scale = armour_hp_scale(upg);
    const int nwheels = wheel_count_effective(def);

    // Rate-independent integer tick increment (30 Hz => 1/call; 60 Hz => 1 every 2nd call; never overflows)
    h.misfire_ticks = (h.misfire_ticks >= 1000000) ? 0 : (h.misfire_ticks + 1);
    const float dt_ticks_f = dt * 30.0f;
    const int whole_ticks = static_cast<int>(std::floor(dt_ticks_f + 1e-4f));
    const float frac_ticks = std::max(0.f, dt_ticks_f - static_cast<float>(whole_ticks));
    int flat_inc = whole_ticks;
    if (frac_ticks > 1e-4f) {
        const float prev_p = std::fmod(static_cast<float>(h.misfire_ticks - 1) * frac_ticks, 1.0f);
        if (prev_p + frac_ticks >= 1.0f - 1e-4f) ++flat_inc;
    }

    // 1. Tyre powered burnout wear -> flat -> shredded bare rim
    bool any_rim_spark = false;
    for (int i = 0; i < nwheels; ++i) {
        const float slip = (wheel_slip && std::isfinite(wheel_slip[i])) ? clampf(std::fabs(wheel_slip[i]), 0.f, 2.f) : 0.f;
        const bool driven = wheel_is_driven(def, i);
        if (h.tyre_hp[i] > 0.f && slip > 0.55f && driven) {
            if (h.wheel_burnout_ticks[i] < 1000000) h.wheel_burnout_ticks[i] += std::max(1, flat_inc);
            const float max_tyre = std::max(1.f, def.damage.tyre_hp * scale);
            const float wear = (slip - 0.45f) * (max_tyre / 2.5f) * dt;
            wear_tyre(h.tyre_hp[i], wear, ev);
        }

        if (h.tyre_hp[i] <= 0.f) {
            h.tyre_hp[i] = 0.f;
            if (abs_speed > 8.f && h.tyre_flat_ticks[i] < 10000) {
                h.tyre_flat_ticks[i] = std::min(10000, h.tyre_flat_ticks[i] + flat_inc);
            }
            if (h.tyre_flat_ticks[i] >= 90) {
                if (def.caps.has_tyre_bones && i < def.wheel_count) {
                    const int8_t tb = def.wheels[i].tyre_bone;
                    if (tb > 0 && tb != def.wheels[i].rim_bone) {
                        safe_clear_bone(h, tb, &ev.detached_bones);
                    }
                }
                if (abs_speed > 12.f) {
                    any_rim_spark = true;
                    ev.sparks = true;
                }
            }
        }
    }

    // 2. Unconditionally stable sub-stepped door flap spring (safe at any dt_sec, e.g. 1.0 s)
    const int flap_sub = std::max(1, std::min(30, static_cast<int>(std::ceil(dt * 30.f))));
    const float flap_dt = dt / static_cast<float>(flap_sub);
    const float safe_turn = std::isfinite(turn_rate) ? std::fabs(turn_rate) : 0.f;
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        const DoorDef& dr = def.doors[i];
        const float max_dhp = std::max(1.f, dr.hp * scale);
        const float dfrac = h.door_hp[i] / max_dhp;
        if (h.door_hp[i] <= 0.f) {
            h.door_flap[i] = 0.f;
            h.door_flap_vel[i] = 0.f;
        } else if (dfrac < 0.30f) {
            const float target = (dr.kind == DoorKind::Door)
                ? clampf(0.28f + safe_turn * 3.5f, 0.26f, 0.96f)
                : clampf(0.14f + abs_speed * 0.0012f, 0.14f, 0.38f);
            for (int k = 0; k < flap_sub; ++k) {
                const float acc = (target - h.door_flap[i]) * 28.f - h.door_flap_vel[i] * 5.f;
                h.door_flap_vel[i] = clampf(h.door_flap_vel[i] + acc * flap_dt, -20.f, 20.f);
                h.door_flap[i] = clampf(h.door_flap[i] + h.door_flap_vel[i] * flap_dt, 0.f, 1.1f);
            }
        } else {
            h.door_flap[i] *= std::exp(-6.f * dt);
            h.door_flap_vel[i] = 0.f;
        }
    }

    // 3. Dirt accumulation / rain rinse
    if (abs_speed > 5.f) h.dirt = std::min(1.0f, h.dirt + abs_speed * dt * 0.00018f);
    if (rain) h.dirt = std::max(0.f, h.dirt - dt * 0.012f);

    // 4. Engine / fire / rollover / ordered fuel trail transitions (ALL applied BEFORE deriving out_fx)
    if (!def.caps.has_engine) {
        h.fire_stage = FireStage::Clean;
        h.fuel_leaking = false;
        h.fuel_trail_count = 0;
        h.mesh_bits |= 1u;
        compute_drive_effects(h, def, upg, abs_speed, out_fx);
        return ev;
    }

    if (!def.caps.can_burn) {
        // Non-burning powered vehicle preserves Flooded and still suffers smoke/stall
        if (h.fire_stage != FireStage::Flooded && h.fire_stage != FireStage::Wrecked) {
            sync_parts_and_fire(h, def, upg, ev, false);
        }
        h.mesh_bits |= 1u;
        compute_drive_effects(h, def, upg, abs_speed, out_fx);
        return ev;
    }

    // Rollover check: requires continuous inversion for roll_fire_sec (resets immediately when upright)
    if (h.fire_stage < FireStage::EngineFire) {
        const bool inverted = (std::isfinite(roll_rad) && std::fabs(roll_rad) > 1.25f) ||
                              (std::isfinite(pitch_rad) && std::fabs(pitch_rad) > 1.25f);
        if (inverted) {
            h.upside_down_sec += dt;
            if (h.upside_down_sec + kTimeEps >= def.damage.roll_fire_sec) {
                h.fire_stage = FireStage::EngineFire;
                const float cap_eng = def.damage.engine_hp * scale * 0.11f;
                if (h.engine_hp > cap_eng) h.engine_hp = cap_eng;
                h.burn_timer = 0.f;
                ev.started_engine_fire = true;
            }
        } else {
            h.upside_down_sec = 0.f;
        }
    }

    // Ordered 1D fuel trail propagation BEFORE recycling/dropping new nodes (O(N), no bend shortcuts)
    if (h.fuel_leaking && h.fire_stage < FireStage::FullFire) {
        // Step 4a: Propagate flame strictly along consecutive trail segments with one 20480 u/s distance budget
        const float total_budget = 20480.f * dt;
        bool next_burn[16] = {};
        for (int i = 0; i < h.fuel_trail_count && i < 16; ++i) next_burn[i] = h.fuel_trail[i].burning;
        bool newly_lit = false;
        float rem_at_head = 0.f;

        // Forward spread (towards newest node nearest car)
        for (int i = 0; i < h.fuel_trail_count && i < 16; ++i) {
            if (!h.fuel_trail[i].burning) continue;
            float rem = total_budget;
            int k = i;
            while (k + 1 < h.fuel_trail_count && k + 1 < 16) {
                const float seg = std::hypot(h.fuel_trail[k + 1].x - h.fuel_trail[k].x,
                                             h.fuel_trail[k + 1].z - h.fuel_trail[k].z);
                if (seg <= rem + 1e-3f) {
                    rem -= seg;
                    if (!next_burn[k + 1]) { next_burn[k + 1] = true; newly_lit = true; }
                    ++k;
                } else {
                    break;
                }
            }
            if (k == h.fuel_trail_count - 1) {
                rem_at_head = std::max(rem_at_head, rem);
            }
            // Backward spread along chain
            float rem_b = total_budget;
            int kb = i;
            while (kb - 1 >= 0) {
                const float seg = std::hypot(h.fuel_trail[kb - 1].x - h.fuel_trail[kb].x,
                                             h.fuel_trail[kb - 1].z - h.fuel_trail[kb].z);
                if (seg <= rem_b + 1e-3f) {
                    rem_b -= seg;
                    if (!next_burn[kb - 1]) { next_burn[kb - 1] = true; newly_lit = true; }
                    --kb;
                } else {
                    break;
                }
            }
        }
        for (int i = 0; i < h.fuel_trail_count && i < 16; ++i) h.fuel_trail[i].burning = next_burn[i];

        // Backfire pop or bare-rim sparks ignite trail head nearest car
        if ((backfire_spark || any_rim_spark) && h.fuel_trail_count > 0) {
            h.fuel_trail[h.fuel_trail_count - 1].burning = true;
            ev.fuel_ignited = true;
            rem_at_head = std::max(rem_at_head, total_budget);
        }
        if (newly_lit) ev.fuel_ignited = true;

        // Check whether burning trail head reaches the rear tank
        if (h.fuel_trail_count > 0 && h.fuel_trail[h.fuel_trail_count - 1].burning) {
            const FuelTrailNode& head = h.fuel_trail[h.fuel_trail_count - 1];
            const float d_car = std::hypot(head.x - wx, head.z - wz);
            if (d_car <= std::max(450.f, rem_at_head)) {
                h.fire_stage = FireStage::FullFire;
                h.burn_timer = def.damage.burn_sec;
                ev.started_full_fire = true;
                ev.fuel_ignited = true;
            }
        }

        // Step 4b: Age & prune expired trail nodes
        int write = 0;
        for (int i = 0; i < h.fuel_trail_count && i < 16; ++i) {
            h.fuel_trail[i].life -= dt;
            if (h.fuel_trail[i].life > 0.f) {
                h.fuel_trail[write++] = h.fuel_trail[i];
            }
        }
        h.fuel_trail_count = write;

        // Step 4c: Drop new node when moving >= 180 u (preserving active ignition if only node 0 is burning)
        if (h.fire_stage < FireStage::FullFire && std::isfinite(wx) && std::isfinite(wy) && std::isfinite(wz)) {
            bool drop = (h.fuel_trail_count == 0);
            if (!drop) {
                const FuelTrailNode& last = h.fuel_trail[h.fuel_trail_count - 1];
                const float dx = wx - last.x, dz = wz - last.z;
                if (dx * dx + dz * dz >= 180.f * 180.f) drop = true;
            }
            if (drop) {
                if (h.fuel_trail_count >= 16) {
                    const bool preserve_burn0 = h.fuel_trail[0].burning && !h.fuel_trail[1].burning;
                    for (int i = 1; i < 16; ++i) h.fuel_trail[i - 1] = h.fuel_trail[i];
                    if (preserve_burn0) h.fuel_trail[0].burning = true;
                    h.fuel_trail_count = 15;
                }
                h.fuel_trail[h.fuel_trail_count++] = {wx, wy, wz, 10.0f, false};
            }
        }
    }

    // Re-evaluate smoke/EngineFire stage from non-zero HP (never auto-igniting zero-HP loaded cars to FullFire)
    const float max_eng = std::max(1.f, def.damage.engine_hp * scale);
    const float eng_frac = clampf(h.engine_hp / max_eng, 0.f, 1.f);
    if (h.fire_stage < FireStage::EngineFire) {
        if (h.engine_hp > 0.f && eng_frac < 0.12f) {
            h.fire_stage = FireStage::EngineFire;
            h.burn_timer = 0.f;
            ev.started_engine_fire = true;
        } else {
            sync_parts_and_fire(h, def, upg, ev, false);
        }
    }

    switch (h.fire_stage) {
    case FireStage::SmokeBlack:
        if (abs_speed < 15.f) {
            if (h.stall_crank == 0 && (h.misfire_ticks % 90) == 0) h.stall_crank = 24;
            else if (h.stall_crank > 0) --h.stall_crank;
        } else {
            h.stall_crank = 0;
        }
        break;
    case FireStage::EngineFire: {
        if (rain && abs_speed < 3.f && eng_frac > 0.06f) {
            h.burn_timer += dt;
            if (h.burn_timer + kTimeEps >= 2.5f) {
                h.fire_stage = FireStage::SmokeBlack;
                h.engine_hp = std::max(h.engine_hp, max_eng * 0.13f);
                h.burn_timer = 0.f;
                ev.extinguished = true;
                break;
            }
        } else {
            h.burn_timer = 0.f;
        }

        const float rain_mul = rain ? 0.50f : 1.0f;
        h.engine_hp = std::max(0.f, h.engine_hp - def.damage.fire_drain_rate * rain_mul * dt);
        h.scorch = std::min(1.0f, h.scorch + dt * 0.04f);
        if (h.engine_hp <= 0.f) {
            h.fire_stage = FireStage::FullFire;
            h.burn_timer = def.damage.burn_sec;
            ev.started_full_fire = true;
        }
        break;
    }
    case FireStage::FullFire:
        h.burn_timer -= dt;
        h.scorch = std::min(1.0f, h.scorch + dt * (0.65f / std::max(0.5f, def.damage.burn_sec)));
        if (h.burn_timer <= kTimeEps) {
            trigger_explosion(h, def, ev);
        }
        break;
    case FireStage::Wrecked:
        h.smoulder_timer = std::max(0.f, h.smoulder_timer - dt);
        break;
    default:
        break;
    }

    h.mesh_bits |= 1u;
    compute_drive_effects(h, def, upg, abs_speed, out_fx);
    return ev;
}

float overall_damage_ratio(const HealthState& h, const VehicleDef& def, const UpgradeLevels& upg) {
    if (h.fire_stage == FireStage::Wrecked) return 1.0f;
    const float s = armour_hp_scale(upg);
    double sum_loss = 0.0;
    double sum_weight = 0.0;

    auto add = [&](float cur, float max_v, double w) {
        if (max_v <= 0.f) return;
        const double frac = clampf(cur / max_v, 0.f, 1.f);
        sum_loss += (1.0 - frac) * w;
        sum_weight += w;
    };

    if (def.caps.has_engine) add(h.engine_hp, def.damage.engine_hp * s, 3.0);
    if (def.caps.has_fuel)   add(h.fuel_hp, def.damage.fuel_hp * s, 1.5);
    add(h.steering_hp, def.damage.steering_hp * s, 1.0);

    const int nwheels = wheel_count_effective(def);
    for (int i = 0; i < nwheels; ++i) {
        add(h.tyre_hp[i], def.damage.tyre_hp * s, 0.75);
        add(h.susp_hp[i], def.damage.susp_hp * s, 0.75);
    }
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        add(h.door_hp[i], def.doors[i].hp * s, 0.6);
        if (def.doors[i].glass_bone > 0) add(h.door_glass_hp[i], def.damage.door_glass_hp * s, 0.3);
    }
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        add(h.part_hp[i], def.parts[i].hp * s, 0.6);
    }
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        add(h.light_hp[i], def.lights[i].hp * s, 0.25);
    }

    if (sum_weight <= 0.0) return 0.f;
    return clampf(static_cast<float>(sum_loss / sum_weight), 0.f, 1.f);
}

void export_named_health(const HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, float out_norm[32]) {
    for (int i = 0; i < 32; ++i) out_norm[i] = 1.0f;
    const float s = armour_hp_scale(upg);
    auto ratio = [](float cur, float max_v) -> float {
        return max_v > 0.f ? clampf(cur / max_v, 0.f, 1.f) : 1.0f;
    };

    out_norm[static_cast<int>(PartSlotId::Engine)]   = ratio(h.engine_hp, def.damage.engine_hp * s);
    out_norm[static_cast<int>(PartSlotId::FuelTank)] = ratio(h.fuel_hp, def.damage.fuel_hp * s);
    out_norm[static_cast<int>(PartSlotId::Steering)] = ratio(h.steering_hp, def.damage.steering_hp * s);

    // Canonical wheel slot mapping (invariant to .vehicle wheel declaration order)
    for (int slot = 0; slot < 4; ++slot) {
        const int idx = wheel_idx_for_slot(def, slot, false);
        if (idx >= 0 && idx < 4) {
            out_norm[static_cast<int>(PartSlotId::TyreFL) + slot] = ratio(h.tyre_hp[idx], def.damage.tyre_hp * s);
            out_norm[static_cast<int>(PartSlotId::SuspFL) + slot] = ratio(h.susp_hp[idx], def.damage.susp_hp * s);
        }
    }

    const PartSlotId part_slots[] = {
        PartSlotId::BumperF, PartSlotId::BumperR, PartSlotId::WingFL, PartSlotId::WingFR,
        PartSlotId::GlassFront, PartSlotId::GlassRear, PartSlotId::RoofExtra
    };
    for (PartSlotId sl : part_slots) {
        const int idx = find_part_slot(def, sl);
        if (idx >= 0) out_norm[static_cast<int>(sl)] = ratio(h.part_hp[idx], def.parts[idx].hp * s);
    }

    // Route hatch/tailgate rear glass through GlassRear when no dedicated GlassRear part exists
    if (find_part_slot(def, PartSlotId::GlassRear) < 0) {
        const int boot = find_door_slot(def, PartSlotId::Boot);
        if (boot >= 0 && def.doors[boot].glass_bone > 0) {
            out_norm[static_cast<int>(PartSlotId::GlassRear)] = ratio(h.door_glass_hp[boot], def.damage.door_glass_hp * s);
        }
    }

    // Unify shared-bone TaxiSign light into RoofExtra slot
    const int roof_idx = find_part_slot(def, PartSlotId::RoofExtra);
    if (roof_idx >= 0) {
        const int8_t rb = def.parts[roof_idx].bone;
        for (int i = 0; i < def.light_count && i < 6; ++i) {
            if (def.lights[i].kind == LightKind::TaxiSign && def.lights[i].bone == rb) {
                const float l_r = ratio(h.light_hp[i], def.lights[i].hp * s);
                out_norm[static_cast<int>(PartSlotId::RoofExtra)] =
                    std::min(out_norm[static_cast<int>(PartSlotId::RoofExtra)], l_r);
            }
        }
    }

    const PartSlotId door_slots[] = {
        PartSlotId::Bonnet, PartSlotId::Boot,
        PartSlotId::DoorFL, PartSlotId::DoorFR, PartSlotId::DoorRL, PartSlotId::DoorRR
    };
    for (PartSlotId sl : door_slots) {
        const int idx = find_door_slot(def, sl);
        if (idx >= 0) out_norm[static_cast<int>(sl)] = ratio(h.door_hp[idx], def.doors[idx].hp * s);
    }

    const PartSlotId d_for_glass[] = {
        PartSlotId::DoorFL, PartSlotId::DoorFR, PartSlotId::DoorRL, PartSlotId::DoorRR
    };
    for (int i = 0; i < 4; ++i) {
        const int idx = find_door_slot(def, d_for_glass[i]);
        if (idx >= 0) {
            out_norm[static_cast<int>(PartSlotId::GlassDoorFL) + i] =
                ratio(h.door_glass_hp[idx], def.damage.door_glass_hp * s);
        }
    }

    for (int i = 0; i < 4; ++i) {
        const int idx = find_light_slot(def, i);
        if (idx >= 0) {
            out_norm[static_cast<int>(PartSlotId::LightFL) + i] = ratio(h.light_hp[idx], def.lights[idx].hp * s);
        }
    }
}

void import_named_health(HealthState& h, const VehicleDef& def, const UpgradeLevels& upg, const float in_norm[32]) {
    init_health(h, def, upg);
    const float s = armour_hp_scale(upg);
    auto val = [&](PartSlotId sl) -> float {
        const float f = in_norm[static_cast<int>(sl)];
        return std::isfinite(f) ? clampf(f, 0.f, 1.f) : 1.0f;
    };

    h.engine_hp   = val(PartSlotId::Engine)   * def.damage.engine_hp * s;
    h.fuel_hp     = val(PartSlotId::FuelTank) * def.damage.fuel_hp * s;
    h.steering_hp = val(PartSlotId::Steering) * def.damage.steering_hp * s;

    for (int slot = 0; slot < 4; ++slot) {
        const int idx = wheel_idx_for_slot(def, slot, false);
        if (idx >= 0 && idx < 4) {
            h.tyre_hp[idx] = val(static_cast<PartSlotId>(static_cast<int>(PartSlotId::TyreFL) + slot)) * def.damage.tyre_hp * s;
            h.susp_hp[idx] = val(static_cast<PartSlotId>(static_cast<int>(PartSlotId::SuspFL) + slot)) * def.damage.susp_hp * s;
        }
    }

    const PartSlotId part_slots[] = {
        PartSlotId::BumperF, PartSlotId::BumperR, PartSlotId::WingFL, PartSlotId::WingFR,
        PartSlotId::GlassFront, PartSlotId::GlassRear, PartSlotId::RoofExtra
    };
    for (PartSlotId sl : part_slots) {
        const int idx = find_part_slot(def, sl);
        if (idx >= 0) h.part_hp[idx] = val(sl) * def.parts[idx].hp * s;
    }

    // Restore hatch/tailgate rear glass from GlassRear when no dedicated GlassRear part exists
    if (find_part_slot(def, PartSlotId::GlassRear) < 0) {
        const int boot = find_door_slot(def, PartSlotId::Boot);
        if (boot >= 0 && def.doors[boot].glass_bone > 0) {
            h.door_glass_hp[boot] = val(PartSlotId::GlassRear) * def.damage.door_glass_hp * s;
        }
    }

    // Restore shared-bone TaxiSign light HP from RoofExtra
    const int roof_idx = find_part_slot(def, PartSlotId::RoofExtra);
    if (roof_idx >= 0) {
        const int8_t rb = def.parts[roof_idx].bone;
        const float rf = val(PartSlotId::RoofExtra);
        for (int i = 0; i < def.light_count && i < 6; ++i) {
            if (def.lights[i].kind == LightKind::TaxiSign && def.lights[i].bone == rb) {
                h.light_hp[i] = rf * def.lights[i].hp * s;
            }
        }
    }

    const PartSlotId door_slots[] = {
        PartSlotId::Bonnet, PartSlotId::Boot,
        PartSlotId::DoorFL, PartSlotId::DoorFR, PartSlotId::DoorRL, PartSlotId::DoorRR
    };
    for (PartSlotId sl : door_slots) {
        const int idx = find_door_slot(def, sl);
        if (idx >= 0) h.door_hp[idx] = val(sl) * def.doors[idx].hp * s;
    }

    const PartSlotId d_for_glass[] = {
        PartSlotId::DoorFL, PartSlotId::DoorFR, PartSlotId::DoorRL, PartSlotId::DoorRR
    };
    for (int i = 0; i < 4; ++i) {
        const int idx = find_door_slot(def, d_for_glass[i]);
        if (idx >= 0) {
            h.door_glass_hp[idx] =
                val(static_cast<PartSlotId>(static_cast<int>(PartSlotId::GlassDoorFL) + i)) * def.damage.door_glass_hp * s;
        }
    }

    for (int i = 0; i < 4; ++i) {
        const int idx = find_light_slot(def, i);
        if (idx >= 0) {
            h.light_hp[idx] = val(static_cast<PartSlotId>(static_cast<int>(PartSlotId::LightFL) + i)) * def.lights[idx].hp * s;
        }
    }

    // Rebuild mesh_bits safely without starting fires or explosion countdowns on loaded cars
    DamageEvents ignored{};
    sync_parts_and_fire(h, def, upg, ignored, false);
    if (def.caps.has_engine && def.caps.can_burn && h.engine_hp <= 0.f && h.fuel_hp <= 0.f) {
        // Both engine and fuel tank at 0 => restore as inert already-burnt wreck
        h.fire_stage = FireStage::Wrecked;
        h.exploded_once = true;
        h.smoulder_timer = 0.f;
        h.scorch = 1.0f;
        h.fuel_leaking = false;
    } else if (h.fuel_hp <= 0.f) {
        // Emptied/ruptured stored tank stays inert/stalled until repaired (no spontaneous ignition)
        h.fuel_leaking = false;
    }
}

}} // namespace trmod::veh
