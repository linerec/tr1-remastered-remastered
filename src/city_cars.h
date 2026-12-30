// Kingsmere's parked cars as something to get into: which one is near, taking it out of the city, putting it back, and
// drawing the ones the game drives from their parts (laras_home/city/drive.py). Level coordinates, y down.
#pragma once
#include <cstdint>
#include <vector>

#include "city_gl.h"

namespace trmod { struct Deck; }
namespace trmod { namespace city {
struct Parked {
    int thing = -1;                     // row in THNG
    char kind[24] = {};                 // hatch80 ...: the vehicle definition is km_<kind>
    float x = 0, y = 0, z = 0, yaw = 0;
    float away = 0;                     // from the point asked for to its flank or end
    uint32_t seed = 0;
};
// Control thread.
bool car_near(float x, float y, float z, float reach, Parked& out);
bool car_take(int thing);               // out of the city: the caller drives it now
// The skin of a car as something to stand on: bonnet, windscreen, roof, boot, read from its mesh. City units, y up.
struct CarPose {
    float p[3] = {}, q[4] = {0, 0, 0, 1}, scale = 1;
    int number = -1, thing = -1, slot = -1;     // which kind; the row in THNG or the place in the traffic
    int rail = -1, home = -1;                   // or: the row of a boat or a carriage (city_moves.h); the item of one of Home's own cars
    const Deck* deck = nullptr;                 // Home's: number says nothing then
    bool same(const CarPose& o) const { return thing == o.thing && slot == o.slot && rail == o.rail && home == o.home; }
    bool any() const { return number >= 0 || deck; }
};
struct CarTop { bool on = false; float top = 0, rim = 0; };     // over it; how high there; and how high its edge nearest to that point
CarTop car_top(const CarPose& c, float x, float z);
bool car_rise(const CarPose& c, float x, float z, float& gx, float& gz);        // how steep it is there: up for each unit east, north
// Its springs. weigh: somebody of so many kilos stands there now (every tick he does); drop: he has just come down on it, metres a second.
void car_weigh(const CarPose& c, float x, float z, float kilos);
void car_drop(const CarPose& c, float x, float z, float kilos, float speed);
void cars_springs();                    // once a tick, after them
int cars_round(float x, float y, float z, float reach, CarPose* out, int room);     // the standing ones
void car_pose(float x, float y, float z, float yaw, float pitch, CarPose& out);     // y up, as the traffic has it
void car_park(int thing, float x, float y, float z, float yaw, float pitch, float roll);

struct Driven {                         // one car the game drives, as of the last tick and the one before
    int thing = -1;
    float p[3] = {}, p0[3] = {}, yaw = 0, yaw0 = 0, pitch = 0, roll = 0;
    float spin[4] = {}, spin0[4] = {}, drop[4] = {};    // wheels fl fr rl rr: turned, let down by the springs
    float steer = 0;                    // radians, + to the right
    float open[7] = {};                 // by role: 1 front left door .. 4, 5 bonnet, 6 boot; 0..1
    uint32_t flags = 0;                 // 1 lights, 2 brakes, 4 8 indicators, 16 reversing, 32 blue lights, 64 light inside
    bool burnt = false;
};
struct CarSize { int number = -1; float front = 0, rear = 0, half = 0, axle_front = 0, axle_rear = 0, wheel = 0; };     // model units: z ahead
bool car_size(const char* kind, CarSize& out);
void car_kind(int number, char* out, size_t room);      // "hatch80" for a worn one too
int spare_car(int number, const std::vector<int>& lent);    // a prop of that kind that stands nowhere, not among those; -1 none
// Render thread: one car of the traffic, whole or with wheels that turn. at: city units, y up.
void car_moving(std::vector<Moving>& out, int number, const float at[3], float yaw, float pitch, float wheel, float steer, uint32_t tint, uint32_t seed,
                uint32_t flags, bool near_, int slot = -1, uint8_t doors = 0, float open = 0, float lean = 0, float dive = 0, float shutter = 0);      // doors: bits 1 << role of Driven::open, how far
// What a blow does to a vehicle of the city (city_hurt.h), whoever drives it or nobody. City units; way: into the car, or
// nullptr where only the place is known; speed: metres a second it was given or lost.
void car_struck(int thing, const float at[3], const float* way, float speed);
bool car_shot(int thing, const float at[3], const float way[3]);        // false: not a car
// The same for the runtime's own accounts of a car she drives: x to the right, y down, z ahead; depth 0..1.
void car_dent(int thing, float x, float y, float z, float depth);
void car_break(int thing, uint32_t bits);                               // glass falls where the panes were
bool car_worn(std::vector<Moving>& out, int thing, const Moving& whole);    // render thread: a damaged one, or one that gives on its springs, in its parts; false: it is whole
void cars_give(std::vector<Moving>& out, const std::vector<uint32_t>& done);  // render thread: those that give and have not been through car_worn
void cars_show(const Driven* list, int n);
void cars_draw(std::vector<Moving>& out, float share);  // render thread; share of the way from the last tick but one
} }
