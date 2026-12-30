// What the talk, walkers and Lara's existing sparring need of a street fight.
#pragma once
#include "city_mind.h"

namespace trmod { namespace brawl {
inline int eyes = 0; // witnesses of the deed being reported
void join(minds::World& w);
void reset();
void step(float dt);
inline void (*private_word)(uint32_t, const minds::Talk&) = nullptr;

enum Choice { Nothing, Kind, Shake, Arm, Hug, Hand, Cheek, Insult, Threat, Push, Slap, Apology, Mock };
Choice words(const wchar_t* line);
// One head decides. While she talks to him the wills (city_will.cpp) choose what an insult or a kindness leads to, and here only his
// temper rises; when it has come to hands they hand him over: Push, Slap, Threat for his fists, Hug, Cheek, Arm, Hand.
struct Spoken { Spoken(uint32_t c) { to() = c; } ~Spoken() { to() = ~0u; } static uint32_t& to() { static uint32_t c = ~0u; return c; } };
bool takes(uint32_t who, Choice how);
void insulted(uint32_t who, bool threat);             // the deed of it: he keeps it, and so does whoever stood by
const wchar_t* label(Choice which, bool ko);
const wchar_t* offer(uint32_t who, Choice which, bool ko);
bool adult(uint32_t who);
bool leaves(uint32_t who);
bool says(uint32_t& who, const wchar_t*& en, const wchar_t*& ko);
int equipment(float at[3],float& yaw);
int helmets();                                         // render thread, negative while searching

constexpr int first = 1 << 20;                        // citizen numbers never go to item_at()
int nearest(float x, float y, float z, float yaw, int prefer, float& distance, float& bearing);
bool target(int id, float& x, float& y, float& z);
bool hit(int id, bool kick, bool slap, bool low, bool counter, int chain, const float* fist);
struct Incoming { int id, damage, ticks, span; bool front; };
bool incoming(Incoming& blow);
struct Reach { float x, y, z, weight; int slap=-1; Choice kind=Nothing; };
bool reach(Reach& out);
// Local wrist and elbow pole, relative to her shoulder. Y is down.
inline bool arm_goal(Choice k,int i,float& x,float& y,float& z,float pole[3]) {
    bool left=k==Arm || k==Hand || k==Kind, hug=k==Hug;
    if (!hug && k!=Push && i!=int(left)) return false;
    float side=i?-1.f:1.f;
    if (hug) { x+=side*75; z+=51; y+=47; }
    else if (k==Arm) { z-=32; x+=11; }
    else if (k==Hand) y-=35;
    else if (k==Kind) z-=34;
    else { if (k==Push) x+=side*54; z-=k==Push?99.f:35.f; }
    pole[0]=side*(hug?235.f:67.f); pole[1]=hug?52.f:172.f; pole[2]=-119;
    return true;
}
void palm_at(float x,float y,float z);
void meet(int id,float reach);
} }
