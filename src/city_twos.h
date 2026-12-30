// Kingsmere's motorcycles, mopeds and bicycles as something to ride: which one is near, how it is made, where its rider
// holds on (laras_home/city/drive.py, section TWOS), and the one she rides drawn from its parts. The riding itself is
// two_wheels.inl of bike.cpp. Level coordinates, y down.
#pragma once
#include <cstdint>
#include <vector>

#include "city_gl.h"

namespace trmod { namespace city {
// Places about the ground between the wheels: x to the rider's right, y down, z ahead; of a pair the right one.
struct TwoKind {
    char name[24] = {};
    float seat[3] = {}, grip[3] = {}, peg[3] = {}, foot[3] = {}, head[3] = {}, crank[3] = {};   // head: on the steering axis
    float rake = 0, lean = 0;           // the steering axis from upright; how far it leans to the left on its stand
    float radius = 0, axle = 0, mass = 0;   // of a tyre; half the way between the wheels; kg
    bool pedals = false, helmet = false;                // peg turns about crank then
};
struct TwoNear {
    int thing = -1, kind = -1;
    float x = 0, y = 0, z = 0, yaw = 0, roll = 0;       // roll: + to its right
    float side = 0, ahead = 0, away = 0;                // where she is: right of it, ahead of its middle; from its middle line
    bool lying = false;
};
// Control thread. car_take() and car_park() of city_cars.h take them out of the town and put them back.
bool two_near(float x, float y, float z, float reach, TwoNear& out);
bool two_kind(int kind, TwoKind& out);

struct TwoShown {                       // the one she rides, as of the last tick and the one before
    int thing = -1;
    float p[3] = {}, p0[3] = {}, yaw = 0, yaw0 = 0, pitch = 0, pitch0 = 0, roll = 0, roll0 = 0;
    float front = 0, front0 = 0, rear = 0, rear0 = 0;   // its wheels' turn
    float steer = 0, steer0 = 0, crank = 0, crank0 = 0, stand = 1, stand0 = 1;     // steer + to the right; stand 1 down
    uint32_t flags = 0;                 // as Driven's
    bool ground = true;
    float scale = 1;
    float glance0 = 0, glance = 0, foot0 = 0, foot = 0;
    bool helmet = false, courier = false;
};
void two_draw(std::vector<Moving>& out, const TwoShown& d, int kind, uint32_t tint, uint32_t seed, float f);
void two_show(const TwoShown* it);      // nullptr: none
void twos_draw(std::vector<Moving>& out, float share);  // render thread
} }
