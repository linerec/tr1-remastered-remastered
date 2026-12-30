// Draws the things of a day (year_things.cpp): many small copies of a few dozen models, each with its own place, picture
// and colour, in the city's own light and its shadow map, some of them moved by the wind; and soft lights. Everything of
// one model goes to the card at once. Models are machine_kit.h's. Knows nothing of the game or the calendar.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "city_gl.h"
#include "machine_kit.h"

namespace trmod { namespace yeargl {
// How the wind takes a thing. FLAG: from a pole at x 0, the cloth along +x, hangs down in a calm and streams away from the
// wind. HANG: from its upper edge (uv y 0) down. SWING: a lamp or a sign on two hooks. SPIN: a pinwheel, about z.
enum Move : uint8_t { STILL, FLAG, HANG, SWING, SPIN, LAUNDRY, HOOF };
struct Item {
    int mesh = -1, picture = -1;
    float m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};     // to the city's axes, city units
    float tint[4] = {1, 1, 1, 1};                          // times the model's own colours; below 1 in a: see through
    float glow = 0;                                        // of lamps, lit pictures, flames
    Move move = STILL;
    float loose = 1, seed = 0;                             // how much the wind has of it
    uint32_t sole[4] = {};                                // HOOF: four planted points relative to the bind pose
    float reach = 60000;                                   // not drawn from further
};
// A soft round light, seen from everywhere: size in units; it adds its colour.
struct Glow { float p[3], size, rgb[3], reach; };
struct Lamp { float p[3], reach, rgb[3]; };                // lights what lies round it, the city's streets as well: no more than 8

bool open(city::Loader gl, std::string& why);              // render thread, after city::open
int ahead(city::Loader gl);                               // as city::ahead
bool ready();
void close();
int add(const kit::Mesh& m);
int picture(int w, int h, const uint32_t* rgba);           // up to 512 a side; -1: no room left
void repaint(int id, int w, int h, const uint32_t* rgba);
int pictures();                                            // how many there are; the room is kPictures
constexpr int kPictures = 144;
void place(Item& i, const double at[3], const kit::Mat& m);
void show(const std::vector<Item>& still, unsigned serial);             // what stands there; sent again when the serial changes
void draw(const city::View& v, const std::vector<Item>& moving, const std::vector<Glow>& glows);        // right after city::draw
void cast(const float* centre);                            // into the near shadow map
double milliseconds();
struct Count { unsigned items = 0, draws = 0, triangles = 0, glows = 0; };
Count count();
} }
