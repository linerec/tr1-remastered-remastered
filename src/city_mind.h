// The inner life of Kingsmere's people: what they need and feel at any minute of the year, what they have seen and heard
// of, what they think of Lara, and what they do about it in the street.
//
// The one law: nothing is ticked that can be reckoned when asked. A state follows from the diary, the temperament, what
// is on somebody's mind, the date and the weather, and from the traces of what happened to him (16 bytes each, fading by
// themselves). Nobody who was left alone costs anything or is written down anywhere; asked twice the answer is the same,
// and asked late it is the same as if somebody had followed him all along (test/city_mind_test.cpp).
//
// Control thread, unless said otherwise. "minute" is the town's clock as it is shown (town::minutes(clock_ticks()), with
// a fraction if there is one): 0 is midnight before Saturday, 29 March 1997. No game, no renderer.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {
namespace citizens { class Citizens; }
namespace traffic { class Net; }
namespace walkers { class Walkers; struct Line; struct Walker; struct Indoor; }
namespace minds {
// ---- the contract (the talk and the figures build on these lines)
enum Need : uint8_t { Food, Rest, Toilet, Company, Fun, Comfort, Money, Safety, Needs };                       // 0 content .. 100 pressing
enum Feeling : uint8_t { Joy, Anger, Fear, Sorrow, Shame, Pride, Fondness, Surprise, Feelings };               // 0..100
enum Mood : uint8_t { Even, Cheerful, Tired, Tense, Cross, Low, Afraid, Tender, Proud, Tipsy, Moods };         // the one word for it
// feel is what goes on in him, shown is what anybody could see of it: people are polite. shown below 8: composed; below 20 a sign, a
// tight mouth, a shorter answer; below 62 plain to see; above, beside himself. seems: the Mood of what shows, Even as a rule; sign: how
// much shows, tiredness and drink included. why: the deed or matter behind the mood.
struct State { uint8_t need[Needs], feel[Feelings], stress, energy, mood, why_need; uint32_t why; uint8_t shown[Feelings], seems, sign; };
constexpr uint8_t kSign = 8, kPlain = 20, kHeld = 44, kLoud = 50, kBeside = 62;       // kHeld: so far what the days bring; it does not go on for hours, it breaks out once (a Quarrel)
State state(uint32_t citizen, double minute);                            // anybody, any time; about a microsecond
// In a Deed and in News people go by their number + 1, for 0 is Lara: as_who(). kNobody: no one in particular.
struct Deed { uint32_t who, to; uint8_t kind; float x, z; double minute; uint8_t size; };                      // who 0: Lara; x z: of the city; size 0: as usual for its kind
void deed(const Deed&);                                                  // seen, heard, felt by those near; news if it is big
struct News { uint32_t deed; uint32_t from; double when; uint8_t hops, twist; };                               // deed: deed_of(); hops 0: his own eyes or ears; from kNobody: the set or the paper
int  heard(uint32_t citizen, double minute, News* out, int room);        // what has reached him by then, latest first
// Towards Lara. She is somebody one has heard of: it begins with what he has seen of her and with his temper, and nothing of
// that is kept. trust liking respect debt: -100..100, the others 0..100; they do not cancel each other. last < 0: never met.
struct Bond { int8_t trust, liking, respect, fear, debt; uint16_t talks; double last; int8_t admiration, envy, wariness; float fame; };
Bond bond(uint32_t citizen);
struct Candidate { uint32_t citizen; float score; double since; };
int  candidates(Candidate* out, int room);                               // at most 6, best first, with hysteresis; since: seconds of the control clock, seconds()
// What a walker does now. manner: how it walks and stands; as: the Act he walks in, 0xFF his own; off: with kOffAt; haste: 1 at a hurried walk;
// up: he gets up, breaks off, lets go for it, wherever he sits or stands; into: he may go nearer than others do (shunned());
// pace: metres a second whatever his own is; above 2.6 he runs
// reach: stop this many metres from somebody instead of the usual distance, still obeying kerbs and barriers
struct Move { uint8_t act, manner, look; int32_t at; float seconds; uint16_t card; uint8_t as = 0xFF; uint8_t haste = 0; bool up = false, into = false; float off = 0, pace = 0, reach = 0; };
void show_way(uint32_t citizen,int place);
Move move(int slot, double minute);                                      // asked by the walkers at decision points only

// ---- who
constexpr uint32_t kLara = 0, kNobody = ~0u;
constexpr uint32_t as_who(uint32_t citizen) { return citizen + 1; }
constexpr uint32_t as_citizen(uint32_t who) { return who - 1; }          // of Lara and of nobody: no citizen's number

// ---- State::why, in its top four bits what it is
enum Why : uint8_t { WhyNothing, WhyNeed, WhyMatter, WhyDeed, WhyDay, WhyWeather, WhyTown, WhyAilment };
constexpr Why why_kind(uint32_t why) { return Why(why >> 28); }
constexpr uint32_t why_what(uint32_t why) { return why & 0x0FFFFFFFu; }
// In a few words, as one would say it over somebody's head: "tired out", "has not eaten since breakfast", "waiting to
// hear about the job". Any thread.
std::wstring mood_word(uint8_t mood, bool ko);
std::wstring need_word(uint8_t need, bool ko);
std::wstring feeling_word(uint8_t feeling, bool ko);
std::wstring gauge_word(uint8_t need, bool ko);                          // its name where a full bar is a good one: "Fed"
std::wstring scale_word(uint8_t which, bool ko);                         // trust, liking, respect, fear, debt, admiration, envy, wariness
std::wstring panel_word(const char* key, bool ko);                       // minds_words.txt, panel
std::wstring why_words(uint32_t citizen, const State& s, bool ko);
// What one sees at a glance in somebody on foot: only what sets him apart from how he himself is at this hour on other days.
// "worried about the lease on the shop", "cross with Karen", "soaked", "late"; strength below kTells: nothing, he is much as ever.
struct State;
struct Glance {
    uint32_t citizen = 0, with = ~0u, foe = ~0u, by = ~0u;               // with, foe: citizens beside him, ~0 nobody; by: somebody close by who is something to him
    const State* state = nullptr;
    const struct Bond* bond = nullptr;
    bool heard = false, late = false, lost = false, outside = true, umbrella = false, shopping = false, sights = false, there = false;
    float waits = 0, warm = 12;                                          // seconds he has stood; degrees
    int place = -1;
    uint8_t purpose = 0;                                                 // walkers::Purpose
};
constexpr float kTells = .55f;
struct Telling { std::wstring word, why; float strength = 0; uint8_t tone = Even, key = 0; };          // tone: the Mood whose colour it has
bool glance(int slot, Glance& out);
// The slots: those of the walkers, and after them whoever is in the room she is in, and the sellers in the square, who are in the street. Nobody there: doing is Away. Between the two
// stands a wall: neither sees, meets or counts the other, and only what is loud goes through it.
int bodies();
bool out_on_duty(uint32_t citizen);                                       // he drives an ambulance, stands at a cone (World::on_duty): then he is in no room
int first_indoor();                                                      // the first slot that is no walker's: World::indoors() begins there
const walkers::Walker& body(int slot);
int slot_of(uint32_t citizen);                                           // -1: neither here nor there
bool indoors(int slot);
Telling telling(const Glance& g, bool ko);                              // what anybody could see; mostly nothing
Telling inside(const Glance& g, bool ko);                               // what is in him, shown or not, if it is more than on other days: strength from kTells on
std::wstring mixture_word(const Bond& b, bool ko);                       // two feelings at once have a name: "dread", "betrayed"; "" none
std::wstring going(const Glance& g, bool ko);                            // "off to the City Library, with Karen"

// ---- what can happen. minds_deeds.txt has a line for each: how far it is seen and heard, what it does to whom, whether
// it is news, and what is made of it from mouth to mouth.
enum DeedKind : uint8_t {
    NoDeed, Shove, Shot, Crash, KnockedDown, Help, Gift, Theft, Rescue, Dance, InHarbour, Fight, Quarrel, Kindness, Insult,
    Praise, Threat, Promise, PromiseKept, PromiseBroken, Confided, Talked, Ignored, Splashed, NearMiss, Broke, Stunt, Swim,
    Tears, Embrace, Collapse, Fire, GoodNews, BadNews, Returned, Paid, Bought, Asked, Stared, Weapon, Trespass, Animal, Killed, Revealed, Signed, Refused,
    Arrested, Chased, OnTheCar, OverPavement, PushedIn, PickedUp, Coin, RanInside, UnderUmbrella, WildDrive, Barged, DeedKinds
};
const char* deed_name(uint8_t kind);                                     // as in the text file: "shove"
// What is known of a deed by its number (State::why, News::deed); false: long forgotten.
bool deed_of(uint32_t number, Deed& out);
enum Trade_ : uint8_t { NoTrade, Constable, FirstAid };                  // of those who are sent for
uint8_t sent_for(uint32_t citizen);
uint32_t latest();                                                       // the number of the last one
// ---- the dead. Grown people only: killed() refuses anybody under eighteen, and nobody is hit by accident (the game asks its
// own switch first). It is news, it lasts, and it is saved. how: 1 shot, 2 run down.
bool killed(uint32_t citizen, uint32_t who, double minute, float x, float z, uint8_t how);
bool gone(uint32_t citizen);                                             // by now
bool covered(uint32_t citizen);                                          // somebody has laid a coat over him
void cover(uint32_t citizen);
struct Dead { uint32_t citizen, by; double minute, funeral; float x, z; int church; uint8_t how; };
int dead(Dead* out, int room);                                           // latest first
enum House : uint8_t { AsEver, BlindsDown, ShutWithACard };
House house(int place, double minute);                                   // what one sees of it from the street
std::wstring notice(uint32_t citizen, bool ko);                          // the Courier's, from the morning after until the funeral
int altered(uint32_t citizen, walkers::Line* lines, int n, int room);    // for the walkers: his lines of today, as they are after a death
float wanted(double minute);                                             // by the police, 0..1: for what she did, less with every day
// They have dealt with her for what she did so far, and only so much of it is still held against her: 0 nothing.
void settled(double minute, float left);
// Not dead, but carried off: until the day after, or three days after, he is not about. Grown people only.
bool laid_up(uint32_t citizen, uint32_t deed, double minute);
bool run_down(uint32_t citizen, uint32_t who, double minute, float x, float z);          // the same, and the deed (KnockedDown) with it: he lies there
uint32_t laid_up_now(double minute, uint32_t& deed);                     // who of them is still in the Infirmary, the last one first; kNobody: none
uint32_t wanted_for(double minute);                                      // the gravest of it, a deed's number; 0 nothing
// by_name: she is "Lara" in it, for whoever speaks to her. And a child is never the one to blame, however it is told.
std::wstring deed_words(uint32_t number, uint8_t twist, bool ko, bool by_name = false);     // "a woman with a plait pushed a man off the kerb"; twist as in News

bool harmful(uint8_t kind);                                              // nobody is glad to have seen it
// What she has done to HIM, as he says it to her face; "" if there is nothing, or if he would rather not bring it up. deed: which it is.
std::wstring to_her(uint32_t citizen, double minute, bool ko, uint32_t* deed = nullptr);
std::wstring met_her(uint32_t citizen, double minute, bool ko);          // he has said that, and she asks whether they have met

// ---- what is remembered, by Westborough's rules (town_memory.h): what one saw oneself, what one heard, what one was told
// and by whom are never mixed up; ordinary things last a day, strong ones a week, then an impression stays.
enum Source : uint8_t { Saw, HeardIt, WasTold, ToldBy, OnTheSet, InThePaper };     // ToldBy: Lara herself said so; the news at half past six, the morning's paper
enum Depth : uint8_t { InDetail, AsDigest, AsVivid, Hazy };
struct Memory { uint32_t deed; uint32_t from; double when; uint8_t source, depth, feeling, strength, hops, twist; float weight; };
int memories(uint32_t citizen, double minute, Memory* out, int room);    // the heaviest first; weight falls with time, rises with the mood it was made in
// A talk with Lara, or anything else only the two know: moves the scales and leaves a trace. Clamped here.
struct Talk { int8_t trust, liking, respect, fear, debt; uint8_t feel[Feelings]; uint8_t kind; };      // kind: DeedKind
void talked(uint32_t citizen, double minute, const Talk& t);
// "I'll come back on Tuesday."
void promised(uint32_t citizen, double due, uint8_t what);               // what: DeedKind it will be if kept
struct Promise_ { uint32_t citizen; double due; uint8_t what; bool kept; };
int promises(Promise_* out, int room);

// ---- the consequences of the year: helped or not by a date, for windows, teletext and radio to read. matter: which of his
// it is, why_what(why) & 255 of a WhyMatter. From the next four o'clock on it changes how he takes it: helped, it weighs a
// third and gladdens; not helped, it hangs over him. Lara's Help, Gift, Paid, Returned and Rescue write it by themselves for
// what presses him most; a date that goes by when he had told her of it writes NotHelped.
enum Outcome : uint8_t { Open_, Helped, NotHelped, Harmed };
// What Lara knows of who is what to whom: what the whole town knows, what the circle of the two knows if she has spoken to
// one of them, and what she has been told. rel: citizens::Rel, said of a.
void lara_learns(uint32_t a, uint32_t b, uint8_t rel);
// She tells b what a keeps from him: b has it from her, the rules run again round the two, and the same evening a hears of it from b.
// matter: its number, -1 whatever it is. False: there is nothing he does not know.
bool lara_tells(uint32_t b, uint32_t a, int matter);
bool lara_knows(uint32_t a, uint32_t b, uint8_t rel);
void consequence(uint32_t citizen, uint32_t matter, double minute, Outcome o);
Outcome outcome(uint32_t citizen, uint32_t matter);
struct Ledger { uint32_t citizen, matter; double minute; uint8_t outcome; };
int ledger(Ledger* out, int room);                                       // latest first

// ---- Move: at says where to. Nothing; a place of the net; a walker's slot; a point is where he stands.
// How to read a Move: act none: he goes on, or sits on, in that manner. ActWalk with a place, a slot, a deed or Lara in at:
// he goes there (a place is a detour, his day goes on afterwards). kActInside: into the house at that place, out of sight
// for so long. Any other act: he stands, sits or waits where he is and does that; look says where his face turns.
constexpr int32_t kNoWhere = -1, kPlaceAt = 1 << 24, kSlotAt = 1 << 25, kDeedAt = 1 << 26, kLaraAt = 1 << 27, kBackAt = 1 << 28;
constexpr int32_t kDutyAt = 1 << 30;                                     // a point of World::point, by its number
constexpr int32_t kOffAt = 1 << 29;                                      // beside one of the others: away from there until he is Move::off metres off, and then he turns round; off < 0: up to it, so near. Without it off is how much wider a berth than others he gives what is shunned
constexpr bool at_place(int32_t at) { return at >= 0 && (at & kPlaceAt); }
constexpr bool at_slot(int32_t at) { return at >= 0 && (at & kSlotAt); }
constexpr int32_t at_number(int32_t at) { return at & (kPlaceAt - 1); }
enum Look : uint8_t { LookAhead, LookAt, LookBack, LookDown, LookUp, LookLara, LookAway, LookAround };             // Move::look
constexpr uint8_t kActNone = 0xFF, kActInside = 0xFE;                    // Move::act: whatever his walk or his seat asks for; in the house
// He has recognised her: what he does about it, by fame::Meeting. False: he is busy, or it does not suit him.
bool recognises(int slot, uint8_t how);
bool where_is(int32_t at, float& x, float& z);                           // of the city
const uint8_t* called();                                                 // by slot: 1 he is to be asked at once, a scene waits for him
// What nobody goes near who has no business there: a body in the street, and she with her pistols. moves: she; no route is laid round her.
struct Shun { float x, z, r; bool moves; };
const Shun* shunned(int& n);
bool rang(uint32_t deed);                                                 // somebody has told the station of it
void leapt();                                                            // the clock has leapt by an hour or a day: nobody stands round anything any more
void taken_away(uint32_t citizen);                                       // the dead one lies there no longer
const State* seen(int slot);                                             // as he was at the last look at him, not older than four seconds
uint8_t manner(int slot);                                                // city::Manner
int cards();
const char* card_name(uint16_t card);                                    // for tests and the overlay; "" for 0
const char* lot_name(int slot, int& phase);                              // for tests: what falls to him in what has happened near by; "" nothing

// ---- the machine behind it
struct Waiting { uint32_t citizen, from, to, place, why; };               // somebody looks out for her: minutes; why: 1 promised, 2 seeks, 3 brings
struct World {
    const citizens::Citizens* book = nullptr;                            // null: nobody has a life, everything answers "even"
    citizens::Citizens* told = nullptr;                                  // the same, to be told secrets; null: nobody tells any
    const traffic::Net* net = nullptr;
    const walkers::Walkers* folk = nullptr;
    const walkers::Indoor* (*indoors)(int& n) = nullptr;                 // whoever is in the room she is in (Now::room), or stands behind a stall (room -1); always the same n of them, empty ones among them
    bool (*wall)(const float a[3], const float b[3]) = nullptr;          // city units, y up; null: the net's own eyes
    float (*exposure)(uint32_t citizen, double minute) = nullptr;        // how much of Lara he has had, 0..1, by what she has really done (city_fame.h); null: a guess
    int (*known)() = nullptr;                                            // how far her name has got, 0..5
    int (*waits)(Waiting* out, int room) = nullptr;                      // for the director; null: he finds reasons himself
    // Those on duty in the street (city_watch.h): what this one does now, false if he is none of them; where one of their points is; whom
    // they keep off; whom to tell of a deed.
    bool (*duty)(int slot, uint32_t citizen, Move& m) = nullptr;
    bool (*on_duty)(uint32_t citizen) = nullptr;
    bool (*point)(int32_t number, float& x, float& z) = nullptr;
    int (*tapes)(Shun* out, int room) = nullptr;
    void (*witness)(uint32_t number, const Deed& d) = nullptr;
    float (*approach)(uint32_t citizen,const char* purpose,int strength) = nullptr;
    uint32_t (*dispute)(uint32_t citizen) = nullptr; // her two accounts of one deed
};
struct Now {                                                             // once a control step, before the walkers' step
    double minute = 0;
    double seconds = 0;                                                  // real ones, for hysteresis and the director
    float x = 0, y = 0, z = 0, vx = 0, vz = 0, yaw = 0;                  // Lara, city units, units a second
    float ex = 0, ez = 0, lx = 0, lz = 1;                                // the eye, and where it looks
    float rain = 0, snow = 0, fog = 0, wind = 0, dark = 0;               // as it is, whatever the calendar says
    bool riding = false, armed = false, talking = false;
    uint32_t with = kNobody;                                             // the citizen she speaks to
    int room = -1;                                                       // the house she is in; -1 the street
    bool busy = false;                                                   // she speaks to somebody, is in a scene or at a machine: one waits
};
bool open(const wchar_t* folder, const World& w, void (*report)(const char*, ...) = nullptr); // JOY net                        // minds.dat beside citizens.dat; without it temper and ties are made up
void close();
bool ready();
void step(const Now& n);
// The town's clock can be held at an hour, and life goes on all the same: so many minutes have gone by without it. What happened is that much
// longer ago, and what is to come is that much nearer.
void pass(int minutes);
double seconds();
double clock();                                                          // the minds' minute, by the calendar the year keeps: for whatever is due
int tier(uint32_t citizen);                                              // 0 the town .. 4 speaks with Lara

// ---- what the year keeps: traces, bonds, promises, deeds, the ledger; under 300 KB
void save(std::vector<uint8_t>& out);
bool load(const uint8_t* data, size_t size);
void forget();                                                           // a new game

// While she speaks to him, or he to her: what he does with it. then: afterwards, till the seconds are up.
struct Perform { uint8_t act = kActNone, then = kActNone, manner = 0, look = LookLara, mien = 0, felt = 0; float seconds = 4, first = 2; bool passing = false; };      // passing: not while she speaks to somebody else
void perform(uint32_t citizen, const Perform& p);
bool duty(uint32_t citizen);                                              // World::on_duty: nobody moves him, Lara neither
const Perform* performing(uint32_t citizen);                             // null: he does as he feels
// Who wants a word with her, and why: at most one every six to ten minutes (the director). Null: nobody.
struct Errand { uint32_t citizen = kNobody; uint32_t why = 0; double since = 0; const char* purpose = ""; };
const Errand* errand();
void errand_done(bool spoken);

struct Stats { float ms = 0, worst = 0; int asked = 0, watched = 0, near_ = 0, traces = 0, news = 0, moves = 0, played = 0; size_t bytes = 0; };
Stats stats();
} }
