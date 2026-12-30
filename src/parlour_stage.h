// Three cords running over a teaspoon. One fixed step per control tick.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace parlour {
struct Keys {
    int side=0;
    bool pull=false, pay=false, leave=false;
};
inline Keys controls(unsigned bits,int x,int y,bool back) {
    return {int(x>48 || (bits&0x808))-int(x< -48 || (bits&0x404)),
            (bits&0x2000040)!=0,y>48 || (bits&1),back || (bits&4096)!=0};
}
inline float clamp01(float x) { return std::clamp(x,0.f,1.f); }
struct Cord {
    // Extension and rate in metres and m/s. A slack string can never push.
    float pull=0, height=0, speed=0, tension=0, swing=0, spin=0;
    void step(float mass,float travel,float impulse) {
        const float gravity=9.81f;
        const float rest=mass*gravity/44;
        for (int i=0;i<6;++i) {
            float length=travel*pull-height+rest;
            tension=length>0 ? (std::max)(0.f,44*length-.68f*speed) : 0;
            speed+=(tension/mass-gravity-.9f*speed)/180;
            height+=speed/180;
            if (height<0) { height=0; speed=(std::max)(0.f,-.2f*speed); }
            if (height>travel) { height=travel; speed=(std::min)(0.f,-.2f*speed); }
            spin+=(impulse*26-2.4f*spin-gravity*std::sin(swing)/(.25f-height))/180;
            swing+=spin/180;
        }
    }
};
enum Cue { Quiet, Pluck, Plop, Click, Drip, Bow };
struct Stage {
    Cord line[3];
    int act=1, chosen=0, last=0, rescue=0, mistake=0, knocks=0;
    float water=.0254f, basin=.002f, wet=0, cherry=0, velocity=0, ripple=0, splash=0;
    float turn=0, hand=0;
    bool active=false, released=false, latched=false, trap=false, linked=false, finished=false;
    static constexpr float travel=.155f;
    float rise(int i) const { return line[i].height/travel; }
    float curtain() const { return act>1?1.f:rise(0); }
    float moon() const {
        if (rescue) return .048f+.238f*clamp01((41-rescue)/24.f);
        return act>1?.334f:.258f+.15f*rise(1)-.222f*rise(0);
    }
    float lift() const { return act==1 ? 0 : act==2 ? rise(1) : 0; }
    float stop() const { return act==1 ? rise(2) : act==2 ? rise(2) : .52f; }
    float grip(int i) const { return .31f-.139f*line[i].pull; }
    void start() { active=true; released=false; last=0; }
    void leave() { active=false; }
    void next(int n) {
        act=n; released=false; linked=false; mistake=0;
        for(auto& l:line) l=Cord{};
    }
    void fault(int kind) { mistake=kind; ++knocks; }
    Cue step(Keys k) {
        if (!active) return Quiet;
        if (k.leave) { leave(); return Quiet; }
        if (finished) return Quiet;
        if (act==4) {
            turn=clamp01(turn+.0225f);
            if (turn>=1) { finished=true; return Bow; }
            return Quiet;
        }
        if (!k.pull) released=true;
        bool change=k.side!=0 && k.side!=last;
        last=k.side;
        const int was=chosen;
        if (change) chosen=std::clamp(chosen+k.side,0,2);
        hand+=(chosen-hand)*.35f;
        const bool doing=k.pull && released;
        Cue sound=Quiet;
        if (rescue) {
            if (--rescue==0) { line[0]=Cord{}; line[1]=Cord{}; released=false; }
            if (rescue==34) sound=Drip;
        }
        // Only the sluice ropes lack a pin. Keep the middle one in the
        // left hand by crossing to the red cord without letting go.
        if (act==3) {
            if (!doing || chosen!=0) linked=false;
            else if (was==1 && chosen==0 && rise(1)>.80f) linked=true;
        }
        for(int i=0;i<3;++i) {
            auto& l=line[i];
            const float old=l.pull;
            const bool work=doing && chosen==i && !(rescue && i<2);
            if (work) {
                l.pull=clamp01(old+(k.pay?-1.f:1.f)/78);
                if ((old==0 || old==1) && l.pull!=old) { sound=Pluck; mistake=0; }
            }
            if (act==3 && i<2 && !work && !(i==1 && linked)) l.pull=clamp01(old-.034f);
            if (act==1 && i==2 && !work && std::fabs(old-.5f)<.10f) l.pull=.5f;
            if (act==2 && i==1 && !trap && old>=.91f && latched) l.pull=1;
            if (l.pull!=old && (l.pull==0 || l.pull==1)) sound=Click;
            l.step(i==2?.017f:.011f,travel,(l.pull-old)*30);
        }
        ripple=(ripple+splash/30)*.94f;
        splash=(splash-ripple*6.2f)*.91f;
        const float red=rise(0),blue=rise(1),gold=rise(2);
        if (act==1) {
            // The curtain and moon share a running end. The stopper has
            // to sit in the fork halfway down before the line can be made fast.
            if (!rescue && moon()<.064f) {
                rescue=51; fault(1); splash=.29f; sound=Plop;
                line[0]=Cord{}; line[1]=Cord{};
            } else if (!rescue && red>.92f && blue>.91f) {
                if (std::fabs(gold-.5f)<.06f && !k.pull && std::fabs(line[2].speed)<.014f) {
                    next(2); return Click;
                }
                if (gold>.89f && !mistake) fault(2);
            }
        } else if (act==2) {
            // The catch bears the weight until the lift takes it. A pulled
            // catch springs back if it hits the lip under the boards.
            if (!latched && gold>.74f) {
                if (blue>.91f) { latched=true; sound=Click; }
                else { line[2]=Cord{}; fault(3); sound=Click; }
            }
            if (!trap && red>.82f) {
                if (latched) { trap=true; sound=Click; }
                else { line[0]=Cord{}; fault(4); sound=Click; }
            }
            if (trap && blue<.05f) {
                next(3); splash=.17f; return Plop;
            }
        } else {
            // A shallow channel. Head drives the current, the wet wafer
            // bends, and the fruit moves with the current between the gates.
            const float opening=clamp01((gold-.12f)/.88f);
            const float feed=opening*.00045f;
            const float out=linked ? clamp01((red-.15f)*1.3f)*blue*wet : 0;
            const float flux=out*std::sqrt(19.62f*(std::max)(0.f,basin-.002f));
            water=std::clamp(water-feed+.00020f,.009f,.0254f);
            if (basin<.009f && feed>0 && ripple<.0002f) { splash=.04f; sound=Drip; }
            basin=std::clamp(basin+feed-.0013f*flux-.000013f,.002f,.0254f);
            wet=clamp01(wet+clamp01((basin-.007f)/.012f)/98);
            if (red>.45f && !linked && !mistake) fault(5);
            if (linked && red>.7f && wet<.5f && !mistake) fault(6);
            velocity+=(flux*.27f-velocity)*.12f;
            cherry=clamp01(cherry+velocity/(30*.174f));
            if (!linked && cherry<1) { velocity=0; cherry=clamp01(cherry-.017f); }
            if (cherry>=1) { act=4; linked=false; mistake=0; return Click; }
        }
        return sound;
    }
};
} }
