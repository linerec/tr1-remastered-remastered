// The watch: what follows when something grave has happened in Kingsmere. Somebody rings, a police car and an ambulance come by
// the streets, two constables and two ambulance people get out: they are citizens with names (city_citizens.h), on foot like
// anybody. One kneels by whoever lies there, he is carried off on a stretcher, the place is taped, those who saw it are asked. And
// they look for Lara: by her description, civilly, on foot. She is asked, or stopped, or run after; it ends in a word, a fine, or
// a night at the station. This is Britain in 1997: no constable carries a gun, and nobody here ever fights.
//
// Nothing happens unless she has done something grave: wanted() is 0 then, and this sleeps. No game and no renderer in it
// (test/city_watch_test.cpp); city_mind_play.cpp joins it to them. Control thread.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "city_mind.h"

namespace trmod {
namespace traffic { class Traffic; }
namespace watch {
struct World {
    const citizens::Citizens* book = nullptr;
    const traffic::Net* net = nullptr;
    traffic::Traffic* cars = nullptr;                      // null: they come on foot
    walkers::Walkers* folk = nullptr;
};
void open(const World& w);                                 // before minds::open: join() gives it the hooks
void join(minds::World& w);
void close();
void step(const minds::Now& n);                            // after minds::step, before the walkers' step

// ---- what is out in the street because of it: for whoever draws it (city units, on the ground)
enum Kind : uint8_t { Cone, Tape, Stretcher };             // Tape: from x z along yaw, length units long, .95 m up; Stretcher: only while no act of theirs shows it
struct Thing { uint8_t kind; float x, z, yaw, length; };
int things(Thing* out, int room);
// Whoever lay there and is on the stretcher now: where to put him, his yaw, height above the ground; share: 0..1 while they lift him.
bool carried(uint32_t citizen, float& x, float& z, float& yaw, float& up, float& share);
bool doors(int i, int& slot, uint8_t& bits);               // of their cars, i 0..5: which stand open, as in city::life_doors(); false: that is no car of theirs
bool attending(uint32_t citizen);                        // the ambulance crew has reached this casualty
bool fetched(uint32_t citizen);                            // he is no longer there
void lies(uint32_t citizen, uint32_t deed, float x, float z, float yaw, bool alive);       // somebody has fallen: whoever draws him says so
uint32_t tended(int i);                                    // whom they are busy with, ~0: nobody; i 0..2

// ---- Lara and they
enum State : uint8_t { Quiet, Sought, Approached, Asked, Told, Chased, Taken };
State state();
// Taken: the caution has been spoken and she has stood still for it. The game shows what follows and then says released().
struct Arrest { uint32_t officer = ~0u; bool dead = false; float wanted = 0; };          // dead: somebody has died of it
bool arrest(Arrest& out);
void released(bool by_herself = false);
void leapt();                                              // the clock has leapt: whatever they were at is done, and they have gone
void lets_go();                                            // she is carried off by others (hurt, or out of a yard): nobody runs after her for a while
void gives_up();                                           // she has walked in at the station: it speaks for her
// A fine she has been told of and has not paid: pounds, and what for. 0: none.
int fine(std::wstring& en, std::wstring& ko);
void fine_paid();

struct Said { uint32_t who = ~0u; const wchar_t *en = nullptr, *ko = nullptr; bool loud = false; };       // loud: across the street
bool says(Said& out);                                      // somebody has just opened his mouth: once
const wchar_t* night_words(int which, uint32_t seed, bool ko);              // for the black: 0 the night, 1 the morning, 2 the pistols
// What the Courier has of it: line i of what happened on that day, counted from 29 March; "" none.
std::wstring report(int day, int i, bool ko);

// What is left of it for later: the fine and the reports. What goes on in the street does not outlive a save.
void save(std::vector<uint8_t>& out);
bool load(const uint8_t* data, size_t size);
struct Stats { int cases = 0, officers = 0; float ms = 0, worst = 0; };
Stats stats();
bool busy_with(uint32_t citizen);                          // he is one of theirs, on foot
std::string tell();                                        // for tests and the log: what each of them is doing
} }
