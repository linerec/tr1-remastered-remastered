// What one comes across in the streets of Kingsmere on a day of 1997: it asks the calendar (year.h) which day and hour it
// is, looks where the eye stands, and puts out what belongs there: models and pictures (year_gl.h), props of the city's
// own, people, lights and noises. year_things.cpp has the days. Render thread, but for what says otherwise.
#pragma once
#include <string>
#include <vector>

#include "city_gl.h"
#include "city_people.h"

namespace trmod { namespace yeargl { struct Item; struct Glow; } }
namespace trmod { namespace yearshow {
bool open(city::Loader gl, std::string& why);              // after city::open and city::people_open
void close();
void firelight(const city::View& v,std::vector<city::GuestLamp>& lamps);
bool ready();
float warmth();                                            // temperature of the last before()
// Before city::move and city::people: what is there today is added to both lists.
void before(const city::View& v, std::vector<city::Moving>& props, std::vector<city::Person>& folk);
void draw(const city::View& v);                            // right after city::draw
void halos(const std::vector<city::Moving>& list);         // before city::move, in fog: what the lamps of the cars in the list make of it
void more(const std::vector<yeargl::Item>& items, const std::vector<yeargl::Glow>& glow, const std::vector<city::Person>& folk);        // after before(): somebody else's things for this picture (country_life.cpp)
void join(std::vector<city::Person>& folk);                // the people of the last before()
std::string story();                                       // for tests: what is out, and what it costs
bool spot(const char* event, int n, float* at, float* yaw = nullptr);            // for tests: the n-th thing or person of it, city units; stand anywhere first

// What others have put into the street for a while (the police: mindplay::out_there): 0 a cone, 1 a tape from p along yaw, 2 a stretcher. null: nothing.
struct Extra { uint8_t kind; float p[3], yaw, length; };
extern int (*extras)(Extra* out, int room);

// The noises go this way; null: silent (the viewer). As citysound::play.
extern void (*ears)(const char* sound, const float at[3], float gain);

// ---- the television: what light the five channels throw into their rooms at this moment, and who has which on.
struct Telly { float light[5][4]; float dim; };
Telly telly(int day, float hour, double seconds);
// The big matches (invented teams). A goal: hour of the wall clock; ours: the town shouts, else it groans.
struct Goal { float at; bool ours; };
struct Match { int day; float kick; const char* home; const char* away; const Goal* goal; int goals; };
const Match* match_on(int day);
bool playing(const Match& m, float hour);                  // the interval counts
float goal_age(int day, float hour, bool* ours);           // real seconds since the last one, at the town's usual pace; 1e9: none yet

// ---- what year_play.cpp knows and the street shows: the tagged things, the museum, a Tuesday.
constexpr int kTags = 15;
bool tag_there(int id, int day);                           // some things have to wait for their day
struct Told {
    uint32_t touched = 0;
    int active = -1;                                       // the tagged thing she has just touched, and when (the picture's seconds)
    double since = 0;
    int brought = -1, taken = -1;                          // what lies in the museum's case; what she carries
    int words[3] = {-1, -1, -1};                           // how she put the moon
    bool inside = false, talking = false;                  // she is in the museum; Verity Lamb talks
    float scope = 0;                                       // she looks through a telescope: how much of the world it shows
};
void tell(const Told& t);                                  // any thread
double seconds();                                          // the picture's, as of its last frame
struct Place { float p[3] = {}; float yaw = 0; bool there = false; };              // city units; yaw as a front's
Place tag_place(int id);                                   // after open, any thread
Place tuesday_place(int id);
constexpr int kTuesday = 8;
Place museum_place();                                      // the middle of its floor
void museum_taken(bool by_rooms);                          // rooms.trr has it: its outside is drawn here only from far, and nobody is pushed out of it
void museum_drawn(bool there);                             // rooms.trr draws it at this moment
struct Carol { bool on = false; int tune = 9; double into = 0; float at[3] = {}; };           // the singers under the market's tree, as of the last picture
Carol carol();
// One of the town's people who stands somewhere outside it, by a wish of quest.cpp (gate_reporter.inl). p: city units, y up; since: seconds in that act.
struct Caller { bool there = false; float p[3] = {}, yaw = 0, since = 0; uint8_t act = 0; unsigned look = 0; };
void caller(const Caller& c);                              // any thread
Place moon_man();                                          // where he stands on 16 September
bool sounding(const char* kind, int n, float* at);         // the n-th place of that kind on the city's sound map, "closedown" the window of that night
inline bool pubs(int n, float* at) { return sounding("pub", n, at); }
const wchar_t* board_near(float x, float y, float z, const wchar_t** ko);      // what the board says that she stands before, as year_boards.txt has it; ko: its Korean if it brings it along
bool scope(int n, float* at, float& yaw);                  // the n-th telescope that stands about today
int windows_near(float x, float z, float reach, float (*out)[3], int room);        // the nearest are not first; control thread
// ---- any thread: solid things of the day, city units. Moves a point out of them; false: it stood free.
bool push(float& x, float y, float& z, float radius);
} }
