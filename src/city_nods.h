// Kingsmere's small scenes in motion (laras_home/city/nods.py puts them there): what turns, floats or swings by itself,
// and what shows only at some hour, on some day or in some weather. A still copy of everything lies in the city file; this
// hides it and draws the moving one, or hides it and draws nothing.
#pragma once
#include <vector>

#include "city_gl.h"

namespace trmod { namespace city {
struct Air { int day = 0; float hour = 12, wet = 0, rain = 0, snow = 0; };      // the town's day (almanac.h), its clock, 0..1 each
struct Walker { float x = 0, y = 0, z = 0, vx = 0, vz = 0, ex = 0, ey = 0, ez = 0, lx = 0, lz = 1; bool riding = false; };
using Blocked = bool (*)(const float from[3], const float to[3]);              // city units, y up: is a wall between them

void nods_air(const Air& air);                                      // any thread: as the sky has it now
using SetOut = void (*)(int thing, bool out);                       // the shopkeeper brings in the body with its picture
void nods_step(const Walker& w, Blocked blocked, SetOut set_out = nullptr); // control thread, 30 Hz; level coordinates, y down
void nods_draw(std::vector<Moving>& out, float share);              // render thread; share of the way from the last tick to this one
void nods_shut();                                                   // with the city file
struct NodStats { int rows = 0, shown = 0, moving = 0, crows = 0; bool follows = false; };
NodStats nods_stats();
} }
