// One State per walker. Call step before movement, once at 30 Hz. City units,
// y up, heading (x,z) normalized or zero. Keep native air motion unless launch.
// On launch apply up before gravity. Clear State on a warp or change of owner.
#pragma once
#include <cmath>

// For town obstacles also include stride_path.inl and call guide(path,walk)
// just before the dry grounded slide. Keep a Path alongside each State.

namespace trmod { namespace stride {
constexpr int kTumble=27;            // ticks of the roll out of a fall (grace.cpp draws it over as many)
struct Input {
    float x=0, z=0, y=0, speed=0;       // push, feet, incoming horizontal speed
    bool air=false, jump=false, walk=false, dash=false;
    bool help=true, full=true;           // full=false leaves native ground movement
    float factor=1.6f, slope=0;          // rise over run
    int matter=0;                       // cityphys::Matter
    bool wet=false;
    bool hillside=false; // JOY grid
    bool roof=false;                    // JOY try: pitched roof under the braking foot
};
struct Wish {
    float dx=0, dz=0, up=0, speed=0;
    bool launch=false, roll=false, land=false;
    int recovery=0; // hand plant ticks remaining
    float bend=0;
    int takeoff=0;                      // native animation
};
#include "stride_ice.inl" // JOY winter
struct State {
    Glide glide; // JOY winter
    bool longJump=false;                // JOY try: spent on the first free air step
    bool held=false, ground=false, flying=false;
    int memory=0, grace=0;
    float v=0, x=0, z=1, brake=0, turn=0, push=0, scale=1;
    int stopping=0, duration=0, pivot=0, cut=0;
    float peak=0, impact=0, arrival=0;
    int tumble=0, hands=0, knees=0;
    float phase=0;                      // 0..22, running frame
};
inline int foot(float phase) { return phase>=11.f ? 16 : 18; }
inline float grip(const Input& i) {
    if (i.matter==4 || i.matter==5) return .8f;  // sand, snow
    if (i.roof) return i.wet ? 1.3f : 1.09f; // JOY try
    if (i.matter==3) return i.wet ? 1.f : .91f; // JOY try: turf gives under the heel
    return i.wet && (i.matter==0 || i.matter==1 || i.matter==8 || i.matter==9) ? 1.3f : 1.f;
}
inline void pace(State& s,const Input& i,Wish& w,bool moving) {
    if (i.matter==ice) return skate(s,i,w,moving); // JOY winter
    const float old=s.v;
    s.turn=0;
    if (!moving) {
        s.pivot=s.cut=0;
        if (!s.stopping && old>0) {
            s.brake=old;
            const float ticks=old>54 ? 11.f : old>28 ? 7.f : 5.f;
            s.scale=grip(i);
            s.duration=int(std::lround(ticks*s.scale));
            s.stopping=s.duration;
        }
        if (s.stopping) {
            const float t=1-float(--s.stopping)/float(s.duration);
            // Keep most of the first step and plant on the last.
            const float power=s.brake>54 ? 2.1f : 2.75f;
            // A fractional stopping tick belongs to the surface, even
            // though the last plant must fall on an integer tick.
            const float base=s.brake>54 ? 11.f : s.brake>28 ? 7.f : 5.f;
            const float trim=((base*s.scale-s.duration)*power/(power+1)+.5f*(1-s.scale));
            const float shape=6*t*(1-t)*s.duration/(s.duration*s.duration-1);
            s.v=s.brake*(1-std::pow(t,power)+trim*shape);
        }
    } else {
        const float dot=s.x*i.x+s.z*i.z,side=s.z*i.x-s.x*i.z;
        const float grade=i.hillside ? 1.f-std::fmin(.28f,std::fmax(-.09f,i.slope*(i.slope>0?.42f:.19f))) :
                          i.slope>.08f ? .85f : i.slope<-.08f ? .95f : 1.f;
        const float top=(i.walk ? 26.f : i.dash ? 47.f*i.factor : 47.f)*grade;
        s.stopping=0;
        if (old>5) s.turn=std::atan2(side,dot);
        if (s.pivot>4 && dot>=-.50001f) s.pivot=0;
        if (dot<-.50001f && old>16 && s.pivot<=4) { s.pivot=8; s.cut=0; }
        if (s.pivot>4) {
            s.v=old*float(s.pivot-5)/float(s.pivot-4);
            --s.pivot;
        } else {
            if (dot<.49999f && dot>=-.50001f && old>20) s.cut=5;
            s.x=i.x; s.z=i.z;
            if (s.pivot) { s.v=top*(5-s.pivot)*.25f; --s.pivot; }
            else if (s.cut) { s.v=top*.75f; --s.cut; }
            else if (old<top) s.v=std::fmin(top,old+top*(old==0 ? .35f : .131f));
            else s.v=std::fmax(top,old-9);
        }
    }
    s.push=s.v-old;
    w.speed=s.v;
    w.dx=s.v*s.x; w.dz=s.v*s.z;
}
inline Wish step(State& s,const Input& i) {
    Wish w;
    if (i.matter!=ice && s.glide.on) { s.glide={}; s.stopping=0; } // JOY winter
    const bool carry=s.longJump; // JOY try
    s.longJump=false;
    const bool edge=i.jump && !s.held;
    s.held=i.jump;
    if (!i.help) s.memory=s.grace=0;
    if (i.air && s.ground && i.help) s.grace=4;
    s.ground=!i.air;
    const bool moving=i.x*i.x+i.z*i.z>.01f;
    if (i.air) {
        s.arrival=i.speed;
        s.peak=s.flying || s.grace ? std::fmax(s.peak,i.y) : i.y;
        s.flying=true;
        s.hands=s.knees=s.tumble=0;
    }
    const bool late=i.air && s.grace && edge;
    const bool early=!i.air && s.memory;
    if (late || early || (i.full && edge && !i.air)) {
        w.launch=true;
        const bool run=i.speed>30 || (late && (moving || s.v>0));
        w.takeoff=run ? foot(s.phase) : moving ? 76 : 91;
        w.up=run || moving ? 94.f : 104.f;
        w.speed=run ? 75.f : moving ? 50.f : 2.f;
        // JOY try: only a planted dash with a full run-up. Keep the takeoff command.
        s.longJump=i.full && i.dash && moving && !i.walk && !i.air && i.speed>=70 && s.v>=70 &&
            s.x*i.x+s.z*i.z>.94f;
        s.grace=s.memory=0;
        s.ground=false;
        s.flying=true;
        if (moving) { s.x=i.x; s.z=i.z; }
        s.peak=i.y;
        s.hands=s.knees=s.tumble=0;
    } else {
        if (s.grace) --s.grace;
        if (s.memory) --s.memory;
        if (i.air && edge && i.help) s.memory=6;
        if (!i.air && s.flying && i.full) {
            w.land=true;
            s.impact=(s.peak-i.y)/434;
            const float in=s.v>0 ? std::fmin(s.v,s.arrival) : std::fmin(s.arrival,75.f);
            if (s.impact>5) { s.hands=15; s.v=0; }
            else if (s.impact>=3 && moving) { s.tumble=kTumble; s.v=.85f*in; }
            else if (s.impact>=1) { s.knees=7; s.v=.85f*in; }
            else s.v=in;
            if (moving) { s.x=i.x; s.z=i.z; }
            s.stopping=s.pivot=s.cut=0;
        }
        if (!i.air) { s.flying=false; s.peak=i.y; }
        w.speed=i.speed;
        // Keep a committed leap long. A deliberate pull back checks the
        // flight without reversing it. Walk gives a shorter precision arc.
        if (i.full && i.air && i.speed>0) {
            if (moving && i.x*s.x+i.z*s.z<-.6f) w.speed=std::fmax(0.f,i.speed-8.f);
            else if (i.walk && i.speed>26) w.speed=std::fmax(26.f,i.speed-4.f);
            else if (carry && i.speed==75) w.speed+=2; // JOY try: leave a checked jump alone
        }
    }
    if (!w.launch && i.full && !i.air) {
        if (s.knees) { w.bend=std::sin((8-s.knees)*.39269908f); --s.knees; }
        const bool change=moving && i.x*s.x+i.z*s.z<.94f;
        if (s.tumble && s.tumble<=9 && (!moving || change || i.walk || i.dash)) s.tumble=0;
        if (s.hands && s.hands<=6 && moving) s.hands=0;
        if (s.hands) w.recovery=s.hands--;
        if (s.tumble) { w.roll=true; --s.tumble; }
        if (w.roll || w.recovery || (w.land && s.v>0)) {
            s.push=0;
            w.speed=s.v; w.dx=s.v*s.x; w.dz=s.v*s.z;
        } else pace(s,i,w,moving);
        return w;
    }
    s.push=s.turn=0;
    s.pivot=s.cut=s.stopping=0;
    w.dx=s.x*w.speed;
    w.dz=s.z*w.speed;
    return w;
}
} }
