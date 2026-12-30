#include "plane.h"

namespace trmod { namespace plane {
namespace {
float smooth(float a) { a=std::clamp(a,0.f,1.f); return a*a*(3-2*a); }
// Flight plan in strip metres. End tangents are velocities. Keep Kingsmere on the port side.
// The pier is at (337.4,87.5), the lock at (464,333), both north of the 488 block join.
V3 route(float t,float off) {
    struct Fix { float at; V3 p,v; };
    const Fix course[]={
        {10,{3.26f,off,204},{0,5,39}},
        {13,{71,off+23,286},{44,9,0}},
        {16,{167,off+54,196},{0,11,-46}},
        {19.6f,{104,off+89,35},{1,8,-53}},
        {22,{199,off+105,-43},{71,5,2}},
        {25,{367,off+117,112},{28,4,94}},
        {31,{420,off+134,803},{10,2,122}},
        {36,{444,off+143,1401},{6,1,115}},
        {40,{520,off+148,1847},{22,3,107}},
        {43,{540,off+167,2076},{-34,11,95}},
        {45.5f,{384,off+211,2252},{-87,21,39}}
    };
    for(int i=0;i<10;++i) {
        const auto& a=course[i]; const auto& b=course[i+1];
        if(t>b.at) continue;
        float span=b.at-a.at,u=(t-a.at)/span;
        return kit::lerp(a.p,b.p,u*u*(3-2*u))+(a.v*(1-u)-b.v*u)*(span*u*(1-u));
    }
    return course[10].p;
}
}
void Flight::start(Trip direction,Machine& b) {
    way=direction; ticks=0; fog=.74f;
    if(way==Back) b.come(0,0,-7.94f);
    else b.phase=Departing;
}
bool Flight::advance(Machine& b,const country::Field& f,bool skip) {
    constexpr float dt=1.f/30;
    if(way==None) return false;
    ++ticks;
    float t=ticks*dt;
    if(skip || ticks>=(way==Back?750:1350)) {
        b.come(0,0,stand);
        b.landing(f,0,nullptr);
        way=None;
        return true;
    }
    if(way==Back) {
        b.landing(f,dt,nullptr);
        b.slide=1;
        fog=.74f+.26f*(1-smooth(t/2));
        return false;
    }
    b.slide=1;
    b.elapsed=t;
    b.rpm=.29f*smooth(t/.84f)+.71f*smooth((t-1)/1.6f);
    b.spin=fmodf(b.spin+dt*b.rpm*125,2*strip::pi);
    const float off=strip::ground(f,{3.26f,0,186})+1.85f;
    if(t<13) {
        // Back up to the red pair under reverse pitch. Reach the green end at 39 m/s.
        float u=std::max(0.f,t-4)/9;
        b.p={3.26f,0,33-32*smooth(t/4)+u*u*(258-55*u)};
        b.speed=t<4?-12*t*(1-t/4):u*(516-165*u)/9;
        float lift=smooth((b.p.z-179)/25);
        auto wheelHeight=[&](int i){ return strip::ground(f,b.p+gear[i]); };
        float y=(wheelHeight(0)+wheelHeight(1))*.5f;
        b.roll=atan2f(wheelHeight(1)-wheelHeight(0),2*wheel)*(1-lift);
        b.pitch=atan2f(wheelHeight(2)-y,gear[2].z)*(1-lift)+.146f*smooth((t-11.7f)/1.18f);
        b.p.y=y+(off+(t-13)*5-y)*lift;
    } else {
        auto point=[&](float s){return route(s-3*(1-smooth((s-13)/12)),off);};
        V3 a=point(t-.04f),c=point(t+.04f),v=(c-a)*12.5f;
        b.p=point(t); b.speed=kit::length(v);
        b.yaw=atan2f(v.x,v.z);
        b.pitch=atan2f(v.y,hypotf(v.x,v.z))+.018f;
        const V3 acc=(c+a-b.p*2)*625;
        float side=acc.x*cosf(b.yaw)-acc.z*sinf(b.yaw);
        b.roll+=std::clamp(-atanf(side/9.81f)*.72f-b.roll,-.021f,.021f);
    }
    fog=.74f-.59f*smooth((t-13)/6)+.85f*smooth((t-42)/2.85f);
    return false;
}
} }
