// One of these on the control thread. Metres in S for both rooms of the Square,
// room metres at High Street and in the carriage. No game or drawing dependencies.
#pragma once
#include "city_deep_plan.h"
#include "city_people.h"
#include <memory>

namespace trmod { namespace city { namespace deep {
struct Travel;
struct Point { float x = 0, y = 0, z = 0; };
struct Visit {
    const Travel* travel = nullptr;
    Room room = Hall;                  // Hall and Deep share a single population
    double clock = 0;
    float hour = 8.2f;
    int day = 1, weekday = 1;          // 0 Sunday
    unsigned seed = 97;
    Point lara{1000,0,0};
    float midnight = -1;               // elapsed seconds, negative outside the one visit
    bool outside = false;              // eyes behind the lattice
    bool glad = false;                 // the lamps of that train are lit, and one passenger knows her
    int line = 0, serial = 0, coach = 1; // Ride
};
struct Frame {
    // Origin of S (or of High/Ride), in city units. Along is House::along.
    // With the default, Person positions are in metres, axes unchanged.
    Point o;
    float ax = 1, az = 0, scale = 1;
    bool city = false;
    void house(Room room, const float* origin, const float* along);
};
struct Extra { const char* name; Point p; float yaw; int who; Point step{}; }; // who: index in people, -1 free; step: how far it came this tick
struct Cue { const char* sound; const char* strip; Point p; double clock; };
struct Trace {
    unsigned id;
    Room room;
    Point p;
    int line, serial;                  // line -1 away from a car
    const char* story;
    float carried;                     // metres signed along x this tick, belt or car
    bool flow;                         // intends to walk (excludes waits)
    bool chair, ladder, threshold, belt, ascending;
    int trainLine;                     // also valid while crossing the sill
};
struct Footfall { float at; Point p; };
constexpr int kFeet = 24*7;
Footfall footfall(int n, int line);
float car_sink(float since);            // metres down
struct Night {
    float lattice = 0, sink = 0;
    int line = -1;
    Train train;
    Point paper;
    float turn = 0;
};
struct Folk {
    Folk();
    ~Folk();
    Folk(const Folk&) = delete;
    Folk& operator=(const Folk&) = delete;
    // Link people_look, people_wears and people_pace (test and plan supply stand-ins).
    // Call once per control tick after people_open. Append people to the room list.
    void step(const Visit& v, const Frame& frame = {});
    std::vector<Person> people;
    std::vector<Trace> trace;           // same order
    std::vector<Extra> things;
    std::vector<Cue> cues;              // edges only
    Night night;
    const char* scene[3] = {};
private:
    struct Work;
    std::unique_ptr<Work> work;
};
} } }
