// The entrance of the caves on the hill behind the house: a small set in Kingsmere's renderer (laras_home/films/sets/home_gate.py) at its true
// place in the level, with the two great leaves (films/models/peak_doors.py), and the door of the Great Wall's tower beside it
// (films/models/towerdoor.py). In play as in the films before Caves and before the Wall. The snow, the way and the
// collision are the level's own. laras_home/mountain.py says where the doorway is.
#pragma once
#include "city_gl.h"

namespace trmod { namespace home_gate {
// By themselves the leaves stand shut until she comes up to them, from either side; then they open and stay so. A film that has them
// in its cast moves them itself.
enum Leaves { ByThemselves, Shut, Open, Slowly };
// Near enough to be seen: the entrance itself from the hill, the mountain over it (a coarse form, home_gate.py) from the whole country.
// indoors: only what is near.
bool in_sight(float x, float y, float z, bool indoors = false);
void draw(const city::View& v, city::Loader gl);                  // once a picture, level 0, with the view the town would have had. Render thread
bool tower_stands();                                              // the Wall's door with its own barrier is loaded and drawn: nothing else has to bar the way there. Any thread
void leaves(Leaves how);                                          // for a test; any thread
void close();                                                     // render thread
int dry(float (*rows)[4], int most);                              // the passage behind the leaves as one more dry room (city_rooms.h, rooms_dry); render thread
double milliseconds();
} }
