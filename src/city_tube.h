// A walk on the Lantern Line. Stretch numbers 1..5, bore 0 out, 1 back.
// The station and tunnel clocks are the same clock, in seconds of play.
#pragma once
#include "city_deep.h"

namespace trmod { namespace city { namespace deep {
struct TubeTrain {
    int line = -1;                          // departing line, as in Travel
    float x = 0, speed = 0;                 // nose, signed metres per second
    bool there = false;                     // including the approaches seen out of the bore
    float rear = 0, z = 0;
    bool empty = false;
};
int tube_number(const char* room);
float tube_level(int number, float x);      // the rail bed is .82 below this
TubeTrain in_tunnel(const Travel& t, int number, int bore);
float tube_seconds(const Travel& t, int number, int bore, float x);  // next nose, infinity out of service
float tube_draught(const Travel& t, int number, const Spot& p);        // along x, -1 .. 1
constexpr float kSing = 9, kWind = 6, kGleam = 4;

struct TubeShelf {
    unsigned finds = 0;
    bool key = false, cabin = false, points = false;
    bool offers(const char* name) const;
    const char* take(const char* name);
};
void tube_mood(const Travel& t, int number, float& lamps, float& day);
void dress_tube(const Travel& t, int number, const TubeShelf& shelf, std::vector<Put>& out);
} } }
