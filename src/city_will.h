// One choice at a time. Citizens, never slots, across a decision boundary.
#pragma once
#include "city_mind.h"
#include "city_fight.h"

namespace trmod {
namespace dialogue { struct Scene; struct Answered; }
namespace will {
enum When { Talk=1, Event=2, Own=4, Town=8 };
enum By { Weights, Model, Director };
enum End { Idle, Going, Done, Refused, Barred, Walked, Interrupted };
struct EventAt {
    uint32_t deed=0, subject=~0u, owner=~0u;
    int group=0, role=0;
    bool hers=false, down=false;
    float x=0, z=0;
};
struct Choice {
    const char* name=nullptr;
    float weight=0;
    int place=-1;
    uint32_t other=~0u;
    int kind=0;
};
struct State {
    const char* name="";
    End end=Idle;
    int step=0, target=-1;
    bool waiting=false, away=false, together=false, leaving=false;
    uint32_t joined=~0u;
    bool personal=false, withdrawing=false;
    When when=Talk;
    By by=Weights;
};
struct Facts {
    bool wet=false, hurt=false, lost=false, stunt=false, dropped=false, dog=false;
    int ease=0, place=-1;
};
struct Effect { uint32_t citizen; const char* item; int heal, pounds, place; };
using Give = bool (*)(const Effect&);
void context(Facts facts, Give give);
void posture(bool standing,bool running,bool climbing);
bool insult(uint32_t citizen,const wchar_t* words);
bool affront(uint32_t citizen,fight::Rude how);        // the same without words: a row of her menu
// Where hands meet the street fight takes him over: 0 shove, 1 slap, 2 fists, 3 arm, 4 hand, 5 hug, 6 cheek, 7 flower. Null: the clip alone (offline).
inline bool (*hands_on)(uint32_t citizen,int how)=nullptr;
bool retort(uint32_t citizen);
void clear_reply();
int can(uint32_t c, When when, Choice out[16], EventAt e={});
Choice choose(uint32_t c, When when, EventAt e={});
bool begin(uint32_t c, const char* name, const char* to, By by, When when=Talk, EventAt e={}, int place=-1);
void stop(uint32_t c, End why);
bool move(uint32_t c, minds::Move& out);
State state(uint32_t c);
void did(uint32_t c, char* out, size_t room);
void options(uint32_t c, When when, char* out, size_t room, EventAt e={});
void answer(uint32_t c, bool yes);
const wchar_t* row(uint32_t c, bool yes, bool ko);
const wchar_t* line(uint32_t c, bool ko);
struct Given { uint32_t citizen, item; double minute; };
struct Gifts { uint32_t count=0, lender=~0u, loan=0; Given entries[32]{}; };
Gifts& gifts();
bool shelter();
bool give_back(uint32_t c);
bool caption(uint32_t& who,const wchar_t*& text,bool ko);
bool position(int place,float& x,float& z);
bool ice(uint32_t c);
void reset();
void step();
void events();
bool direct(const int* slots,int n,bool may_approach);
void observed(bool stunt);
bool role(uint32_t c);
bool scene(dialogue::Scene& out);
void answered(const dialogue::Answered& a);
bool point(int at, float& x, float& z);
bool busy(uint32_t c);
constexpr int mark=minds::kDutyAt|0x400000;
} }
