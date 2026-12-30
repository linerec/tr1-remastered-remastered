// A street incident. Positions here are metres, y up. Ids are citizen numbers, not walker slots.
#pragma once
#include "city_mind.h"
#include "city_odd.h"
namespace trmod {
namespace world { struct Event; struct Line; }
namespace focus {
constexpr int capacity = 14, places = 3;
constexpr uint32_t none = ~0u;
constexpr int mark = minds::kDutyAt | 0x800000;
enum Role { Passer, Helper, Second, Caller, Teller, Asker, Guesser, Watcher, Scold, Shepherd,
            Frozen, Fleer, Kin, Owner, Child, Subject, Friend, Fan };
enum Phase { Start, Gather, Talk, Turn, Disperse, After };
const char* name(Role r);
struct Point { float x = 0, z = 0; };
struct Person {
    uint32_t id = none, with = none;
    int slot = -1, age = 35, courage = 40, warmth = 40, talk = 40, worry = 40, humour = 40, admire = 0;
    Point p;
    float y = 0, dx = 0, dz = 1;
    bool visitor = false, working = false;
    bool parent = false, trained = false, police = false, hurry = false, woman = false, available = true;
    const char* trade = "";
};
struct Frame {
    double now = 0;
    const minds::World* world = nullptr;
    Point her, eye;
    float y = 0, rain = 0, dark = 0, speed = 0;
    int hour = 12, day = 0;
    bool gun = false, riding = false, busy = false, under = false, submerged = false, high = false, killing = false;
    const Person* people = nullptr;
    int count = 0;
    bool (*ground)(int slot,Point p) = nullptr;
    bool (*kin)(uint32_t id,uint32_t victim) = nullptr;
    int (*phone)(int slot,Point& p) = nullptr;
    void (*ring)(uint32_t deed) = nullptr;
    void (*learn)(uint32_t deed,uint32_t who,uint32_t from,int twist,int answer) = nullptr;
    void (*wake)(int slot) = nullptr;
};
struct Event {
    const char* key;
    Point p;
    uint32_t deed = 0, subject = none, owner = none;
    unsigned facts = 0;
    bool glance = false;
    float y = 0;
    bool leapt = false;         // she went in from the edge: rim is where she left it
    Point rim;
    float rim_y = 0;
};
struct Member {
    Person human;
    Role role = Passer;
    Point goal;
    double start = 0, arrived = -1;
    int place = -1, pair = -1;
    bool saw = false, told = false, later = false, walking = false, set = false, corner = false, gone = false;
    int answer = 0, twist = 0;
};
struct Voice {
    const world::Line* line = nullptr;
    int speaker = -1, to = -1;
    double until = 0;
    bool shown = false;
    const char* cause = "";
};
struct Crowd {
    Event event = {};
    const world::Event* type = nullptr;
    Member m[capacity];
    Phase phase = Start;
    uint32_t report = 0;
    int questioner = -1, listener = -1;
    int n = 0, number = 0, lead = -1, reply = -1, answer = 0, shots = 0, caller = -1;
    Voice voice;
    const world::Line* used[28] = {};
    int lines = 0;
    double began = 0, changed = 0, close = 0, pause = 0, sent = 0, last = 0, drift = 0;
    uint64_t done = 0;
    bool down = false, danger = false, out = false, left = false, tended = false, rang = false;
    bool waiting = false, offered = false, quiet = false, asked = false, slipped = false;
    int find(Role r,int except = -1) const;
    int index(uint32_t citizen) const;
    bool is(const char* key) const;
    const char* purpose() const;
    void turn(double now);
    void part(double now);
};
struct Stage {
    Crowd groups[places];
    double shot = -1e6;
    uint32_t report = 0;
    int bad_day = -1, serial = 0;
    Frame now;
    struct Opening {
        const world::Line *last = nullptr, *before = nullptr;
        int day = -1;
    };
    Opening greetings[8];
    Crowd* open(const Event& e,const Frame& f);
    void step(const Frame& f);
    void fired(double t);
    void settle(uint32_t citizen,const char* event,const char* answer);
    Crowd* about(const char* key);
    Crowd* member(uint32_t citizen,int& which);
    bool move(uint32_t citizen,minds::Move& out);
    bool point(int at,float& x,float& z) const;
    bool active() const;
};
struct Street {
    bool high = false, under = false, submerged = false, killing = false;
    double (*seconds)() = nullptr;
    bool (*can)(int slot,float x,float z) = nullptr;
    uint32_t lost = none;
};
Street& street();
Stage& town();
// Saved by minds in the word of this deed. Empty if the answer never reached this citizen.
const char* claim(uint32_t citizen,uint32_t deed);
} }
