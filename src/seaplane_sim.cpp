#include "seaplane_sim.h"
#include <algorithm>

namespace trmod::seaplane {
using boat::clamp;
using boat::dt;
using boat::aboard;
namespace {
constexpr float pi=3.14159265f, radius=20*block, corner=lane-radius;
float smooth(float x) { x=clamp(x); return x*x*(3-2*x); }
Point local(const Hull& p,float x,float z) {
    float f=sinf(p.yaw),g=cosf(p.yaw);
    return {(x-p.x)*g-(z-p.z)*f,0,(x-p.x)*f+(z-p.z)*g};
}
float distance(const Hull& p,const Hull& h) { return hypotf(h.x-p.x,h.z-p.z); }
}
void Run::change(Phase next) { phase=next; age=0; }
bool Run::quiet(const Hull& h) const {
    return phase==Load && distance(plane,h)<78 && fabsf(h.speed)<1;
}
void Run::advance(const Hull& h,bool driver,float gas,float water) {
    ++ticks; ++age;
    Hull& p=plane;
    const float t=ticks*dt, d=distance(p,h);
    float& v=p.speed;
    if(phase==Load) {
        if(driver && d<78) watching=true;
        if(!watching) age=0;
        if(driver && (d<15 || (d<58 && (fabsf(gas)>.16f || fabsf(h.speed)>4)))) seen=true;
        if(watching) loading=clamp(loading+rate/990.f);
        boxes=int(loading*4);
        if(seen || boxes==4) change(Engines);
    } else if(phase==Engines) {
        if(age>=(seen?43:92)) change(Taxi);
    } else if(phase==Taxi) {
        v=fminf(seen?14.f:11.5f,v+dt*2.5f);
        if(p.x>corner-24) v=fmaxf(9,v-dt*2.7f);
        p.x+=v*dt;
        if(p.x>=corner) { p.x=corner; change(Turn); }
    } else if(phase==Turn) {
        p.yaw=fmaxf(0,p.yaw-dt*v/radius);
        p.x=corner+radius*cosf(p.yaw); p.z=start-radius*sinf(p.yaw);
        if(p.yaw==0) change(Displacement);
    } else if(phase>=Displacement && phase<=Step) {
        // Water speed governs resistance. Airspeed decides when the wing carries the load.
        float drag=smooth((v-10)/2)*(1-smooth((v-14)/2));
        float a=2.46f-1.65f*drag;
        if(v>=22) a=.27f;
        if(v>=24.65f) a=1.65f;
        v=fminf(28-wind,v+dt*a*(seen?1.08f:1));
        p.z+=v*dt;
        if(phase==Displacement && v>=12) change(Hump);
        if(phase==Hump && v>=15) change(Step);
        if(v>=28-wind || (phase==Step && hold==Swimming)) {
            if(hold==Hanging) change(Climb);
            else if(hold==Helm || hold==Swimming) {
                horn=1;
                smack={lane+17,0,p.z+83};
                change(Break);
            }
        }
    } else if(phase==Climb) {
        v+=dt*1.35f; p.z+=dt*v;
        p.y+=dt*5.9f*smooth(age/47.f);
        if(age>=240) change(Away);
    } else if(phase==Break) {
        v=fmaxf(0,v-dt*5.9f);
        p.z+=dt*v;
        if(!v) change(Round);
    } else if(phase==Round || phase==Align) {
        // Opposite pitch on the two engines. Pivot in the channel, never cut a buoy.
        p.yaw=pi*(phase==Round?smooth(age/93.f):1-smooth(age/93.f));
        if(age>=93) {
            if(phase==Round) {
                stopAt=fminf(p.z-8,clamp(h.z+10,start,191*block));
                change(Return);
            } else if(driver) { seen=false; change(Displacement); }
        }
    } else if(phase==Return) {
        v=fminf(fminf(16,v+dt*4),sqrtf(8*fmaxf(0,p.z-stopAt)));
        p.z-=dt*v;
        if(p.z<=stopAt+.02f) { v=0; p.z=stopAt; change(Align); }
    }
    if(horn>0) { smack.x-=dt*1.8f; smack.z+=dt*2; horn=fmaxf(0,horn-dt/14); }
    float wave=smooth((v-6)/6)*(1-smooth((v-14)/3));
    float planing=smooth((v-14)/3);
    bool flying=phase==Climb || phase==Away;
    float lift=flying?smooth(age/35.f):smooth((v+wind-25)/3);
    float pitch=.148f*wave+.038f*planing+.081f*lift+.01f*sinf(2.2f*t);
    p.pitch+=.19f*(pitch-p.pitch);
    p.roll+=.14f*((phase==Turn?-.062f:0)+.012f*sinf(1.8f*t)-p.roll);
    if(!flying) p.y+=.24f*(water+.31f*planing+.04f*sinf(t*3)-p.y);
    spray=flying?0:clamp(v/11)*(.42f+.58f*wave);
    for(int i=0;i<2;++i) {
        float demand=phase==Load?0:phase==Engines?smooth((age-13.f*i)/28)*.45f:
            phase==Taxi || phase==Turn?.59f:phase==Round || phase==Align?.42f+.15f*i:phase==Return?.65f:1.f;
        power[i]+=.12f*(demand-power[i]);
        spin[i]=fmodf(spin[i]+dt*(128+i*1.3f)*power[i],2*pi);
    }
}
float Run::wake(float sideMetres,float aft) const {
    float edge=fabsf(sideMetres)-track-.24f*aft;
    float swell=smooth((aft+2)/6)*(1-smooth((aft-19)/46));
    return spray*swell*(.84f*smooth(1-fabsf(edge)/1.95f)-.14f*smooth(1-fabsf(edge+2)/1.6f));
}
boat::Water Channel::at(float x,float z) {
    boat::Water w=sea.at(x,z);
    const auto& p=run.plane;
    Point a=local(p,x,z);
    if(a.z>2 || a.z< -65 || fabsf(a.x)>21 || !run.spray) return w;
    auto height=[&](float u,float v) { return run.wake(u,-v); };
    float f=sinf(p.yaw),g=cosf(p.yaw);
    float band=track-.24f*a.z-fabsf(a.x);
    float fast=smooth((band-1)/2)*smooth(-a.z/6)*smooth((65+a.z)/22)*clamp(p.speed/16);
    float cross=(height(a.x+.1f,a.z)-height(a.x-.1f,a.z))*5;
    float fore=(height(a.x,a.z+.1f)-height(a.x,a.z-.1f))*5;
    float calm=1-.82f*fast;
    const float still=w.bed>-999 ? w.bed+w.depth : 0;
    w.height=still+(w.height-still)*calm+height(a.x,a.z);
    w.dx=w.dx*calm+cross*g+fore*f; w.dz=w.dz*calm-cross*f+fore*g;
    w.streamX+=2.2f*fast*f; w.streamZ+=2.2f*fast*g;
    return w;
}
bool Channel::wall(float x,float z,float r,float& dx,float& dz) {
    return sea.wall(x,z,r,dx,dz) || run.wall(x,z,r,dx,dz);
}
bool Run::wall(float x,float z,float r,float& dx,float& dz) const {
    float best=0;
    auto segment=[&](Point a,Point b,float width) {
        float u=b.x-a.x,v=b.z-a.z;
        float t=clamp(((x-a.x)*u+(z-a.z)*v)/fmaxf(.0001f,u*u+v*v));
        float i=x-a.x-t*u,j=z-a.z-t*v,d=hypotf(i,j),push=r+width-d;
        if(push<=best) return;
        best=push;
        dx=d>.001f?i*push/d:push; dz=d>.001f?j*push/d:0;
    };
    if(plane.y<1.85f && hypotf(x-plane.x,z-plane.z)<8+r) {
        Point a=local(plane,x,z);
        for(float sign:{-1.f,1.f}) {
            for(int i=1;i<8;++i) {
                auto l=floats[i-1],q=floats[i];
                if(q.z==l.z) continue;
                float w=l.width+(q.width-l.width)*clamp((a.z-l.z)/(q.z-l.z));
                segment(aboard(plane,sign*track,0,l.z+(i==1?l.width:0)),
                    aboard(plane,sign*track,0,q.z),w);
            }
        }
    }
    if(fabsf(x-pier)<10 && fabsf(z-gap)<10)
        segment({pier+launchZ-launchLength+launchBeam,0,gap-launchSide},
                {pier+launchZ+launchLength-launchBeam,0,gap-launchSide},launchBeam);
    if(horn>0) segment({smack.x+3,0,smack.z-3},{smack.x-3,0,smack.z+3},1.85f);
    return best>0;
}
void Run::controls(const Hull& h,float& gas,float& steer) const {
    if(hold==Vault) { gas=.68f; steer=0; return; }
    if(carries()) { gas=h.speed>0?clamp(-h.speed*2,-1,0):0; steer=0; return; }
    if(phase<Displacement || phase>Step || gas<.4f) return;
    Point a=local(plane,h.x,h.z);
    if(fabsf(a.x)>11 || a.z< -23 || a.z>8 || fabsf(h.yaw)>.42f) return;
    // Fine helm beside a moving hull. Releasing the stick damps yaw.
    steer=fabsf(steer)<.05f?clamp(-4*h.yaw-.55f*h.turn,-1,1):steer*.52f;
    if(fabsf(a.x)<3.45f) return;
    float want=plane.speed-clamp((a.z+2.5f)*.92f,-6,4);
    gas=fminf(gas,clamp((want-h.speed)*.49f+.32f,-.68f,1));
}
bool Run::nearStep(const Hull& h) const {
    if(phase!=Step || plane.speed<18 || h.speed<12 || fabsf(h.yaw)>.58f) return false;
    auto a=local(plane,h.x,h.z);
    return fabsf(a.x)>track && fabsf(a.x)<12 && fabsf(a.z)<13;
}
void Run::jump(const Hull& h,bool down) {
    bool fresh=down && !pressed;
    pressed=down;
    if(hold==Helm) {
        if(!fresh || !nearStep(h)) return;
        hold=Vault; move=0; side=h.x>=plane.x?1.f:-1.f;
    }
    if(hold==Vault) {
        float u=++move/14.f;
        feet=aboard(h,.43f*(1-u),.18f+.735f*u+.81f*sinf(pi*u),.31f+2.19f*u);
        if(move<14) return;
        hold=Leap; move=0;
        // Spring across from the crown of the 2.5 m station, keeping her real momentum.
        float lateral=(side*(grip+.2f)+plane.x-feet.x)/.6f;
        float forward=(plane.z+1.15f-feet.z)/.6f+plane.speed;
        float up=9.81f*19*dt*.5f+(aboard(plane,side*track,top,0).y-feet.y)/.6f;
        velocity={h.vx+clamp(lateral-h.vx,-5.8f,5.8f),clamp(up,1.8f,3.7f),
            h.vz+clamp(forward-h.vz,-3.8f,4.8f)};
        return;
    }
    if(hold!=Leap) return;
    ++move;
    velocity.y-=9.81f*dt;
    feet.x+=velocity.x*dt; feet.y+=velocity.y*dt; feet.z+=velocity.z*dt;
    float across=side*(feet.x-plane.x)-track;
    float z=feet.z-plane.z;
    Point deck=aboard(plane,side*track,top,z);
    if(velocity.y<0 && phase==Step && fabsf(z)<=2.35f && across>=-.19f && across<=.92f &&
       feet.y-deck.y>=-.17f && feet.y-deck.y<=.13f) {
        hold=Hanging; move=0; along=clamp(z,-1.4f,1.65f);
    } else if(feet.y<=.12f) release();
}
void Run::release() { hold=Swimming; move=0; }
void Run::recover(Hull& h,Point swimmer) const {
    // The cut-out slows the boat, then she backs her ladder up to the swimmer.
    float x=swimmer.x-h.x,z=swimmer.z-h.z;
    float d=hypotf(x,z),err=boat::wrap(atan2f(-x,-z)-h.yaw);
    h.yaw=boat::wrap(h.yaw+clamp(err,-.075f,.075f));
    h.turn=h.slip=h.wheel=0;
    float v=clamp((4-d)*2,-4,2)*clamp(1-fabsf(err));
    h.speed+=clamp(v-h.speed,-.66f,.36f);
    if(fabsf(h.speed)<.05f) h.speed=0;
}
}
