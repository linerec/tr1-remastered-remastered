// Pure C++ vehicle definition model and .vehicle INI parser (no TR1/Win32/GL dependencies).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace veh {

constexpr int kMaxObjectId = 189; // 0..189; 190 is ALPHABET font
constexpr int kMaxBones    = 32;

enum class Archetype : uint8_t { Car, TwoWheel, Pedal, Heavy };
enum class Rarity    : uint8_t { Common, Uncommon, Rare, OneOff };
enum class DriveType : uint8_t { RWD, FWD, AWD, TwoWheel, Pedal };
enum class HingeKind : uint8_t { None, Front, Rear, Lift, Slide, SideLeft, SideRight };
enum class DoorKind  : uint8_t { Door, Bonnet, Boot, Hatch, Tailgate };
enum class PartKind  : uint8_t { Bumper, Wing, GlassFront, GlassRear, RoofExtra };
enum class LightKind : uint8_t { Headlight, Taillight, TaxiSign };
enum class Timbre    : uint8_t { Inline4, Turbo6, Diesel4x4, BusDiesel, TwinBike, PedalSilent, OldSix };        // OldSix: the open car of 1935 (old_six.h)
enum class HornKind  : uint8_t { DualTone, Truck, AirHorn, Sport, BikeBeep, CycleBell, Bulb };
enum class Zone      : uint8_t { Front, Rear, FL, FR, RL, RR, Roof };
enum class RiderSet  : uint8_t { CarPdp, Tr3Bike, MotCycle };

// Stable named part slots for persistence (independent of model bone indices)
enum class PartSlotId : uint8_t {
    Engine = 0, FuelTank, Steering,
    TyreFL, TyreFR, TyreRL, TyreRR,
    SuspFL, SuspFR, SuspRL, SuspRR,
    BumperF, BumperR, Bonnet, Boot,
    DoorFL, DoorFR, DoorRL, DoorRR,
    GlassDoorFL, GlassDoorFR, GlassDoorRL, GlassDoorRR,
    WingFL, WingFR, GlassFront, GlassRear,
    LightFL, LightFR, LightRL, LightRR,
    RoofExtra, Count = 32
};

struct Vec3 { float x = 0, y = 0, z = 0; };

struct CapabilityFlags {
    bool has_engine = true, has_fuel = true, can_burn = true, can_explode = true;
    bool has_doors = true, has_glass = true, has_spinning_wheels = true, has_tyre_bones = true;
    bool can_upgrade_power = true;
};

struct BodySpec {
    float half_width = 380, front = 900, rear = 900, height = 740, clearance = 820;
    float mass_kg = 1400, camera_dist = 2800, camera_lift = 0;
    int bone_count = 1;
    int8_t steering_bone = -1, stand_bone = -1, crank_bone = -1;
    Vec3 steering_axis = {0, 0, 1};
    float steering_max_deg = 420;
};

struct HandlingSpec {
    DriveType drive = DriveType::RWD;
    float top_speed = 215, reverse_speed = 48, accel = 4.2f, brake = 7.0f, handbrake = 5.0f;
    float coast = 0.55f, aero_drag = 0.25f; // normalized dimensionless drag (0.15..0.45)
    float steer_deg = 30, steer_speed_drop = 0.55f;
    float grip = 0.95f, offroad_grip = 0.0f, handbrake_grip = 0.30f, drift_assist = 0.55f;
    bool abs = false;
    float susp_travel = 85, susp_stiff = 0.26f, susp_damp = 0.32f;
    float roll_deg = 5.5f, pitch_deg = 4.0f, kerb_climb = 190;
    float lean_max_deg = 0, hop_impulse = 0;
    int hop_charge_ticks = 18;
};

struct EngineSpec {
    Timbre timbre = Timbre::Inline4;
    int gears = 5;
    float idle_rpm = 850, redline_rpm = 6500, turbo = 0, backfire = 0.15f, volume = 0.85f;
    HornKind horn = HornKind::DualTone;
};

struct DamageSpec {
    float engine_hp = 180, fuel_hp = 90, steering_hp = 120, susp_hp = 130, tyre_hp = 50, door_glass_hp = 35;
    float bumper_absorb = 0.45f, cabin_protect = 0.46f;
    bool can_burn = true, can_explode = true;
    float fire_drain_rate = 1.6f, roll_fire_sec = 4.0f, burn_sec = 3.5f;
    float blast_radius = 4.5f, blast_lift = 55.f, blast_damage = 500.f, smoulder_sec = 25.f;
    Vec3 engine_pos = {0, -280, 620}, fuel_pos = {0, -240, -680};
};

struct WheelDef {
    char id[8] = {};
    Vec3 pos{};
    float radius = 140, rim_radius = 96;
    int8_t rim_bone = -1, tyre_bone = -1;
    bool steers = false, driven = false;
};

struct DoorDef {
    char id[16] = {};
    int8_t bone = -1, glass_bone = -1;
    DoorKind kind = DoorKind::Door;
    HingeKind hinge = HingeKind::Front;
    Vec3 pivot{}, axis = {0, 1, 0};
    float open_deg = 65, hp = 110;
    int8_t board_side = 0;
};

struct SeatDef {
    char id[16] = {};
    RiderSet rider_set = RiderSet::CarPdp;
    Vec3 pos = {160, -260, 60};
    char door[16] = {}, alt_door[16] = {};
    float entry_x = 790, entry_z = 100;
    int anim_enter_r = -1, anim_enter_l = -1, anim_exit_r = -1, anim_exit_l = -1, anim_drive = -1;
    char clip_enter_r[48] = {}, clip_enter_l[48] = {}, clip_exit_r[48] = {}, clip_exit_l[48] = {};
    char clip_drive[48] = {}, clip_bail_r[48] = {}, clip_bail_l[48] = {};
    int enter_ticks = 36;
};

struct PartDef {
    char id[16] = {};
    int8_t bone = -1, alt_bone = -1;
    Zone zone = Zone::Front;
    PartKind kind = PartKind::Bumper;
    float hp = 100;
    bool detachable = true;
};

struct LightDef {
    char id[8] = {};
    int8_t bone = -1;
    Vec3 pos{};
    LightKind kind = LightKind::Headlight;
    float hp = 40;
};

struct LiveryDef {
    char id[24] = {}, name[40] = {};
    uint8_t paint[3] = {200, 200, 200}, roof_paint[3] = {200, 200, 200};
    bool has_roof_paint = false, show_extra = false;
    int weight = 10;
};

struct SpawnDef {
    char id[24] = {};
    float x_blk = 0, z_blk = 0, y_u = 2560, yaw_deg = 0;
    int room = -1;
    float hour0 = 0, hour1 = 24;
    uint8_t weather = 0; // 0 any, 1 dry, 2 clear, 3 rain
    char livery[24] = {};
    bool owner_npc = false;
};

struct VehicleDef {
    char id[32] = {}, name[48] = {}, model[32] = {}, base_def[32] = {};
    int level = 0, object_id = -1, wreck_object_id = -1;
    Archetype archetype = Archetype::Car;
    Rarity rarity = Rarity::Common;
    int value = 600;
    float lock_chance = 0.35f, hotwire_sec = 2.0f;
    bool alarm = false, inherit_liveries = false, inherit_spawns = false;
    uint8_t traffic_role = 0;
    uint64_t present_flags = 0; // bitmask of explicitly authored fields for base_def merge
    CapabilityFlags caps{};
    BodySpec body{};
    HandlingSpec handling{};
    EngineSpec engine{};
    DamageSpec damage{};
    WheelDef wheels[4]{}; int wheel_count = 0;
    DoorDef doors[8]{};   int door_count = 0;
    SeatDef seats[4]{};   int seat_count = 0;
    PartDef parts[16]{};  int part_count = 0;
    LightDef lights[6]{}; int light_count = 0;
    LiveryDef liveries[8]{}; int livery_count = 0;
    SpawnDef spawns[8]{}; int spawn_count = 0;
    uint32_t body_bone_mask() const;
    CapabilityFlags compute_caps() const;
};

struct DefBank {
    std::vector<VehicleDef> defs;
    std::vector<std::string> problems;
    const VehicleDef* find(const char* id) const;
    const VehicleDef* by_object(int object_id, int level = 0) const;
};

bool is_locale_vehicle_filename(const std::string& filename);
bool parse_vehicle_text(const std::string& filename, const std::string& text, DefBank& bank);
bool apply_vehicle_locale(const std::string& filename, const std::string& text, DefBank& bank);
bool resolve_and_validate(DefBank& bank); // resolves base_def, computes caps, rejects invalid entries

// All the .vehicle files of a folder, as the game loads them. One bad definition is left out and takes no other with it, a
// broken file neither; Home's own four come first, so that nothing in another file can touch them. Why something is missing
// stands in bank.problems: file, line, reason. whole: nothing had to be left out.
struct VehicleFile { std::string name, text; };
struct VehicleFiles { int read = 0, broken = 0; bool whole = true; };
VehicleFiles load_vehicle_files(std::vector<VehicleFile> files, DefBank& bank);

}} // namespace trmod::veh
