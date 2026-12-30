#pragma once
#include "seaplane.h"
#include "city_walls.h"

namespace trmod::seaplane {
// In the pier's coordinates. The floats use the same stations as the skin and the leap.
template<class F> void outlines(float x,float z,float low,float high,F add) {
    if(x<330*1024 || z<110*1024 || !offered()) return;
    Run r;
    if(!snapshot(r)) return;
    int id=-19920;
    auto box=[&](const Hull& h,float x0,float y0,float z0,float x1,float y1,float z1,float flare=0.f) {
        cityphys::walls::Outline o{};
        o.low=(h.y+y0)*434-2560; o.high=(h.y+y1)*434-2560;
        o.index=id--; o.kind=2; o.matter=11; o.n=4;
        if(high<=o.low || low>=o.high) return;
        for(int i=0;i<4;++i) {
            float u=i==0 || i==3?x0:x1;
            if(i>=2) u+=i==2?flare:-flare;
            auto p=boat::aboard(h,u,0,i<2?z0:z1);
            o.x[i]=p.x*434-x; o.z[i]=p.z*434-z; o.cover[i]=-1e9f;
        }
        cityphys::walls::normals(o); add(o);
    };
    if(fabsf(x-350*1024)<20*1024 && fabsf(z-135*1024)<20*1024) {
        Hull h;
        h.x=346*block; h.y=2560.f/434; h.z=139*block; h.yaw=-1.57079633f;
        box(h,-1.15f,0,-3.4f,1.15f,3.47f,1.17f);
        box(h,-1.1f,0,1.17f,1.1f,2.81f,3.31f);
        h.x=pier+launchZ; h.y=bob(r); h.z=gap-launchSide; h.yaw=-h.yaw;
        box(h,-launchBeam,-.43f,-launchLength,launchBeam,.7f,.74f*launchLength);
        box(h,-launchBeam,-.43f,.74f*launchLength,launchBeam,.9f,launchLength,.015f-launchBeam);
        box(h,-1.22f,.7f,-.34f,1.22f,1.48f,.34f);
    }
    const Hull& a=r.plane;
    if(fabsf(x-a.x*434)>15*434 || fabsf(z-a.z*434)>15*434) return;
    for(float k:{-1.f,1.f}) for(int i=1;i<8;++i) {
        Section l=floats[i-1],b=floats[i];
        if(l.z==b.z) continue;
        float rise=(l.z+b.z)*.5f*sinf(a.pitch)-k*track*sinf(a.roll);
        box(a,k*track-l.width,l.keel+rise,l.z,k*track+l.width,l.crown+rise,b.z,b.width-l.width);
    }
    box(a,-1.03f,1.97f,-3.1f,1.03f,4.12f,3.08f);
}
}
