// Unified TR1 vehicle runtime interface (bridges pure vehicle_* modules into TR1 game loop,
// rendering, damage/fire, bail-out, gunfire, theft, garage UI, map pins, weather, audio, testctl).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "vehicle_events.h"
#include "vehicle_pool.h"
#include "road_checks.h"
#include "home_weather.h"

namespace trmod { namespace owner { enum class Window; } }
namespace trmod { namespace motionkit { struct RoadGrade; } }
namespace trmod { namespace veh_rt {

// Startup / lifecycle
bool init();
void on_level_exit(bool touch_native_items = true);
void on_level_load(int level, const uint8_t* drv_bytes, size_t drv_len, int bike_anim_base);
void shutdown(bool process_terminating = false);
bool owns_object_slot(int object_id);

// Per-tick runtime hooks (called from bike_mod pre/post & above_water_hook)
void pre_tick(uint8_t* lara);
void post_tick(uint8_t* lara);
bool handle_lara_tick(uint8_t* lara);

// Unified state queries
bool is_enabled();
bool is_ready();
bool drive_checkpoint(uint8_t* lara, const roads::Point& p, bool two_wheels);
bool is_riding();
bool is_bailing();
bool is_garage_ui_open();
bool is_leased_or_owned(int native_item);
bool is_runtime_controlled(int native_item);
int  active_item();
int  active_model();
motionkit::RoadGrade exchange_road(int car);
owner::Window owner_window(int car,int driver,bool latch,float& progress);

// Boarding / exit / bail / garage prompts and Action key handler
int  offer(uint8_t* lara, std::wstring* out_prompt, bool ko);
bool act(uint8_t* lara);
bool blocks_npc(double x, double y, double z, double radius, double from_x, double from_z, bool ignore_driver);

// Bridges to quest.cpp, spar.inl, town_day.inl
bool drain_events(veh::EventQueue& out);
bool theft_owner_hostile(int* out_owner_npc, int* out_vehicle_item);
void theft_owner_pull_out(uint8_t* lara);
bool publish_weather_fleet(weather::Fleet& out_fleet);
void notify_traffic_pose(int item, int object_id, float x, float y, float z, float yaw, int room, bool parked);
void set_legacy_bike_state(bool riding, int item, float x, float y, float z, float yaw, float speed, bool grounded);
void set_legacy_cycle_state(bool riding, int item, float x, float y, float z, float yaw, float speed, bool grounded);

// Exact Section 3 testctl `veh` command dispatcher (active only when cfg_testing())
bool testctl_command(const char* args);

// Read-only access to the single lifetime owner for VehicleRegistry (mutations route through veh_rt)
const VehicleRegistryOwner& registry_owner();

// Lookup a loaded car_clips.mot frame by clip name (for `playclip mot <name>` preview).
bool find_car_clip_frame(const char* name, int frame, LaraRiderFrame& out,
                         int* out_count = nullptr, bool* out_loop = nullptr);

}} // namespace trmod::veh_rt
