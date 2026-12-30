// Control thread, room metres. Feed the output of both step and use before
// the story clears it. The camera and moving works are sampled at mix time.
#pragma once
#include "city_closed.h"
#include "city_mix.h"

namespace trmod { namespace city { namespace closed {
struct Listener {
    Point ear;
    float yaw=0, water=0, pool=0, fan=0, foot=0;
    float crane=0, trolley=0;
    Point chain, pack, inspector, flare;
    float hiss=0; // railway signal
    float table=0, flow=0, air=1;
    int rats=0, round=0;
    bool lamps=true, live=false, wet=false, submerged=false, climbing=false;
    bool threat=false, man=false, record=false, attached=false;
};
class Sound {
public:
    void cues(const Output& out);
    void cue(const char* name,Point at,float gain);
    void warn() { thin=2*hz; }
    void step(const Story& story,const Listener& at,citymix::Scene& mix,const citymix::Bank& bank);
private:
    struct Voice {
        citymix::Play play;
        Point at;
        const char* name=nullptr;
        float level=0, near_=0, reach=0, left=0;
        bool incident=false;
    };
    struct Layer {
        citymix::Play play;
        float want=0;
    };
    Voice active[20]{};
    enum LayerId { Detail=Lock+1, Passing, Clocks, Cloth, Power, Moving, Chain, Current, Heart, Air, Rats, Fuse, Layers };
    Layer layers[Layers]{};
    Cue pending[12]{};
    uint16_t last[128]{}; // Last clip per group, for alternate soles and repeated cues.
    int waiting=0, next=0, thin=0, rest=0;
    const char* lastFar=nullptr;
    float walked=0, climbed=0, hush=1;
    Point man, feet;
    Listener before;
    const citymix::Bank* lower=nullptr;
    Room previous=Away;
    unsigned seed=2347, serial=0;
    float random();
    void event(const Story& story);
};
} } }
