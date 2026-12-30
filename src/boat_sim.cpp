#include "boat_sim.h"
#include <cmath>
#include <algorithm>

namespace trmod::boat {
float clamp(float x,float a,float b) { return x<a?a:x>b?b:x; }
float wrap(float a) { return std::remainder(a,6.28318531f); }
static float ease(float v,float lo,float hi) {
    float x=clamp((v-lo)/(hi-lo));
    return x*x*(3-2*x);
}
void place(Hull& s,Lake& lake,float x,float z,float yaw) {
    s={}; s.x=x; s.z=z; s.yaw=wrap(yaw);
    settle(s,lake.at(x,z));
}
// The transom corners, parallel chines and taper to the cutwater.
struct Disc { float side,along,r; };
static constexpr Disc frame[]={
    {0,3.46f,.24f},{0,3,.46f},{0,2.4f,.7f},{0,1.7f,.9f},{0,.9f,1.05f},
    {0,.1f,1.1f},{0,-.65f,1.1f},{0,-1.4f,1.09f},{0,-2.16f,1.06f},
    {0,-2.73f,.97f},{-.57f,-3.27f,.42f},{.57f,-3.27f,.42f}
};
static bool contact(const Hull& s,Lake& lake,float& nx,float& nz,float& lever) {
    float f=std::sin(s.yaw), g=std::cos(s.yaw), best=0;
    for(auto d:frame) {
        float x=d.along*f+d.side*g,z=d.along*g-d.side*f,dx,dz;
        if(lake.wall(s.x+x,s.z+z,d.r,dx,dz) && dx*dx+dz*dz>best) {
            best=dx*dx+dz*dz; nx=dx; nz=dz; lever=z*dx-x*dz;
        }
    }
    return best>1.e-9f;
}
bool fits(const Hull& s,Lake& lake) {
    float x,z,l;
    return !contact(s,lake,x,z,l);
}
// JOY tide. Once the bilge takes the sand the level can fall away
// altogether. A passing wave alone cannot lift a stranded boat.
void settle(Hull& s,const Water& w) {
    s.sand=w.sand && !w.ramp && w.depth<.32f;
    s.ground=s.sand ? ease(.32f-w.depth,0,.32f) : 0;
    const float floor=(w.bed>-999 ? w.bed : w.height-w.depth)+.32f;
    s.y=s.sand ? (std::max)(floor,w.height*(1-s.ground)+floor*s.ground) : w.height;
    s.pitch=(1-s.ground)*(w.dx*std::sin(s.yaw)+w.dz*std::cos(s.yaw));
    s.roll=(1-s.ground)*(w.dx*std::cos(s.yaw)-w.dz*std::sin(s.yaw))+.22f*s.ground;
    s.vx=s.vz=s.vy=s.slap=s.rub=s.thud=0;
}
void step(Hull& s,Lake& lake,float throttle,float steer) {
    const Water w=lake.at(s.x,s.z);
    throttle=clamp(throttle,-1,1); steer=clamp(steer,-1,1);
    s.slap=s.rub=s.thud=0;
    s.sand=w.sand && !w.ramp && w.depth<.32f;
    if (s.sand && w.depth<=0 && !s.flying) {
        settle(s,w);
        s.speed=s.turn=s.plane=s.load=0;
        return;
    }
    float old=s.speed, speed=std::abs(old), hump=ease(old,4,6.8f)*(1-ease(old,7,10));
    s.plane=ease(old,8,10.5f);
    s.wheel+=.29f*(steer-s.wheel);
    s.swing*=.92f;
    if(throttle<.1f && s.load>.55f && old>6 && s.swing<.05f) s.swing=1;
    if(!s.flying) {
        float drag=1.12f+.018f*speed*speed;
        float power=5.1f-2.85f*hump-.48f*s.plane;
        float a=throttle>0 ? (old<0?8.f:power*clamp((25-old)*.33f)) :
                             (old>0?8.7f:2.8f*clamp(4+old));
        float thrust=mass*a*throttle;
        s.speed+=dt*thrust/mass;
        float loss=dt*((1-std::abs(throttle))*drag+.11f*speed*std::abs(s.wheel)+
                       (s.sand && old>0 ? 49.f:0));
        s.speed-=clamp(s.speed,-loss,loss);
        if(s.sand && old>=0 && throttle>=0 && s.speed<.25f) s.speed=0;
        float rate=clamp(speed*.24f,0,1.35f)*clamp(11/(speed+.1f),.39f,1);
        s.turn+=.21f*(s.wheel*rate*(old<0?-1:1)*(1+.95f*s.swing)-s.turn);
    }
    s.load+=.19f*(std::abs(throttle)-s.load);
    s.rpm+=.14f*(.14f+.32f*s.load+.53f*speed/25-.11f*hump-s.rpm);
    // The keel holds the bow. The direction of travel catches up as the stern bites.
    float twist=dt*s.turn;
    s.slip=clamp((s.slip-twist)*(s.flying?1.f:.86f+.085f*s.swing),-.69f,.69f);
    float dir=s.yaw+twist+s.slip;
    s.vx=std::sin(dir)*s.speed+(s.sand?0:w.streamX);
    s.vz=std::cos(dir)*s.speed+(s.sand?0:w.streamZ);
    // Less than a cutwater radius of travel per probe, including rotation.
    int n=1+int((dt*std::hypot(s.vx,s.vz)+halfLength*std::abs(twist))/.19f);
    for(int i=0;i<n;++i) {
        float x=s.x,z=s.z,yaw=s.yaw;
        s.x+=s.vx*dt/n; s.z+=s.vz*dt/n; s.yaw=wrap(s.yaw+twist/n);
        for(int pass=0;pass<5;++pass) {
            float dx=0,dz=0,arm=0;
            if(!contact(s,lake,dx,dz,arm)) break;
            float d=std::hypot(dx,dz);
            dx/=d; dz/=d; arm/=d;
            s.x+=dx*(d+.002f); s.z+=dz*(d+.002f);
            float hit=-(s.vx*dx+s.vz*dz);
            if(hit>0) {
                float hard=ease(hit/(speed+.05f),.27f,.8f);
                s.vx+=dx*hit*(1+.23f*hard); s.vz+=dz*hit*(1+.23f*hard);
                float out=std::hypot(s.vx,s.vz);
                if(hard>.3f) s.thud=(std::max)(s.thud,hit);
                else s.rub=(std::max)(s.rub,out);
                float angle=wrap(std::atan2(s.vx,s.vz)-s.yaw);
                bool back=std::cos(angle)<0;
                s.speed=out*(back?-1:1);
                s.slip=wrap(angle+(back?3.14159265f:0));
                if(std::abs(arm)<.08f) arm=.35f;
                s.turn=clamp(arm*.6f,-1.15f,1.15f);
                twist=dt*s.turn;
            }
            if(pass==4 && !fits(s,lake)) { s.x=x; s.z=z; s.yaw=yaw; twist=0; }
        }
    }
    Water a=lake.at(s.x,s.z);
    if(old>=5 && s.speed<5) s.nod=1;
    s.nod=clamp(s.nod-dt*.82f);
    float wave=std::sin(6.2831853f*s.nod)*s.nod;
    float grade=a.dx*std::sin(s.yaw)+a.dz*std::cos(s.yaw);
    float h=a.height+.15f*s.plane-.19f*wave;
    s.ground=0;
    if (a.sand && !a.ramp && a.depth<.32f) {
        Hull rest=s;
        settle(rest,a);
        s.ground=rest.ground;
        h=rest.y;
    }
    float rise=(h-s.y)/dt;
    if(!s.flying && !s.sand && speed>9 && s.vy>.72f && rise<s.vy-1.05f) s.flying=true;
    if(s.flying) {
        s.air+=dt; s.vy-=9.81f*dt; s.y+=s.vy*dt;
        if(s.y<=h) {
            s.slap=clamp((-s.vy+grade*s.speed)*(.13f+std::abs(s.pitch-grade)*.48f));
            s.speed*=1-.26f*s.slap*ease(s.slap,.32f,.95f);
            s.flying=false; s.air=0;
        }
    }
    if(!s.flying) {
        s.vy=clamp(a.ramp?grade*s.speed:clamp(rise,-6,1.5f+std::abs(grade*s.speed)),-6,8);
        s.y=h;
    }
    float trim=.1047f*hump+.0436f*s.plane+wave*.074f;
    float pitch=s.flying ? .025f+s.vy*.029f : trim+clamp(grade,-.22f,.32f);
    s.pitch+=.3f*(pitch-s.pitch);
    s.roll+=.17f*(.22f*s.ground+(1-s.ground)*clamp(s.turn*s.speed*.027f+(a.dx*std::cos(s.yaw)-a.dz*std::sin(s.yaw)),-.349f,.349f)-s.roll);
}
void Wash::add(const Hull& s) {
    if(++tick%4==0) {
        crest[head]={s.x,s.z,s.flying?0:clamp(s.speed/15),tick};
        head=(head+1)%60;
    }
}
float Wash::at(float x,float z) const {
    float h=0;
    for(auto c:crest) if(c.strength>0) {
        float age=(tick-c.tick)*dt, dx=x-c.x,dz=z-c.z;
        if(dx*dx+dz*dz>1600) continue;
        float k=std::hypot(dx,dz)-age*4.5f;
        if(std::abs(k)<2.5f) h+=c.strength*std::cos(1.6f*k)*(1-.4f*std::abs(k))/(1+age);
    }
    return clamp(h*.11f,-.22f,.22f);
}
float clearance(const Hull& s,float x,float z,float radius,float& dx,float& dz) {
    float f=std::sin(s.yaw),g=std::cos(s.yaw);
    float ahead=(x-s.x)*f+(z-s.z)*g, side=(x-s.x)*g-(z-s.z)*f;
    float r=radius+4, outer=r+6;
    float length=std::hypot(side,ahead-clamp(ahead,-5,clamp(s.speed*.72f,0,20)));
    float offset=outer*(1-ease(length,r,outer));
    dx=g*offset*(side<0?-1:1); dz=-f*offset*(side<0?-1:1);
    return offset;
}
}
