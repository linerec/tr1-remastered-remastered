// What Kingsmere sounds like where one stands, now: it reads the city's sound map (laras_home/city/soundmap.py), knows the
// clock, the calendar of 1997 and the weather, and writes the orders for city_mix.h once a control step.
//
// South of the city (z < 0) lies the country: GYM.LND says what grows where, city_sound_land.inl what is heard there.
//
// Everything is in city units (city_physics.h: x east, y up, z north, 434 to a metre) and belongs to the control thread,
// except the mixing. Calls before open() and after close() are safe and silent. city_ears.cpp ties it to the game,
// tools/citywalk.cpp to a file.
#pragma once
#include <cstdint>
#include <string>

#include "city_mix.h"
#include "city_outcry_audio.h" // CRY
#include "city_physics.h"

namespace trmod { namespace country { struct Field; } }
namespace trmod { namespace citysound {

struct World {
    float ear[3] = {}, look[2] = {0, 1};                // where it is, and which way it looks along the ground (unit)
    bool under = false;                                 // the ear is under water
    float hour = 12;                                    // as the sky shows it
    int day = 87;                                       // since 1 January 1997 (almanac.h)
    // Minutes of the day by the town's own clock, which always runs. Somebody may have stopped the sky at an hour (the
    // panel's Morning, Noon ..): then every hour of that clock is the sky's one again, and strikes as such.
    float minutes = 720;
    bool barefoot = false;                              // Lara at home wears no shoes
    float rain = 0, wet = 0, snow = 0, cover = 0;       // 0..1: falling, on the ground
    float wind = .3f, from[2] = {-.8f, -.6f};           // 0 calm .. 1 storm; where it comes from (unit)
    float volume = 1;
    float indoors = 0;                                  // 0 under the sky .. 1 behind the walls of Home, its church, its caves: the country comes through them
    float tail = 0, echo = 0;                           // of the room she is in there: seconds until it is silent, and how much of it one hears
    float speech = 0;                                   // 0..1: somebody speaks who must be understood; everything else steps back
};

bool open(cityphys::Section get, std::string& why);     // the city file's SNDH SNDN SNDB SNDE SNDP
void close();
bool ready();
void land(const country::Field* f);                     // the country; nullptr or an empty one: none. It is copied. After open()
bool country();                                         // there is one
void underground(const citymix::Bank* b);              // optional second bank while below
void bank(const citymix::Bank* b);                      // names become numbers; before the first step
void step(const World& w, citymix::Scene& out);         // thirty times a second

// ---- what the game tells it
void foot(const float at[3], float weight);             // a sole comes down: .4 creeping .. 1 running; the ground is looked up
// What she stands on when no map of the ground knows it: a car that drives, the deck of a boat, a room of the house. For
// this step and the next: say it every step. ring: how hollow it is under her, 0 .. 1.
enum Sole : uint8_t { Natural, Bodywork, Deck, Plate, Pane, Boards, Slabs, Tiles, Carpet, Gravel, Turf, Mud, Straw, Sand, Water, Snow };
void sole(Sole what, float ring = .5f);
void land(const float at[3], float speed);              // from a jump: metres a second
void hit(const float at[3], uint8_t matter, float impulse, float mass, bool broke, int thing = -1);     // kg m/s
void bang(const float at[3],bool played=false);                           // a gun: the engine plays the shot, this its echoes and whom it frightens
struct Car {
    uint32_t id;                                        // the same every step
    float p[3], v[3];                                   // units, units a step
    uint8_t kind;                                       // 0 petrol, 1 diesel and cabs, 2 bus and lorry, 3 motorcycle
    float load;                                         // the pedal, 0..1
    bool siren = false;
    uint8_t voice = 0;                                  // of the siren: 0 police, 1 ambulance
};
// What moves out in the country and has a voice, once a step. Until somebody calls this the flocks stand where the level has them.
struct Animal {
    enum Kind : uint8_t { Sheep, Cow, Rook, Dog, Lark, Tractor, Lamb, Kinds };
    uint32_t id;                                        // the same every step
    uint8_t kind;
    float p[3];
    float loud = 1;                                     // of a tractor: the pedal
};
void animals(const Animal* list, int n);
void cars(const Car* list, int n);                      // all that move, once a step; the nearest are heard
struct Train { int train; float p[3], speed, wait; };                  // 0 1 on the main line, 2 on the docks; metres a second, below 0 outward; seconds until it leaves or -1
void trains(const Train* list, int n);                  // the ones that can be seen, once a step; without this one is made up
struct Passer { uint32_t id; float p[3]; float steps; float weight; };  // steps so far: a whole number at every heel
void passers(const Passer* list, int n);                // whoever walks near the ear, once a step
// Lara and somebody on foot, in the step they touch (city_crowd.h). hard: 0 a sleeve .. 1 as hard as it gets; into: she has run into him; bag: he carries
// one, and it has been hit; who: whoever he is, wears the same coat every time. Sleeves, shoulder, bag, her catching step; the talk round her stops for a moment.
#define CITYSOUND_JOSTLE 1
void jostle(const float at[3], float hard, bool into, bool bag, uint32_t who);
bool play(const char* sound, const float at[3], float gain = 1, float pitch = 1);        // any sound of the bank, once

struct Stats { int shots = 0, hums = 0, plays = 0; float ms = 0, most = 0; char beds[160] = {}, loud[160] = {}; };
Stats stats();                                          // ms: running mean and the longest step since the last call; loud: the six loudest voices
float fog(int day, float hour);                         // 0..1: mornings of the cold half of the year; the horn on the mole
float breeze(int day, float hour, float rain);          // 0..1: the wind of that hour of 1997, near enough
} }
