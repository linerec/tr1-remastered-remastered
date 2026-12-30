// What flies in the air round Kingsmere: snow and the smoke of it, rain in curtains, leaves in autumn, blossom in spring, down and gnats in summer.
// One wind for all of it, with gusts that travel through town and wood (wind_law.h). Everything is worked out on the card from the clock and a number
// for each thing: nothing is kept from picture to picture. Laid over the finished picture, before its edges are smoothed; the world's depth hides it.
// Where there is something to carry (crowns, blossom, bare ridges, grass) and how high the ground lies there: air.map (laras_home/city/fit_x_air.py).
#pragma once
#include <string>
namespace trmod { namespace airborne {
using Loader = void* (*)(const char*);
struct View {
    const float *rows = nullptr, *proj = nullptr;        // twelve: her view's axes and place in the level; sixteen
    double corner[3] = {};                               // the town's corner in the level (y: its zero)
    int w = 0, h = 0; unsigned depth = 0;                // the picture and the world's depth
    float sun[3] = {0, -1, 0}, sun_c[3] = {}, amb[3] = {}, moon[3] = {0, -1, 0}, moonc[3] = {};     // the sky's own (sky_atmo.h), y down
    float open = 1;                                      // what the clouds leave of the sun here
    float wind = .2f, from[2] = {-.7f, -.7f};
    float rain = 0, snow = 0, lying = 0, wet = 0, fog = 0, hour = 12, night = 0;
    float thin[4] = {};                                  // air_law.h
    int day = 172, tier = 3; double seconds = 0;
    unsigned over = 0; float over_at[4] = {};            // the town from above (city::overhead)
    unsigned lamps = 0, lit = 0; float burn = 0;         // its lamps and the list of them by squares, how brightly they burn
    bool encoded = true;                                 // the picture holds encoded values, its light in alpha
};
bool open(Loader load, const std::wstring& folder, std::string& why);
void close();
bool there();                                            // it is on and ready: the town leaves its own falling snow and rain to it
bool wanted(const View& v);                              // is there anything in the air today
void paint(const View& v);                               // into the picture that is bound; leaves the state of the card as it was
extern bool rest;                                        // not here: within walls, at Home, in a film
extern bool on; extern float amount;                     // [weather] airborne = 0..2
extern int force[9];                                     // test: -1 as the day has it, or how much of each in hundredths
}}
