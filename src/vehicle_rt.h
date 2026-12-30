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
namespace trmod { struct Carry; }                   // common.h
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
// Cars nobody sits in, wherever they were left: level x z, yaw, half width, front, rear. For the drivers of city_traffic.h.
int left_standing(float (*out)[6], int room);
bool lamps_lit();                       // dark enough for them
void rest_boarding();                   // she has just got off something: for 0.8 s the action key puts her on nothing
bool boarding_rests();
// Room for her to stand near something she cannot get off otherwise, from so far on outwards: into c its place (common.h).
bool room_beside(float x, float y, float z, int room, float from, Carry& c);
bool strike_lara(uint8_t* lara, float vx, float vz, bool dead);    // by a train; dead: she stays down until raise_lara
void raise_lara(uint8_t* lara);
bool knock_lara(uint8_t* lara, float vx, float vz, float speed);   // run into on foot: she rolls and gets up; units a tick
bool is_garage_ui_open();
bool at_garage();                 // the garage key is the garage's: her car or she herself stands in a bay, or its list is open
bool on_the_clock();              // a trial, a courier's run or a fare is on
bool garage_key();                // and it would open the list now: the prompt says so (quest.cpp)
bool is_leased_or_owned(int native_item);
bool is_runtime_controlled(int native_item);
int  active_item();
int  active_model();
struct Standing { int item, object; float x, y, z, yaw, pitch; int city = -1; };       // city: one of Kingsmere's kinds in her bay, its row in THNG
bool hers(float x, float z, Standing& out);                // whichever car of hers is nearest there: the estate's own, or one that has a bay. None that is burnt out or under water
int  standing(Standing* out, int room);                    // Home's own cars that nobody sits in, not Kingsmere's and nothing on two wheels: for city_tops.cpp
// What she drives, for the stories (quest_people.inl): the definition, the city's own thing (-1: none), where it is, its size.
struct Drives { const char* kind = ""; int thing = -1; float x = 0, y = 0, z = 0, yaw = 0, half = 0, front = 0, rear = 0; };
bool drives(Drives& out);
// The Eldermere, her great-aunt's tourer (km_tourer), wherever it is. bay: -1 while it is out. Control thread; false: there is none.
struct TourerState { float x = 0, y = 0, z = 0, yaw = 0, speed = 0; bool engine = false, she_drives = false, wrecked = false; int bay = -1; };
#define VEH_TOURER 1
bool tourer(TourerState& out);
bool horn_just_now();                   // she has sounded the horn of whatever she drives within the last second
void tourer_lamps(bool on);             // its lamps while it stands, until told otherwise
bool earn(int pence);                   // into her purse, and kept
motionkit::RoadGrade exchange_road(int car);
owner::Window owner_window(int car,int driver,bool latch,float& progress);

// Boarding / exit / bail / garage prompts and Action key handler
int  offer(uint8_t* lara, std::wstring* out_prompt, bool ko);
bool offer_at(uint8_t* lara, float& x, float& z);          // while offer() says 1: the part of it that is nearest to her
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
