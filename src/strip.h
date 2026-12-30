// The path in the grass. Local metres, up, +z up the strip towards the north hedge.
#pragma once
#include "country_floor.h"
#include "strip_link.h" // JOY strip
#include "country_herd.h"
#include "machine_kit.h"
#include <atomic>
#include <mutex>

namespace trmod {
namespace citymix { struct Scene; class Bank; }
namespace strip {
using kit::V3;
constexpr float m = 434, yaw = .08479617f, pi = 3.14159265f;
constexpr V3 origin{-1.8f*1024/m,0,45*1024/m};
inline V3 world(V3 p) { return kit::ry(yaw)(p)+origin; }
inline V3 local(V3 p) { return kit::ry(-yaw)(p-origin); }
inline V3 level(V3 p) { V3 a=world(p)*m; return {a.x,2560-a.y,a.z}; }
inline V3 here(float x,float y,float z) { return local(V3{x,2560-y,z}*(1/m)); }
inline float gap(V3 a,V3 b) { return hypotf(a.x-b.x,a.z-b.z); }
inline float ground(const country::Field& f,V3 p) {
    p=world(p)*m;
    float up=0;
    country::height(f,p.x,p.z,up);
    return up/m;
}
// The hedge has its own sector floor. Restore only the centre samples in the opening.
inline void gate(country::Field& f) {
    if (f.sub!=2 || f.x0!=-112 || f.z0!=-56 || f.nx!=657 || f.nz!=1113) return;
    for(int x=-1;x<8;++x) for(int z=102;z<=103;++z) {
        int16_t* p=&f.h[((x-f.x0)*2+1)*f.nz+(z-f.z0)*2+1];
        if (*p==country::OWN) *p=int16_t((p[-1]+p[1])/2);
    }
}
inline V3 box(int i) { return {i&1?9.f:-9.f,0,4.f+30*(i/2)}; }
constexpr V3 hut{18,0,85}, crank{19.4f,0,84}, crates{14,0,90}, cart{17.4f,0,87};
inline bool repel(V3& p,V3 c,float x,float z) {
    const float dx=p.x-c.x,dz=p.z-c.z;
    if(fabsf(dx)>=x || fabsf(dz)>=z) return false;
    if(x-fabsf(dx)<z-fabsf(dz)) p.x=c.x+copysignf(x,dx);
    else p.z=c.z+copysignf(z,dz);
    return true;
}
inline bool walls(V3& p) {
    bool hit=false;
    for(float a:{-1.f,1.f}) {
        hit|=repel(p,hut+V3{a*2.5f,0,0},.37f,4.31f);
        hit|=repel(p,hut+V3{a*1.9f,0,4},.98f,.32f);
    }
    hit|=repel(p,hut+V3{0,0,-4},2.8f,.33f);
    hit|=repel(p,crank,.79f,.69f);
    hit|=repel(p,crates,1.12f,.71f);
    return hit;
}
enum Sound { Quiet, Ring, Set, Swing, Cough };
enum Colour { Red, Green, Amber };
// One degree either side of the 5.5 degree path.
inline Colour glide(float above,float distance) {
    return above>distance*.11394f?Amber:above<distance*.07870f?Red:Green;
}
struct Lamp { V3 at; int lid=-1; };
struct Input { V3 feet, ray, bulb; float facing=0; bool act=false, walk=false, torch=false; };
struct Night {
    float time=0, bearing=0, aim=0, stroke=0, travel=0, answer=0, setting=0;
    bool active=false, pushing=false, ready=false, story=false;
    int lit=0, held=0, turns=0, last=-1;
    Lamp lamp[16];
    V3 trolley=cart, her;
    float face=0;
    country::Beast sheep[5];
    void begin(bool tale=false) {
        *this={}; active=true; story=tale;
        for(int i=0;i<5;++i) {
            auto& b=sheep[i];
            V3 p=world({i%2?3.2f:-1.8f,0,51.f+23*i});
            b.x=p.x*m/1024; b.z=p.z*m/1024; b.yaw=i*2.4f;
            b.seed=91+i; b.doing=country::Lies; b.head=1;
        }
    }
    bool cleared() const {
        for(auto& b:sheep) if(b.doing==country::Lies) return false;
        return true;
    }
    int crooked() const { int n=0; for(int i=0;i<lit;++i) n+=lamp[i].lid<0; return n; }
    bool end() const { return trolley.z>=202 && trolley.z<=224 && fabsf(trolley.x)<=15; }
    Colour colour() const {
        float a=remainderf(bearing-aim,2*pi);
        return fabsf(a)<.32f?Green:a>0?Amber:Red;
    }
    bool aligned() const { return end() && colour()==Green && cosf(aim)>.86f; }
    void light(int n) {
        held=0; lit=std::clamp(n,0,16);
        for(int i=0;i<lit;++i) lamp[i]={box(i),i};
    }
    void lit_path() {
        if(!active) begin();
        if(!lit) light(16);
        held=0; setting=stroke=0;
        turns=3; trolley={11,0,214}; aim=bearing=0; pushing=false;
        for(auto& b:sheep) { b.doing=country::Looks; b.x=-6.5f; }
        ready=true;
    }
    Sound step(const Input& in);
};
inline std::mutex guard;
inline Night picture,earlier;                            // of this tick and of the last
inline int32_t written=-1;                               // the level's clock when they were put there
inline Night read(float share=1) {                       // share: of the way from the last tick to this one
    std::lock_guard<std::mutex> l(guard);
    Night s=picture;
    if(share>=1 || kit::length(s.her-earlier.her)>8) return s;
    auto mix=[&](float a,float b) { return a+(b-a)*share; };
    s.her=earlier.her+(s.her-earlier.her)*share;
    s.trolley=earlier.trolley+(s.trolley-earlier.trolley)*share;
    s.face=earlier.face+remainderf(s.face-earlier.face,2*pi)*share;
    s.aim=earlier.aim+remainderf(s.aim-earlier.aim,2*pi)*share;
    s.stroke=mix(earlier.stroke,s.stroke); s.time=mix(earlier.time,s.time);
    return s;
}
} }
