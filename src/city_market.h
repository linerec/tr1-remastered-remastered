// The market in Kingsmere's square: the awnings, the goods and those who sell them, by the plan of city_market_plan.h.
// laras_home/city/market.py makes the goods; the stalls themselves, bare as on a Monday, stand in the city file.
#pragma once
#include <string>
#include <vector>

#include "city_gl.h"
#include "city_market_plan.h"
#include "city_people.h"

namespace trmod { namespace market {
// Render thread, before city::move and city::people. moved: a stall somebody has run into, where it is this frame.
// join: the keepers of the last draw. A stall that is run over throws its goods about: they lie there until the next day.
void moved(uint32_t row, const city::Moving& at);
void draw(const city::View& v, std::vector<city::Moving>& list);
void join(std::vector<city::Person>& folk);
// up: frames standing at the last draw; bare: of them, those with nothing on them between nine and three.
struct Stats { int stalls = 0, open = 0, drawn = 0, keepers = 0, strewn = 0, up = 0, bare = 0; };
Stats stats();                                             // of the last draw
// Any thread: the frames standing at the last draw, city units, y up; yaw of the front (where one buys) from north to east.
struct Board { int pitch = -1; float p[3] = {}, yaw = 0; Pitch now; };
int boards(Board* out, int room);
// Any thread: solid footprints of active stalls and open seafront/pier counters (city units, x/z centre, forward unit vector, half-width across, half-depth along).
struct Box { float x = 0, z = 0, fx = 0, fz = 1, hw = 0, hd = 0; bool stall = false; };
int boxes(Box* out, int room);

// Control thread: the places behind the boards where somebody should stand now, within reach of a point (city units), y up, yaw
// from north to east. which: 0 the keeper, 1 the second one on a Saturday. kept: from now on somebody else draws that one.
struct Stand { int pitch = -1, which = 0; float p[3] = {}, yaw = 0; Pitch now; };
int stands(Stand* out, int room, float x, float z, float reach);
void kept(int pitch, int which, bool on);
// Control thread (city_nods.cpp): whether the bare frame of a pitch stands now (standing() of city_market_plan.h, changed
// while nobody looks). A pitch whose frame is down shows nothing at all, and its frame is out of the world.
void frame_up(unsigned pitch, bool up);
// Control thread: what a stall before her would sell her. Level place, yaw; beside the keeper's middle one speaks to him instead.
struct Sale { int pitch = -1; Trade trade = Nobody; int pence = 0; float x = 0, z = 0; };     // x, z: the goods before her, level units
bool offer(float x, float y, float z, float yaw, Sale& out);
bool counter_push(float& x, float y, float& z, float radius);
const wchar_t* words(const Sale& s, bool ko);              // for the prompt
std::wstring bought(const Sale& s, bool ko, int& health);  // she has paid: what it is like, and what it does for her
const wchar_t* short_of(bool ko);                          // she has not
} }
