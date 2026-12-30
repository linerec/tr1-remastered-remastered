// Control thread, city units. Pass the nearby citizens, including those still out of earshot.
#pragma once
#include <atomic>
#include <cstdint>
namespace trmod { namespace hum {
constexpr uint32_t None=~0u;
constexpr int Limit=7, Groups=5, Voices=24;
enum Kind { Pair, Phone, Box, Solo, Call, Greet, Vendor, Bump, Hard, Again, Enough, Behind,
            Miss, Spill, Flip, Climbs, Lands, Way, Stares, Follows, Wet, Hurts, Car, Noise };
enum Condition { Men, Women, Mixed, Man, Woman, Young, Old, Friends, Spouse, Work, Sweet, Walk, Stand,
    Sit, Am, Pm, Eve, Night, Sat, Sun, Rain, Cold, Hot, Fog, Wind, Dry, Dec, Summer,
    High, Market, Beach, Quay, Station, Park, Stop, Queue, Pub, Church, Homes };
using Mask=uint64_t;
constexpr Mask bit(Condition c) { return Mask(1)<<c; }
struct Person {
    float x=0,y=0,z=0,yaw=0;
    int age=0,doing=0;
    uint32_t company=None;
    Mask relation=0,place=0;
    bool woman=false,walking=false,seated=false,hurry=false,telephone=false,box=false,
        indoors=false,vendor=false,business=false,busy=false;
};
struct Context {
    float x=0,z=0,hour=12;
    int day=1;
    Mask weather=0,place=0;
    bool quiet=false,indoors=false;
};
struct Line { const char* group; bool b,laugh; float pause; const wchar_t *en,*ko; };
struct Piece { const char* name; Kind kind; Mask yes,no; int first,count; };
extern const Piece pieces[];
extern const Line lines[];
extern const int words,stories;
extern const char *const voices[Voices];
enum Sound { Cough, Sneeze, Sniff, Laugh, Giggle, Sigh, Yawn, Hum, Whistle, Throat, Kiss, Oof, Huh, Tut, Ring, Sounds };
extern const char *const sounds[Sounds];
struct Take { int clip=-1; float duration=0; const uint8_t* curve=nullptr; int samples=0; float pause=-1; uint32_t numbers=1,rounds=0; };
struct Speech {
    uint32_t id,key;
    int voice,clip,piece,line;
    Kind kind;
    float p[3],mouth,gain;
    double start,end;
    bool open=false;
};
struct Role {
    uint32_t other=None;
    bool reply=false,talks=false,phone=false,box=false,nods=false,laughs=false,stop=false;
    float mouth=0,elapsed=0;
};
struct Group { float p[3],gain; int people; bool inside; };
using Lookup=bool(*)(uint32_t,Person&);
using Pick=Take(*)(int voice,int line,uint32_t seed); // negative line = -1-Sound
inline std::atomic<int> setting{3};
void reset(int citizens,uint32_t seed,Lookup lookup);
void recordings(Pick);
void cut(float x,float z);
void duck(bool busy);
void step(float dt,const Context&,const uint32_t* ids,int n);
bool reply_busy(bool reserve=false); // JOY q_folk. Includes the written fallback.
bool answer(uint32_t id,Kind why,int* strikes=nullptr);
bool role(uint32_t id,Role&);
bool engaged(uint32_t id);
bool enough(uint32_t id);
int sounding(const Speech*& list);
const Group* groups();
float master();
} }
