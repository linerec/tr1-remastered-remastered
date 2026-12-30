#pragma once
#include "beasts.h"
#include <algorithm>
#include <cmath>

namespace trmod::city::beasts {
constexpr int limit=48, plates=8, roost=36, maxDraw=limit+plates+1+roost;
enum { Hole=kKinds, Tokens, Folded, meshes };
constexpr float pi=3.14159265f;
struct V {
    float x=0,y=0,z=0;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float k) const { return {x*k,y*k,z*k}; }
};
inline V read(const float* p) { return {p[0],p[1],p[2]}; }
inline float dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float len(V a) { return sqrtf(dot(a,a)); }
inline V unit(V a) { return a*(1/(std::max)(.0001f,len(a))); }
inline V flat(V a) { return {a.x,0,a.z}; }
inline V front(float a) { return {sinf(a),0,cosf(a)}; }
inline V up(float h) { return {0,h,0}; }
inline V side(V a) { return {a.z,0,-a.x}; }
inline float sat(float x) { return std::clamp(x,0.f,1.f); }
inline float ease(float x) { x=sat(x); return x*x*(3-2*x); }
inline V mix(V a,V b,float k) { return a+(b-a)*k; }
enum Clip { Stand, Walk, Reach, Stagger, Sweep, Punch, Down, Rise, Sit, ClipTicket, Loom, Stride, Back, Stab, Turn, Reel, Unfold, Fall, kClips };
struct Pose {
    Kind kind=Coat;
    int extra=0;
    Clip act=Stand, before=Stand;
    V p;
    float yaw=0, age=0, time=0, last=0, blend=1;
    float hem[2]{}, cuff[2]{}, folded=0, hung=0, roll=0, gape=0, glow=0;
    float phase=0, opening=0, pitch=0, level=0;
    float lag[16]{}, sniff=0;
    V spine[24]{};
};
// The mark is on clear floor in front of the bench, facing the track.
inline V seat(float yaw,float fold) {
    return (up(.487f)-front(yaw)*.57f)*ease(fold);
}
struct Picture { int room=-1, count=0; Pose pose[maxDraw]; };
void hang(Picture& out,V hook);
const float* bowWave(int room);  // render thread, room metres
void picture(Picture& out);      // copy under the control thread's lock
#ifdef BEAST_VIEW
void preview(const Picture&);
#endif
}
