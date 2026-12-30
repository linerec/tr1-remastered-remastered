#pragma once
// Town metres, still water at zero. Right, up, forward in the airframe.
#include "boat_frame.h"

namespace trmod::seaplane {
using boat::Point;
using boat::Hull;
constexpr float block=boat::block, lane=498*block, start=152*block, pier=357*block, gap=132*block;
constexpr float track=2.16f, top=.71f, rail=2.67f, grip=2.64f, span=8.53f;
constexpr float launchSide=-4.47f, launchZ=-2.46f, launchBeam=1.32f, launchLength=4.08f;
struct Section { float z,width,keel,crown; };
inline constexpr Section floats[]={
    {-4.8f,.24f,.09f,.56f},{-3.2f,.49f,-.08f,top},{-.42f,.56f,-.24f,top},
    {-.42f,.56f,-.43f,top},{1.9f,.56f,-.37f,top},{3.72f,.44f,-.19f,.8f},
    {4.85f,.22f,.24f,.94f},{5.22f,.018f,.74f,.99f}
};
enum Phase { Load, Engines, Taxi, Turn, Displacement, Hump, Step, Climb, Break, Round, Return, Align, Away };
enum Hold { Helm, Vault, Leap, Hanging, Swimming };
struct Run {
    Phase phase=Load;
    Hold hold=Helm;
    Hull plane;
    int ticks=0,age=0,move=0,boxes=0;
    bool seen=false,watching=false,pressed=false;
    float loading=0,rate=1,wind=0,spin[2]={},power[2]={},spray=0,side=1,along=0,stopAt=0;
    Point feet={},velocity={},smack={};
    float horn=0;
    Run() { plane.x=pier; plane.z=gap; plane.yaw=1.57079633f; }
    bool carries() const { return hold==Vault || hold==Leap || hold==Hanging; }
    bool quiet(const Hull& h) const;
    void change(Phase next);
    void advance(const Hull& h,bool driver,float gas,float water);
    void controls(const Hull& h,float& gas,float& steer) const;
    void jump(const Hull& h,bool down);
    void release();
    void recover(Hull& h,Point swimmer) const;
    bool nearStep(const Hull& h) const;
    float wake(float sideMetres,float aft) const;
    bool wall(float x,float z,float r,float& dx,float& dz) const;
};
struct Channel:boat::Lake {
    const Run& run;
    boat::Lake& sea;
    Channel(const Run& r,boat::Lake& s):run(r),sea(s) {}
    boat::Water at(float x,float z) override;
    bool wall(float x,float z,float r,float& dx,float& dz) override;
};
}
