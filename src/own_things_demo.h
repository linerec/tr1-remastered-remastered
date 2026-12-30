#pragma once
#include "own_things_counter.h"
#include "city_gl.h"
#include "city_sound.h"
#include "torch.h"

namespace trmod {
namespace torch { Beam trace(const float*,const float*,float,bool); }
namespace account {
namespace sample {
inline std::atomic<int> light{};
inline std::mutex gate;
inline torch::Beam beam;
inline int steps=0, tooth=0; // control thread
constexpr float pitch=6.2831853f/15;
struct Cue { Model model; const char* sound; float y,gain,speed; };
constexpr Cue cues[]={
    {Cylinder,"d_match",.606f,.73f,1.48f},
    {Torch,"ra_switch",.13f,.84f,1.f},
    {Drum,"df_click",.22f,.74f,.95f}
};
}

inline bool lit(){return sample::light>0 && !halogen;}
inline torch::Beam sample_beam(){
    std::lock_guard<std::mutex> lock(sample::gate);
    auto b=sample::beam;
    if(sample::light<4)b.source[3]*=sample::light*.25f;
    return b;
}

// Only the first Action starts a use talk. The later one accepts the purchase.
inline void inspect(const std::string& id){
    const Thing* t=find(id);
    if(!t || *t->fitted || !available(*t,longLine))return;
    constexpr float m=torch::metre;
    for(auto& cue:sample::cues)if(t->model==cue.model){
        const float at[]={benchX-city::kX*1024-.04f*m,2560-benchY+402+cue.y*m,benchZ-city::kZ*1024+t->place};
        citysound::play(cue.sound,at,cue.gain,cue.speed);
    }
    if(t->model==Drum)sample::steps=5;
    if(t->model==Torch){
        // Cradle in fit_j_counter.py: 27 degrees up, 29 past the keeper.
        constexpr float d[]={-.77930f,-.45399f,.43197f};
        const float p[]={benchX-.02f*m+87*d[0],benchY-402-.13f*m+87*d[1],benchZ+87*d[2]};
        const auto b=torch::trace(p,d,.83f,true);
        std::lock_guard<std::mutex> lock(sample::gate);
        sample::beam=b;
        sample::light=24;
    }
}

inline void counter_tick(bool reset){
    if(reset){
        sample::light=0;
        sample::steps=sample::tooth=0;
        drumAngle=0;
        return;
    }
    if(sample::light>0)--sample::light;
    if(sample::steps){
        const float left=float(--sample::steps)/5;
        drumAngle=(sample::tooth+1-left*left)*sample::pitch;
        if(!sample::steps)sample::tooth=(sample::tooth+1)%15;
    }
}
} }
