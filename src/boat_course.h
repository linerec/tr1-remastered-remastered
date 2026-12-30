#pragma once
#include "boat_sim.h"
#include <cmath>

namespace trmod::boat {
// Town blocks. Each line is crossed in the direction (fx,fz).
struct Line {
    float u,v,fx,fz,width;
    bool crossed(float x,float z,const Hull& s) const {
        x-=u*block; z-=v*block;
        float dx=s.x-u*block,dz=s.z-v*block;
        float a=x*fx+z*fz,b=dx*fx+dz*fz;
        if(a>=0 || b<0) return false;
        float t=a/(a-b);
        return std::abs((x+t*(dx-x))*fz-(z+t*(dz-z))*fx)<width*block;
    }
};
constexpr Line yellow={497,216,0,1,6};
constexpr Line harbour[]={{413,180,1,0,6},{462,149,1,0,7},{497,190,0,1,8},
    {497,311,0,1,7},{482,336,-1,0,4},{475,335,-1,0,3.2f}};
constexpr Line bridges[]={{319,213,-1,0,4},{275,224,-1,0,4},{215,247,-1,0,4},
    {173,247,-1,0,4},{115,230,-1,0,4},{55,244,-1,0,4},{19,258,-1,0,4}};
constexpr Line coastRun[]={{400,118,0,-1,6},{400,53,0,-1,5},{453,26,1,0,10},
    {486,58,0,1,11},{445,96,0,1,6},{472,145,1,0,9},{498,206,0,1,5}};
struct Course { const Line* marks; int count; };
constexpr Course courses[]={{harbour,6},{bridges,7},{coastRun,7}};
template<class F> void cans(F emit) {
    auto pair=[&](const Line& q,int colour) {
        for(int i=-1;i<=1;i+=2)
            emit((q.u+i*q.width*q.fz)*block,(q.v-i*q.width*q.fx)*block,colour,i);
    };
    pair(yellow,3);
    for(int k=0;k<3;++k) for(int i=0;i<courses[k].count-(k==0);++i) pair(courses[k].marks[i],k);
}
struct Trial {
    int run=-1,next=0,elapsed=0;
    int update(float x,float z,const Hull& s) {
        if(run>=0 && ++elapsed>30*300) run=-1;
        for(int i=0;i<3;++i) if(courses[i].marks[0].crossed(x,z,s)) {
            run=i; next=1; elapsed=0; return -1;
        }
        if(run<0) return -1;
        auto& c=courses[run];
        if(c.marks[next].crossed(x,z,s) && ++next==c.count) {
            int finished=run; run=-1; return finished;
        }
        return -1;
    }
};
struct Slip { float u,v; const char* name; };
constexpr Slip slips[]={{362,124,"boat_slip"},{383,211,"boat_barge"},{399,232,"boat_dredger"}};
constexpr float grade=.245f;
inline int deck(float x,float z,Water* w=nullptr) {
    for(int i=0;i<3;++i) {
        float a=z-slips[i].v*block;
        if(std::abs(x-slips[i].u*block)>2.65f || a< -4 || a>4) continue;
        float h=(a+4)*grade-.16f;
        if(w && h>w->height) { w->height=h; w->dx=0; w->dz=grade; w->ramp=true; }
        return i;
    }
    return -1;
}
struct Jump {
    int ramp=-1;
    int update(float x,float z,bool air,const Hull& s) {
        if(!air && s.flying) ramp=deck(x,z);
        if(air && !s.flying && ramp>=0) {
            int i=ramp; ramp=-1;
            if(s.z-slips[i].v*block>10) return i;
        }
        return -1;
    }
};
}
