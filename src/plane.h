// One airframe. Coordinates in strip metres, +z through the nose, left is port.
#pragma once
#include "strip.h"

namespace trmod { namespace plane {
using kit::V3;
using kit::Mat;
enum Phase { Absent, Approach, Roll, Pivot, Taxi, Cooling, Parked, Departing };
constexpr float wheel=1.63f, engine=3.26f, prop=1.37f, sill=1.12f, hatch=-2.45f, cabin=1.09f;
constexpr float run=8.5f, turn=run+2.56f, stop=turn+6, stand=stop+5;
constexpr V3 gear[3]={{-wheel,0,0},{wheel,0,0},{0,0,4.54f}};
struct Machine {
    Phase phase=Absent;
    float elapsed=0;
    V3 grip() const {
        float a=std::clamp((elapsed-34.3f)/.7f,0.f,1.f);
        return kit::lerp({-1.21f,sill+.94f,hatch+.85f},{-1.46f,sill+.52f,hatch+.64f},a*a*(3-2*a));
    }
    bool ticket() const { return phase==Departing && elapsed>=35; }
    float t=0, yaw=0, pitch=0, roll=0, spin=0, rpm=0, slide=0, speed=0;
    float rough=0, dodge=0, lane=0, wind=0, stepHeight=0;
    V3 p;
    V3 tracks[2][96];
    int marked=0;
    Mat axes() const { return kit::move(p)*kit::ry(yaw)*kit::rx(-pitch)*kit::rz(roll); }
    Mat flat() const { return kit::move(p)*kit::ry(yaw); }
    V3 relative(V3 a) const { return kit::ry(-yaw)(a-p); }
    V3 doorstep() const { return flat()({-2.66f,stepHeight-p.y,hatch}); }
    bool braking() const { return (phase==Roll && t>.7f && t<6.6f) || (phase==Departing && speed<-.5f); }
    void come(int missing,int crooked,float start=-21);
    void landing(const country::Field&,float dt,V3* person);
    bool keep_clear(V3& a) const;
    float floor(V3 a,float plain) const;
    float sight(V3 from,V3 to) const;   // how much of the way from a passenger to there the airframe leaves open, 0 .. 1
};
enum Trip { None, Out, Back };
struct Flight {
    Trip way=None;
    int ticks=0;
    float fog=.74f;
    void start(Trip direction,Machine& b);
    bool advance(Machine& b,const country::Field& f,bool skip);
    float bank() const { float a=std::clamp((ticks/30.f-13)/5,0.f,1.f); return way==Out?a*a*(3-2*a):0; }
    V3 seat(const Machine& b) const { return b.axes()({-.98f,sill+.12f,hatch+.43f}); }
};
// The quest takes the latch once, after the passenger is safely on the ground again.
inline std::atomic<bool> departed{false},returning{false};
inline bool away() { return departed.exchange(false); }
inline void home() { returning=true; }
inline Machine image,before;                             // of this tick and of the last
// share: of the way from the last tick to this one, as the engine draws all that moves.
inline Machine between(const Machine& a,Machine b,float share) {
    if(share>=1 || a.phase!=b.phase || kit::length(b.p-a.p)>30) return b;
    auto mix=[&](float x,float y) { return x+(y-x)*share; };
    auto turn=[&](float x,float y) { return x+remainderf(y-x,2*strip::pi)*share; };
    b.p=a.p+(b.p-a.p)*share;
    b.yaw=turn(a.yaw,b.yaw); b.pitch=turn(a.pitch,b.pitch); b.roll=turn(a.roll,b.roll);
    if(fabsf(b.spin-a.spin)<3) b.spin=mix(a.spin,b.spin);
    b.slide=mix(a.slide,b.slide); b.rpm=mix(a.rpm,b.rpm); b.elapsed=mix(a.elapsed,b.elapsed);
    return b;
}
inline Machine read(float share=1) {
    std::lock_guard<std::mutex> lock(strip::guard);
    return between(before,image,share);
}
bool door(float p[3],float& yaw); // bottom of ladder, level units, radians facing out
} }
