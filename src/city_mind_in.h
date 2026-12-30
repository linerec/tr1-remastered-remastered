// Inside of the minds: what city_mind.cpp (what they need and feel), city_mind_news.cpp (what happened, who knows) and
// city_mind_act.cpp (whom one looks at, what they do) share. Nobody else includes it.
#pragma once
#include "city_citizens.h"
#include "city_mind.h"
#include "city_net.h"
#include "city_walkers.h"

#include <algorithm>
#include <cmath>

namespace trmod { namespace minds { namespace in {
// ---- minds.dat (laras_home/city/minds.py)
#pragma pack(push, 1)
struct Person {
    uint8_t agg, cou, war, tal, hum, neat, pat, tru, pri, wor;           // temper, 4..96 round 50: persons.py TRAITS
    uint8_t purse, standing, strain, age;                                // purse 0 bare .. 4 well off; strain: back, smile, clock, dullness, two bits each
    uint32_t flags, stage, tie;
    uint8_t stages, ties;
    uint16_t limits;                                                     // citizens::Limit; back, dullness and limits come from his book
    uint8_t fame, roads;                                                 // how much he has seen of Lara; of fifteen, how surely he watches the news (low) and reads the paper
    uint8_t courtesy, spare;                                             // how well he keeps his feelings to himself
};
struct Stage { uint16_t day, due, key; uint8_t mood, weight; };          // key: bit 15 he must decide; mood: high four bits which matter of his it is
struct Tie { uint16_t who; uint8_t kind; int8_t close; };
#pragma pack(pop)
static_assert(sizeof(Person) == 34 && sizeof(Stage) == 8 && sizeof(Tie) == 4, "minds.py");
enum Standing : uint8_t { Works_, Visits, Retired_, Pupil_, Keeps, Tot, Idle, Studies, Sick };
enum Flag : uint32_t {
    Nerves = 1, BadBack = 2, Chest = 4, Ulcer = 8, Deaf = 16, Heart = 32, Smoker = 64, Drinker = 128, HasDog = 256, HasBaby = 512, HasSmall = 1024,
    HasKids = 2048, Churchgoer = 4096, TeaDrinker = 8192, Rovers = 1 << 14, WalksFar = 1 << 15, NightShift = 1 << 16, Alone = 1 << 17, Stranger = 1 << 18,
    AtSchool_ = 1 << 19, Widowed = 1 << 20, Bets = 1 << 21, Reads = 1 << 22, Plays = 1 << 23, Woman = 1 << 24, Teen = 1 << 25, HasCar = 1 << 26,
    Gardens = 1 << 27, Foreign = 1 << 28, Chapelgoer = 1 << 29, Police = 1 << 30, Medic = 1u << 31
};
enum StageMood : uint8_t { SCalm, SCheerful, STired, SWary, SAngry, SScared };
enum TieKind : uint8_t { TNone, TMate, TChild, TParent, TSibling, TKin, THouse, TLove, TFriend, TWork, TSchool, TClub, TNext, TPub, TKeeper, TCustom, TEx };

// ---- the words (minds_words.inl)
struct Said { const wchar_t *en, *ko; };
struct Pair { uint8_t feel; int8_t much; };
struct Small { uint8_t where; uint32_t who; Pair a, b; float hours; bool money; const wchar_t *en, *ko; };

inline uint32_t dice(uint32_t a, uint32_t b) { return traffic::mix(a * 0x9e3779b1u ^ b * 0x85ebca6bu ^ 0x3c6ef372u); }
inline float share(uint32_t a, uint32_t b) { return float(dice(a, b) >> 8) * (1.f / 16777216.f); }
inline float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float smooth(float v) { v = clamp(v, 0.f, 1.f); return v * v * (3 - 2 * v); }

// ---- a day of somebody, from four in the morning to four: straight lines between the moments at which something changes
enum Chan : uint8_t { CFood, CRest, CToilet, CCompany, CFun, CLegs, CLoad, CDrink, Chans };
enum At : uint8_t { Asleep, AtHome, AtWork, InSchool, AtShop, AtPub, AtCafe, AtVisit, Outside, OnWay, Ats };
struct Seg {
    float from;
    float v[Chans], s[Chans];                                            // at its beginning; a change an hour
    uint8_t at, with;                                                    // with: somebody goes along
    uint16_t place;
};
constexpr int kSegs = 72;
struct Digest {
    uint32_t who = ~0u;
    int day = 0;
    int n = 0;
    float wake = 7, bed = 23, lost = 0, slept = 8, pressure = 0, last_meal = 0;
    uint8_t why_night = 0, hungry = 0, thing = 0xFF;                     // hungry: 1 no breakfast, 2 no dinner
    uint8_t stage_mood = 0, which = 0, many = 0;                         // of what presses most
    uint16_t key = 0;
    float thing_at = 0, money = 0, bright = 0, dull = 0;                 // bright, dull: what the matters do to joy and sorrow
    float cross = 0, dread = 0, shame = 0;
    Seg seg[kSegs];
};
// How far a line may run. Hunger and tiredness go on past what one says of them, ever more slowly: soft().
constexpr float kCap[Chans] = {170, 170, 130, 130, 110, 100, 100, 100};
inline float soft(float v, float knee, float slow) { return v <= knee ? v : knee + (100 - knee) * (1 - std::exp(-(v - knee) / slow)); }
const Digest& digest(uint32_t citizen, int day);                         // days since 29 March, from four to four; good until the next call but one
std::wstring named(uint32_t deed, uint32_t citizen, bool ko);           // a deed as the reason of his mood
inline bool apart = false;                                  // whoever goes through the whole town leaves the days of those who are abroad where they are
int day_of(double minute, float& hour);                                  // hour 4..28
const Seg& seg_at(const Digest& d, float hour);
Person person(uint32_t citizen);
int ties(uint32_t citizen, const Tie** out);
int stages(uint32_t citizen, const Stage** out);
int trade(int place);                                                    // minds.py TRADES
int lines(uint32_t citizen, int day, walkers::Line* out, int room);      // his diary on that day since 29 March
float arrival(const Person& p, uint32_t citizen, const walkers::Line* l, int i);     // hour he is there

Outcome outcome_by(uint32_t citizen, uint32_t which, int day);           // as it stands on that day
void stale(uint32_t citizen);                                            // his days are to be folded anew
struct Tables {
    World world;
    Now now;
    bool on = false;
    uint32_t n = 0, places = 0, nstage = 0, ntie = 0;
    std::vector<uint8_t> raw;
    const Person* person = nullptr;
    const Stage* stage = nullptr;
    const Tie* tie = nullptr;
    const uint8_t* trade = nullptr;
};
extern Tables g;
extern uint32_t lies_there;                                              // whom the deed that is being told has laid out in the street, alive; ~0 nobody
// With the police or the ambulance just now: nothing else is asked of him.
inline bool on_duty(uint32_t citizen) { return g.world.on_duty && g.world.on_duty(citizen); }

// ---- traces (city_mind_news.cpp)
struct Delta {                                                           // what is left in him of what happened: sixteen bytes
    uint16_t who, deed;                                                  // deed: the lower half of its number
    uint32_t when;                                                       // minutes, eight to the minute
    uint8_t what[2];                                                     // a Feeling, or 8 + a Need
    int8_t much[2];
    uint8_t source, depth;                                               // Source; depth: how strongly it was felt at the time
    uint16_t next;                                                       // the one before of the same person, + 1
};
static_assert(sizeof(Delta) == 16, "a trace is sixteen bytes");
constexpr int kDeltas = 4096;
// by: the deed most of that feeling is from, 0 none. times: how often lately somebody was hard on him, or before his eyes
struct Felt { float add[Feelings + Needs], most[Feelings]; uint32_t by[Feelings]; float times; };
void traces(uint32_t citizen, const Person& p, double minute, Felt& out);
enum Scale : uint8_t { ScTrust, ScLiking, ScRespect, ScFear, ScDebt, ScAdmiration, ScEnvy, ScWariness, kScales };     // towards Lara
void gauges(uint32_t citizen, double minute, float* v, float* from);     // as they are, and as they would be if nothing had happened
float lasts(const Person& p, int what);                                  // hours until a third of it is left
bool is_gone(uint32_t citizen, double minute);
void sees_late(uint32_t citizen, uint32_t deed);                         // he comes along afterwards, and there it is
int altered_on(uint32_t citizen, int day, walkers::Line* l, int n, int room);
void ease_need(uint32_t citizen, double minute, uint8_t need, int8_t much, uint8_t other, int8_t too);      // something he did about it himself
void news_open();
void pass_word(uint32_t deed,uint32_t who,uint32_t from,int twist,int answer);
void street_event(uint32_t number,const Deed& d);
extern bool boils;                                                       // the town's own quarrels and tears; off only in a test
void news_step(const Now& n);
size_t news_bytes();
bool is_grave(uint8_t group);                                            // hurt, stolen from, dead: there one goes a step further at once
uint8_t group_of(uint8_t kind);                                         // minds_deeds.inl
// Somebody on foot has just seen it (part 1), heard it (2), or it was done to him (0): what he does now is for the cards.
void react(int slot, uint8_t group, uint8_t part, uint32_t deed, const Deed& d, float metres);
int zone(int slot);                                                      // the room he is in, -1 the street
int zone_of(const Deed& d);                                              // where it happens
void act_open();
void act_step(const Now& n);
size_t act_bytes();
extern Stats st;
const wchar_t* why_said(uint32_t what, bool ko);                         // minds_words.inl
std::wstring matter_words(uint16_t key, bool ko);
float needs_of(const Person& p);                                         // hours of sleep
void particles(std::wstring& s);                                         // [i] [eul] .. after a Korean name: the one that fits
} } }
