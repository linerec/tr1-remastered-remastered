// Shared by the offline walkers and the control thread. Negative who makes
// each look a dry sweep. Only the caller's final slide may push anything.
#pragma once
#include "stride_core.h"
#include "city_physics.h"

namespace trmod { namespace stride {
struct Path {
    float side=0, shoulder=0, gap=0, lastX=0, lastZ=0;
    int sign=0, wall=0;
    bool narrow=false;
};
inline float bound(float x,float a,float b) { return x<a ? a : x>b ? b : x; }
inline void bend(cityphys::Walk& w,float x,float z,float speed,float across) {
    const float along=std::sqrt(1-across*across);
    w.to[0]=w.from[0]+speed*(along*x+across*z);
    w.to[2]=w.from[2]+speed*(along*z-across*x);
}
// Across the opening use the real wall faces, not the width left to a
// standing capsule. Only two facing walls can ask her to turn sideways.
inline bool doorway(const cityphys::Walk& w,float x,float z,float ahead,float& mid) {
    float a[3]={w.from[0]+ahead*x,w.to[1]+w.climb+52,w.from[2]+ahead*z};
    float widths[2];
    for (int k=0;k<2;++k) {
        const float r=k ? 330.f : -330.f;
        const float b[3]={a[0]+z*r,a[1],a[2]-x*r};
        const auto h=cityphys::ray(a,b,cityphys::SEE_FIXED);
        if (!h.hit || (h.normal[0]*z-h.normal[2]*x)*r>-210) return false;
        widths[k]=330*h.t;
    }
    const float width=widths[0]+widths[1];
    mid=(widths[1]-widths[0])*.5f;
    return width>=194.f && width<=326.f;
}
inline void guide(Path& p,cityphys::Walk& w) {
    using namespace cityphys;
    const float vx=w.to[0]-w.from[0],vz=w.to[2]-w.from[2],v=std::hypot(vx,vz);
    if (v<1) {
        if (p.narrow) w.radius=94;
        p.side=0; p.wall=0;
        if (!p.narrow) p.shoulder*=.7f;
        return;
    }
    const float x=vx/v,z=vz/v;
    if (x*p.lastX+z*p.lastZ<.55f) { p.side=0; p.sign=p.wall=0; }
    p.lastX=x; p.lastZ=z;
    const float reach=bound(v*8,320,535);
    auto look=[&](float offset,float length,float radius) {
        Walk a=w;
        a.radius=radius; a.who=-1;
        a.from[0]+=offset*z; a.from[2]-=offset*x;
        a.to[0]=a.from[0]+x*length; a.to[2]=a.from[2]+z*length;
        return slide(a);
    };
    float mid=0;
    const bool gap=doorway(w,x,z,0,mid) || doorway(w,x,z,92,mid) || doorway(w,x,z,190,mid);
    if (gap && std::fabs(mid)<116) {
        if (!p.narrow) p.gap=mid<0 ? -1.f : 1.f;
        p.narrow=true;
        w.radius=94;
        p.shoulder=p.gap;
        p.wall=0;
        p.side=bound(mid/(v*1.3f),-.75f,.75f);
        bend(w,x,z,v*.6f,p.side);
        return;
    }
    if (p.narrow) {
        // Do not expand against a jamb when she stops or turns in the gap.
        const auto test=look(0,0,110);
        if (test.stuck || std::hypot(test.pos[0]-w.from[0],test.pos[2]-w.from[2])>2) w.radius=94;
        else p.narrow=false;
    }
    const auto h=look(0,reach,w.radius);
    const float into=-(x*h.normal[0]+z*h.normal[2]);
    float target=0;
    if (h.kind!=NOTHING && into>.04f) {
        // The distance to the first contact, not the projection after sliding.
        const float ahead=bound(-((h.pos[0]-w.from[0])*h.normal[0]+(h.pos[2]-w.from[2])*h.normal[2])/into,0,reach);
        // JOY try: keep a straight run until the hurdle has had its first look.
        // The shoulder sees the pot before the runner is close enough to vault.
        if (h.kind==PROP && v>33 && ahead>3*v && into>.81f && !p.sign &&
            h.top-w.from[1]>=195 && h.top-w.from[1]<=499) {
            const float a[]={w.from[0],w.from[1]+190,w.from[2]};
            const float b[]={a[0]+x*(reach+164),a[1],a[2]+z*(reach+164)};
            const auto lip=ray(a,b);
            if (lip.hit && lip.kind==PROP && lip.index==h.index && -(x*lip.normal[0]+z*lip.normal[2])>=.82f) {
                p.wall=0; p.shoulder*=.7f;
                return;
            }
        }
        const float across=z*h.normal[0]-x*h.normal[2];
        auto clear=[&](float d) {
            const auto a=look(d,ahead+180,w.radius);
            return !a.stuck && a.kind==NOTHING &&
                std::fabs((a.pos[0]-w.from[0])*z-(a.pos[2]-w.from[2])*x-d)<3;
        };
        // The far side only tells a pole from a flat nose: what stands behind it is no matter.
        auto open=[&](float d) {
            const auto a=look(d,ahead+20,w.radius);
            return !a.stuck && a.kind==NOTHING &&
                std::fabs((a.pos[0]-w.from[0])*z-(a.pos[2]-w.from[2])*x-d)<3;
        };
        // A pole has two near edges. With one clear side only, help just
        // the last 35 cm of a corner. Do not pick a new side on a flat nose.
        const int sign=p.sign ? p.sign : across<0 ? -1 : 1;
        float best=1e6f;
        for (int k=0;k<2;++k) {
            const int dir=k ? -sign : sign;
            float hi=152;
            if (!clear(hi*dir)) {
                hi=222;
                if ((h.kind!=PROP && h.kind!=WALL) || !clear(hi*dir) || !open(-dir*282.f)) continue;
            }
            float lo=0;
            for (int j=0;j<4;++j) {
                const float half=(lo+hi)*.5f;
                if (clear(half*dir)) hi=half; else lo=half;
            }
            const float cost=hi+(dir==p.sign ? -45.f : 0.f);
            if (cost>=best) continue;
            best=cost;
            target=dir*bound((hi+5)/(ahead+hi*.42f+1),.06f,.96f);
        }
        if (!target && into>.94f && ahead<2.6f*v) {
            // Shorten the approach before contact. Releasing here cannot
            // replay the tail of a run-stop into the wall.
            p.side=p.shoulder=0;
            const float allowed=p.wall>=4 ? std::fmin(v,ahead) : bound(ahead*.55f+1,0,v);
            bend(w,x,z,allowed,0);
            p.wall=allowed<4 ? 5 : p.wall+1;
            return;
        }
    }
    p.wall=0;
    if (target) p.sign=target<0 ? -1 : 1;
    p.side+=bound(target-p.side,-.21f,.21f);
    if (std::fabs(p.side)<.01f) { p.side=0; p.sign=0; }
    p.shoulder=p.shoulder*.6f+.4f*bound(p.side*1.7f,-1,1);
    if (p.side) bend(w,x,z,v,p.side);
}
} }
