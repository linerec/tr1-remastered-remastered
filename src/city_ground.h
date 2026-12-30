// One conversation. All words owned here or in static tables. Time in town minutes.
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <initializer_list>

namespace trmod { namespace ground {
enum Kind : uint8_t { Event, Matter, Person, Place, Relation, Plan, Thing, Exploit, HerClaim, Weather, Setting, Small, None };
enum Aspect : uint8_t { What, Who, Why, HowIs, Where, When, Since, Whose, ByWhom, Next, True, HowKnown, NoAspect };
enum Move : uint8_t { Attention,Greet,Ask,Tell,Guess,React,Follow,Doubt,Remark,Praise,Offer,Request,Order,Warn,Complain,
    Apologise,Thank,Encourage,Remind,Notice,Close,Yes,Hurry,Nod,Unknown,Refuse,Accept,Decline,Forgive,WaveOff,Pause,
    Leave,Insist,Grant,Explain,Aside,AskBack,Slip,SendOn,MoveCount };
enum Style : uint8_t { Plain,Patient,Busy,Adores,Forgetful,Helps,Child,Suspicious,Proud };
enum Source : uint8_t { Saw, Heard, Told, Herself, Guesses, Knows, Self, Paper, Broadcast };
enum End : uint8_t { Going, Answered, NothingOpen, Bus, Patience, SheLeaves, Refused };
enum Value : uint8_t { Unsaid, Fine, Hot, Slipped, Looking, Sorry, Signed, No, Confirm, Help };
enum Seat : uint8_t { Street, Stop, Bench, Queue, Counter, Pub, Shelter, Lift, Train };
enum Need : uint32_t { Telephone=1, Doctor, Dry, Marked, Clock, Tea, Station, PostOffice, PostBox, Chemist };
struct Topic { Kind kind=None; uint32_t id=0; };
inline bool operator==(Topic a,Topic b){return a.kind==b.kind && a.id==b.id;}
struct Claim {
    Topic topic;
    Aspect aspect=What;
    Source source=Knows;
    uint8_t sure=100,twist=0;
    uint32_t from=~0u;
    Value value=Unsaid;
    bool her=false,shut=false,soon=false,closedDay=false;
    int opensInDays=0;
    int destination=-1,change=-1,metres=0;
    wchar_t words[192]{};
    Topic leads;
    Aspect next=NoAspect;
    wchar_t ask[80]{};
    // An optional noun phrase from the same fact, never inferred from the translated line.
    wchar_t detail[80]{};
};
struct MoveOn {
    Move move=Ask;
    Topic topic;
    Aspect aspect=What;
    Value value=Unsaid;
    const char* because=nullptr;
    wchar_t words[80]{};
};
struct Turn { Move move; Topic topic; Aspect aspect; bool her; };
struct Line {
    Move move=Unknown;
    const char* because="";
    const char* step="";
    wchar_t words[256]{};
    int claim=-1;
    bool watch=false;
};
struct Facts {
    void* user=nullptr;
    bool (*get)(void*,Topic,Aspect,Claim&)=nullptr; // only for this speaker. false: doesn't know
    void (*trace)(void*,Value,int trust)=nullptr;
    bool (*tag)(void*,const char*)=nullptr;
    bool (*related)(void*,uint32_t)=nullptr;
    bool (*more)(void*,const Claim&,int,Claim&)=nullptr; // a second true detail of an answer
};
struct Here {
    uint32_t citizen=~0u, seed=1;
    double minute=0;
    int age=35,pat=50,war=50,pri=50,tal=50,courtesy=72,admiration=0,liking=0,trust=0;
    bool ko=false,hurry=false,suspicious=false,odd=false,foreign=false,known=false,met=false;
    bool sad=false,rain=false,wet=false,hurt=false,visiting=false,clock=false;
    bool woman=false,shopkeeper=false,halfKnown=false,cross=false;
    int came=-1,off=-1;                 // the whole working day; arrived and leaving are only this stay
    int arrived=-1,leaving=-1,previous=-1,nextPlace=-1,dayOfMonth=0;
    bool lonely=false,drunk=false;
    bool carrying=false,reading=false,withChild=false;
    bool friday=false,holiday=false,sunday=false,canLead=false,precision=false;
    wchar_t other[60]{};
    bool wronged=false,working=false,looks=false,onCar=false;
    Seat seat=Street;
    Topic shared,visible,marked;
    const char *purpose="", *event="";
};
struct Count { Topic topic; Aspect aspect; uint8_t times; uint32_t minute; };
struct Digest {
    uint32_t citizen, minute, topic, about;
    uint8_t kind, ended, ease, aspect, claim, subject, flags, n;
    struct Asked { uint32_t id; uint8_t kind, aspect, times, ago; } asked[5];
};
static_assert(sizeof(Digest)==64,"save budget");
struct Archive {
    Digest kept[200]{}; int n=0;
    struct Voice {uint32_t who=~0u,lines[14]{};int count=0;};
    Voice previous[6]{};
    int cursor=0;
};
struct Talk {
    Here here;
    Facts facts;
    Topic hand[4];
    Style style=Plain;
    int patience=60,interest=50,ease=0,turns=0;
    MoveOn last;
    Line line;
    Claim claims[48];
    int n=0, count=0, repeat=0;
    Count asked[48]{};
    Turn recent[6]{};
    int moves=0;
    Aspect open=NoAspect;
    bool herTurn=true,noticed=false,askedBack=false,conflict=false;
    Value said=Unsaid,prior=Unsaid;
    Topic about,priorTopic;
    uint32_t toldBy=~0u;
    End ended=Going;
    uint32_t used[64]{};
    int usedN=0, stage=0,lead=-1;
    bool extra=false;
    uint32_t avoid[84]{};
    mutable uint32_t phrasing[7]{}; // template, before names or times are filled
    int avoidN=0;
};
const char* name(Move);
const char* name(Aspect);
const char* name(Kind);
const char* name(Style);
const char* name(Source);
const char* name(Value);
bool answers(Move before,Move after);
// Real offsets in city units. The near landmark and the remaining walk are separate claims.
bool suitable(Need,const char* bareName);
void time_words(wchar_t (&s)[32],bool ko,int minutes);
bool direction(const Here&,Topic,Aspect,float dx,float dz,const wchar_t* at,Claim&);
bool passing(const Here&,bool moving,bool again,bool priority);
void open(Talk&,const Here&,Facts,const Archive&);
int rows(const Talk&,MoveOn out[4]);
MoveOn understand(const Talk&,const wchar_t*);
void hear(Talk&,const MoveOn&);
const Line& reply(Talk&);
void end(Talk&,End);
void digest(const Talk&,Archive&);
void save(const Archive&,std::vector<uint8_t>&);
size_t load(Archive&,const uint8_t*,size_t);
Archive& memory();
// A definite want is required even if the cost of speaking is low.
struct Want {
    int age=35, courage=50, talk=50, courtesy=72, admiration=0, fame=0, exposure=0, liking=0, urgency=0;
    bool fan=false, recognises=false, company=false, nudged=false, met=false, busy=false, armed=false, runs=false;
    bool hurry=false, rain=false, unsafe=false;
};
struct Decision { int drive=0,cost=0; bool dare=false, hesitate=false; };
Decision weigh(const Want&,const char* purpose);
struct Measure {
    double times[4]={-1e9,-1e9,-1e9,-1e9};
    double ordinary=-1e9;
    int next=0;
    bool permits(double sec,bool ordinary_)const;
    void spoken(double sec,bool ordinary_);
};
using Settled=void(*)(uint32_t,const char*,const char*);
struct Invitation {uint32_t citizen=~0u; const char *event="", *purpose=""; uint32_t deed=0; Settled callback=nullptr;};
bool invite(uint32_t,const char*,const char*,uint32_t,Settled);
Invitation& waiting();
struct Slot {const char* key;const wchar_t* value;};
bool wording(const Talk&,const char* key,wchar_t* out,size_t capacity,std::initializer_list<Slot> slots);
const wchar_t* pick(const Talk&,const char* key,const char** tone=nullptr);
} }
