// Draws the rooms behind the doors of Kingsmere (city_rooms_data.h) into the city's own picture: their fronts, what is in
// them, the glass between. Borrows the city's shaders, sun and air. Knows nothing of the game. Render thread.
#pragma once
#include <string>
#include <vector>
#include "city_gl.h"
#include "city_rooms_data.h"

namespace trmod { namespace roomgl {
struct State {                          // of one room, now
    float lamps = 1;                    // how far they are up
    float leaf[4] = {};                 // 0 shut .. 1 open
    float steam = 0;                    // on the glass
    float day = 1.9f;                   // how used the eye is to the dark in there
};
struct Extra {                          // something put there for the moment: a model of the file
    int room, model;
    float p[3], q[4] = {0, 0, 0, 1}, scale = 1;
    uint32_t tint = 0xFFFFFFFF, seed = 0;
};
struct Screen {                         // a picture that changes, on a flat: a reel, a tube, a page
    int room, picture;
    float o[3], u[3], v[3];             // corner lower left, along, up
    float s0 = 0, t0 = 0, s1 = 1, t1 = 1;        // what of the picture, t down
    float glow = 0, rough = .4f;                 // light of its own
    bool tube = false;                           // with the lines and dots of a tube
};
bool open(const wchar_t* folder, city::Loader gl, std::string& why);        // after city::open
int ahead(city::Loader gl);                                                // as city::ahead
void close();
const rooms::File* file();
const rooms::House* house(int room);    // null: the city has no such room
int model(const char* name);            // -1: none
bool drawn(int room);                   // its front stands there now instead of the city's; render thread
int picture(int w, int h);              // room for one that changes
void repaint(int id, const uint32_t* rgba);
void set(const std::vector<State>& rooms, const std::vector<Extra>& extras, const std::vector<Screen>& screens);        // before city::draw
void glass(const city::View& v);        // after city::draw: windows, bottles, drops of rain
int dry(float (*rows)[4], int most, bool* eye);          // city::rooms_dry
double milliseconds();                  // the card's time for the last picture
} }
