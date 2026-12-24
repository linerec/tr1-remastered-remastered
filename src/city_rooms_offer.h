// What the action key means in a room: whatever she faces most squarely. By itself, for test/rooms_offer_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace trmod { namespace city { namespace offer {
struct Facing {
    int use = -1;
    bool person = false, first = false;                     // somebody's face; first: before everything else
    float off = 9, metres = 9;                              // from her facing, radians; and how far
};
inline float off_by(float yaw, float dx, float dz) {        // yaw: 0 along z, turning to x
    return std::hypot(dx, dz) < .05f ? 0.f : std::fabs(std::remainder(std::atan2(dx, dz) - yaw, 6.2831853f));
}
// Fans of eleven degrees. What has the key already keeps it a little beyond its own, so that it does not flicker.
inline int fan(const Facing& a, int held) { return a.first ? -1 : int((std::max)(0.f, a.off - (a.use == held ? .12f : 0.f)) / .2f); }
inline bool before(const Facing& a, const Facing& b, int held) {
    const int fa = fan(a, held), fb = fan(b, held);
    if (fa != fb) return fa < fb;
    if (a.person != b.person) return a.person;              // who looks somebody in the face means him
    if (a.metres != b.metres) return a.metres < b.metres;
    return a.use < b.use;
}
// Where somebody has to hand it to her.
inline bool by_hand(const std::string& use) {
    if (!use.compare(0, 2, "h_")) return true;              // a place names it so itself
    for (const char* q : {"tea", "chips", "bar", "lt_change", "coffee_d", "ck_tea", "ck_coffee", "ck_cake", "pd_hand", "cs_treat"}) if (use == q) return true;
    return false;
}
// The number others hold is good in its own room only.
inline int number(int room, int use) { return (room + 1) << 8 | use; }
inline bool number(int n, int& room, int& use) { room = (n >> 8) - 1; use = n & 255; return n > 255; }
} } }
