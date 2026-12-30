// The minds of Kingsmere in the game: what Lara does becomes a deed, what a mind wants becomes a body, the year is kept in
// a file, and "show minds" is written over their heads. city_mind.h thinks; this joins it to the game.
#pragma once
#include <string>

#include "city_gl.h"
#include "city_mind.h"
#include "city_people.h"
#include "city_walkers.h"
#include "mind_hooks.h"

struct HDC__;
namespace trmod { namespace mindplay {
// ---- control thread
// after the walkers have started. within: World::indoors
void open(const wchar_t* folder, const traffic::Net& net, walkers::Walkers& folk, citizens::Citizens& book, traffic::Traffic* cars = nullptr, const walkers::Indoor* (*within)(int& n) = nullptr);
void close();
void episode_tick();
bool struggling();
bool no_conversation(uint32_t citizen);
struct Her {
    float x = 0, y = 0, z = 0, vx = 0, vz = 0, yaw = 0, ex = 0, ey = 0, ez = 0, lx = 0, lz = 1;       // city units, y up, a second
    float wet = 0;
    bool riding = false;
};
void before(const Her& her, const walkers::Scene& scene);              // ahead of the walkers' step
const wchar_t* street_caption(bool ko,bool free,bool& reply);
void after(const Her& her);                                            // after it: what she has done to them
// How one of them stands, walks and looks. act: what his doing asks for if the mind wants nothing.
void dress(int slot, const walkers::Walker& w, city::Act own, city::PersonState& s);
void lay(std::vector<city::Person>& out);                              // whoever lies in the street
// How far a bullet gets before it meets somebody, reach if nobody: legacy vehicle probe outside fight::shoot. City units.
float person_ahead(const float from[3], const float way[3], float reach);
bool chased();                                                         // a constable is on his way to her, speaks to her or runs after her; not when she is only looked for
bool stage();                                                          // she is on her way to the station, or in it: nobody else speaks to her
void spoken(uint32_t citizen);                                         // she is talking to him: called as long as she does
// Somebody who has recognised her opens his mouth. says: he has something to say just now, and it waits a few seconds to be shown;
// said: it is up, for so long (city_aside.inl).
struct Said { uint32_t who = ~0u; std::wstring text; bool loud = false, first = false;
    const wchar_t *description = nullptr, *english = nullptr;
    const char* voice = nullptr;
};         // loud: from further off; first: others have to wait for it
bool says(Said& out);
void said(float seconds);
// Saves of Lara's Home take it along in a file beside their own.
void keep_beside(const std::wstring& folder, unsigned long long save);
void recall_from(const std::wstring& folder, unsigned long long save);
// The action key: what it would do where she stands (somebody's shopping, a lost purse, a guitar case). takes: she has pressed it.
bool offered(std::wstring& prompt);
bool takes();
// ---- any thread
struct Out { uint8_t kind; float p[3], yaw, length; };                 // watch::Kind, and from 8 on trifle::Kind; city units
int out_there(Out* out, int room);
// ---- render thread
void eye(const city::View& v, float share);                            // where the picture is taken from
void overlay(HDC__* dc);                                               // before it goes to the screen
} }
