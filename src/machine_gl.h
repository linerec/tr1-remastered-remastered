// Draws what machine_kit.h models, in the city's own light: it borrows the city's shaders for sun, shadow, sky, lamps
// and haze (city_shaders.h) and adds lamps of its own, pictures, screens and glass. Knows nothing of the game.
#pragma once
#include <string>
#include <vector>
#include "city_gl.h"
#include "machine_kit.h"

namespace trmod { namespace machgl {
struct Part {
    int mesh = -1, picture = -1;
    double base[3] = {};                                   // city units; the matrix is measured from here
    kit::Mat m;
    float tint[4] = {1, 1, 1, 1};
    float glow = 0;                                        // for lamps, screens and lit letters
    float sun = 1, sky = 1;                                // how much of each reaches it
    float air[3] = {0, 0, 0};                              // light that comes from everywhere in a room
};
struct Light {
    double p[3] = {};
    float reach = 900, rgb[3] = {1, 1, 1}, size = 60;
};    // size: how close it still counts as a point
struct Sprite { int picture = -1; float x = 0, y = 0, w = 0, h = 0, alpha = 1; };          // pixels, from the top left

bool open(city::Loader gl, std::string& why);              // render thread; after city::open
int ahead(city::Loader gl);                               // as city::ahead
bool ready();
void close();
int add(const kit::Mesh& m);                               // a mesh for good
void change(int& id, const kit::Mesh& m);                  // one that changes (id -1: made now)
int picture(int w, int h, const uint32_t* rgba, bool mips = true);
void repaint(int id, const uint32_t* rgba);
void draw(
    const city::View& v, const std::vector<Part>& list, const std::vector<Light>& lights);    // right after city::draw
void overlay(const std::vector<Sprite>& list, int width,
    int height);    // over the finished picture (framebuffer 0 or what is bound)
// Is this point of the picture seen, or is something before it? clip: out of the projection; w, h: how large a spot, as a
// share of half the picture. Asked right after the scene, answered some pictures later: 1 seen, 0 not, -1 not known yet.
void probe(const uint32_t* key, const float (*clip)[4], int n, float w, float h, int8_t* seen);
double milliseconds();                                     // the card's time for the last draw
} }
