#pragma once
#include "stride_core.h"

namespace trmod { namespace stride {
// Degrees, cycles per second, damping ratio and city units. One clock
// for the figure in the game and the curves printed by the offline walk.
struct Tune {
    float hz,damping,run,dash,start,stop,shoulder,pass,gap,knee,brake,rise;
};
constexpr Tune tune{3.f,.8f,5,9,5,4,12,23,62,28,13,13};     // knee, brake: her boots stay on the ground now, so all of it goes into the knees
struct Spring {
    float at=0,v=0;
    float to(float target) {
        const float w=6.2831853f*tune.hz/30.f;
        for (int k=0;k<4;++k) {
            v+=.25f*(w*w*(target-at)-2*tune.damping*w*v);
            at+=.25f*v;
        }
        return at;
    }
};
struct Weight {
    Spring bank,pitch,twist,hips,road;
    float last=0,body=0,lean=0,drive=0;
    int bend=0;
    bool live=false;
    void follow(const State& s,const Wish& w,bool off,float y,float ahead,float pass,bool gap,bool wall,float deck=0,float grade=0) { // JOY grid
        // A lift under her boots takes hips and all along. Standing still she can only have been carried.
        if (live && !off) {
            if (!deck && s.v<2 && std::fabs(y-last)<150) deck=y-last;
            road.at+=deck; body+=deck;
        }
        last=y;
        if (off || !live) { road={y,0}; body=y; live=!off; }
        const float limit=s.v>54 ? tune.dash : tune.run;
        if (std::fabs(s.turn)>.025f) {
            lean=std::fmax(-1.f,std::fmin(1.f,s.turn*2.1f));
            bend=5;
        } else if (bend) --bend;
        else lean*=.6f;
        drive=wall ? -1.f : s.push>1 ? 1.f : s.push<-.05f ? -1.f : .62f*drive;
        bank.to(lean*limit);
        pitch.to(drive*(drive<0 ? tune.stop : tune.start)+std::fmax(-4.f,std::fmin(6.f,grade*10)));
        twist.to(pass*(gap ? tune.gap : tune.pass)+lean*tune.shoulder);
        const float down=hips.to(tune.knee*w.bend+tune.brake*std::fmax(0.f,-drive));
        const float goal=road.to(y+.4f*(ahead-y))-down;
        body+=std::fmax(-tune.rise,std::fmin(tune.rise,goal-body));
        // A sustained grade can rise faster than the stair spring.
        if (grade!=0) body=y-down+std::fmax(-16.f,std::fmin(16.f,body-y+down));
    }
};
} }
