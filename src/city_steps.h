// When a nudge sends somebody across the path, give that choice time
// to work. Two shoulders pushing in turn should leave him standing still.
#pragma once
#include <cmath>
#include <algorithm>

namespace trmod::city {
// A swimmer follows the swell rather than every newly read ripple.
// Closed-form critically damped response. Retain momentum when a ripple
// reverses the target. Clamping each reversal to zero causes frame-rate
// dependent drift, particularly at 120 Hz.
struct Buoyancy {
    float velocity=0;
    float step(float delta,float dt,float cap) {
        if (dt<=0) return 0;
        constexpr float rate=19.f;
        const float e=std::exp(-rate*dt);
        const float q=velocity-rate*delta;
        const float y=delta+(q*dt-delta)*e;
        const float move=std::clamp(y,-cap,cap);
        if ((delta>0 && move>=delta) || (delta<0 && move<=delta)) {
            velocity=0;
            return delta;
        }
        velocity=y==move ? (velocity-rate*q*dt)*e : move/dt;
        return move;
    }
};
// JOY tide. Work inwards from open water, so a pool behind a sandbar
// is never mistaken for the coast. Positive depth is under water.
template<class Depth> float water_edge(float wall,float below,Depth depth) {
    float wet=(std::max)(380.f,wall+48);
    float dry=wet;
    while (dry>wall+4 && depth(dry)>below) { wet=dry; dry-=.625f; }
    for (int i=0;i<10;++i) {
        const float u=(dry+wet)*.5f;
        if (depth(u)>below) wet=u;
        else dry=u;
    }
    return below>0 ? wet : dry;
}
struct Course {
    float x=0,z=0,hold=0;
    bool take(float dx,float dz,float dt) {
        hold=hold>dt ? hold-dt : 0.f;
        float d=std::sqrt(dx*dx+dz*dz);
        if(d<.45f) return true;
        if((x || z) && dx*x+dz*z<.55f*d) {
            if(hold>0) return false;
            hold=1.12f;
        }
        x=dx/d; z=dz/d;
        return true;
    }
};
}
