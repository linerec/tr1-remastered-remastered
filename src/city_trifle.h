// The small things of a street, which matter more than the large ones: she stands on somebody's car, drives along the pavement,
// pushes in at the bus stop, runs through a cafe; she picks up a stranger's shopping, runs after a man with the purse he has lost,
// puts a pound in a guitar case; and in the rain somebody holds his umbrella over her. Each is a deed of city_mind.h: seen, felt,
// mostly not shown, remembered and told on.
//
// Now and then somebody drops his bag in front of her, or loses his purse and does not notice. If she does not help, he does it
// himself, or somebody else does: the town is not made of people who wait for Lara Croft.
//
// No game and no renderer in it (test/city_trifle_test.cpp); city_mind_play.cpp joins it to them. Control thread.
#pragma once
#include <cstdint>

#include "city_mind.h"

namespace trmod { namespace trifle {
struct World {
    const citizens::Citizens* book = nullptr;
    const traffic::Net* net = nullptr;
    walkers::Walkers* folk = nullptr;
    bool (*pay)(int pence) = nullptr;                      // out of her purse; false: she has not got it. null: nobody counts
};
void open(const World& w);
void join(minds::World& w);                                // after watch::join(): whoever is on duty there stays so
void close();
struct Her {
    float x = 0, z = 0, vx = 0, vz = 0, yaw = 0;           // city units, a second
    bool riding = false, armed = false;
    bool leaps = false;                                    // she has just left the ground or gone into a roll
    bool on_car = false;                                   // a car is under her soles
    bool roof = false;                                     // over her head: a house, an awning, a tree
    float rain = 0;
    int room = -1, guests = 0;                             // the house she is in, and how many are there
};
void step(const Her& her, const minds::Now& n);            // before minds::step
void clatter(float x, float y, float z, bool hers);          // city units, y up

enum Kind : uint8_t { Bag, Orange, Purse, Case };          // Case: of a guitar, open, with some coins in it
struct Item { uint8_t kind; float x, z, yaw; };
int items(Item* out, int room);
// The action key: what it would do where she stands. en, ko: the prompt. False: nothing.
struct Offer { const wchar_t *en = nullptr, *ko = nullptr; float off = 0, metres = 0; };         // off: how far she faces past it, radians
void leapt();                                              // the clock has leapt: nobody waits beside his shopping since yesterday
bool offers(Offer& out);
bool takes();                                              // she has pressed it

struct Said { uint32_t who = ~0u; const wchar_t *en = nullptr, *ko = nullptr; };
bool says(Said& out);
bool spills(uint32_t citizen);                             // she has run into him and his bag falls; false: he has none, or something else lies about already
void rehearse(uint8_t kind);                               // for tests: Bag or Purse, as soon as somebody comes along
uint32_t whose();                                          // the bag's or the purse's owner, ~0: nobody's
const char* tell();                                        // for tests and the log
} }
