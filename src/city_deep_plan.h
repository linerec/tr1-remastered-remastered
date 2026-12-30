// The big stations under Kingsmere: measures, trains and hours that the builder (laras_home/city/places_deep.py), the
// people (city_deep_folk.cpp) and the game share. Metres and seconds. Nothing here knows of a card or of the engine.
#pragma once
#include <cmath>
#include <cstdint>

namespace trmod { namespace city { namespace deep {
inline float clamp(float x, float a = 0, float b = 1) { return x < a ? a : x > b ? b : x; }
inline float ease(float x) { x = clamp(x); return x * x * (3 - 2 * x); }

// Station Square has a frame of its own, S: x to the right as one comes from the street, y up, z back towards the street;
// 0 is the middle of the floor of the hall. A room's own frame has the same axes, its front wall at z = 0 and all of it
// behind that, z < 0; so S = room + from[].
enum Room { Hall, Deep, High, Ride, South, Sea, Ocean, Dock, Back, kRooms };
constexpr const char* kName[kRooms] = {"kd_hall", "kd_deep", "kd_high", "kd_ride", "kd_south", "kd_sea", "kd_ocean", "kd_dock", "kd_back"};
constexpr float kFrom[2][3] = {{0, 0, 31.35f}, {0, -17.f, 17.35f}};               // Hall and Deep in S
constexpr float kSize[kRooms][3] = {{62, 62, 27}, {64, 34, 16}, {64, 15, 7.2f}, {15.4f, 2.76f, 2.5f},
    {64,52,34}, {64,34,12}, {64,44,18}, {64,50,24}, {64,11,6}};     // w d h

// ---- the hall
constexpr float kWall = 28, kRail = 22.5f, kTier[3] = {0, 5.2f, 10.4f};           // radius of its wall, of the galleries' rail; floors
constexpr float kPit[4] = {-15, 15, -7, 7};                                       // the opening in its floor: x0 x1 z0 z1
constexpr float kGates = 19.5f;                                                   // the line of barriers: x, over z -7 to 7
// ---- moving stairs: three beside each other along x, from the hall's floor down to the island
constexpr float kStairTop = 14.7f, kStairFoot = -14.7f, kStairZ[3] = {-1.75f, 0, 1.75f}, kStairPace = .72f;   // m/s along x; 0 goes down, 2 up, 1 by the hour
// ---- the platforms of the square: an island between two lines and a side platform beyond each
constexpr float kFloor = -17, kIsland = 8.4f, kTrack = 10.1f, kSide = 11.8f, kFar = 17;                // |z|
// ---- High Street, in the frame of its room
constexpr float kHighTrack = -13.1f, kHighEdge = -11.4f, kHighWall = -4.6f, kBay[2] = {-17.8f, 4.84f};       // where the bay of the lift opens: its middle, half its width
// ---- a train: four cars; doors at +-kDoor from the middle of each, on both sides
constexpr int kCars = 4;
constexpr float kCar = 15.6f, kCarWide = 2.76f, kCarFloor = .06f, kDoor = 4.1f, kDoorWide = 1.5f;     // its floor is level with the platform but for this
constexpr float kRideMiddle = -1.73f;       // kd_ride: the middle of its floor, in the room's z
inline float car(int i) { return (i - 1.5f) * kCar; }

// ---- a day. hour: 0 to 24
inline bool shut(float hour) { return hour >= 22 || hour < 5.5f; }                // gates down, nobody on a platform
inline float bustle(float hour, bool sunday) {                                    // of a full station, 0 to 1
    constexpr float at[][2] = {{0, 0}, {5.5f, .05f}, {6.5f, .28f}, {7.4f, .75f}, {8.2f, 1}, {9, .82f}, {10, .38f}, {12, .30f}, {13, .36f}, {15, .28f},
                               {16.3f, .62f}, {17.4f, 1}, {18.5f, .78f}, {19.5f, .42f}, {20.5f, .20f}, {21.3f, .08f}, {21.9f, .02f}, {22, 0}, {24, 0}};
    float r = 0;
    for (int i = 0; i + 1 < int(sizeof at / sizeof *at); ++i)
        if (hour >= at[i][0] && hour <= at[i + 1][0]) r = at[i][1] + (at[i + 1][1] - at[i][1]) * (hour - at[i][0]) / (at[i + 1][0] - at[i][0]);
    return sunday ? r * .45f : r;
}

// ---- trains. A line's clock runs in seconds of play and never by the picture.
constexpr float kEvery = 96, kStop = 13, kOpen = 14.2f, kClose = 36, kGo = 39.5f, kGone = 55, kPull = 1.08f;
struct Train {
    bool there = false;                 // anything of it to be seen
    float x = 0;                        // its middle, along the platform; it comes from -x and leaves to +x, or the other way
    float speed = 0;                    // m/s
    float door = 0;                     // 0 shut, 1 open
    int serial = 0;                     // another number, other passengers
    float phase = 0;                    // seconds of this train's visit
    bool ghost = false;                 // the one of midnight
};
// Even tracks run towards Docklands. The other bore at High Street is one flight below.
struct Stop { const char* name; Room room; const char* hall; int seconds; const char *at, *next; };
constexpr Stop stops[] = {
#include "city_deep_stops.inl"
};
constexpr int kStops = sizeof stops / sizeof *stops, kLines = 2*kStops;
constexpr int onward(int l) { return (l + (l%2 ? kLines-2 : 2))%kLines; }
constexpr int stretch(int l) { return (l%2 ? onward(l) : l)/2; }
constexpr Room platform(int l) { return l == 3 ? Back : stops[l/2].room; }
inline int firstLine(int room) {
    if (room == Back) return 3;
    for (int i=0; i<kStops; ++i) if (stops[i].room == room) return i*2;
    return 0;
}
inline int lastLine(int room) { return firstLine(room)+(room==High || room==Back ? 1 : 2); }
constexpr double offset(int l) {
    double n = l%2 ? 48 : 0;
    for (int i=l%2 ? kLines-1 : 0; i!=l; i=onward(i)) n += kGo-kStop+stops[stretch(i)].seconds;
    return n;
}
static_assert(offset(10)+kGo-kStop+stops[5].seconds == 5*kEvery, "the outside train must have a path back");
inline Train run(int line, double clock) {
    Train t;
    const double c = clock - offset(line) + 96000.;
    t.serial = int(std::floor(c / kEvery));
    t.phase = float(c - t.serial * double(kEvery));
    const float a = kStop - t.phase, b = t.phase - kGo;
    float x = 0;
    if (a > 0) { x = -.5f * kPull * a * a; t.speed = kPull * a; }
    else if (b > 0) { x = .5f * kPull * b * b; t.speed = kPull * b; }
    t.x = line%2 ? -x : x;
    t.there = t.phase < kGone;
    t.door = ease((t.phase - kOpen) / 1.1f) * ease((kClose - t.phase) / 1.1f);
    return t;
}
// The last train is the one that set out before ten. The game settles that once for every train (Travel::runs); this is for
// whoever has nothing but the hour, and the town's clock runs twenty to one.
inline bool runs(const Train& t, float hour) { const float began = hour - t.phase * 20.f / 3600; return !shut(began < 0 ? began + 24 : began); }
inline Train train(int line, double clock, float hour) {
    Train t = run(line, clock);
    if (!runs(t, hour)) { t.there = false; t.speed = t.door = 0; }
    return t;
}
// The one of midnight: since = seconds since the clock struck twelve. Slower than any other; no lamp but its own.
constexpr float kGhostStop = 24, kGhostOpen = 28, kGhostClose = 66, kGhostGo = 72, kGhostGone = 104;
inline Train ghost(float since) {
    Train t;
    t.ghost = true; t.phase = since; t.serial = -1;
    const float a = kGhostStop - since, b = since - kGhostGo;
    float x = 0;
    if (a > 0) { x = -.5f * .34f * a * a; t.speed = .34f * a; }
    else if (b > 0) { x = .5f * .34f * b * b; t.speed = .34f * b; }
    t.x = x;
    t.there = since >= 0 && since < kGhostGone;
    t.door = ease((since - kGhostOpen) / 2.6f) * ease((kGhostClose - since) / 2.6f);
    return t;
}
} } }
