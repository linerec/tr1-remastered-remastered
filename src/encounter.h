// Everyday behaviour on foot. Timings use the same 30 Hz clock as sparring.
#pragma once
#include "crowd_response.h"
#include "spar.h"

namespace trmod { namespace encounter {
using crowd::Profile;
enum Act { None, Notice, Yield, Jostle, Uneasy, Warn, Remember, Duck, Guard, Disengage, Offended, Accepted, Rejected };
inline const char* name(Act a) {
    constexpr const char* names[]={"none","notice","yield","jostle","uneasy","warn","remember","duck","guard","disengage","offended","accepted","rejected"};
    return names[a];
}

struct Approach {
    float distance, closing, lateral, speed;
    bool visible, facing, threatening, reaching;
};
// A teleport, crossing a different floor or a camera cut isn't a run-up.
inline Approach measure(street::Pose p,street::Pose prev,street::Pose other,bool visible,bool threat,bool reach) {
    float dx=other.x-p.x,dz=other.z-p.z;
    float vx=p.x-prev.x,vz=p.z-prev.z;
    float d=std::hypot(dx,dz),v=std::hypot(vx,vz);
    if(v>145 || std::fabs(p.y-prev.y)>130)v=0;
    const float closing=v>0 && d>0?(vx*dx+vz*dz)/d:0.f;
    const float lateral=v>0?(dx*vz-dz*vx)/v:0.f;
    return {d,closing,lateral,v,visible && std::fabs(other.y-p.y)<135,
        street::relative(other,p.x,p.z).v>-.22f*d,threat,reach};
}
struct Memory {
    int friction=0,fade=0,close=0,cool=0,impact=0,threat=0,away=0;
    int age=0,span=0,side=1,evade=0,apology=0;
    int interest=0,delay=0,quiet=0;
    float sourceX=0,sourceZ=0;
    bool nearby=false,displaced=false;
    float homeX=0,homeZ=0,dx=0,dz=0,look=0;
    Act act=None;
    void interrupt() { act=None;age=span=0;dx=dz=0; }
    void tick() {
        if(cool)--cool;
        if(impact)--impact;
        if(evade)--evade;
        if(apology)--apology;
        if(quiet)--quiet;
        if(delay)--delay;
        else if(interest)--interest;
        if(threat)--threat;
        if(fade && !--fade && friction>0){ --friction;fade=friction?180:0; }
    }
    // A small commotion can catch a walker's eye without stopping their route.
    bool overhear(Profile who,int item,float distance,float x,float z) {
        if(quiet || distance>2950+who.warmth*9 || (act!=None && act!=Notice))return false;
        delay=3+item%5+int(distance/420);
        interest=15+who.warmth/4;quiet=110;
        sourceX=x;sourceZ=z;
        return true;
    }
    void offend(int amount) {
        friction+=amount;
        if(friction>6)friction=6;
        fade=540;
    }
    void start(Act a) {
        act=a;age=0;dx=dz=0;
        if(a!=Notice)interest=delay=0;
        if(a==Yield)evade=55;
        span=a==Notice?23:a==Yield?18:a==Jostle?23:a==Duck?20:a==Guard?32:44;
        cool=span+42;
    }
    Act apologise(Profile who,int hits) {
        if(!friction || apology)return None;
        apology=300;
        // A first knock is usually forgiven. Repeated harm is remembered.
        if(hits>1 || friction>3 || (friction>=2 && who.aggression>who.warmth+20) ||
           (friction==3 && who.warmth<65))return Rejected;
        friction=0;fade=0;close=150;
        return Accepted;
    }
    Act sense(const Approach& p,Profile who,int item) {
        if(!p.visible || p.distance>1850) {
            close=0;
            if(++away>=32)nearby=false;
            return None;
        }
        away=0;
        bool arrived=!nearby && p.distance<1320;
        if(arrived)nearby=true;
        if(p.distance<492) {if(close<150)++close;} else close=0;
        // Contact and a raised guard can override polite attempts to make space.
        if(p.distance<368 && p.closing>13 && !impact && !p.reaching) {
            impact=45;
            offend(1);
            return friction>=2?Warn:Jostle;
        }
        if(p.threatening && p.distance<1170 && p.facing && !threat && !p.reaching) {
            threat=118;
            return who.courage<41?Duck:Guard;
        }
        if(p.reaching || p.threatening)return None;
        if(p.speed>23 && p.closing>19 && std::fabs(p.lateral)<314 &&
           p.distance<450+p.speed*6 && p.distance>360 && !impact &&
           (p.facing || p.speed>36) && !evade && (act==Notice || act==Remember || act==None))return Yield;
        if(close==24+(item%9) && !impact && (act==Notice || act==None)) {
            offend(1);
            return friction>1 || who.aggression>=75?Warn:Uneasy;
        }
        if(cool || act!=None)return None;
        if(arrived && friction)return Remember;
        if(arrived && (p.facing || p.speed>21))return Notice;
        return None;
    }
    spar::Mood hit(Profile who,int hits,bool protectedActor,bool glancing) {
        interest=delay=0;
        const int prior=friction;
        offend(glancing?1:2);
        interrupt();
        if(protectedActor || who.courage<24 || (who.courage<44 && hits>1))return spar::Flee;
        if(glancing && !prior && who.aggression<75)return spar::Watch;
        if(who.courage>=65 && who.aggression>=60 && (hits>=3 || prior>=4))return spar::Rush;
        if(who.courage>=38 && (who.aggression+prior*8>=56 || hits>=2))return spar::Angry;
        return who.courage<40?spar::Flee:spar::Watch;
    }
};

// Walking strikes do not steer the player. Resolve the first body across the
// hand's short sweep on the contact tick, including a pedestrian who just crossed.
struct Swing {
    spar::Move move=spar::Rest;
    int age=0,intended=-1;
    bool active() const {return move!=spar::Rest;}
    float weight() const {
        if(!active())return 0;
        return spar::ease((age+1)/4.f)*spar::ease((spar::length[move]-age)/6.f);
    }
    bool contact() const {return active() && age==spar::contact[move];}
    void advance(){if(active() && ++age>=spar::length[move])*this={};}
    static bool inLane(street::Local p,float height){
        return std::fabs(height)<=106 && p.v>=96 && p.v<=845 && std::fabs(p.u)<355;
    }
    float score(street::Local p,float height) const {
        if(!active() || !inLane(p,height))return -1;
        const float side=(move==spar::Left || move==spar::SlapLeft)?-1.f:1.f;
        const float cross=std::fabs(p.u-side*34);
        if(cross>174 || p.v>383 || std::hypot(p.v,p.u)>392)return -1;
        return p.v+.42f*cross;
    }
    // Compose the chest in actor space. The native gait still owns the pelvis and feet.
    void overlay(street::Frame& walking,const street::Frame& attack) const {
        if(!active() || walking.n!=15 || attack.n!=15)return;
        street::Frame upper=attack;
        upper.rot[7]=street::encode(street::decode(walking.rot[0]).inv()*
            street::decode(attack.rot[0])*street::decode(attack.rot[7]));
        auto result=walking;
        street::blend(result,walking,upper,weight());
        for(int j=7;j<15;++j)walking.rot[j]=result.rot[j];
    }
};
} }
