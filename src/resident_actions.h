// Voluntary behaviour shared by offline residents and the optional director.
// Urgent reactions, pathfinding and quest scripts retain control of the actor.
#pragma once
#include "bystander_pose.h"
#include "crowd_response.h"

namespace trmod { namespace daily {
// Values refer to the joint chains in west_traffic.maps, independent of
// which shoulder is on the left of this particular game model.
constexpr int freeChain(int rig) {
    switch(rig){
#include "../build/resident_arms.inc"
    default:return -1;
    }
}
enum Style : unsigned { Watch=1, Trade=2, Transport=4, Craft=8, Visitor=16, Office=32, Quiet=64 };
struct Identity { crowd::Profile traits; Style style; };
enum Context { Solo, Meet, Tense, Pair, Seat, Market, Clock, Memorial, Phone, Coast, Purchase, SaleDesk, Telephone };
struct Beat { street::Gesture gesture; int ticks; };
struct Script {
    unsigned id;
    const char* name;
    Context context;
    int hands;
    unsigned styles;
    Beat lead[3], reply[3];
    const char* clip;
    constexpr int length() const {
        return lead[0].ticks+lead[1].ticks+lead[2].ticks;
    }
    const Beat* sample(int& elapsed,bool other) const {
        if(elapsed<0)return nullptr;
        const Beat* beats=other?reply:lead;
        for(int j=0;j<3;++j){
            if(elapsed<beats[j].ticks)return beats+j;
            elapsed-=beats[j].ticks;
        }
        return nullptr;
    }
};
constexpr Script library[]={
#include "../build/resident_actions.inc"
};
constexpr unsigned count=unsigned(sizeof(library)/sizeof(*library));
constexpr bool valid() {
    static_assert(count>0 && count<=64,"The action mask has 64 bits");
    for(unsigned i=0;i<count;++i) {
        const auto& a=library[i];
        if(a.id!=i+1 || !a.styles || a.length()<24 || a.length()>(a.context>=Purchase?390:270) || (a.context>=Seat && !a.clip))return false;
        for(int j=0;j<3;++j){
            if(a.context==Pair && a.lead[j].ticks!=a.reply[j].ticks)return false;
            if(j && a.lead[j].ticks && !a.lead[j-1].ticks)return false;
        }
    }
    return true;
}
static_assert(valid(),"Check action IDs, durations and reply timing");
constexpr uint64_t bit(unsigned id) { return id && id<=count ? uint64_t(1)<<(id-1) : 0; }
inline const Script* find(unsigned id) { return bit(id)?&library[id-1]:nullptr; }
struct Options {
    int hands, otherHands;  // -1 if nobody else is available
    bool meeting, tense;
    uint64_t nearby=0; // physical actions backed by an available place and a pose
    uint64_t mask() const {
        uint64_t result=0;
        for(const auto& a:library){
            if(a.hands>hands || (a.context>=Seat && (meeting || !(nearby&bit(a.id)))))continue;
            if(tense ? a.context!=Tense :
               a.context==Tense || (a.context==Meet && !meeting) ||
               (a.context==Pair && (meeting || a.hands>otherHands)))continue;
            result|=bit(a.id);
        }
        return result;
    }
};

struct Routine {
    unsigned active=0,last=0,previous=0,turn=0;
    int peer=-1,start=0,ready=0,arrived=0,away=0,grievance=0;
    bool reply=false,met=false;
    int site=-1,blocked=0;
    bool approaching=false,leaving=false;
    // The action half of a plan is a one-shot suggestion, never a loop.
    uint32_t session=0,revision=0,stage=0;
    bool directed=false;
    float travel=0,limit=0;
    // Two quiet steps at most, leaving room between the actors. The clock
    // starts with a shared turn so both speakers reach the first beat together.
    int approach(float distance) {
        limit=std::fmax(0.f,std::fmin(580.f,(distance-980.f)*.5f));
        return 23+int(std::ceil(limit/16.f));
    }
    bool requested(uint32_t s,uint32_t r,uint32_t t) const {
        return session!=s || revision!=r || stage!=t;
    }
    void acknowledge(uint32_t s,uint32_t r,uint32_t t) {
        session=s;revision=r;stage=t;
    }
    void begin(unsigned id,int tick,int partner=-1,bool answering=false,bool fromPlan=false) {
        active=id;start=tick;peer=partner;reply=answering;directed=fromPlan;
        travel=limit=0;
        site=-1;blocked=0;approaching=false;
        leaving=false;
        ++turn;
    }
    void stop(int tick,bool completed) {
        if(!active)return;
        if(completed) {
            previous=last;last=active;
            if(library[active-1].context==Meet)met=true;
        }
        // Short interruptions never cause rapid re-entry.
        ready=tick+(completed?135+int((turn*71+active*31)%143):64);
        active=0;peer=-1;reply=directed=leaving=false;
        site=-1;blocked=0;approaching=false;
    }
    unsigned choose(uint64_t mask,Context preferred,Identity who,int item) const {
        uint64_t options=0;
        for(const auto& a:library)if(a.context==preferred)options|=bit(a.id);
        options&=mask;
        if(!options)return 0;
        if(options&~bit(last))options&=~bit(last);
        if(options&~bit(previous))options&=~bit(previous);
        unsigned winner=0;
        int best=-1;
        const auto seed=crowd::detail::mix(unsigned(item)*97u+turn);
        for(const auto& a:library)if(options&bit(a.id)) {
            int score=int(crowd::detail::mix(seed+a.id)%79);
            if(a.styles&who.style)score+=58;
            if(a.context==Meet && a.lead[0].gesture==street::Wave)score+=who.traits.warmth/2;
            if(a.context==Tense && a.lead[0].gesture==street::KeepBack)score+=who.traits.aggression/2;
            if(score>best){best=score;winner=a.id;}
        }
        return winner;
    }
};
} }
