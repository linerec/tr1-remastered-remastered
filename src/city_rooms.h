// The rooms behind the doors of Kingsmere in play: who is in them and when, doors, lamps, what one can do there.
// city_rooms_gl.h draws, laras_home/city/rooms.py makes them. Level coordinates, y down, unless said otherwise.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "city_crowd.h"
#include "city_gl.h"

namespace trmod {
namespace walkers { class Walkers; struct Scene; struct Walker; struct Indoor; }
namespace citymix { struct Scene; class Bank; }
namespace city {
struct Person;
// ---- control thread
void rooms_step(walkers::Walkers& folk, const walkers::Scene& w, float level_y);    // after the walkers' own step; she stands at w.px w.pz
void rooms_people(std::vector<Person>& out);        // whoever is inside, for the crowd's list
void rooms_lara(uint8_t* item);                     // after the walls: doors that are locked
// How the camera sees her within four walls: false, she is in none. most: so far from her it stands at the most, city units.
bool rooms_inside(const float her[3], float full, float& most);
float rooms_seen(const float a[3], const float b[3]);   // and how much of the way from a to b, city axes, lies in the air of that room
void rooms_lens(const float at[3]);                     // there it stands now: whoever looks in from the doorway keeps the door open
bool rooms_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);      // LookAt's, when she sits or plays
void rooms_train(int line, float seconds);          // for tests: that line of the stations is so far into a train's visit
void rooms_closed(unsigned flags, int pass, int level);      // for tests: the closed line is so far in its story (closed::Bit)
bool rooms_ready();                                 // the rooms are there. Any thread
bool rooms_warp(uint8_t* item, int index);          // to that place of warps.h, now or with the town's next step; false: not from where she is. Control thread
bool rooms_descending();                            // crossing by stairs or lift, control thread
bool rooms_below();                                 // the room she is in lies under the town (deep.trr). Any thread
bool rooms_aboard();                                // in a train of the underground: no wall of the station is hers. Control thread
bool rooms_track();                                 // down on the bed of a line: she climbs out by the edge of the platform. Control thread
void rooms_carried(float out[3]);                    // how far trains and moving stairs have taken her in all, game units, y down: her feet go along. Control thread
bool rooms_apparent(int32_t& x, int32_t& z);         // where on the map she is while a train runs; false: where she stands
bool rooms_floor(float x, float feet, float z, float& y);        // what such a train or its open door gives her to stand on; city units, y up
bool rooms_hides_her();                             // and then she is not in her own picture, neither she nor her shadow. Any thread
void rooms_hear(citymix::Scene& s, const citymix::Bank& bank, const float ear[3], const float* look=nullptr, float foot=0);
// Where a citizen is, if he is in one of the rooms: the room, his seat (role: rooms::Role) and his place in city units.
struct Inside { int room = -1, seat = -1; unsigned role = 0; float p[3] = {}, yaw = 0; bool settled = false; };
bool rooms_board(int place,float (&hours)[28]);
bool rooms_where(uint32_t citizen, Inside& out);
constexpr unsigned char kIndoors = 128;              // in PersonState.flags: this one is in a room, let nobody push him out of the house
// Lara among the guests of the room she is in, as soft bodies (city_crowd_play.cpp). City units, y up; who: a number good for this step.
int rooms_bodies(float x, float y, float z, float reach, crowd::Body* out, int room);
bool rooms_can(int who, float x, float z);          // may that one be moved there: free floor, not the lane behind the door
void rooms_nudge(const crowd::Push& p);
int rooms_near(float x, float y, float z, float reach, uint32_t* citizens, int most);       // who is within reach in there
bool rooms_hold(uint32_t citizen, float seconds);          // she speaks to him: who stands turns to her, who sits looks up. false: he is not in the room she is in
// ---- the action key, for whoever has other business for it (city_talk.inl). Control thread.
#define ROOMS_OFFERS 1
// What it would do where she stands in a room, the squarest first; none in the street, at a play or in the lift. Whether it has the action key: action_key.h.
struct RoomOffer {
    int use = -1;                                   // for rooms_start; good in this room only
    uint32_t keeper = ~0u;                          // the citizen it goes through; ~0u: a thing, or somebody who has no number (rooms_near leaves him out as well)
    float off = 9, metres = 9;                      // angle from her facing in radians, 0 straight ahead; and how far
    wchar_t words[48] = {};                         // the hint, in the game's language
};
int rooms_offers(RoomOffer* out, int most);
bool rooms_start(int use, uint32_t keeper = ~0u);   // as if she had pressed it there, whoever has the key; keeper: the one she asks for it
// Who somebody is in the room she is in: 0 a guest, or not here; 1 the one the place is known for; 2 somebody who helps there. kind: rooms::Kind.
int rooms_role(uint32_t citizen, unsigned* kind = nullptr);
// What that one does for her: orders at whoever serves, but talk of the house only at the one it is known for.
int rooms_service(uint32_t citizen, RoomOffer* out, int most);
int rooms_staff(uint32_t* citizens, int most);      // whoever works in there now
bool rooms_line(std::wstring& line);                // what has been said to her since last asked (a line of the rooms, in the game's language)
// For the minds (city_mind.h, World::indoors): whoever is in the room she is in, n of them, always the same places; empty ones are Away. Control thread.
const walkers::Indoor* rooms_indoors(int& n);
// The light of a room at a point: false when that is in none of them. rgb as city_rooms_light.inl has it (1: a white card in it is
// white), lean: which way it comes from and how much of it, 0..1 along the level's axes. Any thread.
bool room_glow(float x, float y, float z, float rgb[3], float lean[3] = nullptr);
// name: in English, for the one each room is known for (rooms_keepers.txt) to be behind his counter before anybody else.
void rooms_lives(bool known, std::wstring (*name)(uint32_t citizen) = nullptr);                       // the citizens have looks of their own (citizens.dat): whoever works in a room is taken as he is
int rooms_here();                                   // the room she is in, -1 none; any thread
const char* rooms_name(int room);                   // its name in rooms.trr
// A mark of a room's furniture (k.mark in laras_home/city/places_*.py) in level coordinates; yaw as a front's in radians, 0 north, turning east.
bool rooms_mark(const char* room, const char* mark, float level[3], float& yaw);
// A line of rooms_words*.txt on the strip, wherever she is, also in the street. Control thread; not out of a play::Thing (Play::say does it there).
#define ROOMS_SAY 1
void rooms_say(const char* key, const std::wstring& t = {});
void rooms_log();                                   // everybody in the room she is in, for a test
// ---- render thread
bool rooms_open(const wchar_t* folder, Loader gl, std::string& why);  // after open(), people_open() and machines::open()
void rooms_close();
void rooms_draw(const View& v);                     // before draw(): what the rooms look like now
// The rooms near by as boxes no weather comes into (home_rain.inl, rk_dry), four rows each: the corner stone in level
// coordinates and the way of its x (x z in the last of the first two), its air in metres, the cut corner. eye: it is in one.
int rooms_dry(float (*rows)[4], int most, bool* eye = nullptr);
void rooms_glass(const View& v);                    // after it
void rooms_overlay(int width, int height);          // over the finished picture
} }
