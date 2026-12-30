// The nine thousand of Kingsmere as the game knows them: citizens.dat, written by laras_home/city/folk/dat.py.
// Name, age, looks, home, and a timetable for every day of the week; the walkers live by it instead of the day they would
// work out for themselves (walkers::Book). And what each of them says when no companion is there to say it better.
// No game, no renderer.
#pragma once
#include "city_walkers.h"

#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace citizens {
// Which of the eight days a date uses: 0 Monday to 6 Sunday, 7 a weekday in the school holidays. Days since 29 March 1997.
int day_plan(int days);                                      // of the eight; what a date is for the people themselves: Citizens::plan()
constexpr int kFoul = 128;
int day_of_year(int days);                                  // 0 is New Year's Day

enum Say : uint8_t { Hello, Work, Home, Family, Decide, Heard, Told, Past, Like, Closed, Name, Says };    // dat.py SAYS
enum Topic : uint8_t { NoTopic, AskHello, AskName, AskAge, AskWork, AskHome, AskFamily, AskDoing, AskIssue, AskMore, AskHelp,
                       AskWay, AskToday, AskTime, AskHeard, AskTold, AskPast, AskLike, AskLara, AskThanks, AskBye };
Topic topic(const wchar_t* question);                       // the same table as townsfolk/city.py ASK, in short

struct Place { float x, z; uint32_t kind = 0; };            // where the net has it; for the way there
uint32_t place_mark(const Place* p, int n);
struct Now { int days = 0, minute = 0; bool rain = false; };

// ---- What city_mind.h reckons with. All of it stands in citizens.dat, for all of them, and never changes in play.
// One of the eight days: minutes of a day that runs from 4:00 (240) to 28:00 (1680); -1 is a meal he does not have. Whoever works at
// night sleeps before he wakes (sleep < wake), and is up from then to the end.
struct DayLife {
    int wake = 420, sleep = 1380, breakfast = -1, dinner = -1, tea = -1;
    bool asleep(int minute) const { return sleep < wake ? minute >= sleep && minute < wake : minute < wake || minute >= sleep; }
};
enum Pay : uint8_t { NoPay, Weekly, Monthly, Fortnight, Pension, Pocket };          // day: of the week (0 Monday), or of the month
enum Limit : uint16_t { Chest = 1, Heart = 2, Back = 4, Ears = 8, Eyes = 16, Nerves = 32, Knees = 64, Expecting = 128, Frail = 256, Small = 512 };
struct Body { uint8_t pay = 0, payday = 0, purse = 2, strain = 0, dull = 0; uint16_t limits = 0; };      // purse 0 poor .. 4 well off; strain, dullness of work 0..3
// ---- Who is what to whom. The words and numbers are townsfolk/relations.txt, the facts RELS in citizens.dat: eight bytes each, of one person
// sorted by the number itself, that is by the other one and then by weight. What is between two people is found by halving.
#include "city_relations.inl"
struct Fact {                           // said of the one who holds it: rel ROwes, to 17 among the facts of 5: 5 owes 17
    uint32_t to = 0;
    uint8_t rel = 0, knows = 0, why = 0;                    // Rel, Knows, Cause
    int8_t warmth = 0;                                      // his for the other, the same in every fact of the two
    int16_t since = 0;                                      // the year, 0 always or not known
    uint16_t cause = 0;                                     // number of the matter or the rule
    uint16_t word = 0;                                      // of the family: what he calls the other in Korean, Citizens::kin_word()
};
inline Fact fact(uint64_t v) {
    Fact f;
    f.to = uint32_t(v >> 50); f.rel = uint8_t(v >> 42); f.warmth = int8_t(int(v >> 34 & 255) - 100);
    f.since = int16_t(v >> 27 & 127 ? 1880 + int(v >> 27 & 127) : 0);
    f.knows = uint8_t(v >> 25 & 3); f.why = uint8_t(v >> 23 & 3); f.cause = uint16_t(v >> 9 & 16383);
    f.word = uint16_t(v & 511);
    return f;
}
struct Stance { int8_t g[GCount] = {}; };                   // warmth and trust -100..100, the others 0..100
const RelRow& relation(uint8_t rel);
const RuleRow& rule(uint8_t rule);
const FigureRow& figure(uint8_t figure);
const Mixture* mixture(const Stance&);                      // what one calls it; null: next to nothing
struct With { uint32_t who = ~0u; bool walking = false; uint8_t rel = RCount; };           // rel: what the first of his facts says, RCount none
struct Matter {                         // what is on his mind, the heaviest first
    int number = -1;                    // of the matter, the same for everybody it touches; -1: written by hand, his alone
    uint8_t kind = 0, role = 0, ending = 0, weight = 0;     // kind_name(), 0 it is his, 1 2 3 he is b, c or a child of it; ending_name()
    int turns[3] = {-1, -1, -1}, due = -1;                  // days of the year on which it turns; the day it must be decided by
    uint32_t other = ~0u;               // the nearest one it concerns besides him
    uint16_t levers = 0;                // what Lara could do about it: 1 << Verb
};
enum Verb : uint8_t { Listen, Advise, SpeakTo, GoAlong, Carry, Pay_, Find, Lend_a_hand, KeepSecret, Vouch };
struct Lever { uint8_t kind = 0, verb = 0, trust = 0, ending = 0; int8_t feel[8] = {}, trusts = 0; };     // feel: minds::Feeling, at once

class Citizens : public walkers::Book {
public:
    bool load(const wchar_t* path);
    void unload();
    bool ready() const { return n_ > 0; }
    uint32_t mark() const { return mark_; }                 // of the places it was made for: place_mark() of the net

    // ---- for the walkers
    int citizens() const override { return n_; }
    int day(uint32_t citizen, int plan, walkers::Line* out, int room) const override;           // plan: of the eight, or as plan() has it
    int plan(int days) const;                               // of a date: 0 Monday .. 6, 7 holidays, 8 and on a home match, August ..; + kFoul when nobody sits on a bench
    int base(int plan) const;                               // which of the eight it is made of
    float pace(uint32_t citizen) const override;            // metres a second
    uint8_t extra(uint32_t citizen) const override;         // walkers::Extra
    int home(uint32_t citizen) const override;
    int post(uint32_t citizen) const { return post_ && citizen < uint32_t(n_) ? post_[citizen] : 0; }          // where he stands at work, in a house with an inside: folk/posts.py; 0 anywhere

    int pitch(int n, int which) const { const int c = n >= 0 && uint32_t(n) < pitches_ ? pitch_[n * 2 + (which ? 1 : 0)] : 0xFFFF; return c < n_ ? c : -1; }     // who sells there (city_market_plan.h), and who helps him; -1 nobody of the town

    // ---- for the people who see and hear them
    const char* look(uint32_t citizen, bool at_work) const; // a kind of people_look()
    bool woman(uint32_t citizen) const;
    int age(uint32_t citizen) const;
    int manner(uint32_t citizen) const;                     // of Korean: 0 -yo, 1 formal, 2 an elder's plain words
    std::wstring name(uint32_t citizen, bool ko) const;
    const char* place_name(int i) const { return i>=0 && i<places_ ? text(place_[2*i+1]) : ""; }
    std::wstring place(int place, bool ko, bool bare = false) const;    // "the City Library on Library Road", or only the name
    int places() const { return places_; }

    // ---- for the minds
    DayLife life(uint32_t citizen, int plan) const;
    Body body(uint32_t citizen) const;
    // who he is to whom; the raw rows, sorted, no copying. day: of the year 1997 (day_of_year), for what this year has put between them
    const uint64_t* facts(uint32_t citizen, int& n) const;
    const uint64_t* between(uint32_t a, uint32_t b, int& n) const;          // the facts of a about b
    bool holds(uint64_t fact, int day) const;                               // whether one out of a matter is still true, or true yet
    bool has(uint32_t a, uint32_t b, uint8_t rel, int day) const;           // RFriendOf too, which no row says: a's own warmth 45 and more
    Stance stance(uint32_t a, uint32_t b, int day) const;                   // what a feels for b: the first relation, what the year adds, a's temper
    // ---- What changes in play: Lara tells b what a keeps from him. matter: its number, or -1: whatever it is. False: nothing is kept from him, or he
    // has been told. What follows is in relations.txt [told] and in the rules, run again round the two; has() and stance() know it from then on, and
    // later() has it. The raw rows stay as they were. The whole of it is saved as who was told what, eight bytes each, and gone through again.
    struct Change { uint32_t who; uint64_t fact; bool gone; };
    bool tell(uint32_t b, uint32_t a, int matter, int day, std::vector<Change>* what = nullptr);
    int later(uint32_t a, uint64_t* out, int room) const;                   // what a has besides facts(); struck rows: struck()
    bool struck(uint32_t a, uint64_t fact) const;
    std::vector<uint8_t> save() const;
    bool load_told(const uint8_t* bytes, size_t n);                         // after load(); of another citizens.dat: false, and nothing is changed
    void forget() { told_.clear(); added_.clear(); struck_.clear(); }
    const char* kin_word(const Fact&) const;                                // UTF-8, to stand before the verb: hyeong or oppa, imo or gomo; "" for anybody else
    // The famous, Lara among them (FigLara): how much of one he has had by television, paper, talk, 0..1, and what he feels before he has met them.
    // Of Lara city_fame.h knows better how much he has had: give it to regard() as known. reach() is what it reckons that from.
    float knows_of(uint32_t citizen, uint8_t figure, int day) const;
    Stance regard(uint32_t citizen, uint8_t figure, int day, float known = -1) const;
    struct Reach { uint8_t road[RoadCount] = {}, interest = 0, sort = 0; };                         // 0..100 each; interest in old stones, foreign parts, danger; Sort
    Reach reach(uint32_t citizen) const;
    bool fan(uint32_t citizen, uint8_t figure) const;
    int courtesy(uint32_t citizen) const { return citizen < uint32_t(n_) ? civil_[citizen] : 73; }  // 0..100, the town's middle 73; under 45 one in a hundred
    const uint8_t* temper(uint32_t citizen) const { return citizen < uint32_t(n_) ? temper_ + size_t(citizen) * 10 : nullptr; }    // persons.py TRAITS, 4..96
    int matters(uint32_t citizen, Matter* out, int room) const;
    int levers(uint8_t kind, Lever* out, int room) const;                   // of a kind of matter; those of any kind if it has none
    const char* kind_name(uint8_t kind) const;                              // "loan", as in townsfolk/matters.txt; "own"
    const char* ending_name(uint8_t ending) const;                          // "paid"; "" none
    int place_at(uint32_t citizen, int plan, float hour) const;             // where his day has him, or is taking him
    int company(uint32_t citizen, int plan, float hour, With* out, int room) const;     // who walks with him, or is at the same place

    // What he says of his own accord. asked: how often she has spoken to him; deep: how far into what is on his mind.
    bool prepare(uint32_t citizen) const; // warm the compressed pages when Lara turns to someone
    std::wstring say(uint32_t citizen, Say what, bool ko) const;
    std::wstring issue(uint32_t citizen, int days, bool ko) const;
    std::wstring today(int days, bool ko) const;            // empty if nothing is on
    // THOUGHT: for city_small.cpp. The nearest place such words name, -1 none; and what he is in words: "worker hasmate h_dog title=assistant years=7".
    int nearest(const wchar_t* words, const Place* at, int here) const;
    int stage(uint32_t citizen, int days, bool ko) const;   // how far his matter has got: 0 it stands as it did, what he says he will do about it still holds
    const char* ways(uint32_t citizen) const { return way_ && citizen < uint32_t(n_) ? text(way_[citizen]) : ""; }
    std::wstring answer(uint32_t citizen, const wchar_t* question, const Now& now, bool ko, int& deep, const Place* at,
                        int here, const walkers::Line* doing, bool there) const;

private:
    struct Who;
    const Who* who(uint32_t citizen) const;
    bool span(uint32_t citizen, int plan, uint32_t& first, int& many) const;
    const char* text(uint32_t at) const { return at < names_ ? name_ + at : ""; }
    std::wstring pick(uint32_t at, bool ko) const;          // two words side by side: English, Korean
    bool block(uint32_t citizen, const char** lines, bool ko) const;
    int find(const std::wstring& question, const Place* at, int here) const;       // question: in small letters

    std::vector<uint8_t> blocks_raw_;                       // the words, packed
    struct Said { uint16_t b, a; int16_t matter; uint16_t day; };
    struct Row { uint32_t who; uint64_t fact; bool operator<(const Row& o) const { return who < o.who || (who == o.who && fact < o.fact); } };
    std::vector<Said> told_;
    std::vector<Row> added_, struck_;                       // sorted
    int rows(uint32_t a, uint32_t b, uint64_t* out, int room) const;        // of the pair, as it is now
    template <class F> void each(uint32_t a, F&& f) const;                  // of a, as it is now
    void add(uint32_t a, uint8_t rel, uint32_t b, uint8_t why, int cause, std::vector<Change>* what);
    bool meets(int rule, size_t i, uint32_t v[3], uint32_t* found, int& n, int room) const;
    void follow(uint32_t u, uint8_t rel, uint32_t v, std::vector<Change>* what);
    std::vector<char> raw_;                                 // the tables
    int n_ = 0, places_ = 0, days_ = 0, aliases_ = 0;
    uint32_t mark_ = 0;
    uint32_t lines_ = 0, withs_ = 0, names_ = 0, blocks_ = 0;
    const Who* who_ = nullptr;
    const uint16_t* line_ = nullptr;
    const uint8_t* with_ = nullptr;
    const uint32_t* place_ = nullptr;
    const uint8_t* day_ = nullptr;
    const uint32_t* common_ = nullptr;
    const uint32_t* index_ = nullptr;
    const uint32_t* alias_ = nullptr;                       // a word, a place
    const uint8_t *life_ = nullptr, *body_ = nullptr, *temper_ = nullptr, *matter_ = nullptr, *lever_ = nullptr, *mate_ = nullptr, *until_ = nullptr, *reach_ = nullptr, *civil_ = nullptr, *post_ = nullptr, *diary_ = nullptr, *bases_ = nullptr;
    const uint32_t* special_ = nullptr;                     // two words each: plan << 16 | citizen; first line | lines << 24
    uint32_t specials_ = 0, nbases_ = 0, pitches_ = 0;
    const uint16_t* pitch_ = nullptr;
    const uint16_t *firm_ = nullptr, *role_ = nullptr;
    const uint32_t *way_ = nullptr;                         // table TALK, which an older file has not
    const uint32_t *kin_word_ = nullptr, *rel_at_ = nullptr, *matter_at_ = nullptr, *kind_ = nullptr, *end_ = nullptr;
    const uint64_t* rel_ = nullptr;
    uint32_t levers_ = 0, kinds_ = 0, ends_ = 0, mates_ = 0, untils_ = 0, kin_words_ = 0;
    const char* name_ = nullptr;
    const uint8_t* block_ = nullptr;
    mutable std::vector<char> open_;                        // the block last read, and where its sentences begin
    mutable std::vector<uint32_t> begin_;
    mutable int which_ = -1;
};
} }
