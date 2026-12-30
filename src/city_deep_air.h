// The piston of air reaches the mouth before the lamps do. All times
// refer to the same visit, including its lead-in across phase zero.
#pragma once
#include "city_deep.h"

namespace trmod { namespace city { namespace deep {
struct Warning {
    float rail = 0, wind = 0, glow = 0, rumble = 0;
    explicit Warning(float seconds) {
        if (seconds < 0) return;
        rail = ease((9-seconds)/8);
        wind = ease((7-seconds)/6);
        glow = ease((5-seconds)/4);
        rumble = ease((4-seconds)/4);
    }
};

struct Draft {
    float phase, wind, glow, x, nose, way;
    bool visible;
    Draft(const Travel& t, int l) {
        const Train q=t.now(l);
        way=Travel::ahead_of(l);
        x=t.rail(l).p.x+q.x;
        visible=q.there;
        phase=q.phase;
        if (phase>kEvery-16 && t.due(l,-32*way)>=0) phase-=kEvery;
        else if (!q.there) phase=kGone;
        const float left=kStop-phase;
        nose=phase<0 ? t.rail(l).p.x+way*(kCars*kCar*.5f-.5f*kPull*left*left) : x+way*kCars*kCar*.5f;
        const float mouth=left-std::sqrt((64+kCars*kCar)/kPull);
        const Warning w((std::max)(0.f,mouth));
        glow=w.glow*ease(left/3);
        const float out=phase-kGo;
        wind=way*(w.wind*ease(left/6)-.74f*ease(out/5)*ease((kGone-phase)/6));
    }
};
// A collector catches a joint. Keep the same edge for the ear and eye.
struct Spark {
    Spot p;
    float age=-1;
    Spark(const Travel& t,int l) {
        const Train q=t.now(l);
        if (!q.there || q.speed<2) return;
        const unsigned seed=unsigned(q.serial*37+l*119);
        for (unsigned i=0;i<6;++i) {
            const unsigned r=(seed+i*271u)*2246822519u;
            if ((r>>28)>unsigned(t.wet ? 11 : 4)) continue;
            const float when=(i<3 ? .38f : kGo+5.7f)+3*(i%3)+float(r&255)*.008f;
            const float a=q.phase-when;
            if (a<0 || a>=.21f) continue;
            age=a;
            const TrackBed& track=t.rail(l);
            p=track.p;
            p.x+=run(l,t.clock-a).x+Travel::ahead_of(l)*(i<3 ? 28.4f : -16.7f);
            p.y-=.55f; p.z-=track.side*1.29f;
            break;
        }
    }
};
// One refuge under the coping per mouse. Wait for the last bogie too.
inline float mouse_out(const Travel& t,int l,float x) {
    const float due=t.due(l,x);
    const Train q=t.now(l);
    if (due>=0 && due<8) return ease((due-6.55f)/1.45f);
    if (q.there && q.phase>=kGo) {
        const float tail=kGo+std::sqrt((2*x*t.ahead_of(l)+kCars*kCar)/kPull);
        return ease((q.phase-tail-1.25f)/2);
    }
    return 1;
}
inline float draught(const Travel& t, Spot p) {
    if (t.room<0 || t.room==Ride || t.aboard) return 0;
    float sum=0;
    for (int l=firstLine(t.room); l<lastLine(t.room); ++l) {
        const Spot b=t.rail(l).p;
        sum+=Draft(t,l).wind*ease((13-std::fabs(p.z-b.z))/10)*ease((6-std::fabs(p.y-b.y))/4);
    }
    return clamp(sum,-1,1);
}
} } }
