// Kingsmere no. 7. Machine units, barrel along +x, y up, winding key on +z.
// Assemble Body at identity, Drum about +z at drum, Folded or Open at mouth.
// Flight: grapnel origin is the rope eye. All angles radians.
#pragma once
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "machine_kit.h"
#include "rescue.h" // JOY rescue
#include <mutex>
#pragma pop_macro("min")
#pragma pop_macro("max")

namespace trmod { namespace hook_model {
using kit::V3;
constexpr V3 mouth{124,0,0}, right{-51,-37,0}, left{73,-24,0}, drum{6,-40,0};
enum Part { Body, Drum, Folded, Open, Case, Glass, Note, BellPull, Beacon, Station, Digit, Parts=Digit+10 }; // JOY rescue
kit::Mesh make(Part part,int lod=0); // 0 near, 1 middle, 2 far
constexpr int width=2048,height=1280;
std::vector<uint32_t> paint(bool korean=false,const wchar_t* pack=nullptr); // RGBA for kit::PRINT
// From the rope control tick. In level coordinates (y down), including in town.
// Publish each tick in use, {} when finished. Museum draws the stowed one itself.
struct Pose {
    bool held=false, away=false, open=false;
    V3 palm{}, aim{0,0,1}, up{0,-1,0}, eye{}, flight{0,0,1};
    float spin=0;
};
struct Channel {
    std::mutex lock;
    Pose pose;
};
inline Channel& channel(){static Channel c;return c;}
inline void publish(const Pose& p){auto& c=channel();std::lock_guard<std::mutex> guard(c.lock);c.pose=p;}
inline Pose read(){auto& c=channel();std::lock_guard<std::mutex> guard(c.lock);return c.pose;}
// Tell the museum of releases and successful catches. Call from the control thread.
// bite: point struck in level coordinates, including in town (x,y,z in units).
constexpr V3 bell{112.26f*1024,-9790,80.79f*1024}; // ring below the south sill
// The belfry openings are view portals. Both halves leave 452 units clear.
// A point on the south arch to shoot out to from the ledge; the pulley's
// hand ring below it (bell) can also be reached from the churchyard.
constexpr V3 sheave{112.26f*1024,-11139,80.94f*1024};
constexpr V3 ridge{119*1024,-7936,82.5f*1024},clock{77394,-1995,48077};
void fired();
void bite(V3 point);
} }
