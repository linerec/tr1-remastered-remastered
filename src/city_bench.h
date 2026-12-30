#pragma once
#include <cstdint>

// She sits down on the benches of the town and gets up again. JOY bench
namespace trmod { namespace city { namespace bench {
struct Seat {
    float x, y, z;          // middle of the bench on the ground, city units, y up
    float outX, outZ;       // the way one looks who sits there
    float front;            // from the middle to the front edge
    float half;             // from the middle to each arm
    int full = -1;          // where the caller knows who sits on it: bit 0 its middle, 1 and 2 its ends, kEnd from the middle. -1: look at the people
};
constexpr float kEnd = .43f * 434;
bool offers(const Seat& s, const float her[3]);      // she stands in front of it or beside its end, and somewhere on it is free
void sit(const Seat& s, uint8_t* item, int cabin = -1, int which = 0);      // cabin, which: a bench that rides along (ropeway.h)
bool riding(int& cabin, int& which, float& along);       // she sits on a bench that rides along: so far from its middle
bool busy();
bool owns(uint8_t* item);
void before(uint8_t* item, bool allowed);
void after(uint8_t* item);
} } }
