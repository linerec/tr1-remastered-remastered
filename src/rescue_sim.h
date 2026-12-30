// Forty-two. Metres from the throwing place, east, up, north. 30 Hz.
#pragma once
#include "tide_bay.h" // JOY tide
namespace trmod { namespace rescue {
inline float sea(float z) { return tide::water(344.05f,120.72f+z*434/1024)/434; }
constexpr float step=1.f/30, swell=5.6f;
struct Point {
    float x=0,y=0,z=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y,z+b.z}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y,z-b.z}; }
    Point operator*(float n) const { return {x*n,y*n,z*n}; }
};
inline Point mix(Point a,Point b,float t) { return a+(b-a)*t; }
float ease(float x);
enum Stage { Waiting, Flying, Reeling, Caught, Messenger, Hawser, Haul, Alongside, Ashore };
struct Boat {
    Point centre;
    float yaw,pitch;
    Point on(float along,float above,float across=0) const;
};
struct Sim {
    Stage stage=Waiting;
    bool drill=false, clear=false, rising=false, pulling=false;
    float wind=18, time=0, age=0, distance=0, best=0, smoke=0;
    float work=0, brought=0, effort=0, strain=0;
    float last=0, stroke=0;
    int misses=0;
    Point start{}, velocity{}, end{}, grip{};
    Boat boat() const;
    void leave();
    bool shoot(Point origin,Point direction);
    bool covers(Point origin,Point direction) const;
    Point line(float fraction) const;
    void tick(bool action);
private:
    void enter(Stage next);
    void fly();
};
} }
