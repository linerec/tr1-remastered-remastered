// .vehicle INI parser, iterative base_def inheritance, locale overlay, budgets, and strict validation.
#include "vehicle_def.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <mutex>

namespace trmod { namespace veh {

namespace {

constexpr size_t kMaxFileBytes    = 512u * 1024u;
constexpr int    kMaxFileLines    = 16384;
constexpr size_t kMaxBankDefs     = 256u;
constexpr size_t kMaxProblems     = 256u;
constexpr size_t kMaxInheritDepth = 256u;
constexpr size_t kSessionPoolCap  = 64u;

void push_problem(DefBank& bank, const std::string& msg) {
    if (bank.problems.size() < kMaxProblems) {
        bank.problems.push_back(msg);
    } else if (bank.problems.size() == kMaxProblems) {
        bank.problems.push_back("vehicle: diagnostic limit reached; further messages omitted");
    }
}

void push_problem_vec(std::vector<std::string>& problems, const std::string& msg) {
    if (problems.size() < kMaxProblems) {
        problems.push_back(msg);
    } else if (problems.size() == kMaxProblems) {
        problems.push_back("vehicle: diagnostic limit reached; further messages omitted");
    }
}

template <size_t N>
bool copy_id_strict(char (&dst)[N], const std::string& src) {
    if (src.size() >= N || src.find('\0') != std::string::npos) return false;
    if (!src.empty()) std::memcpy(dst, src.data(), src.size());
    dst[src.size()] = '\0';
    return true;
}

// Truncates display strings on a UTF-8 code-point boundary; returns true if truncated.
template <size_t N>
bool copy_utf8_display(char (&dst)[N], const std::string& src) {
    size_t n = std::min(src.size(), N - 1);
    const bool truncated = (src.size() >= N);
    if (truncated && n > 0) {
        // Walk back past UTF-8 continuation bytes (10xxxxxx)
        size_t cut = n;
        while (cut > 0 && (static_cast<unsigned char>(src[cut]) & 0xC0u) == 0x80u) {
            --cut;
        }
        // Verify if the leading byte at cut starts a multi-byte sequence that doesn't fit in N-1
        if (cut > 0) {
            const unsigned char lead = static_cast<unsigned char>(src[cut]);
            size_t seq = 1;
            if ((lead & 0xE0u) == 0xC0u) seq = 2;
            else if ((lead & 0xF0u) == 0xE0u) seq = 3;
            else if ((lead & 0xF8u) == 0xF0u) seq = 4;
            if (cut + seq > N - 1) n = cut;
            else n = cut + seq;
        } else {
            const unsigned char lead = static_cast<unsigned char>(src[0]);
            size_t seq = 1;
            if ((lead & 0xE0u) == 0xC0u) seq = 2;
            else if ((lead & 0xF0u) == 0xE0u) seq = 3;
            else if ((lead & 0xF8u) == 0xF0u) seq = 4;
            n = (seq <= N - 1) ? seq : 0;
        }
    }
    if (n > 0) std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
    return truncated;
}

template <size_t N>
void copy_cstr_raw(char (&dst)[N], const char (&src)[N]) {
    std::memcpy(dst, src, N);
    dst[N - 1] = '\0';
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string strip_comment(const std::string& line) {
    for (size_t i = 0; i < line.size(); ++i) {
        if ((line[i] == ';' || line[i] == '#') &&
            (i == 0 || line[i - 1] == ' ' || line[i - 1] == '\t')) {
            return trim(line.substr(0, i));
        }
    }
    return trim(line);
}

std::vector<std::string> split_words(const std::string& s) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != '\t') ++j;
        if (j > i) out.push_back(s.substr(i, j - i));
        i = j;
    }
    return out;
}

bool parse_float(const std::string& w, float& out) {
    if (w.empty() || w.find('\0') != std::string::npos) return false;
    char* end = nullptr;
    const double d = std::strtod(w.c_str(), &end);
    if (!end || end != w.c_str() + w.size() || !std::isfinite(d)) return false;
    const float f = static_cast<float>(d);
    if (!std::isfinite(f)) return false;
    out = f;
    return true;
}

bool parse_int(const std::string& w, int& out) {
    if (w.empty() || w.find('\0') != std::string::npos) return false;
    char* end = nullptr;
    const long long v = std::strtoll(w.c_str(), &end, 10);
    if (!end || end != w.c_str() + w.size()) return false;
    if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) return false;
    out = static_cast<int>(v);
    return true;
}

bool parse_bool(const std::string& v, bool& out) {
    if (v.find('\0') != std::string::npos) return false;
    const std::string l = lower_ascii(v);
    if (l == "yes" || l == "true" || l == "1" || l == "on") { out = true; return true; }
    if (l == "no" || l == "false" || l == "0" || l == "off") { out = false; return true; }
    return false;
}

bool parse_vec3(const std::string& v, Vec3& out) {
    if (v.find('\0') != std::string::npos) return false;
    const auto w = split_words(v);
    if (w.size() != 3) return false;
    float x = 0, y = 0, z = 0;
    if (!parse_float(w[0], x) || !parse_float(w[1], y) || !parse_float(w[2], z)) return false;
    out = {x, y, z};
    return true;
}

bool parse_rgb(const std::string& v, uint8_t out[3]) {
    if (v.find('\0') != std::string::npos) return false;
    const auto w = split_words(v);
    if (w.size() != 3) return false;
    for (int i = 0; i < 3; ++i) {
        int c = 0;
        if (!parse_int(w[i], c) || c < 0 || c > 255) return false;
        out[i] = static_cast<uint8_t>(c);
    }
    return true;
}

bool parse_bone(const std::string& v, int8_t& out) {
    int b = 0;
    if (!parse_int(v, b)) return false;
    if (b < -1) { out = -2; return false; }
    if (b >= kMaxBones) { out = 127; return false; }
    out = static_cast<int8_t>(b);
    return true;
}

bool parse_archetype(const std::string& v, Archetype& out) {
    const std::string l = lower_ascii(v);
    if (l == "car") { out = Archetype::Car; return true; }
    if (l == "two_wheel" || l == "twowheel" || l == "bike" || l == "motorbike") { out = Archetype::TwoWheel; return true; }
    if (l == "pedal" || l == "bicycle" || l == "cycle") { out = Archetype::Pedal; return true; }
    if (l == "heavy" || l == "bus" || l == "truck") { out = Archetype::Heavy; return true; }
    return false;
}

bool parse_rarity(const std::string& v, Rarity& out) {
    const std::string l = lower_ascii(v);
    if (l == "common") { out = Rarity::Common; return true; }
    if (l == "uncommon") { out = Rarity::Uncommon; return true; }
    if (l == "rare") { out = Rarity::Rare; return true; }
    if (l == "one_off" || l == "oneoff") { out = Rarity::OneOff; return true; }
    return false;
}

bool parse_drive(const std::string& v, DriveType& out) {
    const std::string l = lower_ascii(v);
    if (l == "rwd") { out = DriveType::RWD; return true; }
    if (l == "fwd") { out = DriveType::FWD; return true; }
    if (l == "awd" || l == "4wd") { out = DriveType::AWD; return true; }
    if (l == "two_wheel" || l == "twowheel" || l == "2w") { out = DriveType::TwoWheel; return true; }
    if (l == "pedal") { out = DriveType::Pedal; return true; }
    return false;
}

bool parse_timbre(const std::string& v, Timbre& out) {
    const std::string l = lower_ascii(v);
    if (l == "inline4" || l == "inline_4") { out = Timbre::Inline4; return true; }
    if (l == "turbo6" || l == "turbo_6") { out = Timbre::Turbo6; return true; }
    if (l == "diesel4x4" || l == "diesel_4x4") { out = Timbre::Diesel4x4; return true; }
    if (l == "bus_diesel" || l == "busdiesel") { out = Timbre::BusDiesel; return true; }
    if (l == "twin_bike" || l == "twinbike") { out = Timbre::TwinBike; return true; }
    if (l == "old_six" || l == "oldsix") { out = Timbre::OldSix; return true; }
    if (l == "pedal_silent" || l == "pedalsilent" || l == "pedal" || l == "silent") { out = Timbre::PedalSilent; return true; }
    return false;
}

bool parse_horn(const std::string& v, HornKind& out) {
    const std::string l = lower_ascii(v);
    if (l == "dual_tone" || l == "dualtone") { out = HornKind::DualTone; return true; }
    if (l == "truck") { out = HornKind::Truck; return true; }
    if (l == "air_horn" || l == "airhorn") { out = HornKind::AirHorn; return true; }
    if (l == "sport") { out = HornKind::Sport; return true; }
    if (l == "bike_beep" || l == "bikebeep") { out = HornKind::BikeBeep; return true; }
    if (l == "bulb" || l == "bulb_horn") { out = HornKind::Bulb; return true; }
    if (l == "cycle_bell" || l == "cyclebell" || l == "bell") { out = HornKind::CycleBell; return true; }
    return false;
}

bool parse_door_kind(const std::string& v, DoorKind& out) {
    const std::string l = lower_ascii(v);
    if (l == "door") { out = DoorKind::Door; return true; }
    if (l == "bonnet" || l == "hood") { out = DoorKind::Bonnet; return true; }
    if (l == "boot" || l == "trunk") { out = DoorKind::Boot; return true; }
    if (l == "hatch" || l == "hatchback") { out = DoorKind::Hatch; return true; }
    if (l == "tailgate") { out = DoorKind::Tailgate; return true; }
    return false;
}

bool parse_hinge(const std::string& v, HingeKind& out) {
    const std::string l = lower_ascii(v);
    if (l == "none") { out = HingeKind::None; return true; }
    if (l == "front") { out = HingeKind::Front; return true; }
    if (l == "rear") { out = HingeKind::Rear; return true; }
    if (l == "lift") { out = HingeKind::Lift; return true; }
    if (l == "slide") { out = HingeKind::Slide; return true; }
    if (l == "side_left" || l == "sideleft") { out = HingeKind::SideLeft; return true; }
    if (l == "side_right" || l == "sideright") { out = HingeKind::SideRight; return true; }
    return false;
}

bool parse_board_side(const std::string& v, int8_t& out) {
    const std::string l = lower_ascii(v);
    if (l == "none" || l == "0") { out = 0; return true; }
    if (l == "left" || l == "l" || l == "-1") { out = -1; return true; }
    if (l == "right" || l == "r" || l == "1") { out = 1; return true; }
    return false;
}

bool parse_rider_set(const std::string& v, RiderSet& out) {
    const std::string l = lower_ascii(v);
    if (l == "car_pdp" || l == "carpdp") { out = RiderSet::CarPdp; return true; }
    if (l == "tr3_bike" || l == "tr3bike") { out = RiderSet::Tr3Bike; return true; }
    if (l == "mot_cycle" || l == "motcycle") { out = RiderSet::MotCycle; return true; }
    return false;
}

bool parse_zone(const std::string& v, Zone& out) {
    const std::string l = lower_ascii(v);
    if (l == "front") { out = Zone::Front; return true; }
    if (l == "rear") { out = Zone::Rear; return true; }
    if (l == "fl") { out = Zone::FL; return true; }
    if (l == "fr") { out = Zone::FR; return true; }
    if (l == "rl") { out = Zone::RL; return true; }
    if (l == "rr") { out = Zone::RR; return true; }
    if (l == "roof") { out = Zone::Roof; return true; }
    return false;
}

bool parse_part_kind(const std::string& v, PartKind& out) {
    const std::string l = lower_ascii(v);
    if (l == "bumper") { out = PartKind::Bumper; return true; }
    if (l == "wing" || l == "fender") { out = PartKind::Wing; return true; }
    if (l == "glass_front" || l == "windscreen") { out = PartKind::GlassFront; return true; }
    if (l == "glass_rear") { out = PartKind::GlassRear; return true; }
    if (l == "roof_extra" || l == "extra") { out = PartKind::RoofExtra; return true; }
    return false;
}

bool parse_light_kind(const std::string& v, LightKind& out) {
    const std::string l = lower_ascii(v);
    if (l == "headlight" || l == "headlamp") { out = LightKind::Headlight; return true; }
    if (l == "taillight" || l == "taillamp") { out = LightKind::Taillight; return true; }
    if (l == "taxi_sign" || l == "taxisign") { out = LightKind::TaxiSign; return true; }
    return false;
}

bool parse_traffic_role(const std::string& v, uint8_t& out) {
    const std::string l = lower_ascii(v);
    if (l == "none") { out = 0; return true; }
    if (l == "saloon") { out = 1; return true; }
    if (l == "taxi") { out = 2; return true; }
    if (l == "bus") { out = 3; return true; }
    if (l == "rare_cruiser" || l == "rare") { out = 4; return true; }
    if (l == "utility" || l == "4x4") { out = 5; return true; }
    if (l == "bike" || l == "motorbike") { out = 6; return true; }
    if (l == "pedal" || l == "bicycle") { out = 7; return true; }
    int n = 0;
    if (parse_int(l, n) && n >= 0 && n <= 255) { out = static_cast<uint8_t>(n); return true; }
    return false;
}

bool parse_weather(const std::string& v, uint8_t& out) {
    const std::string l = lower_ascii(v);
    if (l == "any" || l == "0") { out = 0; return true; }
    if (l == "dry" || l == "1") { out = 1; return true; }
    if (l == "clear" || l == "2") { out = 2; return true; }
    if (l == "rain" || l == "3") { out = 3; return true; }
    return false;
}

enum FieldBit : int {
    F_NAME = 0, F_LEVEL, F_OBJECT, F_MODEL, F_WRECK_OBJECT, F_ARCHETYPE, F_RARITY,
    F_VALUE, F_LOCK_CHANCE, F_HOTWIRE_SEC, F_ALARM, F_INHERIT_LIVERIES, F_INHERIT_SPAWNS, F_TRAFFIC_ROLE,
    F_HALF_WIDTH, F_FRONT, F_REAR, F_HEIGHT, F_CLEARANCE, F_MASS_KG, F_CAMERA_DIST, F_CAMERA_LIFT,
    F_BONE_COUNT, F_STEERING_BONE, F_STAND_BONE, F_CRANK_BONE, F_STEERING_AXIS, F_STEERING_MAX_DEG,
    F_DRIVE, F_TOP_SPEED, F_REVERSE_SPEED, F_ACCEL, F_BRAKE, F_HANDBRAKE, F_COAST, F_AERO_DRAG,
    F_STEER_DEG, F_STEER_SPEED_DROP, F_GRIP, F_OFFROAD_GRIP, F_HANDBRAKE_GRIP, F_DRIFT_ASSIST,
    F_ABS, F_SUSP_TRAVEL, F_SUSP_STIFF, F_SUSP_DAMP, F_ROLL_DEG, F_PITCH_DEG, F_KERB_CLIMB,
    F_LEAN_MAX_DEG, F_HOP_IMPULSE, F_HOP_CHARGE_TICKS,
    F_TIMBRE, F_GEARS, F_IDLE_RPM, F_REDLINE_RPM, F_TURBO, F_BACKFIRE, F_VOLUME, F_HORN,
    F_ENGINE_HP, F_FUEL_HP, F_STEERING_HP, F_SUSP_HP, F_TYRE_HP, F_DOOR_GLASS_HP,
    F_BUMPER_ABSORB, F_CABIN_PROTECT, F_CAN_BURN, F_CAN_EXPLODE, F_FIRE_DRAIN_RATE,
    F_ROLL_FIRE_SEC, F_BURN_SEC, F_BLAST_RADIUS, F_BLAST_LIFT, F_BLAST_DAMAGE, F_SMOULDER_SEC,
    F_ENGINE_POS, F_FUEL_POS
};

enum WheelBit : uint32_t { W_POS = 1u<<0, W_RADIUS = 1u<<1, W_RIM_RADIUS = 1u<<2, W_RIM_BONE = 1u<<3, W_TYRE_BONE = 1u<<4, W_STEERS = 1u<<5, W_DRIVEN = 1u<<6 };
enum DoorBit  : uint32_t { D_BONE = 1u<<0, D_GLASS_BONE = 1u<<1, D_KIND = 1u<<2, D_HINGE = 1u<<3, D_PIVOT = 1u<<4, D_AXIS = 1u<<5, D_OPEN_DEG = 1u<<6, D_HP = 1u<<7, D_BOARD_SIDE = 1u<<8 };
enum SeatBit  : uint32_t { S_RIDER = 1u<<0, S_POS = 1u<<1, S_DOOR = 1u<<2, S_ALT_DOOR = 1u<<3, S_ENTRY_X = 1u<<4, S_ENTRY_Z = 1u<<5,
                           S_ANIM_ER = 1u<<6, S_ANIM_EL = 1u<<7, S_ANIM_XR = 1u<<8, S_ANIM_XL = 1u<<9, S_ANIM_DRV = 1u<<10,
                           S_CLIP_ER = 1u<<11, S_CLIP_EL = 1u<<12, S_CLIP_XR = 1u<<13, S_CLIP_XL = 1u<<14, S_CLIP_DRV = 1u<<15,
                           S_CLIP_BR = 1u<<16, S_CLIP_BL = 1u<<17, S_ENTER_TICKS = 1u<<18 };
enum PartBit  : uint32_t { P_BONE = 1u<<0, P_ALT_BONE = 1u<<1, P_ZONE = 1u<<2, P_KIND = 1u<<3, P_HP = 1u<<4, P_DETACHABLE = 1u<<5 };
enum LightBit : uint32_t { L_BONE = 1u<<0, L_POS = 1u<<1, L_KIND = 1u<<2, L_HP = 1u<<3 };

struct DefMeta {
    std::string source_file;
    int source_line = 0;
    bool fatal_parse = false;
    uint64_t lo = 0;
    uint64_t hi = 0;
    uint32_t wheel_bits[4] = {};
    uint32_t door_bits[8] = {};
    uint32_t seat_bits[4] = {};
    uint32_t part_bits[16] = {};
    uint32_t light_bits[6] = {};

    bool has(int bit) const {
        return bit < 64 ? ((lo & (1ull << bit)) != 0) : ((hi & (1ull << (bit - 64))) != 0);
    }
    void set(int bit, uint64_t& pub_flags) {
        if (bit < 64) {
            lo |= (1ull << bit);
            pub_flags |= (1ull << bit);
        } else {
            hi |= (1ull << (bit - 64));
        }
    }
};

// Bounded LRU pool keyed by (owner, content fingerprint) so copies/moves and double-resolves stay consistent
struct BankRecord {
    bool used = false;
    bool resolved = false;
    bool bank_fatal = false;
    const DefBank* owner = nullptr;
    uint64_t fp = 0;
    uint64_t stamp = 0;
    std::vector<DefMeta> metas;
};

std::mutex g_pool_mu;
BankRecord g_pool[kSessionPoolCap]{};
uint64_t g_pool_clock = 1;

uint64_t fnv_mix(uint64_t h, const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint64_t>(p[i]);
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t bank_fingerprint(const DefBank& bank) {
    uint64_t h = 14695981039346656037ull;
    const size_t n = bank.defs.size();
    h = fnv_mix(h, &n, sizeof(n));
    for (const VehicleDef& d : bank.defs) {
        h = fnv_mix(h, d.id, sizeof(d.id));
        h = fnv_mix(h, d.base_def, sizeof(d.base_def));
        h = fnv_mix(h, &d.object_id, sizeof(d.object_id));
        h = fnv_mix(h, &d.present_flags, sizeof(d.present_flags));
        h = fnv_mix(h, &d.body.mass_kg, sizeof(d.body.mass_kg));
        h = fnv_mix(h, &d.handling.top_speed, sizeof(d.handling.top_speed));
        h = fnv_mix(h, &d.damage.burn_sec, sizeof(d.damage.burn_sec));
        h = fnv_mix(h, &d.wheel_count, sizeof(d.wheel_count));
        if (d.wheel_count > 0) h = fnv_mix(h, &d.wheels[0].radius, sizeof(d.wheels[0].radius));
        h = fnv_mix(h, &d.door_count, sizeof(d.door_count));
        h = fnv_mix(h, &d.seat_count, sizeof(d.seat_count));
        h = fnv_mix(h, &d.part_count, sizeof(d.part_count));
        h = fnv_mix(h, &d.light_count, sizeof(d.light_count));
        h = fnv_mix(h, &d.livery_count, sizeof(d.livery_count));
        h = fnv_mix(h, &d.spawn_count, sizeof(d.spawn_count));
    }
    return h;
}

int find_or_alloc_slot_locked(const DefBank* owner, uint64_t fp, bool allow_fp_fallback, bool create_if_missing) {
    int best_owner = -1;
    for (int i = 0; i < static_cast<int>(kSessionPoolCap); ++i) {
        if (!g_pool[i].used) continue;
        if (g_pool[i].owner == owner && g_pool[i].fp == fp) return i;
        if (g_pool[i].owner == owner && !g_pool[i].resolved) best_owner = i;
    }
    if (allow_fp_fallback) {
        int best_fp = -1;
        for (int i = 0; i < static_cast<int>(kSessionPoolCap); ++i) {
            if (!g_pool[i].used) continue;
            if (g_pool[i].fp == fp) {
                if (best_fp < 0 || g_pool[i].stamp > g_pool[best_fp].stamp) best_fp = i;
            }
        }
        if (best_fp >= 0) return best_fp;
    }
    if (!create_if_missing) return best_owner;

    int free_idx = -1;
    int lru_idx = 0;
    for (int i = 0; i < static_cast<int>(kSessionPoolCap); ++i) {
        if (!g_pool[i].used) { free_idx = i; break; }
        if (g_pool[i].stamp < g_pool[lru_idx].stamp) lru_idx = i;
    }
    const int idx = (free_idx >= 0) ? free_idx : lru_idx;
    g_pool[idx] = BankRecord{};
    g_pool[idx].used = true;
    g_pool[idx].owner = owner;
    g_pool[idx].fp = fp;
    g_pool[idx].stamp = ++g_pool_clock;
    return idx;
}

bool in_range(float v, float lo, float hi) {
    return std::isfinite(v) && v >= lo && v <= hi;
}

bool bounded_vec3(const Vec3& v, float limit = 10000.f) {
    return in_range(v.x, -limit, limit) && in_range(v.y, -limit, limit) && in_range(v.z, -limit, limit);
}

bool valid_bone_idx(int8_t b, int bone_count) {
    return b == -1 || (b >= 0 && b < bone_count);
}

std::string loc_prefix(const DefMeta& m) {
    if (m.source_file.empty()) return "vehicle: ";
    return "vehicle: " + m.source_file + ":" + std::to_string(m.source_line) + ": ";
}

void merge_def(VehicleDef& dst, DefMeta& dst_m, const VehicleDef& child, const DefMeta& cm,
               std::vector<std::string>& problems, bool& merge_fatal) {
    copy_cstr_raw(dst.id, child.id);
    copy_cstr_raw(dst.base_def, child.base_def);

    if (cm.has(F_NAME))             copy_cstr_raw(dst.name, child.name);
    if (cm.has(F_LEVEL))            dst.level = child.level;
    if (cm.has(F_OBJECT))           dst.object_id = child.object_id;
    if (cm.has(F_MODEL))            copy_cstr_raw(dst.model, child.model);
    if (cm.has(F_WRECK_OBJECT))     dst.wreck_object_id = child.wreck_object_id;
    if (cm.has(F_ARCHETYPE))        dst.archetype = child.archetype;
    if (cm.has(F_RARITY))           dst.rarity = child.rarity;
    if (cm.has(F_VALUE))            dst.value = child.value;
    if (cm.has(F_LOCK_CHANCE))      dst.lock_chance = child.lock_chance;
    if (cm.has(F_HOTWIRE_SEC))      dst.hotwire_sec = child.hotwire_sec;
    if (cm.has(F_ALARM))            dst.alarm = child.alarm;
    if (cm.has(F_INHERIT_LIVERIES)) dst.inherit_liveries = child.inherit_liveries;
    if (cm.has(F_INHERIT_SPAWNS))   dst.inherit_spawns = child.inherit_spawns;
    if (cm.has(F_TRAFFIC_ROLE))     dst.traffic_role = child.traffic_role;

    if (cm.has(F_HALF_WIDTH))       dst.body.half_width = child.body.half_width;
    if (cm.has(F_FRONT))            dst.body.front = child.body.front;
    if (cm.has(F_REAR))             dst.body.rear = child.body.rear;
    if (cm.has(F_HEIGHT))           dst.body.height = child.body.height;
    if (cm.has(F_CLEARANCE))        dst.body.clearance = child.body.clearance;
    if (cm.has(F_MASS_KG))          dst.body.mass_kg = child.body.mass_kg;
    if (cm.has(F_CAMERA_DIST))      dst.body.camera_dist = child.body.camera_dist;
    if (cm.has(F_CAMERA_LIFT))      dst.body.camera_lift = child.body.camera_lift;
    if (cm.has(F_BONE_COUNT))       dst.body.bone_count = child.body.bone_count;
    if (cm.has(F_STEERING_BONE))    dst.body.steering_bone = child.body.steering_bone;
    if (cm.has(F_STAND_BONE))       dst.body.stand_bone = child.body.stand_bone;
    if (cm.has(F_CRANK_BONE))       dst.body.crank_bone = child.body.crank_bone;
    if (cm.has(F_STEERING_AXIS))    dst.body.steering_axis = child.body.steering_axis;
    if (cm.has(F_STEERING_MAX_DEG)) dst.body.steering_max_deg = child.body.steering_max_deg;

    if (cm.has(F_DRIVE))            dst.handling.drive = child.handling.drive;
    if (cm.has(F_TOP_SPEED))        dst.handling.top_speed = child.handling.top_speed;
    if (cm.has(F_REVERSE_SPEED))    dst.handling.reverse_speed = child.handling.reverse_speed;
    if (cm.has(F_ACCEL))            dst.handling.accel = child.handling.accel;
    if (cm.has(F_BRAKE))            dst.handling.brake = child.handling.brake;
    if (cm.has(F_HANDBRAKE))        dst.handling.handbrake = child.handling.handbrake;
    if (cm.has(F_COAST))            dst.handling.coast = child.handling.coast;
    if (cm.has(F_AERO_DRAG))        dst.handling.aero_drag = child.handling.aero_drag;
    if (cm.has(F_STEER_DEG))        dst.handling.steer_deg = child.handling.steer_deg;
    if (cm.has(F_STEER_SPEED_DROP)) dst.handling.steer_speed_drop = child.handling.steer_speed_drop;
    if (cm.has(F_GRIP))             dst.handling.grip = child.handling.grip;
    if (cm.has(F_OFFROAD_GRIP))     dst.handling.offroad_grip = child.handling.offroad_grip;
    if (cm.has(F_HANDBRAKE_GRIP))   dst.handling.handbrake_grip = child.handling.handbrake_grip;
    if (cm.has(F_DRIFT_ASSIST))     dst.handling.drift_assist = child.handling.drift_assist;
    if (cm.has(F_ABS))              dst.handling.abs = child.handling.abs;
    if (cm.has(F_SUSP_TRAVEL))      dst.handling.susp_travel = child.handling.susp_travel;
    if (cm.has(F_SUSP_STIFF))       dst.handling.susp_stiff = child.handling.susp_stiff;
    if (cm.has(F_SUSP_DAMP))        dst.handling.susp_damp = child.handling.susp_damp;
    if (cm.has(F_ROLL_DEG))         dst.handling.roll_deg = child.handling.roll_deg;
    if (cm.has(F_PITCH_DEG))        dst.handling.pitch_deg = child.handling.pitch_deg;
    if (cm.has(F_KERB_CLIMB))       dst.handling.kerb_climb = child.handling.kerb_climb;
    if (cm.has(F_LEAN_MAX_DEG))     dst.handling.lean_max_deg = child.handling.lean_max_deg;
    if (cm.has(F_HOP_IMPULSE))      dst.handling.hop_impulse = child.handling.hop_impulse;
    if (cm.has(F_HOP_CHARGE_TICKS)) dst.handling.hop_charge_ticks = child.handling.hop_charge_ticks;

    if (cm.has(F_TIMBRE))           dst.engine.timbre = child.engine.timbre;
    if (cm.has(F_GEARS))            dst.engine.gears = child.engine.gears;
    if (cm.has(F_IDLE_RPM))         dst.engine.idle_rpm = child.engine.idle_rpm;
    if (cm.has(F_REDLINE_RPM))      dst.engine.redline_rpm = child.engine.redline_rpm;
    if (cm.has(F_TURBO))            dst.engine.turbo = child.engine.turbo;
    if (cm.has(F_BACKFIRE))         dst.engine.backfire = child.engine.backfire;
    if (cm.has(F_VOLUME))           dst.engine.volume = child.engine.volume;
    if (cm.has(F_HORN))             dst.engine.horn = child.engine.horn;

    if (cm.has(F_ENGINE_HP))        dst.damage.engine_hp = child.damage.engine_hp;
    if (cm.has(F_FUEL_HP))          dst.damage.fuel_hp = child.damage.fuel_hp;
    if (cm.has(F_STEERING_HP))      dst.damage.steering_hp = child.damage.steering_hp;
    if (cm.has(F_SUSP_HP))          dst.damage.susp_hp = child.damage.susp_hp;
    if (cm.has(F_TYRE_HP))          dst.damage.tyre_hp = child.damage.tyre_hp;
    if (cm.has(F_DOOR_GLASS_HP))    dst.damage.door_glass_hp = child.damage.door_glass_hp;
    if (cm.has(F_BUMPER_ABSORB))    dst.damage.bumper_absorb = child.damage.bumper_absorb;
    if (cm.has(F_CABIN_PROTECT))    dst.damage.cabin_protect = child.damage.cabin_protect;
    if (cm.has(F_CAN_BURN))         dst.damage.can_burn = child.damage.can_burn;
    if (cm.has(F_CAN_EXPLODE))      dst.damage.can_explode = child.damage.can_explode;
    if (cm.has(F_FIRE_DRAIN_RATE))  dst.damage.fire_drain_rate = child.damage.fire_drain_rate;
    if (cm.has(F_ROLL_FIRE_SEC))    dst.damage.roll_fire_sec = child.damage.roll_fire_sec;
    if (cm.has(F_BURN_SEC))         dst.damage.burn_sec = child.damage.burn_sec;
    if (cm.has(F_BLAST_RADIUS))     dst.damage.blast_radius = child.damage.blast_radius;
    if (cm.has(F_BLAST_LIFT))       dst.damage.blast_lift = child.damage.blast_lift;
    if (cm.has(F_BLAST_DAMAGE))     dst.damage.blast_damage = child.damage.blast_damage;
    if (cm.has(F_SMOULDER_SEC))     dst.damage.smoulder_sec = child.damage.smoulder_sec;
    if (cm.has(F_ENGINE_POS))       dst.damage.engine_pos = child.damage.engine_pos;
    if (cm.has(F_FUEL_POS))         dst.damage.fuel_pos = child.damage.fuel_pos;

    dst_m.lo |= cm.lo;
    dst_m.hi |= cm.hi;
    dst.present_flags = dst_m.lo;
    dst_m.source_file = cm.source_file;
    dst_m.source_line = cm.source_line;
    dst_m.fatal_parse = dst_m.fatal_parse || cm.fatal_parse;

    for (int i = 0; i < child.wheel_count; ++i) {
        const WheelDef& cw = child.wheels[i];
        const uint32_t b = cm.wheel_bits[i];
        int match = -1;
        for (int j = 0; j < dst.wheel_count; ++j)
            if (std::strcmp(dst.wheels[j].id, cw.id) == 0) { match = j; break; }
        if (match >= 0) {
            WheelDef& dw = dst.wheels[match];
            if (b & W_POS)        dw.pos = cw.pos;
            if (b & W_RADIUS)     dw.radius = cw.radius;
            if (b & W_RIM_RADIUS) dw.rim_radius = cw.rim_radius;
            if (b & W_RIM_BONE)   dw.rim_bone = cw.rim_bone;
            if (b & W_TYRE_BONE)  dw.tyre_bone = cw.tyre_bone;
            if (b & W_STEERS)     dw.steers = cw.steers;
            if (b & W_DRIVEN)     dw.driven = cw.driven;
            dst_m.wheel_bits[match] |= b;
        } else if (dst.wheel_count < 4) {
            dst.wheels[dst.wheel_count] = cw;
            dst_m.wheel_bits[dst.wheel_count] = b;
            ++dst.wheel_count;
        } else {
            push_problem_vec(problems, loc_prefix(cm) + "too many [wheel] entries after merge (max 4)");
            merge_fatal = true;
        }
    }

    for (int i = 0; i < child.door_count; ++i) {
        const DoorDef& cd = child.doors[i];
        const uint32_t b = cm.door_bits[i];
        int match = -1;
        for (int j = 0; j < dst.door_count; ++j)
            if (std::strcmp(dst.doors[j].id, cd.id) == 0) { match = j; break; }
        if (match >= 0) {
            DoorDef& dd = dst.doors[match];
            if (b & D_BONE)       dd.bone = cd.bone;
            if (b & D_GLASS_BONE) dd.glass_bone = cd.glass_bone;
            if (b & D_KIND)       dd.kind = cd.kind;
            if (b & D_HINGE)      dd.hinge = cd.hinge;
            if (b & D_PIVOT)      dd.pivot = cd.pivot;
            if (b & D_AXIS)       dd.axis = cd.axis;
            if (b & D_OPEN_DEG)   dd.open_deg = cd.open_deg;
            if (b & D_HP)         dd.hp = cd.hp;
            if (b & D_BOARD_SIDE) dd.board_side = cd.board_side;
            dst_m.door_bits[match] |= b;
        } else if (dst.door_count < 8) {
            dst.doors[dst.door_count] = cd;
            dst_m.door_bits[dst.door_count] = b;
            ++dst.door_count;
        } else {
            push_problem_vec(problems, loc_prefix(cm) + "too many [door] entries after merge (max 8)");
            merge_fatal = true;
        }
    }

    for (int i = 0; i < child.seat_count; ++i) {
        const SeatDef& cs = child.seats[i];
        const uint32_t b = cm.seat_bits[i];
        int match = -1;
        for (int j = 0; j < dst.seat_count; ++j)
            if (std::strcmp(dst.seats[j].id, cs.id) == 0) { match = j; break; }
        if (match >= 0) {
            SeatDef& ds = dst.seats[match];
            if (b & S_RIDER)       ds.rider_set = cs.rider_set;
            if (b & S_POS)         ds.pos = cs.pos;
            if (b & S_DOOR)        copy_cstr_raw(ds.door, cs.door);
            if (b & S_ALT_DOOR)    copy_cstr_raw(ds.alt_door, cs.alt_door);
            if (b & S_ENTRY_X)     ds.entry_x = cs.entry_x;
            if (b & S_ENTRY_Z)     ds.entry_z = cs.entry_z;
            if (b & S_ANIM_ER)     ds.anim_enter_r = cs.anim_enter_r;
            if (b & S_ANIM_EL)     ds.anim_enter_l = cs.anim_enter_l;
            if (b & S_ANIM_XR)     ds.anim_exit_r = cs.anim_exit_r;
            if (b & S_ANIM_XL)     ds.anim_exit_l = cs.anim_exit_l;
            if (b & S_ANIM_DRV)    ds.anim_drive = cs.anim_drive;
            if (b & S_CLIP_ER)     copy_cstr_raw(ds.clip_enter_r, cs.clip_enter_r);
            if (b & S_CLIP_EL)     copy_cstr_raw(ds.clip_enter_l, cs.clip_enter_l);
            if (b & S_CLIP_XR)     copy_cstr_raw(ds.clip_exit_r, cs.clip_exit_r);
            if (b & S_CLIP_XL)     copy_cstr_raw(ds.clip_exit_l, cs.clip_exit_l);
            if (b & S_CLIP_DRV)    copy_cstr_raw(ds.clip_drive, cs.clip_drive);
            if (b & S_CLIP_BR)     copy_cstr_raw(ds.clip_bail_r, cs.clip_bail_r);
            if (b & S_CLIP_BL)     copy_cstr_raw(ds.clip_bail_l, cs.clip_bail_l);
            if (b & S_ENTER_TICKS) ds.enter_ticks = cs.enter_ticks;
            dst_m.seat_bits[match] |= b;
        } else if (dst.seat_count < 4) {
            dst.seats[dst.seat_count] = cs;
            dst_m.seat_bits[dst.seat_count] = b;
            ++dst.seat_count;
        } else {
            push_problem_vec(problems, loc_prefix(cm) + "too many [seat] entries after merge (max 4)");
            merge_fatal = true;
        }
    }

    for (int i = 0; i < child.part_count; ++i) {
        const PartDef& cp = child.parts[i];
        const uint32_t b = cm.part_bits[i];
        int match = -1;
        for (int j = 0; j < dst.part_count; ++j)
            if (std::strcmp(dst.parts[j].id, cp.id) == 0) { match = j; break; }
        if (match >= 0) {
            PartDef& dp = dst.parts[match];
            if (b & P_BONE)       dp.bone = cp.bone;
            if (b & P_ALT_BONE)   dp.alt_bone = cp.alt_bone;
            if (b & P_ZONE)       dp.zone = cp.zone;
            if (b & P_KIND)       dp.kind = cp.kind;
            if (b & P_HP)         dp.hp = cp.hp;
            if (b & P_DETACHABLE) dp.detachable = cp.detachable;
            dst_m.part_bits[match] |= b;
        } else if (dst.part_count < 16) {
            dst.parts[dst.part_count] = cp;
            dst_m.part_bits[dst.part_count] = b;
            ++dst.part_count;
        } else {
            push_problem_vec(problems, loc_prefix(cm) + "too many [part] entries after merge (max 16)");
            merge_fatal = true;
        }
    }

    for (int i = 0; i < child.light_count; ++i) {
        const LightDef& cl = child.lights[i];
        const uint32_t b = cm.light_bits[i];
        int match = -1;
        for (int j = 0; j < dst.light_count; ++j)
            if (std::strcmp(dst.lights[j].id, cl.id) == 0) { match = j; break; }
        if (match >= 0) {
            LightDef& dl = dst.lights[match];
            if (b & L_BONE) dl.bone = cl.bone;
            if (b & L_POS)  dl.pos = cl.pos;
            if (b & L_KIND) dl.kind = cl.kind;
            if (b & L_HP)   dl.hp = cl.hp;
            dst_m.light_bits[match] |= b;
        } else if (dst.light_count < 6) {
            dst.lights[dst.light_count] = cl;
            dst_m.light_bits[dst.light_count] = b;
            ++dst.light_count;
        } else {
            push_problem_vec(problems, loc_prefix(cm) + "too many [light] entries after merge (max 6)");
            merge_fatal = true;
        }
    }

    if (child.livery_count > 0) {
        if (!dst.inherit_liveries) {
            dst.livery_count = child.livery_count;
            for (int i = 0; i < child.livery_count; ++i) dst.liveries[i] = child.liveries[i];
        } else {
            for (int i = 0; i < child.livery_count; ++i) {
                int match = -1;
                for (int j = 0; j < dst.livery_count; ++j)
                    if (std::strcmp(dst.liveries[j].id, child.liveries[i].id) == 0) { match = j; break; }
                if (match >= 0) dst.liveries[match] = child.liveries[i];
                else if (dst.livery_count < 8) dst.liveries[dst.livery_count++] = child.liveries[i];
                else { push_problem_vec(problems, loc_prefix(cm) + "too many [livery] entries after merge (max 8)"); merge_fatal = true; }
            }
        }
    }

    if (child.spawn_count > 0) {
        if (!dst.inherit_spawns) {
            dst.spawn_count = child.spawn_count;
            for (int i = 0; i < child.spawn_count; ++i) dst.spawns[i] = child.spawns[i];
        } else {
            for (int i = 0; i < child.spawn_count; ++i) {
                int match = -1;
                for (int j = 0; j < dst.spawn_count; ++j)
                    if (std::strcmp(dst.spawns[j].id, child.spawns[i].id) == 0) { match = j; break; }
                if (match >= 0) dst.spawns[match] = child.spawns[i];
                else if (dst.spawn_count < 8) dst.spawns[dst.spawn_count++] = child.spawns[i];
                else { push_problem_vec(problems, loc_prefix(cm) + "too many [spawn] entries after merge (max 8)"); merge_fatal = true; }
            }
        }
    }
}

bool validate_single_def(const VehicleDef& d, const DefMeta& m, std::vector<std::string>& problems) {
    bool ok = !m.fatal_parse;
    auto err = [&](const std::string& msg) {
        ok = false;
        push_problem_vec(problems, loc_prefix(m) + "[vehicle " + d.id + "] " + msg);
    };

    if (d.id[0] == '\0') err("empty vehicle id");
    if (d.level < 0 || d.level > 255) err("level out of range (0..255)");
    if (d.object_id < 0 || d.object_id > kMaxObjectId)
        err("object id out of range (0..189; 190 is ALPHABET)");
    if (d.wreck_object_id < -1 || d.wreck_object_id > kMaxObjectId)
        err("wreck_object id out of range (-1 or 0..189)");
    if (d.value < 0 || d.value > 10000000) err("value out of range");
    if (!in_range(d.lock_chance, 0.f, 1.f)) err("lock_chance out of range (0..1)");
    if (!in_range(d.hotwire_sec, 0.f, 60.f)) err("hotwire_sec out of range (0..60)");

    // Body physical bounds
    if (d.body.bone_count < 1 || d.body.bone_count > kMaxBones)
        err("body.bone_count out of range (1..32)");
    if (!in_range(d.body.half_width, 10.f, 10000.f) || !in_range(d.body.front, 10.f, 10000.f) ||
        !in_range(d.body.rear, 10.f, 10000.f) || !in_range(d.body.height, 10.f, 10000.f) ||
        !in_range(d.body.clearance, 10.f, 10000.f))
        err("body dimensions out of range (10..10000)");
    if (!in_range(d.body.mass_kg, 5.f, 200000.f))
        err("body.mass_kg out of range (5..200000)");
    if (!in_range(d.body.camera_dist, 100.f, 50000.f) || !in_range(d.body.camera_lift, -10000.f, 10000.f))
        err("body camera parameters out of range");
    if (!in_range(d.body.steering_max_deg, 0.f, 1800.f) || !bounded_vec3(d.body.steering_axis, 100.f))
        err("body steering parameters out of range");
    if (!valid_bone_idx(d.body.steering_bone, d.body.bone_count) ||
        !valid_bone_idx(d.body.stand_bone, d.body.bone_count) ||
        !valid_bone_idx(d.body.crank_bone, d.body.bone_count)) {
        err("body bone index out of range");
    }

    // Handling physical bounds (prevents zero denominator, NaN, and runaway speeds)
    if (!in_range(d.handling.top_speed, 5.f, 1000.f))
        err("handling.top_speed out of range (5..1000)");
    if (!in_range(d.handling.reverse_speed, 0.f, 300.f))
        err("handling.reverse_speed out of range (0..300)");
    if (!in_range(d.handling.accel, 0.1f, 100.f) || !in_range(d.handling.brake, 0.1f, 100.f) ||
        !in_range(d.handling.handbrake, 0.f, 100.f))
        err("handling accel/brake/handbrake out of range");
    if (!in_range(d.handling.coast, 0.f, 20.f) || !in_range(d.handling.aero_drag, 0.01f, 2.0f))
        err("handling coast/aero_drag out of range");
    if (!in_range(d.handling.steer_deg, 1.f, 75.f) || !in_range(d.handling.steer_speed_drop, 0.f, 5.f))
        err("handling steer_deg (1..75) or steer_speed_drop (0..5) out of range");
    if (!in_range(d.handling.grip, 0.1f, 5.f) || !in_range(d.handling.offroad_grip, 0.f, 2.f) ||
        !in_range(d.handling.handbrake_grip, 0.05f, 1.f) || !in_range(d.handling.drift_assist, 0.f, 1.f))
        err("handling grip/drift parameters out of range");
    if (!in_range(d.handling.susp_travel, 4.f, 1000.f) || !in_range(d.handling.susp_stiff, 0.02f, 5.f) ||
        !in_range(d.handling.susp_damp, 0.f, 5.f))
        err("handling suspension parameters out of range");
    if (!in_range(d.handling.roll_deg, 0.f, 45.f) || !in_range(d.handling.pitch_deg, 0.f, 45.f) ||
        !in_range(d.handling.kerb_climb, 0.f, 1000.f) || !in_range(d.handling.lean_max_deg, 0.f, 70.f) ||
        !in_range(d.handling.hop_impulse, 0.f, 200.f))
        err("handling attitude/kerb/hop parameters out of range");
    if (d.handling.hop_charge_ticks < 1 || d.handling.hop_charge_ticks > 300)
        err("handling.hop_charge_ticks out of range (1..300)");

    // Engine bounds
    if (d.engine.gears < 1 || d.engine.gears > 8) err("engine.gears out of range (1..8)");
    if (!in_range(d.engine.idle_rpm, 50.f, 5000.f) || !in_range(d.engine.redline_rpm, 100.f, 25000.f) ||
        d.engine.redline_rpm <= d.engine.idle_rpm)
        err("engine idle_rpm/redline_rpm invalid");
    if (!in_range(d.engine.turbo, 0.f, 2.f) || !in_range(d.engine.backfire, 0.f, 2.f) ||
        !in_range(d.engine.volume, 0.f, 2.f))
        err("engine turbo/backfire/volume out of range");

    // Damage bounds (prevents HP overflow with Armour S2 and negative/zero fire timers)
    if (!in_range(d.damage.engine_hp, 1.f, 100000.f) || !in_range(d.damage.fuel_hp, 1.f, 100000.f) ||
        !in_range(d.damage.steering_hp, 1.f, 100000.f) || !in_range(d.damage.susp_hp, 1.f, 100000.f) ||
        !in_range(d.damage.tyre_hp, 1.f, 100000.f) || !in_range(d.damage.door_glass_hp, 1.f, 100000.f))
        err("damage HP values out of range (1..100000)");
    if (!in_range(d.damage.bumper_absorb, 0.f, 0.95f) || !in_range(d.damage.cabin_protect, 0.f, 1.f))
        err("damage bumper_absorb/cabin_protect out of range");
    if (!in_range(d.damage.fire_drain_rate, 0.05f, 1000.f) || !in_range(d.damage.roll_fire_sec, 0.2f, 120.f) ||
        !in_range(d.damage.burn_sec, 0.2f, 120.f) || !in_range(d.damage.smoulder_sec, 0.f, 600.f))
        err("damage fire timers/drain out of range");
    if (!in_range(d.damage.blast_radius, 0.f, 32.f) || !in_range(d.damage.blast_lift, 0.f, 300.f) ||
        !in_range(d.damage.blast_damage, 0.f, 10000.f) ||
        !bounded_vec3(d.damage.engine_pos) || !bounded_vec3(d.damage.fuel_pos))
        err("damage blast/pos parameters out of range");

    // Complete wheel set validation (either 0 for all-default fallback, 2 for two-wheel/pedal, or 4 for car/heavy)
    const int expected_wheels = (d.archetype == Archetype::TwoWheel || d.archetype == Archetype::Pedal) ? 2 : 4;
    if (d.wheel_count != 0 && d.wheel_count != expected_wheels) {
        err("incomplete wheel set (expected 0 or " + std::to_string(expected_wheels) + " wheels)");
    }
    for (int i = 0; i < d.wheel_count; ++i) {
        const WheelDef& w = d.wheels[i];
        if (!bounded_vec3(w.pos) || !in_range(w.radius, 20.f, 1000.f) || !in_range(w.rim_radius, 0.f, w.radius))
            err(std::string("wheel '") + w.id + "' invalid radius/pos");
        if (!valid_bone_idx(w.rim_bone, d.body.bone_count) || !valid_bone_idx(w.tyre_bone, d.body.bone_count))
            err(std::string("wheel '") + w.id + "' bone index out of range");
    }

    // Doors
    for (int i = 0; i < d.door_count; ++i) {
        const DoorDef& dr = d.doors[i];
        if (!bounded_vec3(dr.pivot) || !bounded_vec3(dr.axis, 100.f) ||
            !in_range(dr.open_deg, -180.f, 180.f) || !in_range(dr.hp, 1.f, 100000.f))
            err(std::string("door '") + dr.id + "' invalid pivot/axis/hp");
        if (!valid_bone_idx(dr.bone, d.body.bone_count) || !valid_bone_idx(dr.glass_bone, d.body.bone_count))
            err(std::string("door '") + dr.id + "' bone index out of range");
    }

    // Seats + non-empty door reference validation after inheritance
    auto has_door = [&](const char* did) -> bool {
        for (int j = 0; j < d.door_count; ++j)
            if (std::strcmp(d.doors[j].id, did) == 0) return true;
        return false;
    };
    for (int i = 0; i < d.seat_count; ++i) {
        const SeatDef& st = d.seats[i];
        if (!bounded_vec3(st.pos) || !in_range(st.entry_x, -5000.f, 5000.f) ||
            !in_range(st.entry_z, -5000.f, 5000.f) || st.enter_ticks < 1 || st.enter_ticks > 600)
            err(std::string("seat '") + st.id + "' invalid pos/entry/enter_ticks");
        if (st.door[0] != '\0' && !has_door(st.door))
            err(std::string("seat '") + st.id + "' references unknown door '" + st.door + "'");
        if (st.alt_door[0] != '\0' && !has_door(st.alt_door))
            err(std::string("seat '") + st.id + "' references unknown alt_door '" + st.alt_door + "'");
    }

    // Parts
    for (int i = 0; i < d.part_count; ++i) {
        const PartDef& p = d.parts[i];
        if (!in_range(p.hp, 1.f, 100000.f))
            err(std::string("part '") + p.id + "' invalid hp");
        if (!valid_bone_idx(p.bone, d.body.bone_count) || !valid_bone_idx(p.alt_bone, d.body.bone_count))
            err(std::string("part '") + p.id + "' bone index out of range");
    }

    // Lights
    for (int i = 0; i < d.light_count; ++i) {
        const LightDef& l = d.lights[i];
        if (!bounded_vec3(l.pos) || !in_range(l.hp, 1.f, 100000.f))
            err(std::string("light '") + l.id + "' invalid pos/hp");
        if (!valid_bone_idx(l.bone, d.body.bone_count))
            err(std::string("light '") + l.id + "' bone index out of range");
    }

    // Spawns + non-empty livery reference validation after inheritance
    auto has_livery = [&](const char* lvid) -> bool {
        for (int j = 0; j < d.livery_count; ++j)
            if (std::strcmp(d.liveries[j].id, lvid) == 0) return true;
        return false;
    };
    for (int i = 0; i < d.spawn_count; ++i) {
        const SpawnDef& sp = d.spawns[i];
        if (!in_range(sp.x_blk, -10000.f, 10000.f) || !in_range(sp.z_blk, -10000.f, 10000.f) ||
            !in_range(sp.y_u, -100000.f, 100000.f) || !in_range(sp.yaw_deg, -360.f, 360.f) ||
            !in_range(sp.hour0, 0.f, 24.f) || !in_range(sp.hour1, 0.f, 24.f))
            err(std::string("spawn '") + sp.id + "' invalid coordinates/hours");
        if (sp.livery[0] != '\0' && !has_livery(sp.livery))
            err(std::string("spawn '") + sp.id + "' references unknown livery '" + sp.livery + "'");
    }

    return ok;
}

} // namespace

uint32_t VehicleDef::body_bone_mask() const {
    uint32_t mask = 1u;
    auto add = [&](int8_t b) {
        if (b >= 0 && b < body.bone_count && b < kMaxBones) mask |= (1u << b);
    };
    auto remove = [&](int8_t b) {
        if (b > 0 && b < kMaxBones) mask &= ~(1u << b);
    };

    for (int i = 0; i < door_count; ++i) add(doors[i].bone);
    for (int i = 0; i < part_count; ++i) {
        if (parts[i].kind == PartKind::Bumper || parts[i].kind == PartKind::Wing ||
            parts[i].kind == PartKind::RoofExtra) {
            add(parts[i].bone);
        }
    }

    remove(body.steering_bone);
    remove(body.stand_bone);
    remove(body.crank_bone);
    for (int i = 0; i < wheel_count; ++i) {
        remove(wheels[i].rim_bone);
        remove(wheels[i].tyre_bone);
    }
    for (int i = 0; i < door_count; ++i) remove(doors[i].glass_bone);
    for (int i = 0; i < part_count; ++i) {
        if (parts[i].kind == PartKind::GlassFront || parts[i].kind == PartKind::GlassRear) {
            remove(parts[i].bone);
            remove(parts[i].alt_bone);
        }
    }
    for (int i = 0; i < light_count; ++i) remove(lights[i].bone);

    mask |= 1u;
    return mask;
}

CapabilityFlags VehicleDef::compute_caps() const {
    CapabilityFlags c{};
    if (archetype == Archetype::Pedal) {
        c.has_engine = false;
        c.has_fuel = false;
        c.can_burn = false;
        c.can_explode = false;
        c.can_upgrade_power = false;
    } else {
        c.has_engine = true;
        c.has_fuel = true;
        c.can_burn = damage.can_burn;
        c.can_explode = damage.can_burn && damage.can_explode;
        c.can_upgrade_power = true;
    }

    c.has_doors = false;
    for (int i = 0; i < door_count; ++i) {
        if (doors[i].bone > 0) { c.has_doors = true; break; }
    }
    if (!c.has_doors && door_count > 0 && archetype == Archetype::Car) c.has_doors = true;

    c.has_glass = false;
    for (int i = 0; i < door_count; ++i) {
        if (doors[i].glass_bone > 0) { c.has_glass = true; break; }
    }
    if (!c.has_glass) {
        for (int i = 0; i < part_count; ++i) {
            if (parts[i].kind == PartKind::GlassFront || parts[i].kind == PartKind::GlassRear) {
                c.has_glass = true;
                break;
            }
        }
    }

    c.has_spinning_wheels = false;
    c.has_tyre_bones = false;
    for (int i = 0; i < wheel_count; ++i) {
        if (wheels[i].rim_bone > 0 || wheels[i].tyre_bone > 0) c.has_spinning_wheels = true;
        if (wheels[i].tyre_bone > 0 && wheels[i].tyre_bone != wheels[i].rim_bone) c.has_tyre_bones = true;
    }
    return c;
}

const VehicleDef* DefBank::find(const char* id) const {
    if (!id || !*id) return nullptr;
    const std::string want = lower_ascii(id);
    for (const VehicleDef& d : defs) {
        if (want == lower_ascii(d.id)) return &d;
    }
    return nullptr;
}

const VehicleDef* DefBank::by_object(int object_id, int level) const {
    for (const VehicleDef& d : defs) {
        if (d.object_id == object_id && (level < 0 || d.level == level) && std::strncmp(d.id, "km_", 3)) return &d;
    }
    return nullptr;
}

bool is_locale_vehicle_filename(const std::string& filename) {
    const size_t slash = filename.find_last_of("/\\");
    const std::string base = (slash == std::string::npos) ? filename : filename.substr(slash + 1);
    const std::string low = lower_ascii(base);
    const std::string ext = ".vehicle";
    if (low.size() <= ext.size() || low.compare(low.size() - ext.size(), ext.size(), ext) != 0)
        return false;
    const std::string stem = low.substr(0, low.size() - ext.size());
    const size_t dot = stem.find('.');
    return dot != std::string::npos && dot > 0 && dot + 1 < stem.size();
}

bool parse_vehicle_text(const std::string& filename, const std::string& text, DefBank& bank) {
    bool file_fatal = false;

    auto mark_bank_fatal = [&]() {
        std::lock_guard<std::mutex> lock(g_pool_mu);
        const uint64_t fp = bank_fingerprint(bank);
        const int slot = find_or_alloc_slot_locked(&bank, fp, false, true);
        g_pool[slot].bank_fatal = true;
        g_pool[slot].fp = fp;
        g_pool[slot].stamp = ++g_pool_clock;
    };

    if (text.size() > kMaxFileBytes) {
        push_problem(bank, "vehicle: " + filename + ":1: file exceeds 512 KiB size budget");
        bank.defs.clear();
        mark_bank_fatal();
        return false;
    }
    if (text.find('\0') != std::string::npos) {
        push_problem(bank, "vehicle: " + filename + ":1: embedded NUL byte rejected");
        mark_bank_fatal();
        return false;
    }

    const size_t start_count = bank.defs.size();
    std::vector<DefMeta> new_metas;

    enum class Sec { None, Vehicle, Body, Handling, Engine, Damage, Wheel, Door, Seat, Part, Light, Livery, Spawn };
    Sec sec = Sec::None;
    int cur_def = -1;
    int sub_idx = -1;
    int line_no = 0;

    auto warn = [&](const std::string& msg) {
        push_problem(bank, "vehicle: " + filename + ":" + std::to_string(line_no) + ": warning: " + msg);
    };
    auto fatal_err = [&](const std::string& msg) {
        file_fatal = true;
        push_problem(bank, "vehicle: " + filename + ":" + std::to_string(line_no) + ": " + msg);
    };
    auto cur_meta = [&]() -> DefMeta& {
        return new_metas[static_cast<size_t>(cur_def) - start_count];
    };
    auto fatal_field = [&](const std::string& msg) {
        fatal_err(msg);
        if (cur_def >= static_cast<int>(start_count)) {
            cur_meta().fatal_parse = true;
            // Poison object_id directly in VehicleDef so moved/copied banks cannot resurrect rejected defs
            bank.defs[cur_def].object_id = -99;
        }
    };

    size_t pos = 0;
    while (pos < text.size()) {
        ++line_no;
        if (line_no > kMaxFileLines) {
            fatal_err("file exceeds line budget (" + std::to_string(kMaxFileLines) + " lines)");
            bank.defs.resize(start_count);
            new_metas.clear();
            break;
        }
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos) eol = text.size();
        std::string raw = text.substr(pos, eol - pos);
        pos = (eol < text.size()) ? (eol + 1) : text.size();

        if (line_no == 1 && raw.size() >= 3 &&
            static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB &&
            static_cast<unsigned char>(raw[2]) == 0xBF) {
            raw.erase(0, 3);
        }

        const std::string line = strip_comment(raw);
        if (line.empty()) continue;

        if (line[0] == '[') {
            if (line.back() != ']') {
                fatal_err("unterminated section header");
                cur_def = -1;
                sec = Sec::None;
                sub_idx = -1;
                continue;
            }
            const auto w = split_words(line.substr(1, line.size() - 2));
            if (w.empty()) {
                fatal_err("empty section header");
                cur_def = -1;
                sec = Sec::None;
                sub_idx = -1;
                continue;
            }
            const std::string kind = lower_ascii(w[0]);
            if (kind == "vehicle") {
                if (w.size() != 2) {
                    fatal_err("expected [vehicle <id>]");
                    // Invalidate active target so subsequent sections never mutate the previous vehicle
                    cur_def = -1;
                    sec = Sec::None;
                    sub_idx = -1;
                    continue;
                }
                if (bank.defs.size() >= kMaxBankDefs) {
                    fatal_err("bank exceeds definition budget (max " + std::to_string(kMaxBankDefs) + ")");
                    bank.defs.resize(start_count);
                    new_metas.clear();
                    cur_def = -1;
                    sec = Sec::None;
                    sub_idx = -1;
                    break;
                }
                const std::string vid = lower_ascii(w[1]);
                VehicleDef def{};
                if (!copy_id_strict(def.id, vid)) {
                    fatal_err("vehicle id exceeds maximum length (31 bytes)");
                    cur_def = -1;
                    sec = Sec::None;
                    sub_idx = -1;
                    continue;
                }
                DefMeta meta{};
                meta.source_file = filename;
                meta.source_line = line_no;
                bank.defs.push_back(def);
                new_metas.push_back(meta);
                cur_def = static_cast<int>(bank.defs.size()) - 1;
                sec = Sec::Vehicle;
                sub_idx = -1;
                continue;
            }

            if (cur_def < static_cast<int>(start_count)) {
                fatal_err("section [" + kind + "] without a valid active [vehicle <id>]");
                sec = Sec::None;
                sub_idx = -1;
                continue;
            }

            VehicleDef& def = bank.defs[cur_def];
            if (kind == "body" && w.size() == 1) { sec = Sec::Body; sub_idx = -1; continue; }
            if (kind == "handling" && w.size() == 1) { sec = Sec::Handling; sub_idx = -1; continue; }
            if (kind == "engine" && w.size() == 1) { sec = Sec::Engine; sub_idx = -1; continue; }
            if (kind == "damage" && w.size() == 1) { sec = Sec::Damage; sub_idx = -1; continue; }

            if (kind == "wheel" && w.size() == 2) {
                const std::string wid = lower_ascii(w[1]);
                if (wid.size() >= sizeof(WheelDef::id)) { fatal_field("wheel id exceeds max length (7 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.wheel_count; ++i)
                    if (wid == def.wheels[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.wheel_count >= 4) { fatal_field("too many [wheel] sections (max 4)"); sec = Sec::None; continue; }
                    sub_idx = def.wheel_count++;
                    def.wheels[sub_idx] = WheelDef{};
                    copy_id_strict(def.wheels[sub_idx].id, wid);
                }
                sec = Sec::Wheel;
                continue;
            }
            if (kind == "door" && w.size() == 2) {
                const std::string did = lower_ascii(w[1]);
                if (did.size() >= sizeof(DoorDef::id)) { fatal_field("door id exceeds max length (15 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.door_count; ++i)
                    if (did == def.doors[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.door_count >= 8) { fatal_field("too many [door] sections (max 8)"); sec = Sec::None; continue; }
                    sub_idx = def.door_count++;
                    def.doors[sub_idx] = DoorDef{};
                    copy_id_strict(def.doors[sub_idx].id, did);
                }
                sec = Sec::Door;
                continue;
            }
            if (kind == "seat" && w.size() == 2) {
                const std::string sid = lower_ascii(w[1]);
                if (sid.size() >= sizeof(SeatDef::id)) { fatal_field("seat id exceeds max length (15 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.seat_count; ++i)
                    if (sid == def.seats[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.seat_count >= 4) { fatal_field("too many [seat] sections (max 4)"); sec = Sec::None; continue; }
                    sub_idx = def.seat_count++;
                    def.seats[sub_idx] = SeatDef{};
                    copy_id_strict(def.seats[sub_idx].id, sid);
                }
                sec = Sec::Seat;
                continue;
            }
            if (kind == "part" && w.size() == 2) {
                const std::string pid = lower_ascii(w[1]);
                if (pid.size() >= sizeof(PartDef::id)) { fatal_field("part id exceeds max length (15 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.part_count; ++i)
                    if (pid == def.parts[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.part_count >= 16) { fatal_field("too many [part] sections (max 16)"); sec = Sec::None; continue; }
                    sub_idx = def.part_count++;
                    def.parts[sub_idx] = PartDef{};
                    copy_id_strict(def.parts[sub_idx].id, pid);
                }
                sec = Sec::Part;
                continue;
            }
            if (kind == "light" && w.size() == 2) {
                const std::string lid = lower_ascii(w[1]);
                if (lid.size() >= sizeof(LightDef::id)) { fatal_field("light id exceeds max length (7 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.light_count; ++i)
                    if (lid == def.lights[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.light_count >= 6) { fatal_field("too many [light] sections (max 6)"); sec = Sec::None; continue; }
                    sub_idx = def.light_count++;
                    def.lights[sub_idx] = LightDef{};
                    copy_id_strict(def.lights[sub_idx].id, lid);
                }
                sec = Sec::Light;
                continue;
            }
            if (kind == "livery" && w.size() == 2) {
                const std::string lvid = lower_ascii(w[1]);
                if (lvid.size() >= sizeof(LiveryDef::id)) { fatal_field("livery id exceeds max length (23 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.livery_count; ++i)
                    if (lvid == def.liveries[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.livery_count >= 8) { fatal_field("too many [livery] sections (max 8)"); sec = Sec::None; continue; }
                    sub_idx = def.livery_count++;
                    def.liveries[sub_idx] = LiveryDef{};
                    copy_id_strict(def.liveries[sub_idx].id, lvid);
                }
                sec = Sec::Livery;
                continue;
            }
            if (kind == "spawn" && w.size() == 2) {
                const std::string spid = lower_ascii(w[1]);
                if (spid.size() >= sizeof(SpawnDef::id)) { fatal_field("spawn id exceeds max length (23 bytes)"); sec = Sec::None; sub_idx = -1; continue; }
                sub_idx = -1;
                for (int i = 0; i < def.spawn_count; ++i)
                    if (spid == def.spawns[i].id) { sub_idx = i; break; }
                if (sub_idx < 0) {
                    if (def.spawn_count >= 8) { fatal_field("too many [spawn] sections (max 8)"); sec = Sec::None; continue; }
                    sub_idx = def.spawn_count++;
                    def.spawns[sub_idx] = SpawnDef{};
                    copy_id_strict(def.spawns[sub_idx].id, spid);
                }
                sec = Sec::Spawn;
                continue;
            }

            fatal_err("unknown or malformed section '" + line + "'");
            sec = Sec::None;
            sub_idx = -1;
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            fatal_err("expected key = value");
            continue;
        }
        if (cur_def < static_cast<int>(start_count) || sec == Sec::None) {
            continue; // already diagnosed malformed/missing section header
        }

        const std::string key = lower_ascii(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));
        VehicleDef& d = bank.defs[cur_def];
        DefMeta& m = cur_meta();

        auto mark_scalar = [&](int bit) {
            if (m.has(bit)) warn("duplicate assignment to '" + key + "'");
            m.set(bit, d.present_flags);
        };
        auto set_f = [&](int bit, float& dst) {
            if (!parse_float(val, dst)) {
                dst = std::numeric_limits<float>::quiet_NaN();
                fatal_field("invalid float for '" + key + "'");
            } else {
                mark_scalar(bit);
            }
        };
        auto set_i = [&](int bit, int& dst) {
            if (!parse_int(val, dst)) fatal_field("invalid integer for '" + key + "'");
            else mark_scalar(bit);
        };
        auto set_b = [&](int bit, bool& dst) {
            if (!parse_bool(val, dst)) fatal_field("invalid boolean for '" + key + "'");
            else mark_scalar(bit);
        };
        auto set_bone = [&](int bit, int8_t& dst) {
            if (!parse_bone(val, dst)) fatal_field("invalid bone index for '" + key + "'");
            else mark_scalar(bit);
        };

        switch (sec) {
        case Sec::Vehicle:
            if (key == "base_def") {
                if (d.base_def[0] != '\0') warn("duplicate assignment to 'base_def'");
                if (!copy_id_strict(d.base_def, lower_ascii(val))) fatal_field("base_def exceeds max length (31 bytes)");
            } else if (key == "name") {
                if (copy_utf8_display(d.name, val)) warn("vehicle name truncated at UTF-8 boundary");
                mark_scalar(F_NAME);
            } else if (key == "level") set_i(F_LEVEL, d.level);
            else if (key == "object" || key == "object_id") set_i(F_OBJECT, d.object_id);
            else if (key == "model") {
                if (!copy_id_strict(d.model, val)) fatal_field("model exceeds max length (31 bytes)");
                else mark_scalar(F_MODEL);
            } else if (key == "wreck_object" || key == "wreck_object_id") set_i(F_WRECK_OBJECT, d.wreck_object_id);
            else if (key == "archetype") {
                if (!parse_archetype(val, d.archetype)) fatal_field("invalid archetype '" + val + "'");
                else mark_scalar(F_ARCHETYPE);
            } else if (key == "rarity") {
                if (!parse_rarity(val, d.rarity)) fatal_field("invalid rarity '" + val + "'");
                else mark_scalar(F_RARITY);
            } else if (key == "value") set_i(F_VALUE, d.value);
            else if (key == "lock_chance") set_f(F_LOCK_CHANCE, d.lock_chance);
            else if (key == "hotwire_sec") set_f(F_HOTWIRE_SEC, d.hotwire_sec);
            else if (key == "alarm") set_b(F_ALARM, d.alarm);
            else if (key == "inherit_liveries") set_b(F_INHERIT_LIVERIES, d.inherit_liveries);
            else if (key == "inherit_spawns") set_b(F_INHERIT_SPAWNS, d.inherit_spawns);
            else if (key == "traffic_role") {
                if (!parse_traffic_role(val, d.traffic_role)) warn("unknown traffic_role '" + val + "'");
                else mark_scalar(F_TRAFFIC_ROLE);
            } else warn("unknown [vehicle] key '" + key + "'");
            break;

        case Sec::Body:
            if (key == "half_width") set_f(F_HALF_WIDTH, d.body.half_width);
            else if (key == "front") set_f(F_FRONT, d.body.front);
            else if (key == "rear") set_f(F_REAR, d.body.rear);
            else if (key == "height") set_f(F_HEIGHT, d.body.height);
            else if (key == "clearance") set_f(F_CLEARANCE, d.body.clearance);
            else if (key == "mass_kg") set_f(F_MASS_KG, d.body.mass_kg);
            else if (key == "camera_dist") set_f(F_CAMERA_DIST, d.body.camera_dist);
            else if (key == "camera_lift") set_f(F_CAMERA_LIFT, d.body.camera_lift);
            else if (key == "bone_count") set_i(F_BONE_COUNT, d.body.bone_count);
            else if (key == "steering_bone") set_bone(F_STEERING_BONE, d.body.steering_bone);
            else if (key == "stand_bone") set_bone(F_STAND_BONE, d.body.stand_bone);
            else if (key == "crank_bone") set_bone(F_CRANK_BONE, d.body.crank_bone);
            else if (key == "steering_axis") {
                if (!parse_vec3(val, d.body.steering_axis)) fatal_field("invalid steering_axis");
                else mark_scalar(F_STEERING_AXIS);
            } else if (key == "steering_max_deg") set_f(F_STEERING_MAX_DEG, d.body.steering_max_deg);
            else warn("unknown [body] key '" + key + "'");
            break;

        case Sec::Handling:
            if (key == "drive") {
                if (!parse_drive(val, d.handling.drive)) fatal_field("invalid drive '" + val + "'");
                else mark_scalar(F_DRIVE);
            } else if (key == "top_speed") set_f(F_TOP_SPEED, d.handling.top_speed);
            else if (key == "reverse_speed") set_f(F_REVERSE_SPEED, d.handling.reverse_speed);
            else if (key == "accel") set_f(F_ACCEL, d.handling.accel);
            else if (key == "brake") set_f(F_BRAKE, d.handling.brake);
            else if (key == "handbrake") set_f(F_HANDBRAKE, d.handling.handbrake);
            else if (key == "coast") set_f(F_COAST, d.handling.coast);
            else if (key == "aero_drag") set_f(F_AERO_DRAG, d.handling.aero_drag);
            else if (key == "steer_deg") set_f(F_STEER_DEG, d.handling.steer_deg);
            else if (key == "steer_speed_drop") set_f(F_STEER_SPEED_DROP, d.handling.steer_speed_drop);
            else if (key == "grip") set_f(F_GRIP, d.handling.grip);
            else if (key == "offroad_grip") set_f(F_OFFROAD_GRIP, d.handling.offroad_grip);
            else if (key == "handbrake_grip") set_f(F_HANDBRAKE_GRIP, d.handling.handbrake_grip);
            else if (key == "drift_assist") set_f(F_DRIFT_ASSIST, d.handling.drift_assist);
            else if (key == "abs") set_b(F_ABS, d.handling.abs);
            else if (key == "susp_travel") set_f(F_SUSP_TRAVEL, d.handling.susp_travel);
            else if (key == "susp_stiff") set_f(F_SUSP_STIFF, d.handling.susp_stiff);
            else if (key == "susp_damp") set_f(F_SUSP_DAMP, d.handling.susp_damp);
            else if (key == "roll_deg") set_f(F_ROLL_DEG, d.handling.roll_deg);
            else if (key == "pitch_deg") set_f(F_PITCH_DEG, d.handling.pitch_deg);
            else if (key == "kerb_climb") set_f(F_KERB_CLIMB, d.handling.kerb_climb);
            else if (key == "lean_max_deg") set_f(F_LEAN_MAX_DEG, d.handling.lean_max_deg);
            else if (key == "hop_impulse") set_f(F_HOP_IMPULSE, d.handling.hop_impulse);
            else if (key == "hop_charge_ticks") set_i(F_HOP_CHARGE_TICKS, d.handling.hop_charge_ticks);
            else warn("unknown [handling] key '" + key + "'");
            break;

        case Sec::Engine:
            if (key == "timbre") {
                if (!parse_timbre(val, d.engine.timbre)) fatal_field("invalid timbre '" + val + "'");
                else mark_scalar(F_TIMBRE);
            } else if (key == "gears") set_i(F_GEARS, d.engine.gears);
            else if (key == "idle_rpm") set_f(F_IDLE_RPM, d.engine.idle_rpm);
            else if (key == "redline_rpm") set_f(F_REDLINE_RPM, d.engine.redline_rpm);
            else if (key == "turbo") set_f(F_TURBO, d.engine.turbo);
            else if (key == "backfire") set_f(F_BACKFIRE, d.engine.backfire);
            else if (key == "volume") set_f(F_VOLUME, d.engine.volume);
            else if (key == "horn") {
                if (!parse_horn(val, d.engine.horn)) fatal_field("invalid horn '" + val + "'");
                else mark_scalar(F_HORN);
            } else warn("unknown [engine] key '" + key + "'");
            break;

        case Sec::Damage:
            if (key == "engine_hp") set_f(F_ENGINE_HP, d.damage.engine_hp);
            else if (key == "fuel_hp") set_f(F_FUEL_HP, d.damage.fuel_hp);
            else if (key == "steering_hp") set_f(F_STEERING_HP, d.damage.steering_hp);
            else if (key == "susp_hp") set_f(F_SUSP_HP, d.damage.susp_hp);
            else if (key == "tyre_hp") set_f(F_TYRE_HP, d.damage.tyre_hp);
            else if (key == "door_glass_hp") set_f(F_DOOR_GLASS_HP, d.damage.door_glass_hp);
            else if (key == "bumper_absorb") set_f(F_BUMPER_ABSORB, d.damage.bumper_absorb);
            else if (key == "cabin_protect") set_f(F_CABIN_PROTECT, d.damage.cabin_protect);
            else if (key == "can_burn") set_b(F_CAN_BURN, d.damage.can_burn);
            else if (key == "can_explode") set_b(F_CAN_EXPLODE, d.damage.can_explode);
            else if (key == "fire_drain_rate") set_f(F_FIRE_DRAIN_RATE, d.damage.fire_drain_rate);
            else if (key == "roll_fire_sec") set_f(F_ROLL_FIRE_SEC, d.damage.roll_fire_sec);
            else if (key == "burn_sec") set_f(F_BURN_SEC, d.damage.burn_sec);
            else if (key == "blast_radius") set_f(F_BLAST_RADIUS, d.damage.blast_radius);
            else if (key == "blast_lift") set_f(F_BLAST_LIFT, d.damage.blast_lift);
            else if (key == "blast_damage") set_f(F_BLAST_DAMAGE, d.damage.blast_damage);
            else if (key == "smoulder_sec") set_f(F_SMOULDER_SEC, d.damage.smoulder_sec);
            else if (key == "engine_pos") {
                if (!parse_vec3(val, d.damage.engine_pos)) fatal_field("invalid engine_pos");
                else mark_scalar(F_ENGINE_POS);
            } else if (key == "fuel_pos") {
                if (!parse_vec3(val, d.damage.fuel_pos)) fatal_field("invalid fuel_pos");
                else mark_scalar(F_FUEL_POS);
            } else warn("unknown [damage] key '" + key + "'");
            break;

        case Sec::Wheel: {
            WheelDef& w = d.wheels[sub_idx];
            uint32_t& wb = m.wheel_bits[sub_idx];
            auto dup = [&](uint32_t bit) { if (wb & bit) warn("duplicate wheel key '" + key + "'"); wb |= bit; };
            if (key == "pos") { if (!parse_vec3(val, w.pos)) fatal_field("invalid wheel pos"); else dup(W_POS); }
            else if (key == "radius") { if (!parse_float(val, w.radius)) fatal_field("invalid wheel radius"); else dup(W_RADIUS); }
            else if (key == "rim_radius") { if (!parse_float(val, w.rim_radius)) fatal_field("invalid wheel rim_radius"); else dup(W_RIM_RADIUS); }
            else if (key == "rim_bone") { if (!parse_bone(val, w.rim_bone)) fatal_field("invalid wheel rim_bone"); else dup(W_RIM_BONE); }
            else if (key == "tyre_bone") { if (!parse_bone(val, w.tyre_bone)) fatal_field("invalid wheel tyre_bone"); else dup(W_TYRE_BONE); }
            else if (key == "steers") { if (!parse_bool(val, w.steers)) fatal_field("invalid wheel steers"); else dup(W_STEERS); }
            else if (key == "driven") { if (!parse_bool(val, w.driven)) fatal_field("invalid wheel driven"); else dup(W_DRIVEN); }
            else warn("unknown [wheel] key '" + key + "'");
            break;
        }

        case Sec::Door: {
            DoorDef& dr = d.doors[sub_idx];
            uint32_t& db = m.door_bits[sub_idx];
            auto dup = [&](uint32_t bit) { if (db & bit) warn("duplicate door key '" + key + "'"); db |= bit; };
            if (key == "bone") { if (!parse_bone(val, dr.bone)) fatal_field("invalid door bone"); else dup(D_BONE); }
            else if (key == "glass_bone") { if (!parse_bone(val, dr.glass_bone)) fatal_field("invalid door glass_bone"); else dup(D_GLASS_BONE); }
            else if (key == "kind") { if (!parse_door_kind(val, dr.kind)) fatal_field("invalid door kind"); else dup(D_KIND); }
            else if (key == "hinge") { if (!parse_hinge(val, dr.hinge)) fatal_field("invalid door hinge"); else dup(D_HINGE); }
            else if (key == "pivot") { if (!parse_vec3(val, dr.pivot)) fatal_field("invalid door pivot"); else dup(D_PIVOT); }
            else if (key == "axis") { if (!parse_vec3(val, dr.axis)) fatal_field("invalid door axis"); else dup(D_AXIS); }
            else if (key == "open_deg") { if (!parse_float(val, dr.open_deg)) fatal_field("invalid door open_deg"); else dup(D_OPEN_DEG); }
            else if (key == "hp") { if (!parse_float(val, dr.hp)) fatal_field("invalid door hp"); else dup(D_HP); }
            else if (key == "board_side") { if (!parse_board_side(val, dr.board_side)) fatal_field("invalid door board_side"); else dup(D_BOARD_SIDE); }
            else warn("unknown [door] key '" + key + "'");
            break;
        }

        case Sec::Seat: {
            SeatDef& st = d.seats[sub_idx];
            uint32_t& sb = m.seat_bits[sub_idx];
            auto dup = [&](uint32_t bit) { if (sb & bit) warn("duplicate seat key '" + key + "'"); sb |= bit; };
            if (key == "rider_set") { if (!parse_rider_set(val, st.rider_set)) fatal_field("invalid rider_set"); else dup(S_RIDER); }
            else if (key == "pos") { if (!parse_vec3(val, st.pos)) fatal_field("invalid seat pos"); else dup(S_POS); }
            else if (key == "door") { if (!copy_id_strict(st.door, lower_ascii(val))) fatal_field("seat door ref too long"); else dup(S_DOOR); }
            else if (key == "alt_door") { if (!copy_id_strict(st.alt_door, lower_ascii(val))) fatal_field("seat alt_door ref too long"); else dup(S_ALT_DOOR); }
            else if (key == "entry_x") { if (!parse_float(val, st.entry_x)) fatal_field("invalid seat entry_x"); else dup(S_ENTRY_X); }
            else if (key == "entry_z") { if (!parse_float(val, st.entry_z)) fatal_field("invalid seat entry_z"); else dup(S_ENTRY_Z); }
            else if (key == "anim_enter_r") { if (!parse_int(val, st.anim_enter_r)) fatal_field("invalid anim_enter_r"); else dup(S_ANIM_ER); }
            else if (key == "anim_enter_l") { if (!parse_int(val, st.anim_enter_l)) fatal_field("invalid anim_enter_l"); else dup(S_ANIM_EL); }
            else if (key == "anim_exit_r") { if (!parse_int(val, st.anim_exit_r)) fatal_field("invalid anim_exit_r"); else dup(S_ANIM_XR); }
            else if (key == "anim_exit_l") { if (!parse_int(val, st.anim_exit_l)) fatal_field("invalid anim_exit_l"); else dup(S_ANIM_XL); }
            else if (key == "anim_drive") { if (!parse_int(val, st.anim_drive)) fatal_field("invalid anim_drive"); else dup(S_ANIM_DRV); }
            else if (key == "clip_enter_r") { if (!copy_id_strict(st.clip_enter_r, val)) fatal_field("clip_enter_r too long"); else dup(S_CLIP_ER); }
            else if (key == "clip_enter_l") { if (!copy_id_strict(st.clip_enter_l, val)) fatal_field("clip_enter_l too long"); else dup(S_CLIP_EL); }
            else if (key == "clip_exit_r") { if (!copy_id_strict(st.clip_exit_r, val)) fatal_field("clip_exit_r too long"); else dup(S_CLIP_XR); }
            else if (key == "clip_exit_l") { if (!copy_id_strict(st.clip_exit_l, val)) fatal_field("clip_exit_l too long"); else dup(S_CLIP_XL); }
            else if (key == "clip_drive") { if (!copy_id_strict(st.clip_drive, val)) fatal_field("clip_drive too long"); else dup(S_CLIP_DRV); }
            else if (key == "clip_bail_r") { if (!copy_id_strict(st.clip_bail_r, val)) fatal_field("clip_bail_r too long"); else dup(S_CLIP_BR); }
            else if (key == "clip_bail_l") { if (!copy_id_strict(st.clip_bail_l, val)) fatal_field("clip_bail_l too long"); else dup(S_CLIP_BL); }
            else if (key == "enter_ticks") { if (!parse_int(val, st.enter_ticks)) fatal_field("invalid enter_ticks"); else dup(S_ENTER_TICKS); }
            else warn("unknown [seat] key '" + key + "'");
            break;
        }

        case Sec::Part: {
            PartDef& p = d.parts[sub_idx];
            uint32_t& pb = m.part_bits[sub_idx];
            auto dup = [&](uint32_t bit) { if (pb & bit) warn("duplicate part key '" + key + "'"); pb |= bit; };
            if (key == "bone") { if (!parse_bone(val, p.bone)) fatal_field("invalid part bone"); else dup(P_BONE); }
            else if (key == "alt_bone") { if (!parse_bone(val, p.alt_bone)) fatal_field("invalid part alt_bone"); else dup(P_ALT_BONE); }
            else if (key == "zone") { if (!parse_zone(val, p.zone)) fatal_field("invalid part zone"); else dup(P_ZONE); }
            else if (key == "kind") { if (!parse_part_kind(val, p.kind)) fatal_field("invalid part kind"); else dup(P_KIND); }
            else if (key == "hp") { if (!parse_float(val, p.hp)) fatal_field("invalid part hp"); else dup(P_HP); }
            else if (key == "detachable") { if (!parse_bool(val, p.detachable)) fatal_field("invalid part detachable"); else dup(P_DETACHABLE); }
            else warn("unknown [part] key '" + key + "'");
            break;
        }

        case Sec::Light: {
            LightDef& l = d.lights[sub_idx];
            uint32_t& lb = m.light_bits[sub_idx];
            auto dup = [&](uint32_t bit) { if (lb & bit) warn("duplicate light key '" + key + "'"); lb |= bit; };
            if (key == "bone") { if (!parse_bone(val, l.bone)) fatal_field("invalid light bone"); else dup(L_BONE); }
            else if (key == "pos") { if (!parse_vec3(val, l.pos)) fatal_field("invalid light pos"); else dup(L_POS); }
            else if (key == "kind") { if (!parse_light_kind(val, l.kind)) fatal_field("invalid light kind"); else dup(L_KIND); }
            else if (key == "hp") { if (!parse_float(val, l.hp)) fatal_field("invalid light hp"); else dup(L_HP); }
            else warn("unknown [light] key '" + key + "'");
            break;
        }

        case Sec::Livery: {
            LiveryDef& lv = d.liveries[sub_idx];
            if (key == "name") { if (copy_utf8_display(lv.name, val)) warn("livery name truncated at UTF-8 boundary"); }
            else if (key == "paint") { if (!parse_rgb(val, lv.paint)) fatal_field("invalid livery paint RGB"); }
            else if (key == "roof_paint") {
                if (!parse_rgb(val, lv.roof_paint)) fatal_field("invalid livery roof_paint RGB");
                else lv.has_roof_paint = true;
            } else if (key == "show_extra") { if (!parse_bool(val, lv.show_extra)) fatal_field("invalid livery show_extra"); }
            else if (key == "weight") { if (!parse_int(val, lv.weight) || lv.weight < 0) fatal_field("invalid livery weight"); }
            else warn("unknown [livery] key '" + key + "'");
            break;
        }

        case Sec::Spawn: {
            SpawnDef& sp = d.spawns[sub_idx];
            if (key == "at") {
                const auto w = split_words(val);
                if (w.size() != 3 && w.size() != 4) { fatal_field("spawn 'at' expects x z y [yaw]"); break; }
                bool ok = parse_float(w[0], sp.x_blk) && parse_float(w[1], sp.z_blk) && parse_float(w[2], sp.y_u);
                if (ok && w.size() == 4) ok = parse_float(w[3], sp.yaw_deg);
                if (!ok) fatal_field("invalid spawn 'at' numbers");
            } else if (key == "room") { if (!parse_int(val, sp.room)) fatal_field("invalid spawn room"); }
            else if (key == "hours") {
                const auto w = split_words(val);
                if (w.size() != 2 || !parse_float(w[0], sp.hour0) || !parse_float(w[1], sp.hour1))
                    fatal_field("spawn 'hours' expects two numbers");
            } else if (key == "weather") { if (!parse_weather(val, sp.weather)) fatal_field("invalid spawn weather"); }
            else if (key == "livery") { if (!copy_id_strict(sp.livery, lower_ascii(val))) fatal_field("spawn livery ref too long"); }
            else if (key == "owner_npc") { if (!parse_bool(val, sp.owner_npc)) fatal_field("invalid spawn owner_npc"); }
            else warn("unknown [spawn] key '" + key + "'");
            break;
        }

        case Sec::None:
            break;
        }
    }

    // Append new file's metadata in-place without copying prior files' metadata
    {
        std::lock_guard<std::mutex> lock(g_pool_mu);
        const uint64_t new_fp = bank_fingerprint(bank);
        int slot = -1;
        if (start_count == 0) {
            slot = find_or_alloc_slot_locked(&bank, 0, false, true);
            g_pool[slot].metas.clear();
            g_pool[slot].resolved = false;
            g_pool[slot].bank_fatal = false;
        } else {
            // Find active unresolved slot for this bank
            for (int i = 0; i < static_cast<int>(kSessionPoolCap); ++i) {
                if (g_pool[i].used && g_pool[i].owner == &bank && !g_pool[i].resolved && g_pool[i].metas.size() == start_count) {
                    slot = i;
                    break;
                }
            }
            if (slot < 0) {
                slot = find_or_alloc_slot_locked(&bank, new_fp, false, true);
                g_pool[slot].metas.resize(start_count);
                g_pool[slot].resolved = false;
                g_pool[slot].bank_fatal = false;
            }
        }
        g_pool[slot].metas.insert(g_pool[slot].metas.end(),
                                  std::make_move_iterator(new_metas.begin()),
                                  std::make_move_iterator(new_metas.end()));
        g_pool[slot].bank_fatal = g_pool[slot].bank_fatal || file_fatal;
        g_pool[slot].fp = new_fp;
        g_pool[slot].stamp = ++g_pool_clock;
    }

    return !file_fatal;
}

bool apply_vehicle_locale(const std::string& filename, const std::string& text, DefBank& bank) {
    if (text.size() > kMaxFileBytes || text.find('\0') != std::string::npos) {
        push_problem(bank, "vehicle: " + filename + ":1: locale file oversized or contains NUL");
        return false;
    }

    bool had_error = false;
    enum class LocSec { None, Vehicle, Livery, Ignore };
    LocSec loc_sec = LocSec::None;
    int cur_def = -1;
    int cur_livery = -1;
    int line_no = 0;

    auto problem = [&](const std::string& msg) {
        had_error = true;
        push_problem(bank, "vehicle: " + filename + ":" + std::to_string(line_no) + ": " + msg);
    };

    size_t pos = 0;
    while (pos < text.size()) {
        ++line_no;
        if (line_no > kMaxFileLines) { problem("locale file exceeds line budget"); break; }
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos) eol = text.size();
        std::string raw = text.substr(pos, eol - pos);
        pos = (eol < text.size()) ? (eol + 1) : text.size();

        if (line_no == 1 && raw.size() >= 3 &&
            static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB &&
            static_cast<unsigned char>(raw[2]) == 0xBF) {
            raw.erase(0, 3);
        }
        const std::string line = strip_comment(raw);
        if (line.empty()) continue;

        if (line[0] == '[') {
            if (line.back() != ']') {
                problem("unterminated section header");
                cur_def = -1; cur_livery = -1; loc_sec = LocSec::Ignore;
                continue;
            }
            const auto w = split_words(line.substr(1, line.size() - 2));
            if (w.size() != 2) {
                problem("expected [vehicle <id>] or [livery <id>]");
                if (!w.empty() && lower_ascii(w[0]) == "vehicle") cur_def = -1;
                cur_livery = -1; loc_sec = LocSec::Ignore;
                continue;
            }
            const std::string kind = lower_ascii(w[0]);
            const std::string id = lower_ascii(w[1]);
            if (kind == "vehicle") {
                cur_def = -1;
                cur_livery = -1;
                for (size_t i = 0; i < bank.defs.size(); ++i) {
                    if (lower_ascii(bank.defs[i].id) == id) { cur_def = static_cast<int>(i); break; }
                }
                if (cur_def < 0) {
                    problem("locale references unknown vehicle '" + id + "'");
                    loc_sec = LocSec::Ignore;
                } else {
                    loc_sec = LocSec::Vehicle;
                }
            } else if (kind == "livery") {
                cur_livery = -1;
                if (cur_def < 0) {
                    problem("locale [livery] without active [vehicle]");
                    loc_sec = LocSec::Ignore;
                    continue;
                }
                VehicleDef& d = bank.defs[cur_def];
                for (int i = 0; i < d.livery_count; ++i) {
                    if (lower_ascii(d.liveries[i].id) == id) { cur_livery = i; break; }
                }
                if (cur_livery < 0) {
                    problem("locale references unknown livery '" + id + "'");
                    loc_sec = LocSec::Ignore;
                } else {
                    loc_sec = LocSec::Livery;
                }
            } else {
                problem("locale file may only override [vehicle] or [livery] names");
                cur_livery = -1;
                loc_sec = LocSec::Ignore;
            }
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string::npos) { problem("expected key = value"); continue; }
        if (loc_sec == LocSec::Ignore || loc_sec == LocSec::None) continue;

        const std::string key = lower_ascii(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));
        if (key != "name") {
            push_problem(bank, "vehicle: " + filename + ":" + std::to_string(line_no) + ": warning: locale file ignores non-display key '" + key + "'");
            continue;
        }
        if (loc_sec == LocSec::Livery && cur_def >= 0 && cur_livery >= 0) {
            copy_utf8_display(bank.defs[cur_def].liveries[cur_livery].name, val);
        } else if (loc_sec == LocSec::Vehicle && cur_def >= 0) {
            copy_utf8_display(bank.defs[cur_def].name, val);
        }
    }

    return !had_error;
}

bool resolve_and_validate(DefBank& bank) {
    if (bank.defs.size() > kMaxBankDefs) {
        push_problem(bank, "vehicle: bank exceeds definition budget (max " + std::to_string(kMaxBankDefs) + ")");
        bank.defs.clear();
        return false;
    }

    const uint64_t fp_in = bank_fingerprint(bank);
    bool have_meta = false;
    bool already_resolved = false;
    bool any_fatal = false;
    std::vector<DefMeta> metas;

    {
        std::lock_guard<std::mutex> lock(g_pool_mu);
        const int slot = find_or_alloc_slot_locked(&bank, fp_in, true, false);
        if (slot >= 0 && g_pool[slot].metas.size() == bank.defs.size()) {
            have_meta = true;
            already_resolved = g_pool[slot].resolved;
            any_fatal = g_pool[slot].bank_fatal;
            metas = g_pool[slot].metas;
            g_pool[slot].stamp = ++g_pool_clock;
        }
    }

    if (!have_meta) {
        metas.resize(bank.defs.size());
    }

    const size_t n = bank.defs.size();
    std::vector<VehicleDef> resolved = bank.defs;
    std::vector<DefMeta> res_meta = metas;
    std::vector<bool> valid(n, true);

    // Map first occurrence of each id; reject duplicates with file:line
    std::map<std::string, size_t> id_map;
    for (size_t i = 0; i < n; ++i) {
        const std::string id = lower_ascii(bank.defs[i].id);
        if (id.empty()) {
            push_problem(bank, loc_prefix(metas[i]) + "empty vehicle id");
            valid[i] = false;
            any_fatal = true;
            continue;
        }
        if (id_map.find(id) != id_map.end()) {
            push_problem(bank, loc_prefix(metas[i]) + "duplicate vehicle id '" + id + "'");
            valid[i] = false;
            any_fatal = true;
            continue;
        }
        id_map[id] = i;
    }

    // Iterative base_def resolution (O(N) stack-safe, zero recursion, cycle & depth checks)
    if (!already_resolved) {
        std::vector<int> state(n, 0); // 0 unvisited, 1 in chain, 2 done
        std::vector<size_t> chain;
        chain.reserve(32);

        for (size_t start = 0; start < n; ++start) {
            if (state[start] == 2) continue;
            if (!valid[start]) { state[start] = 2; continue; }

            chain.clear();
            size_t cur = start;
            while (true) {
                if (state[cur] == 2) break;
                if (!valid[cur]) { state[cur] = 2; break; }
                if (chain.size() >= kMaxInheritDepth) {
                    push_problem(bank, loc_prefix(metas[cur]) + "[vehicle " + bank.defs[cur].id + "] inheritance depth exceeds limit");
                    valid[cur] = false;
                    any_fatal = true;
                    break;
                }
                state[cur] = 1;
                chain.push_back(cur);

                const char* base = bank.defs[cur].base_def;
                if (base[0] == '\0') break;

                if (!have_meta) {
                    push_problem(bank, loc_prefix(metas[cur]) + "[vehicle " + bank.defs[cur].id + "] missing parse metadata for base_def merge");
                    valid[cur] = false;
                    any_fatal = true;
                    break;
                }

                const std::string base_id = lower_ascii(base);
                auto it = id_map.find(base_id);
                if (it == id_map.end()) {
                    push_problem(bank, loc_prefix(metas[cur]) + "[vehicle " + bank.defs[cur].id + "] unknown base_def '" + base_id + "'");
                    valid[cur] = false;
                    any_fatal = true;
                    break;
                }
                const size_t p = it->second;
                if (state[p] == 1) {
                    push_problem(bank, loc_prefix(metas[cur]) + "[vehicle " + bank.defs[cur].id + "] base_def inheritance cycle involving '" + base_id + "'");
                    valid[cur] = false;
                    valid[p] = false;
                    any_fatal = true;
                    // Reject every node inside the cycle
                    for (size_t idx = chain.size(); idx-- > 0;) {
                        valid[chain[idx]] = false;
                        if (chain[idx] == p) break;
                    }
                    break;
                }
                cur = p;
            }

            // Unwind chain iteratively from root ancestor down to child
            for (size_t k = chain.size(); k-- > 0;) {
                const size_t node = chain[k];
                if (valid[node] && bank.defs[node].base_def[0] != '\0') {
                    const size_t p = id_map[lower_ascii(bank.defs[node].base_def)];
                    if (!valid[p]) {
                        push_problem(bank, loc_prefix(metas[node]) + "[vehicle " + bank.defs[node].id +
                                     "] rejected because base_def '" + bank.defs[node].base_def + "' is invalid");
                        valid[node] = false;
                        any_fatal = true;
                    } else {
                        resolved[node] = resolved[p];
                        res_meta[node] = res_meta[p];
                        bool merge_fatal = false;
                        merge_def(resolved[node], res_meta[node], bank.defs[node], metas[node], bank.problems, merge_fatal);
                        if (merge_fatal) {
                            valid[node] = false;
                            any_fatal = true;
                        }
                    }
                }
                state[node] = 2;
            }
        }
    }

    std::vector<VehicleDef> kept;
    std::vector<DefMeta> kept_meta;
    kept.reserve(n);
    kept_meta.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (!valid[i]) { any_fatal = true; continue; }
        if (!validate_single_def(resolved[i], res_meta[i], bank.problems)) { any_fatal = true; continue; }
        resolved[i].caps = resolved[i].compute_caps();
        kept.push_back(resolved[i]);
        kept_meta.push_back(res_meta[i]);
    }

    bank.defs = std::move(kept);

    // Record resolved state for this bank so a repeated resolve_and_validate() stays idempotent
    {
        std::lock_guard<std::mutex> lock(g_pool_mu);
        const uint64_t fp_out = bank_fingerprint(bank);
        const int slot = find_or_alloc_slot_locked(&bank, fp_out, false, true);
        g_pool[slot].owner = &bank;
        g_pool[slot].fp = fp_out;
        g_pool[slot].resolved = true;
        g_pool[slot].bank_fatal = any_fatal;
        g_pool[slot].metas = std::move(kept_meta);
        g_pool[slot].stamp = ++g_pool_clock;
    }

    return !bank.defs.empty() && !any_fatal;
}

VehicleFiles load_vehicle_files(std::vector<VehicleFile> files, DefBank& bank) {
    const auto homes = [](const std::string& name) {
        const std::string n = lower_ascii(name);
        return n == "aldwych_gt.vehicle" || n == "legacy.vehicle" || n == "moorland90.vehicle" || n == "westborough.vehicle";
    };
    files.erase(std::remove_if(files.begin(), files.end(), [](const VehicleFile& f) { return is_locale_vehicle_filename(f.name); }), files.end());
    std::stable_sort(files.begin(), files.end(), [&](const VehicleFile& a, const VehicleFile& b) {
        const bool x = homes(a.name), y = homes(b.name);
        return x != y ? x : lower_ascii(a.name) < lower_ascii(b.name);
    });
    VehicleFiles r;
    std::vector<std::string> said;                          // over every new beginning
    std::vector<const VehicleFile*> good;
    const auto hear = [&](size_t from) { said.insert(said.end(), bank.problems.begin() + std::ptrdiff_t((std::min)(from, bank.problems.size())), bank.problems.end()); };
    bank = DefBank{};
    for (const VehicleFile& f : files) {
        const size_t before = bank.defs.size(), told = bank.problems.size();
        const bool ok = parse_vehicle_text(f.name, f.text, bank);
        hear(told);
        r.whole = r.whole && ok;
        // A file beyond all measure empties the table it is read into: once more, then, without it.
        if (bank.defs.size() >= before && bank.defs.size() <= kMaxBankDefs) { good.push_back(&f); ++r.read; continue; }
        said.push_back("vehicle: " + f.name + ": the whole file is left out");
        ++r.broken;
        r.whole = false;
        bank = DefBank{};
        for (const VehicleFile* g : good) parse_vehicle_text(g->name, g->text, bank);
    }
    const size_t told = bank.problems.size();
    if (!resolve_and_validate(bank)) r.whole = false;       // it keeps the good ones
    hear(told);
    bank.problems = std::move(said);
    return r;
}

}} // namespace trmod::veh
