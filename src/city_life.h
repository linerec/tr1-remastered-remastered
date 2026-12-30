// Who is about in Kingsmere: the traffic and the people on foot (city_traffic.h, city_walkers.h) set going round Lara,
// and handed to the renderer. Level coordinates, y down.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "city_citizens.h"
#include "city_crowd.h"
#include "city_gl.h"
#include "city_thought.h"
#include "city_ground.h"

namespace trmod {
namespace traffic { class Traffic; class Net; }
namespace walkers { class Walkers; }
namespace city {
struct Person;
// Control thread, once a tick after Lara has moved. riding: she sits in a car or on a bike of this size.
struct Watch {
    float x = 0, y = 0, z = 0, yaw = 0, vx = 0, vz = 0;
    float ex = 0, ey = 0, ez = 0, lx = 0, lz = 1;           // the camera and where it looks
    float half = 110, front = 110, rear = 110;
    bool riding = false;
    int bus = -1;                                           // she sits in this one of the traffic
};
void life_step(const Watch& w);
bool life_push(float& x, float y, float& z, float radius, Touch& t, const int* pass = nullptr, int passes = 0);     // out of moving cars, but those
// South of the city, where no physics is: her car against those on the road, corrected in place; they slide off and stand
// dazed for a while. Units and radians a step.
struct Ride;
struct Knock;
Knock life_ride(const Ride& r);
bool life_road(float x, float z);                           // is it worth stepping them for somebody there?
struct CarPose;
float life_sight(const float from[3], const float to[3]);     // how much of that way (level units) lies before the side of a bus, a coach or a lorry in traffic: 1 all of it
int life_round(float x, float y, float z, float reach, CarPose* out, int room);     // the traffic near there (city units, y up), for car_top()
bool life_pose(int slot, CarPose& out);
bool life_hit(const float at[3], const float turn[4], const float half[3], const float vel[3], float mass);   // her car against the others: they are knocked off their way
void alarm(float x, float z, float reach);                  // a shot
// Somebody or something in the carriageway the drivers must go round or wait for: a kneeling constable, tape, a trolley.
// Level coordinates; it stays for so many seconds after the last call with that id. person: they leave him more room.
void life_block(uint32_t id, float x, float z, float half, float seconds, bool person = true);
// While the picture is dark: whatever drives within so many blocks of there is gone, so that something can be set down. How many it were.
int life_make_room(float x, float z, float reach);
bool life_shot(const float from[3], const float way[3], float& reach);     // it hits a car on the move, whose driver has had enough; city units
struct Hail { int slot = -1; char kind[24] = {}; float x = 0, y = 0, z = 0, yaw = 0; };
bool life_car(float x, float y, float z, float reach, Hail& out);           // a car in traffic that stands
bool life_find(const char* kind, Hail& out);                // tests: any that stands, wherever it is
// A car that has broken down. By itself: its driver stands before it, he can be talked to, and nobody is offered the car. For the story: one of its own,
// on the verge of the lane nearest to x z; it stands there, bonnet up, until it is told otherwise. Level units, control thread.
struct Troubled { int id = -1; float x = 0, y = 0, z = 0, yaw = 0; bool woman = false; };      // the driver beside a random breakdown
int life_stalled(const char* kind, float x, float z, float yaw, uint32_t tint);        // -1 not now: before her eyes, or somebody in the way. The lane gives the pose, yaw is not needed
void life_stalled_cranks(int handle, bool starts);          // the starter; true: it runs, bonnet down, lamps and triangle go
bool life_stalled_off(int handle);                          // drives away as traffic, two hoots; true: accepted, the handle is dead
void life_stalled_back(int handle);                         // taken away; only when she cannot see it
bool life_stalled_at(int handle, float& x, float& y, float& z, float& yaw);            // where it stands: the middle of the car on the ground
bool life_troubled(float x, float z, float metres, Troubled& out);
void life_troubled_hold(int id);                            // each tick while they talk
int life_take(int slot);                                    // it is hers now: its spare thing (city_cars.h), or -1
void life_doors(int slot, uint8_t bits);                    // of a car that stands: 1 << 1 front left, 2 front right, 3 rear left, 4 rear right, 5 bonnet, 6 boot; until it is told otherwise
void life_shut();
void hear_town(const traffic::Traffic& cars, const walkers::Walkers& folk);         // city_ears.cpp, after their step
// Somebody to talk to (city_talk.inl). Control thread.
struct Chat {
    uint32_t citizen = ~0u, partner = ~0u;
    float x = 0, y = 0, z = 0;
    int place = -1, minute = 0, days = 0;                   // where he is or is off to; the town's clock, days since the first
    bool rain = false, boarding = false;
};
// Lara among them (city_crowd_play.cpp). City units, y up; who: the slot. can: may he be moved there?
int life_bodies(float x, float y, float z, float reach, crowd::Body* out, int room);
void life_nudge(const crowd::Push& p);
bool life_can(int slot, float x, float z);
uint32_t life_citizen(int slot);                            // ~0u nobody
// For the test channel: somebody of the town stands there and talks that way; all of them back to their day.
bool life_put(bool child, float x, float z, float yaw);
void life_put_back();
unsigned life_look(uint32_t citizen);                       // people_look() of one of them on a working day
unsigned life_face(uint32_t citizen);                      // people_look() of somebody at his work; any thread once the town stands
const citizens::Citizens* life_book();                      // nullptr: nobody knows them, and nobody can be asked
bool life_person(float x, float y, float z, float yaw, Chat& out, uint32_t lately = ~0u);       // the nearest on foot before her; rather the one she spoke to lately
// Whom the action key would speak to: the one she faces most squarely within two metres, in the street or in the room she is in.
// walks: he only goes by; it is for the caller to see whether she has kept him in view.
struct Faced { Chat who; float off = 9, metres = 9; bool walks = false; };       // off: radians from straight ahead
bool life_faced(float x, float y, float z, float yaw, Faced& out, uint32_t rather = ~0u, float reach = 2.1f);
bool life_waits(uint32_t citizen, float x, float z, float seconds);     // he sees that she means him, stops and looks round
bool life_whereabouts(Chat& who);                           // where that one is now; false if he is gone
bool life_pair(float x, float y, float z, Chat& out);       // two who stand and talk within earshot
bool life_hold(uint32_t citizen, float x, float z, float seconds);          // he stops and turns to her
// THOUGHT: the occasions with somebody in the street now, for what the people tell her of them (city_small.h); a favour done is not among them.
struct Occasion { const char* id; float x, z; };
void life_occasions(const Occasion* on, int n);
const thought::On* life_on(int& n);
constexpr int kGuestsAbout = 40;                         // so many of them at a time
void life_guests(const float (*at)[2], int n);                // level x z of those who are in town on an occasion (occasions.inl): one walks round them
void life_linger(uint32_t citizen, float seconds);          // they have more to say to each other
// ---- for the stories (quest_people.inl). Control thread.
void life_also(void (*lay)(std::vector<Person>& out));      // whoever else is to be drawn among the people, asked every step
void life_borrow(const uint32_t* citizens, int n);          // these are on a stage of the story's: nowhere else until they are given back
bool life_borrowed(uint32_t citizen);
uint32_t life_called(const std::wstring& english);          // whose name that is, ~0u nobody's
unsigned life_dress(uint32_t citizen);                      // his looks out of doors, for people()
bool life_seat(uint32_t citizen, float& x, float& z);       // where his day has him at this hour: the place's door, level
int life_wheels(const char* kind, float x, float y, float z, float yaw, uint32_t tint);      // a car of that kind of its own, parked there: its thing, -1 none left
void life_wheels_back(int thing);
void story_draw(std::vector<Moving>& out);                  // render thread: the small things of the stories (quest.cpp)
ground::Facts life_ground(const Chat&,bool ko,ground::Here&);
void life_typed(const wchar_t*);
std::wstring life_answer(const Chat& who, const wchar_t* question, bool ko, int& deep, bool panel = true);     // without a companion
std::wstring life_answer_of(uint32_t citizen, float x, float y, float z, const wchar_t* question, bool ko, int& deep);     // THOUGHT: of one the quests have taken out of the street (quest_people.inl)
// THOUGHT: what she could say to him now, at most three; his: he has asked her something, and these are her answers.
// THOUGHT: he and Lara have touched. To be told at every contact; whether he says something, and what, is decided here (small_touch.txt), and
// city_aside.inl shows it. By: he brushed by her at a walk; Behind: she came from behind; Into: she ran into him; Thick: in the throng of the market;
// Shuffle: both stepped to the same side; Dropped: he has let something fall. times: how often these two have met like that lately, this one counted.
#define LIFE_TOUCHED 1
enum class Bump : uint8_t { By, Behind, Into, Thick, Shuffle, Dropped };
void life_touched(uint32_t citizen, Bump how, int times);
bool life_touch_word(uint32_t& citizen, std::wstring& text, bool ko);       // once for each; false: nothing, or it is too late for it
// Her open car of 1935, once a tick (vehicle_rt.h tourer()): whoever is near sees it, and remembers; now and then somebody has a word to say about it to
// her, and those close to him hear of it. out: it is not in its bay. World units; speed: units a tick; she: how far Lara is from it.
#define LIFE_HER_CAR 1
struct HerCar { bool out = false, driven = false, engine = false, horn = false; float x = 0, y = 0, z = 0, speed = 0, she = 0; };
void life_her_car(const HerCar& c);
bool life_car_driven();
bool life_car_word(uint32_t& citizen, std::wstring& text, bool ko);         // false: nothing just now. It gives him his gesture as well
uint8_t life_car_bits(uint32_t citizen);                                    // thought::Now::car
unsigned life_car_talk();                                                   // times thought::CarTalk
const thought::Shown& life_shown();                                         // how he says what life_answer() gave: serial 0 nothing
std::vector<std::pair<uint32_t, std::wstring>> life_overheard(const Chat& two, bool ko);      // what the two say to each other, without a companion
std::vector<std::wstring> life_rows(const Chat& who, bool ko, bool& his);
// Render thread, inside draw_loose(): adds the vehicles, returns the cast for the last additions.
std::vector<Person>& life_draw(std::vector<Moving>& out, float share);
// What stands about on the traffic's account: poles, a shelter, a warning triangle.
traffic::Traffic* life_traffic();                           // control thread; nullptr: none
float life_minute();                                        // of the day, as the buses have it; control thread
const traffic::Net* life_net();
int life_lamps(int slot);                                   // extra bits of Moving::flags for a car: a bus's blind
struct Life { int cars = 0, parked = 0, people = 0; float ms = 0; };
Life life_stats();
std::string life_near(float x, float y, float z);
} }
