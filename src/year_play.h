// The year of Kingsmere under her hands: the things with a label on them, the one room of the Toll House Museum, a telescope
// that may be looked through, what lies about on a Tuesday, a man on the quay who asks what colour the moon is; and what
// is only heard: a goal that falls in every house of the street, a channel that says good night for the last time.
// year_show.h draws it, machines.cpp lends its eye, its voice and its line of words. year_words.txt has every word.
#pragma once
#include <string>
#include <vector>

namespace trmod { namespace yearplay {
// ---- control thread, thirty times a second; city units, y up
struct Her {
    float x = 0, y = 0, z = 0, yaw = 0;                    // yaw: 0 along z, turning to x
    bool mine = false;                                     // the action key is ours (action_key.h): then a hint, and a press counts
    bool free = false;                                     // she stands, and nothing else wants her
    bool action = false, back = false;                     // pressed just now
    int side = 0, choice = 0;                              // -1 left, 1 right; a number key 1..3
    float ears[3] = {};
};
void step(const Her& her, double now);
void quit();                                               // another level: she is out of it
bool offered(float* off = nullptr, float* metres = nullptr, bool* face = nullptr);     // there is something in reach; how squarely she faces it, how far it is; somebody
bool inside();                                             // she is in the museum, or at a telescope: her keys are ours
bool standing(float* at, float& yaw);                      // where she stands meanwhile

struct Hint { std::wstring key; const wchar_t *en, *ko; };
const std::vector<Hint>& hints();
struct Line {
    unsigned serial = 0;                                   // 0: nobody speaks
    const wchar_t *who = L"", *who_ko = L"", *en = L"", *ko = L"";
    float hz = 0, size = 1, pace = 1;                      // hz 0: not a voice
    double age = 0, length = 1;
    float at[3] = {}, reach = 9000;
    bool close = false, wall = false, lara = false;        // beside her; through a window; her own
};
const Line& line();
struct Tune { int id = -1; float level = 0, at[3] = {}; double into = 0; };
const wchar_t* reads();                                    // the board she stands before, in Korean; null: none
Tune tune();                                               // the wireless on the sill
struct Look { bool on = false; float high = .5f, eye[3] = {}, to[3] = {}; };       // high: the tangent of half the picture's height
Look look();
struct Spot { float p[3] = {}, yaw = 0, away = 0; bool there = false; };
Spot where(const char* what, int n);                       // for tests: to stand before a thing
void say(const char* key);
// The museum as a room she walks into (city_rooms.cpp): then the door asks nothing here, and what she asks about in there
// comes through museum_ask: 0 the curator herself, 1 the case, 2 the mugs, 3 Lady Constance, 4 the day-book. at: Verity Lamb.
void museum_room(bool there);
void museum_ask(int what, const float at[3]);
bool museum_gift();                                        // she carries a Tuesday, and it is asked for
bool museum_talks();                                       // the curator speaks
std::string story();
} }
