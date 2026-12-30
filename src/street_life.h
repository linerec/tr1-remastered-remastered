// High Street, render thread. Append to the city's lists only after the last numbered row.
#pragma once
#include "city_people.h"
#include "year_gl.h"

namespace trmod { namespace highstreet {
struct Visitor {
    kit::V3 feet;                                 // city units
    bool brisk = false;
};
using Occupied = bool (*)(kit::V3, float);
using Sound = void (*)(const char*, const float*, float);
void open(Occupied busy = nullptr);               // once with yeargl
struct Bird {
    kit::V3 p;
    float yaw, air, bank, flap, stride, pick, seed, time;
    bool gull;
};
void perform(const Bird& b, std::vector<yeargl::Item>& out);
void shot();                                      // control thread
void draw(const city::View& v, Visitor her, float warm, Sound ears,
          const std::vector<city::Person>& crowd, std::vector<city::Moving>& props);
void join(std::vector<city::Person>& folk);
const std::vector<yeargl::Item>& items();

enum Hang { Fringe, Pennants, Board, Basket };
struct Hook { Hang kind; float u, v, height, yaw, width; };   // blocks, units above paving, degrees, units
const Hook* hangs(int& count);
kit::V3 sway(float x, float y, float z);           // displacement one metre below a hook, city units
} }
