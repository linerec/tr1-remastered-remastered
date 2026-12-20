// A displaced driver gets a single opportunity to reach their own door.
// Keep the decision local and deterministic even without a resident service.
#pragma once
#include "crowd_response.h"
#include "vehicle_exchange.h"

namespace trmod { namespace owner {
enum class Intent { Escape, Protest, Return };
inline Intent decide(crowd::Profile p) {
    if(crowd::driverFlees(p))return Intent::Escape;
    if(p.aggression>=50 && p.courage+p.aggression>=110)return Intent::Return;
    return Intent::Protest;
}

enum class Window { Waiting, Open, Pulling, Gone };
inline Window opportunity(bool boarding,bool driving,int ticks,float speed,float vx,float vz) {
    if(boarding)return Window::Waiting;
    if(!driving || !(std::fabs(speed)<=2 && std::hypot(vx,vz)<=2))return Window::Gone;
    // Start the clock only when the player can drive. At 30 Hz the
    // 64-tick grace plus the 12-tick reach gives about 2.5 seconds.
    return ticks<64 ? Window::Waiting : Window::Open;
}
struct Attempt {
    int car=0, age=0, ready=0, blocked=0;
    float travel=0;
    bool advance(Window w,bool inReach,bool obstructed) {
        if(w==Window::Gone || ++age>210)return false;
        if(w==Window::Pulling)return true;
        blocked=obstructed?blocked+1:0;
        if(blocked>12)return false;
        ready=(w==Window::Open && inReach && !obstructed)?ready+1:0;
        return true;
    }
    bool latch()const{return ready>=12;}
};

// A station behind the door swing, clear of the exit clip's final step.
constexpr float standX=724.f,standZ=-249.f;
struct Pull {
    street::V grip;
    float hold, strain, open;
};
inline Pull sample(float t) {
    using street::ramp;
    const float tug=ramp(t,.29f,.51f), release=1-ramp(t,.53f,.66f);
    return {{439+189*tug,-448-56*tug,-141-20*tug},
            ramp(t,.14f,.29f)*release,tug*(1-ramp(t,.58f,.81f)),
            ramp(t,0,.16f)*(1-ramp(t,.73f,.98f))};
}
inline float rider(street::Frame& f,const street::Rig& r,Pull p) {
    using namespace street;
    if(!motionkit::contact_detail::valid(f,r))return -1;
    if(!p.hold && !p.strain)return 0;
    motionkit::Goals g;
    motionkit::gradeShift(f,{48*p.strain,-11*p.strain,-45*p.strain});
    g.gaze={standX,-606,standZ};
    g.gazeWeight=.8f*p.hold;
    g.chest=p.grip;
    g.chestWeight=.62f*p.hold;
    g.arm[0]={p.grip+V{-23,8,16},{395,-202,-235},p.hold};
    if(!motionkit::solve(f,r,g))return -1;
    return norm(motionkit::joint(f,r,9)-g.arm[0].target);
}
inline float driver(street::Frame& f,const street::Rig& r,const motionkit::ActorSpace& a,
                    const motionkit::RoadGrade& road,Pull p,float reach) {
    using namespace street;
    if(!motionkit::contact_detail::valid(f,r))return -1;
    const float brace=reach*(1-p.hold)*(1-p.strain);
    const V handle=road.car*V{385+295*p.open,-396,-30+177*p.open};
    const V target=road.car*(p.grip+V{23,-8,-16});
    const float w=brace+p.hold;
    const V lean=a.turn(V{-104*reach+130*p.strain,83*reach,51*reach},-a.yaw);

    motionkit::Goals g;
    g.gaze=a.local(road.car*V{360,-493,0});
    g.gazeWeight=.87f;
    g.chest=a.local(target);
    g.chestWeight=.54f*reach;
    if(w>0)g.arm[1]={a.local((target*p.hold+handle*brace)*(1/w)),{-174,-281,117},w};
    g.arm[0]={{-149,-395,96},{-202,-251,-78},reach};
    for(int j=0;j<2;j++){
        V foot=j?V{101,-54,-96}:V{-94,-54,80};
        const auto q=a.world(foot);
        if(road.valid)foot.y=road.height(q)-a.origin.y-54;
        g.leg[j]={foot,{foot.x,-191,240},std::fmax(reach,p.hold)};
    }
    motionkit::gradeShift(f,lean);
    // Bend into the doorway from the hips when the kerb raises the driver's
    // shoulder. Keep the legs planted and the elbow just short of full reach.
    for(int iteration=0;iteration<2 && p.hold>0;++iteration){
        Frame draft=f;
        auto probe=g;
        probe.arm[1].weight=1;
        if(!motionkit::solve(draft,r,probe))return -1;
        const V miss=probe.arm[1].target-motionkit::joint(draft,r,12);
        const float len=norm(miss);
        if(len<=2)break;
        motionkit::gradeShift(f,miss*(std::fmin(len+4,iteration?32.f:160.f)*p.hold/len));
    }
    if(!motionkit::solve(f,r,g))return -1;
    for(int j=0;j<2;++j){
        const int ankle=3+j*3;
        motionkit::contact_detail::Skeleton sk;
        sk.read(f,r,r.joint[ankle]);
        const V toe=sk.w[r.joint[ankle]].z;
        const V down=a.turn(road.down(),-a.yaw);
        const V level=unit(toe-down*dot(toe,down),{0,0,1});
        motionkit::gradeFoot(f,r,ankle,toe,level,g.leg[j].weight);
    }
    return norm(a.world(motionkit::joint(f,r,12))-target);
}
}}
