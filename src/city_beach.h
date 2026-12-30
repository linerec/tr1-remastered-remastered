// The bathing beach. Blocks in the plan, metres travelled, clock hours for appointments.
#pragma once
#include "tide.h" // JOY tide
#include <cstdint>
#include "city_steps.h"

namespace trmod::beach {
struct UV {
    float u, v;
    UV operator+(UV b) const { return {u+b.u,v+b.v}; }
    UV operator-(UV b) const { return {u-b.u,v-b.v}; }
    UV operator*(float k) const { return {u*k,v*k}; }
};
constexpr float K = 434.f/1024, hourSeconds = 180;
float distance(UV a, UV b);
float wall(float v);
UV groyne(int i, float along);
float clearance(UV p);
float tide(float hour);                        // metres above built water
struct Day {
    int date;
    float hour, warmth, rain, wind;
    bool holiday;
};
float water_at(float x,float z);                // local surface, city units, y up
using Local=bool(*)(float x,float z,float& y);    // the running water of swash.h; false outside its grid
void water_from(Local f);
int capacity(Day d);
enum Party { Family, Friends, Pensioners };
enum From { Coach, Car, Town, Hotel };
enum Errand { Home, Ice, Toilets, Sea };
struct Path {
    UV points[18];
    float at[18], length;
    int n;
    void add(UV p);
    void end(UV target);
    UV walk(float metres, float& yaw) const;
};
struct Group {
    uint32_t seed;
    Party party;
    From from;
    int stair, count, first;
    float arrive, pack, pace, angle, depth, side;
    UV pitch;
    const char* purpose;
    Path way, dip, ice, loo;
};
struct Stops {
    UV counter{329.32f,53.27f};
    UV loo{323.87f,30.67f};
};
struct Plan {
    Group group[72];
    int n, people;
    void make(int date,Stops stops={});
};
// Short outings share the same stairs, but go straight down to the tide.
Group excursion(const Plan& p,int index,int date);
enum Phase { Away, Arriving, Spread, Camp, Out, Queue, Back, Fold, Leaving };
struct Visitor {
    UV p;
    Phase phase;
    Errand errand;
    float yaw, metres, since;
};
Visitor visit(const Group& g, int member, Day d, int limit);
Visitor escape(const Group& g, int member, Day when, int limit, float seconds);
struct Near { float x,y,z; const char* purpose; float yaw; bool small,sits; };
struct Fence {float x,y,z,yaw,half,deep;};
struct Neighbours {
    Near body[12];
    Fence fence[8];
    int n,m;
};
void nearby(float x,float y,float z,float reach,Neighbours& group);
struct Crossing { float x,z,vx,vz; };
struct Report {
    Near folk[224];
    Crossing feet[64];
    Fence fence[144];
    int n, crossing, walls;
};
struct Lara { float x,y,z,yaw; };
Lara eye();
void publish(const Report& r);
int step(Lara l, Crossing* feet);
const char* purpose(float x, float y, float z, float reach);
}
