#pragma once
#include "boat_sim.h"
#include <cmath>
#include <mutex>
namespace trmod::boat {
// Relative to still water, metres, right / up / forward.
struct Point { float x,y,z; };
inline Point aboard(const Hull& s,float x,float y,float z) {
    float c=std::cos(s.roll),b=std::sin(s.roll),f=std::sin(s.yaw),g=std::cos(s.yaw);
    float u=x*c+y*b,v=y*c-x*b;
    float a=z*std::cos(s.pitch)-v*std::sin(s.pitch);
    return {s.x+u*g+a*f,s.y+v*std::cos(s.pitch)+z*std::sin(s.pitch),s.z-u*f+a*g};
}
struct Picture {
    Hull s;
    bool visible=false,rider=false,cover=true,lamps=false;
    int tick=0;
};
struct Trail {
    struct Sample { float x,z,yaw,speed,turn,foam; };
    Sample path[376]={};
    int head=0,count=0;
    void add(const Hull& s) {
        if(head>=376) head=0;
        path[head++]={s.x,s.z,s.yaw,s.speed,s.turn,s.flying?0:clamp(s.speed/10)};
        if(count<376) ++count;
    }
};
inline Trail trail;
inline Picture picture;
inline std::mutex pictures;
}
