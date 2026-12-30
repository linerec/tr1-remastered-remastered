// What carries Lara besides the ground, floors and walls: the cars that stand and the ones that drive, Home's own, boats,
// carriages. Control thread, once a tick in this order: look, (the engine asks floor and lean), after.
#pragma once
#include <cstdint>

#include "city_cars.h"

namespace trmod { namespace city {
namespace tops {
const CarPose* nearby(int& count); // JOY over
constexpr float kStep = 110.75f, kLeap = 170.f;       // how much higher than her feet something may be: walking; in the air, legs drawn up
void look(uint8_t* lara, bool town);                // town: Kingsmere's walls are near
void nobody();                                      // she sits in something, or is away: nothing carries her
// The vehicles that do not stand in her way at x, z: she is on them, or high enough to come down on them. City units, y up.
void passes(float x, float y, float z, float climb, int* things, int& nt, int* slots, int& ns);
bool over(int item);                                // one of Home's own cars, by its item: the same question
float rim(int thing, float x, float z, float otherwise);
bool floor(float x, float z, float feet, bool airborne, float& best, int* things, int& n);     // raises best; the things already looked at
bool lean(int level_x, int level_z, int8_t& tx, int8_t& tz);        // the tilt the engine should see, quarters of a block a block
void follow();                                      // the traffic has moved on
bool carry(float& x, float& y, float& z, float& turned);            // level units: with what she stands on; turned: radians
void after(uint8_t* lara);                          // which one is under her soles now, how hard she came down on it, its springs
bool on_something();
}
// For whoever minds (city_watch, minds): what she stands on.
struct Footing {
    enum Kind : uint8_t { Nothing, Parked, InTraffic, Home, Rail } on = Nothing;
    int thing = -1, slot = -1, row = -1, item = -1;
    float x = 0, y = 0, z = 0;                      // level units
    float seconds = 0;                              // since she came onto it
    float speed = 0;                                // metres a second she came down with
    bool dented = false;
    uint32_t landings = 0;                          // counts up with every new one
};
Footing footing();                                  // control thread
} }
