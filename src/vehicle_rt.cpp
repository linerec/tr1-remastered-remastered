// Unified TR1 vehicle runtime: registry lifecycle, dual-profile CAB2/VEH2 validation,
// distance LOD + 32-bone rendering + compatible burnt-shell swap, damage/8-stage fire/fuel trail,
// pre-impact gunfire interception, bail-out, theft/alarm, Garage/Coachworks UI, audio/camera/map/testctl.
#include "pace.h"
#include "vehicle_rt.h"
#include "vehicle_names.h"
#include "vehicle_foley.h"
#include "action_key.h"
#include "boarding.h"

#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <map>
#include <string>
#include <vector>

#include "bike_world.h"
#include "common.h"
#include "city_cars.h"
#include "city_hurt.h"
#include "city_life.h"
#include "city_physics.h"
#include "city_loose.h"
#include "city_mind_play.h"
#include "city_sound.h"
#include "city_game.h"
#include "city_gl.h" // JOY grid
#include "game_tr1.h"
#include "get_up.h"
#include "home_daylight.h"
#include "home_draw.h"
#include "hud.h"
#include "keys.h"
#include "motion_match.h"
#include "pose_bank.h"
#include "street_ragdoll.h"
#include "street_traffic.h"
#include "vehicle_exchange.h"
#include "grip.h"
#include "driver_response.h"
#include "kept_file.h"
#include "account_garage.h" // JOY account
#include "vehicle_audio.h"
#include "vehicle_damage.h"
#include "vehicle_def.h"
#include "vehicle_garage.h"
#include "vehicle_render.h"
#include "vehicle_sim.h"
#include "vehicle_sound_bridge.h"
#include "weather.h"
#include "year.h"
#include "home_stability.h"

#ifndef TRMOD_ENABLE_POPULATION_BRIDGE
#if defined(__has_include)
#if __has_include("population_vehicle.h")
#define TRMOD_ENABLE_POPULATION_BRIDGE 1
#else
#define TRMOD_ENABLE_POPULATION_BRIDGE 0
#endif
#else
#define TRMOD_ENABLE_POPULATION_BRIDGE 0
#endif
#endif

#if TRMOD_ENABLE_POPULATION_BRIDGE
#include <memory>
#include "population_vehicle.h"
#endif

namespace trmod { namespace veh_rt {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr uint32_t RVA_UPDATE_ROOM      = 0x7770;
constexpr uint32_t RVA_CAMERA_DISTANCE  = 0x420C7C;
constexpr uint32_t IFACE_VEHICLE        = 0x7F4;
constexpr uint32_t IFACE_CB_GET_GAME    = 0x18;
constexpr uint32_t OBJECT_HD_MESH       = 0x68;
constexpr uint32_t OBJECT_HD_RANGES     = 0x70;
constexpr uint32_t OBJECT_HD_MATERIALS  = 0xB0;
constexpr uint32_t ITEM_ROT_Z           = 0x68;
constexpr uint32_t INFO_HEAD_Y          = 0x100;
constexpr uint32_t INFO_LEFT_FLASH      = 0x124;
constexpr int      ANIM_STOP            = 11;
constexpr int      ANIM_FALL_FORWARD    = 34;
constexpr int      ST_FORWARD_JUMP      = 3;
constexpr int      RIDER_SCRATCH_ANIM   = 1408;
constexpr int      LARA_SCRATCH_ANIM    = 1409;
constexpr int      kMaxDebris           = 12;
constexpr int      kMaxPromotedAi       = 5;
constexpr int      kMaxLiveParticles    = 256;
constexpr int      kMaxLiveSkids        = 192;
constexpr int      kTrailMaxAgeTicks    = 300; // 10 s

using DrawFn       = void(__fastcall*)(uint8_t*);
using ExplodeFn    = int(__fastcall*)(int16_t, uint32_t, int16_t);
using NewRoomFn    = void(__fastcall*)(int16_t, int16_t);
using KillFxFn     = void(__fastcall*)(int16_t);
using UpdateRoomFn = void(__fastcall*)(uint8_t*, int);
using GetGameFn    = int(__fastcall*)();
using SoundFxFn    = void(__fastcall*)(int, const int32_t*, int);

// RAII guard preserving engine globals written by GetHeight / ClipTarget probes (Finding 7).
struct ProbeGuard {
    int32_t  height_type   = 0;
    void*    trigger_index = nullptr;
    bool     active        = false;
    ProbeGuard() {
        if (g_base) {
            height_type   = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
            trigger_index = *reinterpret_cast<void**>(g_base + tr1::RVA_TRIGGER_INDEX);
            active = true;
        }
    }
    ~ProbeGuard() {
        if (active && g_base) {
            *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE)   = height_type;
            *reinterpret_cast<void**>(g_base + tr1::RVA_TRIGGER_INDEX)   = trigger_index;
        }
    }
    ProbeGuard(const ProbeGuard&) = delete;
    ProbeGuard& operator=(const ProbeGuard&) = delete;
};

template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }

uint8_t* items_base()   { return global<uint8_t*>(tr1::RVA_ITEMS_PTR); }
uint8_t* effects_base() { return global<uint8_t*>(tr1::RVA_EFFECTS_PTR); }
uint8_t* item_at(int i) { return items_base() + static_cast<size_t>(i) * tr1::ITEM_STRIDE; }
uint8_t* object_at(int oid) { return g_base + tr1::RVA_OBJECTS + static_cast<size_t>(oid) * tr1::OBJECT_STRIDE; }
uint8_t* anim_at(int a) { return global<uint8_t*>(tr1::RVA_ANIMS_PTR) + static_cast<size_t>(a) * tr1::ANIM_STRIDE; }
int16_t  first_frame(int a) { return at<int16_t>(anim_at(a), tr1::ANIM_FIRST_FRAME); }
int32_t  whole(float x) { return static_cast<int32_t>(std::lround(x)); }
int16_t  ang_units(float rad) { return static_cast<int16_t>(static_cast<int>(std::lround(rad * 32768.0f / kPi))); }
float    ang_rad(int16_t u) { return static_cast<float>(u) * (kPi / 32768.0f); }
float    clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

template <size_t N>
void copy_cstr(char (&dst)[N], const char* src) {
    if (!src) { dst[0] = '\0'; return; }
    size_t n = std::strlen(src);
    if (n >= N) n = N - 1;
    if (n > 0) std::memcpy(dst, src, n);
    dst[n] = '\0';
}

bool is_active_tr1_gameplay() {
    if (!g_base || demo_running()) return false;
    uint8_t* iface = global<uint8_t*>(tr1::RVA_IFACE_PTR);
    if (!iface) return false;
    auto fn = at<GetGameFn>(iface, IFACE_CB_GET_GAME);
    if (fn && fn() != 0) return false; // TR2/TR3 pass straight through
    return true;
}

bool valid_room_index(int room) {
    if (!g_base || room < 0) return false;
    const int n = global<int16_t>(tr1::RVA_ROOM_COUNT);
    return n > 0 && n <= tr1::MAX_ROOMS_SANITY && room < n;
}

bool is_hd_graphics() {
    uint8_t* iface = global<uint8_t*>(tr1::RVA_IFACE_PTR);
    const bool raw=iface && (iface[tr1::IFACE_FLAGS]&tr1::IFACE_NEW_GFX);
    return stable::home_hd().resolve(global<int32_t>(tr1::RVA_LEVEL_NUMBER)==0,raw);
}

bool is_modern_controls() {
    uint8_t* iface = global<uint8_t*>(tr1::RVA_IFACE_PTR);
    return iface && ((iface[tr1::IFACE_FLAGS] & 2) != 0) && at<int32_t>(iface, tr1::IFACE_SCHEME) != 3;
}

bool street_carrier_occupied(int native_item, void*) {
    if (!street::state().ready) return false;
    return street::owned(native_item) || street::occupant(native_item) >= 0;
}

// ---------------------------------------------------------------------------
// Configuration (compiled-in defaults; optional [vehicles] INI overrides)
// ---------------------------------------------------------------------------
struct Config {
    bool    enabled        = true;
    bool    pop_enabled    = true;
    bool    camera_fov     = true;
    bool    camera_shake   = true;
    bool    skid_marks     = true;
    bool    ride_log       = false;
    float   engine_volume  = 0.85f;
    int     max_hd_cars    = kDefaultMaxHdCars;
};
Config g_cfg;

// ---------------------------------------------------------------------------
// Runtime State
// ---------------------------------------------------------------------------
struct DebrisItem {
    bool          active = false;
    int16_t       fx_idx = -1;
    int16_t       frame  = 0;
    VehicleHandle owner{};
    int           ticks  = 0;
    int16_t       spin_x = 0;
    int16_t       spin_z = 0;
    bool          resting = false;
};

struct LiveParticle {
    float        x = 0, y = 0, z = 0;
    float        vx = 0, vy = 0, vz = 0;
    float        size = 64.0f, grow = 2.0f;
    float        r = 1, g = 1, b = 1, a = 1;
    float        rot = 0, rot_vel = 0;
    int          life = 0, max_life = 30;
    FxSpriteKind kind = FxSpriteKind::Smoke;
};

enum class RidePhase : uint8_t {
    Idle = 0,
    Approaching,
    TheftWait,
    Entering,
    Driving,
    Exiting,
    Bailing
};

enum class HeadlightMode : uint8_t { Auto = 0, Low, High, Off };

struct BailState {
    bool         active = false;
    int          ticks  = 0;
    int          phase  = 0; // 0 dive/roll, 1 ragdoll, 2 get_up
    float        x = 0, y = 0, z = 0;
    float        vx = 0, vz = 0, yaw = 0;
    float        launch_speed = 0;
    int          side = 1;
    bool         use_ragdoll = false;
    bool         struck = false;    // thrown by something, not out of something
    bool         dead = false;      // and never gets up by herself
    float        drop = 0;
    street::Body body{};
    street::Frame stand{};
    bool         have_stand = false;
};

struct LegacyBridge {
    bool  bike_riding = false;
    int   bike_item   = kResidentBikeItem;
    float bike_x = 0, bike_y = 0, bike_z = 0, bike_yaw = 0, bike_speed = 0;
    bool  bike_ground = true;

    bool  cycle_riding = false;
    int   cycle_item   = kResidentCycleItem;
    float cycle_x = 0, cycle_y = 0, cycle_z = 0, cycle_yaw = 0, cycle_speed = 0;
    bool  cycle_ground = true;
};

// Garage / Coachworks overlay panel state (layered GDI window on UI thread / tick)
struct GarageUiState {
    bool      open = false;
    bool      is_coachworks = false;
    int       bay = -1;
    int       cursor = 0;
    VehicleHandle target{};
    keys::Presses keys;
    wchar_t   notice[128] = {};
    int       notice_ticks = 0;
};

struct ActivityHudState {
    // What came of the last run, for a few seconds: its line and its medal (0: out of time).
    wchar_t   result[160] = {};
    int       result_medal = 0, result_ticks = 0;
};

struct NativeRepairEntry {
    bool          active          = false;
    int           native_item     = -1;
    VehicleHandle expected_handle{};
    int           level           = -1;
    uint32_t      level_gen       = 0u;
    uintptr_t     items_ptr       = 0u;
};

struct LegacyNativePoseSnap {
    bool    valid   = false;
    int     item    = -1;
    int32_t x       = 0;
    int32_t y       = 0;
    int32_t z       = 0;
    int16_t yaw_raw = 0;
    int16_t room = -1;
};

struct RuntimeState {
    bool               initialized = false;
    bool               anim_hooks_installed = false;
    bool               ready = false;
    int                level = -1;
    int                bike_anim_base = -1;
    uint32_t           tick = 0;
    ULONGLONG          last_reload_scan_ms = 0;
    uint64_t           def_dir_stamp = 0;
    uint64_t           render_seq = 1;
    uint32_t           rng = 0x51A7E29Du;

    veh::DefBank       defs{};
    veh::GarageData    garage{};
    veh::TheftState    theft{};
    veh::ActivityState activity{};
    VehicleHandle      activity_veh{};
    veh::EventQueue    events{};
    // Lifetime order: defs, garage, and pop_backend outlive reg_owner, which outlives pop_coord.
#if TRMOD_ENABLE_POPULATION_BRIDGE
    scale::PopulationItemReservationBackend pop_backend{};
#endif
    VehicleRegistryOwner reg_owner{};
#if TRMOD_ENABLE_POPULATION_BRIDGE
    std::unique_ptr<scale::PopulationVehicleCoordinator> pop_coord;
    NativeRepairEntry  pop_native_repairs[kMaxInstances]{};
    bool               pop_native_repair_pending = false;
    bool               pop_active = false;
    bool               pop_inited_mgr = false;
    uint64_t           pop_tick_num = 0;
#endif
    int                loaded_level = -1;
    uint32_t           loaded_level_gen = 0u;
    uintptr_t          loaded_items_ptr = 0u;
    uintptr_t          loaded_rooms_ptr = 0u;
    uintptr_t          loaded_lara_ptr = 0u;
    bool               pop_disabled_for_level = false;
    bool               pop_fail_safe_logged = false;
    int                pop_disabled_level = -1;
    uint32_t           pop_disabled_gen = 0u;
    uintptr_t          pop_disabled_items_ptr = 0u;
    char               pop_stop_reason[96] = {};
    bool               pop_start_logged = false;
    bool               staged_table_wait_logged = false;
    bool               level_exited = true;
    bool               shut_down = false;
    bool               garage_save_dirty = false;
    int                bay_retry_cd = 0;
    ReloadDetector     reload_det{};
    Veh2Trailer        veh2{};
    SrfMap             srf{};
    LegacyBridge       legacy{};
    LegacyNativePoseSnap legacy_bike_native{};
    LegacyNativePoseSnap legacy_cycle_native{};

    bool               slot_valid[veh::kMaxObjectId + 1] = {};
    Veh2Entry          slot_veh2[veh::kMaxObjectId + 1]{};
    bool               slot_has_veh2[veh::kMaxObjectId + 1] = {};
    DrawFn             orig_draw[veh::kMaxObjectId + 1] = {};

    // Active player session
    RidePhase          phase = RidePhase::Idle;
    VehicleHandle      player_veh{};
    int                phase_ticks = 0;
    int                look_back = 0;          // how far she is in the clip in which she reverses
    int                theft_enter_ticks = 0;
    int                exchange_side = 0;
    motionkit::RoadGrade road{};
    int displaced = -1;
    bool forced_exit = false;
    float pull_progress = 0;
    int                enter_side = 1;
    float              enter_start_x = 0.0f, enter_start_z = 0.0f, enter_start_yaw = 0.0f;
    float              enter_blend_x = 0.0f, enter_blend_z = 0.0f;
    motionkit::MotionMatch<LaraRiderFrame> entry_match{};
    float              approach_x = 0.0f, approach_z = 0.0f, approach_yaw = 0.0f, walk_phase = 0.0f;
    float              corner[2][2] = {};    // the car's corners she goes round on her way to the door, in its own x and z
    int                corners = 0, corner_at = 0, approach_limit = 16;
    int                drive_log_ticks = 0;
    int                ride_seq_ticks = 0;
    bool               log_exit_done = false;
    VehicleHandle      last_exited_veh{};
    unsigned           prev_lara_draw_calls = 0;
    bool               want_stop_exit = false;
    int                action_tap_timer = 0;
    int                reboard_wait = 0;     // after getting out: E does not put her straight back in
    bool               prev_action_key = false;
    bool               prev_roll_key = false;
    bool               prev_light_key = false;
    bool               prev_g_key = false;
    HeadlightMode      light_mode = HeadlightMode::Auto;
    bool               chase_cam_on = false;
    bool               cam_recenter_blend = false;
    float              cam_dist_cur = 1536.0f;
    int16_t            mouse_yaw = 0;
    int                mouse_still = 0;
    BailState          bail{};

    // Staged GYM.MOT pose for Lara (applied in post_tick via home_draw::stage after home_motion::tick)
    street::Frame      pending_lara_frame{};
    bool               has_pending_lara_frame = false;

    // Kimodo / animtool named car clips (car.<model>.<enter|drive|exit>.<left|right>) + door events
    CarClipBank        car_clips{};
    LaraRiderFrame     last_drive_frame{};
    bool               has_last_drive_frame = false;
    bool               last_pose_from_clip = false;

    // Debris & VFX pools
    DebrisItem         debris[kMaxDebris]{};
    LiveParticle       particles[kMaxLiveParticles]{};
    int                particle_count = 0;
    FxSkidQuad         skids[kMaxLiveSkids]{};
    int                skid_head = 0;
    int                skid_count = 0;
    int                rare_spawn_cd = 180;
    RareSpawnCooldownTable rare_cd{};

    // Garage UI & Activity HUD
    GarageUiState      ui{};
    ActivityHudState   act_hud{};

    // Scratch pose cache for draw hooks
    VehiclePoseCache   pose_cache{};
};

RuntimeState g_rt;

int current_world_ticks() {
    const int ct = daylight::clock_ticks().load(std::memory_order_relaxed);
    return (ct > 0) ? ct : static_cast<int>(g_rt.tick);
}

// Forward declarations for hot-reload, collision pose sync, and fail-safe teardown
void install_draw_wrapper(int obj_id);
void sync_instance_pose_to_pop(const VehicleInstance& inst);
void fail_safe_disable_population_for_level(const char* reason,
                                            int cur_level, uint32_t cur_gen, uintptr_t cur_items);

bool probe_basic_slot_seh(int object_id) {
    __try {
        uint8_t* o = object_at(object_id);
        const bool loaded = (at<uint16_t>(o, tr1::OBJECT_FLAGS) & 1) != 0;
        const int nm = at<int16_t>(o, tr1::OBJECT_NMESHES);
        return loaded && nm >= 1 && nm <= veh::kMaxBones;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint32_t next_rng() {
    g_rt.rng = g_rt.rng * 1664525u + 1013904223u;
    return g_rt.rng;
}

float frand01() { return static_cast<float>((next_rng() >> 8) & 0xFFFFFFu) / 16777216.0f; }

// ---------------------------------------------------------------------------
// File loading & .vehicle hot-reload
// ---------------------------------------------------------------------------
bool read_whole_file(const wchar_t* path, std::string& out) {
    out.clear();
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;
    std::fseek(f, 0, SEEK_END);
    const long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 4 * 1024 * 1024) { std::fclose(f); return false; }
    out.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        const size_t got = std::fread(&out[0], 1, static_cast<size_t>(sz), f);
        out.resize(got);
    }
    std::fclose(f);
    return true;
}

void load_car_clips() {
    g_rt.car_clips.clear();
    const wchar_t* dirs[2] = {L"DATA", L"trr_vehicles"};
    wchar_t loaded_from[MAX_PATH] = {};
    bool loaded_mot = false;

    for (int d = 0; d < 2; ++d) {
        wchar_t mot_path[MAX_PATH];
        swprintf_s(mot_path, L"%ls\\%ls\\car_clips.mot", module_dir(), dirs[d]);
        std::string mot_bytes;
        if (read_whole_file(mot_path, mot_bytes) && !mot_bytes.empty()) {
            if (g_rt.car_clips.load_mot_bytes(reinterpret_cast<const uint8_t*>(mot_bytes.data()), mot_bytes.size())) {
                loaded_mot = true;
                swprintf_s(loaded_from, L"%ls\\car_clips.mot", dirs[d]);
                // Try companion motions.json then clip_events.json in the same folder first
                const wchar_t* ev_names[2] = {L"car_clips.motions.json", L"clip_events.json"};
                for (int e = 0; e < 2; ++e) {
                    wchar_t ev_path[MAX_PATH];
                    swprintf_s(ev_path, L"%ls\\%ls\\%ls", module_dir(), dirs[d], ev_names[e]);
                    std::string ev_txt;
                    if (read_whole_file(ev_path, ev_txt) && !ev_txt.empty()) {
                        if (g_rt.car_clips.load_events_json(ev_txt.data(), ev_txt.size())) break;
                    }
                }
                break;
            }
        }
    }

    // Fallback: import any `car.*` rig-0 15-joint clips already merged into DATA\GYM.MOT
    if (!loaded_mot) {
        for (const auto& kv : poses::bank().clips) {
            if (kv.first.compare(0, 4, "car.") != 0) continue;
            auto it = kv.second.find(0);
            if (it == kv.second.end() || it->second.frames.empty()) continue;
            const auto& c = it->second;
            if (c.frames.front().n != 15) continue;
            std::vector<LaraRiderFrame> tmp(c.frames.size());
            bool all15 = true;
            for (size_t i = 0; i < c.frames.size(); ++i) {
                if (c.frames[i].n != 15) { all15 = false; break; }
                std::memcpy(&tmp[i], &c.frames[i], sizeof(LaraRiderFrame));
            }
            if (all15 && g_rt.car_clips.insert_clip(kv.first.c_str(), c.contact, c.loop,
                                                    tmp.data(), static_cast<int>(tmp.size()))) {
                loaded_mot = true;
                swprintf_s(loaded_from, L"DATA\\GYM.MOT");
            }
        }
        if (loaded_mot) {
            const wchar_t* ev_paths[4] = {
                L"DATA\\car_clips.motions.json", L"DATA\\clip_events.json",
                L"trr_vehicles\\car_clips.motions.json", L"trr_vehicles\\clip_events.json"
            };
            for (const wchar_t* rel : ev_paths) {
                wchar_t p[MAX_PATH];
                swprintf_s(p, L"%ls\\%ls", module_dir(), rel);
                std::string ev_txt;
                if (read_whole_file(p, ev_txt) && !ev_txt.empty()) {
                    if (g_rt.car_clips.load_events_json(ev_txt.data(), ev_txt.size())) break;
                }
            }
        }
    }

    if (loaded_mot && !g_rt.car_clips.empty()) {
        log("vehicles: loaded %zu Kimodo car clips (%zu door event tracks) from %ls",
            g_rt.car_clips.clip_count(), g_rt.car_clips.event_track_count(), loaded_from);
    } else {
        log("vehicles: no car_clips.mot found in DATA\\ or trr_vehicles\\ (using procedural rider fallback)");
    }
}

uint64_t scan_vehicle_dir_stamp(const wchar_t* dir) {
    wchar_t pat[MAX_PATH];
    swprintf_s(pat, L"%ls\\*.vehicle", dir);
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0ull;
    uint64_t stamp = 14695981039346656037ull;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        stamp ^= fd.ftLastWriteTime.dwLowDateTime;
        stamp *= 1099511628211ull;
        stamp ^= fd.ftLastWriteTime.dwHighDateTime;
        stamp *= 1099511628211ull;
        stamp ^= fd.nFileSizeLow;
        stamp *= 1099511628211ull;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return stamp;
}

// whole: only if nothing had to be left out (a file changed under a running game: then what is there stays).
bool load_def_bank_from_dir(const wchar_t* dir, veh::DefBank& out_bank, bool whole = false) {
    out_bank = veh::DefBank{};
    wchar_t pat[MAX_PATH];
    swprintf_s(pat, L"%ls\\*.vehicle", dir);
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;

    std::vector<std::wstring> files;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        files.push_back(fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);

    std::sort(files.begin(), files.end(), [](const std::wstring& a, const std::wstring& b) {
        return _wcsicmp(a.c_str(), b.c_str()) < 0;
    });

    // Base pass (non-locale .vehicle files)
    std::vector<veh::VehicleFile> texts;
    for (const auto& fn : files) {
        char utf8_name[MAX_PATH] = {};
        WideCharToMultiByte(CP_UTF8, 0, fn.c_str(), -1, utf8_name, MAX_PATH, nullptr, nullptr);
        if (veh::is_locale_vehicle_filename(utf8_name)) continue;
        wchar_t full[MAX_PATH];
        swprintf_s(full, L"%ls\\%ls", dir, fn.c_str());
        std::string text;
        if (read_whole_file(full, text)) texts.push_back({utf8_name, std::move(text)});
        else log("vehicles: %s cannot be read, it is left out", utf8_name);
    }
    const veh::VehicleFiles loaded = veh::load_vehicle_files(std::move(texts), out_bank);
    for (const auto& p : out_bank.problems) log("%s", p.c_str());
    if (!loaded.whole) log("vehicles: %zu definitions are good, the ones named above are left out", out_bank.defs.size());
    if (whole && !loaded.whole) return false;
    // One factor for whatever has wheels (pace.h), the ones somebody has added himself too.
    speeds::choose(static_cast<float>(cfg_int(L"vehicles", L"vehicle_speed", 100)));
    for (auto& d : out_bank.defs) {
        speeds::quicken(d);
        if (!std::strcmp(d.id, "km_tourer") && d.engine.timbre != veh::Timbre::OldSix) {        // a kingsmere.vehicle from before she had a voice (old_six.h)
            d.engine.timbre = veh::Timbre::OldSix;
            d.engine.horn = veh::HornKind::Bulb;
            d.engine.gears = 4; d.engine.idle_rpm = 600; d.engine.redline_rpm = 4200; d.engine.turbo = d.engine.backfire = 0;
        }
    }

    // Optional locale overlay pass (e.g. *.ko.vehicle)
    wchar_t lang[16] = L"";
    cfg_str(L"quests", L"language", L"", lang, 16);
    if (lang[0]) {
        wchar_t suffix[32];
        swprintf_s(suffix, L".%ls.vehicle", lang);
        const size_t slen = wcslen(suffix);
        for (const auto& fn : files) {
            if (fn.size() <= slen) continue;
            if (_wcsicmp(fn.c_str() + fn.size() - slen, suffix) != 0) continue;
            char utf8_name[MAX_PATH] = {};
            WideCharToMultiByte(CP_UTF8, 0, fn.c_str(), -1, utf8_name, MAX_PATH, nullptr, nullptr);
            wchar_t full[MAX_PATH];
            swprintf_s(full, L"%ls\\%ls", dir, fn.c_str());
            std::string text;
            if (read_whole_file(full, text)) {
                veh::apply_vehicle_locale(utf8_name, text, out_bank);
            }
        }
    }

    return !out_bank.defs.empty();
}

void maybe_hot_reload_defs() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_rt.last_reload_scan_ms < 2000) return;
    g_rt.last_reload_scan_ms = now;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord && g_rt.pop_coord->needs_recovery()) return;
#endif

    wchar_t dir[MAX_PATH];
    swprintf_s(dir, L"%ls\\trr_vehicles", module_dir());
    const uint64_t stamp = scan_vehicle_dir_stamp(dir);
    if (!stamp || stamp == g_rt.def_dir_stamp) return;
    g_rt.def_dir_stamp = stamp;

    veh::DefBank candidate;
    if (load_def_bank_from_dir(dir, candidate, true)) {
        // Validate candidate definitions preserve object_id and rarity/role compatibility for
        // every live instance before swapping g_rt.defs.
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            const VehicleInstance* inst = g_rt.reg_owner.slot(i);
            if (!inst || !inst->active) continue;
            const veh::VehicleDef* od = g_rt.defs.find(inst->def_id);
            const veh::VehicleDef* nd = candidate.find(inst->def_id);
            if (!nd || nd->object_id != inst->object_id || (od && nd->rarity != od->rarity)) {
                log("vehicles: hot-reload rejected (live inst=%u def=%s incompatible)", inst->handle.id, inst->def_id);
                return;
            }
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (g_rt.pop_active && g_rt.pop_coord && !inst->suspended) {
                const scale::EntityId eid =
                    scale::population_manager().find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
                if (const scale::WorldActor* a = (eid != scale::INVALID_ID)
                        ? scale::population_manager().find_actor(eid) : nullptr) {
                    if (!scale::ScopedVehicleRegistryBinding::is_role_compatible(inst->role, a->vehicle_role, nd)) {
                        log("vehicles: hot-reload rejected (live inst=%u role incompatible)", inst->handle.id);
                        return;
                    }
                }
            }
#endif
        }
        g_rt.defs = std::move(candidate);
        g_rt.reg_owner.set_def_bank(&g_rt.defs);
        // Probe and hook any newly added data-only object_id slots live!
        if (g_rt.ready && g_rt.level == 0) {
            for (const auto& def : g_rt.defs.defs) {
                if (def.object_id < 0 || def.object_id > veh::kMaxObjectId) continue;
                if (g_rt.slot_valid[def.object_id]) continue;
                if (probe_basic_slot_seh(def.object_id)) {
                    g_rt.slot_valid[def.object_id] = true;
                    install_draw_wrapper(def.object_id);
                }
            }
        }
        log("vehicles: hot-reloaded %zu definitions from %ls", g_rt.defs.defs.size(), dir);
    } else {
        log("vehicles: hot-reload rejected; keeping previous %zu definitions", g_rt.defs.defs.size());
    }
}

bool test_garage_override() {
    return cfg_testing() && !account::workshop().overridePath.empty();
}

// JOY account: the account carries the whole new garage until VEH1 catches up.
bool keep_work(veh::GarageData& g,int change){
    auto& s=account::store();
    if(!account::workshop().write(s,g,change)){account::trouble();return false;}
    if(change)account::changed(change>0?change:0);
    if(!s.book.garage.empty())account::trouble();
    return true;
}
bool save_garage() {
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_native_repair_pending ||
        (g_rt.pop_active && g_rt.pop_coord && g_rt.pop_coord->needs_recovery())) {
        return false;
    }
#endif
    const bool ok = keep_work(g_rt.garage,0);
    g_rt.garage_save_dirty = !ok;
    return ok;
}

// ---------------------------------------------------------------------------
// Particle & skid emitters (batched for VehicleFxPass)
// ---------------------------------------------------------------------------
void emit_particle(FxSpriteKind kind, float x, float y, float z,
                   float vx, float vy, float vz,
                   float size, float grow, float r, float g, float b, float a, int max_life) {
    int slot = g_rt.particle_count;
    if (slot >= kMaxLiveParticles) {
        // Evict oldest low-priority smoke/dust first
        slot = 0;
        for (int i = 1; i < kMaxLiveParticles; ++i) {
            if (g_rt.particles[i].life > g_rt.particles[slot].life) slot = i;
        }
    } else {
        ++g_rt.particle_count;
    }
    LiveParticle& p = g_rt.particles[slot];
    p.x = x; p.y = y; p.z = z;
    p.vx = vx; p.vy = vy; p.vz = vz;
    p.size = size; p.grow = grow;
    p.r = r; p.g = g; p.b = b; p.a = a;
    p.rot = frand01() * 6.2831853f;
    p.rot_vel = (frand01() - 0.5f) * 0.14f;
    p.life = 0;
    p.max_life = (max_life > 1) ? max_life : 1;
    p.kind = kind;
}

void emit_skid(float x0, float y0, float z0, float x1, float y1, float z1,
               float half_width, float alpha, uint8_t surface) {
    if (!g_cfg.skid_marks) return;
    const float dx = x1 - x0, dz = z1 - z0;
    const float len = std::hypot(dx, dz);
    if (len < 4.0f || len > 512.0f) return;
    FxSkidQuad& q = g_rt.skids[g_rt.skid_head];
    q.x0 = x0; q.y0 = y0 - 4.0f; q.z0 = z0;
    q.x1 = x1; q.y1 = y1 - 4.0f; q.z1 = z1;
    q.nx = -dz / len;
    q.nz = dx / len;
    q.half_width = half_width;
    q.alpha = clampf(alpha, 0.05f, 0.85f);
    q.surface = surface;
    g_rt.skid_head = (g_rt.skid_head + 1) % kMaxLiveSkids;
    if (g_rt.skid_count < kMaxLiveSkids) ++g_rt.skid_count;
}

void step_particles() {
    int w = 0;
    for (int i = 0; i < g_rt.particle_count; ++i) {
        LiveParticle& p = g_rt.particles[i];
        ++p.life;
        if (p.life >= p.max_life) continue;
        p.x += p.vx;
        p.y += p.vy;
        p.z += p.vz;
        if (p.kind == FxSpriteKind::Spark) {
            p.vy += 4.0f; // gravity (+Y down)
            p.vx *= 0.94f; p.vz *= 0.94f;
        } else if (p.kind == FxSpriteKind::Smoke || p.kind == FxSpriteKind::Steam || p.kind == FxSpriteKind::Flame) {
            p.vx *= 0.95f; p.vz *= 0.95f;
            p.vy -= 0.4f; // buoyancy (-Y up)
        } else {
            p.vx *= 0.92f; p.vz *= 0.92f;
        }
        p.size += p.grow;
        p.rot += p.rot_vel;
        if (w != i) g_rt.particles[w] = p;
        ++w;
    }
    g_rt.particle_count = w;
}

// ---------------------------------------------------------------------------
// WorldQuery adapter: CPU SRF1 + weather::effective + water + statics + vehicle-to-vehicle solid
// ---------------------------------------------------------------------------
constexpr uint16_t kRoomUnderwater = 1u;
constexpr uint32_t kInForward      = 0x0001u;
constexpr uint32_t kInBack         = 0x0002u;
constexpr uint32_t kInLeft         = 0x0404u;
constexpr uint32_t kInRight        = 0x0808u;
constexpr uint32_t kInRoll         = 0x0100u;

// JOY grid. The saved level's surface bank stops at the old edge.
veh::Surface road_surface(int room,float x,float z,veh::Surface fallback) {
    if ((room==253 || room==179) && (z>=1000*1024 || x>=332*1024)) {
        const int s=city::lies(x,z);
        if (s>=0 && (s&7)<=6) return veh::Surface(s&7);
    }
    return g_rt.srf.sample(room,x,z,fallback);
}
int world_ceiling(void* f, int x, int y, int z) {
    if (!f || !g_base) return tr1::NO_HEIGHT;
    return reinterpret_cast<int(__fastcall*)(void*, int, int, int)>(g_base + tr1::RVA_GET_CEILING)(f, x, y, z);
}

class Tr1VehicleWorld final : public veh::WorldQuery {
public:
    Tr1VehicleWorld(int16_t start_room, float cx, float cy, float cz,
                    VehicleHandle self, int self_item, float self_hw, float self_len)
        : gw_(valid_room_index(start_room) ? start_room : 0, cx, cy, cz, 860),
          start_room_(valid_room_index(start_room) ? start_room : 0),
          self_(self), self_item_(self_item), self_hw_(self_hw), self_len_(self_len) {}

    veh::GroundSample at(float x, float y, float z) override {
        veh::GroundSample out{};
        if (!valid_room_index(start_room_)) {
            out.wall = true;
            out.floor = y;
            return out;
        }
        int16_t room = start_room_;
        const int ix = whole(x), iy = whole(y), iz = whole(z);
        const int py = iy - 400; // match GameWorld::at probe offset
        void* floor_sec = GameWorld::sector(ix, py, iz, &room);
        if (!floor_sec || !valid_room_index(room)) {
            out.wall = true;
            out.floor = y;
            out.barrier_water = true;
            return out;
        }
        const int h = GameWorld::height(floor_sec, ix, py, iz);
        out.steep = (global<int32_t>(tr1::RVA_HEIGHT_TYPE) == 2);
        const int c = world_ceiling(floor_sec, ix, py, iz);
        if (h == tr1::NO_HEIGHT) {
            out.wall = true;
            out.floor = y;
            out.barrier_water = true;
            return out;
        }
        out.floor = static_cast<float>(h);
        out.ceiling = (c == tr1::NO_HEIGHT) ? -32000.0f : static_cast<float>(c);

        // Check swimmable underwater room (ROOM_FLAGS & 1) at floor level (matching GameWorld::at).
        // For open-sky pools (e.g. room 22 -> water room 51), world_ceiling() walks up into the sky (NO_HEIGHT),
        // so compute water depth from the air/above room's sector floor (exact water surface Y) when available.
        int16_t r_floor = room;
        GameWorld::sector(ix, h - 8, iz, &r_floor);
        uint8_t* rooms = tr1::rooms();
        if (rooms && valid_room_index(r_floor)) {
            const uint8_t* rf_ptr = rooms + static_cast<size_t>(r_floor) * tr1::ROOM_STRIDE;
            const uint16_t rflags = *reinterpret_cast<const uint16_t*>(rf_ptr + tr1::ROOM_FLAGS);
            if (rflags & kRoomUnderwater) {
                int water_surface_y = (c != tr1::NO_HEIGHT) ? c : tr1::NO_HEIGHT;
                auto room_sector_floor_y = [&](int r_id, int& out_fy) -> bool {
                    if (!valid_room_index(r_id)) return false;
                    const uint8_t* rp = rooms + static_cast<size_t>(r_id) * tr1::ROOM_STRIDE;
                    const uint8_t* secs = *reinterpret_cast<uint8_t* const*>(rp + tr1::ROOM_SECTORS);
                    const int32_t rx = *reinterpret_cast<const int32_t*>(rp + tr1::ROOM_X);
                    const int32_t rz = *reinterpret_cast<const int32_t*>(rp + tr1::ROOM_Z);
                    const int16_t nx = *reinterpret_cast<const int16_t*>(rp + tr1::ROOM_NX);
                    const int16_t nz = *reinterpret_cast<const int16_t*>(rp + tr1::ROOM_NZ);
                    if (!secs || nx <= 0 || nz <= 0) return false;
                    const int xi = (ix - rx) >> 10;
                    const int zi = (iz - rz) >> 10;
                    if (xi < 0 || xi >= nx || zi < 0 || zi >= nz) return false;
                    const uint8_t* sp = secs + (static_cast<size_t>(zi) + static_cast<size_t>(xi) * nz) * tr1::SECTOR_STRIDE;
                    const int8_t fl = *reinterpret_cast<const int8_t*>(sp + tr1::SECTOR_FLOOR);
                    if (fl == tr1::SECTOR_WALL) return false;
                    out_fy = static_cast<int>(fl) * 256;
                    return true;
                };
                if (room != r_floor) {
                    int surf_y = 0;
                    if (room_sector_floor_y(room, surf_y)) water_surface_y = surf_y;
                } else {
                    const uint8_t* secs = *reinterpret_cast<uint8_t* const*>(rf_ptr + tr1::ROOM_SECTORS);
                    const int32_t rx = *reinterpret_cast<const int32_t*>(rf_ptr + tr1::ROOM_X);
                    const int32_t rz = *reinterpret_cast<const int32_t*>(rf_ptr + tr1::ROOM_Z);
                    const int16_t nx = *reinterpret_cast<const int16_t*>(rf_ptr + tr1::ROOM_NX);
                    const int16_t nz = *reinterpret_cast<const int16_t*>(rf_ptr + tr1::ROOM_NZ);
                    const int xi = (ix - rx) >> 10;
                    const int zi = (iz - rz) >> 10;
                    if (secs && xi >= 0 && xi < nx && zi >= 0 && zi < nz) {
                        const uint8_t* sp = secs + (static_cast<size_t>(zi) + static_cast<size_t>(xi) * nz) * tr1::SECTOR_STRIDE;
                        const uint8_t sky_r = sp[tr1::SECTOR_SKY];
                        int surf_y = 0;
                        if (sky_r != 255u && room_sector_floor_y(static_cast<int>(sky_r), surf_y)) {
                            water_surface_y = surf_y;
                        }
                    }
                }
                if (water_surface_y != tr1::NO_HEIGHT && (h - water_surface_y) >= 512) {
                    out.swimmable_water = true;
                } else {
                    out.barrier_water = true;
                }
            }
        }

        // CPU Surface lookup from DATA\GYM.SRF + live borough weather::effective() + snow_cover()
        const weather::Fall fall = weather::effective(current_world_ticks());
        const float snow_cov = weather::snow_cover();
        out.wet = fall.wet;
        out.snow = snow_cov;
        if (out.swimmable_water) {
            out.surface = veh::Surface::Water;
        } else if (snow_cov > 0.35f) {
            out.surface = veh::Surface::Snow;
        } else {
            veh::Surface s = road_surface(valid_room_index(r_floor) ? r_floor : room, x, z, veh::Surface::Asphalt);
            // Dry playable coastal shore/cove beach cells (not ROOM_FLAGS underwater) act as coastal beach sand.
            if (s == veh::Surface::Water && !out.barrier_water) {
                s = veh::Surface::Sand;
            }
            out.surface = s;
        }
        return out;
    }

    bool solid(float x, float y, float z, float* dx, float* dz,
               int* hit_instance, veh::Vec3* normal, float* other_mass) override {
        if (dx) *dx = 0.0f;
        if (dz) *dz = 0.0f;
        if (hit_instance) *hit_instance = -1;
        if (normal) *normal = {0.0f, 0.0f, 0.0f};
        if (other_mass) *other_mass = 0.0f;

        auto clamp_push = [](float& px, float& pz) {
            constexpr float kMaxPush = 96.0f;
            const float len = std::hypot(px, pz);
            if (len > kMaxPush) {
                const float sc = kMaxPush / len;
                px *= sc;
                pz *= sc;
            }
        };

        // 1. Check live vehicles in VehicleRegistry (dynamic mass collision; veh::step already probes outer hull)
        const veh::DefBank* bank = g_rt.reg_owner.def_bank();
        if (bank) {
            for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
                const VehicleInstance* other = g_rt.reg_owner.slot(i);
                if (!other || !other->active || other->suspended) continue;
                if (other->handle == self_) continue;
                if (std::fabs(other->sim.y - y) > 520.0f) continue;
                const veh::VehicleDef* odef = bank->find(other->def_id);
                if (!odef) continue;

                const float c = std::cos(other->sim.yaw);
                const float s = std::sin(other->sim.yaw);
                const float rx = x - other->sim.x;
                const float rz = z - other->sim.z;
                const float lx = rx * c - rz * s;
                const float lz = rx * s + rz * c;
                const float hw = odef->body.half_width + 12.0f;
                const float lf = odef->body.front + 12.0f;
                const float lr = odef->body.rear + 12.0f;
                if (std::fabs(lx) < hw && lz > -lr && lz < lf) {
                    const float pen_x = hw - std::fabs(lx);
                    const float pen_f = lf - lz;
                    const float pen_r = lz + lr;
                    float nlx = 0.0f, nlz = 0.0f, pen = 0.0f;
                    if (pen_x <= pen_f && pen_x <= pen_r) {
                        nlx = (lx >= 0.0f) ? 1.0f : -1.0f;
                        pen = pen_x;
                    } else if (pen_f <= pen_r) {
                        nlz = 1.0f;
                        pen = pen_f;
                    } else {
                        nlz = -1.0f;
                        pen = pen_r;
                    }
                    float wnx = nlx * c + nlz * s;
                    float wnz = -nlx * s + nlz * c;
                    float pdx = wnx * pen;
                    float pdz = wnz * pen;
                    clamp_push(pdx, pdz);
                    if (dx) *dx = pdx;
                    if (dz) *dz = pdz;
                    if (normal) *normal = {wnx, 0.0f, wnz};
                    if (other_mass) *other_mass = odef->body.mass_kg;
                    if (hit_instance) *hit_instance = static_cast<int>(other->handle.id);
                    return true;
                }
            }
        }

        // 2. Check world statics and non-fleet NPCs via GameWorld (never test street::fleet items here,
        //    preventing self-collision catapulting on leased traffic carriers; all cars are checked above).
        float sdx = 0.0f, sdz = 0.0f;
        gw_.vehicleItem = self_item_;
        gw_.ignoreFleet = true;
        gw_.motion = true;
        if (gw_.solid(x, y, z, &sdx, &sdz)) {
            clamp_push(sdx, sdz);
            if (dx) *dx = sdx;
            if (dz) *dz = sdz;
            const float len = std::hypot(sdx, sdz);
            if (normal && len > 1e-4f) *normal = {sdx / len, 0.0f, sdz / len};
            return true;
        }
        return false;
    }

private:
    GameWorld     gw_;
    int16_t       start_room_ = 0;
    VehicleHandle self_;
    int           self_item_ = -1;
    float         self_hw_ = 360.0f;
    float         self_len_ = 900.0f;
};

void handle_damage_events(VehicleInstance& inst, const veh::VehicleDef& def, const veh::DamageEvents& ev);

void collision_audio(const VehicleInstance& inst, const veh::VehicleDef& def, float dv, float slide) {
    const auto& s = inst.sim;
    const auto& hit = s.crash_local;
    const float sn = std::sin(s.yaw), cs = std::cos(s.yaw);
    const float x = (s.x + cs*hit.x + sn*hit.z) / 1024.f;
    const float z = (s.z - sn*hit.x + cs*hit.z) / 1024.f;
    if (slide > 22.f && dv < slide)
        veh_audio::push_cue_3d(veh::SoundCue::MetalScrape, clampf(slide / 195.f, .19f, .68f), x, s.y/1024.f, z);
    if (dv <= 14.f) return;
    const bool light = def.archetype == veh::Archetype::TwoWheel || def.archetype == veh::Archetype::Pedal;
    const auto cue = veh::impact_sound(dv, light);
    veh_audio::push_cue_3d(cue, clampf(.19f + dv / 144.f, .27f, 1.f), x, s.y/1024.f, z);
    if (cfg_testing()) log("veh: impact audio inst=%u dv=%.1f slide=%.1f cue=%d",inst.handle.id,dv,slide,int(cue));
}

void apply_collision_hit(uint8_t* lara, VehicleInstance& inst, const veh::VehicleDef& def, float dv,
                         bool other_side = false) {
    const float blow = dv;
    dv = speeds::old(dv);                                     // from here in the measure all the numbers below were found in
    const float scrape = speeds::old(inst.sim.scrape_speed);
    if (!other_side && inst.sim.crash_other_instance < 0 && (dv > 14.f || scrape > 22.f))
        collision_audio(inst, def, dv, scrape);
    if (dv <= 14.f) return;
    const bool player = g_rt.player_veh.valid() && inst.handle == g_rt.player_veh;
    if (player) street_crash(lara, blow, true, inst.object_id);
    const auto ev = veh::apply_impact(inst.health, def, inst.upgrades, inst.sim.crash_local,
                                      dv, inst.sim.crash_mass_ratio);
    handle_damage_events(inst, def, ev);
    if (!player) return;
    camera_kick(clampf(dv / 120.f, 0.2f, 1.3f));
    g_rt.events.push({veh::VehEventKind::CrashImpact, inst.native_item, -1,
                      inst.sim.x, inst.sim.y, inst.sim.z, dv});
}

// Kingsmere's walls, lamp posts and loose things (city_game.cpp), after the car's own step.
void city_contact(VehicleInstance& v, const veh::VehicleDef& def) {
    auto& s = v.sim;
    const auto k = city::ride({v.prev_x, v.prev_y, v.prev_z, v.prev_yaw, &s.x, &s.y, &s.z, &s.yaw, &s.vx, &s.vz, &s.speed, &s.yaw_rate,
                               def.body.half_width, def.body.front, def.body.rear, def.body.height, def.body.mass_kg, static_cast<int>(v.handle.id)});
    if (k.dv <= s.crash_dv) return;
    s.crash_dv = k.dv;
    s.crash_local = {k.lx, -220.f, k.lz};
    s.crash_normal = {k.nx, 0.f, k.nz};
    s.crash_other_instance = -1;
    s.crash_mass_ratio = 1.f;
}

void apply_post_step_safety(uint8_t* lara, VehicleInstance& inst, const veh::VehicleDef& def, Tr1VehicleWorld& world) {
    // 1. Resolve dynamic momentum exchange with any struck vehicle (for both player and scripted/coasting cars)
    if (inst.sim.crash_other_instance > 0) {
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            VehicleInstance* other = g_rt.reg_owner.slot(i);
            if (!other || !other->active || other->suspended) continue;
            if (static_cast<int>(other->handle.id) != inst.sim.crash_other_instance) continue;
            if (const veh::VehicleDef* odef = g_rt.defs.find(other->def_id)) {
                const float va = inst.sim.speed, vb = other->sim.speed;
                const float dv = veh::resolve_vehicle_crash(inst.sim, def.body.mass_kg, other->sim,
                                                             odef->body.mass_kg, inst.sim.crash_normal);
                // The other car may have stepped already, or be about to clear
                // its previous contact. Consume this impulse exactly once here.
                if (dv > 0.f) {
                    // One impact for the pair. Both bodies can still lose parts independently.
                    const auto& a = inst.sim;
                    const auto& b = other->sim;
                    const float slide = std::fabs((a.vx-b.vx)*a.crash_normal.z - (a.vz-b.vz)*a.crash_normal.x);
                    collision_audio(inst, def, speeds::old((std::max)(a.crash_dv, dv)), dv > .8f ? speeds::old(slide) : 0.f);
                    if (cfg_testing() && dv > 1.f)
                        log("veh: contact %u %u speed %.1f %.1f normal %.2f %.2f dv %.1f %.1f",
                            inst.handle.id, other->handle.id, va, vb, inst.sim.crash_normal.x,
                            inst.sim.crash_normal.z, inst.sim.crash_dv, dv);
                    // A parked proxy has no drive tick to consume velocity.
                    // Keep a bump from leaving a stationary obstacle with a
                    // fictitious closing speed on the next encounter.
                    if (!other->occupied_by_player && !other->script_active && !other->route_active &&
                        !other->sim.coasting_empty && std::fabs(vb) < 0.01f) {
                        other->sim.vx = other->sim.vz = other->sim.speed = 0.f;
                    }
                    if (other->native_item != kResidentBikeItem && other->native_item != kResidentCycleItem)
                        apply_collision_hit(lara, *other, *odef, dv, true);
                }
                sync_instance_pose_to_pop(*other);
            }
            break;
        }
    }

    // 2. Cap anomalous speed, stabilize flat-road pitch/ride-height, and guard against NO_HEIGHT walls/voids
    stabilize_vehicle_step(inst.sim, def, world, inst.prev_x, inst.prev_y, inst.prev_z);
    if (inst.sim.submerged) {
        inst.last_surface = veh::Surface::Water;
    } else {
        inst.last_surface = world.at(inst.sim.x, inst.sim.y, inst.sim.z).surface;
    }
}

// ---------------------------------------------------------------------------
// Native TR1 item sync & OBJ_BODY_PART debris spawning
// ---------------------------------------------------------------------------
int16_t find_room_containing_point(int ix, int iy, int iz) {
    uint8_t* rooms = tr1::rooms();
    if (!rooms || !g_base) return -1;
    const int nrooms = global<int16_t>(tr1::RVA_ROOM_COUNT);
    if (nrooms <= 0 || nrooms > tr1::MAX_ROOMS_SANITY) return -1;

    int16_t best_room = -1;
    int best_dy = 0x7FFFFFFF;
    const int py = iy - 400;
    for (int r = 0; r < nrooms; ++r) {
        const uint8_t* rp = rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE;
        const int32_t rx = *reinterpret_cast<const int32_t*>(rp + tr1::ROOM_X);
        const int32_t rz = *reinterpret_cast<const int32_t*>(rp + tr1::ROOM_Z);
        const int16_t nx = *reinterpret_cast<const int16_t*>(rp + tr1::ROOM_NX);
        const int16_t nz = *reinterpret_cast<const int16_t*>(rp + tr1::ROOM_NZ);
        if (nx <= 0 || nz <= 0) continue;
        const int xi = (ix - rx) >> 10;
        const int zi = (iz - rz) >> 10;
        if (xi < 0 || xi >= nx || zi < 0 || zi >= nz) continue;

        int16_t pr = static_cast<int16_t>(r);
        void* sec = GameWorld::sector(ix, py, iz, &pr);
        if (!sec || !valid_room_index(pr)) continue;
        const int hf = GameWorld::height(sec, ix, py, iz);
        if (hf == tr1::NO_HEIGHT) continue;
        const int dy = std::abs(hf - iy);
        if (dy < best_dy) {
            best_dy = dy;
            best_room = pr;
            if (dy <= 64) break;
        }
    }
    return best_room;
}

void sync_native_item_pose(VehicleInstance& inst) {
    if (inst.native_item < 0 || inst.native_item >= kItemBudgetLimit) return;
    if (g_rt.loaded_items_ptr != 0u &&
        reinterpret_cast<uintptr_t>(items_base()) != g_rt.loaded_items_ptr) {
        return;
    }
    uint8_t* it = item_at(inst.native_item);
    if (!it) return;

    if (at<int16_t>(it, tr1::ITEM_OBJECT) != inst.object_id) {
        at<int16_t>(it, tr1::ITEM_OBJECT) = static_cast<int16_t>(inst.object_id);
    }
    at<int32_t>(it, tr1::ITEM_POS_X) = whole(inst.sim.x);
    at<int32_t>(it, tr1::ITEM_POS_Y) = whole(inst.sim.y);
    at<int32_t>(it, tr1::ITEM_POS_Z) = whole(inst.sim.z);
    at<int16_t>(it, tr1::ITEM_ROT_Y) = ang_units(inst.sim.yaw);
    at<int16_t>(it, tr1::ITEM_ROT_X) = ang_units(inst.sim.pitch);
    at<int16_t>(it, ITEM_ROT_Z)      = ang_units(inst.sim.roll + inst.sim.lean);
    at<uint32_t>(it, tr1::ITEM_MESH_BITS) = inst.wrecked_shell ? 1u : inst.health.mesh_bits;

    const int16_t cur_item_room = at<int16_t>(it, tr1::ITEM_ROOM);
    int16_t room = valid_room_index(inst.room) ? static_cast<int16_t>(inst.room) : cur_item_room;
    if (valid_room_index(room)) {
        const ProbeGuard pg;
        const int ix = whole(inst.sim.x), iy = whole(inst.sim.y), iz = whole(inst.sim.z);
        void* sec = GameWorld::sector(ix, iy - 400, iz, &room);
        int hf = (sec && valid_room_index(room)) ? GameWorld::height(sec, ix, iy - 400, iz) : tr1::NO_HEIGHT;
        if (hf == tr1::NO_HEIGHT) {
            const int16_t found = find_room_containing_point(ix, iy, iz);
            if (valid_room_index(found)) {
                room = found;
                hf = iy;
            }
        }
        if (hf != tr1::NO_HEIGHT && valid_room_index(room)) {
            if (room != cur_item_room) {
                reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                    static_cast<int16_t>(inst.native_item), room);
            }
            inst.room = room;
        } else if (valid_room_index(inst.room) && static_cast<int16_t>(inst.room) != cur_item_room) {
            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                static_cast<int16_t>(inst.native_item), static_cast<int16_t>(inst.room));
        }
    }
}

void sync_carrier_to_native(VehicleInstance& inst) {
    if (inst.native_item < 0 || inst.native_item >= kItemBudgetLimit) return;
    if (g_rt.loaded_items_ptr != 0u &&
        reinterpret_cast<uintptr_t>(items_base()) != g_rt.loaded_items_ptr) {
        return;
    }
    uint8_t* it = item_at(inst.native_item);
    if (!it) return;
    // Materialize anim index and frame BEFORE mutating native item bytes so a null/faulting
    // animation table never leaves ITEM_OBJECT or ITEM_ANIM partially updated.
    int16_t anim_idx = -1;
    int16_t anim_frame = 0;
    if (inst.object_id >= 0 && inst.object_id <= veh::kMaxObjectId) {
        uint8_t* obj = object_at(inst.object_id);
        anim_idx = at<int16_t>(obj, tr1::OBJECT_ANIM_INDEX);
        if (anim_idx >= 0) {
            anim_frame = first_frame(anim_idx);
        }
    }
    at<int16_t>(it, tr1::ITEM_OBJECT) = static_cast<int16_t>(inst.object_id);
    if (anim_idx >= 0) {
        at<int16_t>(it, tr1::ITEM_ANIM) = anim_idx;
        at<int16_t>(it, tr1::ITEM_FRAME) = anim_frame;
    }
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_STATUS_MASK);
    if (valid_room_index(inst.room) && at<int16_t>(it, tr1::ITEM_ROOM) != static_cast<int16_t>(inst.room)) {
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
            static_cast<int16_t>(inst.native_item), static_cast<int16_t>(inst.room));
    }
    sync_native_item_pose(inst);
}

void restore_carrier_native(int item_idx) {
    if (g_rt.loaded_items_ptr != 0u &&
        reinterpret_cast<uintptr_t>(items_base()) != g_rt.loaded_items_ptr) {
        return;
    }
    const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(item_idx);
    if (!bk || bk->item_idx < 0 || bk->orig_object_id < 0) return;
    uint8_t* it = item_at(item_idx);
    if (!it) return;
    int16_t anim_idx = -1;
    int16_t anim_frame = 0;
    if (bk->orig_object_id <= veh::kMaxObjectId) {
        uint8_t* obj = object_at(bk->orig_object_id);
        anim_idx = at<int16_t>(obj, tr1::OBJECT_ANIM_INDEX);
        if (anim_idx >= 0) {
            anim_frame = first_frame(anim_idx);
        }
    }
    at<int16_t>(it, tr1::ITEM_OBJECT) = static_cast<int16_t>(bk->orig_object_id);
    at<uint32_t>(it, tr1::ITEM_MESH_BITS) = 0xFFFFFFFFu;
    if (anim_idx >= 0) {
        at<int16_t>(it, tr1::ITEM_ANIM) = anim_idx;
        at<int16_t>(it, tr1::ITEM_FRAME) = anim_frame;
    }
    // Move returned traffic carrier cleanly back to its original Westborough patrol room & pose
    if (VehicleInstance* patrol = g_rt.reg_owner.find(bk->patrol_handle)) {
        if (valid_room_index(patrol->room) && at<int16_t>(it, tr1::ITEM_ROOM) != static_cast<int16_t>(patrol->room)) {
            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                static_cast<int16_t>(item_idx), static_cast<int16_t>(patrol->room));
        }
        at<int32_t>(it, tr1::ITEM_POS_X) = whole(patrol->sim.x);
        at<int32_t>(it, tr1::ITEM_POS_Y) = whole(patrol->sim.y);
        at<int32_t>(it, tr1::ITEM_POS_Z) = whole(patrol->sim.z);
        at<int16_t>(it, tr1::ITEM_ROT_Y) = ang_units(patrol->sim.yaw);
        at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
        at<int16_t>(it, ITEM_ROT_Z)      = 0;
    }
}

void read_camera_eye_and_forward(uint8_t* lara, float& fx, float& fy, float& fz,
                                 float& ex, float& ey, float& ez,
                                 float& cfx, float& cfz) {
    fx = lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)) : 75.0f * 1024.0f;
    fy = lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)) : 2560.0f;
    fz = lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)) : 40.0f * 1024.0f;
    const int* eye = camera_render_eye();
    ex = eye ? static_cast<float>(eye[0]) : fx;
    ey = eye ? static_cast<float>(eye[1]) : fy;
    ez = eye ? static_cast<float>(eye[2]) : fz;
    cfx = 0.0f;
    cfz = 1.0f;
    if (g_base) {
        const float cx = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_POS_X));
        const float cz = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_POS_X + 8));
        const float tx = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_TARGET_X));
        const float tz = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_TARGET_X + 8));
        const float dl = std::hypot(tx - cx, tz - cz);
        if (dl > 1.0f) {
            cfx = (tx - cx) / dl;
            cfz = (tz - cz) / dl;
            return;
        }
    }
    if (lara) {
        const float lyaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
        cfx = std::sin(lyaw);
        cfz = std::cos(lyaw);
    }
}

bool pop_recovery_pending() {
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_native_repair_pending) return true;
    return g_rt.pop_active && g_rt.pop_coord && g_rt.pop_coord->needs_recovery();
#else
    return false;
#endif
}

bool are_level_pointers_coherent(uintptr_t items_p, uintptr_t lara_p) {
    if (items_p == 0u || lara_p == 0u || lara_p < items_p) return false;
    const uintptr_t diff = lara_p - items_p;
    if ((diff % tr1::ITEM_STRIDE) != 0u) return false;
    return (diff / tr1::ITEM_STRIDE) < static_cast<uintptr_t>(kItemBudgetLimit);
}

bool is_new_level_after_stop(int incoming_level, int cur_rva_level,
                             uint32_t cur_gen, uintptr_t cur_items, uintptr_t cur_lara) {
    if (!g_rt.pop_disabled_for_level) return true;
    // Confirmed lifecycle generation advance starts a new level epoch.
    if (cur_gen != g_rt.pop_disabled_gen) return true;
    // Confirmed level number change (with incoming and current level agreeing) clears the prior level stop.
    if (incoming_level == cur_rva_level && cur_rva_level != g_rt.pop_disabled_level) return true;
    // A replacement item table ONLY clears the stop once incoming level == current level AND
    // the Lara/table pair coherently agrees on that replacement storage. Incomplete transitions
    // (e.g. table=B while lara=A[0]) preserve the stopped identity and log flag.
    if (incoming_level == cur_rva_level &&
        cur_items != 0u && g_rt.pop_disabled_items_ptr != 0u &&
        cur_items != g_rt.pop_disabled_items_ptr &&
        are_level_pointers_coherent(cur_items, cur_lara)) {
        return true;
    }
    return false;
}

bool consume_level_stop_gate(int incoming_level, int cur_rva_level,
                             uint32_t cur_gen, uintptr_t cur_items, uintptr_t cur_lara) {
    if (!g_rt.pop_disabled_for_level) return false;
    if (!is_new_level_after_stop(incoming_level, cur_rva_level, cur_gen, cur_items, cur_lara)) {
        return true;
    }
    g_rt.pop_disabled_for_level = false;
    g_rt.pop_fail_safe_logged   = false;
    g_rt.pop_disabled_level     = -1;
    g_rt.pop_disabled_gen       = 0u;
    g_rt.pop_disabled_items_ptr = 0u;
    g_rt.pop_stop_reason[0]     = '\0';
    return false;
}

// Keep native ITEM_MESH_BITS in step when legitimate gameplay damage/repair updates a stationary
// vehicle, verifying live deployment & native object identity BEFORE writing.
void sync_native_item_mesh_bits_seh(const VehicleInstance& inst) {
    if (!g_rt.ready || g_rt.level_exited || g_rt.pop_disabled_for_level || pop_recovery_pending()) return;
    if (inst.native_item < 0 || inst.native_item >= kItemBudgetLimit) return;
    const uintptr_t cur_items = reinterpret_cast<uintptr_t>(items_base());
    if (cur_items == 0u || (g_rt.loaded_items_ptr != 0u && cur_items != g_rt.loaded_items_ptr)) return;
    const uint32_t want_mask = inst.wrecked_shell ? 1u : inst.health.mesh_bits;
    __try {
        uint8_t* it = item_at(inst.native_item);
        if (!it) return;
        const int16_t live_oid = at<int16_t>(it, tr1::ITEM_OBJECT);
        const bool oid_ok =
            (live_oid == static_cast<int16_t>(inst.object_id)) ||
            (inst.wrecked_shell && inst.wreck_object_id >= 0 &&
             live_oid == static_cast<int16_t>(inst.wreck_object_id));
        if (!oid_ok) return;
        if (at<uint32_t>(it, tr1::ITEM_MESH_BITS) != want_mask) {
            at<uint32_t>(it, tr1::ITEM_MESH_BITS) = want_mask;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

bool verify_live_deployment_identity_seh(uint32_t cur_gen, int incoming_level, int cur_rva_level,
                                         uintptr_t items_p, uintptr_t rooms_p, uintptr_t lara_p,
                                         bool check_lease_poses) {
    if (g_rt.level_exited || !g_rt.ready) return false;
    if (incoming_level != g_rt.level || cur_rva_level != g_rt.level || g_rt.loaded_level != g_rt.level) {
        return false;
    }
    if (g_rt.loaded_level_gen != cur_gen) return false;
    if (items_p == 0u || g_rt.loaded_items_ptr != items_p) return false;
    if (g_rt.loaded_rooms_ptr != rooms_p || g_rt.loaded_lara_ptr != lara_p) return false;
    if (lara_p != 0u && !are_level_pointers_coherent(items_p, lara_p)) return false;
    if (g_rt.reg_owner.active_count() <= 0) return false;
    __try {
        int checked = 0;
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            const VehicleInstance* inst = g_rt.reg_owner.slot(i);
            if (!inst || !inst->active || inst->suspended) continue;
            if (inst->native_item < 0 || inst->native_item >= kItemBudgetLimit) return false;
            uint8_t* it = item_at(inst->native_item);
            if (!it) return false;
            const int16_t live_oid = at<int16_t>(it, tr1::ITEM_OBJECT);
            const bool oid_match =
                (live_oid == static_cast<int16_t>(inst->object_id)) ||
                (inst->wrecked_shell && inst->wreck_object_id >= 0 &&
                 live_oid == static_cast<int16_t>(inst->wreck_object_id));
            if (!oid_match) return false;
            const bool is_leased = inst->leased_carrier || g_rt.reg_owner.is_leased_carrier(inst->native_item);
            if (check_lease_poses && is_leased) {
                if (at<int32_t>(it, tr1::ITEM_POS_X) != whole(inst->sim.x) ||
                    at<int32_t>(it, tr1::ITEM_POS_Y) != whole(inst->sim.y) ||
                    at<int32_t>(it, tr1::ITEM_POS_Z) != whole(inst->sim.z) ||
                    at<int16_t>(it, tr1::ITEM_ROT_Y) != ang_units(inst->sim.yaw)) {
                    return false;
                }
                const uint32_t exp_mask = inst->wrecked_shell ? 1u : inst->health.mesh_bits;
                if (at<uint32_t>(it, tr1::ITEM_MESH_BITS) != exp_mask) {
                    return false;
                }
            }
            ++checked;
        }
        return checked > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

#if TRMOD_ENABLE_POPULATION_BRIDGE
scale::CameraView build_pop_camera_view(uint8_t* lara) {
    float fx = 0.0f, fy = 0.0f, fz = 0.0f;
    float ex = 0.0f, ey = 0.0f, ez = 0.0f;
    float cfx = 0.0f, cfz = 1.0f;
    read_camera_eye_and_forward(lara, fx, fy, fz, ex, ey, ez, cfx, cfz);
    scale::CameraView v{};
    v.focus_pos    = scale::world_pos_from_float(fx, fy, fz);
    v.focus_layer  = 0;
    v.eye_pos      = scale::world_pos_from_float(ex, ey, ez);
    v.forward_x    = cfx;
    v.forward_z    = cfz;
    v.cos_half_fov = 0.5736f; // cos(55 deg) matching VehicleRegistry::pick_farthest_carrier
    if (const VehicleInstance* pv = g_rt.reg_owner.find(g_rt.player_veh)) {
        v.velocity = scale::world_pos_from_float(pv->sim.vx, pv->sim.vy, pv->sim.vz);
    } else if (lara) {
        const float spd = static_cast<float>(at<int16_t>(lara, tr1::ITEM_SPEED));
        const float yaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
        v.velocity = scale::world_pos_from_float(std::sin(yaw) * spd, 0.0f, std::cos(yaw) * spd);
    }
    return v;
}

// The cars that lend their number to others wait in a closed room deep under the meadow since the first town is gone: nobody
// ever sees one taken. To the rules that keep a car from vanishing before her eyes she is far away and looks elsewhere.
scale::CameraView carriers_view(uint8_t* lara) {
    auto v = build_pop_camera_view(lara);
    uint8_t* const first = items_base() ? item_at(kFirstTrafficItem) : nullptr;
    if (!first || at<int32_t>(first, tr1::ITEM_POS_Y) < 9000) return v;
    v.focus_pos = v.eye_pos = scale::world_pos_from_float(static_cast<float>(at<int32_t>(first, tr1::ITEM_POS_X)), 0.0f,
                                                          static_cast<float>(at<int32_t>(first, tr1::ITEM_POS_Z)) + 600.0f * 1024.0f);
    v.forward_x = 0.0f;
    v.forward_z = 1.0f;
    return v;
}

void sync_instance_pose_to_pop(const VehicleInstance& inst) {
    if (!g_rt.pop_active || !g_rt.pop_coord) return;
    (void)g_rt.pop_coord->sync_pose_from_owner(inst.handle, 0);
}

void sync_instance_role_to_pop(const VehicleInstance& inst, bool player_driving, bool parked_hint) {
    if (!g_rt.pop_active || !g_rt.pop_coord || pop_recovery_pending()) return;
    const veh::VehicleDef* def = g_rt.defs.find(inst.def_id);
    scale::VehicleRoleKind want = scale::VehicleRoleKind::Traffic;
    if (player_driving) {
        want = scale::VehicleRoleKind::PlayerDriven;
    } else if ((def && def->rarity == veh::Rarity::OneOff) ||
               inst.role == CarrierRole::RareSpawn ||
               inst.role == CarrierRole::OwnedBay ||
               inst.bay_index >= 0) {
        want = scale::VehicleRoleKind::OwnedOrOneOff;
    } else if (inst.role == CarrierRole::FixedResident) {
        want = scale::VehicleRoleKind::FixedResident;
    } else if (inst.role == CarrierRole::DataOnlyTest) {
        want = scale::VehicleRoleKind::OwnedOrOneOff;
    } else {
        want = parked_hint ? scale::VehicleRoleKind::ParkedCommon : scale::VehicleRoleKind::Traffic;
    }
    const scale::WorldPos wp = scale::world_pos_from_float(inst.sim.x, inst.sim.y, inst.sim.z);
    (void)g_rt.pop_coord->set_vehicle_role_coordinated(inst.handle, want, &wp, 0, inst.sim.yaw);
}

enum class NativeRepairStatus : uint8_t {
    Ok = 0,
    TransientFault,
    AmbiguousTarget
};

struct PreparedNativeRepair {
    bool          valid         = false;
    int           native_item   = -1;
    bool          is_live_inst  = false;
    bool          is_leased     = false;
    int16_t       target_oid    = -1;
    bool          has_anim      = false;
    int16_t       anim_idx      = -1;
    int16_t       anim_frame    = 0;
};

// Pass 1 (READ-ONLY): validate storage epoch, logical handle, backend reservation owner, exact
// native preimage, AND materialize real object/animation/frame reads consumed by Pass 2 so
// optimizing compilers cannot dead-code-eliminate the preflight reads.
NativeRepairStatus prepare_one_item_native_repair_seh(int ni, VehicleHandle expected_handle,
                                                      bool enforce_expected_handle,
                                                      PreparedNativeRepair& out) {
    out = PreparedNativeRepair{};
    if (!g_rt.ready || g_rt.level_exited || ni < 0 || ni >= kItemBudgetLimit) {
        return NativeRepairStatus::AmbiguousTarget;
    }
    const uintptr_t cur_items = reinterpret_cast<uintptr_t>(items_base());
    if (cur_items == 0u || (g_rt.loaded_items_ptr != 0u && cur_items != g_rt.loaded_items_ptr)) {
        return NativeRepairStatus::AmbiguousTarget;
    }
    const IItemReservationBackend* backend = g_rt.reg_owner.reservation_backend();
    const VehicleInstance* inst = g_rt.reg_owner.find_by_item(ni);
    if (inst && inst->active && !inst->suspended) {
        if (enforce_expected_handle && expected_handle.valid() && inst->handle != expected_handle) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (backend && backend->owner_of(ni) != inst->handle) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        int16_t pre_oid = -1;
        bool pre_read_ok = false;
        __try {
            uint8_t* it = item_at(ni);
            if (it) {
                pre_oid = *reinterpret_cast<const volatile int16_t*>(it + tr1::ITEM_OBJECT);
                pre_read_ok = true;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return NativeRepairStatus::TransientFault;
        }
        if (!pre_read_ok) return NativeRepairStatus::AmbiguousTarget;
        // Require the exact expected native model for the target instance; a backup patrol model
        // alone cannot distinguish a reallocated/refreshed table from a live leased slot.
        const bool expected_pre_oid =
            (pre_oid == static_cast<int16_t>(inst->object_id)) ||
            (inst->wrecked_shell && inst->wreck_object_id >= 0 &&
             pre_oid == static_cast<int16_t>(inst->wreck_object_id));
        if (!expected_pre_oid) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        const bool is_leased = inst->leased_carrier || g_rt.reg_owner.is_leased_carrier(ni);
        int16_t anim_idx = -1;
        int16_t anim_frame = 0;
        bool has_anim = false;
        if ((is_leased || (ni >= kFirstTrafficItem && ni <= kLastTrafficItem)) &&
            inst->object_id >= 0 && inst->object_id <= veh::kMaxObjectId) {
            __try {
                uint8_t* obj = object_at(inst->object_id);
                anim_idx = *reinterpret_cast<const volatile int16_t*>(obj + tr1::OBJECT_ANIM_INDEX);
                if (anim_idx >= 0) {
                    uint8_t* anims = global<uint8_t*>(tr1::RVA_ANIMS_PTR);
                    if (!anims) return NativeRepairStatus::TransientFault;
                    uint8_t* arec = anims + static_cast<size_t>(anim_idx) * tr1::ANIM_STRIDE;
                    anim_frame = *reinterpret_cast<const volatile int16_t*>(arec + tr1::ANIM_FIRST_FRAME);
                    has_anim = true;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return NativeRepairStatus::TransientFault;
            }
        }
        out.valid        = true;
        out.native_item  = ni;
        out.is_live_inst = true;
        out.is_leased    = is_leased;
        out.target_oid   = static_cast<int16_t>(inst->object_id);
        out.has_anim     = has_anim;
        out.anim_idx     = anim_idx;
        out.anim_frame   = anim_frame;
        return NativeRepairStatus::Ok;
    }
    if (ni >= kFirstTrafficItem && ni <= kLastTrafficItem && !g_rt.reg_owner.is_leased_carrier(ni)) {
        const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(ni);
        if (!bk || bk->item_idx != ni || bk->orig_object_id < 0) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (enforce_expected_handle && expected_handle.valid() && bk->patrol_handle != expected_handle) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (backend && bk->patrol_handle.valid() && backend->owner_of(ni) != bk->patrol_handle) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        int16_t pre_oid = -1;
        bool pre_read_ok = false;
        int16_t anim_idx = -1;
        int16_t anim_frame = 0;
        bool has_anim = false;
        __try {
            uint8_t* it = item_at(ni);
            if (it) {
                pre_oid = *reinterpret_cast<const volatile int16_t*>(it + tr1::ITEM_OBJECT);
                pre_read_ok = true;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return NativeRepairStatus::TransientFault;
        }
        if (!pre_read_ok || pre_oid != static_cast<int16_t>(bk->orig_object_id)) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (bk->orig_object_id <= veh::kMaxObjectId) {
            __try {
                uint8_t* obj = object_at(bk->orig_object_id);
                anim_idx = *reinterpret_cast<const volatile int16_t*>(obj + tr1::OBJECT_ANIM_INDEX);
                if (anim_idx >= 0) {
                    uint8_t* anims = global<uint8_t*>(tr1::RVA_ANIMS_PTR);
                    if (!anims) return NativeRepairStatus::TransientFault;
                    uint8_t* arec = anims + static_cast<size_t>(anim_idx) * tr1::ANIM_STRIDE;
                    anim_frame = *reinterpret_cast<const volatile int16_t*>(arec + tr1::ANIM_FIRST_FRAME);
                    has_anim = true;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return NativeRepairStatus::TransientFault;
            }
        }
        out.valid        = true;
        out.native_item  = ni;
        out.is_live_inst = false;
        out.is_leased    = false;
        out.target_oid   = static_cast<int16_t>(bk->orig_object_id);
        out.has_anim     = has_anim;
        out.anim_idx     = anim_idx;
        out.anim_frame   = anim_frame;
        return NativeRepairStatus::Ok;
    }
    return NativeRepairStatus::AmbiguousTarget;
}

// Pass 2 (WRITE): apply native repair using the pre-validated & materialized values from Pass 1.
NativeRepairStatus apply_prepared_native_repair_seh(const PreparedNativeRepair& prep) {
    if (!prep.valid || prep.native_item < 0 || prep.native_item >= kItemBudgetLimit) {
        return NativeRepairStatus::AmbiguousTarget;
    }
    const int ni = prep.native_item;
    if (prep.is_live_inst) {
        VehicleInstance* inst = g_rt.reg_owner.find_by_item(ni);
        if (!inst || !inst->active || inst->suspended) return NativeRepairStatus::AmbiguousTarget;
        __try {
            uint8_t* it = item_at(ni);
            if (!it) return NativeRepairStatus::TransientFault;
            if (prep.is_leased) {
                at<int16_t>(it, tr1::ITEM_OBJECT) = prep.target_oid;
                if (prep.has_anim) {
                    at<int16_t>(it, tr1::ITEM_ANIM)  = prep.anim_idx;
                    at<int16_t>(it, tr1::ITEM_FRAME) = prep.anim_frame;
                }
                at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_STATUS_MASK);
                if (valid_room_index(inst->room) &&
                    at<int16_t>(it, tr1::ITEM_ROOM) != static_cast<int16_t>(inst->room)) {
                    reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                        static_cast<int16_t>(ni), static_cast<int16_t>(inst->room));
                }
                sync_native_item_pose(*inst);
            } else if (ni >= kFirstTrafficItem && ni <= kLastTrafficItem) {
                at<int16_t>(it, tr1::ITEM_OBJECT) = prep.target_oid;
                at<uint32_t>(it, tr1::ITEM_MESH_BITS) = 0xFFFFFFFFu;
                if (prep.has_anim) {
                    at<int16_t>(it, tr1::ITEM_ANIM)  = prep.anim_idx;
                    at<int16_t>(it, tr1::ITEM_FRAME) = prep.anim_frame;
                }
                if (const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(ni)) {
                    if (VehicleInstance* patrol = g_rt.reg_owner.find(bk->patrol_handle)) {
                        if (valid_room_index(patrol->room) &&
                            at<int16_t>(it, tr1::ITEM_ROOM) != static_cast<int16_t>(patrol->room)) {
                            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                                static_cast<int16_t>(ni), static_cast<int16_t>(patrol->room));
                        }
                        at<int32_t>(it, tr1::ITEM_POS_X) = whole(patrol->sim.x);
                        at<int32_t>(it, tr1::ITEM_POS_Y) = whole(patrol->sim.y);
                        at<int32_t>(it, tr1::ITEM_POS_Z) = whole(patrol->sim.z);
                        at<int16_t>(it, tr1::ITEM_ROT_Y) = ang_units(patrol->sim.yaw);
                        at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
                        at<int16_t>(it, ITEM_ROT_Z)      = 0;
                    }
                }
            } else {
                sync_native_item_pose(*inst);
            }
            if (at<int16_t>(it, tr1::ITEM_OBJECT) != prep.target_oid) {
                return NativeRepairStatus::TransientFault;
            }
            if (at<int32_t>(it, tr1::ITEM_POS_Z) != whole(inst->sim.z)) {
                return NativeRepairStatus::TransientFault;
            }
            return NativeRepairStatus::Ok;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return NativeRepairStatus::TransientFault;
        }
    }
    __try {
        uint8_t* it = item_at(ni);
        if (!it) return NativeRepairStatus::TransientFault;
        at<int16_t>(it, tr1::ITEM_OBJECT) = prep.target_oid;
        at<uint32_t>(it, tr1::ITEM_MESH_BITS) = 0xFFFFFFFFu;
        if (prep.has_anim) {
            at<int16_t>(it, tr1::ITEM_ANIM)  = prep.anim_idx;
            at<int16_t>(it, tr1::ITEM_FRAME) = prep.anim_frame;
        }
        if (const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(ni)) {
            if (VehicleInstance* patrol = g_rt.reg_owner.find(bk->patrol_handle)) {
                if (valid_room_index(patrol->room) &&
                    at<int16_t>(it, tr1::ITEM_ROOM) != static_cast<int16_t>(patrol->room)) {
                    reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                        static_cast<int16_t>(ni), static_cast<int16_t>(patrol->room));
                }
                at<int32_t>(it, tr1::ITEM_POS_X) = whole(patrol->sim.x);
                at<int32_t>(it, tr1::ITEM_POS_Y) = whole(patrol->sim.y);
                at<int32_t>(it, tr1::ITEM_POS_Z) = whole(patrol->sim.z);
                at<int16_t>(it, tr1::ITEM_ROT_Y) = ang_units(patrol->sim.yaw);
                at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
                at<int16_t>(it, ITEM_ROT_Z)      = 0;
            }
        }
        return (at<int16_t>(it, tr1::ITEM_OBJECT) == prep.target_oid)
            ? NativeRepairStatus::Ok : NativeRepairStatus::TransientFault;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return NativeRepairStatus::TransientFault;
    }
}

void clear_pending_native_repairs() {
    g_rt.pop_native_repair_pending = false;
    for (int i = 0; i < kMaxInstances; ++i) {
        g_rt.pop_native_repairs[i] = NativeRepairEntry{};
    }
}

void record_pending_native_repair(int ni, VehicleHandle expected_handle,
                                  int level, uint32_t level_gen, uintptr_t items_p) {
    if (ni < 0 || ni >= kItemBudgetLimit) return;
    int free_idx = -1;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (g_rt.pop_native_repairs[i].active) {
            if (g_rt.pop_native_repairs[i].native_item == ni) {
                g_rt.pop_native_repairs[i].expected_handle = expected_handle;
                g_rt.pop_native_repairs[i].level = level;
                g_rt.pop_native_repairs[i].level_gen = level_gen;
                g_rt.pop_native_repairs[i].items_ptr = items_p;
                return;
            }
        } else if (free_idx < 0) {
            free_idx = i;
        }
    }
    if (free_idx >= 0) {
        NativeRepairEntry& e = g_rt.pop_native_repairs[free_idx];
        e.active = true;
        e.native_item = ni;
        e.expected_handle = expected_handle;
        e.level = level;
        e.level_gen = level_gen;
        e.items_ptr = items_p;
    }
}

NativeRepairStatus sync_pending_native_repairs() {
    if (!g_rt.ready || g_rt.level_exited) return NativeRepairStatus::AmbiguousTarget;
    const int cur_level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    const uint32_t cur_gen = level_lifecycle_gen();
    const uintptr_t cur_items = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t cur_rooms = reinterpret_cast<uintptr_t>(tr1::rooms());
    const uintptr_t cur_lara  = reinterpret_cast<uintptr_t>(tr1::lara_item());
    if (cur_items == 0u ||
        cur_items != g_rt.loaded_items_ptr ||
        cur_level != g_rt.loaded_level ||
        cur_gen   != g_rt.loaded_level_gen ||
        cur_rooms != g_rt.loaded_rooms_ptr ||
        cur_lara  != g_rt.loaded_lara_ptr) {
        return NativeRepairStatus::AmbiguousTarget;
    }

    // Pass 1: validate and materialize EVERY active entry read-only BEFORE writing a single byte.
    PreparedNativeRepair prep[kMaxInstances]{};
    bool any_transient = false;
    for (int i = 0; i < kMaxInstances; ++i) {
        const NativeRepairEntry& e = g_rt.pop_native_repairs[i];
        if (!e.active) continue;
        if (e.level != cur_level || e.level_gen != cur_gen || e.items_ptr != cur_items) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        const NativeRepairStatus st =
            prepare_one_item_native_repair_seh(e.native_item, e.expected_handle, true, prep[i]);
        if (st == NativeRepairStatus::AmbiguousTarget) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (st != NativeRepairStatus::Ok) {
            any_transient = true;
        }
    }
    if (any_transient) {
        return NativeRepairStatus::TransientFault;
    }

    // Pass 2: every entry validated and materialized cleanly; write the batch and retain ALL
    // batch records until every member verifies cleanly so retries revalidate the complete batch.
    NativeRepairStatus worst = NativeRepairStatus::Ok;
    for (int i = 0; i < kMaxInstances; ++i) {
        if (!g_rt.pop_native_repairs[i].active) continue;
        const NativeRepairStatus st = apply_prepared_native_repair_seh(prep[i]);
        if (st == NativeRepairStatus::AmbiguousTarget) {
            return NativeRepairStatus::AmbiguousTarget;
        }
        if (st != NativeRepairStatus::Ok) {
            worst = NativeRepairStatus::TransientFault;
        }
    }
    if (worst == NativeRepairStatus::Ok) {
        for (int i = 0; i < kMaxInstances; ++i) {
            g_rt.pop_native_repairs[i] = NativeRepairEntry{};
        }
    }
    return worst;
}

bool sync_all_active_native_after_repair(const bool* affected_items = nullptr) {
    if (!g_rt.ready || g_rt.level_exited || !items_base()) return false;
    if (g_rt.loaded_items_ptr != 0u &&
        reinterpret_cast<uintptr_t>(items_base()) != g_rt.loaded_items_ptr) {
        return false;
    }
    if (!affected_items) {
        return sync_pending_native_repairs() == NativeRepairStatus::Ok;
    }
    PreparedNativeRepair prep[kMaxInstances]{};
    int count = 0;
    for (int ni = 0; ni < kItemBudgetLimit; ++ni) {
        if (!affected_items[ni]) continue;
        if (count >= kMaxInstances) return false;
        if (prepare_one_item_native_repair_seh(ni, VehicleHandle{}, false, prep[count]) != NativeRepairStatus::Ok) {
            return false;
        }
        ++count;
    }
    bool ok = true;
    for (int k = 0; k < count; ++k) {
        if (apply_prepared_native_repair_seh(prep[k]) != NativeRepairStatus::Ok) {
            ok = false;
        }
    }
    return ok;
}

bool try_recover_population() {
    if (!g_rt.pop_active || !g_rt.pop_coord) return true;
    if (!g_rt.pop_coord->needs_recovery() && !g_rt.pop_native_repair_pending) return true;

    // Compare the live item table and deployment identity BEFORE any logical or native repair!
    const int cur_level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    const uint32_t cur_gen = level_lifecycle_gen();
    const uintptr_t cur_items = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t cur_rooms = reinterpret_cast<uintptr_t>(tr1::rooms());
    const uintptr_t cur_lara  = reinterpret_cast<uintptr_t>(tr1::lara_item());
    const bool deployment_matches =
        g_rt.ready && !g_rt.level_exited &&
        g_rt.loaded_items_ptr != 0u &&
        cur_items == g_rt.loaded_items_ptr &&
        cur_level == g_rt.loaded_level &&
        cur_gen == g_rt.loaded_level_gen &&
        cur_rooms == g_rt.loaded_rooms_ptr &&
        cur_lara == g_rt.loaded_lara_ptr;
    if (!deployment_matches) {
        log("vehicles: deployment storage changed before recovery; performing no-write teardown");
        on_level_exit(false);
        return false;
    }

    // Phase 1: logical coordinator recovery (capture affected items before logical records clear).
    if (g_rt.pop_coord->logical_recovery_pending()) {
        bool affected[kItemBudgetLimit]{};
        const int nrec = g_rt.pop_coord->recovery_record_count();
        for (int k = 0; k < nrec; ++k) {
            const scale::WiredRecoveryRecord* rec = g_rt.pop_coord->recovery_record(k);
            if (rec && rec->native_item >= 0 && rec->native_item < kItemBudgetLimit) {
                affected[rec->native_item] = true;
            }
        }
        for (int i = kFirstTrafficItem; i <= kLastTrafficItem; ++i) {
            if (const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(i)) {
                if (bk->recovery_needed) affected[i] = true;
            }
        }
        if (!g_rt.pop_coord->try_repair_recovery(&g_rt.garage)) {
            return false;
        }
        // Bind pending native repairs strictly to the original loaded deployment, NEVER to a swapped table.
        for (int ni = 0; ni < kItemBudgetLimit; ++ni) {
            if (!affected[ni]) continue;
            VehicleHandle exp_h{};
            if (const VehicleInstance* inst = g_rt.reg_owner.find_by_item(ni)) {
                exp_h = inst->handle;
            } else if (ni >= kFirstTrafficItem && ni <= kLastTrafficItem) {
                if (const CarrierBackup* bk = g_rt.reg_owner.backup_for_item(ni)) {
                    exp_h = bk->patrol_handle;
                }
            }
            record_pending_native_repair(ni, exp_h,
                                         g_rt.loaded_level, g_rt.loaded_level_gen, g_rt.loaded_items_ptr);
        }
        g_rt.pop_native_repair_pending = true;
        g_rt.pop_coord->set_native_repair_pending(true);
    }

    // Phase 2: checked native sync of ONLY the affected items; fail-safe on ambiguous slot identity!
    if (g_rt.pop_native_repair_pending) {
        const NativeRepairStatus st = sync_pending_native_repairs();
        if (st == NativeRepairStatus::AmbiguousTarget) {
            fail_safe_disable_population_for_level("ambiguous native slot identity during repair",
                                                   cur_level, cur_gen, cur_items);
            return false;
        }
        if (st != NativeRepairStatus::Ok) {
            log("vehicles: native carrier repair sync failed; keeping recovery pending");
            return false;
        }
        clear_pending_native_repairs();
        g_rt.pop_coord->set_native_repair_pending(false);
    }

    if (g_rt.pop_coord->needs_recovery()) return false;
    log("vehicles: population recovery repaired cleanly");
    return true;
}

bool ensure_population_coordinator_bound() {
    if (!g_cfg.pop_enabled) {
        g_rt.pop_active = false;
        return false;
    }
    if (g_rt.pop_coord && g_rt.pop_active) {
        return true;
    }
    // Bind BEFORE any level items are registered so VehicleRegistryOwner never resets populated slots.
    scale::PopulationManager& pm = scale::population_manager();
    scale::PopulationConfig pcfg{};
    pcfg.external_vehicles_only = true;
    pcfg.carrier_evict_min_blocks = 90.0f;
    const scale::PoolManifest manifest = scale::make_default_pool_manifest();
    if (manifest.slots.empty() || !pm.init(pcfg, manifest, nullptr)) {
        log("vehicles: population manager init failed; falling back to raw VehicleRegistryOwner");
        g_rt.pop_active = false;
        return false;
    }
    pm.reserve_world(512, 256, 64);
    g_rt.pop_inited_mgr = true;
    g_rt.pop_coord.reset(new scale::PopulationVehicleCoordinator(pm, g_rt.pop_backend, g_rt.reg_owner, true, true));
    if (!g_rt.reg_owner.has_external_backend() || !g_rt.pop_coord->transaction_hook_installed()) {
        log("vehicles: population coordinator bind verification failed; restoring clean unbound owner");
        g_rt.pop_coord->shutdown_final();
        g_rt.pop_coord.reset();
        g_rt.pop_active = false;
        return false;
    }
    g_rt.pop_active = true;
    return true;
}
#else
void sync_instance_pose_to_pop(const VehicleInstance&) {}
void sync_instance_role_to_pop(const VehicleInstance&, bool, bool) {}
#endif

void snapshot_legacy_native_pose_seh(int item, LegacyNativePoseSnap& snap) {
    snap = LegacyNativePoseSnap{};
    if (item < 0 || item >= kItemBudgetLimit || !items_base()) return;
    __try {
        uint8_t* it = item_at(item);
        if (!it) return;
        snap.valid   = true;
        snap.item    = item;
        snap.x       = at<int32_t>(it, tr1::ITEM_POS_X);
        snap.y       = at<int32_t>(it, tr1::ITEM_POS_Y);
        snap.z       = at<int32_t>(it, tr1::ITEM_POS_Z);
        snap.yaw_raw = at<int16_t>(it, tr1::ITEM_ROT_Y);
        snap.room    = at<int16_t>(it, tr1::ITEM_ROOM);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        snap = LegacyNativePoseSnap{};
    }
}

void sync_one_legacy_rider_from_native_seh(bool riding, int item,
                                           float& leg_x, float& leg_y, float& leg_z,
                                           float& leg_yaw, float& leg_speed,
                                           LegacyNativePoseSnap& snap) {
    if (!riding || item < 0 || item >= kItemBudgetLimit || !items_base()) return;
    VehicleInstance* inst = g_rt.reg_owner.find_by_item(item);
    if (!inst || !inst->active || inst->suspended || !inst->occupied_by_player) return;
    int32_t nx = 0, ny = 0, nz = 0;
    int16_t nyaw_raw = 0;
    int16_t noid = -1;
    bool read_ok = false;
    __try {
        uint8_t* it = item_at(item);
        if (it) {
            noid     = at<int16_t>(it, tr1::ITEM_OBJECT);
            nx       = at<int32_t>(it, tr1::ITEM_POS_X);
            ny       = at<int32_t>(it, tr1::ITEM_POS_Y);
            nz       = at<int32_t>(it, tr1::ITEM_POS_Z);
            nyaw_raw = at<int16_t>(it, tr1::ITEM_ROT_Y);
            read_ok  = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        read_ok = false;
    }
    if (!read_ok || noid != static_cast<int16_t>(inst->object_id)) return;
    if (!snap.valid || snap.item != item) return;
    if (nx == snap.x && ny == snap.y && nz == snap.z && nyaw_raw == snap.yaw_raw) return;

    const float fx = static_cast<float>(nx);
    const float fy = static_cast<float>(ny);
    const float fz = static_cast<float>(nz);
    const float fyaw = ang_rad(nyaw_raw);
    const float dx = fx - inst->sim.x;
    const float dy = fy - inst->sim.y;
    const float dz = fz - inst->sim.z;
    inst->prev_x = inst->sim.x;
    inst->prev_y = inst->sim.y;
    inst->prev_z = inst->sim.z;
    inst->prev_yaw = inst->sim.yaw;
    inst->sim.x = fx;
    inst->sim.y = fy;
    inst->sim.z = fz;
    inst->sim.yaw = fyaw;
    inst->sim.vx = dx;
    inst->sim.vy = dy;
    inst->sim.vz = dz;
    inst->sim.speed = std::hypot(dx, dz);
    leg_x = fx; leg_y = fy; leg_z = fz; leg_yaw = fyaw; leg_speed = inst->sim.speed;
    snap.x = nx; snap.y = ny; snap.z = nz; snap.yaw_raw = nyaw_raw;
    sync_instance_pose_to_pop(*inst);
}

// Spawn native OBJ_BODY_PART debris for detached bones WHILE those bits are still live in ITEM_MESH_BITS,
// then clear them afterwards. Respects kMaxDebris=12 and RVA_FX_FREE != -1 without evicting non-vehicle FX.
void spawn_detached_debris(VehicleInstance& inst, uint32_t detached_mask, float impulse_scale) {
    if (!detached_mask || inst.native_item < 0 || inst.native_item >= kItemBudgetLimit) return;
    uint8_t* it = item_at(inst.native_item);
    uint8_t* fxs = effects_base();
    if (!it || !fxs) return;

    // Count active vehicle debris slots
    int active_deb = 0;
    for (int i = 0; i < kMaxDebris; ++i) if (g_rt.debris[i].active) ++active_deb;

    const auto explode = reinterpret_cast<ExplodeFn>(g_base + tr1::RVA_EXPLODING_DEATH);
    uint32_t& item_bits = at<uint32_t>(it, tr1::ITEM_MESH_BITS);
    // Keep detached bits live during ExplodingDeath so the engine creates the body part meshes!
    item_bits |= detached_mask;

    for (int b = 1; b < 32; ++b) {
        if (!((detached_mask >> b) & 1u)) continue;
        if (active_deb >= kMaxDebris) break;
        const int16_t f0 = global<int16_t>(tr1::RVA_FX_FREE);
        if (f0 < 0) break; // FX pool full: skip cleanly, never evict non-vehicle FX

        __try {
            explode(static_cast<int16_t>(inst.native_item), (1u << b), 0);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            break;
        }
        const int16_t f1 = global<int16_t>(tr1::RVA_FX_FREE);
        if (f1 == f0) continue;

        uint8_t* fx = fxs + static_cast<size_t>(f0) * tr1::FX_STRIDE;
        if (at<int16_t>(fx, tr1::FX_OBJECT) != tr1::OBJ_BODY_PART) continue;

        const float rand_yaw = frand01() * 2.0f * kPi;
        at<int16_t>(fx, tr1::FX_ROT_Y)      = ang_units(rand_yaw);
        at<int16_t>(fx, tr1::FX_SPEED)      = static_cast<int16_t>((20.0f + frand01() * 35.0f) * impulse_scale);
        at<int16_t>(fx, tr1::FX_FALL_SPEED) = static_cast<int16_t>(-(45.0f + frand01() * 45.0f) * impulse_scale);
        at<int16_t>(fx, tr1::FX_COUNTER)    = 0; // zero counter so engine won't immediately kill or treat as hurt

        for (int s = 0; s < kMaxDebris; ++s) {
            if (!g_rt.debris[s].active) {
                DebrisItem& d = g_rt.debris[s];
                d.active = true;
                d.fx_idx = f0;
                d.frame  = at<int16_t>(fx, tr1::FX_FRAME);
                d.owner  = inst.handle;
                d.ticks  = 0;
                d.spin_x = static_cast<int16_t>((0x380 + static_cast<int>(frand01() * 0x400)) * ((next_rng() & 1u) ? 1 : -1));
                d.spin_z = static_cast<int16_t>((0x200 + static_cast<int>(frand01() * 0x300)) * ((next_rng() & 1u) ? 1 : -1));
                d.resting = false;
                ++active_deb;
                break;
            }
        }
    }

    // Clear detached bits AFTER ExplodingDeath
    inst.health.mesh_bits &= ~detached_mask;
    item_bits = inst.wrecked_shell ? 1u : inst.health.mesh_bits;
}

// ---------------------------------------------------------------------------
// Shared RVA_BODY_PART_CONTROL callback (registered with headshot.cpp)
// ---------------------------------------------------------------------------
bool on_vehicle_body_part(int16_t fxn) {
    if (!g_rt.ready) return false;
    int slot = -1;
    for (int i = 0; i < kMaxDebris; ++i) {
        if (g_rt.debris[i].active && g_rt.debris[i].fx_idx == fxn) { slot = i; break; }
    }
    if (slot < 0) return false;

    DebrisItem& d = g_rt.debris[slot];
    uint8_t* fxs = effects_base();
    if (!fxs) { d.active = false; return false; }
    uint8_t* fx = fxs + static_cast<size_t>(fxn) * tr1::FX_STRIDE;
    if (at<int16_t>(fx, tr1::FX_OBJECT) != tr1::OBJ_BODY_PART || at<int16_t>(fx, tr1::FX_FRAME) != d.frame) {
        d.active = false;
        return false;
    }

    ++d.ticks;
    if (d.ticks > 240) {
        reinterpret_cast<KillFxFn>(g_base + tr1::RVA_KILL_EFFECT)(fxn);
        d.active = false;
        return true;
    }
    if (d.resting) return true;

    at<int16_t>(fx, tr1::FX_ROT_X) = static_cast<int16_t>(at<int16_t>(fx, tr1::FX_ROT_X) + d.spin_x);
    at<int16_t>(fx, tr1::FX_ROT_Z) = static_cast<int16_t>(at<int16_t>(fx, tr1::FX_ROT_Z) + d.spin_z);
    int x = at<int32_t>(fx, tr1::FX_X);
    int y = at<int32_t>(fx, tr1::FX_Y);
    int z = at<int32_t>(fx, tr1::FX_Z);
    int16_t room = at<int16_t>(fx, tr1::FX_ROOM);
    int16_t yaw  = at<int16_t>(fx, tr1::FX_ROT_Y);
    int speed    = at<int16_t>(fx, tr1::FX_SPEED);
    int fall     = at<int16_t>(fx, tr1::FX_FALL_SPEED) + 6;
    if (fall > 150) fall = 150;

    const float rad = ang_rad(yaw);
    int nx = x + whole(std::sin(rad) * speed);
    int nz = z + whole(std::cos(rad) * speed);
    int ny = y + fall;

    int16_t room2 = room;
    int hf = y + 64;
    if (valid_room_index(room2)) {
        const ProbeGuard pg;
        void* fl = GameWorld::sector(nx, ny, nz, &room2);
        hf = fl ? GameWorld::height(fl, nx, ny, nz) : tr1::NO_HEIGHT;
        if (hf == tr1::NO_HEIGHT || hf < y - 128) {
            nx = x; nz = z;
            yaw = static_cast<int16_t>(yaw + 0x8000);
            speed /= 2;
            room2 = room;
            fl = GameWorld::sector(nx, ny, nz, &room2);
            hf = fl ? GameWorld::height(fl, nx, ny, nz) : y + 64;
        }
    }
    if (ny >= hf - 24) {
        ny = hf - 24;
        if (fall > 16) {
            fall = -fall * 2 / 5;
            speed = speed * 3 / 5;
            d.spin_x = static_cast<int16_t>(d.spin_x / 2);
            d.spin_z = static_cast<int16_t>(d.spin_z / 2);
        } else {
            fall = 0;
            speed = speed * 3 / 4;
            if (speed < 3) { speed = 0; d.resting = true; }
        }
    }
    at<int32_t>(fx, tr1::FX_X) = nx;
    at<int32_t>(fx, tr1::FX_Y) = ny;
    at<int32_t>(fx, tr1::FX_Z) = nz;
    at<int16_t>(fx, tr1::FX_ROT_Y) = yaw;
    at<int16_t>(fx, tr1::FX_SPEED) = static_cast<int16_t>(speed);
    at<int16_t>(fx, tr1::FX_FALL_SPEED) = static_cast<int16_t>(fall);
    if (room2 != room) {
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_EFFECT_ROOM)(fxn, room2);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Shared RVA_SKIN_BONES callback (HD 60 fps wheel spin, suspension, missing bone collapse)
// ---------------------------------------------------------------------------
void on_vehicle_skin_bones(uint8_t* item) {
    if (!g_rt.ready || !item) return;
    uint8_t* base_items = items_base();
    if (!base_items) return;
    const ptrdiff_t diff = item - base_items;
    if (diff < 0 || (diff % static_cast<ptrdiff_t>(tr1::ITEM_STRIDE)) != 0) return;
    const int item_idx = static_cast<int>(diff / static_cast<ptrdiff_t>(tr1::ITEM_STRIDE));
    VehicleInstance* inst = g_rt.reg_owner.find_by_item(item_idx);
    if (!inst) return;
    const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
    if (!def) return;

    const int obj_id = at<int16_t>(item, tr1::ITEM_OBJECT);
    if (obj_id < 0 || obj_id > veh::kMaxObjectId) return;
    uint8_t* obj = object_at(obj_id);
    const int n = at<int16_t>(obj, tr1::OBJECT_NMESHES);
    if (n < 2 || n > veh::kMaxBones) return;

    float* out = reinterpret_cast<float*>(g_base + tr1::RVA_SKIN_MATRICES);
    const float* joints = reinterpret_cast<const float*>(g_base + tr1::RVA_SKIN_JOINTS);
    const uint32_t bits = inst->wrecked_shell ? 1u : inst->health.mesh_bits;

    const int nb = at<int32_t>(obj, tr1::OBJECT_SKIN_BONES);
    if (nb > 0 && nb <= tr1::SKIN_MAX_BONES) {
        const int32_t* map = at<int32_t*>(obj, tr1::OBJECT_SKIN_MAP);
        if (map) {
            for (int k = 0; k < nb; ++k) {
                const int m = map[k];
                if (m < 1 || m >= n || ((bits >> m) & 1u)) continue;
                float* b = out + k * 12;
                const float* j = joints + m * 16;
                b[0] = b[1] = b[2] = 0.0f;  b[3] = j[12];
                b[4] = b[5] = b[6] = 0.0f;  b[7] = j[13];
                b[8] = b[9] = b[10] = 0.0f; b[11] = j[14];
            }
        }
        return;
    }
    if (nb != 0) return;

    // Hierarchical 32-bone TR1 meshtree FK directly on RVA_SKIN_MATRICES:
    // animates hinged doors (+ child glass), bonnet, boot (+ child glass/spare wheel),
    // steering wheel, 60 fps interpolated wheel spin/steer/camber/suspension around hub pivots,
    // and collapses detached bones cleanly.
    const int32_t* bones_base = global<const int32_t*>(tr1::RVA_BONES_PTR);
    const int32_t  bone_idx   = at<int32_t>(obj, tr1::OBJECT_BONE_INDEX);
    if (!bones_base || bone_idx < 0) {
        for (int m = 1; m < n && m < tr1::SKIN_MAX_BONES; ++m) {
            if ((bits >> m) & 1u) continue;
            float* b = out + m * 12;
            b[0] = b[1] = b[2] = b[4] = b[5] = b[6] = b[8] = b[9] = b[10] = 0.0f;
        }
        return;
    }

    float local_rot[veh::kMaxBones][3]{};
    float local_trans[veh::kMaxBones][3]{};

    if (!inst->wrecked_shell) {
        const float frac = clampf(static_cast<float>(global<int32_t>(tr1::RVA_FRAME_FRAC)) / 256.0f, 0.0f, 1.0f);

        // Steering wheel bone
        if (def->body.steering_bone > 0 && def->body.steering_bone < n) {
            const float st_rad = inst->sim.steer * (def->body.steering_max_deg * kPi / 180.0f);
            local_rot[def->body.steering_bone][0] = def->body.steering_axis.x * st_rad;
            local_rot[def->body.steering_bone][1] = def->body.steering_axis.y * st_rad;
            local_rot[def->body.steering_bone][2] = def->body.steering_axis.z * st_rad;
        }

        // Wheels: smooth 60 fps interpolated spin + steer + camber + wobble + vertical suspension travel
        const float steer_rad = inst->sim.steer * (def->handling.steer_deg * kPi / 180.0f);
        for (int w = 0; w < def->wheel_count; ++w) {
            const auto& wh = def->wheels[w];
            const float spin = inst->prev_wheel_spin[w] + (inst->sim.wheel_spin[w] - inst->prev_wheel_spin[w]) * frac;
            const float wob  = inst->fx.wobble_amp * std::sin(spin * 2.0f) * 0.14f;
            const float cam  = inst->fx.wheel_camber[w];
            const float yaw  = wh.steers ? (steer_rad + wob) : (wob * 0.5f);
            const float y_off = -(inst->sim.wheel_comp[w] * 0.55f) + inst->fx.wheel_drop[w];
            if (wh.rim_bone > 0 && wh.rim_bone < n) {
                local_rot[wh.rim_bone][0] = spin;
                local_rot[wh.rim_bone][1] = yaw;
                local_rot[wh.rim_bone][2] = cam;
                local_trans[wh.rim_bone][1] = y_off;
            } else if (wh.tyre_bone > 0 && wh.tyre_bone < n) {
                local_rot[wh.tyre_bone][0] = spin;
                local_rot[wh.tyre_bone][1] = yaw;
                local_rot[wh.tyre_bone][2] = cam;
                local_trans[wh.tyre_bone][1] = y_off;
            }
        }

        // Hinged & sliding doors, bonnet, boot/tailgate (child door glass / rear glass / spare follow automatically)
        for (int d = 0; d < def->door_count; ++d) {
            const auto& dr = def->doors[d];
            if (dr.bone <= 0 || dr.bone >= n) continue;
            const float open_f = clampf(inst->door_open[d] + inst->health.door_flap[d], 0.0f, 1.0f);
            if (dr.hinge == veh::HingeKind::Slide) {
                local_trans[dr.bone][2] = -open_f * 380.0f;
            } else if (dr.hinge != veh::HingeKind::None) {
                const float ang = open_f * (dr.open_deg * kPi / 180.0f);
                local_rot[dr.bone][0] = dr.axis.x * ang;
                local_rot[dr.bone][1] = dr.axis.y * ang;
                local_rot[dr.bone][2] = dr.axis.z * ang;
            }
        }

        // Bicycle crank
        if (def->body.crank_bone > 0 && def->body.crank_bone < n) {
            local_rot[def->body.crank_bone][0] = -inst->sim.crank_angle;
        }
    }

    compute_vehicle_skin_matrices(out, n, bones_base + bone_idx, bits, local_rot, local_trans);
}

// ---------------------------------------------------------------------------
// Per-instance 32-bone pose packing + Distance LOD + Burnt-Shell OBJECT_DRAW wrapper
// ---------------------------------------------------------------------------
void fill_pose_cache(VehicleInstance& inst, const veh::VehicleDef& def, int nmeshes, const uint8_t* orig_frame) {
    g_rt.pose_cache.reset(nmeshes, orig_frame);
    if (inst.wrecked_shell) {
        g_rt.pose_cache.commit_duplicate();
        return;
    }

    // Steering wheel bone
    if (def.body.steering_bone > 0 && def.body.steering_bone < nmeshes) {
        const float st_rad = inst.sim.steer * (def.body.steering_max_deg * kPi / 180.0f);
        g_rt.pose_cache.set_bone_rot(def.body.steering_bone,
                                     def.body.steering_axis.x * st_rad,
                                     def.body.steering_axis.y * st_rad,
                                     def.body.steering_axis.z * st_rad);
    }

    // Wheels (rim_bone & tyre_bone; bent suspension camber + wobble)
    const float steer_rad = inst.sim.steer * (def.handling.steer_deg * kPi / 180.0f);
    for (int w = 0; w < def.wheel_count; ++w) {
        const auto& wh = def.wheels[w];
        const float wob = inst.fx.wobble_amp * std::sin(inst.sim.wheel_spin[w] * 2.0f) * 0.14f;
        const float cam = inst.fx.wheel_camber[w];
        const float yaw = wh.steers ? (steer_rad + wob) : wob * 0.5f;
        const float spin = inst.sim.wheel_spin[w];
        if (wh.rim_bone > 0 && wh.rim_bone < nmeshes) {
            g_rt.pose_cache.set_bone_rot(wh.rim_bone, spin, yaw, cam);
        }
        // Child tyre inherits rim rotation in TR1 meshtree (zero local offset keeps them locked)
        if (wh.tyre_bone > 0 && wh.tyre_bone < nmeshes && wh.tyre_bone != wh.rim_bone) {
            g_rt.pose_cache.set_bone_rot(wh.tyre_bone, 0.0f, 0.0f, 0.0f);
        }
    }

    // Hinged doors, bonnet, boot/tailgate (combine open_frac + damage flap oscillation)
    for (int d = 0; d < def.door_count; ++d) {
        const auto& dr = def.doors[d];
        if (dr.bone <= 0 || dr.bone >= nmeshes) continue;
        if (dr.hinge == veh::HingeKind::Slide || dr.hinge == veh::HingeKind::None) continue;
        const float open_f = clampf(inst.door_open[d] + inst.health.door_flap[d], 0.0f, 1.0f);
        const float ang = open_f * (dr.open_deg * kPi / 180.0f);
        g_rt.pose_cache.set_bone_rot(dr.bone, dr.axis.x * ang, dr.axis.y * ang, dr.axis.z * ang);
    }

    // Pedal crank on bicycle
    if (def.body.crank_bone > 0 && def.body.crank_bone < nmeshes) {
        g_rt.pose_cache.set_bone_rot(def.body.crank_bone, -inst.sim.crank_angle, 0.0f, 0.0f);
    }

    g_rt.pose_cache.commit_duplicate();
}

void build_render_item(const VehicleInstance& inst, const veh::VehicleDef& def, VehicleLod lod, VehicleRenderItem& out) {
    out = VehicleRenderItem{};
    out.handle_id       = inst.handle.id;
    out.handle_gen      = inst.handle.gen;
    out.item_idx        = inst.native_item;
    out.object_id       = inst.object_id;
    out.wreck_object_id = inst.wreck_object_id;
    out.is_wreck        = inst.wrecked_shell;
    out.use_paint_tint  = inst.use_paint_tint && !inst.wrecked_shell;
    out.has_roof_tint   = inst.has_roof_paint && !inst.wrecked_shell;
    out.has_rim_tint    = inst.has_rim_paint && !inst.wrecked_shell;
    out.lod             = lod;

    const float frac = clampf(static_cast<float>(global<int32_t>(tr1::RVA_FRAME_FRAC)) / 256.0f, 0.0f, 1.0f);
    out.anchor_x = inst.prev_x + (inst.sim.x - inst.prev_x) * frac;
    out.anchor_y = inst.prev_y + (inst.sim.y - inst.prev_y) * frac;
    out.anchor_z = inst.prev_z + (inst.sim.z - inst.prev_z) * frac;

    for (int c = 0; c < 3; ++c) {
        out.paint[c]      = static_cast<float>(inst.paint[c]) / 255.0f;
        out.roof_paint[c] = static_cast<float>(inst.roof_paint[c]) / 255.0f;
        out.rim_paint[c]  = static_cast<float>(inst.rim_paint[c]) / 255.0f;
    }
    out.dent_count = (inst.health.dent_count > 6) ? 6 : inst.health.dent_count;
    for (int d = 0; d < out.dent_count; ++d) {
        out.dents[d][0] = inst.health.dents[d].local_pos.x;
        out.dents[d][1] = inst.health.dents[d].local_pos.y;
        out.dents[d][2] = inst.health.dents[d].local_pos.z;
        out.dents[d][3] = inst.health.dents[d].depth;
    }
    out.scorch         = clampf(inst.health.scorch, 0.0f, 1.0f);
    out.body_bone_mask = def.body_bone_mask();
    out.mesh_bits      = inst.wrecked_shell ? 1u : inst.health.mesh_bits;
    out.lamp_mask      = inst.fx.lamp_mask;
    out.fire_stage     = static_cast<uint8_t>(inst.health.fire_stage);
    out.fire_intensity = inst.fx.fire_intensity;
    out.unique_anchor  = inst.unique_anchor;

    // Populate open-door trim mask & bounds so accidental underbody floor-pan tris on open doors never protrude
    if (!inst.wrecked_shell && vehicle_door_trim_params(inst.object_id, out.door_trim)) {
        uint32_t dmask = 0u;
        for (int d = 0; d < def.door_count; ++d) {
            const auto& dr = def.doors[d];
            if (dr.kind != veh::DoorKind::Door || dr.bone <= 0 || dr.bone >= 20) continue;
            if (inst.door_open[d] + inst.health.door_flap[d] > 0.01f) {
                dmask |= (1u << dr.bone);
            }
        }
        out.open_door_mask = dmask;
    }

    // Extract Shader 3 (record 1, metal/rims) and Shader 14 (record 2, solid paint) index ranges from OBJECT_HD_MATERIALS
    if (g_base && inst.object_id >= 0 && inst.object_id <= veh::kMaxObjectId && !inst.wrecked_shell) {
        uint8_t* obj = object_at(inst.object_id);
        const int nsh = at<int32_t>(obj, OBJECT_HD_RANGES);
        const uint32_t* mats = at<const uint32_t*>(obj, OBJECT_HD_MATERIALS);
        if (mats && nsh == 4) {
            // Each TRM shader record is 11 x u32 (44 B): [0]=type, [5]=opaque_start, [6]=opaque_count
            if (mats[11 + 0] == 3u) {
                out.rim_idx_start = mats[11 + 5];
                out.rim_idx_count = mats[11 + 6];
            }
            if (mats[22 + 0] == 14u) {
                out.paint_idx_start = mats[22 + 5];
                out.paint_idx_count = mats[22 + 6];
                out.has_shader_ranges = (out.paint_idx_count > 0u);
            }
        }
    }
}

// Per-item cached LOD assignment from pre_tick
VehicleLod g_item_lod[kItemBudgetLimit];

void __fastcall veh_draw_hook(uint8_t* item) {
    if (!item || !g_base) return;
    const int obj_id = at<int16_t>(item, tr1::ITEM_OBJECT);
    if (obj_id < 0 || obj_id > veh::kMaxObjectId) return;
    DrawFn orig = g_rt.orig_draw[obj_id];
    if (!orig) return;

    if (!g_rt.ready) {
        orig(item);
        return;
    }

    uint8_t* base_items = items_base();
    const ptrdiff_t diff = base_items ? (item - base_items) : -1;
    const int item_idx = (diff >= 0 && (diff % static_cast<ptrdiff_t>(tr1::ITEM_STRIDE)) == 0)
                             ? static_cast<int>(diff / static_cast<ptrdiff_t>(tr1::ITEM_STRIDE))
                             : -1;
    VehicleInstance* inst = (item_idx >= 0 && item_idx < kItemBudgetLimit) ? g_rt.reg_owner.find_by_item(item_idx) : nullptr;
    if (!inst) {
        orig(item);
        return;
    }

    VehicleLod lod = g_item_lod[item_idx];
    if (lod == VehicleLod::Hd && !lod_stats().try_claim_hd_slot(item_idx, g_cfg.max_hd_cars)) {
        lod = VehicleLod::Classic;
    }
    lod_stats().record_draw(item_idx, lod, inst->wrecked_shell);
    if (lod == VehicleLod::Culled) return; // Distance-culled (> 120 blocks or off-range)

    const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
    if (!def) {
        orig(item);
        return;
    }
    if (inst->city_thing >= 0 || (inst->bay_index >= 0 && !std::strncmp(inst->def_id, "km_", 3) && city::prop(inst->def_id + 3) >= 0)) return;      // the city draws it (city_cars.cpp), or will in a moment

    uint8_t* obj = object_at(obj_id);
    const int nmeshes = at<int16_t>(obj, tr1::OBJECT_NMESHES);

    // Prepare active draw hint for vehicle_fx_gl.inl
    VehicleRenderItem ri{};
    build_render_item(*inst, *def, lod, ri);
    auto& act = active_draw();
    act.active = (lod == VehicleLod::Hd);
    act.item = ri;

    // Save state to restore unconditionally in __finally
    void*    saved_hd_mesh   = at<void*>(obj, OBJECT_HD_MESH);
    void*    saved_hd_mats   = at<void*>(obj, OBJECT_HD_MATERIALS);
    int16_t  saved_mesh_idx  = at<int16_t>(obj, tr1::OBJECT_MESH_INDEX);
    uint32_t saved_mesh_bits = at<uint32_t>(item, tr1::ITEM_MESH_BITS);
    int16_t  saved_anim      = at<int16_t>(item, tr1::ITEM_ANIM);
    int16_t  saved_frame     = at<int16_t>(item, tr1::ITEM_FRAME);
    uint8_t* anim_ptr_slot   = nullptr;
    uint8_t* saved_frame_ptr = nullptr;

    __try {
        // 1. Compatible padded burnt-shell swap (if wrecked and verified)
        bool swapped_wreck = false;
        if (inst->wrecked_shell && inst->wreck_object_id >= 0 && inst->wreck_object_id <= veh::kMaxObjectId &&
            g_rt.slot_valid[inst->wreck_object_id]) {
            uint8_t* wobj = object_at(inst->wreck_object_id);
            if (at<int16_t>(wobj, tr1::OBJECT_NMESHES) == nmeshes) {
                at<void*>(obj, OBJECT_HD_MESH)           = at<void*>(wobj, OBJECT_HD_MESH);
                at<void*>(obj, OBJECT_HD_MATERIALS)      = at<void*>(wobj, OBJECT_HD_MATERIALS);
                at<int16_t>(obj, tr1::OBJECT_MESH_INDEX) = at<int16_t>(wobj, tr1::OBJECT_MESH_INDEX);
                at<uint32_t>(item, tr1::ITEM_MESH_BITS)  = 1u;
                swapped_wreck = true;
            }
        }
        if (inst->wrecked_shell && !swapped_wreck) {
            at<uint32_t>(item, tr1::ITEM_MESH_BITS) = 1u; // graceful fallback
        }

        // 2. Distance LOD: Classic fallback hides HD mesh pointer during draw so native PHD mesh draws
        if (lod == VehicleLod::Classic) {
            at<void*>(obj, OBJECT_HD_MESH) = nullptr;
        }

        // 3. Dedicated 32-bone VehiclePoseCache (duplicate-frame safe for Classic + HD)
        if (!inst->wrecked_shell && nmeshes >= 2 && nmeshes <= veh::kMaxBones) {
            const bool has_scratch = (g_rt.slot_has_veh2[obj_id] && g_rt.slot_veh2[obj_id].scratch_anim != 0xFFFFu);
            const int use_anim = has_scratch ? static_cast<int>(g_rt.slot_veh2[obj_id].scratch_anim)
                                             : static_cast<int>(saved_anim);
            if (use_anim >= 0) {
                uint8_t* arec = anim_at(use_anim);
                uint8_t* orig_fp = at<uint8_t*>(arec, 0);
                if (orig_fp) {
                    fill_pose_cache(*inst, *def, nmeshes, orig_fp);
                    if (has_scratch && g_rt.slot_veh2[obj_id].frame_bytes == g_rt.pose_cache.frame_bytes()) {
                        // Write directly into GYM.PDP's dedicated 2-frame scratch anim buffer
                        std::memcpy(orig_fp, g_rt.pose_cache.buf, static_cast<size_t>(g_rt.pose_cache.frame_bytes() * 2));
                    } else {
                        anim_ptr_slot = arec;
                        saved_frame_ptr = orig_fp;
                        at<uint8_t*>(arec, 0) = g_rt.pose_cache.buf;
                    }
                    at<int16_t>(item, tr1::ITEM_ANIM)  = static_cast<int16_t>(use_anim);
                    at<int16_t>(item, tr1::ITEM_FRAME) = first_frame(use_anim);
                }
            }
        }

        orig(item);
    } __finally {
        if (anim_ptr_slot && saved_frame_ptr) at<uint8_t*>(anim_ptr_slot, 0) = saved_frame_ptr;
        at<void*>(obj, OBJECT_HD_MESH)           = saved_hd_mesh;
        at<void*>(obj, OBJECT_HD_MATERIALS)      = saved_hd_mats;
        at<int16_t>(obj, tr1::OBJECT_MESH_INDEX) = saved_mesh_idx;
        at<uint32_t>(item, tr1::ITEM_MESH_BITS)  = saved_mesh_bits;
        at<int16_t>(item, tr1::ITEM_ANIM)        = saved_anim;
        at<int16_t>(item, tr1::ITEM_FRAME)       = saved_frame;
        act.active = false;
    }
}

void install_draw_wrapper(int obj_id) {
    if (!g_base || obj_id < 0 || obj_id > veh::kMaxObjectId) return;
    // Never re-wrap an object whose original draw routine is already saved (prevents veh_draw_hook <-> resident_skin::draw recursion!)
    if (g_rt.orig_draw[obj_id] != nullptr) return;
    uint8_t* obj = object_at(obj_id);
    if (!(at<uint16_t>(obj, tr1::OBJECT_FLAGS) & 1)) return;
    void*& slot = at<void*>(obj, tr1::OBJECT_DRAW);
    if (slot && slot != reinterpret_cast<void*>(&veh_draw_hook)) {
        g_rt.orig_draw[obj_id] = reinterpret_cast<DrawFn>(slot);
        slot = reinterpret_cast<void*>(&veh_draw_hook);
    }
}

void uninstall_draw_wrappers() {
    if (!g_base) return;
    for (int oid = 0; oid <= veh::kMaxObjectId; ++oid) {
        if (!g_rt.orig_draw[oid]) continue;
        uint8_t* obj = object_at(oid);
        void*& slot = at<void*>(obj, tr1::OBJECT_DRAW);
        if (slot == reinterpret_cast<void*>(&veh_draw_hook)) {
            slot = reinterpret_cast<void*>(g_rt.orig_draw[oid]);
            g_rt.orig_draw[oid] = nullptr;
        }
        // If another wrapper (e.g. resident_skin::draw) still wraps us, keep orig_draw[oid] intact
        // so pass-through during !g_rt.ready succeeds without breaking the chain or creating a cycle.
    }
}

// ---------------------------------------------------------------------------
// Pre-impact gunfire interception (registered with hitfx.cpp BEFORE g_orig_fire)
// ---------------------------------------------------------------------------
struct LosVec { int32_t x, y, z; int16_t room, pad; };
using LosFn = int(__fastcall*)(LosVec*, LosVec*);
using TargetPosFn = void(__fastcall*)(uint8_t*, LosVec*);

float wall_los_dist(const LosVec& start, float dx, float dy, float dz, float max_d) {
    if (!valid_room_index(start.room)) return max_d;
    const ProbeGuard pg;
    LosVec to = start;
    to.x += whole(dx * max_d);
    to.y += whole(dy * max_d);
    to.z += whole(dz * max_d);
    auto xlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_XLOS);
    auto zlos = reinterpret_cast<LosFn>(g_base + tr1::RVA_ZLOS);
    auto clip = reinterpret_cast<LosFn>(g_base + tr1::RVA_CLIP_TARGET);
    int l2 = 0;
    if (std::abs(to.x - start.x) < std::abs(to.z - start.z)) {
        xlos(const_cast<LosVec*>(&start), &to);
        l2 = zlos(const_cast<LosVec*>(&start), &to);
    } else {
        zlos(const_cast<LosVec*>(&start), &to);
        l2 = xlos(const_cast<LosVec*>(&start), &to);
    }
    if (l2 != 0 && valid_room_index(to.room)) {
        GameWorld::sector(to.x, to.y, to.z, &to.room);
        if (valid_room_index(to.room)) clip(const_cast<LosVec*>(&start), &to);
    }
    const float along = (to.x - start.x) * dx + (to.y - start.y) * dy + (to.z - start.z) * dz;
    return clampf(along, 0.0f, max_d);
}

void break_audio(const VehicleInstance& inst, const veh::VehicleDef& def, const veh::DamageEvents& ev) {
    if (!ev.shattered_glass && !ev.detached_bones && !ev.tyre_burst && !ev.glass_cracked) return;
    const auto parts = veh::break_sounds(def, ev);
    auto play = [&](veh::SoundCue cue, float gain) {
        veh_audio::push_cue_3d(cue, gain, inst.sim.x/1024.f, inst.sim.y/1024.f, inst.sim.z/1024.f);
    };
    if (parts.window) play(veh::SoundCue::GlassShatter, ev.exploded ? .31f : .64f);
    else if (ev.glass_cracked) play(veh::SoundCue::GlassCrack, .52f);
    if (parts.lamp && !ev.exploded) play(veh::SoundCue::LampBreak, .38f);
    if (parts.panel) play(veh::SoundCue::PanelTear, ev.exploded ? .33f : .66f);
    if (ev.tyre_burst && !ev.exploded) play(veh::SoundCue::TyreBurst, .75f);
    if (cfg_testing()) log("veh: break audio inst=%u window=%d crack=%d lamp=%d panel=%d tyre=%d",
        inst.handle.id, parts.window, ev.glass_cracked, parts.lamp, parts.panel, ev.tyre_burst);
}

void handle_damage_events(VehicleInstance& inst, const veh::VehicleDef& def, const veh::DamageEvents& ev) {
    break_audio(inst, def, ev);
    const float bx = inst.sim.x / 1024.0f, by = inst.sim.y / 1024.0f, bz = inst.sim.z / 1024.0f;
    if (ev.detached_bones) {
        spawn_detached_debris(inst, ev.detached_bones, ev.exploded ? 1.6f : 1.0f);
    }
    if (ev.shattered_glass) {
        inst.health.mesh_bits &= ~ev.shattered_glass;
        for (int k = 0; k < 10; ++k) {
            emit_particle(FxSpriteKind::Spark,
                          inst.sim.x + (frand01() - 0.5f) * 350.0f,
                          inst.sim.y - def.body.height * 0.7f,
                          inst.sim.z + (frand01() - 0.5f) * 350.0f,
                          (frand01() - 0.5f) * 28.0f, -15.0f - frand01() * 20.0f, (frand01() - 0.5f) * 28.0f,
                          24.0f, -0.5f, 0.85f, 0.94f, 1.0f, 0.9f, 18);
        }
    }
    sync_native_item_mesh_bits_seh(inst);
    if (ev.sparks) {
        for (int k = 0; k < 6; ++k) {
            emit_particle(FxSpriteKind::Spark,
                          inst.sim.x + (frand01() - 0.5f) * 240.0f,
                          inst.sim.y - 160.0f,
                          inst.sim.z + (frand01() - 0.5f) * 240.0f,
                          (frand01() - 0.5f) * 36.0f, -18.0f - frand01() * 24.0f, (frand01() - 0.5f) * 36.0f,
                          22.0f, -0.6f, 1.0f, 0.76f, 0.28f, 1.0f, 14);
        }
    }
    if (ev.started_engine_fire || ev.started_full_fire || ev.fuel_ignited) {
        veh_audio::push_cue_3d(veh::SoundCue::FireRoar, ev.started_full_fire ? 1.0f : 0.7f, bx, by, bz);
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord && !g_rt.pop_coord->needs_recovery()) {
            const scale::EntityId eid =
                scale::population_manager().find_entity_by_external_handle(inst.handle.id, inst.handle.gen);
            if (eid != scale::INVALID_ID) {
                (void)scale::population_manager().add_pin_flags(eid, scale::PIN_VEHICLE_HAZARD);
            }
        }
#endif
    }
    if (ev.exploded) {
        bool perm_loss = false;
        bool wrecked_ok = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord) {
            wrecked_ok = g_rt.pop_coord->mark_instance_wrecked_coordinated(inst.handle, &g_rt.garage, &perm_loss);
        } else
#endif
        {
            wrecked_ok = g_rt.reg_owner.mark_instance_wrecked(inst.handle, &g_rt.garage, &perm_loss);
        }
        if (!wrecked_ok) {
            log("vehicles: wreck transition refused for inst=%u; suppressing blast side effects", inst.handle.id);
            return;
        }
        sync_native_item_mesh_bits_seh(inst);

        veh_audio::push_cue_3d(veh::SoundCue::ExplosionBoom, 1.0f, bx, by, bz);
        if(inst.room==253) fight::shock(outcry::Blast,inst.sim.x-city::kX*1024.f,inst.sim.z-city::kZ*1024.f); // CRY
        veh::apply_blast_impulse(inst.sim, -ev.blast_lift, (frand01() - 0.5f) * 14.0f, (frand01() - 0.5f) * 14.0f);
        if (inst.room != 253) camera_kick(2.0); // GUNS
        for (int k = 0; k < 28; ++k) {
            emit_particle(k < 14 ? FxSpriteKind::Fireball : FxSpriteKind::Smoke,
                          inst.sim.x + (frand01() - 0.5f) * 420.0f,
                          inst.sim.y - 180.0f - frand01() * 280.0f,
                          inst.sim.z + (frand01() - 0.5f) * 420.0f,
                          (frand01() - 0.5f) * 48.0f, -20.0f - frand01() * 38.0f, (frand01() - 0.5f) * 48.0f,
                          k < 14 ? 260.0f : 220.0f, 14.0f,
                          k < 14 ? 1.0f : 0.14f, k < 14 ? 0.52f : 0.14f, k < 14 ? 0.12f : 0.14f,
                          0.95f, k < 14 ? 26 : 65);
        }

        // Notify world (bystanders scatter / ragdoll in quest.cpp)
        g_rt.events.push({veh::VehEventKind::Explosion, inst.native_item, -1,
                          inst.sim.x, inst.sim.y, inst.sim.z, ev.blast_radius});

        // Bounded chain-reaction blast to adjacent vehicles (max 1 explosion per wreck enforced by exploded_once)
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            VehicleInstance* other = g_rt.reg_owner.slot(i);
            if (!other || !other->active || other->suspended || other->handle == inst.handle) continue;
            const veh::VehicleDef* odef = g_rt.defs.find(other->def_id);
            if (!odef) continue;
            const float d_blk = std::hypot(other->sim.x - inst.sim.x, other->sim.z - inst.sim.z) / 1024.0f;
            if (d_blk <= ev.blast_radius) {
                const auto cev = veh::apply_blast_source(other->health, *odef, other->upgrades,
                                                         d_blk, ev.blast_radius, ev.blast_damage);
                break_audio(*other, *odef, cev);
                if (cev.detached_bones) spawn_detached_debris(*other, cev.detached_bones, 1.0f);
                if (cev.shattered_glass) {
                    other->health.mesh_bits &= ~cev.shattered_glass;
                }
                sync_native_item_mesh_bits_seh(*other);
            }
        }

        // Distance-falloff blast damage to Lara (respecting god_mod.on & fireproof_mod.on)
        if (uint8_t* lara = tr1::lara_item()) {
            const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
            const float lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
            const float d_blk = std::hypot(lx - inst.sim.x, lz - inst.sim.z) / 1024.0f;
            const bool inside = (g_rt.phase == RidePhase::Driving && g_rt.player_veh == inst.handle);
            if (!god_mod.on && (inside || d_blk < ev.blast_radius)) {
                int dmg = 0;
                if (inside) {
                    dmg = 1000;
                } else if (!fireproof_mod.on) {
                    const float falloff = clampf(1.0f - d_blk / ev.blast_radius, 0.0f, 1.0f);
                    dmg = static_cast<int>(std::lround(ev.blast_damage * falloff * falloff));
                    if (d_blk >= 2.5f && dmg > 450) dmg = 450; // survivable past 2.5 blocks
                }
                int16_t& hp = at<int16_t>(lara, tr1::ITEM_HITPOINTS);
                hp = static_cast<int16_t>((std::max)(0, static_cast<int>(hp) - dmg));
            }
        }

        if (!save_garage()) {
            log("vehicles: save_garage failed after wreck inst=%u; queued retry", inst.handle.id);
        }
    }
}

// What a bullet knocks out of the thing it meets: a spark, dust, a few chips. at, n: city axes, n away from the thing.
void chips(const float at_[3], const float n[3], int matter) {
    const bool steel = matter == cityphys::STEEL, glass = matter == cityphys::GLASS;
    const float x = at_[0] + n[0] * 8 + city::kX * 1024.0f, y = 2560.0f - at_[1] - n[1] * 8, z = at_[2] + n[2] * 8 + city::kZ * 1024.0f;
    if (steel || glass || matter == cityphys::STONE || matter == cityphys::BRICK) {
        const float g = glass ? 0.94f : 0.76f, b = glass ? 1.0f : 0.28f;
        for (int k = 0; k < (steel ? 4 : glass ? 5 : 1); ++k)
            emit_particle(FxSpriteKind::Spark, x, y, z, n[0] * 14.0f + (frand01() - 0.5f) * 24.0f, -n[1] * 14.0f - frand01() * 14.0f,
                          n[2] * 14.0f + (frand01() - 0.5f) * 24.0f, 13.0f, -0.6f, 1.0f, g, b, 1.0f, 9);
        if (steel || glass) return;
    }
    const float* c;
    static const float stone[3] = {.60f, .58f, .54f}, brick[3] = {.52f, .36f, .28f}, wood[3] = {.44f, .33f, .21f}, earth[3] = {.33f, .29f, .22f}, pale[3] = {.55f, .55f, .53f};
    c = matter == cityphys::STONE ? stone : matter == cityphys::BRICK ? brick : matter == cityphys::WOOD ? wood :
        matter == cityphys::EARTH || matter == cityphys::LEAVES ? earth : pale;
    for (int k = 0; k < 3; ++k)
        emit_particle(FxSpriteKind::Dust, x, y, z, n[0] * (5.0f + 5.0f * k) + (frand01() - 0.5f) * 7.0f, -n[1] * 6.0f - frand01() * 5.0f,
                      n[2] * (5.0f + 5.0f * k) + (frand01() - 0.5f) * 7.0f, 16.0f + 9.0f * k, 4.0f, c[0], c[1], c[2], 0.5f, 13 + 3 * k);
}

// Her shots in Kingsmere: the first thing in the way takes the bullet, be it a car on the move, somebody (city_episode.inl
// sees to him), a prop or a wall. What is loose is pushed, what stands gives a spark or dust and the sound of its matter,
// cars get holes and lose panes and lamps, and everybody near has heard it. Returns how far the bullet got.
float city_shot(const LosVec& s, float dx, float dy, float dz, float reach, int weapon) {
    if (s.z < 0) return reach;
    const float from[3] = {s.x - city::kX * 1024.0f, 2560.0f - s.y, s.z - city::kZ * 1024.0f}, way[3] = {dx, -dy, dz};
    const int32_t now = global<int32_t>(tr1::RVA_LEVEL_TIMER);
    cityphys::Ray r;
    float end = reach;
    if (s.z >= city::kZ * 1024) {                                                       // not out on the A37
        const float to[3] = {from[0] + way[0] * reach, from[1] + way[1] * reach, from[2] + way[2] * reach};
        r = cityphys::ray(from, to);
        if (r.hit) end = r.t * reach;
        const float somebody = mindplay::person_ahead(from, way, end);
        if (somebody < end) { end = somebody; r.hit = false; }
    }
    static const float kPower[5] = {4, 4, 8, 3, 3.5f};                                  // kg m/s: pistols, magnums, uzis, a pellet
    const float power = kPower[weapon >= 1 && weapon <= 4 ? weapon : 0];
    static int32_t said = -1;
    static int said_of = -1;
    const auto sound = [&](const float* at_, int matter, float mass, int thing) {       // six pellets in a wall are one blow
        if (said == now && said_of == matter) return;
        said = now; said_of = matter;
        citysound::hit(at_, uint8_t(matter), power * 8, mass, false, thing);
    };
    const int article = s.z >= city::kZ * 1024 ? loose::trace(from, way, end) : -1;
    if (city::life_shot(from, way, end)) {
        const float at_[3] = {from[0] + way[0] * end, from[1] + way[1] * end, from[2] + way[2] * end}, back[3] = {-way[0], -way[1], -way[2]};
        chips(at_, back, cityphys::STEEL);
        sound(at_, cityphys::STEEL, 1200, -1);
    } else if (article >= 0) loose::shot(article, way, power);
    else if (r.hit && r.kind != cityphys::GROUND) {                                     // the ground answers as the game has it
        const bool prop = r.kind == cityphys::PROP, car = prop && city::car_shot(r.index, r.at, way);
        const bool gave = prop && !car && cityphys::shot(r.index, r.at, way, power);
        chips(r.at, r.normal, r.matter);
        sound(r.at, r.matter, car ? 1200.0f : gave ? 30.0f : 100.0f, prop ? r.index : -1);
        if (cfg_testing()) log("city: her shot (%d) met kind %d row %d matter %d at %.0f%s", weapon, int(r.kind), r.index, r.matter, end, car ? ", a car" : gave ? ", it gave" : "");
    }
    static int32_t last = 0;
    if (now - last < 20 && now >= last && s.z >= city::kZ * 1024) return end;
    last = now;
    city::alarm(static_cast<float>(s.x), static_cast<float>(s.z), 45 * 1024.0f);
    return end;
}

// GUNS: the same vehicle damage after either first-contact test.
void damage_at(const GunHitResult& hit,int weapon,float wx,float wz) {
    // Apply gunfire damage to struck vehicle
    if (VehicleInstance* inst = g_rt.reg_owner.find(hit.handle)) {
        if (const veh::VehicleDef* def = g_rt.defs.find(inst->def_id)) {
            const float cal = (weapon == 2) ? 28.0f : (weapon == 3) ? 9.0f : (weapon == 4) ? 14.0f : 12.0f;
            const auto ev = veh::apply_gunshot(inst->health, *def, inst->upgrades, hit.local_hit, cal);
            handle_damage_events(*inst, *def, ev);
            sync_native_item_mesh_bits_seh(*inst);
            // Also ignite nearby petrol trail at impact point
            if (veh::ignite_fuel_trail(inst->health, wx, wz, 220.0f)) {
                veh_audio::push_cue_3d(veh::SoundCue::FireRoar, 0.85f, wx / 1024.0f,
                                       inst->sim.y / 1024.0f, wz / 1024.0f);
            }
            if (inst->bay_index >= 0) {
                veh::garage_sync_deployed_gen(g_rt.garage, inst->bay_index, inst->bay_gen, *def, inst->health,
                                              inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw, inst->room,
                                              veh::garage_bay_at(inst->sim.x, inst->sim.z, inst->room) < 0);
            }
        }
    }
}

bool on_vehicle_shot(int weapon, uint8_t* target, uint8_t* src, const int16_t* angles, uintptr_t ret) {
    if (!g_rt.ready || g_rt.level != 0 || !is_active_tr1_gameplay() || !angles) return false;
    if (pop_recovery_pending()) return false;
    uint8_t* lara = tr1::lara_item();
    if (!lara || src != lara) return false; // only intercept Lara's own shots!
    if (weapon < 1 || weapon > tr1::WEAPON_COUNT) return false;

    // Check real TR1 ammo offsets BEFORE intercepting (let g_orig_fire handle empty click when ammo <= 0)
    uint8_t* info = tr1::lara_info();
    int32_t* ammo_ptr = nullptr;
    if (info) {
        if (weapon == 2) ammo_ptr = &at<int32_t>(info, tr1::INFO_MAGNUM_AMMO);
        else if (weapon == 3) ammo_ptr = &at<int32_t>(info, tr1::INFO_UZI_AMMO);
        else if (weapon == 4) ammo_ptr = &at<int32_t>(info, tr1::INFO_SHOTGUN_AMMO);
        if (ammo_ptr && *ammo_ptr <= 0) return false;
    }

    const int32_t lx = at<int32_t>(lara, tr1::ITEM_POS_X);
    const int32_t ly = at<int32_t>(lara, tr1::ITEM_POS_Y);
    const int32_t lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
    const int16_t lroom = at<int16_t>(lara, tr1::ITEM_ROOM);
    if (!valid_room_index(lroom)) return false;
    const LosVec start{lx, ly - tr1::GUN_HEIGHT, lz, lroom, 0};

    // Apply WEAPON_INFO WI_ACCURACY spread (matching FireWeapon so shotgun pellets spread naturally)
    uint8_t* winfo = g_base + tr1::RVA_WEAPON_TABLE + static_cast<size_t>(weapon - 1) * tr1::WEAPON_STRIDE;
    const int16_t acc = at<int16_t>(winfo, tr1::WI_ACCURACY);
    const int16_t syaw = (acc > 0) ? static_cast<int16_t>((frand01() - 0.5f) * static_cast<float>(acc)) : 0;
    const int16_t spitch = (acc > 0) ? static_cast<int16_t>((frand01() - 0.5f) * static_cast<float>(acc)) : 0;

    const float yaw   = ang_rad(static_cast<int16_t>(angles[0] + syaw));
    const float pitch = ang_rad(static_cast<int16_t>(angles[1] + spitch));
    const float dx = std::sin(yaw) * std::cos(pitch);
    const float dy = -std::sin(pitch);
    const float dz = std::cos(yaw) * std::cos(pitch);

    const float max_range = 16384.0f;
    float wall_d = wall_los_dist(start, dx, dy, dz, max_range);
    float target_d = max_range;
    if (target) {
        LosVec c{};
        reinterpret_cast<TargetPosFn>(g_base + tr1::RVA_TARGET_POS)(target, &c);
        const float td = (c.x - start.x) * dx + (c.y - start.y) * dy + (c.z - start.z) * dz;
        if (td > 0.0f && td < target_d) target_d = td;
    }

    // In the streets the game knows nothing but a floor, and for it the seat of the bench before her is one: what is in
    // the way there city_shot() knows better.
    constexpr int kStreets = 253;                           // city_world.cpp's room
    const bool street = lroom == kStreets && lz > city::kZ * 1024 && cityphys::ready();
    const float limit_d = (std::min)(street ? max_range : wall_d, target_d);
    const GunHitResult hit = g_rt.reg_owner.ray_test(
        static_cast<float>(start.x), static_cast<float>(start.y), static_cast<float>(start.z),
        dx, dy, dz, limit_d);
    const float reach = hit.hit ? hit.dist : limit_d;
    if (city_shot(start, dx, dy, dz, reach, weapon) < reach - 1.0f || !hit.hit) return false;

    // Intercepted! Consume real ammo cleanly (pistols are unlimited) and flash ONLY the firing arm
    if (ammo_ptr && *ammo_ptr > 0) --(*ammo_ptr);
    if (info) {
        const uintptr_t rva = (g_base && ret >= reinterpret_cast<uintptr_t>(g_base))
                                  ? (ret - reinterpret_cast<uintptr_t>(g_base))
                                  : 0;
        if (weapon == 4 || rva == tr1::RVA_FIRE_RET_RIGHT || rva != tr1::RVA_FIRE_RET_LEFT) {
            at<int16_t>(info, tr1::INFO_RIGHT_FLASH) = 3;
        } else {
            at<int16_t>(info, INFO_LEFT_FLASH) = 3;
        }
    }

    // Play the weapon's native gunshot sample via SoundEffect (RVA_SOUND_EFFECT)
    const int16_t sample = at<int16_t>(winfo, tr1::WI_SAMPLE);
    if (sample >= 0) {
        const int32_t pos3[3] = {lx, ly - tr1::GUN_HEIGHT, lz};
        reinterpret_cast<SoundFxFn>(g_base + tr1::RVA_SOUND_EFFECT)(sample, pos3, 0);
    }

    damage_at(hit,weapon,float(start.x)+dx*hit.dist,float(start.z)+dz*hit.dist);

    // Clipped gunfire air wake
    if (gunfire_air_wanted()) {
        const float muzzle[3] = {static_cast<float>(start.x), static_cast<float>(start.y), static_cast<float>(start.z)};
        const float dir[3] = {dx, dy, dz};
        gunfire_air(weapon, muzzle, dir, hit.dist);
    }

    return true;
}

// ---------------------------------------------------------------------------
// Narrow Dismount Recovery & Bail-Out
// ---------------------------------------------------------------------------
void stand_lara_clean(uint8_t* lara) {
    at<int16_t>(lara, tr1::ITEM_ANIM)       = ANIM_STOP;
    at<int16_t>(lara, tr1::ITEM_FRAME)      = first_frame(ANIM_STOP);
    at<int16_t>(lara, tr1::ITEM_STATE)      = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_GOAL)       = tr1::AS_STOP;
    at<int16_t>(lara, tr1::ITEM_ROT_X)      = 0;
    at<int16_t>(lara, ITEM_ROT_Z)           = 0;
    at<int16_t>(lara, tr1::ITEM_SPEED)      = 0;
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(lara, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    uint8_t* info = tr1::lara_info();
    if (info) {
        at<int16_t>(info, tr1::INFO_GUN_STATUS) = 0;
        std::memset(info + INFO_HEAD_Y, 0, 12);
    }
    uint8_t* iface = global<uint8_t*>(tr1::RVA_IFACE_PTR);
    if (iface) at<int32_t>(iface, IFACE_VEHICLE) = 0;
}

void set_vehicle_flag(bool on) {
    uint8_t* iface = global<uint8_t*>(tr1::RVA_IFACE_PTR);
    if (iface) at<int32_t>(iface, IFACE_VEHICLE) = on ? 1 : 0;
}

void set_vehicle_camera(bool on, float car_yaw) {
    if (on == g_rt.chase_cam_on) {
        set_vehicle_flag(on);
        return;
    }
    set_vehicle_flag(on);
    g_rt.chase_cam_on = on;
    if (is_modern_controls()) {
        int16_t* yaw = &global<int16_t>(tr1::RVA_MOVE_REF_YAW);
        if (on) {
            // Preserve current world camera angle as car-relative offset (zero snap), then blend behind car.
            float rel = ang_rad(yaw[0]) - car_yaw;
            while (rel >  kPi) rel -= 2.0f * kPi;
            while (rel < -kPi) rel += 2.0f * kPi;
            yaw[0] = yaw[1] = ang_units(rel);
            g_rt.cam_recenter_blend = true;
        } else {
            yaw[0] = yaw[1] = ang_units(car_yaw + ang_rad(yaw[0]));
            g_rt.cam_recenter_blend = false;
        }
        g_rt.mouse_yaw = yaw[0];
        g_rt.mouse_still = 0;
    }
    if (on) {
        const float cur_d = static_cast<float>(global<int32_t>(RVA_CAMERA_DISTANCE));
        if (g_rt.cam_dist_cur<=1536.f)
            g_rt.cam_dist_cur = (cur_d >= 900.0f && cur_d <= 3600.0f) ? cur_d : 1536.0f;
    }
}

// Write a 15-joint GYM.MOT street::Frame directly into dedicated 2-frame rider scratch anim 1408
// (matching cycle.inl), so DrawLara renders it natively in HD & Classic regardless of [facing] split.
bool write_rider_scratch_frame(uint8_t* lara, const street::Frame& f) {
    if (!lara || !g_base || f.n != 15) return false;
    uint8_t* arec = anim_at(RIDER_SCRATCH_ANIM);
    uint8_t* data = at<uint8_t*>(arec, 0);
    const int16_t first = first_frame(RIDER_SCRATCH_ANIM);
    const int16_t last  = at<int16_t>(arec, tr1::ANIM_FRAME_END);
    if (!data || first != last || at<int16_t>(data, 18) != 15) return false;
    std::memcpy(data, &f, 80);
    std::memcpy(data + 80, &f, 80);
    at<int16_t>(lara, tr1::ITEM_ANIM)  = static_cast<int16_t>(RIDER_SCRATCH_ANIM);
    at<int16_t>(lara, tr1::ITEM_FRAME) = first;
    at<int16_t>(lara, tr1::ITEM_STATE) = 85;
    at<int16_t>(lara, tr1::ITEM_GOAL)  = 85;
    return true;
}

// Check if doorway on `side` (-1 left, +1 right) has valid walkable floor and headroom to step out.
bool car_door_side_clear(const VehicleInstance& inst, const veh::VehicleDef& def, int side, float* out_floor_y = nullptr) {
    if (!valid_room_index(inst.room)) return true;
    const CarSeatRig rig = car_seat_rig(inst.object_id, &def);
    const float cs = std::cos(inst.sim.yaw), sn = std::sin(inst.sim.yaw);
    const float lat = static_cast<float>(side < 0 ? -1 : 1) * rig.entry_x;
    const float dx = inst.sim.x + cs * lat + sn * rig.entry_z;
    const float dz = inst.sim.z - sn * lat + cs * rig.entry_z;

    GameWorld gw(static_cast<int16_t>(inst.room), inst.sim.x, inst.sim.y, inst.sim.z, 760);
    gw.vehicleItem = inst.native_item;
    gw.ignoreFleet = false;
    float pdx = 0.0f, pdz = 0.0f;
    if (gw.solid(dx, inst.sim.y, dz, &pdx, &pdz) || !city::free_spot(dx, inst.sim.y, dz)) return false;

    const bike::Ground g = gw.at(dx, inst.sim.y, dz);
    if (g.wall || std::fabs(g.floor - inst.sim.y) > 240.0f) return false;
    if (out_floor_y) *out_floor_y = g.floor;
    return true;
}

// Only the seated passenger is reserved until the approach commits.
// A cancelled approach must leave the same driver in the same car.
void cancel_exchange() {
    grip::set(0);
    auto& s=street::state();
    g_rt.exchange_side=0;
    if(!s.modernTransfer)return;
    if(street::fleet(s.active))s.parked[s.active]=false;
    s.active=-1;
    street::doorsShut();
}

// Sample once at commitment. Both actors share this plane while the car is stopped.
motionkit::RoadGrade doorway_road(const VehicleInstance& car,const veh::VehicleDef& def) {
    if(!valid_room_index(car.room))return {};
    const auto& p=car.sim;
    Tr1VehicleWorld world(int16_t(car.room),p.x,p.y,p.z,car.handle,car.native_item,
                          def.body.half_width,def.body.front);
    veh::SimState placed{};
    veh::place(placed,world,def,p.x,p.y,p.z,p.yaw);
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    return motionkit::roadGrade(placed.pitch,placed.roll,[&](float u,float v){
        const auto g=world.at(p.x+c*u+s*v,p.y,p.z-s*u+c*v);
        return g.wall?9999.f:g.floor-p.y;
    });
}

bool driver_path_clear(const VehicleInstance& car,bool paired,const motionkit::RoadGrade& road) {
    if(!valid_room_index(car.room))return false;
    const auto& p=car.sim;
    GameWorld w(int16_t(car.room),p.x,p.y,p.z,800);
    w.vehicleItem=car.native_item;
    const float cs=std::cos(p.yaw),sn=std::sin(p.yaw);
    const auto b=street::spec(car.object_id);
    for(int k=0;k<=(paired?motionkit::exchangeEnd:8);++k){
        const auto a=motionkit::sampleExchange(float(k),car.object_id).driver.origin;
        if(paired && a.x<436)continue;
        const float u=paired?a.x:520+(b.door+300-520)*k/8;
        const float v=paired?a.z:52+(b.seat+311-52)*street::ramp(float(k),4,8);
        const float x=p.x+cs*u+sn*v, z=p.z-sn*u+cs*v;
        const auto g=w.at(x,p.y,z);
        float dx=0,dz=0;
        const float expected=road.valid?road.height({u,0,v}):0;
        if(g.wall || std::fabs(g.floor-p.y)>400 || std::fabs(g.floor-p.y-expected)>120 ||
           w.solid(x,g.floor,z,&dx,&dz))return false;
    }
    return true;
}

// Her ride is over; where she stands is the caller's business.
void ride_over(uint8_t* lara, VehicleInstance& inst, const veh::VehicleDef& def) {
    for (int d = 0; d < def.door_count; ++d) inst.door_open[d] = 0.0f;
    inst.sim.speed = inst.sim.vx = inst.sim.vz = 0.0f;
    set_vehicle_camera(false, inst.sim.yaw);
    stand_lara_clean(lara);
    inst.occupied_by_player = false;
    if (street::state().ready) {
        street::state().rider = {};
        if (street::fleet(inst.native_item)) street::state().parked[inst.native_item] = true;
    }
    sync_instance_role_to_pop(inst, false, true);
    if (inst.bay_index >= 0) {
        veh::garage_sync_deployed_gen(g_rt.garage, inst.bay_index, inst.bay_gen, def, inst.health,
                                      inst.sim.x, inst.sim.y, inst.sim.z, inst.sim.yaw, inst.room,
                                      veh::garage_bay_at(inst.sim.x, inst.sim.z, inst.room) < 0);
        save_garage();
    }
    rest_boarding();
    g_rt.last_exited_veh = inst.handle;
    g_rt.log_exit_done = true;
    g_rt.player_veh = VehicleHandle{};
    g_rt.phase = RidePhase::Idle;
    g_rt.want_stop_exit = false;
    g_rt.has_last_drive_frame = false;
}
// Wedged in: neither door opens. The second time she asks she gets out all the same, through a window for all we know: it goes
// dark, and she stands beside it where there is room.
void out_in_the_dark() {
    VehicleInstance* const inst = g_rt.reg_owner.find(g_rt.player_veh);
    const veh::VehicleDef* const def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
    if (def && tr1::lara_item()) ride_over(tr1::lara_item(), *inst, *def);
}
bool room_round(float x, float y, float z, int room, int item, float from, Carry& c) {
    GameWorld w(static_cast<int16_t>(room), x, y, z, 760);
    w.vehicleItem = item;
    for (float r = from; r < from + 4600; r += 170) for (int k = 0; k < 16; ++k) {
        const float a = k * 0.3926991f, px = x + r * std::sin(a), pz = z + r * std::cos(a);
        const bike::Ground g = w.at(px, y, pz);
        float dx = 0, dz = 0;
        if (g.wall || g.steep || std::fabs(g.floor - y) > 420 || w.solid(px, g.floor, pz, &dx, &dz) || !city::open_spot(px, g.floor, pz)) continue;
        c.x = px / 1024; c.z = pz / 1024; c.y = whole(g.floor); c.yaw = a * 180.0f / kPi;
        return true;
    }
    return false;
}
int g_asked_at = -100000;                           // when a door last refused her
bool climbs_out(const VehicleInstance& car, const veh::VehicleDef& def) {
    const int now = static_cast<int>(g_rt.tick), since = now - g_asked_at;
    g_asked_at = now;
    if (since < 0 || since > 450) return false;     // fifteen seconds
    Carry c;
    if (!room_round(car.sim.x, car.sim.y, car.sim.z, car.room, car.native_item, def.body.half_width + 260, c)) return false;
    c.in_the_dark = &out_in_the_dark;
    c.words = quest_in_korean() ? L"\ucc3d\ubb38\uc73c\ub85c \ube60\uc838\ub098\uc654\ub2e4. \ucc28\ub294 \uc6c0\uc9c1\uc77c \uc0dd\uac01\uc774 \uc5c6\ub2e4." : L"Out through the window. The car stays where it is.";
    g_asked_at = -100000;
    return quest_carry(c);
}
int clear_exit(const VehicleInstance& car,const veh::VehicleDef& def) {
    if(car_door_side_clear(car,def,1))return 1;
    if(car_door_side_clear(car,def,-1))return -1;
    if(!quest_carrying() && !climbs_out(car,def))street::state().blocked=1;
    return 0;
}

void update_lara_room(uint8_t* lara) {
    reinterpret_cast<UpdateRoomFn>(g_base + RVA_UPDATE_ROOM)(lara, 0);
}

void recover_mounted_save(uint8_t* lara) {
    if (!lara || pop_recovery_pending()) return;
    const ProbeGuard pg;
    const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
    const float ly = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y));
    const float lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    if (valid_room_index(room)) {
        const float yaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
        for (float off : {0.0f, 512.0f, -512.0f, 768.0f}) {
            const int tx = whole(lx + std::cos(yaw) * off);
            const int tz = whole(lz - std::sin(yaw) * off);
            int16_t r = room;
            void* sec = GameWorld::sector(tx, whole(ly) - 384, tz, &r);
            if (!sec || !valid_room_index(r)) continue;
            const int fl = GameWorld::height(sec, tx, whole(ly) - 384, tz);
            const int ce = world_ceiling(sec, tx, whole(ly) - 384, tz);
            if (fl == tr1::NO_HEIGHT || (ce != tr1::NO_HEIGHT && fl - ce < 760)) continue;
            uint8_t* rooms = tr1::rooms();
            if (rooms && (at<uint16_t>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE, tr1::ROOM_FLAGS) & kRoomUnderwater))
                continue;
            at<int32_t>(lara, tr1::ITEM_POS_X) = tx;
            at<int32_t>(lara, tr1::ITEM_POS_Y) = fl;
            at<int32_t>(lara, tr1::ITEM_POS_Z) = tz;
            break;
        }
    }
    stand_lara_clean(lara);
    update_lara_room(lara);
    log("vehicles: recovered mounted save cleanly beside vehicle");
}

void trigger_bail_out(uint8_t* lara) {
    VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
    if (!inst || !lara) return;
    const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
    if (!def) return;

    // 1. Snap exit door wide open (door_fr fallback door_fl)
    int side = 1;
    for (int d = 0; d < def->door_count; ++d) {
        if (def->doors[d].board_side == 1 && inst->health.door_hp[d] > 0.0f) {
            inst->door_open[d] = 1.0f;
            side = 1;
            break;
        }
    }
    if (side == 1 && valid_room_index(inst->room)) {
        const ProbeGuard pg;
        const float cx = std::cos(inst->sim.yaw), sz = std::sin(inst->sim.yaw);
        const float rx = inst->sim.x + cx * (def->body.half_width + 200.0f);
        const float rz = inst->sim.z - sz * (def->body.half_width + 200.0f);
        int16_t r = static_cast<int16_t>(inst->room);
        void* sec = GameWorld::sector(whole(rx), whole(inst->sim.y) - 256, whole(rz), &r);
        if (!sec || GameWorld::height(sec, whole(rx), whole(inst->sim.y) - 256, whole(rz)) == tr1::NO_HEIGHT) {
            side = -1;
            for (int d = 0; d < def->door_count; ++d) {
                if (def->doors[d].board_side == -1) inst->door_open[d] = 1.0f;
            }
        }
    }

    // 2. Put empty vehicle into natural coasting
    const float bias = (inst->sim.steer != 0.0f) ? (inst->sim.steer * 0.12f) : ((frand01() - 0.5f) * 0.16f);
    veh::begin_empty_coast(inst->sim, bias);
    inst->occupied_by_player = false;
    if (street::state().ready) {
        street::state().rider = {};
        if (street::fleet(inst->native_item)) street::state().parked[inst->native_item] = true;
    }
    sync_instance_role_to_pop(*inst, false, true);
    g_rt.player_veh = VehicleHandle{};
    g_rt.want_stop_exit = false;
    set_vehicle_camera(false, inst->sim.yaw);

    // 3. Eject Lara laterally +75 u clear of sill with 75% forward velocity
    const float spd = speeds::old(std::fabs(inst->sim.speed));    // what it does to her; and she tumbles no farther than a fifth beyond of old
    const float soft = (std::min)(1.0f, speeds::old(1.0f) * 1.2f);
    const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
    const float lat = static_cast<float>(side) * (def->body.half_width + 75.0f);
    BailState& b = g_rt.bail;
    b = BailState{};
    b.active = true;
    b.ticks = 0;
    b.phase = 0;
    b.side = side;
    b.x = inst->sim.x + cs * lat;
    b.y = inst->sim.y;
    b.z = inst->sim.z - sn * lat;
    b.vx = inst->sim.vx * 0.75f * soft + cs * static_cast<float>(side) * 14.0f;
    b.vz = inst->sim.vz * 0.75f * soft - sn * static_cast<float>(side) * 14.0f;
    b.yaw = inst->sim.yaw;
    b.launch_speed = spd;
    b.use_ragdoll = (spd > 110.0f);

    // Speed-scaled flat-ground health loss (0 below 45 u/t; capped at 420 HP; skipped when god_mod.on)
    if (!god_mod.on && spd >= 45.0f) {
        const int loss = (std::min)(420, static_cast<int>(std::lround((spd - 45.0f) * 1.65f)));
        int16_t& hp = at<int16_t>(lara, tr1::ITEM_HITPOINTS);
        hp = static_cast<int16_t>((std::max)(1, static_cast<int>(hp) - loss));
    }

    veh_audio::push_cue_3d(veh::SoundCue::BailRoll, clampf(spd / 160.0f, 0.35f, 1.0f),
                           b.x / 1024.0f, b.y / 1024.0f, b.z / 1024.0f);
    camera_kick(clampf(spd / 120.0f, 0.4f, 1.4f));
    g_rt.events.push({veh::VehEventKind::BailOut, inst->native_item, -1, b.x, b.y, b.z, spd});
    g_rt.phase = RidePhase::Bailing;
    log("vehicles: bail out at speed %.1f (side %d)", spd, side);
}

bool tick_bail_out(uint8_t* lara) {
    BailState& b = g_rt.bail;
    if (!b.active) { g_rt.phase = RidePhase::Idle; return false; }

    ++b.ticks;
    if (b.struck) {     // whatever stopped her since (a wall of the city) holds
        b.x = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
        b.z = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
    }
    float nx = b.x + b.vx;
    float nz = b.z + b.vz;
    int16_t room = at<int16_t>(lara, tr1::ITEM_ROOM);
    int hf = tr1::NO_HEIGHT;
    bool hit_wall = false;

    if (valid_room_index(room)) {
        // Use GameWorld RAII (preserves RVA_HEIGHT_TYPE/RVA_TRIGGER_INDEX and tests static boxes + walls)
        GameWorld gw(room, b.x, b.y, b.z, 760);
        float pdx = 0.0f, pdz = 0.0f;
        if (gw.solid(nx, b.y, nz, &pdx, &pdz)) {
            nx += pdx;
            nz += pdz;
            hit_wall = true;
        }
        int16_t r_probe = room;
        void* sec = GameWorld::sector(whole(nx), whole(b.y) - 256, whole(nz), &r_probe);
        if (sec && valid_room_index(r_probe)) {
            room = r_probe;
            hf = GameWorld::height(sec, whole(nx), whole(b.y) - 256, whole(nz));
            const int ce = world_ceiling(sec, whole(nx), whole(b.y) - 256, whole(nz));
            if (ce != tr1::NO_HEIGHT && hf != tr1::NO_HEIGHT && hf - ce < 680) {
                hf = tr1::NO_HEIGHT;
                hit_wall = true;
            }
        }
    }

    // Check water entry -> immediate native swim, zero extra damage
    uint8_t* rooms = tr1::rooms();
    if (rooms && valid_room_index(room)) {
        if (at<uint16_t>(rooms + static_cast<size_t>(room) * tr1::ROOM_STRIDE, tr1::ROOM_FLAGS) & kRoomUnderwater) {
            at<int32_t>(lara, tr1::ITEM_POS_X) = whole(nx);
            at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(b.y);
            at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(nz);
            at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) = 1;
            update_lara_room(lara);
            b.active = false;
            g_rt.has_pending_lara_frame = false;
            g_rt.phase = RidePhase::Idle;
            return false;
        }
    }

    // Check cliff / ledge drop (> 260 u) -> immediate native TR1 fall
    if (!b.dead && hf != tr1::NO_HEIGHT && hf > whole(b.y) + 260) {
        at<int32_t>(lara, tr1::ITEM_POS_X) = whole(nx);
        at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(b.y);
        at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(nz);
        at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(b.yaw);
        at<int16_t>(lara, tr1::ITEM_SPEED) = static_cast<int16_t>(clampf(std::hypot(b.vx, b.vz), 0.0f, 120.0f));
        at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 10;
        at<int16_t>(lara, tr1::ITEM_ANIM)  = ANIM_FALL_FORWARD;
        at<int16_t>(lara, tr1::ITEM_FRAME) = first_frame(ANIM_FALL_FORWARD);
        at<int16_t>(lara, tr1::ITEM_STATE) = ST_FORWARD_JUMP;
        at<int16_t>(lara, tr1::ITEM_GOAL)  = ST_FORWARD_JUMP;
        at<uint16_t>(lara, tr1::ITEM_FLAGS) |= tr1::ITEM_AIRBORNE;
        update_lara_room(lara);
        b.active = false;
        g_rt.has_pending_lara_frame = false;
        g_rt.phase = RidePhase::Idle;
        return false;
    }

    if (b.dead && !hit_wall && hf != tr1::NO_HEIGHT && hf > whole(b.y) + 24) {
        b.x = nx;
        b.z = nz;
        b.drop += 6.0f;
        b.y = (std::min)(b.y + b.drop, static_cast<float>(hf));
    } else if (!hit_wall && hf != tr1::NO_HEIGHT && std::abs(hf - whole(b.y)) <= 260) {
        b.x = nx;
        b.z = nz;
        b.y = static_cast<float>(hf);
    } else {
        b.vx *= -0.25f;
        b.vz *= -0.25f;
    }

    b.vx *= 0.91f;
    b.vz *= 0.91f;

    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(b.x);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(b.y);
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(b.z);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(b.yaw);
    at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<int16_t>(lara, tr1::ITEM_ANIM)  = ANIM_STOP;
    at<int16_t>(lara, tr1::ITEM_FRAME) = first_frame(ANIM_STOP);
    at<int16_t>(lara, tr1::ITEM_STATE) = 85;
    at<int16_t>(lara, tr1::ITEM_GOAL)  = 85;
    update_lara_room(lara);

    // Stage authored GYM.MOT bail clips safely via home_draw::stage in post_tick (never mutating anim_at(1409)!)
    const char* exit_name = (b.side >= 0) ? "bail.car.right" : "bail.car.left";
    const poses::Clip* exit_clip = poses::bank().find(0, exit_name);
    const poses::Clip* roll_clip = poses::bank().find(0, "bail.roll");
    if (exit_clip && exit_clip->size() > 0 && b.ticks <= exit_clip->size()) {
        g_rt.pending_lara_frame = exit_clip->at(b.ticks - 1);
        g_rt.has_pending_lara_frame = true;
    } else if (roll_clip && roll_clip->size() > 0) {
        const int offset = (exit_clip && exit_clip->size() > 0) ? (b.ticks - exit_clip->size() - 1) : (b.ticks - 1);
        int fi = (offset >= 0) ? (offset % roll_clip->size()) : 0;
        if (b.dead) {               // as far as where she lies lowest, and no farther
            int low = 0;
            for (int i = 1; i < roll_clip->size(); ++i) if (roll_clip->at(i).root[1] > roll_clip->at(low).root[1]) low = i;
            fi = (std::min)((std::max)(0, offset), low);
        }
        g_rt.pending_lara_frame = roll_clip->at(fi);
        g_rt.has_pending_lara_frame = true;
    }

    // A leap that is a whole take ends when she stands. The short ones of older banks go round until she has come to rest.
    const float spd = std::hypot(b.vx, b.vz);
    const int leap = exit_clip ? exit_clip->size() : 0;
    const bool over = b.dead ? b.ticks > leap + 150 : leap > 24 ? b.ticks >= leap + (b.struck && roll_clip ? roll_clip->size() : 0)
                                : (spd < 3.0f && b.ticks >= 24) || b.ticks >= 56;
    // The last pictures go over into the stance she stands in afterwards, as this game has it.
    const int left = b.dead ? 99 : leap > 24 ? leap + (b.struck && roll_clip ? roll_clip->size() : 0) - b.ticks : 99;
    if (left < 8 && g_rt.has_pending_lara_frame) {
        street::Frame& f = g_rt.pending_lara_frame;
        const uint8_t* rest = *reinterpret_cast<uint8_t* const*>(anim_at(ANIM_STOP));
        street::Frame stands{};
        if (rest && at<int16_t>(const_cast<uint8_t*>(rest), 18) == f.n) {
            std::memcpy(&stands, rest, street::bytes(f.n));
            const float t = float(8 - left) / 9.0f;
            street::blend(f, f, stands, t * t * (3.0f - 2.0f * t));
        }
    }
    if (over) {
        stand_lara_clean(lara);
        update_lara_room(lara);
        b.active = false;
        g_rt.has_pending_lara_frame = false;
        g_rt.phase = RidePhase::Idle;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Input reading (keyboard + XInput gamepad + per-instance veh drive script)
// ---------------------------------------------------------------------------
namespace { int g_test_horn = 0; uint32_t g_horn_at = 0; }
veh::Input read_vehicle_input(VehicleInstance& inst) {
    veh::Input in{};

    // Per-instance road-following steering script from `veh route <inst> <max_spd> <x1,z1> ...`
    if (inst.route_active && inst.route_at < inst.route_count) {
        if (const veh::VehicleDef* def = g_rt.defs.find(inst.def_id)) {
            const bool running = compute_route_input(inst, *def, in);
            if (!running || (inst.route_ticks % 30) == 1) {
                log("veh: route inst=%u t=%.1f pos=%.2f,%.1f,%.2f room=%d spd=%.1f yaw=%.1f wp=%d/%d done=%d",
                    inst.handle.id, static_cast<float>(inst.route_ticks) / 30.0f,
                    inst.sim.x / 1024.0f, inst.sim.y, inst.sim.z / 1024.0f,
                    inst.room, inst.sim.speed, inst.sim.yaw * 180.0f / kPi,
                    inst.route_at, inst.route_count, running ? 0 : 1);
            }
            if (!running && !inst.occupied_by_player) {
                veh::begin_empty_coast(inst.sim, 0.0f);
            }
            return in;
        }
        inst.route_active = false;
    }

    // Per-instance scripted drive from `veh drive <inst> <script>`
    if (inst.script_active && inst.script_at < inst.script_count) {
        const auto& st = inst.script_steps[inst.script_at];
        for (const char* c = st.held; *c; ++c) {
            if (*c == 'g') in.gas = 1.0f;
            if (*c == 'b') in.brake = 1.0f;
            if (*c == 'h') in.handbrake = true;
            if (*c == 'l') in.steer = -1.0f;
            if (*c == 'L') in.steer = -0.5f;
            if (*c == 'r') in.steer = 1.0f;
            if (*c == 'R') in.steer = 0.5f;
        }
        if (++inst.script_tick >= st.ticks) {
            inst.script_tick = 0;
            if (++inst.script_at >= inst.script_count) {
                inst.script_active = false;
                veh::begin_empty_coast(inst.sim, 0.0f); // coast smoothly to halt when script ends
            }
        }
        return in;
    }

    if (g_rt.ui.open) return in;

    const uint32_t raw = raw_input_flags();
    if (raw & kInForward) in.gas = 1.0f;
    if (raw & kInBack)    in.brake = 1.0f;
    if (raw & kInLeft)    in.steer = -1.0f;
    if (raw & kInRight)   in.steer = 1.0f;
    if (raw & tr1::IN_JUMP)    { in.handbrake = true; in.hop = true; }
    if (raw & tr1::IN_SLOW)    in.nitrous = true;
    if (g_test_horn > 0) { --g_test_horn; in.horn = true; }
    if (game_focused()) {
        if (keys::down(keys::Horn)) in.horn = true;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) in.nitrous = true;
    }

    // Analog sticks from raw_input_axis
    const float ax = static_cast<float>(raw_input_axis(0)) / 32767.0f;
    const float ay = static_cast<float>(raw_input_axis(1)) / 32767.0f;
    if (std::fabs(ax) > 0.14f) {
        const float s = (std::fabs(ax) - 0.14f) / 0.86f;
        in.steer = (ax < 0.0f ? -1.0f : 1.0f) * s * s; // quadratic stick curve
    }
    if (ay > 0.14f && in.gas == 0.0f) in.gas = clampf((ay - 0.14f) / 0.86f, 0.0f, 1.0f);
    if (ay < -0.14f && in.brake == 0.0f) in.brake = clampf((-ay - 0.14f) / 0.86f, 0.0f, 1.0f);

    return in;
}

// ---------------------------------------------------------------------------
// The garage and the coach house: a list at the right of the picture (hud.h draws it; this has the game's input, GATE_MENU)
// ---------------------------------------------------------------------------
struct GarageMenuItem {
    std::wstring label, about;     // what it does; a line about it under the list
    int     action_id = 0;         // 1 claim, 2 release, 3 repair, 4 wash, 10..17 upgrades, 20 respray, 21 livery, 22 cover, 23 rebuild, 24 tow, 30..37 activities
    int32_t cost_pence = 0;
    bool    enabled = true;
};

int build_garage_menu(const VehicleInstance* inst, const veh::VehicleDef* def, std::vector<GarageMenuItem>& out) {
    out.clear();
    const bool ko = quest_in_korean();
    const auto add = [&](const wchar_t* en, const wchar_t* kr, const wchar_t* en_about, const wchar_t* kr_about, int id, int32_t cost, bool en_) {
        out.push_back({ko ? kr : en, ko ? kr_about : en_about, id, cost, en_});
    };
    const auto pays = [&](int32_t cost) { return account::money() >= cost && !account::store().locked && !kept::second() && account::store().book.garage.empty(); };

    const int bay = g_rt.ui.bay;
    const bool owned_here = (inst && inst->bay_index >= 0 && inst->bay_index < veh::kGarageBays);
    const int eff_bay = owned_here ? inst->bay_index : bay;

    if (!g_rt.ui.is_coachworks && bay >= 0 && bay < veh::kGarageBays) {
        const auto& b = g_rt.garage.bays[bay];
        if (inst && !owned_here) {
            add(L"Keep it here", L"\uc774 \uce78\uc5d0 \ub450\uae30", L"This bay is hers from now on, and so is what stands in it.", L"\uc774\uc81c \uc774 \uce78\ub3c4, \uc5ec\uae30 \uc120 \ucc28\ub3c4 \ub77c\ub77c \uac83\uc774 \ub429\ub2c8\ub2e4.", 1, 0, !b.occupied && !g_rt.garage.read_only);
        } else if (b.occupied) {
            if (b.wrecked) {
                const int32_t cost = (def && def->rarity == veh::Rarity::OneOff) ? veh::kOneOffRebuildPence : veh::kRebuildPence;
                add(L"Rebuild it", L"\uc0c8\ub85c \uc870\ub9bd\ud558\uae30", L"From the wreck up. Nobody will ask.", L"\uace0\ucca0\ubd80\ud130 \ub2e4\uc2dc \uc2dc\uc791\ud569\ub2c8\ub2e4. \uc0ac\uc5f0\uc740 \ubb3b\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4.", 23, cost, pays(cost));
            }
            if (b.flooded) add(L"Tow and drain", L"\uac74\uc838\uc11c \ub9d0\ub9ac\uae30", L"Out of the water and dry by the weekend.", L"\ubb3c\uc5d0\uc11c \ub04c\uc5b4\ub0b4 \uc8fc\ub9d0\uae4c\uc9c0 \ub9d0\ub824 \ub461\ub2c8\ub2e4.", 24, veh::kFloodTowPence, pays(veh::kFloodTowPence));
        }
    }
    if (inst && def && eff_bay >= 0 && eff_bay < veh::kGarageBays && g_rt.garage.bays[eff_bay].occupied) {
        const auto& upg = g_rt.garage.bays[eff_bay].upgrades;
        const int32_t rcost = veh::garage_repair_cost(*def, inst->health, upg);
        if (rcost > 0) add(L"Repair", L"\uc218\ub9ac\ud558\uae30", L"Dents, glass, lamps, and whatever that noise was.", L"\ucc0c\uadf8\ub7ec\uc9c4 \uacf3, \uc720\ub9ac, \ub4f1, \uadf8\ub9ac\uace0 \uc544\uae4c \uadf8 \uc18c\ub9ac\uae4c\uc9c0.", 3, rcost, pays(rcost));
        if (inst->health.dirt > 0.05f) add(L"Wash and polish", L"\uc138\ucc28\ud558\uae30", L"Good until the next puddle.", L"\ub2e4\uc74c \ubb3c\uc6c5\ub369\uc774\uae4c\uc9c0\ub294 \uac11\ub2c8\ub2e4.", 4, veh::kWashPence, pays(veh::kWashPence));
        const auto part = [&](veh::UpgradeSlot slot, const wchar_t* en, const wchar_t* kr, const wchar_t* en_about, const wchar_t* kr_about, int id) {
            const int32_t cost = veh::garage_upgrade_cost(slot, upg);
            if (cost > 0) add(en, kr, en_about, kr_about, id, cost, pays(cost));
        };
        if (def->caps.can_upgrade_power) {
            const bool first = upg.engine == 0;
            part(veh::UpgradeSlot::Engine, first ? L"Engine, sport" : L"Engine, racing", first ? L"\uc2a4\ud3ec\uce20 \uc5d4\uc9c4" : L"\ub808\uc774\uc2a4 \uc5d4\uc9c4", L"More of everything, petrol included.", L"\ub2e4 \ub298\uc5b4\ub0a9\ub2c8\ub2e4. \uae30\ub984\uac12\ub3c4\uc694.", 10);
            part(veh::UpgradeSlot::Nitrous, L"Nitrous oxide", L"\uc544\uc0b0\ud654\uc9c8\uc18c", L"A few seconds of poor judgement in a bottle.", L"\uba87 \ucd08\uc9dc\ub9ac \ubb34\ubaa8\ud568\uc744 \ubcd1\uc5d0 \ub2f4\uc558\uc2b5\ub2c8\ub2e4.", 17);
        }
        part(veh::UpgradeSlot::Brakes, upg.brakes == 0 ? L"Brakes, ventilated" : L"Brakes, carbon", upg.brakes == 0 ? L"\ud1b5\ud48d \ube0c\ub808\uc774\ud06c" : L"\uce74\ubcf8 \ube0c\ub808\uc774\ud06c", L"Stops sooner than the driver expects.", L"\uc6b4\uc804\uc790 \uc608\uc0c1\ubcf4\ub2e4 \uba3c\uc800 \uc12d\ub2c8\ub2e4.", 11);
        part(veh::UpgradeSlot::TyresSport, L"Tyres for the road", L"\ub3c4\ub85c\uc6a9 \ud0c0\uc774\uc5b4", L"Holds on tarmac, sulks on grass.", L"\uc544\uc2a4\ud314\ud2b8\ub294 \uaf49 \uc7a1\uace0 \ud480\ubc2d\uc5d0\uc11c\ub294 \ud1a0\ub77c\uc9d1\ub2c8\ub2e4.", 12);
        part(veh::UpgradeSlot::TyresOffroad, L"Tyres for the fields", L"\ud5d8\ub85c\uc6a9 \ud0c0\uc774\uc5b4", L"For mud, sand and other people's lawns.", L"\uc9c4\ud759, \ubaa8\ub798, \uadf8\ub9ac\uace0 \ub0a8\uc758 \uc9d1 \uc794\ub514\uc6a9.", 13);
        part(veh::UpgradeSlot::SuspensionSport, L"Suspension, sport", L"\uc2a4\ud3ec\uce20 \uc11c\uc2a4\ud39c\uc158", L"Lower and flatter. Mind the kerbs.", L"\ub0ae\uace0 \ub2e8\ub2e8\ud574\uc9d1\ub2c8\ub2e4. \uc5f0\uc11d\uc740 \uc870\uc2ec\ud558\uc138\uc694.", 14);
        part(veh::UpgradeSlot::SuspensionRally, L"Suspension, rally", L"\ub7a0\ub9ac \uc11c\uc2a4\ud39c\uc158", L"Taller, softer, forgiving.", L"\ub192\uace0 \ubd80\ub4dc\ub7fd\uace0 \ub108\uadf8\ub7fd\uc2b5\ub2c8\ub2e4.", 15);
        part(veh::UpgradeSlot::Armour, upg.armour == 0 ? L"Armour" : L"Armour, heavy", upg.armour == 0 ? L"\uc7a5\uac11\ud310" : L"\uc911\uc7a5\uac11\ud310", L"Heavier, and calmer in traffic.", L"\ubb34\uac70\uc6cc\uc9c0\uc9c0\ub9cc \uae38\uc5d0\uc11c \ub9c8\uc74c\uc774 \ud3b8\ud574\uc9d1\ub2c8\ub2e4.", 16);
        if (def->livery_count > 1) add(L"Next livery", L"\ub2e4\uc74c \ubc30\uc0c9\uc73c\ub85c", L"One of those it was made with.", L"\uacf5\uc7a5\uc5d0\uc11c \ub098\uc62c \ub54c \uc788\ub358 \ubc30\uc0c9 \uac00\uc6b4\ub370 \ud558\ub098\uc785\ub2c8\ub2e4.", 21, veh::kLiveryPence, pays(veh::kLiveryPence));
        add(L"Respray", L"\uc0c8\ub85c \uce60\ud558\uae30", L"The painter chooses. He has six colours.", L"\uc0c9\uc740 \uce60\ud558\ub294 \uc0ac\ub78c \ub9c8\uc74c\uc785\ub2c8\ub2e4. \uc5ec\uc12f \uac00\uc9c0\uac00 \uc788\ub2f5\ub2c8\ub2e4.", 20, veh::kResprayPence, pays(veh::kResprayPence));
        if (def->rarity == veh::Rarity::OneOff && !g_rt.garage.bays[eff_bay].insured)
            add(L"Insure it", L"\ubcf4\ud5d8 \ub4e4\uae30", L"There is only one. If it is lost, it comes back.", L"\uc138\uc0c1\uc5d0 \ud55c \ub300\ubfd0\uc785\ub2c8\ub2e4. \uc783\uc5b4\ubc84\ub824\ub3c4 \ub3cc\uc544\uc635\ub2c8\ub2e4.", 22, veh::kOneOffCoverPence, pays(veh::kOneOffCoverPence));
    }

    // The runs of Westborough: against the clock, parcels, fares
    const veh::ActivityDef* acts = nullptr;
    const int nacts = veh::built_in_activities(&acts);
    if (acts && inst && def && !g_rt.activity.active)
        for (int i = 0; i < nacts && i < 4; ++i) {
            wchar_t name[96], line[128];
            swprintf_s(line, ko ? L"\ucd9c\ubc1c: %ls" : L"Start: %ls", activity_name(acts[i], ko, name));
            add(line, line, L"The way is on the map.", L"\uae38\uc740 \uc9c0\ub3c4\uc5d0 \ub098\uc635\ub2c8\ub2e4.", 30 + i, 0, true);
        }
    if (!g_rt.ui.is_coachworks && bay >= 0 && bay < veh::kGarageBays && g_rt.garage.bays[bay].occupied && !(inst && !owned_here))
        add(L"Give the bay up", L"\uce78 \ube44\uc6b0\uae30", L"The car is free to go where it likes.", L"\ucc28\ub294 \uc774\uc81c \uac00\uace0 \uc2f6\uc740 \ub370\ub85c \uac11\ub2c8\ub2e4.", 2, 0, !g_rt.garage.read_only);
    if (out.empty()) add(L"Nothing to do here", L"\uc5ec\uae30\uc11c \ud560 \uc77c\uc774 \uc5c6\uc2b5\ub2c8\ub2e4", L"", L"", 99, 0, true);
    return int(out.size());
}

void render_activity_hud() {
    auto& h = g_rt.act_hud;
    const bool over = !g_rt.activity.active && h.result_ticks > 0;
    if (g_rt.activity.active) h.result_ticks = 0;
    else if (over) --h.result_ticks;
    wchar_t text[160] = {};
    if (over) wcscpy_s(text, h.result);
    else if (!g_rt.activity.active || !activity_line(g_rt.activity, quest_in_korean(), text, 160)) text[0] = 0;
    hud::clock(text, over ? h.result_medal : -1);
}
void destroy_activity_hud() { hud::clock(L"", -1); }

void close_garage_ui() {
    if (!g_rt.ui.open) return;
    g_rt.ui.open = false;
    if (!menu_is_open()) input_gate_set(GATE_MENU, false); // preserve menu.cpp's GATE_MENU if F11/Home is open!
    hud::panel(nullptr);
}
void destroy_garage_overlay() { close_garage_ui(); }

// What has just come of it, under the list for three seconds.
void garage_says(const wchar_t* en, const wchar_t* ko) {
    wcscpy_s(g_rt.ui.notice, quest_in_korean() ? ko : en);
    g_rt.ui.notice_ticks = 90;
}

void execute_garage_action(const GarageMenuItem& item) {
    if (!item.enabled) return;
    if (pop_recovery_pending()) {
        garage_says(L"Not just now: a car is still being fetched.", L"\uc9c0\uae08\uc740 \uc548 \ub429\ub2c8\ub2e4. \ucc28\ub97c \uc544\uc9c1 \uc62e\uae30\ub294 \uc911\uc785\ub2c8\ub2e4.");
        return;
    }

    // Non-persistent activity start runs outside garage transaction so it never enters rollback.
    if (item.action_id >= 30 && item.action_id < 38) {
        VehicleInstance* inst = g_rt.reg_owner.find(g_rt.ui.target);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        const veh::ActivityDef* acts = nullptr;
        const int nacts = veh::built_in_activities(&acts);
        const int idx = item.action_id - 30;
        if (inst && def && acts && idx >= 0 && idx < nacts) {
            const float dmg = veh::overall_damage_ratio(inst->health, *def, inst->upgrades);
            veh::activity_start_for_vehicle(g_rt.activity, acts[idx], dmg, inst->native_item, *def);
            g_rt.activity_veh = inst->handle;
                        close_garage_ui();
        }
        return;
    }

    g_rt.garage.pence=(std::max)(0,account::money()); // JOY account
    wchar_t pending_notice[96] = {};
    const auto done = [&](const wchar_t* en, const wchar_t* ko) { wcscpy_s(pending_notice, quest_in_korean() ? ko : en); };
    int rebuilt_bay = -1;
    VehicleHandle repaired_h{};
    bool changed = false;
    TransferError rb_err = TransferError::None;
    auto run_action = [&]() -> bool {
        VehicleInstance* inst = g_rt.reg_owner.find(g_rt.ui.target);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        const int bay = (inst && inst->bay_index >= 0) ? inst->bay_index : g_rt.ui.bay;
        bool ok = false;

        if (item.action_id == 1 && inst && def && bay >= 0) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
            ok = (g_rt.pop_active && g_rt.pop_coord)
                 ? g_rt.pop_coord->bind_to_bay_coordinated(inst->handle, bay, g_rt.garage)
                 : g_rt.reg_owner.bind_to_bay(inst->handle, bay, g_rt.garage);
#else
            ok = g_rt.reg_owner.bind_to_bay(inst->handle, bay, g_rt.garage);
#endif
            if (ok) done(L"It is hers now.", L"\uc774\uc81c \ub77c\ub77c\uc758 \ucc28\uc785\ub2c8\ub2e4.");
        } else if (item.action_id == 2 && bay >= 0) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
            ok = (g_rt.pop_active && g_rt.pop_coord)
                 ? g_rt.pop_coord->release_bay_binding_coordinated(bay, g_rt.garage, false)
                 : g_rt.reg_owner.release_bay_binding(bay, g_rt.garage, false);
#else
            ok = g_rt.reg_owner.release_bay_binding(bay, g_rt.garage, false);
#endif
            if (ok) done(L"The bay is free.", L"\uce78\uc744 \ube44\uc6e0\uc2b5\ub2c8\ub2e4.");
        } else if (item.action_id == 3 && inst && def && bay >= 0) {
            ok = veh::garage_apply_repair(g_rt.garage, bay, *def, inst->health);
            if (ok) {
                inst->wrecked_shell = false;
                repaired_h = inst->handle;
                done(L"As good as new. Better, in places.", L"\uc0c8\uac83 \uac19\uc2b5\ub2c8\ub2e4. \uc5b4\ub5a4 \ub370\ub294 \ub354 \ub0ab\uace0\uc694.");
            }
        } else if (item.action_id == 4 && inst && bay >= 0) {
            ok = veh::garage_apply_wash(g_rt.garage, bay, inst->health);
            if (ok) done(L"You can see your face in it.", L"\uc5bc\uad74\uc774 \ube44\uce69\ub2c8\ub2e4.");
        } else if (item.action_id >= 10 && item.action_id <= 17 && inst && def && bay >= 0) {
            static const veh::UpgradeSlot kSlots[8] = {
                veh::UpgradeSlot::Engine, veh::UpgradeSlot::Brakes, veh::UpgradeSlot::TyresSport,
                veh::UpgradeSlot::TyresOffroad, veh::UpgradeSlot::SuspensionSport, veh::UpgradeSlot::SuspensionRally,
                veh::UpgradeSlot::Armour, veh::UpgradeSlot::Nitrous
            };
            ok = veh::garage_apply_upgrade(g_rt.garage, bay, *def, kSlots[item.action_id - 10], inst->health);
            if (ok) {
                inst->upgrades = g_rt.garage.bays[bay].upgrades;
                done(L"Fitted.", L"\ub2ec\uc558\uc2b5\ub2c8\ub2e4.");
            }
        } else if (item.action_id == 20 && inst && bay >= 0) {
            static const uint8_t kPalette[6][3] = {
                {34, 52, 84}, {42, 78, 54}, {154, 30, 36}, {178, 182, 188}, {214, 206, 180}, {24, 26, 30}
            };
            const uint8_t* rgb = kPalette[(g_rt.tick / 7u) % 6u];
            ok = veh::garage_apply_paint(g_rt.garage, bay, rgb, "", inst->show_extra, veh::kResprayPence);
            if (ok) {
                std::memcpy(inst->paint, rgb, 3);
                inst->use_paint_tint = true;
                done(L"Painted. Mind your sleeves.", L"\ub2e4 \uce60\ud588\uc2b5\ub2c8\ub2e4. \uc18c\ub9e4 \uc870\uc2ec\ud558\uc138\uc694.");
            }
        } else if (item.action_id == 21 && inst && def && bay >= 0 && def->livery_count > 0) {
            int next_idx = 0;
            for (int i = 0; i < def->livery_count; ++i) {
                if (_stricmp(def->liveries[i].id, inst->livery_id) == 0) {
                    next_idx = (i + 1) % def->livery_count;
                    break;
                }
            }
            ok = veh::garage_apply_livery(g_rt.garage, bay, *def, def->liveries[next_idx].id, veh::kLiveryPence);
            if (ok) {
                const auto& lv = def->liveries[next_idx];
                copy_cstr(inst->livery_id, lv.id);
                std::memcpy(inst->paint, lv.paint, 3);
                std::memcpy(inst->roof_paint, lv.roof_paint, 3);
                inst->has_roof_paint = lv.has_roof_paint;
                inst->show_extra = lv.show_extra;
                inst->use_paint_tint = true;
                done(L"Repainted.", L"\ubc30\uc0c9\uc744 \ubc14\uafe8\uc2b5\ub2c8\ub2e4.");
            }
        } else if (item.action_id == 22 && def && bay >= 0) {
            ok = veh::garage_buy_one_off_cover(g_rt.garage, bay, *def);
            if (ok) done(L"Insured.", L"\ubcf4\ud5d8\uc744 \ub4e4\uc5c8\uc2b5\ub2c8\ub2e4.");
        } else if (item.action_id == 23 && bay >= 0) {
            const auto& sp = veh::kManorBays[bay];
            const float sx = sp.x_blk * 1024.0f, sy = sp.y_u, sz = sp.z_blk * 1024.0f;
            const float syaw = sp.yaw_deg * kPi / 180.0f;
#if TRMOD_ENABLE_POPULATION_BRIDGE
            ok = (g_rt.pop_active && g_rt.pop_coord)
                 ? g_rt.pop_coord->recover_bay_instance_coordinated(
                       bay, g_rt.garage, scale::world_pos_from_float(sx, sy, sz), syaw, sp.room)
                 : g_rt.reg_owner.recover_bay_instance(bay, g_rt.garage, sx, sy, sz, syaw, sp.room);
#else
            ok = g_rt.reg_owner.recover_bay_instance(bay, g_rt.garage, sx, sy, sz, syaw, sp.room);
#endif
            if (ok) {
                rebuilt_bay = bay;
                done(L"Rebuilt, and back in its bay.", L"\ub2e4\uc2dc \uc870\ub9bd\ud574\uc11c \uc81c\uc790\ub9ac\uc5d0 \uc138\uc6e0\uc2b5\ub2c8\ub2e4.");
            }
        } else if (item.action_id == 24 && inst && def && bay >= 0) {
            ok = veh::garage_tow_flooded(g_rt.garage, bay, *def, inst->health);
            if (ok) {
                repaired_h = inst->handle;
                done(L"Towed, drained and nearly dry.", L"\ub04c\uc5b4\ub0b4 \ubb3c\uc744 \ube90\uc2b5\ub2c8\ub2e4. \uac70\uc758 \ub9d0\ub790\uc2b5\ub2c8\ub2e4.");
            }
        }
        return ok;
    };
    auto run_commit = [&](veh::GarageData& g, const veh::GarageData& prior) -> bool {
        return keep_work(g,g.pence-prior.pence); // JOY account
    };

    bool committed = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord) {
        committed = g_rt.pop_coord->execute_garage_transaction_coordinated(
            g_rt.garage, run_action, run_commit, &changed, &rb_err);
    } else
#endif
    {
        committed = g_rt.reg_owner.execute_garage_transaction(
            g_rt.garage, run_action, run_commit, &changed, &rb_err);
    }

    if (committed && changed) {
        g_rt.garage_save_dirty = false;
        if (pending_notice[0]) {
            wcscpy_s(g_rt.ui.notice, pending_notice);
            g_rt.ui.notice_ticks = 90;
        }
        // Defer native item sync & hazard pin clears until AFTER transaction commit succeeds!
        if (rebuilt_bay >= 0) {
            if (VehicleInstance* rebuilt = g_rt.reg_owner.find_by_bay(rebuilt_bay)) {
                sync_carrier_to_native(*rebuilt);
                sync_instance_pose_to_pop(*rebuilt);
            }
        }
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (repaired_h.valid()) {
            if (const VehicleInstance* rinst = g_rt.reg_owner.find(repaired_h)) {
                sync_native_item_mesh_bits_seh(*rinst);
            }
        }
        if (repaired_h.valid() && g_rt.pop_active && g_rt.pop_coord) {
            const scale::EntityId eid =
                scale::population_manager().find_entity_by_external_handle(repaired_h.id, repaired_h.gen);
            if (eid != scale::INVALID_ID) {
                (void)scale::population_manager().clear_pin_flags(eid, scale::PIN_VEHICLE_HAZARD);
                scale::population_manager().publish_snapshot_now();
            }
        }
#endif
    } else if (committed && !changed) {
        garage_says(L"That cannot be done now.", L"\uc9c0\uae08\uc740 \ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.");
    } else if (!committed) {
        if (pop_recovery_pending()) {
            log("vehicles: garage action entered pending recovery (rb_err=%u)", static_cast<unsigned>(rb_err));
            garage_says(L"It could not be written down. The car is being fetched back.", L"\uae30\ub85d\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \ucc28\ub97c \ub418\ub3cc\ub9ac\ub294 \uc911\uc785\ub2c8\ub2e4.");
        } else if (changed || rb_err != TransferError::None) {
            if (rb_err != TransferError::None) {
                log("vehicles: garage rollback snapshot restore refused by backend (err=%u)",
                    static_cast<unsigned>(rb_err));
            }
            garage_says(L"It could not be written down, so it has not been done.", L"\uae30\ub85d\ud558\uc9c0 \ubabb\ud574\uc11c \uc5c6\ub358 \uc77c\ub85c \ud588\uc2b5\ub2c8\ub2e4.");
        } else {
            garage_says(L"That cannot be done now.", L"\uc9c0\uae08\uc740 \ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.");
        }
    }
}

void render_garage_overlay(const std::vector<GarageMenuItem>& items) {
    const bool ko = quest_in_korean();
    const VehicleInstance* inst = g_rt.reg_owner.find(g_rt.ui.target);
    const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
    const auto money = [](int32_t pence, bool exact) {
        wchar_t s[32];
        if (exact || pence % 100) swprintf_s(s, L"\u00a3%d.%02d", pence / 100, std::abs(pence % 100));
        else swprintf_s(s, L"\u00a3%d", pence / 100);
        return std::wstring(s);
    };
    hud::Panel p;
    p.title = g_rt.ui.is_coachworks ? (ko ? L"\uc815\ube44\uc18c" : L"The Coach House") : (ko ? L"\uc800\ud0dd \ucc28\uace0" : L"Manor garage");
    wchar_t balance[32];account::format(balance,account::money());p.side=balance;
    wchar_t under[128];
    wchar_t what[64];
    wcsncpy_s(what, def ? vehicle_names::title(def->name, ko).c_str() : L"", _TRUNCATE);
    if (!def) wcscpy_s(what, ko ? L"\ube48\uce78" : L"empty");
    if (g_rt.ui.is_coachworks) wcscpy_s(under, what);
    else swprintf_s(under, ko ? L"%d\ubc88 \uce78: %ls" : L"Bay %d: %ls", g_rt.ui.bay + 1, what);
    p.under = under;
    for (const auto& q : items) p.rows.push_back({q.label, q.cost_pence > 0 ? money(q.cost_pence, false) : L"", !q.enabled, false});
    p.at = g_rt.ui.cursor;
    if (g_rt.ui.notice_ticks > 0 && g_rt.ui.notice[0]) p.foot = g_rt.ui.notice;
    else if (p.at >= 0 && p.at < int(items.size()))
        p.foot = !items[p.at].enabled && items[p.at].cost_pence > account::money() ? (ko ? L"\ub3c8\uc774 \ubaa8\uc790\ub78d\ub2c8\ub2e4." : L"Not enough money.") : items[p.at].about.c_str();
    if (p.foot.empty()) p.foot = L" ";
    p.keys = {{L"{updown}", ko ? L"\uace0\ub974\uae30" : L"Choose"}, {L"{enter}", ko ? L"\ud558\uae30" : L"Do it"}, {L"{back}", ko ? L"\ub2eb\uae30" : L"Close"}};
    hud::panel(&p);
}

uint32_t g_garage_test = 0;
bool g_garage_open = false;
bool g_at_garage = false;               // the garage key would open the list now: what the prompt says and the key asks
// Her car stands in a bay, or she does on her own feet, and nothing else has her hands or the keyboard.
bool garage_here(uint8_t* lara, int& bay, bool& coachworks) {
    const VehicleInstance* const cur = g_rt.reg_owner.find(g_rt.player_veh);
    const auto& key = actkey::holder();
    if (g_rt.ui.open || input_gate_active() || (key.rank == actkey::Within && key.who != actkey::Vehicle)) return false;
    if (g_rt.phase != RidePhase::Idle && g_rt.phase != RidePhase::Driving) return false;
    if (cur ? std::fabs(cur->sim.speed) >= 12.0f
            : !g_rt.legacy.bike_riding && !g_rt.legacy.cycle_riding &&
                  ((at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0 ||
                   at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) != 0 || at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0)) return false;
    const float x = cur ? cur->sim.x : static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), z = cur ? cur->sim.z : static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
    const int room = cur ? cur->room : static_cast<int>(at<int16_t>(lara, tr1::ITEM_ROOM));
    bay = veh::garage_bay_at(x, z, room);
    coachworks = veh::at_coachworks_bay(x, z, room);
    return bay >= 0 || coachworks;
}
void tick_garage_ui() {
    if (!g_rt.ui.open) return;
    if (!game_focused() && !cfg_testing()) { close_garage_ui(); return; }
    if (g_rt.ui.notice_ticks > 0) --g_rt.ui.notice_ticks;

    VehicleInstance* inst = g_rt.reg_owner.find(g_rt.ui.target);
    const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
    std::vector<GarageMenuItem> items;
    const int count = build_garage_menu(inst, def, items);
    auto& at_ = g_rt.ui.cursor;
    if (at_ >= count) at_ = count - 1;

    keys::Presses& k = g_rt.ui.keys;
    k.read();
    k.fresh |= g_garage_test;                                // the test channel: veh garage up | down | do | shut
    g_garage_test = 0;
    const hud::Hand hand = hud::hand();                      // the mouse
    if (hand.moved && hand.row < count) at_ = hand.row;
    if (hand.notches) at_ = (std::max)(0, (std::min)(count - 1, at_ - hand.notches));
    if (hand.clicks && hand.row >= 0) k.fresh |= 1u << keys::Enter;
    if (hand.backs) k.fresh |= 1u << keys::Back;
    if (k.hit(keys::Up)) at_ = (at_ + count - 1) % count;
    if (k.hit(keys::Down)) at_ = (at_ + 1) % count;
    if (k.hit(keys::Enter) || k.hit(keys::Use) || k.hit(keys::Space)) {
        if (items[at_].action_id == 99) close_garage_ui();
        else execute_garage_action(items[at_]);
    } else if (k.hit(keys::Back) || k.hit(keys::Garage)) close_garage_ui();

    if (g_rt.ui.open) render_garage_overlay(items);
}

// ---------------------------------------------------------------------------
// Garage bay reconciliation, rare spawning, LOD selection & snapshot publishing
// ---------------------------------------------------------------------------
void reconcile_owned_bays(uint8_t* lara) {
    if (pop_recovery_pending() || g_rt.pop_disabled_for_level) return;
    if (global<int32_t>(tr1::RVA_LEVEL_NUMBER) != 0) return;
    const uintptr_t items_p = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t lara_p  = reinterpret_cast<uintptr_t>(lara);
    if (!are_level_pointers_coherent(items_p, lara_p)) return;
    if (g_rt.loaded_items_ptr != 0u && items_p != g_rt.loaded_items_ptr) return;
    float lx = 0.0f, ly = 0.0f, lz = 0.0f;
    float ex = 0.0f, ey = 0.0f, ez = 0.0f;
    float cfx = 0.0f, cfz = 1.0f;
    read_camera_eye_and_forward(lara, lx, ly, lz, ex, ey, ez, cfx, cfz);
#if TRMOD_ENABLE_POPULATION_BRIDGE
#endif
    bool any_deferred = false;

    for (int b = 0; b < veh::kGarageBays; ++b) {
        const auto& slot = g_rt.garage.bays[b];
        if (!slot.occupied || slot.quarantined || !slot.def_id[0]) continue;
        if (g_rt.reg_owner.find_by_bay(b) != nullptr) continue;

        const float sx = slot.outside_garage ? slot.parked_x : (veh::kManorBays[b].x_blk * 1024.0f);
        const float sy = slot.outside_garage ? slot.parked_y : veh::kManorBays[b].y_u;
        const float sz = slot.outside_garage ? slot.parked_z : (veh::kManorBays[b].z_blk * 1024.0f);
        const float syaw = slot.outside_garage ? slot.parked_yaw : (veh::kManorBays[b].yaw_deg * kPi / 180.0f);
        int sroom = slot.outside_garage ? slot.parked_room : veh::kManorBays[b].room;
        if (!valid_room_index(sroom)) sroom = valid_room_index(veh::kManorBays[b].room) ? veh::kManorBays[b].room : 0;

        VehicleHandle h{};
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord) {
            h = g_rt.pop_coord->acquire_carrier_coordinated(
                carriers_view(lara), slot.def_id, CarrierRole::OwnedBay, b, "",
                scale::world_pos_from_float(sx, sy, sz), syaw, sroom,
                scale::VehicleRoleKind::OwnedOrOneOff, &g_rt.garage,
                &street_carrier_occupied, nullptr);
            if (!h.valid() && g_rt.pop_coord->needs_recovery()) {
                any_deferred = true;
                break;
            }
        } else
#endif
        {
            h = g_rt.reg_owner.acquire_carrier(slot.def_id, CarrierRole::OwnedBay, b, "",
                                               lx, lz, cfx, cfz, sx, sy, sz, syaw, sroom,
                                               &g_rt.garage, &street_carrier_occupied, nullptr);
        }
        if (VehicleInstance* inst = g_rt.reg_owner.find(h)) {
            sync_carrier_to_native(*inst);
            log("vehicles: restored garage bay %d (%s) inst=%u onto carrier item %d", b, slot.def_id, inst->handle.id, inst->native_item);
        } else {
            // Retain the saved bay and retry deployment once a strict >90b off-camera candidate exists.
            any_deferred = true;
        }
    }
    g_rt.bay_retry_cd = any_deferred ? 60 : 0;
}

int find_nearest_owner_npc(float sx, float sy, float sz) {
    if (!street::state().ready) return -1;
    int best = -1;
    float best_d = 28.0f * 1024.0f;
    for (int i = 1; i < street::capacity; ++i) {
        if (!street::person(i) || street::driver(i)) continue;
        uint8_t* it = item_at(i);
        if (!it || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0) continue;
        const float nx = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_X));
        const float ny = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Y));
        const float nz = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Z));
        if (std::fabs(ny - sy) > 700.0f) continue;
        const float d = std::hypot(nx - sx, nz - sz);
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

void tick_rare_spawns(uint8_t* lara) {
    if (!lara || --g_rt.rare_spawn_cd > 0) return;
    g_rt.rare_spawn_cd = 150; // check every 5 seconds
    if (pop_recovery_pending()) return;

    float lx = 0.0f, ly = 0.0f, lz = 0.0f;
    float ex = 0.0f, ey = 0.0f, ez = 0.0f;
    float cfx = 0.0f, cfz = 1.0f;
    read_camera_eye_and_forward(lara, lx, ly, lz, ex, ey, ez, cfx, cfz);
#if TRMOD_ENABLE_POPULATION_BRIDGE
#endif

    // 1. Distance-despawn sweep: reclaim unowned leased carriers > 95 blocks away and behind camera
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        if (pop_recovery_pending()) return;
        VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        if (!inst->leased_carrier || inst->bay_index >= 0 || inst->occupied_by_player) continue;
        if (inst->role != CarrierRole::RareSpawn) continue;
        if (inst->health.fire_stage >= veh::FireStage::EngineFire && inst->health.fire_stage <= veh::FireStage::FullFire)
            continue;
        const float dx = inst->sim.x - lx, dz = inst->sim.z - lz;
        const float d_blk = std::hypot(dx, dz) / 1024.0f;
        const float dot = dx * cfx + dz * cfz;
        if (d_blk > 95.0f && dot < 0.0f) {
            const int native_item = inst->native_item;
            const VehicleHandle h_rel = inst->handle;
            bool released = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (g_rt.pop_active && g_rt.pop_coord) {
                released = g_rt.pop_coord->release_carrier_coordinated(h_rel, &g_rt.garage);
            } else
#endif
            {
                released = g_rt.reg_owner.release_carrier(h_rel, &g_rt.garage);
            }
            if (released && g_rt.reg_owner.find(h_rel) == nullptr &&
                !g_rt.reg_owner.is_leased_carrier(native_item)) {
                restore_carrier_native(native_item);
            } else if (!released && pop_recovery_pending()) {
                return;
            }
        }
    }

    const int wticks = current_world_ticks();
    const auto dl = year::light(wticks);
    const auto wf = weather::effective(wticks);
    const bool raining = wf.rate > 0.15f;
    const bool clear_sky = wf.rate <= 0.05f && wf.wet <= 0.15f;

    for (const auto& def : g_rt.defs.defs) {
        if (pop_recovery_pending()) return;
        if (def.rarity != veh::Rarity::Rare && def.rarity != veh::Rarity::OneOff) continue;
        if (def.object_id < 0 || def.object_id > veh::kMaxObjectId || !g_rt.slot_valid[def.object_id]) continue;
        for (int s = 0; s < def.spawn_count; ++s) {
            if (pop_recovery_pending()) return;
            const auto& sp = def.spawns[s];
            if (!valid_room_index(sp.room)) continue;
            const float sx = sp.x_blk * 1024.0f, sz = sp.z_blk * 1024.0f;
            const float d_blk = std::hypot(sx - lx, sz - lz) / 1024.0f;
            if (d_blk > 75.0f || d_blk < 12.0f) continue;

            bool occupied = false;
            for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
                const VehicleInstance* inst = g_rt.reg_owner.slot(i);
                if (!inst || !inst->active || inst->suspended) continue;
                if (std::hypot(inst->sim.x - sx, inst->sim.z - sz) < 1536.0f) { occupied = true; break; }
            }
            const float mins_since = g_rt.rare_cd.minutes_since(def.id, sp.id, g_rt.tick);
            if (!veh::spawn_eligible(def, sp, g_rt.garage, dl.hour, raining, clear_sky, mins_since, occupied)) {
                if (cfg_testing()) {
                    log("vehicles: rare_skip %s (%s) d=%.1f hr=%.2f rain=%d clr=%d mins=%.1f occ=%d oo=%u live=%d",
                        def.id, sp.id, d_blk, dl.hour, raining ? 1 : 0, clear_sky ? 1 : 0,
                        mins_since, occupied ? 1 : 0,
                        static_cast<unsigned>(veh::one_off_state(g_rt.garage, def.id)),
                        veh::one_off_is_world_live(g_rt.garage, def.id) ? 1 : 0);
                }
                continue;
            }

            VehicleHandle h{};
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (g_rt.pop_active && g_rt.pop_coord) {
                h = g_rt.pop_coord->acquire_carrier_coordinated(
                    carriers_view(lara), def.id, CarrierRole::RareSpawn, -1, sp.id,
                    scale::world_pos_from_float(sx, sp.y_u, sz),
                    sp.yaw_deg * kPi / 180.0f, sp.room,
                    scale::VehicleRoleKind::OwnedOrOneOff, &g_rt.garage,
                    &street_carrier_occupied, nullptr);
            } else
#endif
            {
                h = g_rt.reg_owner.acquire_carrier(def.id, CarrierRole::RareSpawn, -1, sp.id,
                                                   lx, lz, cfx, cfz,
                                                   sx, sp.y_u, sz, sp.yaw_deg * kPi / 180.0f, sp.room,
                                                   &g_rt.garage, &street_carrier_occupied, nullptr);
            }
            if (VehicleInstance* inst = g_rt.reg_owner.find(h)) {
                if (sp.owner_npc) inst->owner_npc = find_nearest_owner_npc(sx, sp.y_u, sz);
                sync_carrier_to_native(*inst);
                g_rt.rare_cd.record_spawn(def.id, sp.id, g_rt.tick);
                log("vehicles: spawned %s (%s) inst=%u at %.1f %.1f on carrier item %d (owner=%d)",
                    def.id, sp.id, inst->handle.id, sp.x_blk, sp.z_blk, inst->native_item, inst->owner_npc);
                return;
            }
            if (cfg_testing()) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
                const unsigned op_st = (g_rt.pop_active && g_rt.pop_coord)
                    ? static_cast<unsigned>(g_rt.pop_coord->last_op_status()) : 0u;
#else
                const unsigned op_st = 0u;
#endif
                log("vehicles: rare_carrier_failed %s (%s) leased=%d err=%u op=%u",
                    def.id, sp.id, g_rt.reg_owner.leased_count(),
                    static_cast<unsigned>(g_rt.reg_owner.last_transfer_error()), op_st);
            }
        }
    }
}

void publish_snapshots(uint8_t* lara) {
    // 1. Frustum-aware Distance LOD selection across all active vehicles
    const int* eye = camera_render_eye();
    const float ex = eye ? static_cast<float>(eye[0]) : (lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)) : 0.0f);
    const float ey = eye ? static_cast<float>(eye[1]) : (lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)) : 0.0f);
    const float ez = eye ? static_cast<float>(eye[2]) : (lara ? static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)) : 0.0f);

    // Camera forward vector (RVA_CAMERA_POS_X -> RVA_CAMERA_TARGET_X) so cars behind camera never steal HD slots
    float cfx = 0.0f, cfz = 1.0f;
    {
        const float cx = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_POS_X));
        const float cz = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_POS_X + 8));
        const float tx = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_TARGET_X));
        const float tz = static_cast<float>(global<int32_t>(tr1::RVA_CAMERA_TARGET_X + 8));
        const float dl = std::hypot(tx - cx, tz - cz);
        if (dl > 1.0f) {
            cfx = (tx - cx) / dl;
            cfz = (tz - cz) / dl;
        } else if (lara) {
            const float lyaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
            cfx = std::sin(lyaw);
            cfz = std::cos(lyaw);
        }
    }

    for (int i = 0; i < kItemBudgetLimit; ++i) g_item_lod[i] = VehicleLod::Classic;

    const bool hd_mode = is_hd_graphics();
    LodCandidate cands[kRenderMaxCars]{};
    VehicleInstance* cand_inst[kRenderMaxCars]{};
    int ncands = 0;

    for (int i = 0; i < g_rt.reg_owner.slot_count() && ncands < kRenderMaxCars; ++i) {
        VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        if (inst->native_item < 0 || inst->native_item >= kItemBudgetLimit) continue;

        const float dx = inst->sim.x - ex;
        const float dy = inst->sim.y - ey;
        const float dz = inst->sim.z - ez;
        const float d_horiz = std::hypot(dx, dz);

        LodCandidate& c = cands[ncands];
        c.index = ncands;
        c.dist_blk = std::sqrt(dx * dx + dy * dy + dz * dz) / 1024.0f;
        c.is_player = (g_rt.player_veh.valid() && inst->handle == g_rt.player_veh);
        c.in_view = c.is_player || (c.dist_blk <= kDefaultCullDistBlocks);
        // Forward view cone (~75 deg half-angle => cos > 0.25) or within 4.5 blocks of camera eye
        c.in_frustum = c.is_player || (c.dist_blk <= 4.5f) || (d_horiz > 1.0f && ((dx * cfx + dz * cfz) / d_horiz) > 0.25f);
        c.is_wreck = inst->wrecked_shell;
        c.burning = (inst->health.fire_stage >= veh::FireStage::EngineFire && inst->health.fire_stage <= veh::FireStage::FullFire);
        bool slot_has_trm = false;
        if (hd_mode && inst->object_id >= 0 && inst->object_id <= veh::kMaxObjectId) {
            slot_has_trm = (at<void*>(object_at(inst->object_id), OBJECT_HD_MESH) != nullptr);
        }
        c.has_hd = hd_mode && slot_has_trm;
        cand_inst[ncands] = inst;
        ++ncands;
    }

    // Precompute unique_anchor once per tick so GL draw_qualified_vehicle never locks render_mu
    for (int i = 0; i < ncands; ++i) {
        VehicleInstance* a = cand_inst[i];
        bool uniq = true;
        for (int j = 0; j < ncands; ++j) {
            if (i == j) continue;
            const VehicleInstance* b = cand_inst[j];
            if (b->object_id != a->object_id) continue;
            const float dx = b->sim.x - a->sim.x;
            const float dz = b->sim.z - a->sim.z;
            if (dx * dx + dz * dz < 160.0f * 160.0f) { uniq = false; break; }
        }
        a->unique_anchor = uniq;
    }

    LodConfig lcfg{};
    lcfg.max_hd_cars = g_cfg.max_hd_cars;
    select_vehicle_lods(cands, ncands, lcfg);

    VehicleRenderFrame rf{};
    rf.seq = ++g_rt.render_seq;
    for (int i = 0; i < ncands; ++i) {
        VehicleInstance* inst = cand_inst[i];
        g_item_lod[inst->native_item] = cands[i].chosen;
        if (cands[i].chosen == VehicleLod::Culled) continue;
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        if (!def) continue;
        if (rf.count < kRenderMaxCars) {
            build_render_item(*inst, *def, cands[i].chosen, rf.items[rf.count++]);
        }
    }
    publish_render_frame(rf);

    // 2. Batched Pre-Bloom FX packet (particles, checkpoint beacons, skids, petrol trail nodes)
    VehicleFxPacket fx{};
    fx.seq = rf.seq;
    const int beacon_reserve = g_rt.activity.active ? 10 : 0;
    const int max_part = (std::max)(0, kMaxFxBillboards - beacon_reserve);
    fx.billboard_count = (g_rt.particle_count > max_part) ? max_part : g_rt.particle_count;
    for (int i = 0; i < fx.billboard_count; ++i) {
        const auto& p = g_rt.particles[i];
        const float fade = 1.0f - static_cast<float>(p.life) / static_cast<float>(p.max_life);
        fx.billboards[i] = {p.x, p.y, p.z, p.size, p.r, p.g, p.b, p.a * fade, p.rot, p.kind};
    }
    if (g_rt.activity.active && fx.billboard_count < kMaxFxBillboards) {
        fx.billboard_count += emit_checkpoint_beacon_billboards(
            g_rt.activity, g_rt.tick, fx.billboards + fx.billboard_count, kMaxFxBillboards - fx.billboard_count);
    }
    fx.skid_count = (g_rt.skid_count > kMaxFxSkids) ? kMaxFxSkids : g_rt.skid_count;
    for (int i = 0; i < fx.skid_count; ++i) {
        fx.skids[i] = g_rt.skids[i];
    }
    for (int i = 0; i < g_rt.reg_owner.slot_count() && fx.petrol_count < kMaxFxPetrol; ++i) {
        const VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        for (int n = 0; n < inst->health.fuel_trail_count && fx.petrol_count < kMaxFxPetrol; ++n) {
            const auto& tn = inst->health.fuel_trail[n];
            if (tn.life <= 0.0f) continue;
            fx.petrol[fx.petrol_count++] = {tn.x, tn.y - 3.0f, tn.z, 130.0f, clampf(tn.life / 10.0f, 0.1f, 0.85f), tn.burning};
        }
    }
    publish_fx_packet(fx);

    // 3. Map & Minimap pins (Manor Garage, Coachworks, up to 4 owned cars, active Time Trial checkpoint)
    VehicleMapPins pins{};
    if (g_rt.level == 0) {
        auto add_pin = [&](MapPinKind k, float xb, float zb, int rm, int bay, bool wrk, const uint8_t rgb[3], const char* lbl) {
            if (pins.count >= kMaxMapPins) return;
            VehicleMapPin& mp = pins.pins[pins.count++];
            mp.kind = k; mp.x_blk = xb; mp.z_blk = zb; mp.room = rm; mp.bay = bay; mp.wrecked = wrk;
            std::memcpy(mp.paint, rgb, 3);
            copy_cstr(mp.label, lbl);
        };
        const uint8_t gold[3] = {245, 198, 78};
        const uint8_t cyan[3] = {96, 218, 224};
        add_pin(MapPinKind::ManorGarage, 74.5f, 46.8f, 77, -1, false, gold, "Croft Manor Garage");
        add_pin(MapPinKind::Coachworks, veh::kCoachworksBay.x_blk, veh::kCoachworksBay.z_blk,
                veh::kCoachworksBay.room, -1, false, cyan, "Coachworks");

        for (int b = 0; b < veh::kGarageBays; ++b) {
            const auto& slot = g_rt.garage.bays[b];
            if (!slot.occupied) continue;
            const VehicleInstance* inst = g_rt.reg_owner.find_by_bay(b);
            const float xb = inst ? (inst->sim.x / 1024.0f) : (slot.outside_garage ? slot.parked_x / 1024.0f : veh::kManorBays[b].x_blk);
            const float zb = inst ? (inst->sim.z / 1024.0f) : (slot.outside_garage ? slot.parked_z / 1024.0f : veh::kManorBays[b].z_blk);
            const int rm = inst ? inst->room : slot.parked_room;
            add_pin(MapPinKind::OwnedCar, xb, zb, rm, b, slot.wrecked, slot.paint, slot.def_id);
        }

        if (g_rt.activity.active && g_rt.activity.next_cp < g_rt.activity.bound_def.checkpoint_count) {
            const auto& cp = g_rt.activity.bound_def.points[g_rt.activity.next_cp];
            const uint8_t red[3] = {255, 86, 68};
            add_pin(MapPinKind::TrialCheckpoint, cp.x_blk, cp.z_blk, -1, -1, false, red, "Checkpoint");
        }
    }
    publish_map_pins(pins);

    // 4. Camera FX (FOV widening + surface/flat-tyre/fire shudder)
    VehicleCameraFx cam{};
    cam.hd_fov_enabled = g_cfg.camera_fov && is_hd_graphics();
    cam.shake_enabled = g_cfg.camera_shake;
    if (const VehicleInstance* pv = g_rt.reg_owner.find(g_rt.player_veh)) {
        if (const veh::VehicleDef* def = g_rt.defs.find(pv->def_id)) {
            cam.active = (g_rt.phase == RidePhase::Driving);
            // Use ground speed through a slide. Projected wheel speed can
            // change sharply while the car is still moving just as fast.
            const float ground = std::hypot(pv->sim.vx, pv->sim.vz);
            const float top = (std::max)(40.f, def->handling.top_speed);
            const float vnorm = clampf(ground / top, 0.f, 1.25f);
            cam.speed_norm = vnorm;
            const float rush = clampf((ground - 16.f) / (.87f*top), 0.f, 1.f);
            const float widen = rush * rush * (3.f - 2.f * rush);
            cam.fov_delta_deg = cam.hd_fov_enabled ?
                (9.2f + 3.f * clampf((ground - 220.f) / 200.f, 0.f, 1.f)) * widen + (pv->sim.nitrous_on ? .8f : 0.f) : 0.f;
            float flat_shake = 0.0f;
            for (int w = 0; w < 4; ++w) if (pv->fx.tyre_flat[w]) flat_shake += 0.28f;
            cam.shake_amp = cam.shake_enabled ? clampf((flat_shake + pv->fx.wobble_amp * 0.4f) * vnorm, 0.0f, 1.0f) : 0.0f;
            cam.shudder_amp = cam.shake_enabled ? clampf(pv->fx.shudder, 0.0f, 1.0f) : 0.0f;
        }
    }
    publish_camera_fx(cam);
}

// Inject harmless dynamic light on Classic mode / rock=0 for burning cars (matching flare.cpp DYN_* layout)
void inject_classic_fire_lights() {
    if (is_hd_graphics() && rock_mod.on) return;
    int32_t& dyn_count = global<int32_t>(tr1::RVA_DYN_COUNT);
    if (dyn_count < 0 || dyn_count >= tr1::DYN_MAX) return;
    uint8_t* dyn_base = g_base + tr1::RVA_DYN_LIGHTS;
    const uint8_t dyn_type = g_base[tr1::RVA_DYN_TYPE];
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        if (dyn_count >= tr1::DYN_MAX) break;
        const VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        if (inst->health.fire_stage != veh::FireStage::EngineFire &&
            inst->health.fire_stage != veh::FireStage::FullFire) continue;
        const bool full = (inst->health.fire_stage == veh::FireStage::FullFire);
        const int jitter = static_cast<int>(std::sin(static_cast<float>(g_rt.tick) * 0.7f + static_cast<float>(i)) * 22.0f);
        uint8_t* d = dyn_base + static_cast<size_t>(dyn_count++) * tr1::DYN_STRIDE;
        at<int32_t>(d, tr1::DYN_X) = whole(inst->sim.x);
        at<int32_t>(d, tr1::DYN_Y) = whole(inst->sim.y) - 240;
        at<int32_t>(d, tr1::DYN_Z) = whole(inst->sim.z);
        at<uint16_t>(d, tr1::DYN_FALLOFF) = static_cast<uint16_t>((full ? 18u : 13u) << 8);
        d[tr1::DYN_TYPE] = dyn_type;
        d[tr1::DYN_ON]   = 1;
        d[tr1::DYN_R]    = 255;
        d[tr1::DYN_G]    = static_cast<uint8_t>(clampf(static_cast<float>((full ? 148 : 124) + jitter), 60.0f, 220.0f));
        d[tr1::DYN_B]    = 44;
    }
}

void emit_fire_and_surface_fx(VehicleInstance& inst, const veh::VehicleDef& def) {
    const float cs = std::cos(inst.sim.yaw), sn = std::sin(inst.sim.yaw);
    auto world_pt = [&](const veh::Vec3& lp, float& wx, float& wy, float& wz) {
        wx = inst.sim.x + lp.x * cs + lp.z * sn;
        wy = inst.sim.y + lp.y;
        wz = inst.sim.z - lp.x * sn + lp.z * cs;
    };

    float ex = 0, ey = 0, ez = 0;
    world_pt(def.damage.engine_pos, ex, ey, ez);

    switch (inst.health.fire_stage) {
    case veh::FireStage::SteamWhite:
        if ((g_rt.tick % 4u) == 0u)
            emit_particle(FxSpriteKind::Steam, ex, ey, ez, (frand01() - 0.5f) * 6.0f, -12.0f, (frand01() - 0.5f) * 6.0f,
                          72.0f, 3.0f, 0.92f, 0.94f, 0.96f, 0.42f, 26);
        break;
    case veh::FireStage::SmokeGrey:
        if ((g_rt.tick % 3u) == 0u)
            emit_particle(FxSpriteKind::Smoke, ex, ey, ez, (frand01() - 0.5f) * 8.0f, -15.0f, (frand01() - 0.5f) * 8.0f,
                          92.0f, 4.0f, 0.56f, 0.56f, 0.58f, 0.58f, 34);
        break;
    case veh::FireStage::SmokeBlack:
        if ((g_rt.tick % 2u) == 0u)
            emit_particle(FxSpriteKind::Smoke, ex, ey, ez, (frand01() - 0.5f) * 10.0f, -18.0f, (frand01() - 0.5f) * 10.0f,
                          112.0f, 5.0f, 0.14f, 0.14f, 0.15f, 0.78f, 40);
        break;
    case veh::FireStage::EngineFire:
        emit_particle(FxSpriteKind::Flame, ex + (frand01() - 0.5f) * 140.0f, ey, ez + (frand01() - 0.5f) * 140.0f,
                      (frand01() - 0.5f) * 8.0f, -20.0f, (frand01() - 0.5f) * 8.0f,
                      115.0f, 3.5f, 1.0f, 0.56f, 0.14f, 0.90f, 16);
        if ((g_rt.tick % 2u) == 0u)
            emit_particle(FxSpriteKind::Smoke, ex, ey - 80.0f, ez, 0.0f, -22.0f, 0.0f,
                          130.0f, 5.5f, 0.10f, 0.10f, 0.10f, 0.85f, 42);
        break;
    case veh::FireStage::FullFire:
        for (int k = 0; k < 2; ++k) {
            emit_particle(FxSpriteKind::Flame,
                          inst.sim.x + (frand01() - 0.5f) * def.body.half_width * 1.4f,
                          inst.sim.y - 180.0f - frand01() * 200.0f,
                          inst.sim.z + (frand01() - 0.5f) * (def.body.front + def.body.rear) * 0.7f,
                          (frand01() - 0.5f) * 12.0f, -26.0f, (frand01() - 0.5f) * 12.0f,
                          175.0f, 5.0f, 1.0f, 0.44f, 0.08f, 0.96f, 18);
        }
        emit_particle(FxSpriteKind::Smoke, inst.sim.x, inst.sim.y - 380.0f, inst.sim.z,
                      0.0f, -26.0f, 0.0f, 180.0f, 7.0f, 0.08f, 0.08f, 0.08f, 0.90f, 48);
        break;
    case veh::FireStage::Wrecked:
        if (inst.health.smoulder_timer > 0.0f && (g_rt.tick % 6u) == 0u) {
            emit_particle(FxSpriteKind::Smoke, ex, ey, ez, 0.0f, -10.0f, 0.0f,
                          96.0f, 3.0f, 0.34f, 0.34f, 0.36f, 0.40f, 44);
        }
        break;
    default:
        break;
    }

    // Wheel slip skid marks, bare-rim sparks, and wet spray
    const float spd = std::fabs(inst.sim.speed);
    if (spd > 16.0f) {
        for (int w = 0; w < def.wheel_count; ++w) {
            if (!inst.sim.wheel_ground[w]) continue;
            float wx = 0, wy = 0, wz = 0;
            world_pt(def.wheels[w].pos, wx, wy, wz);
            if (inst.fx.tyre_shredded[w]) {
                emit_particle(FxSpriteKind::Spark, wx, inst.sim.y - 16.0f, wz,
                              -inst.sim.vx * 0.4f + (frand01() - 0.5f) * 20.0f, -16.0f,
                              -inst.sim.vz * 0.4f + (frand01() - 0.5f) * 20.0f,
                              20.0f, -0.5f, 1.0f, 0.72f, 0.22f, 1.0f, 10);
            }
            if (inst.sim.wheel_slip[w] > 0.32f || inst.sim.locked_brakes) {
                const float pwx = inst.prev_x + def.wheels[w].pos.x * std::cos(inst.prev_yaw) + def.wheels[w].pos.z * std::sin(inst.prev_yaw);
                const float pwz = inst.prev_z - def.wheels[w].pos.x * std::sin(inst.prev_yaw) + def.wheels[w].pos.z * std::cos(inst.prev_yaw);
                emit_skid(pwx, inst.prev_y, pwz, wx, inst.sim.y, wz, 34.0f, clampf(inst.sim.wheel_slip[w], 0.25f, 0.75f), 0);
                if ((g_rt.tick % 2u) == 0u) {
                    emit_particle(FxSpriteKind::Smoke, wx, inst.sim.y - 24.0f, wz,
                                  (frand01() - 0.5f) * 8.0f, -8.0f, (frand01() - 0.5f) * 8.0f,
                                  66.0f, 4.0f, 0.80f, 0.80f, 0.82f, 0.42f, 20);
                }
            }
        }
    }
}

veh::SoundCue door_cue(const veh::VehicleDef& def) { return def.engine.timbre == veh::Timbre::OldSix ? veh::SoundCue::DoorThin : veh::SoundCue::DoorClunk; }
void door_sound(const VehicleInstance& car, const veh::VehicleDef& def, bool opening, float gain) {
    if (vehiclefoley::play(car.sim.x, car.sim.y, car.sim.z, opening, g_rt.phase==RidePhase::Entering)) return;
    veh_audio::push_cue_3d(door_cue(def),gain,car.sim.x/1024,car.sim.y/1024,car.sim.z/1024);
}
// The door she gets in or out by: heard when it leaves its frame, and when it falls back into it. Every tick of getting in or out.
void hear_door(const VehicleInstance& car, const veh::VehicleDef& def, bool over = false) {
    static float leaf = 0;
    static uint32_t whose = 0;
    float open = 0;
    if (!over) for (int d = 0; d < def.door_count; ++d) open = (std::max)(open, car.door_open[d]);
    if (whose != car.handle.id) { whose = car.handle.id; leaf = 0; }
    const bool told = g_rt.forced_exit || (g_rt.exchange_side && street::state().modernTransfer);      // those two say it themselves
    if (!told && (leaf > .04f) != (open > .04f))
        door_sound(car,def,open>.04f,open>.04f ? .30f : .66f);
    leaf = open;
}

void publish_vehicle_audio(const VehicleInstance* pv, const veh::VehicleDef* def, const veh::Input& in) {
    if (!pv || !def) {
        veh::AudioParams off{};
        off.on = false;
        // Pick the NEAREST active alarming or burning vehicle to camera_render_eye()
        const int* eye = camera_render_eye();
        const float ex = eye ? static_cast<float>(eye[0]) : 0.0f;
        const float ey = eye ? static_cast<float>(eye[1]) : 0.0f;
        const float ez = eye ? static_cast<float>(eye[2]) : 0.0f;
        const VehicleInstance* best = nullptr;
        float best_d2 = 1e30f;
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            const VehicleInstance* o = g_rt.reg_owner.slot(i);
            if (!o || !o->active || o->suspended) continue;
            if (!o->alarm_active && o->fx.fire_intensity <= 0.05f) continue;
            const float dx = o->sim.x - ex, dy = o->sim.y - ey, dz = o->sim.z - ez;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best_d2) { best_d2 = d2; best = o; }
        }
        if (best) {
            off.alarm_on = best->alarm_active;
            off.fire_intensity = best->fx.fire_intensity;
            off.gain = g_cfg.engine_volume;
            veh_audio::publish(off, best->sim.x / 1024.0f, best->sim.y / 1024.0f, best->sim.z / 1024.0f, g_cfg.engine_volume);
            return;
        }
        veh_audio::publish(off, 0.0f, 0.0f, 0.0f, g_cfg.engine_volume);
        return;
    }

    veh::AudioParams ap{};
    ap.on = (g_rt.phase == RidePhase::Driving) && !pv->fx.stalled && !pv->wrecked_shell;
    ap.model = veh::drive_model(def->object_id, def->id);
    ap.gear = pv->sim.gear;
    ap.timbre = def->engine.timbre;
    ap.horn = def->engine.horn;
    ap.rpm = pv->sim.rpm;
    ap.redline = def->engine.redline_rpm;
    ap.load = clampf(in.gas, 0.0f, 1.0f);
    ap.speed = std::hypot(pv->sim.vx, pv->sim.vz);
    ap.top_speed = def->handling.top_speed;
    ap.turbo = pv->sim.turbo_boost * def->engine.turbo;
    float max_slip = 0.0f;
    bool rim_spark = false;
    for (int w = 0; w < def->wheel_count; ++w) {
        if (pv->sim.wheel_slip[w] > max_slip) max_slip = pv->sim.wheel_slip[w];
        if (pv->fx.tyre_shredded[w] && ap.speed > 12.0f) rim_spark = true;
    }
    ap.skid_slip = max_slip;
    ap.rim_spark = rim_spark ? clampf(ap.speed / 120.0f, 0.2f, 1.0f) : 0.0f;
    ap.fire_intensity = pv->fx.fire_intensity;
    ap.gain = def->engine.volume * g_cfg.engine_volume;
    ap.surface = road_surface(pv->room, pv->sim.x, pv->sim.z, veh::Surface::Asphalt);
    ap.wet = weather::effective(current_world_ticks()).wet;
    ap.shift_dip = (pv->sim.shift_ticks > 0);
    ap.backfire = pv->sim.backfire_pop;
    ap.misfire = pv->fx.misfire_cut;
    ap.rev_cut = pv->sim.rev_cut;
    ap.horn_on = in.horn;
    ap.alarm_on = pv->alarm_active;
    ap.nitrous = pv->sim.nitrous_on;
    ap.open_air = (def->archetype == veh::Archetype::TwoWheel || def->archetype == veh::Archetype::Pedal);
    veh_audio::publish(ap, pv->sim.x / 1024.0f, pv->sim.y / 1024.0f, pv->sim.z / 1024.0f, g_cfg.engine_volume);
}

void fail_safe_disable_population_for_level(const char* reason,
                                            int cur_level, uint32_t cur_gen, uintptr_t cur_items) {
    const char* why = (reason && reason[0]) ? reason : "ambiguous storage";
    std::snprintf(g_rt.pop_stop_reason, sizeof(g_rt.pop_stop_reason), "%s", why);
    if (!g_rt.pop_fail_safe_logged) {
        g_rt.pop_fail_safe_logged = true;
        log("vehicles: fail-safe disabling population for level %d (gen=%u): %s",
            cur_level, cur_gen, why);
    }
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_start_logged) {
        g_rt.pop_start_logged = false;
        log("population: stopped reason=fail-safe:%s lvl=%d gen=%u ticks=%llu",
            g_rt.pop_stop_reason, cur_level, cur_gen,
            static_cast<unsigned long long>(g_rt.pop_tick_num));
    }
#endif
    // Fail-safe: write nothing to native items, drop all leases from the registry,
    // never save an uncommitted garage state, and keep population off for the rest of this level.
    on_level_exit(false);
    g_rt.pop_disabled_for_level = true;
    g_rt.pop_disabled_level     = cur_level;
    g_rt.pop_disabled_gen       = cur_gen;
    g_rt.pop_disabled_items_ptr = cur_items;
}

void log_population_status() {
    int cur_level = -1;
    int32_t cur_timer = -1;
    uintptr_t items_p = 0u;
    uintptr_t lara_p  = 0u;
    if (g_base) {
        __try {
            cur_level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
            cur_timer = global<int32_t>(tr1::RVA_LEVEL_TIMER);
            items_p   = reinterpret_cast<uintptr_t>(items_base());
            lara_p    = reinterpret_cast<uintptr_t>(tr1::lara_item());
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            items_p = 0u;
            lara_p  = 0u;
        }
    }
    const uint32_t cur_gen = level_lifecycle_gen();
    const bool coherent = are_level_pointers_coherent(items_p, lara_p);
    int active_n = 0;
    int suspended_n = 0;
    char lease_buf[256] = {};
    size_t lpos = 0;
    for (int s = 0; s < g_rt.reg_owner.slot_count(); ++s) {
        const VehicleInstance* inst = g_rt.reg_owner.slot(s);
        if (!inst || !inst->active) continue;
        if (inst->suspended) {
            ++suspended_n;
            continue;
        }
        ++active_n;
        const bool is_leased = inst->leased_carrier ||
            (inst->native_item >= 0 && g_rt.reg_owner.is_leased_carrier(inst->native_item));
        if (is_leased && inst->native_item >= 0 && lpos + 1 < sizeof(lease_buf)) {
            uint32_t nat_mask = 0u;
            bool nat_ok = false;
            __try {
                if (uint8_t* it = item_at(inst->native_item)) {
                    nat_mask = at<uint32_t>(it, tr1::ITEM_MESH_BITS);
                    nat_ok = true;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                nat_ok = false;
            }
            const uint32_t sim_mask = inst->wrecked_shell ? 1u : inst->health.mesh_bits;
            const int n = std::snprintf(
                lease_buf + lpos, sizeof(lease_buf) - lpos, "%s%d:%s:%x/%x",
                lpos > 0 ? "," : "", inst->native_item,
                inst->def_id[0] ? inst->def_id : "?",
                sim_mask, nat_ok ? nat_mask : 0u);
            if (n > 0) lpos += static_cast<size_t>((std::min)(n, static_cast<int>(sizeof(lease_buf) - 1 - lpos)));
        }
    }
    if (lpos == 0) std::snprintf(lease_buf, sizeof(lease_buf), "none");

    int pop_on = 0;
    unsigned long long ticks = 0ull;
    unsigned long long pub_tick = 0ull;
    size_t pub_items = 0;
    int verify_ok = g_rt.reg_owner.verify_invariants(&g_rt.garage) ? 1 : 0;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord) {
        pop_on = 1;
        ticks = static_cast<unsigned long long>(g_rt.pop_tick_num);
        const auto& snap = scale::population_manager().snapshot();
        pub_tick = static_cast<unsigned long long>(snap.tick);
        pub_items = snap.native_items.size();
        verify_ok = g_rt.pop_coord->verify_wired_invariants(&g_rt.garage) ? 1 : 0;
    }
#endif
    const char* stop_why = "none";
    if (!g_cfg.enabled) {
        stop_why = "vehicles_disabled";
    } else if (g_rt.pop_disabled_for_level && g_rt.pop_stop_reason[0]) {
        stop_why = g_rt.pop_stop_reason;
    } else if (!g_cfg.pop_enabled) {
        stop_why = "population_disabled";
    } else if (!g_rt.ready) {
        stop_why = "waiting";
    }
    log("veh: pop ready=%d lvl=%d gen=%u items=0x%llX lara=0x%llX coherent=%d timer=%d "
        "active=%d suspended=%d leases=%d lease_items=%s pop_on=%d pop_off=%d recovery=%d "
        "stop_reason=\"%s\" retry=%d ticks=%llu pub_tick=%llu pub_items=%zu verify=%d",
        g_rt.ready ? 1 : 0, cur_level, cur_gen,
        static_cast<unsigned long long>(items_p),
        static_cast<unsigned long long>(lara_p),
        coherent ? 1 : 0, cur_timer,
        active_n, suspended_n, g_rt.reg_owner.leased_count(), lease_buf,
        pop_on, g_rt.pop_disabled_for_level ? 1 : 0,
        pop_recovery_pending() ? 1 : 0, stop_why, g_rt.bay_retry_cd,
        ticks, pub_tick, pub_items, verify_ok);
}

// ---------------------------------------------------------------------------
// Level lifecycle callback (post-exit: NEVER write into items_base())
// ---------------------------------------------------------------------------
void on_level_lifecycle_cb(int /*demo*/, bool exiting) {
    if (g_rt.shut_down) return;
    if (exiting) on_level_exit(false);
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
bool init() {
    if (g_rt.initialized) return g_cfg.enabled;
    g_rt.initialized = true;
    g_rt.shut_down = false;

    g_cfg.enabled       = cfg_int(L"vehicles", L"enabled", 1) != 0;
    g_cfg.pop_enabled   = cfg_int(L"population", L"enabled", 1) != 0;
    g_cfg.camera_fov    = cfg_int(L"vehicles", L"camera_fov", 1) != 0;
    g_cfg.camera_shake  = cfg_int(L"vehicles", L"camera_shake", 1) != 0;
    g_cfg.skid_marks    = cfg_int(L"vehicles", L"skid_marks", 1) != 0;
    g_cfg.ride_log      = cfg_int(L"vehicles", L"ride_log", 0) != 0;
    g_cfg.engine_volume = clampf(static_cast<float>(cfg_int(L"vehicles", L"engine_volume", 85)) / 100.0f, 0.0f, 1.5f);
    g_cfg.max_hd_cars   = cfg_int(L"vehicles", L"max_hd_cars", kDefaultMaxHdCars);
    if (g_cfg.max_hd_cars < 0) g_cfg.max_hd_cars = 0;
    if (g_cfg.max_hd_cars > kRenderMaxCars) g_cfg.max_hd_cars = kRenderMaxCars;

    set_vehicles_enabled(g_cfg.enabled);
    set_active_in_level(false);
    testctl_veh_handler() = &testctl_command;

    if (!g_cfg.enabled) {
        log("vehicles: disabled by [vehicles] enabled=0");
        return false;
    }

    level_lifecycle_install();
    level_lifecycle_register(&on_level_lifecycle_cb);
    skin_bones_register(&on_vehicle_skin_bones);
    body_part_register(&on_vehicle_body_part);
    shot_hooks_install();
    hitfx_vehicle_interceptor() = &on_vehicle_shot;

    wchar_t dir[MAX_PATH];
    swprintf_s(dir, L"%ls\\trr_vehicles", module_dir());
    g_rt.def_dir_stamp = scan_vehicle_dir_stamp(dir);
    load_def_bank_from_dir(dir, g_rt.defs);
    g_rt.reg_owner.set_def_bank(&g_rt.defs);

    log("vehicles: runtime ready (%zu defs, max_hd_cars=%d, fov=%d, shake=%d, skids=%d, vol=%d%%)",
        g_rt.defs.defs.size(), g_cfg.max_hd_cars, g_cfg.camera_fov ? 1 : 0,
        g_cfg.camera_shake ? 1 : 0, g_cfg.skid_marks ? 1 : 0, static_cast<int>(g_cfg.engine_volume * 100.0f));
    return true;
}

static VehicleHandle loaner{};
void on_level_exit(bool touch_native_items) {
    roads::reset();
    loaner={};
    grip::set(0);
    const int prev_level = g_rt.level;
    set_active_in_level(false);
    g_rt.ready = false;
    g_rt.level = -1;
    g_rt.garage_save_dirty = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_start_logged) {
        g_rt.pop_start_logged = false;
        log("population: stopped reason=%s lvl=%d gen=%u ticks=%llu",
            touch_native_items ? "reload_live" : "level_exit",
            prev_level, level_lifecycle_gen(),
            static_cast<unsigned long long>(g_rt.pop_tick_num));
    }
#else
    (void)prev_level;
#endif
    destroy_garage_overlay();
    destroy_activity_hud();
    if (touch_native_items) {
        // Restore leased traffic carriers only during an in-level reset while items_base() is live!
        for (int i = kFirstTrafficItem; i <= kLastTrafficItem; ++i) {
            if (g_rt.reg_owner.is_leased_carrier(i)) {
                __try { restore_carrier_native(i); } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
        }
    }
    uninstall_draw_wrappers();
    g_rt.phase = RidePhase::Idle;
    g_rt.player_veh = VehicleHandle{};
    g_rt.activity_veh = VehicleHandle{};
    g_rt.phase_ticks = 0;
    g_rt.theft_enter_ticks = 0;
    g_rt.enter_blend_x = 0.0f;
    g_rt.enter_blend_z = 0.0f;
    g_rt.entry_match = {};
    g_rt.drive_log_ticks = 0;
    g_rt.ride_seq_ticks = 0;
    g_rt.log_exit_done = false;
    g_rt.last_exited_veh = VehicleHandle{};
    g_rt.chase_cam_on = false;
    g_rt.cam_recenter_blend = false;
    g_rt.cam_dist_cur = 1536.0f;
    g_rt.has_pending_lara_frame = false;
    g_rt.has_last_drive_frame = false;
    g_rt.last_pose_from_clip = false;
    g_rt.car_clips.clear();
    g_rt.bail = BailState{};
    g_rt.theft = veh::TheftState{};
    g_rt.exchange_side = 0;
    g_rt.forced_exit=false;
    g_rt.displaced=-1;
    g_rt.activity = veh::ActivityState{};
    g_rt.events.clear();
    g_rt.particle_count = 0;
    g_rt.skid_count = 0;
    g_rt.skid_head = 0;
    g_rt.rare_spawn_cd = 150;
    g_rt.rare_cd.clear();
    for (auto& d : g_rt.debris) d = DebrisItem{};
    g_rt.bay_retry_cd = 0;
    g_rt.loaded_level = -1;
    g_rt.loaded_level_gen = 0u;
    g_rt.loaded_items_ptr = 0u;
    g_rt.loaded_rooms_ptr = 0u;
    g_rt.loaded_lara_ptr = 0u;
    g_rt.legacy_bike_native = LegacyNativePoseSnap{};
    g_rt.legacy_cycle_native = LegacyNativePoseSnap{};
    // Clear transient runtime-only live-one-off tracking (never serialized to VEH1) so
    // g_rt.garage stays invariant-consistent with an empty registry after level teardown.
    g_rt.garage.live_one_off_count = 0;
    std::memset(g_rt.garage.live_one_offs, 0, sizeof(g_rt.garage.live_one_offs));
#if TRMOD_ENABLE_POPULATION_BRIDGE
    clear_pending_native_repairs();
    if (g_rt.pop_active && g_rt.pop_coord) {
        if (!g_rt.level_exited) {
            g_rt.pop_coord->reload();
        }
        g_rt.pop_tick_num = 0;
    } else
#endif
    {
        g_rt.reg_owner.reset_for_reload();
    }
    g_rt.level_exited = true;
    g_rt.reload_det.reset();
    clear_all_channels();
    veh_audio::reset();
}

void shutdown(bool process_terminating) {
    if (g_rt.shut_down) return;
    const int prev_level = g_rt.level;
    g_rt.shut_down = true;
    set_active_in_level(false);
    g_rt.ready = false;
    g_rt.level = -1;
    g_rt.garage_save_dirty = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_start_logged && !process_terminating) {
        g_rt.pop_start_logged = false;
        log("population: stopped reason=shutdown lvl=%d gen=%u ticks=%llu",
            prev_level, level_lifecycle_gen(),
            static_cast<unsigned long long>(g_rt.pop_tick_num));
    }
#else
    (void)prev_level;
#endif
    g_rt.pop_disabled_for_level = false;
    g_rt.pop_fail_safe_logged = false;
    g_rt.pop_disabled_level = -1;
    g_rt.pop_disabled_gen = 0u;
    g_rt.pop_disabled_items_ptr = 0u;
    g_rt.pop_stop_reason[0] = '\0';
    g_rt.pop_start_logged = false;
    g_rt.staged_table_wait_logged = false;
    if (!process_terminating) {
        hitfx_vehicle_interceptor() = nullptr;
        testctl_veh_handler() = nullptr;
        destroy_garage_overlay();
        destroy_activity_hud();
        uninstall_draw_wrappers();
        veh_audio::reset();
    }
    g_rt.phase = RidePhase::Idle;
    g_rt.player_veh = VehicleHandle{};
    g_rt.activity_veh = VehicleHandle{};
    g_rt.reload_det.reset();
    g_rt.car_clips.clear();
    g_rt.rare_cd.clear();
    g_rt.has_last_drive_frame = false;
    g_rt.last_pose_from_clip = false;
    g_rt.level_exited = true;
    g_rt.bay_retry_cd = 0;
    g_rt.loaded_level = -1;
    g_rt.loaded_level_gen = 0u;
    g_rt.loaded_items_ptr = 0u;
    g_rt.loaded_rooms_ptr = 0u;
    g_rt.loaded_lara_ptr = 0u;
    g_rt.legacy_bike_native = LegacyNativePoseSnap{};
    g_rt.legacy_cycle_native = LegacyNativePoseSnap{};
    // Clear transient runtime-only live-one-off tracking (never serialized to VEH1) so
    // g_rt.garage stays invariant-consistent with an empty registry after level teardown.
    g_rt.garage.live_one_off_count = 0;
    std::memset(g_rt.garage.live_one_offs, 0, sizeof(g_rt.garage.live_one_offs));
#if TRMOD_ENABLE_POPULATION_BRIDGE
    clear_pending_native_repairs();
    if (g_rt.pop_coord) {
        g_rt.pop_coord->shutdown_final();
        g_rt.pop_coord.reset();
        g_rt.pop_active = false;
        g_rt.pop_tick_num = 0;
    } else {
        g_rt.reg_owner.shutdown_final();
    }
    if (!process_terminating && g_rt.pop_inited_mgr) {
        scale::population_manager().release_level_storage();
        g_rt.pop_inited_mgr = false;
    }
#else
    g_rt.reg_owner.shutdown_final();
#endif
    clear_all_channels();
}

bool hers(float x, float z, Standing& out) {
    float best = 1e12f;
    if (g_rt.ready) for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        const VehicleInstance* const v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || v->object_id < 0 || (v->bay_index < 0 && v->native_item != kResidentCarItem) || v->wrecked_shell) continue;
        const veh::VehicleDef* const def = g_rt.defs.find(v->def_id);
        if (!def || def->body.half_width < 260.0f) continue;                 // (a car, nothing on two wheels)
        const float d = std::hypot(v->sim.x - x, v->sim.z - z);
        if (d >= best) continue;
        best = d;
        out = {v->native_item, v->object_id, v->sim.x, v->sim.y, v->sim.z, v->sim.yaw, v->sim.pitch};
    }
    return best < 1e12f;
}
int standing(Standing* out, int room) {
    int n = 0;
    if (g_rt.ready) for (int i = 0; i < g_rt.reg_owner.slot_count() && n < room; ++i) {
        const VehicleInstance* const v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || (v->city_thing >= 0 && v->bay_index < 0) || v->occupied_by_player || v->object_id < 0) continue;
        const veh::VehicleDef* const def = g_rt.defs.find(v->def_id);
        if (!def || def->body.half_width < 260.0f) continue;
        out[n++] = {v->native_item, v->wrecked_shell && v->wreck_object_id >= 0 ? v->wreck_object_id : v->object_id, v->sim.x, v->sim.y, v->sim.z, v->sim.yaw, v->sim.pitch, v->city_thing};
    }
    return n;
}

bool owns_object_slot(int object_id) {
    if (!g_rt.ready || object_id < 0 || object_id > veh::kMaxObjectId) return false;
    return g_rt.slot_has_veh2[object_id] || object_id == 140;
}

bool probe_veh2_slot_seh(const Veh2Entry& e, LiveSlotView& sv) {
    __try {
        uint8_t* o = object_at(e.object_id);
        sv.loaded = (at<uint16_t>(o, tr1::OBJECT_FLAGS) & 1) != 0;
        sv.nmeshes = at<int16_t>(o, tr1::OBJECT_NMESHES);
        sv.anim_index = at<int16_t>(o, tr1::OBJECT_ANIM_INDEX);
        if (!e.is_wreck() && e.scratch_anim != 0xFFFFu) {
            uint8_t* arec = anim_at(e.scratch_anim);
            uint8_t* nrec = anim_at(e.scratch_anim + 1);
            sv.frame_ptr = at<uint8_t*>(arec, 0);
            sv.next_anim_frame_ptr = at<uint8_t*>(nrec, 0);
            if (sv.frame_ptr) {
                sv.frame0_nmeshes = at<int16_t>(const_cast<uint8_t*>(sv.frame_ptr), 18);
                sv.frame1_nmeshes = at<int16_t>(const_cast<uint8_t*>(sv.frame_ptr) + e.frame_bytes, 18);
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sv.loaded = false;
        return false;
    }
}

bool register_one_level_item(int item, bool is_traffic) {
    uint8_t* it = item_at(item);
    const int oid = at<int16_t>(it, tr1::ITEM_OBJECT);
    if (oid < 0 || oid > veh::kMaxObjectId || !g_rt.slot_valid[oid]) return true;
    const veh::VehicleDef* def = nullptr;
    int oid_matches = 0;   // (Kingsmere's own only borrow a carrier: km_*)
    bool oid_has_non_common = false;
    for (const auto& d : g_rt.defs.defs) {
        if (!std::strncmp(d.id, "km_", 3)) continue;
        if (d.object_id != oid) continue;
        if (d.level >= 0 && d.level != 0) continue;
        ++oid_matches;
        if (!def) def = &d;
        if (d.rarity != veh::Rarity::Common) oid_has_non_common = true;
    }
    if (!def) return true;
    // Never resolve an existing item by a model number shared across multiple definitions, and
    // reject any residual non-Common (Rare/Uncommon/OneOff) model occupying a traffic pool slot.
    if (oid_matches > 1 || (is_traffic && oid_has_non_common)) {
        log("vehicles: item %d has ambiguous/residual model %d (matches=%d, traffic=%d); refusing registration",
            item, oid, oid_matches, is_traffic ? 1 : 0);
        return false;
    }
    const float x = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_X));
    const float y = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Y));
    const float z = static_cast<float>(at<int32_t>(it, tr1::ITEM_POS_Z));
    const float yaw = ang_rad(at<int16_t>(it, tr1::ITEM_ROT_Y));
    const int room = at<int16_t>(it, tr1::ITEM_ROOM);
    VehicleHandle h{};
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord) {
        const scale::WorldPos wp = scale::world_pos_from_float(x, y, z);
        const int32_t hx = (def->body.half_width > 50.0f) ? static_cast<int32_t>(std::lround(def->body.half_width)) : 410;
        const int32_t hy = (def->body.height > 50.0f) ? static_cast<int32_t>(std::lround(def->body.height * 0.5f)) : 380;
        const int32_t hz = (def->body.front > 50.0f) ? static_cast<int32_t>(std::lround((std::max)(def->body.front, def->body.rear))) : 910;
        if (is_traffic) {
            h = g_rt.pop_coord->register_traffic_coordinated(
                item, def->id, oid, item, wp, yaw, room, 0, hx, hy, hz, scale::POP_INVALID_ROUTE, 0.0);
        } else {
            const scale::VehicleRoleKind role = (def->rarity == veh::Rarity::OneOff)
                ? scale::VehicleRoleKind::OwnedOrOneOff
                : scale::VehicleRoleKind::FixedResident;
            h = g_rt.pop_coord->register_fixed_coordinated(
                item, def->id, oid, wp, yaw, room, role, 0, hx, hy, hz);
        }
    } else
#endif
    {
        if (is_traffic) h = g_rt.reg_owner.register_traffic(item, def->id, oid, item, x, y, z, yaw, room);
        else h = g_rt.reg_owner.register_fixed(item, def->id, oid, x, y, z, yaw, room);
    }
    return h.valid();
}

bool register_level_items_seh() {
    __try {
        bool ok = true;
        ok = register_one_level_item(kResidentBikeItem, false) && ok;
        ok = register_one_level_item(kResidentCarItem, false) && ok;
        ok = register_one_level_item(kResidentCycleItem, false) && ok;
        for (int i = kFirstTrafficItem; i <= kLastTrafficItem; ++i) {
            ok = register_one_level_item(i, true) && ok;
        }
        if (ok) {
            g_rt.loaded_level     = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
            g_rt.loaded_level_gen = level_lifecycle_gen();
            g_rt.loaded_items_ptr = reinterpret_cast<uintptr_t>(items_base());
            g_rt.loaded_rooms_ptr = reinterpret_cast<uintptr_t>(tr1::rooms());
            g_rt.loaded_lara_ptr  = reinterpret_cast<uintptr_t>(tr1::lara_item());
        }
        return ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("vehicles: exception registering level items");
        return false;
    }
}

void on_level_load(int level, const uint8_t* drv_bytes, size_t drv_len, int bike_anim_base) {
    if (g_rt.shut_down) return;
    const int cur_rva_level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    const uint32_t cur_gen  = level_lifecycle_gen();
    const uintptr_t items_p = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t rooms_p = reinterpret_cast<uintptr_t>(tr1::rooms());
    const uintptr_t lara_p  = reinterpret_cast<uintptr_t>(tr1::lara_item());
    const bool level_agrees = (level == cur_rva_level);
    const bool coherent     = are_level_pointers_coherent(items_p, lara_p);

    // Honor the fail-safe level stop across EVERY activation path (explicit load, bike/estate
    // callback, temporary null Lara, incomplete table swaps), clearing it ONLY on a confirmed
    // new level epoch where level and Lara/table pair agree on the new storage.
    if (consume_level_stop_gate(level, cur_rva_level, cur_gen, items_p, lara_p)) {
        return;
    }

    if (!g_rt.level_exited) {
        const bool same_live = level_agrees && coherent &&
            verify_live_deployment_identity_seh(
                cur_gen, level, cur_rva_level, items_p, rooms_p, lara_p, true);
        // Unwind live carrier leases ONLY when incoming level == current level == recorded level
        // AND the Lara/table pair, active models, and leased carrier poses all positively match.
        // Any definite level change, incoherent transition, or replaced storage does a no-write exit.
        on_level_exit(same_live);
    }
    if (!g_cfg.enabled || level != 0 || !level_agrees || !is_active_tr1_gameplay()) return;
    if (!coherent) {
        if (!g_rt.staged_table_wait_logged) {
            g_rt.staged_table_wait_logged = true;
            log("vehicles: on_level_load waiting for coherent level pointers (items=%p lara=%p)",
                reinterpret_cast<void*>(items_p), reinterpret_cast<void*>(lara_p));
        }
        return;
    }
    g_rt.staged_table_wait_logged = false;

    g_rt.level = level;
    g_rt.bike_anim_base = bike_anim_base;
    g_rt.reg_owner.set_def_bank(&g_rt.defs);
#if TRMOD_ENABLE_POPULATION_BRIDGE
    (void)ensure_population_coordinator_bound();
#endif
    g_rt.level_exited = false;

    // 1. Load CPU surface map DATA\GYM.SRF and optional Kimodo car clips
    wchar_t srf_path[MAX_PATH];
    swprintf_s(srf_path, L"%ls\\DATA\\GYM.SRF", module_dir());
    if (g_rt.srf.load_file(srf_path)) {
        log("vehicles: loaded GYM.SRF (%zu rooms)", g_rt.srf.room_count());
    }
    load_car_clips();

    // 2. Dual-profile CAB2 / VEH2 validation
    std::memset(g_rt.slot_valid, 0, sizeof(g_rt.slot_valid));
    std::memset(g_rt.slot_has_veh2, 0, sizeof(g_rt.slot_has_veh2));
    g_rt.veh2 = Veh2Trailer{};

    // Measure actual PHD / PDP file sizes for VEH2 validation
    auto file_size32 = [](const wchar_t* rel) -> uint32_t {
        wchar_t p[MAX_PATH];
        swprintf_s(p, L"%ls\\%ls", module_dir(), rel);
        WIN32_FILE_ATTRIBUTE_DATA fi{};
        if (GetFileAttributesExW(p, GetFileExInfoStandard, &fi) && !fi.nFileSizeHigh) return fi.nFileSizeLow;
        return 0u;
    };
    const uint32_t actual_phd = file_size32(L"DATA\\GYM.PHD");
    const uint32_t actual_pdp = file_size32(L"DATA\\GYM.PDP");

    if (drv_bytes && drv_len > 0 && parse_veh2_trailer(drv_bytes, drv_len, g_rt.veh2)) {
        for (const auto& e : g_rt.veh2.entries) {
            LiveSlotView sv{};
            probe_veh2_slot_seh(e, sv);
            if (validate_veh2_entry(e, sv, actual_phd, actual_pdp)) {
                g_rt.slot_valid[e.object_id] = true;
                g_rt.slot_veh2[e.object_id] = e;
                g_rt.slot_has_veh2[e.object_id] = true;
                if (!e.is_wreck()) install_draw_wrapper(e.object_id);
            } else {
                log("vehicles: VEH2 slot %u failed validation; slot disabled", e.object_id);
            }
        }
        log("vehicles: VEH2 validated (%zu trailer entries)", g_rt.veh2.entries.size());
    }

    // Legacy CAB2 / resident slot validation for any non-VEH2 slots (118, 137..140, 182, plus data-only defs)
    for (const auto& def : g_rt.defs.defs) {
        if (def.object_id < 0 || def.object_id > veh::kMaxObjectId) continue;
        if (g_rt.slot_valid[def.object_id]) continue;
        if (probe_basic_slot_seh(def.object_id)) {
            g_rt.slot_valid[def.object_id] = true;
            install_draw_wrapper(def.object_id);
        }
    }

    // 3. Register fixed residents (83 bike, 239 moorland90, 240 bicycle) and traffic pool (84..129)
    const bool reg_ok = register_level_items_seh();
    if (!reg_ok) {
        fail_safe_disable_population_for_level("ambiguous level item table on load",
                                               level, level_lifecycle_gen(),
                                               reinterpret_cast<uintptr_t>(items_base()));
        return;
    }

    // Ensure shared bone & body-part hooks are active even when [headshot] enabled=0.
    if (!g_rt.anim_hooks_installed) {
        shared_anim_hooks_install();
        g_rt.anim_hooks_installed = true;
    }

    // 4. Re-verify level and pointer coherence before loading garage & deploying saved bays
    if (global<int32_t>(tr1::RVA_LEVEL_NUMBER) != level ||
        level_lifecycle_gen() != cur_gen ||
        reinterpret_cast<uintptr_t>(items_base()) != items_p ||
        !are_level_pointers_coherent(reinterpret_cast<uintptr_t>(items_base()),
                                     reinterpret_cast<uintptr_t>(tr1::lara_item()))) {
        on_level_exit(false);
        return;
    }

    // Load & reconcile Garage.bin (never touches user's real file when cfg_testing())
    if(account::workshop().path.empty())veh::garage_init_default(g_rt.garage);
    else if(!account::workshop().read(g_rt.garage))account::trouble();
    if(!account::store().book.garage.empty()){
        auto& bytes=account::store().book.garage;
        veh::garage_deserialize_wire(bytes.data(),bytes.size(),g_rt.garage);
        g_rt.garage.read_only=true;
    }
    g_rt.garage.pence=(std::max)(0,account::money());
    const int room_count = global<int16_t>(tr1::RVA_ROOM_COUNT);
    veh::garage_reconcile(g_rt.garage, g_rt.defs, room_count > 0 ? room_count : 200);
    reconcile_owned_bays(tr1::lara_item());

#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord && !g_rt.pop_coord->verify_wired_invariants(&g_rt.garage)) {
        log("vehicles: post-load wired invariant check failed; aborting level activation");
        // Current level items_base() is live, so restore any partially deployed bay carriers.
        on_level_exit(true);
        return;
    }
#endif

    // on_level_exit() cleared the reload detector; prime it with the state just loaded, or the next tick reads as another
    // reload and the runtime resets itself every tick.
    const uint32_t final_gen = level_lifecycle_gen();
    const uintptr_t final_items_p = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t final_rooms_p = reinterpret_cast<uintptr_t>(tr1::rooms());
    const uintptr_t final_lara_p  = reinterpret_cast<uintptr_t>(tr1::lara_item());
    g_rt.loaded_level     = level;
    g_rt.loaded_level_gen = final_gen;
    g_rt.loaded_items_ptr = final_items_p;
    g_rt.loaded_rooms_ptr = final_rooms_p;
    g_rt.loaded_lara_ptr  = final_lara_p;
    g_rt.reload_det.check(final_gen, level, final_rooms_p, final_lara_p, global<int32_t>(tr1::RVA_LEVEL_TIMER), true);
    g_rt.ready = true;
    set_active_in_level(g_rt.reg_owner.active_count() > 0);
    log("vehicles: level 0 active (%d instances, %d leased bays)", g_rt.reg_owner.active_count(), g_rt.reg_owner.leased_count());
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord) {
        g_rt.pop_start_logged = true;
        log("population: active lvl=%d gen=%u items=0x%llX lara=0x%llX instances=%d leases=%d retry=%d",
            level, final_gen,
            static_cast<unsigned long long>(final_items_p),
            static_cast<unsigned long long>(final_lara_p),
            g_rt.reg_owner.active_count(), g_rt.reg_owner.leased_count(), g_rt.bay_retry_cd);
    }
#endif
}

void pre_tick(uint8_t* lara) {
    if (!g_cfg.enabled || !is_active_tr1_gameplay() || !lara) return;

    const int level = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    const int32_t timer = global<int32_t>(tr1::RVA_LEVEL_TIMER);
    const uint32_t cur_gen = level_lifecycle_gen();
    const uintptr_t items_p = reinterpret_cast<uintptr_t>(items_base());
    const uintptr_t rooms_p = reinterpret_cast<uintptr_t>(tr1::rooms());
    const uintptr_t lara_p  = reinterpret_cast<uintptr_t>(lara);
    const bool paused_hold = menu_holds_game() || map_holds_game() || wheel_is_open() || g_rt.ui.open;

    // 0. If fail-safe disabled population for this level epoch, remain safely off until a confirmed new level arrives.
    if (consume_level_stop_gate(level, level, cur_gen, items_p, lara_p)) {
        return;
    }

    // 1a. Compare the current item table against the loaded table BEFORE any repair or per-frame write,
    //     independently of the level timer: a replaced table ALWAYS performs an immediate no-write teardown.
    if (g_rt.ready && g_rt.loaded_items_ptr != 0u && items_p != g_rt.loaded_items_ptr) {
        log("vehicles: item table replaced (%p -> %p); performing no-write teardown",
            reinterpret_cast<void*>(g_rt.loaded_items_ptr), reinterpret_cast<void*>(items_p));
        on_level_exit(false);
    }

    // 1b. Safe reload & level-transition detection (works even if [sound] enabled=0 or after post-exit reset)
    const int32_t prev_timer = g_rt.reload_det.initialized ? g_rt.reload_det.prev_timer : timer;
    const bool reloaded = g_rt.reload_det.check(cur_gen, level, rooms_p, lara_p, timer, paused_hold);
    if (level != 0) {
        if (g_rt.ready) on_level_exit(false);
    } else if (reloaded || !g_rt.ready) {
        const bool forward_timer_jump = (timer > prev_timer);
        if (reloaded && g_rt.ready && !pop_recovery_pending() && forward_timer_jump &&
            verify_live_deployment_identity_seh(cur_gen, level, level, items_p, rooms_p, lara_p, true)) {
            // Forward timer-only discontinuity on verified unchanged storage, level, generation,
            // active models, and live leased carrier native poses: preserve deployment and leases.
            log("vehicles: timer discontinuity (%d -> %d) on verified live deployment; keeping leases",
                prev_timer, timer);
        } else {
            // Any reload, rewind, generation change, or unverified/ambiguous discontinuity exits
            // with ZERO native writes before waiting for coherent pointers and loading cleanly.
            if (g_rt.ready) on_level_exit(false);
            if (!are_level_pointers_coherent(items_p, lara_p)) {
                if (!g_rt.staged_table_wait_logged) {
                    g_rt.staged_table_wait_logged = true;
                    log("vehicles: waiting for coherent level pointers (items=%p lara=%p)",
                        reinterpret_cast<void*>(items_p), reinterpret_cast<void*>(lara_p));
                }
                return;
            }
            g_rt.staged_table_wait_logged = false;
            log("vehicles: %s (lvl=%d timer=%d gen=%u); loading Home runtime",
                reloaded ? "reload detected" : "re-activating after exit/reload",
                level, timer, cur_gen);
            wchar_t drv_path[MAX_PATH];
            swprintf_s(drv_path, L"%ls\\DATA\\GYM.DRV", module_dir());
            std::string drv_data;
            read_whole_file(drv_path, drv_data);
            on_level_load(level,
                          drv_data.empty() ? nullptr : reinterpret_cast<const uint8_t*>(drv_data.data()),
                          drv_data.size(), g_rt.bike_anim_base);
        }
    }

    // 2. Narrow dismount guard (state 71..94 AND known rider anim family; preserves death/swimming/TR2/TR3)
    const int16_t st    = at<int16_t>(lara, tr1::ITEM_STATE);
    const int16_t an    = at<int16_t>(lara, tr1::ITEM_ANIM);
    const int16_t hp    = at<int16_t>(lara, tr1::ITEM_HITPOINTS);
    const int16_t water = at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS);
    const bool any_session = is_riding() || g_rt.legacy.bike_riding || g_rt.legacy.cycle_riding;
    if (should_recover_dismount(0, demo_running(), level, any_session, st, an, hp, water, g_rt.bike_anim_base)) {
        recover_mounted_save(lara);
    }

    if (!g_rt.ready || level != 0) return;
    ++g_rt.tick;
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord &&
        (g_rt.pop_coord->needs_recovery() || g_rt.pop_native_repair_pending)) {
        if (!try_recover_population()) {
            publish_snapshots(lara);
            render_activity_hud();
            if (g_rt.phase != RidePhase::Driving) publish_vehicle_audio(nullptr, nullptr, veh::Input{});
            return;
        }
    }
#endif
    static int save_again = 0;
    if (save_again > 0) --save_again;
    if (g_rt.garage_save_dirty && !save_again && !pop_recovery_pending()) {
        if (!save_garage()) {
            save_again = 60 * 30;                               // a minute: in a test it may never be written
            log("vehicles: deferred save_garage retry failed");
        }
    }
    maybe_hot_reload_defs();
    tick_garage_ui();

    // The list of the garage and the coachworks: with the garage key alone. (Walk and E opened it too, and let her out of the car.)
    int bay = -1;
    bool cw = false;
    g_at_garage = garage_here(lara, bay, cw);
    if (!g_rt.ui.open && (game_focused() || g_garage_open) && !menu_is_open() && !map_is_open() && !wheel_is_open()) {
        const bool g_down = keys::down(keys::Garage);
        const bool trigger = (g_down && !g_rt.prev_g_key) || g_garage_open;
        g_garage_open = false;
        g_rt.prev_g_key = g_down;

        if (trigger && g_at_garage) {
            VehicleInstance* cur = g_rt.reg_owner.find(g_rt.player_veh);
            g_rt.ui.open = true;
            g_rt.ui.is_coachworks = cw && bay < 0;
            g_rt.ui.bay = bay;
            g_rt.ui.cursor = 0;
            g_rt.ui.target = cur ? cur->handle : (bay >= 0 && g_rt.reg_owner.find_by_bay(bay) ? g_rt.reg_owner.find_by_bay(bay)->handle : VehicleHandle{});
            g_rt.ui.keys = keys::Presses();
            input_gate_set(GATE_MENU, true);
        }
    }

    // Headlight toggle key (L)
    if (game_focused() && !g_rt.ui.open) {
        const bool l_down = keys::down(keys::Lights);
        if (l_down && !g_rt.prev_light_key && g_rt.phase == RidePhase::Driving) {
            g_rt.light_mode = static_cast<HeadlightMode>((static_cast<int>(g_rt.light_mode) + 1) % 4);
        }
        g_rt.prev_light_key = l_down;
    }

    // Theft state machine step (allow aborting on Back/Jump)
    if (g_rt.theft.phase != veh::TheftPhase::None && g_rt.theft.phase != veh::TheftPhase::Aborted) {
        const uint32_t raw_abort = raw_input_flags();
        if (g_rt.phase == RidePhase::TheftWait && !g_rt.ui.open &&
            ((raw_abort & kInBack) != 0 || (raw_abort & tr1::IN_JUMP) != 0)) {
            veh::theft_abort(g_rt.theft);
            if (VehicleInstance* ti = g_rt.reg_owner.find(g_rt.player_veh)) {
                ti->occupied_by_player = false;
                sync_instance_role_to_pop(*ti, false, true);
                const veh::VehicleDef* tdef = g_rt.defs.find(ti->def_id);
                const CarSeatRig rig = car_seat_rig(ti->object_id, tdef);
                const float cs = std::cos(ti->sim.yaw), sn = std::sin(ti->sim.yaw);
                const float lat = static_cast<float>(g_rt.enter_side) * rig.entry_x;
                at<int32_t>(lara, tr1::ITEM_POS_X) = whole(ti->sim.x + cs * lat + sn * rig.entry_z);
                at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(ti->sim.y);
                at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(ti->sim.z - sn * lat + cs * rig.entry_z);
                stand_lara_clean(lara);
                update_lara_room(lara);
                set_vehicle_camera(false, ti->sim.yaw);
            } else {
                set_vehicle_flag(false);
            }
            g_rt.player_veh = VehicleHandle{};
            g_rt.phase = RidePhase::Idle;
            g_rt.theft_enter_ticks = 0;
        } else {
            VehicleInstance* ti = g_rt.reg_owner.find_by_item(g_rt.theft.vehicle_instance);
            const veh::VehicleDef* tdef = ti ? g_rt.defs.find(ti->def_id) : nullptr;
            if (ti && tdef) {
                veh::theft_step(g_rt.theft, *tdef, ti->sim.x, ti->sim.y, ti->sim.z, g_rt.events);
                ti->alarm_active = g_rt.theft.alarm_active;
                ti->hazard_on = g_rt.theft.alarm_active;
                if (g_rt.theft.window_broken) {
                    int target_door = -1;
                    for (int d = 0; d < tdef->door_count; ++d) {
                        if (tdef->doors[d].board_side == g_rt.enter_side) { target_door = d; break; }
                    }
                    if (target_door < 0) {
                        for (int d = 0; d < tdef->door_count; ++d) {
                            if (tdef->doors[d].board_side == 1) { target_door = d; break; }
                        }
                    }
                    if (target_door >= 0 && ti->health.door_glass_hp[target_door] > 0.0f) {
                        veh::break_door_glass(ti->health, *tdef, target_door);
                        sync_native_item_mesh_bits_seh(*ti);
                        veh_audio::push_cue_3d(veh::SoundCue::GlassShatter, 0.9f,
                                               ti->sim.x / 1024.0f, ti->sim.y / 1024.0f, ti->sim.z / 1024.0f);
                    }
                }
                if (g_rt.theft.phase == veh::TheftPhase::Complete) {
                    ti->locked = false;
                    // Wait in TheftWait until the enter clip also completes & closes the door
                    // (handle_lara_tick transitions TheftWait -> Driving once theft_enter_ticks >= enter_total).
                }
            } else {
                veh::theft_abort(g_rt.theft);
            }
        }
    }

    // Step coasting, burning, and promoted physics vehicles (player + up to 5 promoted)
    const bool raining = weather::effective(current_world_ticks()).rate > 0.15f;
    int promoted = 0;
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        if (!def) continue;

        const bool is_player = (g_rt.player_veh.valid() && inst->handle == g_rt.player_veh);
        const bool is_script = (inst->script_active && (inst->script_at < inst->script_count)) ||
                               (inst->route_active && (inst->route_at < inst->route_count));
        const bool needs_sim = is_script || inst->sim.coasting_empty ||
                               (inst->health.fire_stage >= veh::FireStage::EngineFire && inst->health.fire_stage <= veh::FireStage::FullFire) ||
                               (inst->wrecked_shell && (std::fabs(inst->sim.vy) > 0.5f || std::fabs(inst->sim.speed) > 1.0f));

        if (!is_player && needs_sim && promoted < kMaxPromotedAi) {
            ++promoted;
            inst->prev_x = inst->sim.x; inst->prev_y = inst->sim.y; inst->prev_z = inst->sim.z; inst->prev_yaw = inst->sim.yaw;
            for (int w = 0; w < 4; ++w) inst->prev_wheel_spin[w] = inst->sim.wheel_spin[w];

            Tr1VehicleWorld world(static_cast<int16_t>(inst->room), inst->sim.x, inst->sim.y, inst->sim.z,
                                  inst->handle, inst->native_item, def->body.half_width, def->body.front);
            const veh::Input in = is_script ? read_vehicle_input(*inst) : veh::Input{};
            veh::step(inst->sim, in, world, *def, inst->upgrades, inst->fx, 0.0f, 1.0f);
            city_contact(*inst, *def);
            apply_post_step_safety(lara, *inst, *def, world);
            apply_collision_hit(lara, *inst, *def, inst->sim.crash_dv);
            if (inst->sim.submerged) {
                const auto wev = veh::apply_water(inst->health, *def, true);
                handle_damage_events(*inst, *def, wev);
                inst->script_active = false;
                inst->route_active = false;
            }
            sync_native_item_pose(*inst);
            sync_instance_pose_to_pop(*inst);
            if ((inst->sim.coasting_empty || is_script) && street::state().ready) {
                const street::Pose before{inst->prev_x, inst->prev_y, inst->prev_z, inst->prev_yaw};
                const street::Pose after{inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw};
                if (std::hypot(after.x - before.x, after.z - before.z) > 4.0f) {
                    street_contact(inst->native_item, inst->object_id, before, after, false);
                }
            }
        }

        // Damage/fire step runs for every damaged, burning, or leaking vehicle
        if (is_player || needs_sim || inst->health.fire_stage != veh::FireStage::Clean ||
            inst->health.fuel_leaking || inst->health.smoulder_timer > 0.0f) {
            const auto dev = veh::step_damage(inst->health, *def, inst->upgrades,
                                              inst->sim.speed, inst->sim.yaw_rate,
                                              inst->sim.roll, inst->sim.pitch,
                                              inst->sim.wheel_slip, inst->sim.x, inst->sim.y, inst->sim.z,
                                              raining, inst->sim.backfire_pop, 1.0f / 30.0f, inst->fx);
            handle_damage_events(*inst, *def, dev);
            emit_fire_and_surface_fx(*inst, *def);
        }

        // Decay alarm timer
        if (inst->alarm_ticks > 0) {
            if (--inst->alarm_ticks == 0) { inst->alarm_active = false; inst->hazard_on = false; }
        }
    }

    // Built-in activities tick (consistent native_item ID space + handle identity guard)
    if (g_rt.activity.active && !pop_recovery_pending()) {
        VehicleInstance* pv = g_rt.reg_owner.find(g_rt.player_veh);
        const veh::VehicleDef* def = pv ? g_rt.defs.find(pv->def_id) : nullptr;
        if (pv && def && (!g_rt.activity_veh.valid() || pv->handle == g_rt.activity_veh)) {
            const float dmg = veh::overall_damage_ratio(pv->health, *def, pv->upgrades);
            int32_t payout = 0;
            uint8_t medal = 0;
            const int trial = g_rt.activity.bound_def.id;
            const int best = g_rt.activity.kind == veh::ActivityKind::TimeTrial && trial >= 0 && trial < veh::kMaxTrials
                           ? g_rt.garage.best_trial_ticks[trial] : 0;
            auto show = [&](int won, int pence) {   // the line stays 8 seconds, or until the next run
                auto& h = g_rt.act_hud;
                if (activity_result_line(g_rt.activity.bound_def, won, g_rt.activity.elapsed_ticks, best, pence,
                                         quest_in_korean(), h.result, 160)) {
                    h.result_medal = won;
                    h.result_ticks = 240;
                }
            };
            g_rt.garage.pence=(std::max)(0,account::money());
            const auto prior=g_rt.garage;
            if (veh::activity_tick(g_rt.activity, g_rt.activity.bound_def,
                                   pv->sim.x, pv->sim.y, pv->sim.z,
                                   pv->native_item, dmg, g_rt.garage,
                                   &payout, &medal, g_rt.events)) {
                g_rt.activity_veh = VehicleHandle{};
                if(!keep_work(g_rt.garage,payout)){
                    g_rt.garage=prior;
                    payout=0;
                    medal=0;
                }
                log("vehicles: activity complete! medal=%u payout=%d pence", medal, payout);
                show(medal, payout);
            } else if (!g_rt.activity.active) {
                g_rt.activity_veh = VehicleHandle{};
                log("vehicles: activity over, out of time after %d ticks", g_rt.activity.elapsed_ticks);
                show(0, 0);
            }
        }
    }

    if (g_rt.bay_retry_cd > 0 && --g_rt.bay_retry_cd == 0) {
        reconcile_owned_bays(lara);
    }
    if (!pop_recovery_pending()) {
        tick_rare_spawns(lara);
    }
    step_particles();
    if (g_rt.action_tap_timer > 0) --g_rt.action_tap_timer;
    if (g_rt.reboard_wait > 0) --g_rt.reboard_wait;
    publish_snapshots(lara);
    render_activity_hud();
    if (g_rt.phase != RidePhase::Driving) publish_vehicle_audio(nullptr, nullptr, veh::Input{});
}

namespace {
const char* ride_phase_name(RidePhase p) {
    switch (p) {
    case RidePhase::Idle:        return "Idle";
    case RidePhase::Approaching: return "Approaching";
    case RidePhase::TheftWait:   return "TheftWait";
    case RidePhase::Entering:    return "Entering";
    case RidePhase::Driving:     return "Driving";
    case RidePhase::Exiting:     return "Exiting";
    case RidePhase::Bailing:     return "Bailing";
    }
    return "Unknown";
}

bool read_live_lara_frame_root_seh(uint8_t* lara, int16_t out_root[3]) {
    out_root[0] = out_root[1] = out_root[2] = 0;
    if (!lara || !g_base) return false;
    __try {
        const auto& sample = home_draw::cache().sample[home_draw::player];
        if (sample.item == lara && at<int16_t>(const_cast<uint8_t*>(sample.data), 18) == 15) {
            out_root[0] = at<int16_t>(const_cast<uint8_t*>(sample.data), 12);
            out_root[1] = at<int16_t>(const_cast<uint8_t*>(sample.data), 14);
            out_root[2] = at<int16_t>(const_cast<uint8_t*>(sample.data), 16);
            return true;
        }
        const int anim = at<int16_t>(lara, tr1::ITEM_ANIM);
        const int frame = at<int16_t>(lara, tr1::ITEM_FRAME);
        if (anim < 0 || anim > 4096) return false;
        uint8_t* arec = anim_at(anim);
        uint8_t* data = at<uint8_t*>(arec, 0);
        if (!data) return false;
        const int first = at<int16_t>(arec, tr1::ANIM_FIRST_FRAME);
        const int last  = at<int16_t>(arec, tr1::ANIM_FRAME_END);
        const int rate  = (arec[8] > 0) ? static_cast<int>(arec[8]) : 1;
        int off = frame - first;
        if (off < 0) off = 0;
        const int span = (last >= first) ? (last - first) : 0;
        if (off > span) off = span;
        const int key = off / rate;
        const int n = at<int16_t>(data, 18);
        if (n < 14 || n > 27) return false;
        uint8_t* fp = data + static_cast<size_t>(key) * static_cast<size_t>(20 + n * 4);
        if (at<int16_t>(fp, 18) != n) fp = data;
        out_root[0] = at<int16_t>(fp, 12);
        out_root[1] = at<int16_t>(fp, 14);
        out_root[2] = at<int16_t>(fp, 16);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out_root[0] = out_root[1] = out_root[2] = 0;
        return false;
    }
}

float active_door_angle_deg(const VehicleInstance& inst, const veh::VehicleDef& def, int side) {
    float best = 0.0f;
    for (int d = 0; d < def.door_count; ++d) {
        const auto& dr = def.doors[d];
        if (dr.kind != veh::DoorKind::Door) continue;
        const float deg = (inst.door_open[d] + inst.health.door_flap[d]) * std::fabs(dr.open_deg);
        if (dr.board_side == side) return deg;
        if (deg > best) best = deg;
    }
    return best;
}

// The recorded clips include a long walk to the handle. The live approach
// already covers it. Join at the last few steps instead of walking twice.
constexpr char kTourer[] = "km_tourer";
int handle_lead(const CarMotClip* clip) {
    if(!clip || !clip->door.has_events || clip->door.open_start<8 ||
       clip->door.open_full<=clip->door.open_start || clip->door.open_full>=clip->size()-2)return 0;
    return int(clip->door.open_start)-7;
}
bool entry_landmarks(const LaraRiderFrame& pose, motionkit::MotionSample& out) {
    LaraPoseEval fk{};
    if (!eval_lara_frame_pose(pose, fk)) return false;
    auto point = [&](int j) { return street::V{fk.joint[j][0], fk.joint[j][1], fk.joint[j][2]}; };
    out.root = point(0);
    out.forward = street::decode(pose.rot[0]).z;
    out.foot[0] = point(3); out.foot[1] = point(6);
    out.hand[0] = point(13); out.hand[1] = point(10);
    return true;
}
void car_entry_target_local(const VehicleInstance& inst, const CarSeatRig& rig, int side,
                            float& out_lx, float& out_lz) {
    if (const CarMotClip* ec = g_rt.car_clips.find_clip(inst.def_id, CarRiderPhase::Enter, side)) {
        auto start=ec->at(handle_lead(ec));
        fit_rider(g_rt.car_clips, inst.def_id, rig, side, start);
        out_lx = static_cast<float>(start.root[0]);
        out_lz = static_cast<float>(start.root[2]);
        return;
    }
    out_lx = static_cast<float>(side < 0 ? -1 : 1) * rig.entry_x;
    out_lz = rig.entry_z;
}

void car_exit_target_local(const VehicleInstance& inst, const CarSeatRig& rig, int side,
                           float& out_lx, float& out_lz) {
    if (const CarMotClip* xc = g_rt.car_clips.find_clip(inst.def_id, CarRiderPhase::Exit, side)) {
        auto end = xc->frames.back();
        fit_rider(g_rt.car_clips, inst.def_id, rig, side, end);
        out_lx = static_cast<float>(end.root[0]);
        out_lz = static_cast<float>(end.root[2]);
        return;
    }
    out_lx = static_cast<float>(side < 0 ? -1 : 1) * rig.entry_x;
    out_lz = rig.entry_z;
}

CarSeatRig car_seat_rig_effective(const VehicleInstance& inst, const veh::VehicleDef* def, int side) {
    CarSeatRig rig = car_seat_rig(inst.object_id, def);
    float root[3] = {};
    if (g_rt.car_clips.drive_seat_root(inst.def_id, side, root)) {
        rig.seat_x = root[0];
        rig.seat_y = root[1];
        rig.seat_z = root[2];
    }
    return rig;
}

void apply_clip_door_angle(VehicleInstance& inst, const veh::VehicleDef& def, int side,
                           CarRiderPhase phase, float door_a) {
    const CarMotClip* clip = g_rt.car_clips.find_clip(inst.def_id, phase, side);
    if (clip && clip->door.has_events && clip->door.door_id[0]) {
        for (int d = 0; d < def.door_count; ++d) {
            if (_stricmp(def.doors[d].id, clip->door.door_id) == 0) {
                inst.door_open[d] = door_a;
                return;
            }
        }
    }
    for (int d = 0; d < def.door_count; ++d) {
        if (def.doors[d].board_side == side) inst.door_open[d] = door_a;
    }
}

void sync_lara_item_room(uint8_t* lara, int target_room) {
    if (!lara || !g_base) return;
    update_lara_room(lara);
    if (!valid_room_index(target_room)) return;
    if (at<int16_t>(lara, tr1::ITEM_ROOM) == static_cast<int16_t>(target_room)) return;
    uint8_t* const items = items_base();
    if (!items || lara < items) return;
    const ptrdiff_t diff = lara - items;
    const int idx = static_cast<int>(diff / static_cast<ptrdiff_t>(tr1::ITEM_STRIDE));
    if (idx >= 0 && idx < kItemBudgetLimit) {
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
            static_cast<int16_t>(idx), static_cast<int16_t>(target_room));
    }
}

void publish_test_orbit_targets(uint8_t* lara) {
    if (!test_orbit_active()) return;
    const auto st = snapshot_test_orbit();
    if (!st.active) return;

    bool have_veh = false;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f, vyaw = 0.0f;
    int vroom = -1;
    if (st.target_veh && st.veh_inst_id >= 0) {
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            const VehicleInstance* cand = g_rt.reg_owner.slot(i);
            if (!cand || !cand->active || cand->suspended) continue;
            if (static_cast<int>(cand->handle.id) == st.veh_inst_id) {
                have_veh = true;
                vx = cand->sim.x; vy = cand->sim.y; vz = cand->sim.z;
                vyaw = cand->sim.yaw; vroom = cand->room;
                break;
            }
        }
    }

    bool have_lara = false;
    float lx = 0.0f, ly = 0.0f, lz = 0.0f, lyaw = 0.0f;
    int lroom = -1;
    if (lara) {
        int16_t root[3] = {0, 0, 0};
        read_live_lara_frame_root_seh(lara, root);
        const float ix = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
        const float iy = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y));
        const float iz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
        const float iyaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
        const float ipit = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_X));
        const float irol = ang_rad(at<int16_t>(lara, ITEM_ROT_Z));
        car_local_to_world(ix, iy, iz, iyaw, ipit, irol,
                           static_cast<float>(root[0]), static_cast<float>(root[1]), static_cast<float>(root[2]),
                           lx, ly, lz);
        if (root[1] == 0) ly = iy - 385.0f;
        const VehicleInstance* pv = g_rt.reg_owner.find(g_rt.player_veh);
        lyaw = (pv && g_rt.phase != RidePhase::Idle) ? pv->sim.yaw : iyaw;
        lroom = at<int16_t>(lara, tr1::ITEM_ROOM);
        have_lara = true;
    }
    update_test_orbit_targets(have_veh, vx, vy, vz, vyaw, vroom, have_lara, lx, ly, lz, lyaw, lroom);
}

void emit_ride_log_tick(uint8_t* lara) {
    if (!g_cfg.ride_log || !lara) return;
    const auto& hc = home_draw::cache();
    const unsigned cur_draws = hc.playerCalls.load(std::memory_order_acquire);
    const unsigned draw_delta = cur_draws - g_rt.prev_lara_draw_calls;
    g_rt.prev_lara_draw_calls = cur_draws;

    const bool active_ride = (g_rt.phase == RidePhase::Approaching ||
                              g_rt.phase == RidePhase::TheftWait ||
                              g_rt.phase == RidePhase::Entering ||
                              g_rt.phase == RidePhase::Exiting ||
                              (g_rt.phase == RidePhase::Driving && g_rt.drive_log_ticks <= 60));
    const bool exit_final = (g_rt.log_exit_done && g_rt.phase == RidePhase::Idle);
    if (!active_ride && !exit_final) return;

    const VehicleInstance* inst = g_rt.reg_owner.find(exit_final ? g_rt.last_exited_veh : g_rt.player_veh);
    const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
    if (!inst || !def) {
        g_rt.log_exit_done = false;
        return;
    }

    const int32_t lx = at<int32_t>(lara, tr1::ITEM_POS_X);
    const int32_t ly = at<int32_t>(lara, tr1::ITEM_POS_Y);
    const int32_t lz = at<int32_t>(lara, tr1::ITEM_POS_Z);
    const float lyaw_rad   = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
    const float lpitch_rad = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_X));
    const float lroll_rad  = ang_rad(at<int16_t>(lara, ITEM_ROT_Z));
    const int16_t lanim    = at<int16_t>(lara, tr1::ITEM_ANIM);
    const int16_t lframe   = at<int16_t>(lara, tr1::ITEM_FRAME);
    int16_t root[3] = {0, 0, 0};
    read_live_lara_frame_root_seh(lara, root);

    const CarSeatRig rig = car_seat_rig_effective(*inst, def, g_rt.enter_side);
    float seat_w[3] = {0.0f, 0.0f, 0.0f};
    float seat_off[3] = {0.0f, 0.0f, 0.0f};
    compute_lara_seat_offset(static_cast<float>(lx), static_cast<float>(ly), static_cast<float>(lz),
                             lyaw_rad, lpitch_rad, lroll_rad,
                             root[0], root[1], root[2],
                             inst->sim.x, inst->sim.y, inst->sim.z,
                             inst->sim.yaw, inst->sim.pitch, inst->sim.roll + inst->sim.lean,
                             rig, seat_w, seat_off);

    const float door_deg = active_door_angle_deg(*inst, *def, g_rt.enter_side);
    char drawn_buf[64] = "none";
    if (draw_delta > 0u) {
        if (hc.playerUsedHome) {
            std::snprintf(drawn_buf, sizeof(drawn_buf), "home_draw(n=%u,anim=%d)", draw_delta, LARA_SCRATCH_ANIM);
        } else if (hc.playerSplit != 0) {
            std::snprintf(drawn_buf, sizeof(drawn_buf), "game_split(n=%u,anim=%d,off=%d)",
                          draw_delta, static_cast<int>(hc.playerAnim), static_cast<int>(hc.playerSplit));
        } else if (hc.playerAnim == RIDER_SCRATCH_ANIM) {
            std::snprintf(drawn_buf, sizeof(drawn_buf), "game_1408(n=%u)", draw_delta);
        } else {
            std::snprintf(drawn_buf, sizeof(drawn_buf), "game(n=%u,anim=%d,fr=%d)",
                          draw_delta, static_cast<int>(hc.playerAnim), static_cast<int>(hc.playerFrame));
        }
    }

    const float kRadToDeg = 180.0f / kPi;
    log("veh_ride: phase=%s tick=%d ptk=%d lara=%d,%d,%d lyaw=%.1f anim=%d fr=%d root=%d,%d,%d "
        "car=%.1f,%.1f,%.1f cyaw=%.1f seat_w=%.1f,%.1f,%.1f seat_off=%.1f,%.1f,%.1f door=%.1f drawn=%s src=%s",
        exit_final ? "Exited" : ride_phase_name(g_rt.phase),
        g_rt.ride_seq_ticks, g_rt.phase_ticks,
        lx, ly, lz, lyaw_rad * kRadToDeg,
        static_cast<int>(lanim), static_cast<int>(lframe),
        static_cast<int>(root[0]), static_cast<int>(root[1]), static_cast<int>(root[2]),
        inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw * kRadToDeg,
        seat_w[0], seat_w[1], seat_w[2],
        seat_off[0], seat_off[1], seat_off[2],
        door_deg, drawn_buf, g_rt.last_pose_from_clip ? "kimodo" : "fallback");

    if (exit_final) g_rt.log_exit_done = false;
}
} // namespace

namespace { void tick_city_cars(); }

void post_tick(uint8_t* lara) {
    if (!g_rt.ready || g_rt.level != 0 || g_rt.pop_disabled_for_level) return;
    const uintptr_t items_p = reinterpret_cast<uintptr_t>(items_base());
    if (g_rt.loaded_items_ptr != 0u && items_p != g_rt.loaded_items_ptr) {
        on_level_exit(false);
        return;
    }
    if (g_rt.has_pending_lara_frame && lara) {
        home_draw::stage(home_draw::player, lara, LARA_SCRATCH_ANIM, g_rt.pending_lara_frame, 1, 0, false);    // (at the wheel, at a door: her hands stay there)
    }
    tick_city_cars();
    publish_test_orbit_targets(lara);
    emit_ride_log_tick(lara);
    inject_classic_fire_lights();
    if (!pop_recovery_pending() &&
        !menu_holds_game() && !map_holds_game() && !wheel_is_open() && !g_rt.ui.open) {
        // Pull any post-setter legacy bike/cycle native movement before population publication.
        sync_one_legacy_rider_from_native_seh(
            g_rt.legacy.bike_riding, g_rt.legacy.bike_item,
            g_rt.legacy.bike_x, g_rt.legacy.bike_y, g_rt.legacy.bike_z,
            g_rt.legacy.bike_yaw, g_rt.legacy.bike_speed, g_rt.legacy_bike_native);
        sync_one_legacy_rider_from_native_seh(
            g_rt.legacy.cycle_riding, g_rt.legacy.cycle_item,
            g_rt.legacy.cycle_x, g_rt.legacy.cycle_y, g_rt.legacy.cycle_z,
            g_rt.legacy.cycle_yaw, g_rt.legacy.cycle_speed, g_rt.legacy_cycle_native);
#if TRMOD_ENABLE_POPULATION_BRIDGE
        // Single 30 Hz population tick runs LAST in mod post-tick order (after handle_lara_tick,
        // legacy bike/cycle updates, estate_car.inl, and quest.cpp traffic updates) so published
        // snapshots never lag one tick behind motion writers.
        if (g_rt.pop_active && g_rt.pop_coord) {
            scale::population_manager().tick(build_pop_camera_view(lara), ++g_rt.pop_tick_num);
        }
#endif
    }
}

bool handle_lara_tick(uint8_t* lara) {
    grip::set(0);
    if (!g_rt.ready || !lara || g_rt.pop_disabled_for_level || pop_recovery_pending()) return false;
    if (g_rt.loaded_items_ptr != 0u &&
        reinterpret_cast<uintptr_t>(items_base()) != g_rt.loaded_items_ptr) {
        on_level_exit(false);
        return false;
    }
    if (g_rt.phase == RidePhase::Bailing) return tick_bail_out(lara);
    g_rt.has_pending_lara_frame = false;
    if (g_rt.phase == RidePhase::Idle) return false;

    VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
    const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
    if (!inst || !def) {
        cancel_exchange();
        g_rt.phase = RidePhase::Idle;
        g_rt.player_veh = VehicleHandle{};
        if (street::state().ready) street::state().rider = {};
        set_vehicle_flag(false);
        return false;
    }

    if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) {
        cancel_exchange();
        inst->occupied_by_player = false;
        sync_instance_role_to_pop(*inst, false, true);
        g_rt.player_veh = VehicleHandle{};
        g_rt.phase = RidePhase::Idle;
        if (street::state().ready) street::state().rider = {};
        set_vehicle_camera(false, inst->sim.yaw);
        stand_lara_clean(lara);
        return false;
    }

    const veh::SeatDef* seat = (def->seat_count > 0) ? &def->seats[0] : nullptr;
    const CarSeatRig rig = car_seat_rig(inst->object_id, def);
    const CarMotClip* enter_clip = g_rt.car_clips.find_clip(inst->def_id, CarRiderPhase::Enter, g_rt.enter_side);
    const CarMotClip* exit_clip  = g_rt.car_clips.find_clip(inst->def_id, CarRiderPhase::Exit,  g_rt.enter_side);
    const int enter_total = (enter_clip && enter_clip->size() > 0) ? enter_clip->size() : rig.enter_ticks;
    const int exit_total  = (exit_clip  && exit_clip->size() > 0)  ? exit_clip->size()  : rig.enter_ticks;
    ++g_rt.ride_seq_ticks;

    auto apply_rider_frame = [&](const LaraRiderFrame& rf, int fallback_anim, int fallback_off) {
        street::Frame f{};
        std::memcpy(&f, &rf, sizeof(rf));
        if (!write_rider_scratch_frame(lara, f)) {
            g_rt.pending_lara_frame = f;
            g_rt.has_pending_lara_frame = true;
            const int first = first_frame(fallback_anim);
            const int last  = at<int16_t>(anim_at(fallback_anim), tr1::ANIM_FRAME_END);
            const int span  = (std::max)(0, last - first);
            const int cl    = (fallback_off < 0) ? 0 : ((fallback_off > span) ? span : fallback_off);
            at<int16_t>(lara, tr1::ITEM_ANIM)  = static_cast<int16_t>(fallback_anim);
            at<int16_t>(lara, tr1::ITEM_FRAME) = static_cast<int16_t>(first + cl);
            at<int16_t>(lara, tr1::ITEM_STATE) = 85;
            at<int16_t>(lara, tr1::ITEM_GOAL)  = 85;
        }
    };
    const int fallback_drive_anim = (seat && seat->anim_drive >= 0) ? seat->anim_drive : 1215;

    // Check bail-out keys while moving (Roll or double-tap E within 0.40s = 12 ticks, OR single E in FullFire)
    const uint32_t raw = raw_input_flags();
    const bool roll_down = (raw & kInRoll) != 0;
    const bool roll_edge = roll_down && !g_rt.prev_roll_key;
    g_rt.prev_roll_key = roll_down;

    if (g_rt.phase == RidePhase::Driving && !g_rt.ui.open) {
        const float spd = std::fabs(inst->sim.speed);
        const bool fire_emerg = (inst->health.fire_stage == veh::FireStage::FullFire);
        if (roll_edge && (spd >= 22.0f || fire_emerg)) {
            trigger_bail_out(lara);
            return true;
        }
    }

    // Phase 0: Walk briskly to doorway handle in uniform car-anchored space before opening door
    // (car stays stationary, door closed; zero ITEM_POS jump on Approaching -> Entering).
    if (g_rt.phase == RidePhase::Approaching) {
        inst->sim.speed = 0.0f;
        inst->sim.vx = 0.0f;
        inst->sim.vz = 0.0f;
        for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
        if (!g_rt.ui.open && ((raw & kInBack) != 0 || (raw & tr1::IN_JUMP) != 0)) {
            at<int32_t>(lara, tr1::ITEM_POS_X) = whole(g_rt.approach_x);
            float floor=inst->sim.y;
            if(valid_room_index(inst->room)){
                GameWorld gw(int16_t(inst->room),inst->sim.x,floor,inst->sim.z);
                const auto g=gw.at(g_rt.approach_x,floor,g_rt.approach_z);
                if(!g.wall && std::fabs(g.floor-floor)<320)floor=g.floor;
            }
            at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(floor);
            at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(g_rt.approach_z);
            at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(g_rt.approach_yaw);
            cancel_exchange();
            inst->occupied_by_player = false;
            sync_instance_role_to_pop(*inst, false, street::owned(inst->native_item));
            g_rt.player_veh = VehicleHandle{};
            g_rt.phase = RidePhase::Idle;
            set_vehicle_flag(false);
            stand_lara_clean(lara);
            update_lara_room(lara);
            return false;
        }
        ++g_rt.phase_ticks;
        const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
        float entry_lx = 0.0f, entry_lz = 0.0f;
        car_entry_target_local(*inst, rig, g_rt.enter_side, entry_lx, entry_lz);
        const float door_x = inst->sim.x + cs * entry_lx + sn * entry_lz;
        const float door_z = inst->sim.z - sn * entry_lx + cs * entry_lz;
        float door_yaw = inst->sim.yaw - static_cast<float>(g_rt.enter_side) * (kPi * 0.5f);
        while (door_yaw >  kPi) door_yaw -= 2.0f * kPi;
        while (door_yaw < -kPi) door_yaw += 2.0f * kPi;

        float dx = door_x - g_rt.approach_x, dz = door_z - g_rt.approach_z;
        while (g_rt.corner_at < g_rt.corners) {
            const float* const c = g_rt.corner[g_rt.corner_at];
            const float ax = inst->sim.x + cs * c[0] + sn * c[1] - g_rt.approach_x, az = inst->sim.z - sn * c[0] + cs * c[1] - g_rt.approach_z;
            if (std::hypot(ax, az) < 90.0f) { ++g_rt.corner_at; continue; }
            dx = ax; dz = az;
            break;
        }
        const bool round = g_rt.corner_at < g_rt.corners;
        const float dist = std::hypot(dx, dz);
        const bool walking = round || (dist > 14.0f);
        if (walking) {
            const float step = (std::min)(dist, g_rt.exchange_side && dist>400 ? 66.f : 55.f);
            g_rt.approach_x += (dx / dist) * step;
            g_rt.approach_z += (dz / dist) * step;
            g_rt.walk_phase += 0.54f;
        } else {
            g_rt.approach_x = door_x;
            g_rt.approach_z = door_z;
        }
        const float target_yaw = (round || dist > 72.0f) ? std::atan2(dx, dz) : door_yaw;
        float dyaw = target_yaw - g_rt.approach_yaw;
        while (dyaw >  kPi) dyaw -= 2.0f * kPi;
        while (dyaw < -kPi) dyaw += 2.0f * kPi;
        const float max_turn = 0.45f;
        if (std::fabs(dyaw) <= max_turn) g_rt.approach_yaw = target_yaw;
        else g_rt.approach_yaw += (dyaw > 0.0f ? max_turn : -max_turn);

        float cur_lx = 0.0f, cur_ly = 0.0f, cur_lz = 0.0f;
        world_to_car_local(inst->sim.x, inst->sim.y, inst->sim.z,
                           inst->sim.yaw, inst->sim.pitch, inst->sim.roll + inst->sim.lean,
                           g_rt.approach_x, inst->sim.y, g_rt.approach_z,
                           cur_lx, cur_ly, cur_lz);
        float rel_yaw = g_rt.approach_yaw - inst->sim.yaw;
        while (rel_yaw >  kPi) rel_yaw -= 2.0f * kPi;
        while (rel_yaw < -kPi) rel_yaw += 2.0f * kPi;

        sync_native_item_pose(*inst);
        at<int32_t>(lara, tr1::ITEM_POS_X) = whole(inst->sim.x);
        at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(inst->sim.y);
        at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(inst->sim.z);
        at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(inst->sim.yaw);
        at<int16_t>(lara, tr1::ITEM_ROT_X) = ang_units(inst->sim.pitch);
        at<int16_t>(lara, ITEM_ROT_Z)      = ang_units(inst->sim.roll + inst->sim.lean);
        at<int16_t>(lara, tr1::ITEM_SPEED) = 0;
        at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
        at<uint16_t>(lara, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);

        LaraRiderFrame wf{};
        solve_car_walk_frame_local(walking ? g_rt.walk_phase : 0.0f, cur_lx, cur_lz, rel_yaw, wf);
        motionkit::MotionSample sample{};
        if (entry_landmarks(wf, sample)) g_rt.entry_match.observe(wf, sample);
        g_rt.last_pose_from_clip = false;
        apply_rider_frame(wf, fallback_drive_anim, 0);
        sync_lara_item_room(lara, inst->room);

        const float rem_dist = std::hypot(door_x - g_rt.approach_x, door_z - g_rt.approach_z);
        float final_dy = door_yaw - g_rt.approach_yaw;
        while (final_dy >  kPi) final_dy -= 2.0f * kPi;
        while (final_dy < -kPi) final_dy += 2.0f * kPi;
        if ((rem_dist <= 18.0f && std::fabs(final_dy) <= 0.18f) || g_rt.phase_ticks >= (g_rt.exchange_side ? 26 : g_rt.approach_limit)) {
            g_rt.phase_ticks = 0;
            g_rt.theft_enter_ticks = 0;
            g_rt.enter_blend_x = cur_lx - entry_lx;
            g_rt.enter_blend_z = cur_lz - entry_lz;
            const int nominal = handle_lead(enter_clip);
            if (nominal > 0 && (!inst->locked || g_rt.exchange_side) &&
                g_rt.entry_match.choose(nominal, int(enter_clip->door.open_start), enter_clip->size(),
                    [&](int j, motionkit::MotionSample& out) {
                        auto frame = enter_clip->at(j);
                        fit_rider(g_rt.car_clips, inst->def_id, rig, g_rt.enter_side, frame);
                        return entry_landmarks(frame, out);
                    })) {
                auto chosen = enter_clip->at(g_rt.entry_match.selected);
                fit_rider(g_rt.car_clips, inst->def_id, rig, g_rt.enter_side, chosen);
                g_rt.enter_blend_x = cur_lx - chosen.root[0];
                g_rt.enter_blend_z = cur_lz - chosen.root[2];
                if (cfg_testing()) log("vehicles: matched %s frame %d (nominal %d, contact %.1f)",
                    enter_clip->name, g_rt.entry_match.selected, nominal, enter_clip->door.open_start);
            }
            // Keep normal Lara camera throughout Entering; switch to chase camera only once seated.
            if (inst->locked && !g_rt.exchange_side) {
                bool glass_broken = false;
                for (int d = 0; d < def->door_count; ++d) {
                    if (def->doors[d].board_side == g_rt.enter_side) {
                        glass_broken = (inst->health.door_glass_hp[d] <= 0.0f);
                        break;
                    }
                }
                g_rt.phase = RidePhase::TheftWait;
                veh::theft_begin(g_rt.theft, inst->native_item, inst->owner_npc, *def,
                                 true, glass_broken, inst->sim.x, inst->sim.y, inst->sim.z, g_rt.events);
            } else {
                g_rt.phase = RidePhase::Entering;
            }
        }
        return true;
    }

    // An occupied car has a synchronized prelude to the normal entry clip.
    // Keep both actors rooted to the stopped car until the driver is clear.
    auto& exchange=street::state();
    const bool yielding=g_rt.phase==RidePhase::Entering && g_rt.exchange_side && exchange.modernTransfer;
    if(yielding){
        const int end=exchange.paired?motionkit::exchangeEnd:street::handoverTicks;
        if(exchange.transfer<end)++exchange.transfer;
        const int t=exchange.transfer;
        if(t==5)door_sound(*inst,*def,true,.53f);
        if(t==27)veh_audio::push_cue_3d(veh::SoundCue::SuspThud,
            .31f,inst->sim.x/1024,inst->sim.y/1024,inst->sim.z/1024);
        if(t==end){
            inst->locked=false;
            if(cfg_testing())log("vehicles: passenger %d cleared door of %d",exchange.passenger,inst->native_item);
        }
    }
    // Entering / TheftWait / Exiting / Driving state transitions
    if (g_rt.phase == RidePhase::TheftWait) {
        inst->sim.speed = 0.0f;
        inst->sim.vx = 0.0f;
        inst->sim.vz = 0.0f;
        if ((g_rt.theft.phase == veh::TheftPhase::Hotwire || g_rt.theft.phase == veh::TheftPhase::Complete) &&
            g_rt.theft_enter_ticks < enter_total) {
            ++g_rt.theft_enter_ticks;
        }
        if (g_rt.theft.phase == veh::TheftPhase::Complete && g_rt.theft_enter_ticks >= enter_total) {
            for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
            g_rt.phase = RidePhase::Driving;
            g_rt.phase_ticks = 0;
            g_rt.drive_log_ticks = 0;
            set_vehicle_camera(true, inst->sim.yaw);
            if (cfg_testing()) log("vehicles: driving inst=%u def=%s (after theft)", inst->handle.id, inst->def_id);
        }
    } else if (g_rt.phase == RidePhase::Entering) {
        // Car stays strictly stationary until Lara is seated inside and the door has closed!
        inst->sim.speed = 0.0f;
        inst->sim.vx = 0.0f;
        inst->sim.vz = 0.0f;
        const int lead=g_rt.entry_match.lead(handle_lead(enter_clip));
        if(yielding){
            const int t=exchange.transfer;
            const int full=lead?int(enter_clip->door.open_full):6;
            const int phase=exchange.paired?(t*street::handoverTicks)/motionkit::exchangeEnd:t;
            g_rt.phase_ticks=street::exchange_frame(phase,lead,full)+1;
        }else if(!g_rt.phase_ticks)g_rt.phase_ticks=lead+1;
        else g_rt.phase_ticks+=enter_total>90 && g_rt.phase_ticks<enter_total-7 && (g_rt.ride_seq_ticks&1)?2:1;
        if (!yielding && g_rt.phase_ticks >= enter_total) {
            for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
            g_rt.phase = RidePhase::Driving;
            g_rt.phase_ticks = 0;
            g_rt.drive_log_ticks = 0;
            set_vehicle_camera(true, inst->sim.yaw);
            if (cfg_testing()) log("vehicles: driving inst=%u def=%s", inst->handle.id, inst->def_id);
        }
    } else if (g_rt.phase == RidePhase::Exiting) {
        inst->sim.speed = 0.0f;
        inst->sim.vx = 0.0f;
        inst->sim.vz = 0.0f;
        if(g_rt.forced_exit)g_rt.phase_ticks+=g_rt.phase_ticks<76?3:2;
        else g_rt.phase_ticks+=exit_total>90 && g_rt.phase_ticks>6 && (g_rt.ride_seq_ticks&1)?2:1;
        if (g_rt.phase_ticks >= exit_total) {
            const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
            float exit_lx = 0.0f, exit_lz = 0.0f;
            car_exit_target_local(*inst, rig, g_rt.enter_side, exit_lx, exit_lz);
            float exit_y = inst->sim.y;
            car_door_side_clear(*inst, *def, g_rt.enter_side, &exit_y);
            if(valid_room_index(inst->room)){
                GameWorld gw(int16_t(inst->room),inst->sim.x,inst->sim.y,inst->sim.z);
                const auto g=gw.at(inst->sim.x+cs*exit_lx+sn*exit_lz,inst->sim.y,inst->sim.z-sn*exit_lx+cs*exit_lz);
                if(!g.wall && std::fabs(g.floor-inst->sim.y)<320)exit_y=g.floor;
            }
            at<int32_t>(lara, tr1::ITEM_POS_X) = whole(inst->sim.x + cs * exit_lx + sn * exit_lz);
            at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(exit_y);
            at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(inst->sim.z - sn * exit_lx + cs * exit_lz);
            at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(inst->sim.yaw - static_cast<float>(g_rt.enter_side) * (kPi * 0.5f));
            stand_lara_clean(lara);
            sync_lara_item_room(lara, inst->room);
            if (cfg_testing()) {
                log("vehicles: exited inst=%u side=%d src=%s",
                    inst->handle.id, g_rt.enter_side, g_rt.last_pose_from_clip ? "kimodo" : "fallback");
            }
            hear_door(*inst, *def, true);
            ride_over(lara, *inst, *def);
            return true;
        }
    } else if (g_rt.phase == RidePhase::Driving) {
        ++g_rt.phase_ticks;
        ++g_rt.drive_log_ticks;
        // Keep doors closed while seated and driving (damaged doors still flap via health.door_flap)
        for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
        veh::Input in = read_vehicle_input(*inst);
        if (g_rt.want_stop_exit) {
            if (!inst->route_active && !inst->script_active && in.gas > 0.1f) {
                g_rt.want_stop_exit = false;
            } else {
                in.gas = 0.0f;
                in.brake = 1.0f;
                in.handbrake = true;
            }
        }

        // Save prev pose for 60 fps interpolation & swept pedestrian contact
        inst->prev_x = inst->sim.x; inst->prev_y = inst->sim.y; inst->prev_z = inst->sim.z; inst->prev_yaw = inst->sim.yaw;
        for (int w = 0; w < 4; ++w) inst->prev_wheel_spin[w] = inst->sim.wheel_spin[w];

        const street::Pose before_pose{inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw};
        Tr1VehicleWorld world(static_cast<int16_t>(inst->room), inst->sim.x, inst->sim.y, inst->sim.z,
                              inst->handle, inst->native_item, def->body.half_width, def->body.front);
        veh::step(inst->sim, in, world, *def, inst->upgrades, inst->fx, 0.0f, 1.0f);
        city_contact(*inst, *def);
        apply_post_step_safety(lara, *inst, *def, world);

        if (street::state().ready) {
            street::state().drag=0;
            const street::Pose after_pose{inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw};
            street::state().rider = {after_pose, inst->sim.speed, inst->object_id};
            street_contact(inst->native_item, inst->object_id, before_pose, after_pose, true);
            const float keep=1.f-street::state().drag;
            inst->sim.speed*=keep;
            inst->sim.vx*=keep;
            inst->sim.vz*=keep;
        }

        inst->braking = (in.brake > 0.1f && inst->sim.speed >= -2.0f) || in.handbrake;
        inst->reversing = (inst->sim.speed < -2.0f);
        inst->high_beam = (g_rt.light_mode == HeadlightMode::High);

        if (in.horn) {
            g_horn_at = g_rt.tick;
            g_rt.events.push({veh::VehEventKind::HornHonk, inst->native_item, -1, inst->sim.x, inst->sim.y, inst->sim.z, 1.0f});
        }

        apply_collision_hit(lara, *inst, *def, inst->sim.crash_dv);

        if (inst->sim.landed_vy > 75.0f) {
            const auto fev = veh::apply_fall(inst->health, *def, inst->upgrades, inst->sim.landed_vy);
            handle_damage_events(*inst, *def, fev);
            veh_audio::push_cue_3d(veh::SoundCue::SuspThud, clampf(inst->sim.landed_vy / 150.0f, 0.3f, 1.0f),
                                   inst->sim.x / 1024.0f, inst->sim.y / 1024.0f, inst->sim.z / 1024.0f);
        }

        if (inst->sim.submerged) {
            const auto wev = veh::apply_water(inst->health, *def, true);
            handle_damage_events(*inst, *def, wev);
            // Flooded -> eject cleanly into TR1 swimming
            inst->occupied_by_player = false;
            sync_instance_role_to_pop(*inst, false, true);
            g_rt.player_veh = VehicleHandle{};
            g_rt.phase = RidePhase::Idle;
            if (street::state().ready) street::state().rider = {};
            set_vehicle_camera(false, inst->sim.yaw);
            at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) = 1;
            update_lara_room(lara);
            return false;
        }

        if (g_rt.want_stop_exit && std::fabs(inst->sim.speed) < 3.0f) {
            const int exit_side=clear_exit(*inst,*def);
            if(exit_side) {
                g_rt.enter_side = exit_side;
                g_rt.phase = RidePhase::Exiting;
            }
            g_rt.phase_ticks = 0;
            g_rt.want_stop_exit = false;
        }

        publish_vehicle_audio(inst, def, in);
    }

    // Sync vehicle & rider transforms using rig-exact 15-joint solver (pelvis on HD seat, head below HD roof)
    sync_native_item_pose(*inst);
    sync_instance_pose_to_pop(*inst);
    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(inst->sim.x);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(inst->sim.y);
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(inst->sim.z);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(inst->sim.yaw);
    at<int16_t>(lara, tr1::ITEM_ROT_X) = ang_units(inst->sim.pitch);
    at<int16_t>(lara, ITEM_ROT_Z)      = ang_units(inst->sim.roll + inst->sim.lean);
    at<int16_t>(lara, tr1::ITEM_SPEED) = static_cast<int16_t>(whole(inst->sim.speed));
    at<int16_t>(lara, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(lara, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);

    CarRiderPhase rphase = CarRiderPhase::Drive;
    int clip_tick = g_rt.phase_ticks;
    if (g_rt.phase == RidePhase::TheftWait) {
        if (g_rt.theft.phase == veh::TheftPhase::SmashWindow) {
            rphase = CarRiderPhase::Enter;
            clip_tick = 0;
        } else if (g_rt.theft_enter_ticks < enter_total) {
            rphase = CarRiderPhase::Enter;
            clip_tick = g_rt.theft_enter_ticks;
        } else {
            rphase = CarRiderPhase::Drive;
            clip_tick = 0;
        }
    } else if (g_rt.phase == RidePhase::Entering) {
        rphase = CarRiderPhase::Enter;
        clip_tick = (g_rt.phase_ticks > 0) ? (g_rt.phase_ticks - 1) : 0;
    } else if (g_rt.phase == RidePhase::Exiting) {
        rphase = CarRiderPhase::Exit;
        clip_tick = (g_rt.phase_ticks > 0) ? (g_rt.phase_ticks - 1) : 0;
    }

    LaraRiderFrame rf{};
    float door_a = 0.0f;
    bool used_clip = false;
    sample_car_rider_clip(g_rt.car_clips, inst->def_id, rig, g_rt.enter_side, rphase, clip_tick,
                          inst->sim.steer, g_rt.has_last_drive_frame ? &g_rt.last_drive_frame : nullptr,
                          rf, &door_a, nullptr, &used_clip);
    g_rt.last_pose_from_clip = used_clip;

    if (rphase == CarRiderPhase::Enter || rphase == CarRiderPhase::Exit) {
        g_rt.look_back = 0;
        if(rphase==CarRiderPhase::Exit && g_rt.forced_exit){
            g_rt.pull_progress=float(clip_tick)/float(exit_total-1);
            const auto pull=owner::sample(g_rt.pull_progress);
            door_a=std::fmax(door_a,pull.open);
            street::Frame f{};
            std::memcpy(&f,&rf,sizeof(rf));
            const float gap=owner::rider(f,rider_contact_rig(),pull);
            if(gap>=0)std::memcpy(&rf,&f,sizeof(rf));
            if(cfg_testing() && pull.hold==1)log("reclaim: rider %.2f gap %.1f",g_rt.pull_progress,gap);
        }else if(yielding){
            if(exchange.paired)door_a=motionkit::sampleExchange(float(exchange.transfer),inst->object_id).door;
            else {
                const auto pose=street::exchange(exchange.transfer,g_rt.enter_side);
                shift_packed_frame_root(rf.bounds,rf.root,int16_t(whole(pose.riderOut)),0,int16_t(whole(-pose.riderBack)));
                if(g_rt.enter_side<0)apply_clip_door_angle(*inst,*def,1,rphase,pose.driverDoor);
                else door_a=pose.driverDoor;
            }
        }else if(g_rt.exchange_side>0 && rphase==CarRiderPhase::Enter && !handle_lead(enter_clip)){
            door_a=std::fmax(door_a,1-street::ramp(float(clip_tick),6,12));
        }
        apply_clip_door_angle(*inst, *def, g_rt.enter_side, rphase, door_a);
    } else if (rphase == CarRiderPhase::Drive) {
        for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
        // Backwards she looks over her shoulder, an arm on the other seat, as long as it goes that way.
        const CarMotClip* const back = used_clip && g_rt.phase == RidePhase::Driving && !std::strcmp(inst->def_id, kTourer) ? g_rt.car_clips.find_by_name("car.tourer35.reverse.right") : nullptr;
        if (back && back->size() > 62) {
            int& k = g_rt.look_back;
            if (inst->sim.speed < -3.0f) k += k < 55 ? 1 : k > 55 ? -1 : 0;
            else if (k) k = k < 20 ? k - 1 : k + 1;
            if (k >= back->size()) k = 0;
            const float w = clampf(static_cast<float>((std::min)(k, back->size() - 1 - k)) / 6.0f, 0.0f, 1.0f);
            if (w > 0.0f) blend_rider_frames(rf, back->at(k), w, rf);
        } else g_rt.look_back = 0;
        g_rt.last_drive_frame = rf;
        g_rt.has_last_drive_frame = true;
    }
    hear_door(*inst, *def);
    const int approachTick = g_rt.entry_match.selected >= 0 ? g_rt.entry_match.elapsed :
        clip_tick - (g_rt.phase==RidePhase::Entering ? handle_lead(enter_clip) : 0);
    if (rphase == CarRiderPhase::Enter && approachTick>=0 && approachTick < 8 &&
        (std::fabs(g_rt.enter_blend_x) > 0.5f || std::fabs(g_rt.enter_blend_z) > 0.5f)) {
        const float fade = 1.0f - clampf(static_cast<float>(approachTick) / 8.0f, 0.0f, 1.0f);
        shift_packed_frame_root(rf.bounds, rf.root,
                                static_cast<int16_t>(std::lround(g_rt.enter_blend_x * fade)),
                                0,
                                static_cast<int16_t>(std::lround(g_rt.enter_blend_z * fade)));
    }
    if (g_rt.phase == RidePhase::Entering && used_clip) g_rt.entry_match.transition(rf);
    if(yielding && exchange.paired){
        const auto k=motionkit::sampleExchange(float(exchange.transfer),inst->object_id);
        const auto offset=motionkit::supportOffset(k);
        shift_packed_frame_root(rf.bounds,rf.root,int16_t(whole(offset.x)),
            int16_t(whole(offset.y)),int16_t(whole(offset.z)));
        street::Frame f{};
        std::memcpy(&f,&rf,sizeof(rf));
        const float gap=motionkit::reachDriver(f,rider_contact_rig(),k,g_rt.road);
        if(gap>=0)grip::set(k.hold);
        if(gap>=0)std::memcpy(&rf,&f,sizeof(rf));
        if(cfg_testing())log("pair: rider %d weight %.2f gap %.1f root %d %d %d",exchange.transfer,
            k.hold,gap,int(rf.root[0]),int(rf.root[1]),int(rf.root[2]));
    }
    apply_rider_frame(rf, fallback_drive_anim, 8);

    global<int16_t>(tr1::RVA_MOVE_ANGLE) = ang_units(inst->sim.yaw);
    sync_lara_item_room(lara, inst->room);

    // Chase camera distance & gentle recentering: active ONLY once seated (Driving) and blends back on Exiting.
    // Start the pullback as the driver settles into the seat. Starting
    // from the foot camera at the first throttle tick caused a second zoom.
    if (g_rt.phase==RidePhase::Entering && !yielding && enter_total>0) {
        const float t=clampf(1.f-float(enter_total-g_rt.phase_ticks)/32.f,0.f,1.f);
        if (t>0) {
            g_rt.cam_dist_cur=1536.f+(def->body.camera_dist-1536.f)*t*t*(3.f-2.f*t);
            global<int32_t>(RVA_CAMERA_DISTANCE)=whole(g_rt.cam_dist_cur);
        }
    }
    if (g_rt.chase_cam_on) {
        const float vfrac = clampf(std::fabs(inst->sim.speed) / (std::max)(40.0f, def->handling.top_speed), 0.0f, 1.0f);
        // Use a single speed cue. In HD the projection already conveys
        // speed, so changes in engine speed must not also pump the boom.
        // The engine's camera trails by four ticks of the speed as it is: at 95 km/h that is 3.5 m, two more than there used
        // to be. Half of what came on top is taken back, so that she sits a little farther off at speed and not half a road.
        const float trail = clampf((std::fabs(inst->sim.speed) - 220.f) * 2.f, 0.f, 760.f);
        const float drive_dist = def->body.camera_dist + (is_hd_graphics() ? 0.f : vfrac * 420.f) - trail;
        const float target_dist = (g_rt.phase == RidePhase::Exiting) ? 1536.0f : drive_dist;
        g_rt.cam_dist_cur += (target_dist - g_rt.cam_dist_cur) * 0.16f;
        global<int32_t>(RVA_CAMERA_DISTANCE) = whole(g_rt.cam_dist_cur);
        if (is_modern_controls()) {
            int16_t* yaw = &global<int16_t>(tr1::RVA_MOVE_REF_YAW);
            const bool moved = (yaw[0] != g_rt.mouse_yaw);
            g_rt.mouse_still = moved ? 0 : (g_rt.mouse_still + 1);
            if (moved) g_rt.cam_recenter_blend = false;
            if (g_rt.phase == RidePhase::Driving) {
                if (g_rt.cam_recenter_blend) {
                    yaw[0] = yaw[1] = static_cast<int16_t>(static_cast<float>(yaw[0]) * 0.86f);
                    if (std::abs(static_cast<int>(yaw[0])) < 180) {
                        yaw[0] = yaw[1] = 0;
                        g_rt.cam_recenter_blend = false;
                    }
                } else if (g_rt.mouse_still > 38 && std::fabs(inst->sim.speed) > 16.0f) {
                    yaw[0] = yaw[1] = static_cast<int16_t>(static_cast<float>(yaw[0]) * 0.91f);
                }
            }
            g_rt.mouse_yaw = yaw[0];
        }
    }
    return true;
}

bool is_enabled() { return g_cfg.enabled; }
void rest_boarding() { g_rt.reboard_wait = 24; }
bool boarding_rests() { return g_rt.reboard_wait > 0; }
bool room_beside(float x, float y, float z, int room, float from, Carry& c) { return room_round(x, y, z, room, -1, from, c); }
bool is_ready()   { return g_rt.ready; }
bool is_riding()  { return g_rt.phase != RidePhase::Idle; }
bool is_bailing() { return g_rt.phase == RidePhase::Bailing; }
bool lamps_lit() { return year::light(current_world_ticks()).lamps > 0.3f; }
bool knock_lara(uint8_t* lara, float vx, float vz, float speed) {
    if (!lara || g_rt.phase != RidePhase::Idle || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) return false;
    speed = speeds::old(speed);
    BailState& b = g_rt.bail;
    b = BailState{};
    b.active = true;
    b.x = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
    b.y = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y));
    b.z = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
    b.vx = clampf(vx, -170.0f, 170.0f);
    b.vz = clampf(vz, -170.0f, 170.0f);
    b.yaw = std::atan2(vx, vz);
    b.launch_speed = speed;
    b.struck = true;
    // Straight into the roll: nobody gets out of a car here.
    if (const poses::Clip* out = poses::bank().find(0, "bail.car.right")) b.ticks = out->size();
    if (!god_mod.on) {
        const int loss = (std::min)(700, static_cast<int>(std::lround(40.0f + (std::max)(0.0f, speed - 30.0f) * 2.6f)));
        int16_t& hp = at<int16_t>(lara, tr1::ITEM_HITPOINTS);
        hp = static_cast<int16_t>((std::max)(1, static_cast<int>(hp) - loss));
    }
    veh_audio::push_cue_3d(veh::SoundCue::BailRoll, clampf(speed / 160.0f, 0.35f, 1.0f), b.x / 1024.0f, b.y / 1024.0f, b.z / 1024.0f);
    camera_kick(clampf(speed / 120.0f, 0.4f, 1.4f));
    g_rt.phase = RidePhase::Bailing;
    return true;
}
bool strike_lara(uint8_t* lara, float vx, float vz, bool dead) {
    if (!knock_lara(lara, vx, vz, std::hypot(vx, vz))) return false;
    g_rt.bail.dead = dead;
    if (dead) at<int16_t>(lara, tr1::ITEM_HITPOINTS) = 1;               // to the engine she lives: its own end of the game does not know the way back
    return true;
}
void raise_lara(uint8_t* lara) {
    if (!lara || g_rt.phase != RidePhase::Bailing || !g_rt.bail.dead) return;
    g_rt.bail = BailState{};
    g_rt.has_pending_lara_frame = false;
    g_rt.phase = RidePhase::Idle;
    stand_lara_clean(lara);
    at<int16_t>(lara, tr1::ITEM_HITPOINTS) = tr1::LARA_MAX_HITPOINTS;
    update_lara_room(lara);
}
bool is_garage_ui_open() { return g_rt.ui.open; }
bool is_leased_or_owned(int native_item) {
    const VehicleInstance* inst = g_rt.reg_owner.find_by_item(native_item);
    return inst && (inst->leased_carrier || inst->bay_index >= 0 || inst->occupied_by_player);
}
bool is_runtime_controlled(int native_item) { return g_rt.reg_owner.is_runtime_controlled(native_item); }

int active_item() {
    const VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
    return inst ? inst->native_item : -1;
}

motionkit::RoadGrade exchange_road(int car) {
    return g_rt.exchange_side && active_item()==car ? g_rt.road : motionkit::RoadGrade{};
}

owner::Window owner_window(int car,int driver,bool latch,float& progress){
    using owner::Window;
    progress=0;
    if(!g_rt.ready || !street::driver(driver) || g_rt.displaced!=driver || g_rt.ui.open ||
       pop_recovery_pending() || g_rt.want_stop_exit)return Window::Gone;
    auto* inst=g_rt.reg_owner.find(g_rt.player_veh);
    if(!inst || inst->native_item!=car || !inst->occupied_by_player || inst->wrecked_shell ||
       !motionkit::pairedModel(inst->object_id) || inst->health.fire_stage>=veh::FireStage::EngineFire)
        return Window::Gone;
    if(g_rt.phase==RidePhase::Exiting && g_rt.forced_exit){
        progress=g_rt.pull_progress;
        return Window::Pulling;
    }
    const auto window=owner::opportunity(g_rt.phase==RidePhase::Entering,g_rt.phase==RidePhase::Driving,
        g_rt.phase_ticks,inst->sim.speed,inst->sim.vx,inst->sim.vz);
    if(!latch || window!=Window::Open)return window;
    const auto* def=g_rt.defs.find(inst->def_id);
    const auto* clip=g_rt.car_clips.find_clip(inst->def_id,CarRiderPhase::Exit,1);
    if(!def || !clip || clip->size()<60 || !valid_room_index(inst->room) ||
       !car_door_side_clear(*inst,*def,1))return Window::Gone;
    // Also test the actual clip endpoint. It can sit closer to the rear wheel
    // than the usual approach marker, especially on a banked road.
    const auto& end=clip->frames.back();
    const auto& p=inst->sim;
    const float cs=std::cos(p.yaw),sn=std::sin(p.yaw);
    const float x=p.x+cs*end.root[0]+sn*end.root[2],z=p.z-sn*end.root[0]+cs*end.root[2];
    GameWorld world(int16_t(inst->room),p.x,p.y,p.z);
    world.vehicleItem=car;
    const auto floor=world.at(x,p.y,z);
    float dx=0,dz=0;
    if(floor.wall || std::fabs(floor.floor-p.y)>240 || world.solid(x,floor.floor,z,&dx,&dz))return Window::Gone;
    g_rt.phase=RidePhase::Exiting;
    g_rt.enter_side=1;
    g_rt.phase_ticks=0;
    g_rt.forced_exit=true;
    g_rt.pull_progress=0;
    door_sound(*inst,*def,true,.56f);
    if(cfg_testing())log("reclaim: driver %d opened %d",driver,car);
    return Window::Pulling;
}

bool drives(Drives& out) {
    const VehicleInstance* v = is_riding() && !is_bailing() ? g_rt.reg_owner.find(g_rt.player_veh) : nullptr;
    const veh::VehicleDef* def = v ? g_rt.defs.find(v->def_id) : nullptr;
    if (!def) return false;
    out = {def->id, v->city_thing, v->sim.x, v->sim.y, v->sim.z, v->sim.yaw, def->body.half_width, def->body.front, def->body.rear};
    return true;
}
namespace { std::atomic<bool> g_tourer_lamps{false}; }
bool tourer(TourerState& out) {
    if (g_rt.ready) for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        const VehicleInstance* const v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || std::strcmp(v->def_id, kTourer)) continue;
        out = {v->sim.x, v->sim.y, v->sim.z, v->sim.yaw, std::hypot(v->sim.vx, v->sim.vz), v->occupied_by_player && g_rt.phase == RidePhase::Driving,
               v->occupied_by_player != 0, v->wrecked_shell, veh::garage_bay_at(v->sim.x, v->sim.z, v->room)};
        return true;
    }
    return false;
}
bool horn_just_now() { return g_rt.ready && g_horn_at && g_rt.tick - g_horn_at < 30u; }
void tourer_lamps(bool on) { g_tourer_lamps.store(on, std::memory_order_relaxed); }
bool earn(int pence) { return account::earn(pence); } // JOY account
int active_model() {
    const VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
    return inst ? inst->object_id : -1;
}

namespace {
VehicleInstance* find_nearest_boardable(uint8_t* lara, int* out_side) {
    if (!lara) return nullptr;
    const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
    const float ly = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y));
    const float lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));

    VehicleInstance* best = nullptr;
    float best_d = 1e9f;
    int best_side = 1;

    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended || inst->wrecked_shell) continue;
        // Let legacy motorbike (83) and bicycle (240) keep their existing specialized boarding unless leased/owned
        if ((inst->native_item == kResidentBikeItem || inst->native_item == kResidentCycleItem) && !inst->leased_carrier)
            continue;
        // Board VEH2 traffic Wendovers/Cabs (137/139) directly through veh_rt; keep legacy CAB2-only slots on estate_car
        if (inst->role == CarrierRole::TrafficPatrol && !inst->leased_carrier && !g_rt.slot_has_veh2[inst->object_id])
            continue;

        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        if (!def) continue;
        if (std::fabs(inst->sim.y - ly) > 220.0f) continue;

        const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
        const float rx = lx - inst->sim.x, rz = lz - inst->sim.z;
        const float u = rx * cs - rz * sn;
        const float v = rx * sn + rz * cs;
        const bool occupied = street::occupant(inst->native_item)>=0 && !inst->leased_carrier;
        const float seat = car_seat_rig(inst->object_id,def).entry_z;
        // With nobody in it, from anywhere round it: she walks to the door herself.
        const boarding::Body body{def->body.half_width, def->body.front, def->body.rear};
        const float gap = boarding::gap(body, u, v);
        const bool round = !occupied && (boarding::in_reach(body, u, v, inst->sim.speed) ||
                                         (inst->bay_index >= 0 && std::fabs(inst->sim.speed) <= boarding::kStill && gap <= 870.0f));      // in her own garage from the threshold
        if (!round && !street::approachDoor(u, v, def->body.half_width, seat, inst->sim.speed, occupied)) continue;
        if (inst->role==CarrierRole::TrafficPatrol && !inst->leased_carrier &&
            street::state().ready && street::state().cabinBytes && street::fleet(inst->native_item) &&
            !street::owned(inst->native_item) && street::occupant(inst->native_item)<0) continue;
        if (gap < best_d) {
            best_d = gap;
            best = inst;
            best_side = boarding::side_of(body, u);
        }
    }
    if (out_side) *out_side = best_side;
    return best;
}
} // namespace

VehicleHandle temporary_car(const char* id,float x,float y,float z,int room,float yaw);

// Kingsmere's parked cars become the mod's own for as long as she has them.
namespace {
const veh::VehicleDef* city_car(uint8_t* lara, city::Parked& out) {
    if (!city::car_near(static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                        static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)), 430.0f, out)) return nullptr;
    char id[32];
    std::snprintf(id, sizeof id, "km_%s", out.kind);
    return g_rt.defs.find(id);
}
// What the runtime knows of a car's state, for the city to show (city_hurt.h); and, while nobody drives it, kept for her
// next ride in it.
std::map<int, veh::HealthState> g_city_health;
void tell_hurt(const VehicleInstance& v, const veh::VehicleDef& def) {
    using namespace city;
    const auto& h = v.health;
    for (int i = 0; i < h.dent_count && i < 6; ++i) car_dent(v.city_thing, h.dents[i].local_pos.x, h.dents[i].local_pos.y, h.dents[i].local_pos.z, h.dents[i].depth);
    const veh::HealthState whole = [&] { veh::HealthState w; veh::init_health(w, def, v.upgrades); return w; }();
    uint32_t bits = 0;
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        const auto& l = def.lights[i];
        if (h.light_hp[i] > 0 || whole.light_hp[i] <= 0 || l.kind == veh::LightKind::TaxiSign) continue;
        bits |= l.pos.z > 0 ? (l.pos.x < 0 ? LampFrontLeft : LampFrontRight) : (l.pos.x < 0 ? LampRearLeft : LampRearRight);
    }
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        const bool front = def.parts[i].kind == veh::PartKind::GlassFront;
        if ((!front && def.parts[i].kind != veh::PartKind::GlassRear) || whole.part_hp[i] <= 0) continue;
        const float left = h.part_hp[i] / whole.part_hp[i];
        if (left < .6f) bits |= front ? PaneFront : PaneRear;
        if (left <= 0) bits |= uint32_t(front ? PaneFront : PaneRear) << 1;
    }
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        const auto& d = def.doors[i];
        const bool off = h.door_hp[i] <= 0 && whole.door_hp[i] > 0;
        if (d.kind == veh::DoorKind::Bonnet) bits |= off ? PartOff << 5 : 0u;
        else if (d.kind != veh::DoorKind::Door) bits |= off ? PartOff << 6 | uint32_t(PaneRear) << 1 : 0u;
        else if (d.board_side) {
            if (h.door_glass_hp[i] <= 0 && whole.door_glass_hp[i] > 0) bits |= uint32_t(d.board_side < 0 ? PaneLeftFront : PaneRightFront) << 1;
            if (off) bits |= PartOff << (d.board_side < 0 ? 1 : 2);
        }
    }
    if (bits) car_break(v.city_thing, bits);
}
// And back: a car that was rammed or shot while it stood there.
void ask_hurt(VehicleInstance& v, const veh::VehicleDef& def) {
    using namespace city;
    const auto kept = g_city_health.find(v.city_thing);
    if (kept != g_city_health.end()) { v.health = kept->second; g_city_health.erase(kept); }
    Hurt h;
    if (!hurt(v.city_thing, h)) return;
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        const auto& p = def.lights[i].pos;
        if (def.lights[i].kind != veh::LightKind::TaxiSign &&
            h.broken & (p.z > 0 ? (p.x < 0 ? LampFrontLeft : LampFrontRight) : (p.x < 0 ? LampRearLeft : LampRearRight))) v.health.light_hp[i] = 0;
    }
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        if (def.parts[i].kind == veh::PartKind::GlassFront && h.broken & PaneFront) v.health.part_hp[i] *= .5f;
        if (def.parts[i].kind == veh::PartKind::GlassRear && h.broken & PaneRear << 1) v.health.part_hp[i] = 0;
    }
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        const auto& d = def.doors[i];
        const int role = d.kind == veh::DoorKind::Bonnet ? 5 : d.kind != veh::DoorKind::Door ? 6 : d.board_side < 0 ? 1 : d.board_side > 0 ? 2 : 0;
        if (role && h.broken & PartOff << role) v.health.door_hp[i] = 0;
        if (d.kind == veh::DoorKind::Door && d.board_side && h.broken & uint32_t(d.board_side < 0 ? PaneLeftFront : PaneRightFront) << 1) v.health.door_glass_hp[i] = 0;
    }
}
VehicleInstance* take_city_car(uint8_t* lara) {
    city::Parked c;
    int slot = -1;
    const veh::VehicleDef* def = city_car(lara, c);
    if (!def) {                             // one that waits in the traffic: its driver leaves in a hurry
        city::Hail h;
        char id[32];
        if (!city::life_car(static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                            static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)), 430.0f, h)) return nullptr;
        std::snprintf(id, sizeof id, "km_%s", h.kind);
        def = g_rt.defs.find(id);
        if (!def) return nullptr;
        slot = h.slot;                      // taken out of the traffic below, once there is something to put in its place
        c.x = h.x; c.y = h.y; c.z = h.z; c.yaw = h.yaw; c.seed = 1;
    }
    if (slot < 0 && !city::car_take(c.thing)) return nullptr;
    int room = find_room_containing_point(whole(c.x), whole(c.y) - 200, whole(c.z));
    if (!valid_room_index(room)) room = at<int16_t>(lara, tr1::ITEM_ROOM);
    const VehicleHandle h = temporary_car(def->id, c.x, c.y, c.z, room, c.yaw);
    VehicleInstance* const v = g_rt.reg_owner.find(h);
    if (!v) {                               // (out on the A37 the car was gone from the road by then, and she stood there)
        if (slot < 0) city::car_park(c.thing, c.x, c.y, c.z, c.yaw, 0.0f, 0.0f);
        log("city: no carrier for %s; it stays where it is", def->id);
        return nullptr;
    }
    if (slot >= 0) {
        c.thing = city::life_take(slot);
        if (c.thing < 0 || !city::car_take(c.thing)) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (g_rt.pop_active && g_rt.pop_coord) g_rt.pop_coord->release_carrier_coordinated(h, &g_rt.garage);
            else
#endif
                g_rt.reg_owner.release_carrier(h, &g_rt.garage);
            log("city: no spare %s; it stays where it is", def->id);
            return nullptr;
        }
    }
    Tr1VehicleWorld world(static_cast<int16_t>(room), c.x, c.y, c.z, v->handle, v->native_item, def->body.half_width, def->body.front);
    veh::place(v->sim, world, *def, c.x, c.y, c.z, c.yaw);
    v->room = room;
    v->city_thing = c.thing;
    ask_hurt(*v, *def);
    v->locked = c.seed % 4 == 0;
    v->prev_x = v->sim.x; v->prev_y = v->sim.y; v->prev_z = v->sim.z; v->prev_yaw = v->sim.yaw;
    std::memset(v->prev_wheel_spin, 0, sizeof v->prev_wheel_spin);
    sync_carrier_to_native(*v);
    sync_instance_pose_to_pop(*v);
    log("city: %s at %.1f %.1f is hers", def->id, c.x / 1024.0f, c.z / 1024.0f);
    return v;
}
// Kingsmere's kinds in her own bays: the city lends each a row to be drawn from, in the colour the garage says. And the one
// that was there before her, as soon as the city turns out to have it.
void tick_bay_cars() {
    static uint32_t asked = 0;
    static std::map<int, uint32_t> dyed;
    city::CarSize size;
    if (asked != g_rt.loaded_level_gen + 1u && !pop_recovery_pending() && city::car_size(kTourer + 3, size)) {
        asked = g_rt.loaded_level_gen + 1u;
        dyed.clear();
        static constexpr uint8_t green[3] = {12, 44, 28};
        const veh::VehicleDef* const def = g_rt.defs.find(kTourer);
        if (def && veh::garage_heirloom(g_rt.garage, *def, 1, green)) {
            g_rt.garage_save_dirty = true;
            g_rt.bay_retry_cd = 1;
            log("vehicles: the Eldermere is in the coach house");
        }
    }
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        VehicleInstance* const v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || v->bay_index < 0 || v->wrecked_shell || std::strncmp(v->def_id, "km_", 3)) continue;
        if (v->city_thing < 0) {
            if (!city::car_size(v->def_id + 3, size)) continue;
            std::vector<int> lent;
            for (int k = 0; k < g_rt.reg_owner.slot_count(); ++k) if (const VehicleInstance* o = g_rt.reg_owner.slot(k); o && o->active && o->city_thing >= 0) lent.push_back(o->city_thing);
            for (int tries = 0; tries < 8 && v->city_thing < 0; ++tries) {
                const int row = city::spare_car(size.number, lent);
                if (row < 0) break;
                if (city::car_take(row)) v->city_thing = row; else lent.push_back(row);
            }
            if (v->city_thing < 0) continue;
            log("city: %s in bay %d is drawn from row %d", v->def_id, v->bay_index, v->city_thing);
        }
        const uint32_t clean = uint32_t(15.f * (1.f - clampf(v->health.dirt, 0.f, 1.f)) + .5f),
                       tint = (0xF0u | clean) << 24 | uint32_t(v->paint[2]) << 16 | uint32_t(v->paint[1]) << 8 | v->paint[0];
        uint32_t& was = dyed[v->city_thing];
        if (was != tint) city::dye(static_cast<unsigned>(v->city_thing), was = tint, 35u);
    }
}
// Left standing, it goes back to the street where it is. What the city draws of the rest.
void tick_city_cars() {
    tick_bay_cars();
    city::Driven list[24];
    int n = 0;
    // On the level's own ground the town has no place for one: there it stays the runtime's. Of more than three the farthest goes.
    constexpr float kTown = city::kZ * 1024.0f - 8192.0f;
    int strays = 0, given_up = -1;
    if (uint8_t* const lara = tr1::lara_item()) {
        float farthest = 60.0f * 1024.0f;
        for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
            const VehicleInstance* const v = g_rt.reg_owner.slot(i);
            if (!v || !v->active || v->city_thing < 0 || v->bay_index >= 0 || v->occupied_by_player || v->sim.z >= kTown) continue;
            ++strays;
            const float d = std::hypot(v->sim.x - float(at<int32_t>(lara, tr1::ITEM_POS_X)), v->sim.z - float(at<int32_t>(lara, tr1::ITEM_POS_Z)));
            if (d > farthest) { farthest = d; given_up = i; }
        }
        if (strays <= 3) given_up = -1;
    }
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        VehicleInstance* v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || v->city_thing < 0) continue;
        const auto& s = v->sim;
        const bool hers = v->occupied_by_player || v->handle == g_rt.player_veh || g_rt.phase != RidePhase::Idle || v->bay_index >= 0 || (s.z < kTown && i != given_up);     // (a car with a bay stays where she leaves it)
        const bool burns = v->health.fire_stage != veh::FireStage::Clean && !v->wrecked_shell;
        if (!hers && !burns && std::hypot(s.vx, s.vz) < 1.0f && !s.submerged && !pop_recovery_pending()) {
            const int thing = v->city_thing, item = v->native_item;
            const VehicleHandle h = v->handle;
            const float x = s.x, y = s.y, z = s.z, yaw = s.yaw, pitch = s.pitch, roll = s.roll;
            const veh::HealthState health = v->health;
            v->city_thing = -1;
            bool gone = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (g_rt.pop_active && g_rt.pop_coord) gone = g_rt.pop_coord->release_carrier_coordinated(h, &g_rt.garage);
            else
#endif
                gone = g_rt.reg_owner.release_carrier(h, &g_rt.garage);
            if (gone) {
                if (!g_rt.reg_owner.is_leased_carrier(item)) restore_carrier_native(item);
                g_city_health[thing] = health;
                city::car_park(thing, x, y, z, yaw, pitch, roll);
                log("city: car %d parked at %.1f %.1f", thing, x / 1024.0f, z / 1024.0f);
                continue;
            }
            if (VehicleInstance* again = g_rt.reg_owner.find(h)) again->city_thing = thing;
        }
        if (n >= 24) continue;
        const veh::VehicleDef* def = g_rt.defs.find(v->def_id);
        if (def && !v->wrecked_shell) tell_hurt(*v, *def);
        city::Driven& d = list[n++];
        d = {};
        d.thing = v->city_thing;
        d.p[0] = s.x; d.p[1] = s.y; d.p[2] = s.z; d.yaw = s.yaw; d.pitch = s.pitch; d.roll = s.roll + s.lean;
        d.p0[0] = v->prev_x; d.p0[1] = v->prev_y; d.p0[2] = v->prev_z; d.yaw0 = v->prev_yaw;
        for (int w = 0; w < 4; ++w) { d.spin[w] = s.wheel_spin[w]; d.spin0[w] = v->prev_wheel_spin[w]; }
        d.steer = def ? s.steer * (def->handling.steer_deg * kPi / 180.0f) : 0.0f;
        for (int k = 0; def && k < def->door_count; ++k) {
            const auto& door = def->doors[k];
            const float open = clampf(v->door_open[k] + v->health.door_flap[k], 0.0f, 1.0f);
            if (door.kind == veh::DoorKind::Bonnet) d.open[5] = open;
            else if (door.kind != veh::DoorKind::Door) d.open[6] = open;
            else if (door.board_side) d.open[door.board_side < 0 ? 1 : 2] = open;
        }
        const bool dark = lamps_lit();
        d.flags = ((dark && v->occupied_by_player) || (!v->occupied_by_player && !std::strcmp(v->def_id, kTourer) && g_tourer_lamps.load(std::memory_order_relaxed)) ? 1u : 0u) | (v->braking ? 2u : 0u) | (v->reversing ? 16u : 0u) |
                  (v->occupied_by_player && g_rt.phase != RidePhase::Driving ? 64u : 0u);
        d.burnt = v->wrecked_shell;
    }
    city::cars_show(list, n);
}
}

bool at_garage() { return g_at_garage || g_rt.ui.open; }
bool on_the_clock() { return g_rt.activity.active; }
bool garage_key() { return g_at_garage && !g_rt.ui.open; }
int offer(uint8_t* lara, std::wstring* out_prompt, bool ko) {
    if (!g_rt.ready || !lara || g_rt.ui.open) return 0;

    if (street::state().modernTransfer) {
        if(out_prompt)*out_prompt=ko?L"\uc6b4\uc804\uc790\uac00 \ub0b4\ub9ac\ub294 \uc911":L"Driver getting out";
        return 3;
    }
    if (g_rt.phase == RidePhase::TheftWait) {
        if (out_prompt) *out_prompt = ko ? L"\uc804\uc120 \uc787\ub294 \uc911\u2026" : L"Hot-wiring...";
        return 3;
    }
    if (g_rt.phase == RidePhase::Driving) {
        const VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
        if (!inst) return 0;
        if (inst->health.fire_stage == veh::FireStage::FullFire) {
            if (out_prompt) *out_prompt = ko ? L"\ud0c8\ucd9c!" : L"Bail out!";
            return 4;
        }
        if (g_rt.want_stop_exit) {              // the key has been heard: it takes a moment to come to a stand
            if (out_prompt) *out_prompt = ko ? L"\uba48\ucd94\ub294 \uc911" : L"Stopping";
            return 3;
        }
        const bool still = std::fabs(inst->sim.speed) < 12.0f;
        if (still) {
            if (out_prompt) *out_prompt = ko ? L"\ucc28\uc5d0\uc11c \ub0b4\ub9ac\uae30" : L"Get out";
            return 2;
        }
        if (out_prompt) *out_prompt = ko ? L"\uc138\uc6b0\uace0 \ub0b4\ub9ac\uae30" : L"Stop and get out";
        return 3;
    }

    if (g_rt.phase != RidePhase::Idle || g_rt.legacy.bike_riding || g_rt.legacy.cycle_riding) return 0;
    if (at<uint16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)return 0;
    if (at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) != 0) return 0;
    if (at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0) return 0;

    VehicleInstance* cand = find_nearest_boardable(lara, nullptr);
    if (!cand) {
        city::Parked c;
        const veh::VehicleDef* parked = city_car(lara, c);
        if (!parked) {
            city::Hail h;
            char id[32];
            if (!city::life_car(static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                                static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)), 430.0f, h)) return 0;
            std::snprintf(id, sizeof id, "km_%s", h.kind);
            parked = g_rt.defs.find(id);
            if (!parked) return 0;
            c.seed = 1;
        }
        if (out_prompt) {
            wchar_t buf[96];
            if (c.seed % 4 == 0) swprintf_s(buf, ko ? L"%ls \ubb38 \ub530\uae30" : L"Break into %ls", vehicle_names::in_sentence(parked->name, ko).c_str());
            else swprintf_s(buf, ko ? L"%ls \uc6b4\uc804\ud558\uae30" : L"Drive %ls", vehicle_names::in_sentence(parked->name, ko).c_str());
            *out_prompt = buf;
        }
        return 1;
    }
    const veh::VehicleDef* def = g_rt.defs.find(cand->def_id);
    if (!def) return 0;
    if (out_prompt) {
        wchar_t buf[96];
        if (street::occupant(cand->native_item)>=0)
            swprintf_s(buf, ko ? L"%ls \ube7c\uc557\uae30" : L"Take %ls", vehicle_names::in_sentence(def->name, ko).c_str());
        else if (cand->locked) swprintf_s(buf, ko ? L"%ls \ubb38 \ub530\uae30" : L"Break into %ls", vehicle_names::in_sentence(def->name, ko).c_str());
        else swprintf_s(buf, ko ? L"%ls \uc6b4\uc804\ud558\uae30" : L"Drive %ls", vehicle_names::in_sentence(def->name, ko).c_str());
        *out_prompt = buf;
    }
    return 1;
}

int left_standing(float (*out)[6], int room) {
    int n = 0;
    for (int i = 0; g_rt.ready && i < g_rt.reg_owner.slot_count() && n < room; ++i) {
        const VehicleInstance* v = g_rt.reg_owner.slot(i);
        if (!v || !v->active || v->occupied_by_player || v->handle == g_rt.player_veh) continue;
        const veh::VehicleDef* def = g_rt.defs.find(v->def_id);
        if (!def) continue;
        const float q[6] = {v->sim.x, v->sim.z, v->sim.yaw, def->body.half_width, def->body.front, def->body.rear};
        std::copy(q, q + 6, out[n++]);
    }
    return n;
}

// THOUGHT: whether she faces the car or somebody beside it more squarely (city_talk.inl).
bool offer_at(uint8_t* lara, float& x, float& z) {
    if (!g_rt.ready || !lara || g_rt.phase != RidePhase::Idle) return false;
    const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), ly = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
    float yaw = 0;
    city::Parked c;
    city::Hail h;
    if (const VehicleInstance* v = find_nearest_boardable(lara, nullptr)) { x = v->sim.x; z = v->sim.z; yaw = v->sim.yaw; }
    else if (city_car(lara, c)) { x = c.x; z = c.z; yaw = c.yaw; }
    else if (city::life_car(lx, ly, lz, 430.0f, h)) { x = h.x; z = h.z; yaw = h.yaw; }
    else return false;
    const float fx = std::sin(yaw), fz = std::cos(yaw), along = (std::max)(-650.f, (std::min)(650.f, (lx - x) * fx + (lz - z) * fz));
    x += fx * along;
    z += fz * along;
    return true;
}

bool act(uint8_t* lara) {
    if (!g_rt.ready || !lara || g_rt.ui.open || pop_recovery_pending()) return false;

    if (g_rt.phase == RidePhase::Driving) {
        VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
        if (!inst) return false;
        const float spd = std::fabs(inst->sim.speed);
        // Single E while FullFire OR double-tap E (<= 0.40s = 12 ticks) while moving >= 22 u/t -> bail out!
        if (inst->health.fire_stage == veh::FireStage::FullFire || (spd >= 22.0f && g_rt.action_tap_timer > 0)) {
            g_rt.action_tap_timer = 0;
            trigger_bail_out(lara);
            return true;
        }
        if (spd >= 22.0f) {
            g_rt.action_tap_timer = 12; // 0.40 s double-tap window
            g_rt.want_stop_exit = true;
            return true;
        }
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        const int exit_side=def?clear_exit(*inst,*def):0;
        if(!exit_side)return true;
        g_rt.phase = RidePhase::Exiting;
        g_rt.phase_ticks = 0;
        g_rt.enter_side = exit_side;
        return true;
    }

    if (g_rt.phase == RidePhase::Idle) {
        if (g_rt.legacy.bike_riding || g_rt.legacy.cycle_riding || bike_riding() ||
            (at<uint16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE))return false;
        if (g_rt.reboard_wait > 0) return true;     // the press that got her out, or one more in haste
        int side = 1;
        VehicleInstance* cand = find_nearest_boardable(lara, &side);
        if (!cand && (cand = take_city_car(lara)) != nullptr) {     // the very car she was offered, from wherever she stands
            const float dx = float(at<int32_t>(lara, tr1::ITEM_POS_X)) - cand->sim.x, dz = float(at<int32_t>(lara, tr1::ITEM_POS_Z)) - cand->sim.z;
            const float u = dx * std::cos(cand->sim.yaw) - dz * std::sin(cand->sim.yaw);
            const veh::VehicleDef* d = g_rt.defs.find(cand->def_id);
            side = d ? boarding::side_of({d->body.half_width, d->body.front, d->body.rear}, u) : u < 0.0f ? -1 : 1;
        }
        if (!cand) return false;
        const veh::VehicleDef* def = g_rt.defs.find(cand->def_id);
        if (!def) return false;

        auto& streetState=street::state();
        const int driver=streetState.ready ? street::occupant(cand->native_item) : -1;
        if (driver < 0 && !car_door_side_clear(*cand, *def, side) && car_door_side_clear(*cand, *def, -side)) side = -side;    // a wall there: by the other door
        const bool paired=motionkit::pairedEntry(cand->object_id,side,driver,
            handle_lead(g_rt.car_clips.find_clip(cand->def_id,CarRiderPhase::Enter,side))>0);
        const auto road=paired?doorway_road(*cand,*def):motionkit::RoadGrade{};
        if(!car_door_side_clear(*cand,*def,side) || (driver>=0 && !driver_path_clear(*cand,paired,road))){
            streetState.blocked=1;
            log("vehicles: no way to a door of %s, item %d",cand->def_id,cand->native_item);
            return true;
        }
        g_rt.exchange_side=0;
        g_rt.forced_exit=false;
        g_rt.displaced=paired?driver:-1;
        if(driver>=0){
            g_rt.road=road;
            if(road.valid){
                cand->sim.pitch=std::asin(-road.car.z.y);
                cand->sim.roll=std::atan2(road.car.x.y,road.car.y.y);
                cand->sim.lean=0;
                if(cfg_testing())log("pair: slope %.3f %.3f chassis %.3f %.3f",road.dx,road.dz,cand->sim.pitch,cand->sim.roll);
            }
            streetState.paired=paired;
            streetState.modernTransfer=streetState.occupied=true;
            streetState.passenger=driver;
            streetState.active=cand->native_item;
            streetState.transfer=0;
            g_rt.exchange_side=side;
            if(cfg_testing())log("vehicles: reserving driver %d in car %d",driver,cand->native_item);
        }else if(streetState.ready && street::fleet(cand->native_item)){
            streetState.parked[cand->native_item]=true;
        }

        cand->occupied_by_player = true;
        cand->sim.coasting_empty = false;
        cand->sim.speed = 0.0f;
        cand->sim.vx = 0.0f;
        cand->sim.vz = 0.0f;
        sync_instance_role_to_pop(*cand, true, false);
        g_rt.player_veh = cand->handle;
        g_rt.enter_side = side;
        g_rt.enter_start_x = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
        g_rt.enter_start_z = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
        g_rt.enter_start_yaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y));
        g_rt.approach_x = g_rt.enter_start_x;
        g_rt.approach_z = g_rt.enter_start_z;
        g_rt.approach_yaw = g_rt.enter_start_yaw;
        g_rt.walk_phase = 0.0f;
        g_rt.entry_match = {};
        g_rt.phase_ticks = 0;
        g_rt.theft_enter_ticks = 0;
        g_rt.drive_log_ticks = 0;
        g_rt.ride_seq_ticks = 0;
        g_rt.log_exit_done = false;
        g_rt.enter_blend_x = 0.0f;
        g_rt.enter_blend_z = 0.0f;
        g_rt.prev_lara_draw_calls = home_draw::cache().playerCalls.load(std::memory_order_acquire);
        if (uint8_t* info = tr1::lara_info()) {
            at<int16_t>(info, tr1::INFO_GUN_STATUS) = 1;
            std::memset(info + INFO_HEAD_Y, 0, 12);
        }

        const CarSeatRig rig = car_seat_rig(cand->object_id, def);
        const float cs = std::cos(cand->sim.yaw), sn = std::sin(cand->sim.yaw);
        float entry_lx = 0.0f, entry_lz = 0.0f;
        car_entry_target_local(*cand, rig, side, entry_lx, entry_lz);
        const float door_x = cand->sim.x + cs * entry_lx + sn * entry_lz;
        const float door_z = cand->sim.z - sn * entry_lx + cs * entry_lz;
        float door_yaw = cand->sim.yaw - static_cast<float>(side) * (kPi * 0.5f);
        while (door_yaw >  kPi) door_yaw -= 2.0f * kPi;
        while (door_yaw < -kPi) door_yaw += 2.0f * kPi;
        float dyaw = door_yaw - g_rt.enter_start_yaw;
        while (dyaw >  kPi) dyaw -= 2.0f * kPi;
        while (dyaw < -kPi) dyaw += 2.0f * kPi;
        const float door_dist = std::hypot(door_x - g_rt.enter_start_x, door_z - g_rt.enter_start_z);
        float start_lx = 0.0f, start_ly = 0.0f, start_lz = 0.0f;
        world_to_car_local(cand->sim.x, cand->sim.y, cand->sim.z,
                           cand->sim.yaw, cand->sim.pitch, cand->sim.roll + cand->sim.lean,
                           g_rt.enter_start_x, cand->sim.y, g_rt.enter_start_z,
                           start_lx, start_ly, start_lz);

        // Keep normal Lara camera throughout Approaching & Entering; switch to chase camera only once seated.
        g_rt.chase_cam_on = false;
        g_rt.cam_dist_cur=1536.f;
        g_rt.cam_recenter_blend = false;
        g_rt.has_last_drive_frame = false;
        set_vehicle_flag(false);
        // Round the car, never through it: past its nearer end when the door is on the far side.
        g_rt.corners = g_rt.corner_at = 0;
        g_rt.approach_limit = 16;
        if (driver < 0) {
            const boarding::Way way = boarding::way_round({def->body.half_width, def->body.front, def->body.rear}, start_lx, start_lz, side, entry_lx, entry_lz);
            std::memcpy(g_rt.corner, way.corner, sizeof way.corner);
            g_rt.corners = way.corners;
            g_rt.approach_limit = (std::max)(16, static_cast<int>(way.length / 55.0f) + 10 + 3 * g_rt.corners);
        }
        if (driver>=0 || g_rt.corners || door_dist > 95.0f || std::fabs(dyaw) > 0.40f) {
            g_rt.phase = RidePhase::Approaching;
        } else {
            g_rt.enter_blend_x = start_lx - entry_lx;
            g_rt.enter_blend_z = start_lz - entry_lz;
            if (cand->locked && driver<0) {
                bool glass_broken = false;
                for (int d = 0; d < def->door_count; ++d) {
                    if (def->doors[d].board_side == side) {
                        glass_broken = (cand->health.door_glass_hp[d] <= 0.0f);
                        break;
                    }
                }
                g_rt.phase = RidePhase::TheftWait;
                veh::theft_begin(g_rt.theft, cand->native_item, cand->owner_npc, *def,
                                 true, glass_broken, cand->sim.x, cand->sim.y, cand->sim.z, g_rt.events);
            } else {
                g_rt.phase = RidePhase::Entering;
            }
        }
        if (cfg_testing()) {
            log("vehicles: entering inst=%u def=%s item=%d side=%d locked=%d phase=%s dist=%.0f",
                cand->handle.id, cand->def_id, cand->native_item, side, cand->locked ? 1 : 0,
                ride_phase_name(g_rt.phase), door_dist);
        }
        return true;
    }
    return false;
}

bool blocks_npc(double x, double y, double z, double radius, double /*from_x*/, double /*from_z*/, bool /*ignore_driver*/) {
    if (!g_rt.ready) return false;
    for (int i = 0; i < g_rt.reg_owner.slot_count(); ++i) {
        const VehicleInstance* inst = g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended) continue;
        if (!inst->leased_carrier && inst->bay_index < 0 && !inst->occupied_by_player && !inst->wrecked_shell) continue;
        if (std::fabs(y - inst->sim.y) > 420.0) continue;
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        if (!def) continue;
        const double cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
        const double rx = x - inst->sim.x, rz = z - inst->sim.z;
        const double lx = rx * cs - rz * sn;
        const double lz = rx * sn + rz * cs;
        if (std::fabs(lx) < def->body.half_width + radius && lz > -(def->body.rear + radius) && lz < (def->body.front + radius))
            return true;
    }
    return false;
}

bool drain_events(veh::EventQueue& out) {
    out = g_rt.events;
    g_rt.events.clear();
    return out.count > 0;
}

bool theft_owner_hostile(int* out_owner_npc, int* out_vehicle_item) {
    if (g_rt.theft.phase != veh::TheftPhase::SmashWindow && g_rt.theft.phase != veh::TheftPhase::Hotwire) return false;
    if (g_rt.theft.owner_npc < 0) return false;
    if (out_owner_npc) *out_owner_npc = g_rt.theft.owner_npc;
    if (out_vehicle_item) *out_vehicle_item = g_rt.theft.vehicle_instance;
    return true;
}

void theft_owner_pull_out(uint8_t* lara) {
    if (g_rt.theft.phase == veh::TheftPhase::None || pop_recovery_pending()) return;
    veh::theft_abort(g_rt.theft);
    if (VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh)) {
        inst->occupied_by_player = false;
        sync_instance_role_to_pop(*inst, false, true);
        if (lara) {
            const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
            at<int32_t>(lara, tr1::ITEM_POS_X) = whole(inst->sim.x + cs * 720.0f);
            at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(inst->sim.y);
            at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(inst->sim.z - sn * 720.0f);
            stand_lara_clean(lara);
            update_lara_room(lara);
        }
        set_vehicle_camera(false, inst->sim.yaw);
    } else {
        set_vehicle_flag(false);
    }
    g_rt.player_veh = VehicleHandle{};
    g_rt.phase = RidePhase::Idle;
    g_rt.theft_enter_ticks = 0;
    log("vehicles: owner pulled Lara out of car before hot-wire finished");
}

bool publish_weather_fleet(weather::Fleet& out_fleet) {
    if (!g_rt.ready) return false;
    out_fleet = weather::Fleet{};
    out_fleet.boarded_item = active_item();
    if (out_fleet.boarded_item < 0 && g_rt.legacy.bike_riding) out_fleet.boarded_item = g_rt.legacy.bike_item;
    if (out_fleet.boarded_item < 0 && g_rt.legacy.cycle_riding) out_fleet.boarded_item = g_rt.legacy.cycle_item;

    for (int i = -1; i < g_rt.reg_owner.slot_count() && out_fleet.count < weather::capacity; ++i) {      // hers first: there is room for few
        const VehicleInstance* inst = i < 0 ? g_rt.reg_owner.find(g_rt.player_veh) : g_rt.reg_owner.slot(i);
        if (!inst || !inst->active || inst->suspended || inst->wrecked_shell || (i >= 0 && inst->handle == g_rt.player_veh)) continue;
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        if (!def) continue;

        weather::Car& c = out_fleet.car[out_fleet.count++];
        c.x = inst->sim.x;
        c.y = inst->sim.y - 308.0f;
        c.z = inst->sim.z;
        c.brake = inst->braking ? 1.0f : 0.0f;
        c.dx = std::sin(inst->sim.yaw);
        c.dz = std::cos(inst->sim.yaw);
        c.halfTrack = (def->wheel_count >= 2 && def->archetype != veh::Archetype::TwoWheel && def->archetype != veh::Archetype::Pedal)
                          ? std::fabs(def->wheels[0].pos.x)
                          : (def->body.half_width * 0.72f);
        c.length = def->body.front;
        c.rear = def->body.rear;
        // Its lamps where the model has them ([light] of its file), on a slope and in a lean as well.
        float pitch = inst->sim.pitch, roll = inst->sim.roll + inst->sim.lean;
        if (def->archetype == veh::Archetype::TwoWheel && inst->native_item >= 0 && items_base()) {
            uint8_t* const it = items_base() + static_cast<size_t>(inst->native_item) * tr1::ITEM_STRIDE;
            pitch = ang_rad(at<int16_t>(it, tr1::ITEM_ROT_X)); roll = ang_rad(at<int16_t>(it, ITEM_ROT_Z));
        }
        for (int end = 0; end < 2; ++end) {
            float mid[3] = {}, lo = 1e9f, hi = -1e9f;
            int n = 0;
            for (int k = 0; k < def->light_count && k < 6; ++k) {
                if (def->lights[k].kind != (end ? veh::LightKind::Taillight : veh::LightKind::Headlight)) continue;
                const auto& p = def->lights[k].pos;
                float x = 0, y = 0, z = 0;
                car_local_to_world(0, 0, 0, 0, pitch, roll, p.x, p.y, p.z, x, y, z);
                mid[0] += x; mid[1] += y; mid[2] += z; ++n;
                lo = (std::min)(lo, x); hi = (std::max)(hi, x);
            }
            if (!n) continue;
            const float place[4] = {mid[1] / n + 308.0f, (hi - lo) * 0.5f, std::fabs(mid[2] / n), mid[0] / n};
            std::copy(place, place + 4, c.lamp[end]);
        }
        c.lamp_mask = (g_rt.light_mode == HeadlightMode::Off && inst->handle == g_rt.player_veh)
                          ? static_cast<uint8_t>(inst->fx.lamp_mask & 0x0Cu) // headlights off, tails intact
                          : inst->fx.lamp_mask;
        if (!inst->occupied_by_player && (inst->bay_index >= 0 || inst->city_thing >= 0) && (std::strcmp(inst->def_id, kTourer) || !g_tourer_lamps.load(std::memory_order_relaxed)))
            c.lamp_mask = 0;                                    // nobody leaves them on in the garage
        c.high_beam = inst->high_beam ? 1u : 0u;
        c.hazard = (inst->hazard_on || inst->alarm_active) ? 1u : 0u;
        c.wheel_count = (def->archetype == veh::Archetype::TwoWheel || def->archetype == veh::Archetype::Pedal) ? 2u : 4u;
        uint8_t gmask = 0;
        for (int w = 0; w < 4; ++w) if (inst->sim.wheel_ground[w]) gmask |= static_cast<uint8_t>(1u << w);
        c.grounded_mask = gmask;
        c.item_idx = static_cast<int16_t>(inst->native_item);
    }

    // Update legacy bike/cycle live pose when ridden through legacy handlers
    if (g_rt.legacy.bike_riding && out_fleet.count < weather::capacity) {
        for (int i = 0; i < out_fleet.count; ++i) {
            if (out_fleet.car[i].item_idx == g_rt.legacy.bike_item) {
                out_fleet.car[i].x = g_rt.legacy.bike_x;
                out_fleet.car[i].y = g_rt.legacy.bike_y - 308.0f;
                out_fleet.car[i].z = g_rt.legacy.bike_z;
                out_fleet.car[i].dx = std::sin(g_rt.legacy.bike_yaw);
                out_fleet.car[i].dz = std::cos(g_rt.legacy.bike_yaw);
                out_fleet.car[i].wheel_count = 2;
                out_fleet.car[i].grounded_mask = g_rt.legacy.bike_ground ? 0x03u : 0x00u;
                break;
            }
        }
    }
    if (g_rt.legacy.cycle_riding && out_fleet.count < weather::capacity) {
        for (int i = 0; i < out_fleet.count; ++i) {
            if (out_fleet.car[i].item_idx == g_rt.legacy.cycle_item) {
                out_fleet.car[i].x = g_rt.legacy.cycle_x;
                out_fleet.car[i].y = g_rt.legacy.cycle_y - 308.0f;
                out_fleet.car[i].z = g_rt.legacy.cycle_z;
                out_fleet.car[i].dx = std::sin(g_rt.legacy.cycle_yaw);
                out_fleet.car[i].dz = std::cos(g_rt.legacy.cycle_yaw);
                out_fleet.car[i].wheel_count = 2;
                out_fleet.car[i].lamp_mask = 0; // bicycle has no powered beams
                out_fleet.car[i].grounded_mask = g_rt.legacy.cycle_ground ? 0x03u : 0x00u;
                break;
            }
        }
    }

    weather::channel().publish(out_fleet);
    return true;
}

void notify_traffic_pose(int item, int object_id, float x, float y, float z, float yaw, int room, bool parked) {
    if (pop_recovery_pending()) return;
    VehicleInstance* inst = g_rt.reg_owner.find_by_item(item);
    if (!inst || inst->leased_carrier || inst->occupied_by_player || inst->sim.coasting_empty || inst->wrecked_shell)
        return;
    if (object_id > 0 && inst->object_id > 0 && object_id != inst->object_id) return;
    inst->prev_x = inst->sim.x; inst->prev_y = inst->sim.y; inst->prev_z = inst->sim.z; inst->prev_yaw = inst->sim.yaw;
    const float dx = x - inst->sim.x;
    const float dy = y - inst->sim.y;
    const float dz = z - inst->sim.z;
    // A rebind or a change of circuit is a discontinuity, never a
    // high-speed drive across the borough. Reset the interpolation origin.
    const bool reset = parked || std::fabs(dx)>420 || std::fabs(dz)>420;
    if(reset) {
        inst->prev_x=x; inst->prev_y=y; inst->prev_z=z; inst->prev_yaw=yaw;
    }
    const float moved = reset ? 0.f : std::hypot(dx, dz);
    inst->sim.x = x; inst->sim.y = y; inst->sim.z = z; inst->sim.yaw = yaw;
    inst->sim.vx = reset?0:dx; inst->sim.vy = reset?0:dy; inst->sim.vz = reset?0:dz;
    inst->sim.speed = moved;
    inst->room = room;
    if (const veh::VehicleDef* def = g_rt.defs.find(inst->def_id)) {
        for (int w = 0; w < def->wheel_count; ++w) {
            inst->prev_wheel_spin[w] = inst->sim.wheel_spin[w];
            if (def->wheels[w].radius > 10.0f) inst->sim.wheel_spin[w] += moved / def->wheels[w].radius;
        }
    }
    sync_instance_pose_to_pop(*inst);
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord && !g_rt.pop_coord->needs_recovery() &&
        inst->role == CarrierRole::TrafficPatrol) {
        const scale::EntityId eid =
            scale::population_manager().find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
        if (const scale::WorldActor* a = (eid != scale::INVALID_ID)
                ? scale::population_manager().find_actor(eid) : nullptr) {
            const scale::VehicleRoleKind want = parked
                ? scale::VehicleRoleKind::ParkedCommon : scale::VehicleRoleKind::Traffic;
            if (a->vehicle_role != want) {
                (void)g_rt.pop_coord->set_vehicle_role_coordinated(inst->handle, want);
            }
        }
    }
#else
    (void)parked;
#endif
}

static void sync_legacy_vehicle_state(bool riding, int item, float x, float y, float z, float yaw, float speed,
                                      LegacyNativePoseSnap& native_snap) {
    if (pop_recovery_pending()) return;
    VehicleInstance* inst = g_rt.reg_owner.find_by_item(item);
    if (!inst || !inst->active || inst->suspended) return;
    const bool was_riding = inst->occupied_by_player;
    // Only pull pose from legacy bike/cycle handlers while actively ridden (or on the
    // dismount transition from riding -> parked), avoiding uninitialized parked poses.
    if (!riding && !was_riding) {
        native_snap = LegacyNativePoseSnap{};
        return;
    }
    const float prev_y = inst->sim.y;
    inst->prev_x = inst->sim.x;
    inst->prev_y = prev_y;
    inst->prev_z = inst->sim.z;
    inst->prev_yaw = inst->sim.yaw;
    inst->sim.x = x;
    inst->sim.y = y;
    inst->sim.z = z;
    inst->sim.yaw = yaw;
    inst->sim.speed = speed;
    inst->sim.vx = riding ? (std::sin(yaw) * speed) : 0.0f;
    inst->sim.vy = (riding && was_riding) ? (y - prev_y) : 0.0f;
    inst->sim.vz = riding ? (std::cos(yaw) * speed) : 0.0f;
    inst->occupied_by_player = riding;
    if (riding) {
        snapshot_legacy_native_pose_seh(item, native_snap);
        if (native_snap.valid && valid_room_index(native_snap.room)) inst->room = native_snap.room;
    } else {
        native_snap = LegacyNativePoseSnap{};
    }
    sync_instance_pose_to_pop(*inst);
    if (was_riding != riding) {
        sync_instance_role_to_pop(*inst, riding, false);
    }
}

void set_legacy_bike_state(bool riding, int item, float x, float y, float z, float yaw, float speed, bool grounded) {
    if (pop_recovery_pending()) return;
    g_rt.legacy.bike_riding = riding;
    g_rt.legacy.bike_item = item;
    g_rt.legacy.bike_x = x; g_rt.legacy.bike_y = y; g_rt.legacy.bike_z = z;
    g_rt.legacy.bike_yaw = yaw; g_rt.legacy.bike_speed = speed; g_rt.legacy.bike_ground = grounded;
    sync_legacy_vehicle_state(riding, item, x, y, z, yaw, speed, g_rt.legacy_bike_native);
}

void set_legacy_cycle_state(bool riding, int item, float x, float y, float z, float yaw, float speed, bool grounded) {
    if (pop_recovery_pending()) return;
    g_rt.legacy.cycle_riding = riding;
    g_rt.legacy.cycle_item = item;
    g_rt.legacy.cycle_x = x; g_rt.legacy.cycle_y = y; g_rt.legacy.cycle_z = z;
    g_rt.legacy.cycle_yaw = yaw; g_rt.legacy.cycle_speed = speed; g_rt.legacy.cycle_ground = grounded;
    sync_legacy_vehicle_state(riding, item, x, y, z, yaw, speed, g_rt.legacy_cycle_native);
}

// ---------------------------------------------------------------------------
// Temporary carriers are separate from the player's garage and never
// replace its ownership records. Both the test channel and the road menu
// go through the same population coordinator.
VehicleHandle temporary_car(const char* id,float x,float y,float z,int room,float yaw) {
    uint8_t* lara = tr1::lara_item();
    float lx = 0.0f, ly = 0.0f, lz = 0.0f;
    float ex = 0.0f, ey = 0.0f, ez = 0.0f;
    float cfx = 0.0f, cfz = 1.0f;
    read_camera_eye_and_forward(lara, lx, ly, lz, ex, ey, ez, cfx, cfz);
    VehicleHandle h{};
#if TRMOD_ENABLE_POPULATION_BRIDGE
    if (g_rt.pop_active && g_rt.pop_coord) {
        auto view = carriers_view(lara);
        // From Kingsmere nothing of Home's traffic is in sight, whichever way she looks: it is all south of the ridge.
        // Nor from the A37 beyond the first bends: it lies more than a hundred blocks behind.
        if (z > 260 * 1024.0f) { view.forward_x = 0.0f; view.forward_z = 1.0f; }
        h = g_rt.pop_coord->acquire_carrier_coordinated(
            view, id, CarrierRole::DataOnlyTest, -1, "",
            scale::world_pos_from_float(x, y, z),
            yaw, room,
            scale::VehicleRoleKind::OwnedOrOneOff, &g_rt.garage,
            &street_carrier_occupied, nullptr);
    } else
#endif
    {
        h = g_rt.reg_owner.acquire_carrier(id, CarrierRole::DataOnlyTest, -1, "",
                                           lx, lz, cfx, cfz,
                                           x, y, z,
                                           yaw, room, &g_rt.garage,
                                           &street_carrier_occupied);
    }
    return h;
}

bool drive_checkpoint(uint8_t* lara,const roads::Point& p,bool two_wheels) {
    if (!lara || !g_rt.ready || g_rt.level!=0 || !is_active_tr1_gameplay() ||
        g_rt.ui.open || g_rt.pop_disabled_for_level || pop_recovery_pending() ||
        !valid_room_index(p.room) || g_rt.want_stop_exit || street::state().modernTransfer)
        return false;
    const bool idle=g_rt.phase==RidePhase::Idle;
    if (!idle && (two_wheels || g_rt.phase!=RidePhase::Driving)) return false;
    VehicleInstance* car=two_wheels ? nullptr : g_rt.reg_owner.find(idle ? loaner : g_rt.player_veh);
    if (!idle && !car) return false;
    if (idle && car && (!car->leased_carrier || car->bay_index>=0 || car->occupied_by_player ||
                        car->wrecked_shell || car->health.fire_stage!=veh::FireStage::Clean)) car=nullptr;
    const auto* def=g_rt.defs.find(car ? car->def_id : "wendover");
    if (!def) return false;
    const float x=float(p.x),y=float(p.y),z=float(p.z),yaw=p.yaw*kPi/180.f;
    // A moving vehicle may occupy the destination between menu and resume.
    for (int i=0;i<g_rt.reg_owner.slot_count();++i) {
        const auto* other=g_rt.reg_owner.slot(i);
        if (!other || other==car || !other->active || other->suspended || std::fabs(y-other->sim.y)>700) continue;
        if (two_wheels && ((g_rt.legacy.bike_riding && other->native_item == g_rt.legacy.bike_item) ||
                           (g_rt.legacy.cycle_riding && other->native_item == g_rt.legacy.cycle_item))) continue;
        if (std::hypot(x-other->sim.x,z-other->sim.z)<2400.f) return false;
    }
    if (two_wheels) return true;
    Tr1VehicleWorld world(int16_t(p.room),x,y,z,car ? car->handle : VehicleHandle{},
                          car ? car->native_item : -1,def->body.half_width,def->body.front);
    veh::SimState placed{};
    veh::place(placed,world,*def,x,y,z,yaw);
    if (std::fabs(placed.y-y)>300) return false;
    if (!car) {
        loaner=temporary_car("wendover",x,y,z,p.room,yaw);
        car=g_rt.reg_owner.find(loaner);
        if (!car) return false;
    }
    set_down(*car,placed,int16_t(p.room),road_surface(p.room,x,z,veh::Surface::Asphalt),!idle);
    if (idle) {
        car->occupied_by_player=true;
        car->locked=false;
        g_rt.player_veh=car->handle;
        g_rt.enter_side=1;
        g_rt.exchange_side=0;
        g_rt.displaced=-1;
        g_rt.forced_exit=false;
        g_rt.phase=RidePhase::Driving;
        g_rt.log_exit_done=false;
        g_rt.prev_lara_draw_calls=home_draw::cache().playerCalls.load(std::memory_order_acquire);
        auto* info=tr1::lara_info();
        at<int16_t>(info,tr1::INFO_GUN_STATUS)=1;
        std::memset(info+INFO_HEAD_Y,0,12);
    }
    g_rt.phase_ticks=g_rt.drive_log_ticks=g_rt.ride_seq_ticks=0;
    g_rt.has_last_drive_frame=false;
    sync_carrier_to_native(*car);
    sync_instance_role_to_pop(*car,true,false);
    sync_instance_pose_to_pop(*car);
    set_active_in_level(true);
    set_vehicle_camera(true,yaw);
    g_rt.cam_dist_cur=def->body.camera_dist;
    g_rt.cam_recenter_blend=false;
    g_rt.mouse_yaw=0;
    g_rt.mouse_still=0;
    log("road: inst=%u def=%s",car->handle.id,car->def_id);
    return true;
}

// "veh city bus_single": one of Kingsmere's kinds that stands nowhere in the town, put beside her, its driver's door at
// her hand. The hour and the streets do not bring every kind past when a test wants it.
bool test_city_car(const char* kind, bool there = false, float u = 0.0f, float v = 0.0f) {
    static std::vector<int> used;
    uint8_t* const lara = tr1::lara_item();
    char id[32];
    std::snprintf(id, sizeof id, "km_%s", kind);
    const veh::VehicleDef* const def = g_rt.defs.find(id);
    city::CarSize size;
    if (!lara || !def || !city::car_size(kind, size)) { log("veh: no kind %s", kind); return false; }
    const int thing = city::spare_car(size.number, used);
    if (thing < 0 || !city::car_take(thing)) { log("veh: no spare %s", kind); return false; }
    used.push_back(thing);
    const float yaw = ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y)), cs = std::cos(yaw), sn = std::sin(yaw);
    const float right = there ? u : def->body.half_width + 260.0f, ahead = there ? v : car_seat_rig(def->object_id, def).entry_z;
    const float x = at<int32_t>(lara, tr1::ITEM_POS_X) - cs * right - sn * ahead, z = at<int32_t>(lara, tr1::ITEM_POS_Z) + sn * right - cs * ahead;
    city::dye(static_cast<unsigned>(thing), 0xFFD8D8D0u, 5);
    city::car_park(thing, x, static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)), z, yaw, 0.0f, 0.0f);
    log("veh: %s %d stands beside her", id, thing);
    return true;
}

// "veh hail bus_single": she stands at the driver's door of one that waits somewhere in the traffic.
bool test_city_hail(const char* kind) {
    uint8_t* const lara = tr1::lara_item();
    city::Hail h;
    char id[32];
    std::snprintf(id, sizeof id, "km_%s", kind);
    const veh::VehicleDef* const def = g_rt.defs.find(id);
    if (!lara || !def || !city::life_find(kind, h)) { log("veh: no %s waits anywhere", kind); return false; }
    const float cs = std::cos(h.yaw), sn = std::sin(h.yaw), right = def->body.half_width + 260.0f, ahead = car_seat_rig(def->object_id, def).entry_z;
    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(h.x + cs * right + sn * ahead);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(h.y);
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(h.z - sn * right + cs * ahead);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(h.yaw);
    update_lara_room(lara);
    log("veh: a %s waits at %.1f %.1f", kind, h.x / 1024.0f, h.z / 1024.0f);
    return true;
}

// "veh mount saloon": she drops onto the roof of one that waits in the traffic; it drives on with her.
bool test_city_mount(const char* kind) {
    uint8_t* const lara = tr1::lara_item();
    city::Hail h;
    city::CarPose p;
    if (!lara || !city::life_find(kind, h) || !city::life_pose(h.slot, p)) { log("veh: no %s waits anywhere", kind); return false; }
    const auto top = city::car_top(p, p.p[0], p.p[2]);
    at<int32_t>(lara, tr1::ITEM_POS_X) = whole(p.p[0] + city::kX * 1024.0f);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(2560.0f - top.top - 120.0f);
    at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(p.p[2] + city::kZ * 1024.0f);
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(h.yaw);
    update_lara_room(lara);
    log("veh: over a %s in the traffic, its roof %.0f up", kind, top.top - p.p[1]);
    return top.on;
}

// "veh blow front 8": the car beside her as if something had hit it there at so many metres a second.
bool test_city_blow(const char* where, float speed) {
    uint8_t* const lara = tr1::lara_item();
    city::Parked c;
    if (!lara || !city::car_near(static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)), static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                                 static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)), 2500.0f, c)) return false;
    const float cs = std::cos(c.yaw), sn = std::sin(c.yaw), x = *where == 'l' ? -400.0f : *where == 'r' ? 400.0f : 120.0f,
                z = *where == 'f' ? 1200.0f : *where == 'b' ? -1200.0f : 100.0f;
    const float hit[3] = {c.x + cs * x + sn * z - city::kX * 1024.0f, 2560.0f - c.y + 260.0f, c.z - sn * x + cs * z - city::kZ * 1024.0f};
    city::car_struck(c.thing, hit, nullptr, speed);
    log("veh: a blow of %.1f to the %s of %s", speed, where, c.kind);
    return true;
}

// Vehicle test channel (only when cfg_testing()).
// ---------------------------------------------------------------------------
bool testctl_command(const char* args) {
    if (args && !strncmp(args, "garage ", 7)) {                      // veh garage open | up | down | do | shut
        const char* const what = args + 7;
        if (!strcmp(what, "open")) g_garage_open = true;
        else for (const auto& q : {std::pair<const char*, keys::Key>{"up", keys::Up}, {"down", keys::Down}, {"do", keys::Enter}, {"shut", keys::Back}}) if (!strcmp(what, q.first)) g_garage_test |= 1u << q.second;
        return true;
    }
    if (!cfg_testing()) return false;
    if (args && sscanf_s(args, "horn %d", &g_test_horn) == 1) return true;       // veh horn 20: held for so many ticks
    int stop=0;
    if (args && sscanf_s(args,"road %d",&stop)==1 && stop>0) return roads::request(stop-1);
    char kind[24] = {};
    float speed = 0.0f, up = 0.0f;
    if (args && sscanf_s(args, "shoot %f %f", &speed, &up) == 2 && tr1::lara_item()) {     // a shot from where she stands, degrees from ahead of her and up
        const uint8_t* const lara = tr1::lara_item();
        const LosVec from{*reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_X), *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Y) - tr1::GUN_HEIGHT,
                          *reinterpret_cast<const int32_t*>(lara + tr1::ITEM_POS_Z), 0, 0};
        const float yaw = ang_rad(*reinterpret_cast<const int16_t*>(lara + tr1::ITEM_ROT_Y)) + speed * kPi / 180.0f, pitch = up * kPi / 180.0f;
        city_shot(from, std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch), 16384.0f, 1);
        return true;
    }
    if (args && sscanf_s(args, "blow %23s %f", kind, static_cast<unsigned>(sizeof(kind)), &speed) == 2) return g_rt.ready && test_city_blow(kind, speed);
    if (args && sscanf_s(args, "hail %23s", kind, static_cast<unsigned>(sizeof(kind))) == 1) return g_rt.ready && test_city_hail(kind);
    if (args && sscanf_s(args, "mount %23s", kind, static_cast<unsigned>(sizeof(kind))) == 1) return g_rt.ready && test_city_mount(kind);
    // "veh city hatch80": she stands at its driver's door; "veh city hatch80 -600 300": there, seen from its middle, right and ahead
    if (args && sscanf_s(args, "city %23s %f %f", kind, static_cast<unsigned>(sizeof(kind)), &speed, &up) == 3) return g_rt.ready && test_city_car(kind, true, speed, up);
    if (args && sscanf_s(args, "city %23s", kind, static_cast<unsigned>(sizeof(kind))) == 1) return g_rt.ready && test_city_car(kind);
    VehCmd cmd{};
    if (!parse_veh_command(args, cmd)) {
        log("veh: invalid command '%s'", args ? args : "");
        return false;
    }
    if (cmd.kind == VehCmdKind::Pop) {
        log_population_status();
        return true;
    }
    if (!g_rt.ready) return false;

    auto find_by_id = [&](int id) -> VehicleInstance* {
        return (id > 0) ? g_rt.reg_owner.find_by_id(static_cast<uint32_t>(id)) : id == 0 ? g_rt.reg_owner.find(g_rt.player_veh) : nullptr;     // 0: the one she drives
    };

    switch (cmd.kind) {
    case VehCmdKind::Spawn: {
        if (pop_recovery_pending()) {
            log("veh: spawn refused (population recovery pending)");
            return false;
        }
        if (!valid_room_index(cmd.room)) {
            log("veh: spawn refused (invalid room=%d)", cmd.room);
            return false;
        }
        const VehicleHandle h=temporary_car(cmd.def_id,cmd.x_blk*1024.f,cmd.y_u,cmd.z_blk*1024.f,
                                            cmd.room,cmd.yaw_deg*kPi/180.f);
        if (VehicleInstance* inst = g_rt.reg_owner.find(h)) {
            if (inst->locked && inst->owner_npc < 0) {
                inst->owner_npc = find_nearest_owner_npc(inst->sim.x, inst->sim.y, inst->sim.z);
            }
            inst->last_surface = road_surface(inst->room, inst->sim.x, inst->sim.z, veh::Surface::Asphalt);
            sync_carrier_to_native(*inst);
            set_active_in_level(true);
            log("veh: spawned inst=%u item=%d def=%s locked=%d owner=%d",
                inst->handle.id, inst->native_item, inst->def_id, inst->locked ? 1 : 0, inst->owner_npc);
            return true;
        }
        log("veh: spawn failed for def=%s", cmd.def_id);
        return false;
    }
    case VehCmdKind::Despawn: {
        if (pop_recovery_pending()) {
            log("veh: despawn refused (population recovery pending)");
            return false;
        }
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        if (!inst || !inst->leased_carrier) {
            log("veh: despawn refused inst=%d (not a leased carrier)", cmd.inst_id);
            return false;
        }
        if (g_rt.player_veh.valid() && g_rt.player_veh == inst->handle) {
            log("veh: despawn refused inst=%d (player inside)", cmd.inst_id);
            return false;
        }
        const VehicleHandle orig_handle = inst->handle;
        const int native_item = inst->native_item;
        const int bay_idx = inst->bay_index;
        const uint32_t hid = orig_handle.id;
        bool ok = false;
        if (bay_idx >= 0) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
            ok = (g_rt.pop_active && g_rt.pop_coord)
                 ? g_rt.pop_coord->release_bay_binding_coordinated(bay_idx, g_rt.garage, true)
                 : g_rt.reg_owner.release_bay_binding(bay_idx, g_rt.garage, true);
#else
            ok = g_rt.reg_owner.release_bay_binding(bay_idx, g_rt.garage, true);
#endif
            if (!ok) {
                log("veh: despawn bay release failed inst=%u", hid);
                return false;
            }
        } else {
#if TRMOD_ENABLE_POPULATION_BRIDGE
            ok = (g_rt.pop_active && g_rt.pop_coord)
                 ? g_rt.pop_coord->release_carrier_coordinated(orig_handle, &g_rt.garage)
                 : g_rt.reg_owner.release_carrier(orig_handle, &g_rt.garage);
#else
            ok = g_rt.reg_owner.release_carrier(orig_handle, &g_rt.garage);
#endif
            if (!ok) {
                log("veh: despawn carrier release failed inst=%u", hid);
                return false;
            }
        }
        // Only restore patrol native item when the leased carrier was confirmed returned; if
        // bay release fell back to a live RareSpawn loan, keep that surviving loan synchronized!
        if (VehicleInstance* surviving = g_rt.reg_owner.find(orig_handle)) {
            sync_carrier_to_native(*surviving);
            sync_instance_pose_to_pop(*surviving);
            log("veh: bay unbound but carrier loan survived inst=%u item=%d", hid, native_item);
            return false;
        }
        if (!g_rt.reg_owner.is_leased_carrier(native_item)) {
            restore_carrier_native(native_item);
        }
        log("veh: despawned inst=%u item=%d", hid, native_item);
        return true;
    }
    case VehCmdKind::Cash: {
        if (pop_recovery_pending()) {
            log("veh: cash refused (population recovery pending)");
            return false;
        }
        if (!test_garage_override()) {
            log("veh: cash refused (no [vehicles] test_garage_file configured)");
            return false;
        }
        if(cmd.pence<0 || cmd.pence>account::MaxPence)return false;
        auto b=account::store().book;b.pence=cmd.pence;
        if(!account::store().commit(std::move(b)))return false;
        account::changed();
        g_rt.garage.pence = cmd.pence;
        log("veh: cash set to %d pence", g_rt.garage.pence);
        return true;
    }
    case VehCmdKind::Damage: {
        if (pop_recovery_pending()) {
            log("veh: damage refused (population recovery pending)");
            return false;
        }
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        if (!inst || !def) { log("veh: damage: unknown inst=%d", cmd.inst_id); return false; }
        veh::DamageEvents ev{};
        bool dmg_ok = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord) {
            dmg_ok = g_rt.pop_coord->apply_direct_part_damage_coordinated(inst->handle, *def, cmd.part_id, cmd.amount, ev);
        } else
#endif
        {
            dmg_ok = g_rt.reg_owner.apply_direct_part_damage(inst->handle, *def, cmd.part_id, cmd.amount, ev);
        }
        if (!dmg_ok) {
            log("veh: damage: unknown part '%s' on inst=%d", cmd.part_id, cmd.inst_id);
            return false;
        }
        handle_damage_events(*inst, *def, ev);
        sync_native_item_mesh_bits_seh(*inst);
        if (inst->bay_index >= 0) {
            veh::garage_sync_deployed_gen(g_rt.garage, inst->bay_index, inst->bay_gen, *def, inst->health,
                                          inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.yaw, inst->room,
                                          veh::garage_bay_at(inst->sim.x, inst->sim.z, inst->room) < 0);
            if (!save_garage()) log("veh: save_garage failed after damage");
        }
        log("veh: damaged inst=%d part=%s amt=%.1f", cmd.inst_id, cmd.part_id, cmd.amount);
        return true;
    }
    case VehCmdKind::Burn: {
        if (pop_recovery_pending()) {
            log("veh: burn refused (population recovery pending)");
            return false;
        }
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        if (!inst || !def || !def->caps.can_burn) { log("veh: burn refused inst=%d", cmd.inst_id); return false; }
        inst->health.engine_hp = 0.0f;
        inst->health.fire_stage = veh::FireStage::FullFire;
        inst->health.burn_timer = def->damage.burn_sec;
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord) {
            const scale::EntityId eid =
                scale::population_manager().find_entity_by_external_handle(inst->handle.id, inst->handle.gen);
            if (eid != scale::INVALID_ID) {
                (void)scale::population_manager().add_pin_flags(eid, scale::PIN_VEHICLE_HAZARD);
                scale::population_manager().publish_snapshot_now();
            }
        }
#endif
        veh_audio::push_cue_3d(veh::SoundCue::FireRoar, 1.0f,
                               inst->sim.x / 1024.0f, inst->sim.y / 1024.0f, inst->sim.z / 1024.0f);
        log("veh: burn triggered inst=%d (burn_sec=%.1f)", cmd.inst_id, def->damage.burn_sec);
        return true;
    }
    case VehCmdKind::AimShot: {
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        uint8_t* lara = tr1::lara_item();
        if (!inst || !def || !lara) return false;
        veh::Vec3 lpos{};
        if (!find_part_local_center(*def, cmd.part_id, lpos)) lpos = def->damage.engine_pos;
        const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
        const float wx = inst->sim.x + lpos.x * cs + lpos.z * sn;
        const float wy = inst->sim.y + lpos.y;
        const float wz = inst->sim.z - lpos.x * sn + lpos.z * cs;
        const float lx = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X));
        const float ly = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y) - tr1::GUN_HEIGHT);
        const float lz = static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z));
        const float dx = wx - lx, dy = wy - ly, dz = wz - lz;
        const float horiz = (std::max)(1.0f, std::hypot(dx, dz));
        int16_t angles[2] = {ang_units(std::atan2(dx, dz)), ang_units(std::atan2(-dy, horiz))};
        at<int16_t>(lara, tr1::ITEM_ROT_Y) = angles[0];
        using FireFn = int(__fastcall*)(int, uint8_t*, uint8_t*, int16_t*);
        reinterpret_cast<FireFn>(g_base + tr1::RVA_FIRE_WEAPON)(1, nullptr, lara, angles);
        log("veh: aim_shot inst=%d part=%s", cmd.inst_id, cmd.part_id);
        return true;
    }
    case VehCmdKind::Drive: {
        if (pop_recovery_pending()) return false;
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        if (!inst) return false;
        inst->route_active = false;
        inst->script_count = 0;
        inst->script_at = 0;
        inst->script_tick = 0;
        inst->script_active = false;
        const char* p = cmd.script;
        while (*p && inst->script_count < VehicleInstance::kMaxScriptSteps) {
            while (*p == ' ' || *p == '\t') ++p;
            if (!*p) break;
            DriveScriptStep s{};
            int n = 0;
            while (*p && *p != ' ' && *p != '\t' && (*p < '0' || *p > '9')) {
                if (n < 7) s.held[n++] = *p;
                ++p;
            }
            s.ticks = std::atoi(p);
            while (*p && *p != ' ' && *p != '\t') ++p;
            if (s.ticks > 0) inst->script_steps[inst->script_count++] = s;
        }
        inst->script_active = (inst->script_count > 0);
        log("veh: drive inst=%d (%d steps)", cmd.inst_id, inst->script_count);
        return true;
    }
    case VehCmdKind::Route: {
        if (pop_recovery_pending()) return false;
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        if (!inst || cmd.route_count <= 0) return false;
        inst->script_active = false;
        inst->route_count = cmd.route_count;
        inst->route_at = 0;
        inst->route_ticks = 0;
        inst->route_max_speed = cmd.max_speed;
        inst->route_seg_x0 = inst->sim.x;
        inst->route_seg_z0 = inst->sim.z;
        for (int i = 0; i < cmd.route_count; ++i) {
            inst->route_x[i] = cmd.route_x[i] * 1024.0f;
            inst->route_z[i] = cmd.route_z[i] * 1024.0f;
        }
        inst->route_active = true;
        log("veh: route_start inst=%u wps=%d max_spd=%.1f from=%.2f,%.1f,%.2f room=%d",
            inst->handle.id, inst->route_count, inst->route_max_speed,
            inst->sim.x / 1024.0f, inst->sim.y, inst->sim.z / 1024.0f, inst->room);
        return true;
    }
    case VehCmdKind::Bail: {
        if (pop_recovery_pending()) return false;
        if (g_rt.phase == RidePhase::Driving) {
            trigger_bail_out(tr1::lara_item());
            return true;
        }
        return false;
    }
    case VehCmdKind::Exit: {
        if (pop_recovery_pending()) return false;
        if (g_rt.phase == RidePhase::Idle) {
            log("veh: exit (already Idle)");
            return true;
        }
        if (g_rt.phase == RidePhase::Exiting) return true;
        VehicleInstance* inst = g_rt.reg_owner.find(g_rt.player_veh);
        const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
        if (!inst || !def) {
            log("veh: exit refused (phase=%s)", ride_phase_name(g_rt.phase));
            return false;
        }
        // Always stop any active route or drive script so scripted gas never fights braking/exit.
        inst->route_active = false;
        inst->script_active = false;
        if (g_rt.phase == RidePhase::Approaching || g_rt.phase == RidePhase::TheftWait ||
            g_rt.phase == RidePhase::Entering) {
            const char* from_name = ride_phase_name(g_rt.phase);
            cancel_exchange();
            if (g_rt.phase == RidePhase::TheftWait) veh::theft_abort(g_rt.theft);
            for (int d = 0; d < def->door_count; ++d) inst->door_open[d] = 0.0f;
            if (uint8_t* lara = tr1::lara_item()) {
                const CarSeatRig rig = car_seat_rig(inst->object_id, def);
                const float cs = std::cos(inst->sim.yaw), sn = std::sin(inst->sim.yaw);
                float exit_lx = 0.0f, exit_lz = 0.0f;
                car_exit_target_local(*inst, rig, g_rt.enter_side, exit_lx, exit_lz);
                float exit_y = inst->sim.y;
                car_door_side_clear(*inst, *def, g_rt.enter_side, &exit_y);
                at<int32_t>(lara, tr1::ITEM_POS_X) = whole(inst->sim.x + cs * exit_lx + sn * exit_lz);
                at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(exit_y);
                at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(inst->sim.z - sn * exit_lx + cs * exit_lz);
                at<int16_t>(lara, tr1::ITEM_ROT_Y) = ang_units(inst->sim.yaw - static_cast<float>(g_rt.enter_side) * (kPi * 0.5f));
                stand_lara_clean(lara);
                sync_lara_item_room(lara, inst->room);
            }
            set_vehicle_camera(false, inst->sim.yaw);
            inst->occupied_by_player = false;
            sync_instance_role_to_pop(*inst, false, true);
            g_rt.player_veh = VehicleHandle{};
            g_rt.phase = RidePhase::Idle;
            g_rt.phase_ticks = 0;
            g_rt.theft_enter_ticks = 0;
            g_rt.want_stop_exit = false;
            g_rt.has_last_drive_frame = false;
            log("veh: exit aborted inst=%u from=%s", inst->handle.id, from_name);
            return true;
        }
        if (g_rt.phase != RidePhase::Driving) {
            log("veh: exit refused (phase=%s)", ride_phase_name(g_rt.phase));
            return false;
        }
        if (std::fabs(inst->sim.speed) >= 22.0f) {
            g_rt.want_stop_exit = true;
            log("veh: exit inst=%u (braking to stop)", inst->handle.id);
            return true;
        }
        inst->sim.speed = 0.0f;
        inst->sim.vx = 0.0f;
        inst->sim.vz = 0.0f;
        int exit_side = 1;
        if (!car_door_side_clear(*inst, *def, 1) && car_door_side_clear(*inst, *def, -1)) {
            exit_side = -1;
        }
        g_rt.enter_side = exit_side;
        g_rt.phase = RidePhase::Exiting;
        g_rt.phase_ticks = 0;
        g_rt.want_stop_exit = false;
        log("veh: exit inst=%u side=%d", inst->handle.id, exit_side);
        return true;
    }
    case VehCmdKind::Garage: {
        if (cmd.garage_op == VehGarageOp::State) {
            const auto& b0 = g_rt.garage.bays[0];
            const auto& b1 = g_rt.garage.bays[1];
            const VehicleInstance* i0 = g_rt.reg_owner.find_by_bay(0);
            const VehicleInstance* i1 = g_rt.reg_owner.find_by_bay(1);
            log("veh: garage pence=%d b0=%s:occ=%d:ins=%d:wrk=%d:eng=%d:tyr=%d:n2o=%d:inst=%u "
                "b1=%s:occ=%d:inst=%u oneoff_special=%u trial_act=%d:cp=%d medal0=%u",
                account::money(),
                b0.def_id[0] ? b0.def_id : "none", b0.occupied ? 1 : 0, b0.insured ? 1 : 0, b0.wrecked ? 1 : 0,
                static_cast<int>(b0.upgrades.engine), static_cast<int>(b0.upgrades.tyres),
                b0.upgrades.nitrous ? 1 : 0, i0 ? i0->handle.id : 0u,
                b1.def_id[0] ? b1.def_id : "none", b1.occupied ? 1 : 0, i1 ? i1->handle.id : 0u,
                static_cast<unsigned>(veh::one_off_state(g_rt.garage, "aldwych_special")),
                g_rt.activity.active ? 1 : 0, g_rt.activity.next_cp,
                static_cast<unsigned>(g_rt.garage.trial_medals[0]));
            return true;
        }
        if (cmd.garage_op == VehGarageOp::Trial) {
            if (pop_recovery_pending()) return false;
            VehicleInstance* inst = find_by_id(cmd.inst_id);
            const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id) : nullptr;
            const veh::ActivityDef* acts = nullptr;
            const int nacts = veh::built_in_activities(&acts);
            if (!inst || !def || !acts || cmd.trial_idx < 0 || cmd.trial_idx >= nacts) {
                log("veh: garage trial refused inst=%d idx=%d", cmd.inst_id, cmd.trial_idx);
                return false;
            }
            const float dmg = veh::overall_damage_ratio(inst->health, *def, inst->upgrades);
            veh::activity_start_for_vehicle(g_rt.activity, acts[cmd.trial_idx], dmg, inst->native_item, *def);
            g_rt.activity_veh = inst->handle;
            log("veh: garage trial started idx=%d name=%s inst=%u", cmd.trial_idx, acts[cmd.trial_idx].name, inst->handle.id);
            return g_rt.activity.active;
        }
        if (pop_recovery_pending()) {
            log("veh: garage write refused (population recovery pending)");
            return false;
        }
        if (!test_garage_override()) {
            log("veh: garage write refused (no [vehicles] test_garage_file configured)");
            return false;
        }
        g_rt.garage.pence=(std::max)(0,account::money());
        bool did_rebuild = false;
        VehicleHandle repaired_h{};
        bool changed = false;
        TransferError rb_err = TransferError::None;
        auto run_action = [&]() -> bool {
            if (cmd.garage_op == VehGarageOp::Claim) {
                VehicleInstance* inst = find_by_id(cmd.inst_id);
                if (!inst) return false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
                return (g_rt.pop_active && g_rt.pop_coord)
                    ? g_rt.pop_coord->bind_to_bay_coordinated(inst->handle, cmd.bay, g_rt.garage)
                    : g_rt.reg_owner.bind_to_bay(inst->handle, cmd.bay, g_rt.garage);
#else
                return g_rt.reg_owner.bind_to_bay(inst->handle, cmd.bay, g_rt.garage);
#endif
            }
            if (cmd.garage_op == VehGarageOp::Release) {
#if TRMOD_ENABLE_POPULATION_BRIDGE
                return (g_rt.pop_active && g_rt.pop_coord)
                    ? g_rt.pop_coord->release_bay_binding_coordinated(cmd.bay, g_rt.garage, false)
                    : g_rt.reg_owner.release_bay_binding(cmd.bay, g_rt.garage, false);
#else
                return g_rt.reg_owner.release_bay_binding(cmd.bay, g_rt.garage, false);
#endif
            }
            VehicleInstance* inst = g_rt.reg_owner.find_by_bay(cmd.bay);
            const veh::VehicleDef* def = inst ? g_rt.defs.find(inst->def_id)
                                              : (g_rt.garage.bays[cmd.bay].occupied ? g_rt.defs.find(g_rt.garage.bays[cmd.bay].def_id) : nullptr);
            if (cmd.garage_op == VehGarageOp::Repair && inst && def) {
                const bool ok = veh::garage_apply_repair(g_rt.garage, cmd.bay, *def, inst->health);
                if (ok) { inst->wrecked_shell = false; repaired_h = inst->handle; }
                return ok;
            }
            if (cmd.garage_op == VehGarageOp::Upgrade && inst && def) {
                const bool ok = veh::garage_apply_upgrade(g_rt.garage, cmd.bay, *def, cmd.upgrade_slot, inst->health);
                if (ok) inst->upgrades = g_rt.garage.bays[cmd.bay].upgrades;
                return ok;
            }
            if (cmd.garage_op == VehGarageOp::Cover && def) {
                return veh::garage_buy_one_off_cover(g_rt.garage, cmd.bay, *def);
            }
            if (cmd.garage_op == VehGarageOp::Rebuild) {
                const auto& sp = veh::kManorBays[cmd.bay];
                const float sx = sp.x_blk * 1024.0f, sy = sp.y_u, sz = sp.z_blk * 1024.0f;
                const float syaw = sp.yaw_deg * kPi / 180.0f;
#if TRMOD_ENABLE_POPULATION_BRIDGE
                const bool ok = (g_rt.pop_active && g_rt.pop_coord)
                    ? g_rt.pop_coord->recover_bay_instance_coordinated(
                          cmd.bay, g_rt.garage, scale::world_pos_from_float(sx, sy, sz), syaw, sp.room)
                    : g_rt.reg_owner.recover_bay_instance(cmd.bay, g_rt.garage, sx, sy, sz, syaw, sp.room);
#else
                const bool ok = g_rt.reg_owner.recover_bay_instance(cmd.bay, g_rt.garage, sx, sy, sz, syaw, sp.room);
#endif
                if (ok) did_rebuild = true;
                return ok;
            }
            return false;
        };
        auto run_commit = [&](veh::GarageData& g, const veh::GarageData& prior) -> bool {
            return keep_work(g,g.pence-prior.pence); // JOY account
        };
        bool committed = false;
#if TRMOD_ENABLE_POPULATION_BRIDGE
        if (g_rt.pop_active && g_rt.pop_coord) {
            committed = g_rt.pop_coord->execute_garage_transaction_coordinated(
                g_rt.garage, run_action, run_commit, &changed, &rb_err);
        } else
#endif
        {
            committed = g_rt.reg_owner.execute_garage_transaction(
                g_rt.garage, run_action, run_commit, &changed, &rb_err);
        }
        // Defer native carrier sync and hazard pin clear until AFTER successful commit!
        if (committed && changed) {
            if (did_rebuild) {
                if (VehicleInstance* rebuilt = g_rt.reg_owner.find_by_bay(cmd.bay)) {
                    sync_carrier_to_native(*rebuilt);
                    sync_instance_pose_to_pop(*rebuilt);
                }
            }
#if TRMOD_ENABLE_POPULATION_BRIDGE
            if (repaired_h.valid()) {
            if (const VehicleInstance* rinst = g_rt.reg_owner.find(repaired_h)) {
                sync_native_item_mesh_bits_seh(*rinst);
            }
        }
        if (repaired_h.valid() && g_rt.pop_active && g_rt.pop_coord) {
                const scale::EntityId eid =
                    scale::population_manager().find_entity_by_external_handle(repaired_h.id, repaired_h.gen);
                if (eid != scale::INVALID_ID) {
                    (void)scale::population_manager().clear_pin_flags(eid, scale::PIN_VEHICLE_HAZARD);
                    scale::population_manager().publish_snapshot_now();
                }
            }
#endif
        }
        log("veh: garage op=%u bay=%d changed=%d committed=%d pence=%d rb_err=%u recovery=%d",
            static_cast<unsigned>(cmd.garage_op), cmd.bay, changed ? 1 : 0, committed ? 1 : 0,
            g_rt.garage.pence, static_cast<unsigned>(rb_err), pop_recovery_pending() ? 1 : 0);
        return changed && committed;
    }
    case VehCmdKind::State: {
        VehicleInstance* inst = find_by_id(cmd.inst_id);
        if (!inst) { log("veh: state: unknown inst=%d", cmd.inst_id); return false; }
        const veh::VehicleDef* def = g_rt.defs.find(inst->def_id);
        const RidePhase inst_phase = (g_rt.player_veh.valid() && g_rt.player_veh == inst->handle)
                                         ? g_rt.phase : RidePhase::Idle;
        const CarSeatRig rig = car_seat_rig_effective(*inst, def, g_rt.enter_side);
        float seat_off[3] = {0.0f, 0.0f, 0.0f};
        if (uint8_t* lara = tr1::lara_item()) {
            int16_t root[3] = {0, 0, 0};
            read_live_lara_frame_root_seh(lara, root);
            compute_lara_seat_offset(static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_X)),
                                     static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Y)),
                                     static_cast<float>(at<int32_t>(lara, tr1::ITEM_POS_Z)),
                                     ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_Y)),
                                     ang_rad(at<int16_t>(lara, tr1::ITEM_ROT_X)),
                                     ang_rad(at<int16_t>(lara, ITEM_ROT_Z)),
                                     root[0], root[1], root[2],
                                     inst->sim.x, inst->sim.y, inst->sim.z,
                                     inst->sim.yaw, inst->sim.pitch, inst->sim.roll + inst->sim.lean,
                                     rig, nullptr, seat_off);
        }
        unsigned flat_mask = 0u;
        if (def) {
            for (int w = 0; w < def->wheel_count && w < 4; ++w) {
                if (inst->health.tyre_hp[w] <= 0.0f) flat_mask |= (1u << w);
            }
        }
        log("veh: state inst=%u pos=%.1f,%.1f,%.1f spd=%.1f hp=%.1f fire=%u lamps=0x%X bits=0x%X owned=%d bay=%d "
            "ride=%s seat_off=%.1f,%.1f,%.1f room=%d surf=%u flat=0x%X leak=%d sub=%d wrecked=%d locked=%d alarm=%d def=%s livery=%s",
            inst->handle.id, inst->sim.x, inst->sim.y, inst->sim.z, inst->sim.speed,
            inst->health.engine_hp, static_cast<unsigned>(inst->health.fire_stage),
            static_cast<unsigned>(inst->fx.lamp_mask), inst->health.mesh_bits,
            inst->bay_index >= 0 ? 1 : 0, inst->bay_index,
            ride_phase_name(inst_phase), seat_off[0], seat_off[1], seat_off[2],
            inst->room, static_cast<unsigned>(inst->last_surface), flat_mask,
            inst->health.fuel_leaking ? 1 : 0, inst->sim.submerged ? 1 : 0,
            inst->wrecked_shell ? 1 : 0, inst->locked ? 1 : 0, inst->alarm_active ? 1 : 0,
            inst->def_id, inst->livery_id[0] ? inst->livery_id : "default");
        return true;
    }
    default:
        return false;
    }
}

void street_damage(const GunHitResult& hit,int weapon,const float* at) { // GUNS
    damage_at(hit,weapon,at[0]+city::kX*1024.f,at[2]+city::kZ*1024.f);
}

const VehicleRegistryOwner& registry_owner() { return g_rt.reg_owner; }

bool find_car_clip_frame(const char* name, int frame, LaraRiderFrame& out,
                         int* out_count, bool* out_loop) {
    const CarMotClip* clip = g_rt.car_clips.find_by_name(name);
    if (!clip || clip->size() <= 0) return false;
    out = clip->at(frame);
    if (out_count) *out_count = clip->size();
    if (out_loop)  *out_loop  = clip->loop;
    return true;
}

}} // namespace trmod::veh_rt
