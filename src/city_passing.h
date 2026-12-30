// JOY q_folk. Work in metres relative to her feet. Keep the passing
// direction in world space so a bend of the pavement cannot exchange sides.
#pragma once
#include "city_crowd.h"

namespace trmod::walkers::passing {
using namespace crowd;
inline V2 unit(V2 a) { return a * (1.f / (std::max)(.001f, size(a))); }
inline V2 limit(V2 a, float reach) {
    return dot(a,a)>reach*reach ? unit(a)*reach : a;
}
struct View {
    V2 front, speed;
    bool still() const { return dot(speed,speed)<.0625f; }
    bool running() const { return dot(speed,speed)>2.3f*2.3f; }
    bool lens(V2 p, float half=.62f) const {
        const float t = -dot(front,p);
        return still() && t>0 && t<3.18f && fabsf(dot(right_of(front),p))<half;
    }
    // Standers see her coming too, including when she approaches from behind.
    V2 room(V2 p, float radius) const {
        float d = size(p);
        V2 away = d>.01f ? p*(1/d) : right_of(front);
        V2 step = away*(std::max)(0.f,radius-d);
        if (lens(p+step)) {
            V2 r=right_of(front);
            float side=dot(p+step,r);
            step=step+r*(copysignf(.73f,side)-side);
        }
        float v = size(speed);
        if (v>.25f) {
            V2 f=speed*(1/v), r=right_of(f);
            float along=dot(p,f), side=dot(p,r);
            if (along>0 && along<1.5f+v*1.7f && fabsf(side)<radius)
                step=r*(copysignf(radius,side)-side);
        }
        return step;
    }
};
struct Bend {
    V2 side;
    float left=0;
    // Project her path and the ends of the camera corridor on the
    // walker's right. Steer to the nearer end before reaching the crossing.
    V2 guide(View view,V2 p,V2 want,float radius,float dt,float prefer) {
        left=(std::max)(0.f,left-dt);
        V2 rel=want-view.speed;
        float v=size(rel), pace=size(want);
        if (v<.1f || pace<.05f) return want;
        V2 f=rel*(1/v), r=right_of(f);
        float ahead=-dot(p,f), off=dot(p,r);
        float lo=-radius,hi=radius;
        if (view.still()) {
            V2 end=view.front*(-3.f);
            float along=ahead+dot(end,f), across=dot(end,r);
            if ((std::max)(ahead,along)>0 && (std::min)(ahead,along)<4.4f) {
                lo=(std::min)(lo,across-.66f);
                hi=(std::max)(hi,across+.66f);
                ahead=(std::max)(.12f,(std::min)(ahead,along));
            }
            if ((std::max)(-dot(p,f),along)<0) return want;
        }
        if (ahead<0 || ahead>4.6f || off<=lo || off>=hi) return want;
        float sign=off>(lo+hi)*.5f ? 1.f : -1.f;
        if (left>0 && fabsf(dot(side,r))>.45f) sign=copysignf(1.f,dot(side,r));
        else if (fabsf(off-(lo+hi)*.5f)<.28f) sign=prefer;
        side=r*sign; left=.85f;
        float lack=sign>0 ? hi-off : off-lo;
        float turn=hold(lack*v/(std::max)(.55f,ahead-.38f),0.f,1.65f);
        return limit(want+side*turn,pace);
    }
};
}
