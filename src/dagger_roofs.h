// DAGGER roofs. Only the picture crosses from control to draw.
#pragma once
#include "city_people.h"
#include <vector>

namespace trmod::roofs {
struct Point { float x, y, z; };
struct Input {
    Point feet;
    int part;
    bool standing, armed, taken, coat, escaped, frightened;
    float wind, wet;
    int ticks=0, ground=0;
};
struct Result {
    Point drop, landmark;
    int part, ticks, ground;
    bool down, shot, scared, lost, over, posing, bold;
    int touch;
};
Result step(const Input& in);
void reset();
void keeper(Point feet, bool armed);
void draw(std::vector<city::Person>& people, std::vector<city::Moving>& things, float f);
void light(std::vector<city::GuestLamp>& out);
}
