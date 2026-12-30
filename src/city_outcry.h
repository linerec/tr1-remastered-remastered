// Control thread. Positions in city units. The caller supplies the clock and the people.
#pragma once
#include "city_fight.h"
#include <atomic>
namespace trmod { namespace outcry {
inline std::atomic<bool> strong_words{false};
enum Event { Report, Killing, Road, Brawl, Found, Torn, Fall, Rail, Blast, Sea, Pop };
enum Kind { Startle, Yelp, Scream, Pant, Sob, Gag, Hurt, Agony, Moan, Last, Rage, Words };
enum State { Still, Running, Hiding, Shaken, Mourning, Pulling, Sick, Angry };
enum Old { GetDown=59, Run, HasGun, Away, Ambulance, Stay, Room, Smell, Wash, Stain, Stop, Shame };
enum { Voices=16, Lines=71, Limit=10 };
extern const char *const voices[Voices], *const kinds[Words+1];
struct Person {
    float x,y,z;
    int age;
    bool woman, coarse, polite;
};
struct Line { const char* group; char who; bool strong, quiet; const wchar_t *en,*ko; };
extern const Line lines[Lines];
struct Cry {
    uint32_t id,key;
    int voice,clip,line;
    Kind kind;
    float p[3], gain, mouth, metres;
    double start,end;
    int priority;
};
struct Crowd { float near_,far_,shaken; double gasp,scream,seconds; };
struct Take { int clip; float duration; };
using Lookup = bool (*)(uint32_t,Person&);
using Pick = Take (*)(int voice,Kind kind,int line,uint32_t seed,int attempt);
void reset(int citizens,uint32_t seed,Lookup lookup);
void recordings(Pick pick);
void legacy_length(uint32_t key,int ms);
void clatter(float x,float z);
bool dropped(float& x,float& z);
void clock(double seconds,float x,float z,bool armed,bool strong);
void heard(Event what,float x,float z,uint32_t witness,bool face=false,bool kin=false,bool hers=false);
void react(uint32_t id,State state,bool visible);
void speak(uint32_t id,Old line);
void hurt(uint32_t id,fight::Part part,fight::How how,float power,fight::Phase phase);
void wound(uint32_t id,fight::Part part,fight::How how);
void cut(uint32_t id);
void step();
int sounding(const Cry*& list);
const Cry* mouth(uint32_t id);
const Cry* caption();
const Crowd& crowd();
}
namespace fight {
void shock(outcry::Event event,float x,float z,uint32_t subject=~0u,float yaw=0);
}
}
