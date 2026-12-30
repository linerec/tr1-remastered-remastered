// Compiled once from RULE. Rows in this book use room metres and PLAN indices.
#pragma once
#include "stage.h"
#include <string>
#include <string_view>
#include <vector>

namespace trmod::city::stage {
using View = std::string_view;
extern const char* const names[kThings];
int thing(View name);
int district(View room);
constexpr unsigned bit(int i) { return 1u<<i; }
constexpr unsigned tokens=31u<<Token1;
enum Builtin { GateOne=0, Five=5, Green, Done, Inspector, Loan, HasTicket, Parked, Builtins };
struct Spot { float x=0,y=0,z=0,yaw=0; };
enum class Kind { Mark, Use, Work, Water };
struct Row {
    std::string name;
    int room;
    Kind kind;
    Spot p{};
    float low=0,high=1;
    int source=-1;
    // Filled on binding. One of each key and secret across the line.
    int key=-1,secret=-1,supply=-1,machine=0;
    bool isWork() const { return kind==Kind::Work || kind==Kind::Water; }
};
enum Supply { SmallPack, LargePack, Shells, MagnumAmmo, UziAmmo, Pistols, Signals };
enum Trigger { Use, Take, Enter, Leave, Near, Every, When, Always };
enum Test { Flag, Have, Did, Lit, Below, Above, AtMost, AtLeast, Equal, Unequal };
struct Condition { Test test; bool negate; int id; float height=0; };
enum Verb { Work, Toggle, Lamps, Set, Clear, Beast, Calm, Sound, Say, Gate, Crumble };
struct Action {
    Verb verb;
    int id=-1;
    float value=0;
    int ticks=0, group=1;
    std::string name;
    explicit Action(Verb v,int i=-1,float f=0):verb(v),id(i),value(f){}
};
struct Rule {
    Trigger on=Use;
    int room=-1, id=-1, interval=0;
    float radius=0;
    unsigned needs=0;
    bool spends=false,first=false;
    std::vector<Condition> tests;
    std::vector<Action> actions;
    uint64_t tag=0;
};
struct Place {
    std::string name;
    std::vector<int> rows, rules;
    int section=0;
    explicit Place(std::string n):name(n),section(district(n)){}
};
struct Book {
    std::vector<Place> rooms;
    std::vector<Row> rows;
    std::vector<std::string> flags;
    std::vector<Rule> rules;
    int room(View name) const;
    int find(View name,Kind kind,int local=-1,bool exact=false) const;
    int flag(View name) const;
    bool compile(View source,std::string& why);
};
uint64_t stamp(View s,uint64_t h=14695981039346656037ull);
}
