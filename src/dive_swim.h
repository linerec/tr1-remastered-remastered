// One system of coordinates for the route, the solidity and the moving parts.
// A quarter turn onto her side, seven degrees off square on the sand.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trmod { namespace dive {
constexpr float metre=434, X=459*1024, Z=72*1024, Y=-2560-10.8f*metre;
constexpr float c=.99254615f, s=.12186934f;
struct P {
    float x,y,z;
    P operator+(P a) const { return {x+a.x,y+a.y,z+a.z}; }
    P operator-(P a) const { return {x-a.x,y-a.y,z-a.z}; }
    P operator*(float a) const { return {x*a,y*a,z*a}; }
};
inline float dot(P a,P b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float length(P a) { return sqrtf(dot(a,a)); }
inline P local(P p) {
    p=(p-P{X,Y,Z})*(1/metre);
    return {p.x,c*p.y+s*p.z,c*p.z-s*p.y};
}
inline P city_at(P p) { return {X+p.x*metre,Y+(c*p.y-s*p.z)*metre,Z+(s*p.y+c*p.z)*metre}; }
constexpr P pockets[]={{-3,1.38f,3},{7.5f,3.58f,-3},{-4,1.58f,-3}};
constexpr P bar={4.27f,1,-3}, hatch={-6.75f,-2.3f,-3}, bag={-11.66f,-.95f,-3};
constexpr P tags[]={{-12,-2,4.5f},{-8,1,4.3f},{-2,2.55f,2},{3,-4.44f,2},{9,-3.72f,1.55f},
                    {14,1,-4.3f},{2,-.42f,-4.32f},{-5,-3.8f,-2},{-13,-1.26f,-2}};
struct Block { P a,b; };
constexpr Block walls[]={
#define BLOCK(kind,x,y,z,u,v,w) {{float(x),float(y),float(z)},{float(u),float(v),float(w)}},
#include "dive_plan.inl"
#undef BLOCK
};
struct Gates {
    int lift=0, panel=0, skylight=0;
    bool found=false;
    float doors() const { return (std::max)(0,lift-42)/30.f; }
    template<class F> void each(F visit) const {
        for (auto q:walls) visit(q);
        const float d=doors()*1.34f;
        for (float sign:{-1.f,1.f}) {
            const float z=-3+sign*(.65f+d);
            visit(Block{{3.9f,-.6f,z-.65f},{4.1f,2.6f,z+.65f}});
        }
        if (panel<30) visit(Block{{-7.1f,-3.6f+panel*.09f,-4.2f},{-6.9f,-1+panel*.09f,-1.8f}});
        if (skylight<30) visit(Block{{-13-skylight*.1f,5,-4.3f},{-10-skylight*.1f,5.17f,-1.7f}});
    }
    // Sweep the game's 112 by 130 unit swimmer along each axis. Permit
    // retreat from an overlap on a reload. Never project to the other side.
    P move(P a,P to) const {
        constexpr P half={112/metre,130/metre,117/metre};
        const auto limit=[](float f,float& want,float lo,float hi,float b,float b0,float b1,float h,float h0,float h1) {
            if (b<=b0+.002f || b>=b1-.002f || h<=h0+.002f || h>=h1-.002f) return; // level rounding
            if (want>f && f<(lo+hi)*.5f && want>lo) want=(std::max)(lo,f);
            if (want<f && f>(lo+hi)*.5f && want<hi) want=(std::min)(hi,f);
        };
        const auto axis=[&](float& u,float dest,int k) {
            const float start=u;
            float next=dest;
            each([&](Block w) {
                P l=w.a-half,h=w.b+half;
                if (k==0) limit(start,next,l.x,h.x,a.y,l.y,h.y,a.z,l.z,h.z);
                if (k==1) limit(start,next,l.y,h.y,a.z,l.z,h.z,a.x,l.x,h.x);
                if (k==2) limit(start,next,l.z,h.z,a.x,l.x,h.x,a.y,l.y,h.y);
            });
            u=next;
        };
        axis(a.x,to.x,0); axis(a.y,to.y,1); axis(a.z,to.z,2);
        return a;
    }
};
enum Act { None, Lift, Open, Take, Breath, Find, Look };
struct Dive : Gates {
    int cooldown[3]{}, which=0, mirror=0, total=0, bestDepth=0;
    bool past=false;
    void step() {
        if (lift && lift<72) ++lift;
        if (panel && panel<30) ++panel;
        if (skylight && skylight<30) ++skylight;
        for (int& t:cooldown) if (t) --t;
        if (mirror) --mirror;
    }
    void approach(P p,P source,P beam,bool lit) {
        if (!past && p.x>6 && p.x<13 && p.z<-1 && p.z>-4.6f && p.y>-2 && p.y<3.4f) {
            past=true; mirror=150;
        }
        P ray=hatch-source;
        if (lit && p.x<3.8f && p.x>-7 && p.z<-1.1f && p.z>-5 && p.y<5 && p.y>-5 && length(ray)<7 &&
            dot(ray,beam)>.88f*length(ray)) found=true;
        // A reload inside must always have a way out, even without a light.
        if (p.x<3.8f && p.x>-14.8f && p.y<5 && p.y>-5 && p.z<-1.1f && p.z>-5) {
            if (!lift) lift=72;
            if (p.x<-7.2f && !panel) panel=30;
        }
    }
    Act near_at(P p,bool offered,unsigned collected) {
        for (int i=0;i<3;++i) if (!cooldown[i] && length(p-pockets[i])<.98f) { which=i;return Breath; }
        if (!lift && p.x>4 && length(p-bar)<1.45f) return Lift;
        if (!panel && p.x>-7 && length(p-hatch)<1.45f) return found ? Open : Look;
        if (offered && p.x<-7.2f && length(p-bag)<1.35f) return Take;
        for (int i=0;i<9;++i) if (!(collected>>i&1) && length(p-tags[i])<1.02f) { which=i;return Find; }
        return None;
    }
    void use(Act what,int16_t& air,int full) {
        if (what==Lift && !lift) lift=1;
        if (what==Open && found && !panel) panel=1;
        if (what==Take) skylight=1;
        if (what==Breath && !cooldown[which] && air>=0 && air<full) {
            air=int16_t(full); cooldown[which]=900;
        }
    }
};
} }
