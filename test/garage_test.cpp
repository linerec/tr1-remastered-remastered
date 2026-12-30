// Offline unit test suite for src/vehicle_events.h and src/vehicle_garage.{h,cpp}.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../src/vehicle_garage.h"
#include "../src/vehicle_names.h"
#include "../src/city_gl.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

using namespace trmod::veh;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (ok) ++g_pass;
    else ++g_fail;
}

static bool near_f(float a, float b, float eps = 1e-4f) {
    return std::isfinite(a) && std::isfinite(b) && std::fabs(a - b) <= eps;
}

static void set_cstr(char* dst, size_t cap, const char* src) {
    std::memset(dst, 0, cap);
    const size_t n = std::strlen(src);
    std::memcpy(dst, src, n < cap - 1 ? n : cap - 1);
}

static VehicleDef make_car_base(const char* id, Rarity rarity, int value, float hotwire_sec, bool alarm) {
    VehicleDef d{};
    set_cstr(d.id, sizeof(d.id), id);
    set_cstr(d.name, sizeof(d.name), id);
    d.level = 0;
    d.object_id = 139;
    d.archetype = Archetype::Car;
    d.rarity = rarity;
    d.value = value;
    d.lock_chance = 1.0f;
    d.hotwire_sec = hotwire_sec;
    d.alarm = alarm;
    d.caps = CapabilityFlags{};
    d.damage.engine_hp = 180.0f;
    d.damage.fuel_hp = 90.0f;
    d.damage.steering_hp = 120.0f;
    d.damage.susp_hp = 130.0f;
    d.damage.tyre_hp = 50.0f;
    d.damage.door_glass_hp = 35.0f;

    const char* wids[4] = {"fl", "fr", "rl", "rr"};
    d.wheel_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.wheels[i].id, sizeof(d.wheels[i].id), wids[i]);
        d.wheels[i].rim_bone = static_cast<int8_t>(2 + i * 2);
        d.wheels[i].tyre_bone = static_cast<int8_t>(3 + i * 2);
    }

    const char* dids[4] = {"door_fl", "door_fr", "door_rl", "door_rr"};
    d.door_count = 6;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.doors[i].id, sizeof(d.doors[i].id), dids[i]);
        d.doors[i].bone = static_cast<int8_t>(10 + i * 2);
        d.doors[i].glass_bone = static_cast<int8_t>(11 + i * 2);
        d.doors[i].kind = DoorKind::Door;
        d.doors[i].hp = 110.0f;
    }
    set_cstr(d.doors[4].id, sizeof(d.doors[4].id), "bonnet");
    d.doors[4].bone = 18;
    d.doors[4].kind = DoorKind::Bonnet;
    d.doors[4].hp = 110.0f;
    set_cstr(d.doors[5].id, sizeof(d.doors[5].id), "boot");
    d.doors[5].bone = 19;
    d.doors[5].kind = DoorKind::Boot;
    d.doors[5].hp = 110.0f;

    d.part_count = 7;
    set_cstr(d.parts[0].id, sizeof(d.parts[0].id), "bumper_f");
    d.parts[0].bone = 20; d.parts[0].zone = Zone::Front; d.parts[0].kind = PartKind::Bumper; d.parts[0].hp = 120.0f;
    set_cstr(d.parts[1].id, sizeof(d.parts[1].id), "bumper_r");
    d.parts[1].bone = 21; d.parts[1].zone = Zone::Rear; d.parts[1].kind = PartKind::Bumper; d.parts[1].hp = 120.0f;
    set_cstr(d.parts[2].id, sizeof(d.parts[2].id), "wing_fl");
    d.parts[2].bone = 22; d.parts[2].zone = Zone::FL; d.parts[2].kind = PartKind::Wing; d.parts[2].hp = 100.0f;
    set_cstr(d.parts[3].id, sizeof(d.parts[3].id), "wing_fr");
    d.parts[3].bone = 23; d.parts[3].zone = Zone::FR; d.parts[3].kind = PartKind::Wing; d.parts[3].hp = 100.0f;
    set_cstr(d.parts[4].id, sizeof(d.parts[4].id), "glass_front");
    d.parts[4].bone = 24; d.parts[4]. alt_bone = 25; d.parts[4].zone = Zone::Front; d.parts[4].kind = PartKind::GlassFront; d.parts[4].hp = 60.0f; d.parts[4].detachable = false;
    set_cstr(d.parts[5].id, sizeof(d.parts[5].id), "glass_rear");
    d.parts[5].bone = 26; d.parts[5].zone = Zone::Rear; d.parts[5].kind = PartKind::GlassRear; d.parts[5].hp = 45.0f; d.parts[5].detachable = false;
    set_cstr(d.parts[6].id, sizeof(d.parts[6].id), "roof_extra");
    d.parts[6].bone = 31; d.parts[6].zone = Zone::Roof; d.parts[6].kind = PartKind::RoofExtra; d.parts[6].hp = 50.0f;

    const char* lids[4] = {"fl", "fr", "rl", "rr"};
    d.light_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.lights[i].id, sizeof(d.lights[i].id), lids[i]);
        d.lights[i].bone = static_cast<int8_t>(27 + i);
        d.lights[i].kind = i < 2 ? LightKind::Headlight : LightKind::Taillight;
        d.lights[i].hp = 40.0f;
    }
    return d;
}

static VehicleDef make_wendover() {
    VehicleDef d = make_car_base("wendover", Rarity::Common, 900, 2.0f, false);
    d.part_count = 6; // civilian Wendover leaves bone 31 empty
    d.livery_count = 2;
    set_cstr(d.liveries[0].id, sizeof(d.liveries[0].id), "navy");
    d.liveries[0].paint[0] = 34; d.liveries[0].paint[1] = 52; d.liveries[0].paint[2] = 84;
    set_cstr(d.liveries[1].id, sizeof(d.liveries[1].id), "claret");
    d.liveries[1].paint[0] = 108; d.liveries[1].paint[1] = 32; d.liveries[1].paint[2] = 42;
    return d;
}

static VehicleDef make_wendover_taxi() {
    VehicleDef d = make_car_base("wendover_taxi", Rarity::Common, 750, 2.0f, false);
    d.object_id = 137;
    // Shared bone 31 roof_extra part + TaxiSign light (docs/VEHICLES.md 691-708)
    d.light_count = 5;
    set_cstr(d.lights[4].id, sizeof(d.lights[4].id), "roof");
    d.lights[4].bone = 31;
    d.lights[4].kind = LightKind::TaxiSign;
    d.lights[4].hp = 50.0f;
    d.livery_count = 1;
    set_cstr(d.liveries[0].id, sizeof(d.liveries[0].id), "hackney");
    d.liveries[0].paint[0] = 26; d.liveries[0].paint[1] = 28; d.liveries[0].paint[2] = 32;
    d.liveries[0].roof_paint[0] = 222; d.liveries[0].roof_paint[1] = 212; d.liveries[0].roof_paint[2] = 178;
    d.liveries[0].has_roof_paint = true;
    d.liveries[0].show_extra = true;
    return d;
}

// Exact Moorland 90 rig from docs/VEHICLES.md 714-980 (2 front doors, side tailgate with glass_bone 16,
// spare_wheel on bone 17 AND roof_extra rack on bone 28, two-tone safari roof liveries).
static VehicleDef make_moorland90() {
    VehicleDef d{};
    set_cstr(d.id, sizeof(d.id), "moorland90");
    set_cstr(d.name, sizeof(d.name), "Moorland 90");
    d.object_id = 140;
    d.archetype = Archetype::Car;
    d.rarity = Rarity::Uncommon;
    d.value = 1400;
    d.lock_chance = 0.45f;
    d.hotwire_sec = 2.2f;
    d.alarm = false;
    d.damage.engine_hp = 280.0f;
    d.damage.fuel_hp = 150.0f;
    d.damage.steering_hp = 200.0f;
    d.damage.susp_hp = 240.0f;
    d.damage.tyre_hp = 85.0f;
    d.damage.door_glass_hp = 45.0f;

    const char* wids[4] = {"fl", "fr", "rl", "rr"};
    d.wheel_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.wheels[i].id, sizeof(d.wheels[i].id), wids[i]);
        d.wheels[i].rim_bone = static_cast<int8_t>(2 + i * 2);
        d.wheels[i].tyre_bone = static_cast<int8_t>(3 + i * 2);
    }

    d.door_count = 4;
    set_cstr(d.doors[0].id, sizeof(d.doors[0].id), "door_fl");
    d.doors[0].bone = 10; d.doors[0].glass_bone = 11; d.doors[0].kind = DoorKind::Door; d.doors[0].hp = 160.0f;
    set_cstr(d.doors[1].id, sizeof(d.doors[1].id), "door_fr");
    d.doors[1].bone = 12; d.doors[1].glass_bone = 13; d.doors[1].kind = DoorKind::Door; d.doors[1].hp = 160.0f;
    set_cstr(d.doors[2].id, sizeof(d.doors[2].id), "bonnet");
    d.doors[2].bone = 14; d.doors[2].glass_bone = -1; d.doors[2].kind = DoorKind::Bonnet; d.doors[2].hp = 160.0f;
    set_cstr(d.doors[3].id, sizeof(d.doors[3].id), "boot");
    d.doors[3].bone = 15; d.doors[3].glass_bone = 16; d.doors[3].kind = DoorKind::Tailgate; d.doors[3].hp = 170.0f;

    d.part_count = 7;
    set_cstr(d.parts[0].id, sizeof(d.parts[0].id), "spare_wheel");
    d.parts[0].bone = 17; d.parts[0].zone = Zone::Rear; d.parts[0].kind = PartKind::RoofExtra; d.parts[0].hp = 95.0f;
    set_cstr(d.parts[1].id, sizeof(d.parts[1].id), "bumper_f");
    d.parts[1].bone = 18; d.parts[1].zone = Zone::Front; d.parts[1].kind = PartKind::Bumper; d.parts[1].hp = 220.0f;
    set_cstr(d.parts[2].id, sizeof(d.parts[2].id), "bumper_r");
    d.parts[2].bone = 19; d.parts[2].zone = Zone::Rear; d.parts[2].kind = PartKind::Bumper; d.parts[2].hp = 200.0f;
    set_cstr(d.parts[3].id, sizeof(d.parts[3].id), "wing_fl");
    d.parts[3].bone = 20; d.parts[3].zone = Zone::FL; d.parts[3].kind = PartKind::Wing; d.parts[3].hp = 150.0f;
    set_cstr(d.parts[4].id, sizeof(d.parts[4].id), "wing_fr");
    d.parts[4].bone = 21; d.parts[4].zone = Zone::FR; d.parts[4].kind = PartKind::Wing; d.parts[4].hp = 150.0f;
    set_cstr(d.parts[5].id, sizeof(d.parts[5].id), "glass_front");
    d.parts[5].bone = 22; d.parts[5].alt_bone = 23; d.parts[5].zone = Zone::Front; d.parts[5].kind = PartKind::GlassFront; d.parts[5].hp = 80.0f; d.parts[5].detachable = false;
    set_cstr(d.parts[6].id, sizeof(d.parts[6].id), "roof_extra");
    d.parts[6].bone = 28; d.parts[6].zone = Zone::Roof; d.parts[6].kind = PartKind::RoofExtra; d.parts[6].hp = 90.0f;

    const char* lids[4] = {"fl", "fr", "rl", "rr"};
    d.light_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.lights[i].id, sizeof(d.lights[i].id), lids[i]);
        d.lights[i].bone = static_cast<int8_t>(24 + i);
        d.lights[i].kind = i < 2 ? LightKind::Headlight : LightKind::Taillight;
        d.lights[i].hp = 60.0f;
    }

    d.livery_count = 2;
    set_cstr(d.liveries[0].id, sizeof(d.liveries[0].id), "estate_green");
    d.liveries[0].paint[0] = 46; d.liveries[0].paint[1] = 84; d.liveries[0].paint[2] = 56;
    d.liveries[0].roof_paint[0] = 226; d.liveries[0].roof_paint[1] = 220; d.liveries[0].roof_paint[2] = 202;
    d.liveries[0].has_roof_paint = true; d.liveries[0].show_extra = true;

    set_cstr(d.liveries[1].id, sizeof(d.liveries[1].id), "coastguard_navy");
    d.liveries[1].paint[0] = 32; d.liveries[1].paint[1] = 52; d.liveries[1].paint[2] = 86;
    d.liveries[1].roof_paint[0] = 232; d.liveries[1].roof_paint[1] = 234; d.liveries[1].roof_paint[2] = 236;
    d.liveries[1].has_roof_paint = true; d.liveries[1].show_extra = true;
    return d;
}

// Exact Aldwych GT rig from docs/VEHICLES.md 996-1267 (2 coupe doors, lifting hatch boot with glass_bone 16, no standalone glass_rear).
static VehicleDef make_aldwych_gt() {
    VehicleDef d{};
    set_cstr(d.id, sizeof(d.id), "aldwych_gt");
    set_cstr(d.name, sizeof(d.name), "Aldwych GT");
    d.object_id = 119;
    d.archetype = Archetype::Car;
    d.rarity = Rarity::Rare;
    d.value = 3200;
    d.lock_chance = 1.0f;
    d.hotwire_sec = 3.5f;
    d.alarm = true;
    d.damage.engine_hp = 160.0f;
    d.damage.fuel_hp = 80.0f;
    d.damage.steering_hp = 105.0f;
    d.damage.susp_hp = 110.0f;
    d.damage.tyre_hp = 45.0f;
    d.damage.door_glass_hp = 35.0f;

    const char* wids[4] = {"fl", "fr", "rl", "rr"};
    d.wheel_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.wheels[i].id, sizeof(d.wheels[i].id), wids[i]);
        d.wheels[i].rim_bone = static_cast<int8_t>(2 + i * 2);
        d.wheels[i].tyre_bone = static_cast<int8_t>(3 + i * 2);
    }

    d.door_count = 4;
    set_cstr(d.doors[0].id, sizeof(d.doors[0].id), "door_fl");
    d.doors[0].bone = 10; d.doors[0].glass_bone = 11; d.doors[0].kind = DoorKind::Door; d.doors[0].hp = 90.0f;
    set_cstr(d.doors[1].id, sizeof(d.doors[1].id), "door_fr");
    d.doors[1].bone = 12; d.doors[1].glass_bone = 13; d.doors[1].kind = DoorKind::Door; d.doors[1].hp = 90.0f;
    set_cstr(d.doors[2].id, sizeof(d.doors[2].id), "bonnet");
    d.doors[2].bone = 14; d.doors[2].glass_bone = -1; d.doors[2].kind = DoorKind::Bonnet; d.doors[2].hp = 90.0f;
    set_cstr(d.doors[3].id, sizeof(d.doors[3].id), "boot");
    d.doors[3].bone = 15; d.doors[3].glass_bone = 16; d.doors[3].kind = DoorKind::Hatch; d.doors[3].hp = 90.0f;

    d.part_count = 6;
    set_cstr(d.parts[0].id, sizeof(d.parts[0].id), "bumper_f");
    d.parts[0].bone = 17; d.parts[0].zone = Zone::Front; d.parts[0].kind = PartKind::Bumper; d.parts[0].hp = 95.0f;
    set_cstr(d.parts[1].id, sizeof(d.parts[1].id), "bumper_r");
    d.parts[1].bone = 18; d.parts[1].zone = Zone::Rear; d.parts[1].kind = PartKind::Bumper; d.parts[1].hp = 95.0f;
    set_cstr(d.parts[2].id, sizeof(d.parts[2].id), "wing_fl");
    d.parts[2].bone = 19; d.parts[2].zone = Zone::FL; d.parts[2].kind = PartKind::Wing; d.parts[2].hp = 85.0f;
    set_cstr(d.parts[3].id, sizeof(d.parts[3].id), "wing_fr");
    d.parts[3].bone = 20; d.parts[3].zone = Zone::FR; d.parts[3].kind = PartKind::Wing; d.parts[3].hp = 85.0f;
    set_cstr(d.parts[4].id, sizeof(d.parts[4].id), "glass_front");
    d.parts[4].bone = 21; d.parts[4].alt_bone = 22; d.parts[4].zone = Zone::Front; d.parts[4].kind = PartKind::GlassFront; d.parts[4].hp = 55.0f; d.parts[4].detachable = false;
    set_cstr(d.parts[5].id, sizeof(d.parts[5].id), "roof_extra");
    d.parts[5].bone = 27; d.parts[5].zone = Zone::Roof; d.parts[5].kind = PartKind::RoofExtra; d.parts[5].hp = 45.0f;

    const char* lids[4] = {"fl", "fr", "rl", "rr"};
    d.light_count = 4;
    for (int i = 0; i < 4; ++i) {
        set_cstr(d.lights[i].id, sizeof(d.lights[i].id), lids[i]);
        d.lights[i].bone = static_cast<int8_t>(23 + i);
        d.lights[i].kind = i < 2 ? LightKind::Headlight : LightKind::Taillight;
        d.lights[i].hp = 35.0f;
    }

    d.livery_count = 2;
    set_cstr(d.liveries[0].id, sizeof(d.liveries[0].id), "midnight");
    d.liveries[0].paint[0] = 28; d.liveries[0].paint[1] = 48; d.liveries[0].paint[2] = 92;
    set_cstr(d.liveries[1].id, sizeof(d.liveries[1].id), "signal_red");
    d.liveries[1].paint[0] = 178; d.liveries[1].paint[1] = 28; d.liveries[1].paint[2] = 32;
    return d;
}

static VehicleDef make_aldwych_special() {
    VehicleDef d = make_aldwych_gt();
    set_cstr(d.id, sizeof(d.id), "aldwych_special");
    set_cstr(d.name, sizeof(d.name), "Aldwych Special");
    d.rarity = Rarity::OneOff;
    d.value = 5500;
    d.hotwire_sec = 4.0f;
    d.livery_count = 1;
    set_cstr(d.liveries[0].id, sizeof(d.liveries[0].id), "night_meet_gold");
    d.liveries[0].paint[0] = 18; d.liveries[0].paint[1] = 76; d.liveries[0].paint[2] = 46;
    d.liveries[0].roof_paint[0] = 212; d.liveries[0].roof_paint[1] = 174; d.liveries[0].roof_paint[2] = 68;
    d.liveries[0].has_roof_paint = true;
    d.liveries[0].show_extra = true;
    return d;
}

static VehicleDef make_bicycle() {
    VehicleDef d{};
    set_cstr(d.id, sizeof(d.id), "bicycle");
    set_cstr(d.name, sizeof(d.name), "Touring Roadster");
    d.object_id = 118;
    d.archetype = Archetype::Pedal;
    d.rarity = Rarity::Common;
    d.value = 180;
    d.lock_chance = 0.0f;
    d.caps.has_engine = false;
    d.caps.has_fuel = false;
    d.caps.can_burn = false;
    d.caps.can_explode = false;
    d.caps.has_doors = false;
    d.caps.has_glass = false;
    d.caps.can_upgrade_power = false;
    d.wheel_count = 2;
    set_cstr(d.wheels[0].id, sizeof(d.wheels[0].id), "fl");
    set_cstr(d.wheels[1].id, sizeof(d.wheels[1].id), "rl");
    return d;
}

static bool slots_equal(const OwnedSlot& a, const OwnedSlot& b) {
    if (a.occupied != b.occupied || a.wrecked != b.wrecked || a.insured != b.insured ||
        a.outside_garage != b.outside_garage || a.quarantined != b.quarantined ||
        a.has_roof_paint != b.has_roof_paint || a.show_extra != b.show_extra ||
        a.flooded != b.flooded || a.has_aux_health != b.has_aux_health) {
        return false;
    }
    if (std::strcmp(a.def_id, b.def_id) != 0 || std::strcmp(a.livery_id, b.livery_id) != 0)
        return false;
    for (int i = 0; i < 3; ++i) {
        if (a.paint[i] != b.paint[i] || a.roof_paint[i] != b.roof_paint[i]) return false;
    }
    if (a.upgrades.engine != b.upgrades.engine || a.upgrades.brakes != b.upgrades.brakes ||
        a.upgrades.tyres != b.upgrades.tyres || a.upgrades.suspension != b.upgrades.suspension ||
        a.upgrades.armour != b.upgrades.armour || a.upgrades.nitrous != b.upgrades.nitrous) {
        return false;
    }
    for (int p = 0; p < 32; ++p) if (!near_f(a.part_norm[p], b.part_norm[p], 1e-6f)) return false;
    for (int p = 0; p < 16; ++p) if (!near_f(a.aux_part_norm[p], b.aux_part_norm[p], 1e-6f)) return false;
    for (int p = 0; p < 8; ++p)  if (!near_f(a.aux_door_glass_norm[p], b.aux_door_glass_norm[p], 1e-6f)) return false;
    for (int p = 0; p < 6; ++p)  if (!near_f(a.aux_light_norm[p], b.aux_light_norm[p], 1e-6f)) return false;
    return near_f(a.dirt, b.dirt, 1e-6f) &&
           near_f(a.parked_x, b.parked_x, 1e-6f) &&
           near_f(a.parked_y, b.parked_y, 1e-6f) &&
           near_f(a.parked_z, b.parked_z, 1e-6f) &&
           near_f(a.parked_yaw, b.parked_yaw, 1e-6f) &&
           a.parked_room == b.parked_room;
}

static bool garage_equal(const GarageData& a, const GarageData& b) {
    if (a.pence != b.pence || a.one_off_count != b.one_off_count || a.read_only != b.read_only)
        return false;
    for (int i = 0; i < kGarageBays; ++i) {
        if (!slots_equal(a.bays[i], b.bays[i])) return false;
    }
    for (int i = 0; i < a.one_off_count; ++i) {
        if (std::strcmp(a.one_offs[i].def_id, b.one_offs[i].def_id) != 0 ||
            a.one_offs[i].state != b.one_offs[i].state) {
            return false;
        }
    }
    for (int i = 0; i < kMaxTrials; ++i) {
        if (a.best_trial_ticks[i] != b.best_trial_ticks[i] ||
            a.trial_medals[i] != b.trial_medals[i]) {
            return false;
        }
    }
    return true;
}

static uint32_t test_fnv1a(const char* s) {
    uint32_t h = 2166136261u;
    while (*s) {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619u;
    }
    return h;
}

static uint32_t test_fnv1a_bytes(const uint8_t* data, size_t n, uint32_t seed = 2166136261u) {
    uint32_t h = seed;
    for (size_t i = 0; i < n; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

static void reseal_veh1_checksum(std::vector<uint8_t>& wire) {
    if (wire.size() < 16) return;
    uint32_t csum = test_fnv1a_bytes(wire.data(), 12);
    csum = test_fnv1a_bytes(wire.data() + 16, wire.size() - 16, csum);
    wire[12] = static_cast<uint8_t>(csum & 0xFFu);
    wire[13] = static_cast<uint8_t>((csum >> 8) & 0xFFu);
    wire[14] = static_cast<uint8_t>((csum >> 16) & 0xFFu);
    wire[15] = static_cast<uint8_t>((csum >> 24) & 0xFFu);
}

static bool find_fnv1a_collision_pair(std::string& id_a, std::string& id_b) {
    std::unordered_map<uint32_t, uint32_t> seen;
    seen.reserve(131072);
    char buf[24];
    for (uint32_t k = 1; k < 500000u; ++k) {
        std::snprintf(buf, sizeof(buf), "oneoff_%06x", k);
        const uint32_t h = test_fnv1a(buf);
        auto it = seen.find(h);
        if (it != seen.end()) {
            char first[24];
            std::snprintf(first, sizeof(first), "oneoff_%06x", it->second);
            id_a = first;
            id_b = buf;
            return id_a != id_b;
        }
        seen.emplace(h, k);
    }
    return false;
}

static std::vector<uint8_t> read_raw_file(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart <= 0) { CloseHandle(f); return {}; }
    std::vector<uint8_t> buf(static_cast<size_t>(sz.QuadPart));
    DWORD got = 0;
    ReadFile(f, buf.data(), static_cast<DWORD>(buf.size()), &got, nullptr);
    CloseHandle(f);
    buf.resize(got);
    return buf;
}

static bool write_raw_file(const std::wstring& path, const uint8_t* data, size_t len) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const BOOL ok = WriteFile(f, data, static_cast<DWORD>(len), &written, nullptr);
    CloseHandle(f);
    return ok && written == static_cast<DWORD>(len);
}

static bool file_exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

struct ScopedEnvVar {
    std::wstring name;
    std::wstring old_val;
    bool had_old = false;
    ScopedEnvVar(const wchar_t* var_name, const std::wstring& new_val) : name(var_name) {
        wchar_t buf[MAX_PATH]{};
        const DWORD n = GetEnvironmentVariableW(var_name, buf, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            old_val.assign(buf, n);
            had_old = true;
        }
        SetEnvironmentVariableW(var_name, new_val.c_str());
    }
    ~ScopedEnvVar() {
        SetEnvironmentVariableW(name.c_str(), had_old ? old_val.c_str() : nullptr);
    }
};

static void suite_wire_and_file_safety() {
    std::printf("1. explicit wire codec & read-only safety\n");

    OwnedSlot fresh_slot{};
    bool all_ones = true;
    for (int p = 0; p < 32; ++p) if (fresh_slot.part_norm[p] != 1.0f) all_ones = false;
    {
        using namespace trmod::vehicle_names;
        bool all = true;
        for (const Row& r : kRows) all = all && r.ko[0] && in_sentence(r.name, false).size() > 4 && in_sentence(r.name, true) == title(r.name, true);
        check(all && in_sentence("Milk float", false) == L"the milk float" && in_sentence("Ashdown Regent", false) == L"the Ashdown Regent" && title("Ashdown Regent", false) == L"Ashdown Regent" &&
                  in_sentence("Somebody's own", true) == L"Somebody's own", "every vehicle is called something in a sentence, in both languages");
    }
    check(all_ones, "OwnedSlot default-initializes all 32 PartSlotId health norms to 1.0f");

    std::string col_a, col_b;
    const bool found_col = find_fnv1a_collision_pair(col_a, col_b);
    check(found_col && test_fnv1a(col_a.c_str()) == test_fnv1a(col_b.c_str()),
          "constructed colliding 32-bit FNV-1a one-off ID pair for collision resistance check");

    GarageData src{};
    garage_init_default(src);
    src.pence = 87654;

    const VehicleDef gt = make_aldwych_gt();
    const VehicleDef sp = make_aldwych_special();
    const VehicleDef col_a_def = make_car_base(col_a.c_str(), Rarity::OneOff, 4000, 3.0f, true);
    HealthState h_gt{}, h_sp{}, h_cola{};
    init_health(h_sp, sp);
    init_health(h_cola, col_a_def);

    OwnedSlot claim_gt{};
    set_cstr(claim_gt.livery_id, sizeof(claim_gt.livery_id), "signal_red");
    claim_gt.paint[0] = 178; claim_gt.paint[1] = 28; claim_gt.paint[2] = 32;
    claim_gt.roof_paint[0] = 40; claim_gt.roof_paint[1] = 42; claim_gt.roof_paint[2] = 46;
    claim_gt.has_roof_paint = true;
    claim_gt.show_extra = false;
    claim_gt.upgrades.engine = 2;
    claim_gt.upgrades.brakes = 1;
    claim_gt.upgrades.tyres = 1;
    claim_gt.upgrades.suspension = 2;
    claim_gt.upgrades.armour = 1;
    claim_gt.upgrades.nitrous = 1;
    init_health(h_gt, gt, claim_gt.upgrades);
    h_gt.engine_hp *= 0.65f;
    h_gt.part_hp[0] *= 0.40f;
    h_gt.dirt = 0.375f;

    check(garage_claim_bay(src, 0, gt, claim_gt, h_gt), "claim bay 0 with upgraded damaged GT");
    garage_sync_deployed(src, 0, gt, h_gt, 23.5f * 1024.0f, 2560.0f, 86.5f * 1024.0f, 90.0f, 120, true);

    OwnedSlot claim_sp{};
    set_cstr(claim_sp.livery_id, sizeof(claim_sp.livery_id), "night_meet_gold");
    claim_sp.paint[0] = 18; claim_sp.paint[1] = 76; claim_sp.paint[2] = 46;
    claim_sp.roof_paint[0] = 212; claim_sp.roof_paint[1] = 174; claim_sp.roof_paint[2] = 68;
    claim_sp.has_roof_paint = true;
    claim_sp.show_extra = true;
    claim_sp.insured = true;
    check(garage_claim_bay(src, 2, sp, claim_sp, h_sp), "claim bay 2 with insured Aldwych Special");

    // Claim col_a into bay 1 (state = 1, 1 matching bay) and mark col_b lost (state = 2, 0 bays).
    OwnedSlot blank_slot{};
    check(garage_claim_bay(src, 1, col_a_def, blank_slot, h_cola) &&
          set_one_off_state(src, col_b.c_str(), 2),
          "set distinct states on FNV-1a-colliding one-off IDs obeying bay ownership invariant");
    check(one_off_state(src, col_a.c_str()) == 1 && one_off_state(src, col_b.c_str()) == 2,
          "hash-colliding one-off IDs never alias each other");

    src.best_trial_ticks[0] = 1520;
    src.trial_medals[0] = 3;
    src.best_trial_ticks[1] = 1750;
    src.trial_medals[1] = 2;

    uint8_t wire[4096]{};
    size_t written = 0;
    check(garage_serialize_wire(src, wire, sizeof(wire), &written) && written > 0 && written != sizeof(GarageData),
          "serialize_wire produces explicit fixed-width VEH1 binary (not raw struct dump)");

    GarageData dst{};
    bool newer = true;
    check(garage_deserialize_wire(wire, written, dst, &newer) && !newer && garage_equal(src, dst),
          "round-trip serialize_wire / deserialize_wire exact equality");

    HealthState restored_h{};
    garage_restore_health(dst.bays[0], gt, restored_h);
    check(dst.bays[0].outside_garage &&
          near_f(dst.bays[0].parked_x, 23.5f * 1024.0f) &&
          near_f(dst.bays[0].parked_z, 86.5f * 1024.0f) &&
          dst.bays[0].parked_room == 120 &&
          near_f(restored_h.engine_hp, h_gt.engine_hp, 1e-2f) &&
          near_f(restored_h.part_hp[0], h_gt.part_hp[0], 1e-2f),
          "garage_sync_deployed persists outside-garage coordinates and PartSlotId damage");

    GarageData sentinel{};
    garage_init_default(sentinel);
    sentinel.pence = 54321;
    const GarageData sentinel_copy = sentinel;
    bool bit_flip_ok = true;
    for (size_t i = 0; i < written; ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            std::vector<uint8_t> bad(wire, wire + written);
            bad[i] ^= static_cast<uint8_t>(1u << bit);
            if (garage_deserialize_wire(bad.data(), bad.size(), sentinel, nullptr) ||
                !garage_equal(sentinel, sentinel_copy)) {
                bit_flip_ok = false;
                break;
            }
        }
        if (!bit_flip_ok) break;
    }
    check(bit_flip_ok, "every single-bit flip across the entire VEH1 buffer fails without altering output");

    std::vector<uint8_t> wire_v2(wire, wire + written);
    wire_v2[4] = 2; wire_v2[5] = 0; wire_v2[6] = 0; wire_v2[7] = 0;
    reseal_veh1_checksum(wire_v2);
    bool saw_newer = false;
    check(!garage_deserialize_wire(wire_v2.data(), wire_v2.size(), sentinel, &saw_newer) &&
          saw_newer && garage_equal(sentinel, sentinel_copy),
          "newer wire version reports read_only_newer = true without altering output");

    wchar_t tmp_dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp_dir);
    const DWORD pid = GetCurrentProcessId();
    const std::wstring base = std::wstring(tmp_dir) + L"trr_vgarage_test_" + std::to_wstring(pid);
    const std::wstring fake_prod = base + L"_prod.bin";
    const std::wstring disp_over = base + L"_override.bin";
    const std::wstring corrupt_f = base + L"_corrupt.bin";
    const std::wstring newer_f   = base + L"_newer.bin";
    DeleteFileW(fake_prod.c_str());
    DeleteFileW((fake_prod + L".tmp").c_str());
    DeleteFileW(disp_over.c_str());
    DeleteFileW((disp_over + L".tmp").c_str());
    DeleteFileW(corrupt_f.c_str());
    DeleteFileW(newer_f.c_str());

    GarageData mem_g{};
    mem_g.pence = 111;
    check(garage_load_file(fake_prod.c_str(), mem_g, true, nullptr) &&
          mem_g.pence == kStartPence && !mem_g.read_only && !file_exists(fake_prod),
          "testing == true without override initializes memory without touching disk");
    check(!garage_save_file(fake_prod.c_str(), src, true, nullptr) &&
          !garage_save_file(fake_prod.c_str(), src, true, L"") &&
          !file_exists(fake_prod) && !file_exists(fake_prod + L".tmp"),
          "testing == true without override suppresses all disk writes");

    check(garage_save_file(fake_prod.c_str(), src, true, disp_over.c_str()) &&
          file_exists(disp_over) && !file_exists(disp_over + L".tmp") && !file_exists(fake_prod),
          "disposable test_override_path writes atomically via unique .tmp without touching prod_path");
    GarageData loaded_over{};
    check(garage_load_file(fake_prod.c_str(), loaded_over, true, disp_over.c_str()) &&
          garage_equal(src, loaded_over),
          "disposable test_override_path loads exact saved GarageData");

    GarageData rej_save_src = src;
    GarageData rej_out{};
    check(!garage_save_file(fake_prod.c_str(), rej_save_src, true, fake_prod.c_str()) &&
          rej_save_src.read_only &&
          !garage_load_file(fake_prod.c_str(), rej_out, true, fake_prod.c_str()) &&
          rej_out.read_only && !file_exists(fake_prod),
          "test_override_path rejects matching prod_path and latches read_only");

    wchar_t local_app[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH) > 0) {
        std::wstring real_appdata = std::wstring(local_app) + L"\\TRR\\Garage.bin";
        GarageData app_save_src = src;
        GarageData app_rej{};
        check(!garage_save_file(fake_prod.c_str(), app_save_src, true, real_appdata.c_str()) &&
              !garage_load_file(fake_prod.c_str(), app_rej, true, real_appdata.c_str()) &&
              app_rej.read_only,
              "test_override_path rejects real %LOCALAPPDATA%\\TRR\\Garage.bin");
    }

    GarageData missing_out{};
    missing_out.pence = 999;
    check(garage_load_file(fake_prod.c_str(), missing_out, false, nullptr) &&
          missing_out.pence == kStartPence && !missing_out.read_only && !file_exists(fake_prod),
          "garage_load_file initializes defaults on missing file (ERROR_FILE_NOT_FOUND)");

    std::vector<uint8_t> corrupt_bytes(wire, wire + written);
    corrupt_bytes[42] ^= 0x5Au;
    check(write_raw_file(corrupt_f, corrupt_bytes.data(), corrupt_bytes.size()), "wrote corrupt fixture");
    GarageData keep_existing{};
    garage_init_default(keep_existing);
    keep_existing.pence = 77777;
    check(!garage_load_file(corrupt_f.c_str(), keep_existing, false, nullptr) &&
          keep_existing.read_only && keep_existing.pence == 77777,
          "corrupt file latches read_only = true without resetting existing state to defaults");
    check(!garage_save_file(corrupt_f.c_str(), keep_existing, false, nullptr) &&
          read_raw_file(corrupt_f) == corrupt_bytes,
          "latched read_only preserves corrupt file byte-for-byte on disk");

    check(write_raw_file(newer_f, wire_v2.data(), wire_v2.size()), "wrote newer-version fixture");
    GarageData newer_out{};
    garage_init_default(newer_out);
    newer_out.pence = 66666;
    check(!garage_load_file(newer_f.c_str(), newer_out, false, nullptr) &&
          newer_out.read_only && newer_out.pence == 66666 &&
          !garage_save_file(newer_f.c_str(), newer_out, false, nullptr) &&
          read_raw_file(newer_f) == wire_v2,
          "newer-version file latches read_only = true and preserves newer file untouched");

    DeleteFileW(fake_prod.c_str());
    DeleteFileW(disp_over.c_str());
    DeleteFileW(corrupt_f.c_str());
    DeleteFileW(newer_f.c_str());
}

static void suite_spawn_and_rarity() {
    std::printf("2. spawn & rarity rules\n");

    GarageData g{};
    garage_init_default(g);

    const VehicleDef gt = make_aldwych_gt();
    SpawnDef esp{};
    set_cstr(esp.id, sizeof(esp.id), "esplanade_evening");
    esp.hour0 = 18.0f; esp.hour1 = 2.0f; esp.weather = 0;

    check(spawn_eligible(gt, esp, g, 23.5f, false, true, 15.0f, false) &&
          spawn_eligible(gt, esp, g, 1.25f, true, false, 15.0f, false) &&
          !spawn_eligible(gt, esp, g, 12.0f, false, true, 15.0f, false) &&
          !spawn_eligible(gt, esp, g, 2.0f, false, true, 15.0f, false),
          "aldwych_gt 18..2 window wraps midnight (23:30 & 01:15 eligible, 12:00 & 02:00 ineligible)");

    SpawnDef inn{};
    set_cstr(inn.id, sizeof(inn.id), "inn_evening");
    inn.hour0 = 19.0f; inn.hour1 = 1.0f; inn.weather = 1;
    check(spawn_eligible(gt, inn, g, 20.5f, false, false, 12.0f, false) &&
          spawn_eligible(gt, inn, g, 0.5f, false, true, 12.0f, false) &&
          !spawn_eligible(gt, inn, g, 20.5f, true, false, 12.0f, false) &&
          !spawn_eligible(gt, inn, g, 15.0f, false, true, 12.0f, false),
          "inn_evening 19..1 dry-only rejects rain and daytime");

    const VehicleDef sp = make_aldwych_special();
    SpawnDef meet{};
    set_cstr(meet.id, sizeof(meet.id), "night_meet");
    meet.hour0 = 22.0f; meet.hour1 = 2.0f; meet.weather = 2;

    check(spawn_eligible(sp, meet, g, 23.0f, false, true, 10.0f, false) &&
          !spawn_eligible(sp, meet, g, 23.0f, false, false, 15.0f, false) &&
          !spawn_eligible(sp, meet, g, 23.0f, true, true, 15.0f, false),
          "aldwych_special spawns on clear night and rejects overcast or rain");

    check(!spawn_eligible(sp, meet, g, 23.0f, false, true, 9.9f, false) &&
          !spawn_eligible(sp, meet, g, 23.0f, false, true, 20.0f, true),
          "aldwych_special respects 10-minute cooldown and site_occupied == true");

    set_one_off_state(g, sp.id, 1);
    check(!spawn_eligible(sp, meet, g, 23.0f, false, true, 30.0f, false),
          "aldwych_special stops spawning once owned (state == 1)");

    set_one_off_state(g, sp.id, 2);
    check(!spawn_eligible(sp, meet, g, 23.0f, false, true, 30.0f, false),
          "aldwych_special never spawns again once permanently lost (state == 2)");
}

static void suite_theft_and_alarm() {
    std::printf("3. theft & alarm\n");

    const VehicleDef gt = make_aldwych_gt();
    EventQueue ev{};
    TheftState t{};

    theft_begin(t, 5, -1, gt, false, false, 1000.f, 2560.f, 2000.f, ev);
    check(t.phase == TheftPhase::Complete && t.ticks_left == 0 && !t.alarm_active && ev.count == 0,
          "unlocked vehicle completes entry immediately without smash, hotwire or alarm");

    ev.clear();
    theft_begin(t, 7, 42, gt, true, false, 1000.f, 2560.f, 2000.f, ev);
    check(t.phase == TheftPhase::SmashWindow && t.ticks_left == 36 && !t.window_broken &&
          ev.count == 1 && ev.items[0].kind == VehEventKind::TheftStarted,
          "locked intact car starts SmashWindow (1.2 s = 36 ticks) and emits TheftStarted");

    for (int i = 0; i < 36; ++i) theft_step(t, gt, 1000.f, 2560.f, 2000.f, ev);
    check(t.phase == TheftPhase::Hotwire && t.window_broken && t.ticks_left == 105 &&
          t.alarm_active && t.alarm_ticks == 360,
          "after 36 ticks glass breaks, transitions to Hotwire (3.5 s = 105 ticks) and arms 12 s alarm");

    int alarm_pulses = 0;
    bool saw_complete = false;
    for (int i = 0; i < 105; ++i) {
        const int before = ev.count;
        theft_step(t, gt, 1000.f, 2560.f, 2000.f, ev);
        for (int k = before; k < ev.count; ++k) {
            if (ev.items[k].kind == VehEventKind::AlarmPulse) ++alarm_pulses;
            if (ev.items[k].kind == VehEventKind::TheftComplete) saw_complete = true;
        }
    }
    check(t.phase == TheftPhase::Complete && alarm_pulses == 2 && saw_complete && t.alarm_active,
          "Hotwire emits AlarmPulse every 2 s and finishes with TheftComplete");

    for (int i = 0; i < 300; ++i) {
        const int before = ev.count;
        theft_step(t, gt, 1000.f, 2560.f, 2000.f, ev);
        for (int k = before; k < ev.count; ++k) {
            if (ev.items[k].kind == VehEventKind::AlarmPulse) ++alarm_pulses;
        }
    }
    check(!t.alarm_active && t.alarm_ticks == 0 && alarm_pulses == 6,
          "12 s pulsing alarm emits 6 pulses total (every 2 s) and shuts off cleanly");

    ev.clear();
    theft_begin(t, 8, 43, gt, true, true, 1000.f, 2560.f, 2000.f, ev);
    check(t.phase == TheftPhase::Hotwire && t.window_broken && t.ticks_left == 105 && t.alarm_active,
          "already-broken driver glass skips SmashWindow straight to Hotwire");

    for (int i = 0; i < 20; ++i) theft_step(t, gt, 1000.f, 2560.f, 2000.f, ev);
    theft_abort(t);
    ev.clear();
    for (int i = 0; i < 150; ++i) theft_step(t, gt, 1000.f, 2560.f, 2000.f, ev);
    check(t.phase == TheftPhase::Aborted && t.ticks_left == 0 && !t.alarm_active && ev.count == 0,
          "theft_abort() cancels cleanly with no further transitions or events");

    EventQueue full_ev{};
    full_ev.count = EventQueue::kCap;
    theft_begin(t, 9, -1, gt, true, false, 0.f, 0.f, 0.f, full_ev);
    for (int i = 0; i < 141; ++i) theft_step(t, gt, 0.f, 0.f, 0.f, full_ev);
    check(t.phase == TheftPhase::Complete && full_ev.count == EventQueue::kCap,
          "saturated EventQueue never blocks critical theft gameplay transitions");
}

static void suite_garage_economy_and_oneoffs() {
    std::printf("4. North Forecourt garage, economy & one-off stakes\n");

    const float expected_x[4] = {72.875f, 74.625f, 76.375f, 78.125f};
    const int expected_rooms[4] = {77, 77, 81, 81};
    bool spots_ok = true;
    for (int b = 0; b < kGarageBays; ++b) {
        if (!near_f(kManorBays[b].x_blk, expected_x[b]) ||
            !near_f(kManorBays[b].z_blk, 46.80f) ||
            !near_f(kManorBays[b].y_u, 2560.0f) ||
            !near_f(kManorBays[b].yaw_deg, 180.0f) ||
            kManorBays[b].room != expected_rooms[b] ||
            garage_bay_at(expected_x[b] * 1024.0f, 46.80f * 1024.0f, expected_rooms[b]) != b ||
            garage_bay_at(expected_x[b] * 1024.0f, 46.80f * 1024.0f, 120) != -1) {
            spots_ok = false;
        }
    }
    check(spots_ok, "kManorBays[0..3] match exact North Forecourt coordinates (72.875..78.125, 46.80, rooms 77/81)");
    check(near_f(kCoachworksBay.x_blk, 74.00f) && near_f(kCoachworksBay.z_blk, 43.00f) &&
          near_f(kCoachworksBay.y_u, 2560.0f) && near_f(kCoachworksBay.yaw_deg, 180.0f) &&
          kCoachworksBay.room == 77 &&
          at_coachworks_bay(74.00f * 1024.0f, 43.00f * 1024.0f, 77) &&
          !at_coachworks_bay(74.00f * 1024.0f, 43.00f * 1024.0f, 81) &&
          !at_coachworks_bay(72.875f * 1024.0f, 46.80f * 1024.0f, 77),
          "kCoachworksBay is the forecourt of the manor coach house (74.00, 43.00, yaw 180, room 77), clear of its bays");

    GarageData g{};
    garage_init_default(g);
    check(g.pence == 25000, "player starts with GBP 250 (25000 pence)");

    const VehicleDef wen = make_wendover();
    const VehicleDef m90 = make_moorland90();
    const VehicleDef gt  = make_aldwych_gt();
    const VehicleDef sp  = make_aldwych_special();
    const VehicleDef bic = make_bicycle();

    HealthState hw{}, hm{}, hg{}, hs{}, hb{};
    init_health(hw, wen); init_health(hm, m90); init_health(hg, gt); init_health(hs, sp); init_health(hb, bic);
    OwnedSlot blank{};

    check(garage_find_free_bay(g) == 0 && garage_claim_bay(g, 0, wen, blank, hw) &&
          garage_find_free_bay(g) == 1 && garage_claim_bay(g, 1, m90, blank, hm) &&
          garage_find_free_bay(g) == 2 && garage_claim_bay(g, 2, bic, blank, hb) &&
          garage_find_free_bay(g) == 3 && garage_claim_bay(g, 3, sp, blank, hs) &&
          garage_find_free_bay(g) == -1 && one_off_state(g, sp.id) == 1,
          "claims all 4 Croft Manor bays and marks one-off state = 1 (owned)");

    // Releasing an intact one-off sets state -> 0 (NOT lost), reserves live world instance until despawn.
    garage_release_bay(g, 3);
    SpawnDef meet{}; meet.hour0 = 22.0f; meet.hour1 = 2.0f; meet.weather = 2;
    const bool reserved_while_live = one_off_is_world_live(g, sp.id) &&
                                     !spawn_eligible(sp, meet, g, 23.0f, false, true, 15.0f, false);
    set_one_off_world_live(g, sp.id, false);
    check(!g.bays[3].occupied && one_off_state(g, sp.id) == 0 && reserved_while_live &&
          spawn_eligible(sp, meet, g, 23.0f, false, true, 15.0f, false),
          "releasing an intact one-off sets state back to 0 (NOT lost) and re-enables spawn after despawn");

    check(garage_claim_bay(g, 3, sp, blank, hs) && one_off_state(g, sp.id) == 1, "re-claimed one-off into bay 3");
    check(garage_claim_bay(g, 3, gt, blank, hg) && one_off_state(g, sp.id) == 0,
          "swapping an occupied one-off bay in a full garage returns displaced one-off to state 0");
    set_one_off_world_live(g, sp.id, false);

    g.pence = 200000;
    const int32_t before_bic = g.pence;
    check(!garage_apply_upgrade(g, 2, bic, UpgradeSlot::Engine, hb) &&
          !garage_apply_upgrade(g, 2, bic, UpgradeSlot::Nitrous, hb) &&
          !garage_apply_upgrade(g, 2, bic, UpgradeSlot::Armour, hb) &&
          g.pence == before_bic,
          "pedal bicycle rejects Engine, Nitrous, and Armour upgrades");
    check(garage_apply_upgrade(g, 2, bic, UpgradeSlot::Brakes, hb) && g.bays[2].upgrades.brakes == 1,
          "pedal bicycle permits non-powered brake upgrade");

    hw.engine_hp *= 0.50f;
    hw.part_hp[0] *= 0.25f;
    hw.tyre_hp[1] *= 0.40f;
    const float dmg_before = overall_damage_ratio(hw, wen, g.bays[0].upgrades);
    check(dmg_before > 0.05f &&
          garage_apply_upgrade(g, 0, wen, UpgradeSlot::Armour, hw) &&
          g.bays[0].upgrades.armour == 1 &&
          near_f(overall_damage_ratio(hw, wen, g.bays[0].upgrades), dmg_before, 1e-4f),
          "Armour upgrade scales HP via rescale_for_armour and preserves exact damage ratio");

    HealthState h_clean{}, h_mild{}, h_heavy{};
    init_health(h_clean, wen, g.bays[0].upgrades);
    h_mild = h_clean; h_mild.part_hp[0] *= 0.5f;
    h_heavy = h_clean; h_heavy.engine_hp *= 0.2f; h_heavy.fuel_hp *= 0.2f; h_heavy.part_hp[0] = 0.0f;
    const int32_t c0 = garage_repair_cost(wen, h_clean, g.bays[0].upgrades);
    const int32_t c1 = garage_repair_cost(wen, h_mild, g.bays[0].upgrades);
    const int32_t c2 = garage_repair_cost(wen, h_heavy, g.bays[0].upgrades);
    check(c0 == 0 && c1 >= 1000 && c2 > c1 && c2 <= 18000,
          "repair cost is 0 undamaged and scales monotonically with damage (GBP 10..180)");

    hw.dirt = 0.80f;
    check(garage_apply_repair(g, 0, wen, hw) &&
          near_f(overall_damage_ratio(hw, wen, g.bays[0].upgrades), 0.0f) &&
          near_f(hw.dirt, 0.80f) && near_f(g.bays[0].dirt, 0.80f),
          "garage_apply_repair restores full part health while keeping dirt in both live and saved state");
    const int32_t pre_wash = g.pence;
    check(garage_apply_wash(g, 0, hw) && g.pence == pre_wash - kWashPence &&
          near_f(hw.dirt, 0.0f) && near_f(g.bays[0].dirt, 0.0f),
          "garage_apply_wash deducts GBP 15 (1500p) and clears dirt");

    const uint8_t navy[3] = {34, 52, 84};
    check(garage_apply_paint(g, 0, navy, "navy", true, 6000) &&
          g.bays[0].paint[0] == 34 && std::strcmp(g.bays[0].livery_id, "navy") == 0 && g.bays[0].show_extra,
          "garage_apply_paint updates paint RGB, livery_id, and show_extra");

    init_health(hs, sp);
    check(garage_claim_bay(g, 3, sp, blank, hs), "claimed Aldwych Special in bay 3");
    g.pence = 100000;
    check(garage_buy_one_off_cover(g, 3, sp) && g.bays[3].insured && g.pence == 60000,
          "Classic Recovery Cover costs GBP 400 (40000p) and insures one-off");
    check(garage_on_owned_wreck(g, 3, sp) && g.bays[3].wrecked && one_off_state(g, sp.id) == 1,
          "insured one-off wreck remains recoverable (not lost)");
    hs.fire_stage = FireStage::Wrecked; hs.engine_hp = 0.0f;
    check(garage_recover_wreck(g, 3, sp, hs) && !g.bays[3].wrecked &&
          g.pence == 60000 - kOneOffRebuildPence &&
          near_f(overall_damage_ratio(hs, sp, g.bays[3].upgrades), 0.0f),
          "insured one-off wreck rebuilds cleanly for GBP 350 (35000p)");

    g.pence = 50000;
    check(garage_on_owned_wreck(g, 0, wen) && g.bays[0].wrecked &&
          garage_recover_wreck(g, 0, wen, hw) && !g.bays[0].wrecked && g.pence == 25000,
          "standard owned wreck rebuilds for GBP 250 (25000p)");

    // Release intact Special, clear live reservation, re-claim uninsured, and test permanent loss on uninsured wreck.
    garage_release_bay(g, 3);
    set_one_off_world_live(g, sp.id, false);
    init_health(hs, sp);
    check(garage_claim_bay(g, 3, sp, blank, hs) && !g.bays[3].insured, "claimed uninsured Aldwych Special");
    g.pence = 100000;
    check(!garage_on_owned_wreck(g, 3, sp) &&
          one_off_state(g, sp.id) == 2 &&
          !g.bays[3].occupied &&
          !garage_recover_wreck(g, 3, sp, hs) &&
          !garage_claim_bay(g, 3, sp, blank, hs) &&
          !spawn_eligible(sp, meet, g, 23.0f, false, true, 30.0f, false),
          "uninsured Aldwych Special wreck sets state = 2 (lost forever) and blocks recovery/respawn");
}

static void suite_trials_couriers_and_taxis() {
    std::printf("5. time trials, couriers & taxi fares\n");

    const ActivityDef* list = nullptr;
    const int count = built_in_activities(&list);
    check(list != nullptr && count >= 5, "built_in_activities exposes Time Trials, Couriers, and Taxi Fares");

    int trial_n = 0, courier_n = 0, taxi_n = 0;
    bool coords_valid = true;
    bool saw_ridge = false;
    for (int i = 0; i < count; ++i) {
        const ActivityDef& a = list[i];
        if (a.kind == ActivityKind::TimeTrial) ++trial_n;
        else if (a.kind == ActivityKind::Courier) ++courier_n;
        else if (a.kind == ActivityKind::TaxiFare) ++taxi_n;

        if (a.checkpoint_count < 2 || a.checkpoint_count > 12 ||
            !(a.gold_ticks > 0 && a.gold_ticks < a.silver_ticks && a.silver_ticks < a.bronze_ticks)) {
            coords_valid = false;
        }
        for (int c = 0; c < a.checkpoint_count; ++c) {
            const Checkpoint& cp = a.points[c];
            if (!std::isfinite(cp.x_blk) || !std::isfinite(cp.z_blk) || cp.radius_blk <= 0.0f ||
                cp.x_blk < -20.0f || cp.x_blk > 210.0f || cp.z_blk < 15.0f || cp.z_blk > 460.0f) {
                coords_valid = false;
            }
            if (a.id == 0 && near_f(cp.x_blk, 41.8f) && near_f(cp.z_blk, 416.3f))
                saw_ridge = true;
        }
    }
    check(trial_n == 3 && courier_n >= 1 && taxi_n >= 1 && coords_valid && saw_ridge,
          "all 3 built-in trials have valid coordinates, the A37's over the ridge (41.8, 416.3) among them");

    GarageData g{};
    garage_init_default(g);
    g.pence = 0;
    EventQueue ev{};
    ActivityState st{};

    const ActivityDef& a37 = list[0];
    activity_start(st, a37, 0.0f);
    int32_t payout = 0;
    uint8_t medal = 0;
    bool finished = false;
    for (int c = 0; c < a37.checkpoint_count; ++c) {
        finished = activity_tick(st, a37,
                                 a37.points[c].x_blk * 1024.0f,
                                 a37.points[c].z_blk * 1024.0f,
                                 0.0f, g, &payout, &medal, ev);
    }
    check(finished && !st.active && medal == 3 && payout == a37.gold_pence &&
          g.pence == a37.gold_pence && g.trial_medals[0] == 3 && g.best_trial_ticks[0] == a37.checkpoint_count &&
          ev.count == 1 && ev.items[0].kind == VehEventKind::TrialComplete,
          "Time Trial first clear awards 100% Gold purse (50000p) and records medal & best time");

    activity_start(st, a37, 0.0f);
    for (int c = 0; c < a37.checkpoint_count; ++c) {
        finished = activity_tick(st, a37,
                                 a37.points[c].x_blk * 1024.0f,
                                 a37.points[c].z_blk * 1024.0f,
                                 0.0f, g, &payout, &medal, ev);
    }
    const int32_t expected_repeat = (a37.gold_pence * 40) / 100;
    check(finished && medal == 3 && payout == expected_repeat && g.pence == a37.gold_pence + expected_repeat,
          "Time Trial repeat clear awards 40% repeat purse (20000p)");

    const int32_t before_cancel = g.pence;
    activity_start(st, list[1], 0.0f);
    activity_tick(st, list[1], list[1].points[0].x_blk * 1024.0f, list[1].points[0].z_blk * 1024.0f,
                  0.0f, g, &payout, &medal, ev);
    activity_cancel(st);
    const bool after_cancel = activity_tick(st, list[1],
                                            list[1].points[1].x_blk * 1024.0f,
                                            list[1].points[1].z_blk * 1024.0f,
                                            0.0f, g, &payout, &medal, ev);
    check(!st.active && !after_cancel && payout == 0 && g.pence == before_cancel,
          "activity_cancel() cancels cleanly mid-run without payout");

    const ActivityDef* courier = nullptr;
    const ActivityDef* taxi = nullptr;
    for (int i = 0; i < count; ++i) {
        if (!courier && list[i].kind == ActivityKind::Courier) courier = &list[i];
        if (!taxi && list[i].kind == ActivityKind::TaxiFare) taxi = &list[i];
    }
    ev.clear();
    g.pence = 0;
    activity_start(st, *courier, 0.10f);
    for (int c = 0; c < courier->checkpoint_count; ++c) {
        finished = activity_tick(st, *courier,
                                 courier->points[c].x_blk * 1024.0f,
                                 courier->points[c].z_blk * 1024.0f,
                                 0.14f, g, &payout, &medal, ev);
    }
    const int32_t expected_intact = courier->gold_pence + (courier->gold_pence * 40) / 100;
    check(finished && payout == expected_intact &&
          ev.count == 1 && ev.items[0].kind == VehEventKind::CourierComplete,
          "Courier run applies +40% intact-cargo bonus when damage rise < 5% (+4%)");

    activity_start(st, *courier, 0.40f);
    for (int c = 0; c < courier->checkpoint_count; ++c) {
        finished = activity_tick(st, *courier,
                                 courier->points[c].x_blk * 1024.0f,
                                 courier->points[c].z_blk * 1024.0f,
                                 0.45f, g, &payout, &medal, ev);
    }
    int32_t payout_8pct = 0;
    activity_start(st, *courier, 0.10f);
    for (int c = 0; c < courier->checkpoint_count; ++c) {
        activity_tick(st, *courier,
                      courier->points[c].x_blk * 1024.0f,
                      courier->points[c].z_blk * 1024.0f,
                      0.18f, g, &payout_8pct, &medal, ev);
    }
    check(finished && payout == courier->gold_pence && payout_8pct == courier->gold_pence,
          "Courier run with +5% (0.40 -> 0.45) and +8% (0.10 -> 0.18) damage rise receives base purse only");

    ev.clear();
    activity_start(st, *taxi, 0.0f);
    for (int c = 0; c < taxi->checkpoint_count; ++c) {
        finished = activity_tick(st, *taxi,
                                 taxi->points[c].x_blk * 1024.0f,
                                 taxi->points[c].z_blk * 1024.0f,
                                 0.0f, g, &payout, &medal, ev);
    }
    check(finished && payout >= 4000 && payout <= 9000 &&
          ev.count == 1 && ev.items[0].kind == VehEventKind::TaxiFareComplete,
          "Hackney Taxi fare completes within GBP 40..90 range and emits TaxiFareComplete");
}

static void suite_round2_review_regressions() {
    std::printf("6. Round 2 review regressions (findings 1..20)\n");

    wchar_t tmp_dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp_dir);
    const DWORD pid = GetCurrentProcessId();
    const std::wstring r2_base = std::wstring(tmp_dir) + L"trr_vgarage_r2_" + std::to_wstring(pid);

    // --- somebody looks at the file for a twentieth of a second while it is saved: the garage goes on being saved ---
    {
        wchar_t folder[MAX_PATH]{}, name[MAX_PATH]{};
        GetTempPathW(MAX_PATH, folder);
        GetTempFileNameW(folder, L"gar", 0, name);
        DeleteFileW(name);
        GarageData held{};
        garage_init_default(held);
        bool ok = garage_load_file(nullptr, held, true, name) && garage_save_file(nullptr, held, true, name);
        const HANDLE h = CreateFileW(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const HANDLE let = CreateThread(nullptr, 0, [](void* p) -> DWORD { Sleep(50); CloseHandle(static_cast<HANDLE>(p)); return 0; }, h, 0, nullptr);
        held.pence += 100;
        ok = garage_save_file(nullptr, held, true, name) && ok;
        WaitForSingleObject(let, INFINITE);
        CloseHandle(let);
        GarageData again{};
        garage_init_default(again);
        check(ok && !held.read_only && garage_load_file(nullptr, again, true, name) && again.pence == held.pence,
              "a file held for a moment does not end the saving of the garage");
        DeleteFileW(name);
    }

    // --- Finding 1 (Blocker): \\?\ extended prefix & missing Garage.bin isolation ---
    {
        const std::wstring disp_app = r2_base + L"_appdata1";
        const std::wstring disp_trr = disp_app + L"\\TRR";
        const std::wstring disp_bin = disp_trr + L"\\Garage.bin";
        CreateDirectoryW(disp_app.c_str(), nullptr);
        CreateDirectoryW(disp_trr.c_str(), nullptr);
        DeleteFileW(disp_bin.c_str());

        ScopedEnvVar env(L"LOCALAPPDATA", disp_app);
        const std::wstring ext_alias = L"\\\\?\\" + disp_bin;
        const std::wstring sub_alias = disp_trr + L"\\sub_override.bin";
        const std::wstring ads_alias = r2_base + L"_ads.bin:stream";

        GarageData g1{}, g_load{};
        garage_init_default(g1);
        const bool save_ext = garage_save_file(nullptr, g1, true, ext_alias.c_str());
        GarageData g1_sub{}; garage_init_default(g1_sub);
        const bool save_sub = garage_save_file(nullptr, g1_sub, true, sub_alias.c_str());
        GarageData g1_rel{}; garage_init_default(g1_rel);
        const bool save_rel = garage_save_file(nullptr, g1_rel, true, L"Garage.bin");
        GarageData g1_ads{}; garage_init_default(g1_ads);
        const bool save_ads = garage_save_file(nullptr, g1_ads, true, ads_alias.c_str());
        const bool load_ext = garage_load_file(nullptr, g_load, true, ext_alias.c_str());

        check(!save_ext && !save_sub && !save_rel && !save_ads && !load_ext &&
              !file_exists(disp_bin) && !file_exists(sub_alias),
              "Finding 1: \\\\?\\ prefix, TRR subfolder, relative and ADS overrides are rejected even when Garage.bin is missing");

        RemoveDirectoryW(disp_trr.c_str());
        RemoveDirectoryW(disp_app.c_str());
    }

    // --- Finding 2 (Blocker): Pre-existing or hardlinked .tmp cannot truncate live save or overwrite bystander ---
    {
        wchar_t cwd_buf[MAX_PATH]{};
        const DWORD cwd_n = GetCurrentDirectoryW(MAX_PATH, cwd_buf);
        std::wstring f2_dir = r2_base;
        if (cwd_n > 0 && cwd_n < MAX_PATH - 48) {
            std::wstring build_sub = std::wstring(cwd_buf, cwd_n) + L"\\build";
            if (GetFileAttributesW(build_sub.c_str()) != INVALID_FILE_ATTRIBUTES) {
                f2_dir = build_sub + L"\\trr_r2_" + std::to_wstring(pid);
            }
        }
        const std::wstring f2_live = f2_dir + L"_f2_live.bin";
        const std::wstring f2_tmp  = f2_live + L".tmp";
        const std::wstring f2_ok   = f2_dir + L"_f2_ok.bin";
        const std::wstring f2_ok_tmp = f2_ok + L".tmp";
        const std::wstring f2_byst = f2_dir + L"_f2_bystander.bin";
        DeleteFileW(f2_live.c_str());
        DeleteFileW(f2_tmp.c_str());
        DeleteFileW(f2_ok.c_str());
        DeleteFileW(f2_ok_tmp.c_str());
        DeleteFileW(f2_byst.c_str());

        GarageData orig{};
        garage_init_default(orig);
        orig.pence = 33333;
        check(garage_save_file(f2_live.c_str(), orig, false, nullptr), "Finding 2 setup: saved initial live Garage.bin");
        const std::vector<uint8_t> orig_bytes = read_raw_file(f2_live);

        // Create real NTFS hardlink Garage.bin.tmp -> Garage.bin (or pre-existing .tmp sentinel if sandbox ACL blocks hardlinks).
        const BOOL linked_live = CreateHardLinkW(f2_tmp.c_str(), f2_live.c_str(), nullptr);
        if (!linked_live) {
            write_raw_file(f2_tmp, orig_bytes.data(), orig_bytes.size());
        }

        // 2a: Force save failure via exclusive lock; neither Garage.bin nor pre-existing Garage.bin.tmp may be truncated!
        GarageData next{};
        check(garage_load_file(f2_live.c_str(), next, false, nullptr), "Finding 2 setup: loaded tracked live Garage.bin");
        next.pence = 99999;
        HANDLE hold = CreateFileW(f2_live.c_str(), GENERIC_READ, 0,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        const bool failed_replace = garage_save_file(f2_live.c_str(), next, false, nullptr);
        if (hold != INVALID_HANDLE_VALUE) CloseHandle(hold);
        const std::vector<uint8_t> after_bytes = read_raw_file(f2_live);
        const std::vector<uint8_t> tmp_after_fail = read_raw_file(f2_tmp);

        // 2b: Pre-existing / hardlinked Garage.bin.tmp -> bystander.bin on successful save:
        // CREATE_NEW uses a unique sibling, leaving both Garage.bin.tmp and bystander.bin 100% untouched!
        const char byst_msg[] = "BYSTANDER_SAFE_17";
        write_raw_file(f2_byst, reinterpret_cast<const uint8_t*>(byst_msg), sizeof(byst_msg));
        if (!CreateHardLinkW(f2_ok_tmp.c_str(), f2_byst.c_str(), nullptr)) {
            write_raw_file(f2_ok_tmp, reinterpret_cast<const uint8_t*>(byst_msg), sizeof(byst_msg));
        }
        GarageData ok_g{};
        garage_init_default(ok_g);
        ok_g.pence = 44444;
        const bool ok_saved = garage_save_file(f2_ok.c_str(), ok_g, false, nullptr);
        const std::vector<uint8_t> byst_after = read_raw_file(f2_byst);
        const std::vector<uint8_t> ok_tmp_after = read_raw_file(f2_ok_tmp);

        check(!failed_replace && after_bytes == orig_bytes && tmp_after_fail == orig_bytes &&
              ok_saved && byst_after.size() == sizeof(byst_msg) &&
              std::memcmp(byst_after.data(), byst_msg, sizeof(byst_msg)) == 0 &&
              ok_tmp_after.size() == sizeof(byst_msg) &&
              std::memcmp(ok_tmp_after.data(), byst_msg, sizeof(byst_msg)) == 0,
              "Finding 2: exclusive CREATE_NEW sibling never truncates hardlinked/existing .tmp, live save, or bystander");

        DeleteFileW(f2_tmp.c_str());
        DeleteFileW(f2_live.c_str());
        DeleteFileW(f2_ok_tmp.c_str());
        DeleteFileW(f2_ok.c_str());
        DeleteFileW(f2_byst.c_str());
    }

    // --- Finding 3 (Blocker): Self-aliased re-parking preserves insurance, upgrades & paint ---
    {
        GarageData g{};
        garage_init_default(g);
        g.pence = 200000;
        const VehicleDef sp = make_aldwych_special();
        HealthState hs{};
        init_health(hs, sp);
        OwnedSlot init_slot{};
        init_slot.paint[0] = 18; init_slot.paint[1] = 76; init_slot.paint[2] = 46;
        init_slot.upgrades.engine = 2;
        check(garage_claim_bay(g, 0, sp, init_slot, hs) &&
              garage_buy_one_off_cover(g, 0, sp), "Finding 3 setup: insured upgraded Special in bay 0");

        // Re-park passing g.bays[0] as car_state reference to itself, then wreck!
        const bool reparked = garage_claim_bay(g, 0, sp, g.bays[0], hs);
        garage_sync_deployed(g, 0, sp, hs, kManorBays[0].x_blk * 1024.f, 2560.f, kManorBays[0].z_blk * 1024.f, 180.f, 77, false);
        const bool kept_fields = (g.bays[0].insured && g.bays[0].upgrades.engine == 2 && g.bays[0].paint[0] == 18);
        const bool survived_wreck = garage_on_owned_wreck(g, 0, sp);
        const bool rebuilt = garage_recover_wreck(g, 0, sp, hs);

        check(reparked && kept_fields && survived_wreck && rebuilt && one_off_state(g, sp.id) == 1,
              "Finding 3: self-aliased garage_claim_bay(g, 0, sp, g.bays[0], h) preserves cover, upgrades & paint through wreck");
    }

    // --- Finding 4 (Blocker): Late/stale wreck or mismatched def never erases replacement car ---
    {
        GarageData g{};
        garage_init_default(g);
        g.pence = 200000;
        const VehicleDef sp = make_aldwych_special();
        const VehicleDef wen = make_wendover();
        const VehicleDef bic = make_bicycle();
        HealthState hs{}, hw{}, hb{};
        init_health(hs, sp); init_health(hw, wen); init_health(hb, bic);
        OwnedSlot blank{};

        garage_claim_bay(g, 0, sp, blank, hs);           // uninsured Special in bay 0
        garage_claim_bay(g, 0, wen, blank, hw);          // swap Wendover into bay 0
        set_one_off_world_live(g, sp.id, false);
        const uint32_t gen_wen1 = g.bay_generation[0];

        bool perm_loss = true;
        const bool stale_sp_wreck = garage_on_owned_wreck_gen(g, 0, 0u, sp, &perm_loss);
        const bool wrong_cover = garage_buy_one_off_cover(g, 0, sp);

        garage_claim_bay(g, 1, bic, blank, hb);
        const bool bypass_pedal = garage_apply_upgrade(g, 1, wen, UpgradeSlot::Engine, hb);

        // Same-model replacement generation check (Wendover #1 -> Wendover #2).
        garage_claim_bay(g, 0, wen, blank, hw);
        const bool stale_gen_wreck = garage_on_owned_wreck_gen(g, 0, gen_wen1, wen, nullptr);

        check(!stale_sp_wreck && !perm_loss && g.bays[0].occupied &&
              std::strcmp(g.bays[0].def_id, "wendover") == 0 && !g.bays[0].wrecked &&
              one_off_state(g, sp.id) == 0 && !wrong_cover && !bypass_pedal && !stale_gen_wreck,
              "Finding 4: stale wreck, cover, upgrade & generation mismatches never erase replacement cars or lose Special");
    }

    // --- Finding 5 (Important): Clean profile without TRR directory initializes writable & saves ---
    {
        const std::wstring clean_app = r2_base + L"_clean_appdata5";
        const std::wstring clean_trr = clean_app + L"\\TRR";
        const std::wstring clean_bin = clean_trr + L"\\Garage.bin";
        DeleteFileW(clean_bin.c_str());
        RemoveDirectoryW(clean_trr.c_str());
        CreateDirectoryW(clean_app.c_str(), nullptr);

        ScopedEnvVar env(L"LOCALAPPDATA", clean_app);
        GarageData g{};
        const bool load_ok = garage_load_file(nullptr, g, false, nullptr);
        g.pence = 31415;
        const bool save_ok = garage_save_file(nullptr, g, false, nullptr);
        GarageData reload_g{};
        const bool reload_ok = garage_load_file(nullptr, reload_g, false, nullptr);

        check(load_ok && !g.read_only && save_ok && reload_ok && reload_g.pence == 31415,
              "Finding 5: fresh profile with absent TRR directory creates TRR, stays writable and saves cleanly");

        DeleteFileW(clean_bin.c_str());
        RemoveDirectoryW(clean_trr.c_str());
        RemoveDirectoryW(clean_app.c_str());
    }

    // --- Finding 6 (Important): Sticky read_only latch, RO disk gate, and rollback on save failure ---
    {
        const std::wstring f6_bad = r2_base + L"_f6_bad.bin";
        const std::wstring f6_ro  = r2_base + L"_f6_ro.bin";
        DeleteFileW(f6_bad.c_str());
        SetFileAttributesW(f6_ro.c_str(), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(f6_ro.c_str());

        const uint8_t junk[32] = {1, 2, 3, 4, 5};
        write_raw_file(f6_bad, junk, sizeof(junk));
        GarageData latched{};
        garage_init_default(latched);
        latched.pence = 42000;
        const bool bad1 = garage_load_file(f6_bad.c_str(), latched, false, nullptr);
        DeleteFileW(f6_bad.c_str()); // move/remove corrupt file aside
        const bool bad2 = garage_load_file(f6_bad.c_str(), latched, false, nullptr);
        GarageData second_obj{};
        const bool bad3 = garage_load_file(f6_bad.c_str(), second_obj, false, nullptr);

        // Read-only disk file check: loads cars, latches read_only immediately, rejects wash charge!
        const VehicleDef wen = make_wendover();
        HealthState hw{};
        init_health(hw, wen);
        hw.dirt = 0.7f;
        GarageData writer{};
        garage_init_default(writer);
        OwnedSlot blank{};
        garage_claim_bay(writer, 0, wen, blank, hw);
        garage_save_file(f6_ro.c_str(), writer, false, nullptr);
        SetFileAttributesW(f6_ro.c_str(), FILE_ATTRIBUTE_READONLY);

        GarageData ro_loaded{};
        const bool ro_ret = garage_load_file(f6_ro.c_str(), ro_loaded, false, nullptr);
        const int32_t pence_before = ro_loaded.pence;
        const bool wash_on_ro = garage_apply_wash(ro_loaded, 0, hw);

        GarageData rollback_state = writer;
        rollback_state.read_only = false;
        const GarageData prior_snap = rollback_state;
        rollback_state.pence -= 1500;
        const bool commit_ro = garage_commit_or_rollback(f6_ro.c_str(), rollback_state, prior_snap, false, nullptr);

        check(!bad1 && !bad2 && !bad3 && latched.read_only && latched.pence == 42000 && second_obj.read_only &&
              !ro_ret && ro_loaded.read_only && ro_loaded.bays[0].occupied &&
              !wash_on_ro && ro_loaded.pence == pence_before &&
              !commit_ro && rollback_state.pence == prior_snap.pence && rollback_state.read_only,
              "Finding 6: read_only latch is non-reversible, gates shop mutations, and rolls back failed commits");

        SetFileAttributesW(f6_ro.c_str(), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(f6_ro.c_str());
    }

    // --- Finding 7 (Important): CAS baseline prevents stale v1 from overwriting newer v2 or concurrent v1 ---
    {
        const std::wstring f7_v2   = r2_base + L"_f7_v2.bin";
        const std::wstring f7_conc = r2_base + L"_f7_conc.bin";
        DeleteFileW(f7_v2.c_str());
        DeleteFileW(f7_conc.c_str());

        GarageData base_g{};
        garage_init_default(base_g);
        base_g.pence = 25000;
        garage_save_file(f7_v2.c_str(), base_g, false, nullptr);

        GarageData stale_v1{};
        check(garage_load_file(f7_v2.c_str(), stale_v1, false, nullptr), "Finding 7 setup: loaded v1 before external v2 upgrade");
        std::vector<uint8_t> v2_disk = read_raw_file(f7_v2);
        v2_disk[4] = 2; v2_disk[5] = 0; v2_disk[6] = 0; v2_disk[7] = 0;
        reseal_veh1_checksum(v2_disk);
        write_raw_file(f7_v2, v2_disk.data(), v2_disk.size());

        stale_v1.pence = 12345;
        const bool overwrote_v2 = garage_save_file(f7_v2.c_str(), stale_v1, false, nullptr);
        const bool v2_intact = (read_raw_file(f7_v2) == v2_disk);

        // Two concurrent v1 sessions
        GarageData init_c{};
        garage_init_default(init_c);
        garage_save_file(f7_conc.c_str(), init_c, false, nullptr);
        GarageData sess_a{}, sess_b{};
        garage_load_file(f7_conc.c_str(), sess_a, false, nullptr);
        garage_load_file(f7_conc.c_str(), sess_b, false, nullptr);
        sess_b.pence = 88888;
        const bool b_ok = garage_save_file(f7_conc.c_str(), sess_b, false, nullptr);
        const std::vector<uint8_t> b_bytes = read_raw_file(f7_conc);
        sess_a.pence = 11111;
        const bool a_clobbered = garage_save_file(f7_conc.c_str(), sess_a, false, nullptr);

        check(!overwrote_v2 && stale_v1.read_only && v2_intact &&
              b_ok && !a_clobbered && sess_a.read_only && read_raw_file(f7_conc) == b_bytes,
              "Finding 7: CAS revision check under profile mutex blocks stale v1 from overwriting v2 or concurrent session");

        DeleteFileW(f7_v2.c_str());
        DeleteFileW(f7_conc.c_str());
    }

    // --- Finding 8 (Important): Interrupted first save (.tmp only) recovers valid collection & ignores partial ---
    {
        const std::wstring f8_rec  = r2_base + L"_f8_rec.bin";
        const std::wstring f8_part = r2_base + L"_f8_part.bin";
        DeleteFileW(f8_rec.c_str());
        DeleteFileW((f8_rec + L".tmp").c_str());
        DeleteFileW(f8_part.c_str());
        DeleteFileW((f8_part + L".tmp").c_str());

        const VehicleDef gt = make_aldwych_gt();
        HealthState hg{}; init_health(hg, gt);
        GarageData pending{};
        garage_init_default(pending);
        pending.pence = 61234;
        OwnedSlot blank{};
        garage_claim_bay(pending, 0, gt, blank, hg);

        uint8_t wire[4096]{};
        size_t wlen = 0;
        garage_serialize_wire(pending, wire, sizeof(wire), &wlen);
        write_raw_file(f8_rec + L".tmp", wire, wlen);
        write_raw_file(f8_part + L".tmp", wire, 45); // truncated partial write

        GarageData rec_out{};
        const bool rec_ok = garage_load_file(f8_rec.c_str(), rec_out, false, nullptr);
        const bool commit_rec = garage_save_file(f8_rec.c_str(), rec_out, false, nullptr);

        GarageData part_out{};
        const bool part_ok = garage_load_file(f8_part.c_str(), part_out, false, nullptr);

        check(rec_ok && rec_out.pence == 61234 && rec_out.bays[0].occupied && commit_rec &&
              part_ok && part_out.pence == kStartPence && !part_out.bays[0].occupied &&
              read_raw_file(f8_part + L".tmp").size() == 45,
              "Finding 8: recovers complete pending .tmp when main file is absent and never promotes partial bytes");

        DeleteFileW(f8_rec.c_str());
        DeleteFileW((f8_rec + L".tmp").c_str());
        DeleteFileW(f8_part.c_str());
        DeleteFileW((f8_part + L".tmp").c_str());
    }

    // --- Finding 9 (Important): Wrecked sync routes to loss, wrecked claims rejected, insured wreck forfeit ---
    {
        const VehicleDef sp = make_aldwych_special();
        HealthState hs{}; init_health(hs, sp);
        OwnedSlot blank{};

        // 9a: Syncing deployed uninsured Special with Wrecked health transitions immediately to state 2.
        GarageData g1{}; garage_init_default(g1);
        garage_claim_bay(g1, 0, sp, blank, hs);
        HealthState h_wreck = hs;
        h_wreck.fire_stage = FireStage::Wrecked;
        garage_sync_deployed(g1, 0, sp, h_wreck, 10000.f, 2560.f, 10000.f, 0.f, 120, true);
        uint8_t w1[4096]{}; size_t n1 = 0;
        const bool sync_wreck_ok = !g1.bays[0].occupied && one_off_state(g1, sp.id) == 2 &&
                                   garage_serialize_wire(g1, w1, sizeof(w1), &n1);

        // 9b: Claiming an already wrecked car is rejected.
        GarageData g2{}; garage_init_default(g2);
        OwnedSlot wrecked_slot{}; wrecked_slot.wrecked = true;
        const bool reject_wreck_claim = !garage_claim_bay(g2, 0, sp, blank, h_wreck) &&
                                        !garage_claim_bay(g2, 0, sp, wrecked_slot, hs);

        // 9c: Releasing a wrecked insured one-off forfeits it to state 2 (no free respawn bypass of GBP 350 rebuild).
        GarageData g3{}; garage_init_default(g3); g3.pence = 100000;
        garage_claim_bay(g3, 0, sp, blank, hs);
        garage_buy_one_off_cover(g3, 0, sp);
        garage_on_owned_wreck(g3, 0, sp);
        garage_release_bay(g3, 0);

        check(sync_wreck_ok && reject_wreck_claim && !g3.bays[0].occupied && one_off_state(g3, sp.id) == 2,
              "Finding 9: uninsured wrecked sync records state 2, wrecked claims are rejected, and releasing insured wreck forfeits it");
    }

    // --- Finding 10 (Important): Live world one-off reservation prevents duplicate Special spawns ---
    {
        GarageData g{}; garage_init_default(g);
        const VehicleDef sp = make_aldwych_special();
        SpawnDef meet{}; meet.hour0 = 22.0f; meet.hour1 = 2.0f; meet.weather = 2;

        set_one_off_world_live(g, sp.id, true); // first Special spawned and drove away from meet site
        const bool blocked_while_unclaimed_live = !spawn_eligible(sp, meet, g, 23.0f, false, true, 15.0f, false);

        HealthState hs{}; init_health(hs, sp);
        OwnedSlot blank{};
        garage_claim_bay(g, 0, sp, blank, hs);
        const bool cleared_live_on_claim = !one_off_is_world_live(g, sp.id);
        garage_release_bay(g, 0);
        const bool blocked_after_release = (one_off_state(g, sp.id) == 0) &&
                                           one_off_is_world_live(g, sp.id) &&
                                           !spawn_eligible(sp, meet, g, 23.0f, false, true, 15.0f, false);
        set_one_off_world_live(g, sp.id, false);
        const bool eligible_after_despawn = spawn_eligible(sp, meet, g, 23.0f, false, true, 15.0f, false);

        check(blocked_while_unclaimed_live && cleared_live_on_claim && blocked_after_release && eligible_after_despawn,
              "Finding 10: live world reservation blocks duplicate Special spawns while unowned or freshly released");
    }

    // --- Finding 11 (Important): Re-sealed cross-record contradictions, terminal loss & DefBank reconcile ---
    {
        const VehicleDef sp = make_aldwych_special();
        const VehicleDef wen = make_wendover();
        HealthState hs{}, hw{}; init_health(hs, sp); init_health(hw, wen);
        OwnedSlot blank{};

        GarageData valid_g{}; garage_init_default(valid_g);
        garage_claim_bay(valid_g, 0, sp, blank, hs);
        uint8_t raw[4096]{}; size_t wlen = 0;
        garage_serialize_wire(valid_g, raw, sizeof(raw), &wlen);

        // Locate one_offs[0].state byte (offset: 16 + 4 + 4 + 4*342 + 4 + 4 + 32 = 1432) and re-seal as lost (2)!
        const size_t state0_off = 16 + 4 + 4 + (4 * 342) + 4 + 4 + 32;
        std::vector<uint8_t> lost_with_bay(raw, raw + wlen);
        lost_with_bay[state0_off] = 2;
        reseal_veh1_checksum(lost_with_bay);

        // Orphan state = 1 with 0 occupied bays, re-sealed!
        GarageData empty_g{}; garage_init_default(empty_g);
        uint8_t raw_empty[4096]{}; size_t elen = 0;
        garage_serialize_wire(empty_g, raw_empty, sizeof(raw_empty), &elen);
        std::vector<uint8_t> orphan_owned(raw_empty, raw_empty + elen);
        const size_t count_off = 16 + 4 + 4 + (4 * 342);
        orphan_owned[count_off] = 1;
        const uint32_t sp_h = test_fnv1a("aldwych_special");
        orphan_owned[count_off + 4] = static_cast<uint8_t>(sp_h & 0xFFu);
        orphan_owned[count_off + 5] = static_cast<uint8_t>((sp_h >> 8) & 0xFFu);
        orphan_owned[count_off + 6] = static_cast<uint8_t>((sp_h >> 16) & 0xFFu);
        orphan_owned[count_off + 7] = static_cast<uint8_t>((sp_h >> 24) & 0xFFu);
        std::memcpy(orphan_owned.data() + count_off + 8, "aldwych_special", 15);
        orphan_owned[count_off + 8 + 32] = 1;
        reseal_veh1_checksum(orphan_owned);

        GarageData probe{};
        const bool rej_contradictions =
            !garage_deserialize_wire(lost_with_bay.data(), lost_with_bay.size(), probe, nullptr) &&
            !garage_deserialize_wire(orphan_owned.data(), orphan_owned.size(), probe, nullptr);

        // Terminal state = 2 check.
        GarageData term_g{}; garage_init_default(term_g);
        set_one_off_state(term_g, sp.id, 2);
        const bool loss_terminal = !set_one_off_state(term_g, sp.id, 0) &&
                                   !set_one_off_state(term_g, sp.id, 1) &&
                                   one_off_state(term_g, sp.id) == 2;

        // DefBank reconciliation: unknown vehicle preserved & quarantined; room 254 falls back to Manor bay (room 77).
        GarageData rec_g{}; garage_init_default(rec_g);
        garage_claim_bay(rec_g, 0, wen, blank, hw);
        garage_sync_deployed(rec_g, 0, wen, hw, 50.f * 1024.f, 2560.f, 50.f * 1024.f, 90.f, 254, true);
        const VehicleDef mod_car = make_car_base("bramwell_spyder", Rarity::OneOff, 6000, 3.5f, true);
        HealthState hm{}; init_health(hm, mod_car);
        garage_claim_bay(rec_g, 1, mod_car, blank, hm);

        DefBank bank{};
        bank.defs.push_back(wen);
        bank.defs.push_back(sp);
        garage_reconcile(rec_g, bank, 200);

        check(rej_contradictions && loss_terminal &&
              !rec_g.bays[0].outside_garage && rec_g.bays[0].parked_room == 77 && !rec_g.bays[0].quarantined &&
              rec_g.bays[1].occupied && rec_g.bays[1].quarantined &&
              std::strcmp(rec_g.bays[1].def_id, "bramwell_spyder") == 0,
              "Finding 11: re-sealed contradictions fail load, state 2 is terminal, unknown defs quarantine & room 254 falls back safely");
    }

    // --- Finding 12 (Important): All 5 first-wave vehicles persist hatch/tailgate glass, spare wheel & taxi sign ---
    {
        const VehicleDef taxi = make_wendover_taxi();
        const VehicleDef m90  = make_moorland90();
        const VehicleDef gt   = make_aldwych_gt();
        const VehicleDef sp   = make_aldwych_special();

        HealthState h_taxi{}, h_m90{}, h_gt{}, h_sp{};
        init_health(h_taxi, taxi);
        init_health(h_m90, m90);
        init_health(h_gt, gt);
        init_health(h_sp, sp);

        // Damage exact parts cited in Finding 12:
        h_taxi.part_hp[6] = 22.0f;   // bone 31 roof_extra
        h_taxi.light_hp[4] = 0.0f;   // bone 31 TaxiSign light shot out
        h_m90.door_glass_hp[3] = 0.0f; // boot tailgate glass_bone 16 shattered
        h_m90.part_hp[0] = 26.49f;   // spare_wheel bone 17 damaged independently of roof_extra
        h_m90.part_hp[6] = 71.25f;   // roof_extra rack bone 28
        h_gt.door_glass_hp[3] = 0.0f;  // hatch glass_bone 16 shattered
        h_sp.door_glass_hp[3] = 0.0f;  // Special hatch glass_bone 16 shattered

        const int32_t pre_cost_taxi = garage_repair_cost(taxi, h_taxi, {});
        const int32_t pre_cost_m90  = garage_repair_cost(m90, h_m90, {});
        const int32_t pre_cost_gt   = garage_repair_cost(gt, h_gt, {});

        GarageData g{}; garage_init_default(g);
        OwnedSlot blank{};
        garage_claim_bay(g, 0, taxi, blank, h_taxi);
        garage_claim_bay(g, 1, m90, blank, h_m90);
        garage_claim_bay(g, 2, gt, blank, h_gt);
        garage_claim_bay(g, 3, sp, blank, h_sp);

        uint8_t wire[4096]{}; size_t wlen = 0;
        garage_serialize_wire(g, wire, sizeof(wire), &wlen);
        GarageData loaded{};
        garage_deserialize_wire(wire, wlen, loaded, nullptr);

        HealthState r_taxi{}, r_m90{}, r_gt{}, r_sp{};
        garage_restore_health(loaded.bays[0], taxi, r_taxi);
        garage_restore_health(loaded.bays[1], m90, r_m90);
        garage_restore_health(loaded.bays[2], gt, r_gt);
        garage_restore_health(loaded.bays[3], sp, r_sp);

        check(near_f(r_taxi.light_hp[4], 0.0f) &&
              near_f(r_m90.door_glass_hp[3], 0.0f) &&
              near_f(r_m90.part_hp[0], 26.49f, 1e-2f) &&
              near_f(r_m90.part_hp[6], 71.25f, 1e-2f) &&
              near_f(r_gt.door_glass_hp[3], 0.0f) &&
              near_f(r_sp.door_glass_hp[3], 0.0f) &&
              garage_repair_cost(taxi, r_taxi, {}) == pre_cost_taxi && pre_cost_taxi > 0 &&
              garage_repair_cost(m90, r_m90, {}) == pre_cost_m90 &&
              garage_repair_cost(gt, r_gt, {}) == pre_cost_gt,
              "Finding 12: taxi sign, Moorland tailgate glass + spare wheel, and GT/Special hatch glass persist without free repair");
    }

    // --- Finding 13 (Important): Flooded owned car persists Flooded, never causes uninsured loss, and can tow/drain ---
    {
        const VehicleDef sp = make_aldwych_special();
        HealthState hs{}; init_health(hs, sp);
        hs.part_hp[0] = 40.0f; // damaged front bumper
        apply_water(hs, sp, true);

        GarageData g{}; garage_init_default(g); g.pence = 50000;
        OwnedSlot blank{};
        garage_claim_bay(g, 0, sp, blank, hs);
        garage_sync_deployed(g, 0, sp, hs, 168.f * 1024.f, 5120.f, 84.f * 1024.f, 0.f, 153, true);

        uint8_t wire[4096]{}; size_t wlen = 0;
        garage_serialize_wire(g, wire, sizeof(wire), &wlen);
        GarageData loaded{};
        garage_deserialize_wire(wire, wlen, loaded, nullptr);
        HealthState r_hs{};
        garage_restore_health(loaded.bays[0], sp, r_hs);

        HealthState h_undamaged_flood{};
        init_health(h_undamaged_flood, sp);
        apply_water(h_undamaged_flood, sp, true);
        const int32_t drain_only_cost = garage_repair_cost(sp, h_undamaged_flood, {});

        loaded.pence = 50000;
        const bool towed = garage_tow_flooded(loaded, 0, sp, r_hs);

        check(one_off_state(loaded, sp.id) == 1 && !loaded.bays[0].wrecked &&
              drain_only_cost >= kFloodDrainPence &&
              towed && !loaded.bays[0].flooded && !loaded.bays[0].outside_garage &&
              loaded.bays[0].parked_room == 77 && r_hs.fire_stage == FireStage::Clean &&
              near_f(r_hs.part_hp[0], 40.0f, 1e-2f),
              "Finding 13: flooded Special persists Flooded without uninsured loss, bills drain service, and tows dry preserving damage");
    }

    // --- Finding 14 (Important): Activity binds immutable def, rejects mismatched tick def & untrackable trial ID ---
    {
        const ActivityDef* list = nullptr;
        const int count = built_in_activities(&list);
        const ActivityDef& trial0 = list[0];
        const ActivityDef* courier3 = nullptr;
        const ActivityDef* taxi5 = nullptr;
        for (int i = 0; i < count; ++i) {
            if (!courier3 && list[i].kind == ActivityKind::Courier) courier3 = &list[i];
            if (!taxi5 && list[i].kind == ActivityKind::TaxiFare) taxi5 = &list[i];
        }

        GarageData g{}; garage_init_default(g); g.pence = 0;
        EventQueue ev{};
        ActivityState st{};
        int32_t payout = -1; uint8_t medal = 9;

        activity_start(st, *courier3, 0.0f);
        bool spoof_ok = false;
        for (int c = 0; c < trial0.checkpoint_count; ++c) {
            if (activity_tick(st, trial0, trial0.points[c].x_blk * 1024.f, trial0.points[c].z_blk * 1024.f,
                              0.0f, g, &payout, &medal, ev)) {
                spoof_ok = true;
            }
        }

        ActivityDef bad_trial = trial0;
        bad_trial.id = 99; // >= kMaxTrials
        ActivityState bad_st{};
        activity_start(bad_st, bad_trial, 0.0f);

        const VehicleDef wen = make_wendover();
        const VehicleDef taxi_car = make_wendover_taxi();
        ActivityState wrong_car_st{}, right_car_st{};
        activity_start_for_vehicle(wrong_car_st, *taxi5, 0.0f, 3, wen);
        activity_start_for_vehicle(right_car_st, *taxi5, 0.0f, 3, taxi_car);
        const bool swap_inst_rej = !activity_tick(right_car_st, *taxi5,
                                                  taxi5->points[0].x_blk * 1024.f, 2560.f, taxi5->points[0].z_blk * 1024.f,
                                                  4, 0.0f, g, &payout, &medal, ev);

        check(!spoof_ok && g.pence == 0 && !bad_st.active && !wrong_car_st.active && right_car_st.active && swap_inst_rej,
              "Finding 14: activity binds immutable definition, rejects out-of-range trial IDs, requires wendover_taxi and blocks car swaps");
    }

    // --- Finding 15 (Important): Paid livery updates roof_paint & self-aliased paint preserves livery_id ---
    {
        GarageData g{}; garage_init_default(g); g.pence = 50000;
        const VehicleDef m90 = make_moorland90();
        HealthState hm{}; init_health(hm, m90);
        OwnedSlot init_m{};
        set_cstr(init_m.livery_id, sizeof(init_m.livery_id), "estate_green");
        init_m.paint[0] = 46; init_m.paint[1] = 84; init_m.paint[2] = 56;
        init_m.roof_paint[0] = 226; init_m.roof_paint[1] = 220; init_m.roof_paint[2] = 202;
        init_m.has_roof_paint = true;
        garage_claim_bay(g, 0, m90, init_m, hm);

        const bool liv_ok = garage_apply_livery(g, 0, m90, "coastguard_navy", 14000);
        const bool bad_liv = garage_apply_livery(g, 0, m90, "nonexistent_livery", 14000);
        const uint8_t custom[3] = {60, 70, 80};
        const bool self_alias_ok = garage_apply_paint(g, 0, custom, g.bays[0].livery_id, true, 6000);

        check(liv_ok && !bad_liv &&
              g.bays[0].roof_paint[0] == 232 && g.bays[0].roof_paint[1] == 234 && g.bays[0].roof_paint[2] == 236 &&
              g.bays[0].has_roof_paint && self_alias_ok &&
              std::strcmp(g.bays[0].livery_id, "coastguard_navy") == 0,
              "Finding 15: garage_apply_livery updates roof RGB and self-aliased garage_apply_paint preserves livery_id");
    }

    // --- Finding 16 (Minor): Repair persists live dirt into OwnedSlot & clean car rejects GBP 15 wash ---
    {
        GarageData g{}; garage_init_default(g); g.pence = 50000;
        const VehicleDef wen = make_wendover();
        HealthState hw{}; init_health(hw, wen);
        OwnedSlot blank{};
        garage_claim_bay(g, 0, wen, blank, hw); // slot.dirt == 0
        hw.part_hp[0] *= 0.3f;
        hw.dirt = 0.80f;
        garage_apply_repair(g, 0, wen, hw);

        uint8_t wire[4096]{}; size_t wlen = 0;
        garage_serialize_wire(g, wire, sizeof(wire), &wlen);
        GarageData loaded{};
        garage_deserialize_wire(wire, wlen, loaded, nullptr);
        HealthState rw{};
        garage_restore_health(loaded.bays[0], wen, rw);
        const bool dirt_persisted = near_f(loaded.bays[0].dirt, 0.80f) && near_f(rw.dirt, 0.80f);

        const bool first_wash = garage_apply_wash(loaded, 0, rw);
        const int32_t after_first = loaded.pence;
        const bool second_wash = garage_apply_wash(loaded, 0, rw);

        check(dirt_persisted && first_wash && near_f(loaded.bays[0].dirt, 0.0f) &&
              !second_wash && loaded.pence == after_first,
              "Finding 16: repair persists live dirt across reload and clean car rejects duplicate GBP 15 wash");
    }

    // --- Finding 17 (Minor): Glassless cars skip phantom smash & pedal vehicles never hot-wire ---
    {
        VehicleDef roadster = make_aldwych_gt();
        roadster.caps.has_glass = false;
        for (int i = 0; i < roadster.door_count; ++i) roadster.doors[i].glass_bone = -1;

        EventQueue ev{};
        TheftState tr{}, tb{};
        theft_begin(tr, 1, -1, roadster, true, false, 0.f, 0.f, 0.f, ev);

        const VehicleDef bic = make_bicycle();
        theft_begin(tb, 2, -1, bic, true, false, 0.f, 0.f, 0.f, ev);

        check(tr.phase == TheftPhase::Hotwire && !tr.window_broken &&
              tb.phase == TheftPhase::Complete && tb.ticks_left == 0 && !tb.window_broken,
              "Finding 17: glassless locked car skips phantom SmashWindow and pedal vehicle never hot-wires");
    }

    // --- Finding 18 (Minor): 0.049995 courier rise gets bonus & capped balance reports exact credited delta ---
    {
        const ActivityDef* list = nullptr;
        const int count = built_in_activities(&list);
        const ActivityDef* courier3 = nullptr;
        const ActivityDef* taxi5 = nullptr;
        for (int i = 0; i < count; ++i) {
            if (!courier3 && list[i].kind == ActivityKind::Courier) courier3 = &list[i];
            if (!taxi5 && list[i].kind == ActivityKind::TaxiFare) taxi5 = &list[i];
        }

        GarageData g{}; garage_init_default(g); g.pence = 0;
        EventQueue ev{};
        ActivityState st{};
        int32_t payout_near = 0, payout_capped = 0;
        uint8_t medal = 0;

        activity_start(st, *courier3, 0.0f);
        for (int c = 0; c < courier3->checkpoint_count; ++c) {
            activity_tick(st, *courier3, courier3->points[c].x_blk * 1024.f, courier3->points[c].z_blk * 1024.f,
                          0.049995f, g, &payout_near, &medal, ev);
        }

        g.pence = 999999999;
        activity_start(st, *taxi5, 0.0f);
        for (int c = 0; c < taxi5->checkpoint_count; ++c) {
            activity_tick(st, *taxi5, taxi5->points[c].x_blk * 1024.f, taxi5->points[c].z_blk * 1024.f,
                          0.0f, g, &payout_capped, &medal, ev);
        }

        check(payout_near == 30800 && g.pence == 1000000000 && payout_capped == 1,
              "Finding 18: 0.049995 damage rise earns GBP 308 intact bonus and capped balance reports exact 1p delta");
    }

    // --- Finding 19 (Minor): Mountain Raid completion notice reports true finish height & vehicle instance ---
    {
        const ActivityDef* list = nullptr;
        built_in_activities(&list);
        const ActivityDef& raid = list[2]; // finishes at (158.0, 35.5), mountain floor y = -19456

        GarageData g{}; garage_init_default(g);
        EventQueue ev{};
        ActivityState st{};
        int32_t payout = 0; uint8_t medal = 0;

        activity_start(st, raid, 0.0f);
        for (int c = 0; c < raid.checkpoint_count; ++c) {
            activity_tick(st, raid,
                          raid.points[c].x_blk * 1024.f, -19456.0f, raid.points[c].z_blk * 1024.f,
                          17, 0.0f, g, &payout, &medal, ev);
        }
        EventQueue ev2{};
        activity_start(st, raid, 0.0f);
        for (int c = 0; c < raid.checkpoint_count; ++c) {
            activity_tick(st, raid,
                          raid.points[c].x_blk * 1024.f, raid.points[c].z_blk * 1024.f,
                          0.0f, g, &payout, &medal, ev2);
        }

        check(ev.count == 1 && near_f(ev.items[0].y, -19456.0f) && ev.items[0].vehicle_instance == 17 &&
              ev2.count == 1 && near_f(ev2.items[0].y, -19456.0f),
              "Finding 19: Mountain Raid completion notice reports mountain floor y = -19456 and vehicle instance");
    }

    // --- Finding 20 (Important): Medal improvement pays 40% repeat + 60% improvement (Bronze->Gold == Gold->Bronze) ---
    {
        const ActivityDef* list = nullptr;
        built_in_activities(&list);
        const ActivityDef& t_bg = list[1]; // gold 930, silver 1230, bronze 1650

        GarageData g_bg{}, g_gb{};
        garage_init_default(g_bg); g_bg.pence = 0;
        garage_init_default(g_gb); g_gb.pence = 0;
        EventQueue ev{};
        ActivityState st{};
        int32_t p1 = 0, p2 = 0, q1 = 0, q2 = 0;
        uint8_t m1 = 0, m2 = 0;

        // Order A: Bronze (1600 ticks) then Gold (900 ticks)
        activity_start(st, t_bg, 0.0f);
        st.elapsed_ticks = 1594;
        for (int c = 0; c < t_bg.checkpoint_count; ++c) {
            activity_tick(st, t_bg, t_bg.points[c].x_blk * 1024.f, t_bg.points[c].z_blk * 1024.f,
                          0.0f, g_bg, &p1, &m1, ev);
        }
        activity_start(st, t_bg, 0.0f);
        st.elapsed_ticks = 894;
        for (int c = 0; c < t_bg.checkpoint_count; ++c) {
            activity_tick(st, t_bg, t_bg.points[c].x_blk * 1024.f, t_bg.points[c].z_blk * 1024.f,
                          0.0f, g_bg, &p2, &m2, ev);
        }

        // Order B: Gold (900 ticks) then Bronze (1600 ticks)
        activity_start(st, t_bg, 0.0f);
        st.elapsed_ticks = 894;
        for (int c = 0; c < t_bg.checkpoint_count; ++c) {
            activity_tick(st, t_bg, t_bg.points[c].x_blk * 1024.f, t_bg.points[c].z_blk * 1024.f,
                          0.0f, g_gb, &q1, &m1, ev);
        }
        activity_start(st, t_bg, 0.0f);
        st.elapsed_ticks = 1594;
        for (int c = 0; c < t_bg.checkpoint_count; ++c) {
            activity_tick(st, t_bg, t_bg.points[c].x_blk * 1024.f, t_bg.points[c].z_blk * 1024.f,
                          0.0f, g_gb, &q2, &m2, ev);
        }

        check(p1 == 15000 && p2 == 41000 && q1 == 50000 && q2 == 6000 &&
              g_bg.pence == 56000 && g_gb.pence == 56000 && g_bg.trial_medals[1] == 3,
              "Finding 20: Bronze -> Gold (GBP 150 + GBP 410 = GBP 560) matches Gold -> Bronze (GBP 500 + GBP 60 = GBP 560)");
    }
}

static void suite_heirloom() {
    VehicleDef car, other;
    set_cstr(car.id, sizeof(car.id), "km_tourer");
    car.rarity = Rarity::OneOff;
    set_cstr(other.id, sizeof(other.id), "wendover");
    const uint8_t green[3] = {12, 44, 28};
    const auto count = [&](const GarageData& g) { int n = 0; for (const auto& s : g.bays) n += s.occupied && !std::strcmp(s.def_id, car.id); return n; };

    GarageData g;
    garage_init_default(g);
    check(!garage_heirloom(g, other, 1, green) && count(g) == 0, "Heirloom: only a one-off is given");
    check(garage_heirloom(g, car, 1, green) && g.bays[1].occupied && g.bays[1].insured && g.bays[1].paint[1] == 44 &&
          one_off_state(g, car.id) == 1 && g.bays[1].parked_x == kManorBays[1].x_blk * 1024.0f && g.bays[1].part_norm[7] == 1.0f,
          "Heirloom: a new garage has it in the bay asked for, whole, covered and green");
    check(!garage_heirloom(g, car, 1, green) && !garage_heirloom(g, car, 0, green) && count(g) == 1, "Heirloom: once");

    std::vector<uint8_t> wire(4096);
    size_t n = 0;
    GarageData back;
    garage_init_default(back);
    check(garage_serialize_wire(g, wire.data(), wire.size(), &n) && garage_deserialize_wire(wire.data(), n, back) && count(back) == 1 &&
          !garage_heirloom(back, car, 1, green) && count(back) == 1, "Heirloom: written and read again, it is not given a second time");

    garage_init_default(g);                                    // somebody who plays on, with a car in that bay
    g.bays[1].occupied = true;
    set_cstr(g.bays[1].def_id, sizeof(g.bays[1].def_id), "wendover");
    check(garage_heirloom(g, car, 1, green) && !std::strcmp(g.bays[1].def_id, "wendover") && !std::strcmp(g.bays[0].def_id, car.id), "Heirloom: never over a car that stands there");

    garage_init_default(g);
    for (auto& s : g.bays) { s.occupied = true; set_cstr(s.def_id, sizeof(s.def_id), "wendover"); }
    check(!garage_heirloom(g, car, 1, green) && one_off_state(g, car.id) == 0 && count(g) == 0, "Heirloom: a full garage waits");
    g.bays[3] = OwnedSlot{};
    check(garage_heirloom(g, car, 1, green) && !std::strcmp(g.bays[3].def_id, car.id), "Heirloom: and gets it when a bay is free");
    n = 0;
    check(garage_serialize_wire(g, wire.data(), wire.size(), &n) && n > 0, "Heirloom: such a garage can be written");

    garage_init_default(g);
    g.read_only = true;
    check(!garage_heirloom(g, car, 1, green) && count(g) == 0, "Heirloom: a garage that may not be written is left alone");
    garage_init_default(g);
    set_one_off_state(g, car.id, 2);
    check(!garage_heirloom(g, car, 1, green), "Heirloom: what is lost for good does not come back");
}

// The bays lie farther from Kingsmere than its pass is drawn from: what stands there is drawn by itself (View.only), under this roof.
static void suite_coach_house() {
    const trmod::city::Shed s;
    bool in_ = true, clear = true, out_ = true, far_ = true;
    for (int i = 0; i < kGarageBays; ++i) {
        const BaySpot& b = kManorBays[i];
        const float x = b.x_blk * 1024.0f, z = b.z_blk * 1024.0f;
        const float nose[3] = {x, b.y_u - 300.0f, z - 959.0f}, tail[3] = {x, b.y_u - 300.0f, z + 1093.0f};
        in_ = in_ && s.holds(nose) && s.holds(tail) && near_f(b.y_u, s.floor);
        const float vice = 48.17f * 1024.0f;                // what stands out farthest from the wall
        for (int turn = -60; turn <= 60; turn += 15) for (float out = 0; out < 3600.0f; out += 40.0f) {      // from the bay to the forecourt
            const float a = turn * 0.0174533f, t[3] = {x, b.y_u - 560.0f, z - out};
            float eye[3] = {t[0] + 2900.0f * std::sin(a), t[1] - 900.0f, t[2] + 2900.0f * std::cos(a)}, ahead[3] = {t[0], t[1] - 500.0f, t[2] - 3000.0f};
            const auto kept = [&](float* e) { const float k = s.open(t, e); for (int j = 0; j < 3; ++j) e[j] = t[j] + (e[j] - t[j]) * k; };
            kept(eye);
            kept(ahead);
            clear = clear && eye[2] < vice - 60.0f &&
                    (t[2] < s.z0 || (eye[0] - s.x0 > 99.0f && s.x1 - eye[0] > 99.0f)) && (eye[2] < s.z0 || s.floor - eye[1] < 1451.0f);
            out_ = out_ && near_f(ahead[2], t[2] - 3000.0f, .1f) && near_f(ahead[0], t[0], .1f);
        }
        far_ = far_ && trmod::city::kZ - b.z_blk > 420.0f;
    }
    check(in_, "Coach house: a car of the Eldermere's length stands under its roof in every bay");
    check(clear, "Coach house: the camera behind the driver stands free of the bench and the shelf, from the bay to the forecourt");
    check(out_, "Coach house: nothing holds the camera at its open front");
    check(far_, "Coach house: the town's own pass does not reach it, so View.only has to draw what stands there");
}

int main() {
    suite_heirloom();
    suite_coach_house();
    suite_wire_and_file_safety();
    suite_spawn_and_rarity();
    suite_theft_and_alarm();
    suite_garage_economy_and_oneoffs();
    suite_trials_couriers_and_taxis();
    suite_round2_review_regressions();

    if (g_fail == 0) {
        std::printf("ALL PASS (%d checks)\n", g_pass);
        return 0;
    }
    std::printf("FAIL (%d failed, %d passed)\n", g_fail, g_pass);
    return 1;
}
