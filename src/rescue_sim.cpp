#include "rescue_sim.h"
#include <algorithm>
#include <cmath>
namespace trmod { namespace rescue {
namespace {
constexpr float tau=6.28318531f;
float square(float a) { return a*a; }
float span(Point p) { return sqrtf(square(p.x)+square(p.z)); }
}
float ease(float x) {
    x=(std::clamp)(x,0.f,1.f);
    return x*x*(3-2*x);
}
Point Boat::on(float along,float above,float across) const {
    float d=along*cosf(pitch)-above*sinf(pitch);
    return centre+Point{d*cosf(yaw)-across*sinf(yaw),along*sinf(pitch)+above*cosf(pitch),
                        d*sinf(yaw)+across*cosf(yaw)};
}
Boat Sim::boat() const {
    float phase=time*tau/swell;
    float offshore=1-ease((brought-.52f)/.48f);
    float wave=drill?.075f:offshore;
    // Come astern into the narrow tongue of deep water south of the
    // rollers. The sand rises above the water closer to the stone.
    float x=drill ? 75+15*sinf(.18f*time) : 74+2.4f*sinf(phase-.74f);
    float z=-7+1.35f*sinf(.69f*time)+.45f*cosf(phase);
    Point p=mix({x,0,z},{14.9f,0,1.78f},brought);
    p.y=sea(p.z)+.08f-wave*cosf(phase);
    float turn=ease((brought-.72f)/.28f);
    return {p,(-.14f+.07f*sinf(phase+.8f))*(1-turn)-.17f*turn,.14f*wave*sinf(phase)};
}
void Sim::enter(Stage next) { stage=next; age=0; }
void Sim::leave() {
    const float saved=best, clock=time, breeze=wind;
    const bool practice=drill;
    *this=Sim{};
    best=saved; time=clock; wind=breeze; drill=practice;
}
bool Sim::shoot(Point origin,Point direction) {
    if (stage!=Waiting || direction.x<.55f) return false;
    start=end=origin;
    velocity=direction*40;
    clear=false;
    enter(Flying);
    return true;
}
Point Sim::line(float f) const {
    Point p=mix(start,end,f);
    float bow=4*f*(1-f);
    if (stage==Flying) {
        p.y-=bow*.44f*age*age;
        p.z+=bow*.012f*wind*age*age;
    } else if (stage==Reeling) {
        p.y=(std::max)(sea(p.z),p.y-2*bow);
    } else {
        float slack=stage==Haul ? (pulling?.12f:.36f):.81f;
        p.y-=bow*slack*(1-brought);
    }
    return p;
}
void Sim::fly() {
    end=start+velocity*age+Point{0,-4.905f,.056f*wind}*(age*age);
    const Boat h=boat();
    const Point hand=h.on(-3.3f,1.92f);
    float out=end.x-start.x;
    if (out>0 && end.x>hand.x) {
        Point over=line((hand.x-start.x)/out);
        if (end.x>h.centre.x+4.8f && over.y>hand.y+.3f) clear=true;
        // It is the trailing line they catch, on its way down. A hand
        // at the other rail and a boathook give a novice another reach.
        if (clear && over.y<=hand.y+.3f && over.y>=hand.y-1.25f &&
            fabsf(over.z-hand.z)<=2.35f+(drill?0.f:(std::min)(misses,4)*.65f)) {
            grip=end=hand;
            distance=span(hand-start);
            if (drill) best=(std::max)(best,distance);
            enter(Caught);
            return;
        }
    }
    if (end.y<=sea(end.z) || span(end-start)>=199 || age>=5.6f) {
        end.y=sea(end.z);
        grip=end;
        ++misses;
        enter(Reeling);
    }
}
bool Sim::covers(Point origin,Point direction) const {
    Sim shot=*this;
    if (!shot.shoot(origin,direction)) return false;
    while (shot.stage==Flying) shot.tick(false);
    return shot.stage==Caught;
}
void Sim::tick(bool action) {
    time+=step;
    age+=step;
    smoke=(std::max)(0.f,smoke-step);
    const bool up=fmodf(time,swell)<swell*.5f;
    pulling=false;
    switch(stage) {
    case Waiting: break;
    case Flying: fly(); break;
    case Reeling: {
        float t=age/(.86f+span(grip-start)/37);
        end=mix(grip,start,ease(t));
        if (t>=1) enter(Waiting);
        break;
    }
    case Caught:
        if (age>=.9f) enter(drill?Reeling:Messenger);
        break;
    case Messenger: if (age>=2.6f) enter(Hawser); break;
    case Hawser:
        if (age>=3.7f) {
            enter(Haul);
            rising=up;
        }
        break;
    case Haul:
        // One purchase per swell. A badly timed effort still gains a
        // little ground on the ratchet. No effort leaves the boat off.
        if (up && !rising) {
            if (effort>0 || strain>0) {
                float gain=(std::clamp)(effort/1.42f,0.f,1.f);
                last=brought; stroke=0;
                work+=.24f+.76f*gain*(1-.70f*ease((strain-.34f)/1.6f));
            }
            effort=strain=0;
        }
        rising=up;
        pulling=up && action;
        if (action) {
            if (up) effort+=step;
            else { strain+=step; if (strain>.24f) smoke=.85f; }
        }
        stroke+=step;
        brought=last+((std::min)(work/3,1.f)-last)*ease(stroke/4.15f);
        if (work>=2.999f && brought>.995f) { brought=1; enter(Alongside); }
        break;
    case Alongside: if (age>=7.4f) enter(Ashore); break;
    case Ashore: break;
    }
    if (stage>=Caught) end=boat().on(-3.3f,stage<Haul?1.92f:1.04f);
}
} }
