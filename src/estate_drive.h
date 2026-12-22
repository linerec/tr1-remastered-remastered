// Westborough's short wheelbase 4x4. World coordinates and 30 Hz like bike_sim.h.
// Geometry is at .45 game units/mm. Local +X is the driver's side and +Z is forward.
#pragma once
#include <cmath>
#include <initializer_list>
#include "bike_sim.h"
#include "street_traffic.h"

namespace trmod { namespace estate {
constexpr float axle=531, track=333, wheel=174, exitSide=813;
struct Car {
    float x=0,y=0,z=0,yaw=0,speed=0,steer=0,roll=0,pitch=0,spin=0,rpm=850;
    int model=140,side=1;
    int brakeTicks=0;
    bool blocked=false;
    int gear=0, shiftTicks=0;
    float redline() const {return model==138?3500.f:model==140?4750.f:model==119?7600.f:6400.f;}
};
struct Point {float x,z;};
inline float clip(float x,float a,float b){return std::fmin(b,std::fmax(a,x));}
inline float approach(float v,float t,float d){return v+clip(t-v,-d,d);}
inline Point point(const Car& c,float u,float v){
    const float a=std::cos(c.yaw),b=std::sin(c.yaw);
    return {c.x+a*u+b*v,c.z-b*u+a*v};
}
inline Point local(const Car& c,float x,float z){
    const float a=std::cos(c.yaw),b=std::sin(c.yaw);
    return {(x-c.x)*a-(z-c.z)*b,(x-c.x)*b+(z-c.z)*a};
}
inline street::Pose pose(const Car& c){return {c.x,c.y,c.z,c.yaw};}
inline bool beside(const Car& c,float x,float y,float z){
    return street::reachable(pose(c),c.model,x,y,z);
}
inline float distance(const Car& c,float x,float z){
    return street::gap(street::spec(c.model),street::relative(pose(c),x,z));
}
inline Point doorway(const Car& c){
    auto b=street::spec(c.model);
    return point(c,b.door*c.side,b.seat);
}
inline bool exitClear(const Car& c,bike::World& world){
    const auto b=street::spec(c.model);
    for(float u:{b.width+180,b.door,b.door+138})for(float v:{-242.f,0.f,227.f}){
        Point p=point(c,u*c.side,v+b.seat);
        const auto g=world.at(p.x,c.y,p.z);
        float dx,dz;
        if(g.wall||g.steep||std::fabs(g.floor-c.y)>110||world.solid(p.x,c.y,p.z,&dx,&dz))return false;
    }
    return true;
}
inline bool transferClear(const Car& right,bike::World& world,bool sameSide){
    if(!exitClear(right,world))return false;
    const auto b=street::spec(right.model);
    // Room behind the open door for the player and beyond it for the driver.
    for(float u:{b.door,b.door+160,b.door+327}){
        for(float v:{-344.f,0.f,228.f,366.f}){
            if(v<0 && (!sameSide || u>b.door+160))continue;
            const auto p=point(right,u,v+b.seat);
            const auto g=world.at(p.x,right.y,p.z);
            float dx,dz;
            if(g.wall||g.steep||std::fabs(g.floor-right.y)>110||world.solid(p.x,right.y,p.z,&dx,&dz))return false;
        }
    }
    return true;
}
inline bool fits(Car& c,bike::World& world){
    // Contact patch at each wheel, sill and bumpers. A step larger than a kerb stops the vehicle.
    const auto b=street::spec(c.model);
    const float ax=b.axle,tr=b.track;
    float front=0,rear=0,lateral=0;
    for(float side:{-tr,tr})for(float end:{-ax,ax}){
        Point p=point(c,side,end);
        const auto g=world.at(p.x,c.y,p.z);
        if(g.wall||g.steep||std::fabs(g.floor-c.y)>168)return false;
        if(end>0)front+=.5f*g.floor;else rear+=.5f*g.floor;
        lateral+=(side>0?.5f:-.5f)*g.floor;
    }
    const float y=(front+rear)*.5f;
    const int count=c.model==138?10:6;
    for(float u:{street::sillInset-b.width,0.f,b.width-street::sillInset})for(int i=0;i<=count;i++){
        const float v=street::endInset-b.rear+(b.front+b.rear-2*street::endInset)*i/count;
        const Point p=point(c,u,v);
        const auto g=world.at(p.x,y,p.z);
        float dx=0,dz=0;
        if(g.wall||g.steep||std::fabs(g.floor-y)>185||world.solid(p.x,y,p.z,&dx,&dz))return false;
    }
    c.y=y;
    c.pitch=std::atan2(rear-front,2*ax);
    c.roll=std::atan2(lateral,2*tr);
    return true;
}
inline void tick(Car& c,bike::World& w,bike::Input in,bool stopping){
    const auto body=street::spec(c.model);
    const float throttle=stopping?0:clip(in.gas,0,1),brake=clip(in.brake,0,1);
    c.blocked=false;
    c.steer=approach(c.steer,clip(in.steer,-1,1),std::fabs(in.steer)<.03f?.17f:.095f);
    float v=c.speed;
    if(stopping||in.hand){
        v=approach(v,0,stopping?9.f:8.f);
        c.brakeTicks=0;
    }else if(brake>.06f){
        if(v>0){v=std::fmax(0.f,v-brake*8.5f);c.brakeTicks=0;}
        else if(++c.brakeTicks>7)v=approach(v,-47*brake,2.4f);
    }else{
        c.brakeTicks=0;
        if(throttle>.04f)v=v<0?approach(v,0,7):std::fmin(body.top,v+throttle*body.power*(1-v*v/((body.top+2)*(body.top+2))));
        else v=approach(v,0,.73f+.004f*std::fabs(v));
    }
    // A bicycle steering model about the rear axle, with an upper bound on lateral acceleration.
    const int steps=1+int(std::fabs(v)/54.f);
    const float ds=v/steps;
    const float maxYaw=std::fmin(.087f,10.f/std::fmax(1.f,std::fabs(v)))/steps;
    const float da=clip(ds*std::tan(.512f*c.steer)/(2*body.axle),-maxYaw,maxYaw);
    if(ds!=0)for(int k=0;k<steps;k++){
        Car t=c;
        t.yaw=bike::wrap(c.yaw+da);
        t.x+=ds*std::sin(c.yaw+.5f*da)+body.axle*(std::sin(t.yaw)-std::sin(c.yaw));
        t.z+=ds*std::cos(c.yaw+.5f*da)+body.axle*(std::cos(t.yaw)-std::cos(c.yaw));
        if(!fits(t,w)){c.blocked=true;v=0;break;}
        t.spin=bike::wrap(c.spin-ds/body.tyre);
        c=t;
    }
    c.speed=v;
    // Audio ratios only. Hysteresis avoids hunting at a gear boundary.
    constexpr float top[]={.245f,.41f,.62f,.845f,1.09f};
    const float speed=std::fabs(v)/body.top;
    if(c.shiftTicks>0)--c.shiftTicks;
    if(v<=0){c.gear=0;c.shiftTicks=0;}
    else if(!c.shiftTicks){
        if(c.gear<4 && speed>.93f*top[c.gear]){++c.gear;c.shiftTicks=4;}
        else if(c.gear>0 && speed<.72f*top[c.gear-1]){--c.gear;c.shiftTicks=3;}
    }
    const float revs=v<0?.56f*std::fabs(v)/47.f:std::fmax(.30f*throttle,speed/top[c.gear]);
    c.rpm=approach(c.rpm,850+(c.redline()-850)*clip(revs,0,1),530);
}
} }
