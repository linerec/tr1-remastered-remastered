// The Beacon. Positions at the boundary are city units. Inside they are metres east, up, north.
#pragma once
#include "toys.h"
#include "year_air.h"
#include <atomic>
#include <iosfwd>

namespace trmod { namespace city { struct GuestLamp; } namespace beacon {
using toys::P;
constexpr float M=434, tau=6.28318530718f;
enum Colour { White, Amber, Blue, Red, Violet, Auto };
inline Colour forecast(int day) {
    const char* w=year::word((day+1)%year::kDays);
    if (w[3]>='8') return Red;
    if (std::strchr("wSL",*w)) return Violet;
    if (std::strchr("drR",*w)) return Blue;
    return std::strchr("cf",*w) && w[1]!='F' ? White : Amber;
}
struct Scope { float bearing,r,y; };
struct Plan {
    P centre;
    float level[4],z,w,d,door,vane,start,end,table,track,half,depth,mast;
    float id[10];
    Scope lens[8];
};
static_assert(sizeof(Plan)==53*4,"fit_m_tower");
struct Ride {
    float y=0, door=0, swing=0, turn=0, cradle=0;
    int goal=0;
    bool running=false;
    double seconds=0, error=0;
    void tick(const Plan& p,float factor,float walk) {
        double h=double(y)+error,dy=p.level[goal]-h;
        h=std::fabs(dy)<=5./30+1e-9?p.level[goal]:h+std::copysign(5./30,dy);
        y=float(h);
        error=h-y;
        swing+=walk;
        door=std::remainder(door+swing,tau);
        swing*=.84f;
        seconds=std::fmod(seconds+factor/30.,1320.);
        turn=float(seconds*(6.283185307179586/1320.));
        if (running) cradle=std::remainder(cradle+.78f/(p.track*30),tau);
    }
    bool inside(const Plan& p,P q) const {
        return std::fabs(q.x)<p.w && std::fabs(q.z-p.z)<p.d;
    }
    bool basket(const Plan& p,P q) const {
        float c=std::cos(cradle),s=std::sin(cradle);
        return std::fabs(q.x*c-q.z*s)<=p.half && std::fabs(q.z*c+q.x*s-p.track)<=p.depth;
    }
    bool carry(const Plan& p,const Ride& next,P& q) const {
        if (inside(p,q) && std::fabs(q.y-y)<.075f) { q.y=next.y; return true; }
        if (std::fabs(q.y-p.level[1])>.075f) return false;
        float r=std::hypot(q.x,q.z);
        float a;
        if (r>=p.start && r<=p.end) a=next.turn-turn;
        else if (basket(p,q)) a=next.cradle-cradle;
        else return false;
        float c=std::cos(a),s=std::sin(a);
        q={c*q.x+s*q.z,q.y,c*q.z-s*q.x};
        return true;
    }
};
inline std::atomic<bool>& scope_open() { static std::atomic<bool> on{false}; return on; }
inline std::atomic<int>& wheel() { static std::atomic<int> n{0}; return n; }
void ring(Colour colour);
void lights(std::vector<city::GuestLamp>&,const float* eye);
void load(toys::Sections);
void advance(P,int);
void floor(float,float,float,bool,float&);
bool carries(float,float,float);
bool carry(P&);
bool contact(P& feet,bool action,bool free,bool air,bool down);
void nearby(float,float,float,float,float,float,void*,toys::Visit);
void draw(std::vector<city::Moving>&,float);
bool camera(int&,int&,int&,int&,int&,int&);
bool test(std::istream&,double*);
} }
