// Control side of the closed rooms. P and Motion use city axes and units.
#pragma once
#include "city_wild.h"
#include "city_rooms_gl.h"
#include "city_walls.h"

namespace trmod { namespace city { namespace wild {
struct P {
    float x, y, z;
    P operator+(P q) const { return {x+q.x,y+q.y,z+q.z}; }
    P operator-(P q) const { return {x-q.x,y-q.y,z-q.z}; }
    P operator*(float t) const { return {x*t,y*t,z*t}; }
};
struct Motion {
    P from{}, to{};
    float yaw = 0;
    P vector(P p) const;
    P point(P p) const { return to + vector(p-from); }
};
enum Kind { Slide, Turn, Swing, Level, Crumble, Flow, Rough, Slope };
struct Row {                        // WORK of rooms.py, metres of a room
    char name[16];
    int room, kind;
    P lo, hi, a, b, axis;
    float angle, yaw, seconds, length;
};
static_assert(sizeof(Row) == 100, "WORK");
struct Step {
    struct Noise { P p; bool warning, plate; } noise[4]{};
    int sounds=0;
    float speed=0;
    Motion move;
    int room = -1;
    bool cut = false, reset = false, splash = false, carried = false;
};
using HouseAt = const rooms::House* (*)(int);
using Passage = int (*)(int from, int to, bool forward); // destination, or -1: shut
using Missing = int (*)(int from, const char* next);
void open(const rooms::File& file, HouseAt house, Missing absent = nullptr);
void passages(Passage pass);
void restore(int room,const char* name,float position);
bool tip(const char* name, P& local);
void revolve(const char* name, bool stop);
void close();
bool contains(const rooms::Plan& plan, float x, float y, float z);
Step step(int room, P feet, bool grounded, int grip = -1);
const std::vector<cityphys::walls::Outline>& boxes();
void dress(std::vector<roomgl::Extra>& extras, std::vector<roomgl::Screen>& screens);
float pace();
bool wet(P feet);
struct Water {
    float surface = -1.e9f, bed = -1.e9f;    // city y
    P drift{};                               // city units per tick
    bool deep(float bottom) const { return surface-(std::max)(bed,bottom) > .9f*rooms::kMetre; }
    P swim(P d) const {
        const float distance=hypotf(d.x,d.z);
        const float k=1.3f*rooms::kMetre/30.f;
        if (distance>k) { d.x*=k/distance; d.z*=k/distance; }
        return d+drift;
    }
};
bool water(P p, Water& out);
void swimmer(int status, int air);
bool limited();
bool rough(P p);
bool slope(P p, int8_t& tx, int8_t& tz);
bool gone(P lip);
void weight(P lip);
using Cable = void (*)(void*, P, P, int);
void cables(void* context, Cable visit);
bool sound(int id);
bool hookable(unsigned kind);
void report(const char* what, void (*print)(const char*, ...));
void limits(float& low, float& high);
bool follow(int index, Motion& motion);  // negative building numbers are works
int chain(P hand, P& pivot, float& length);
void swing(int index, P hand);
} } }
