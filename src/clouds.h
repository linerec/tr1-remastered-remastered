// The clouds over Kingsmere and Lara's Home: bodies of air one could fly through, not a photograph. A field that drifts with the wind (where
// clouds stand, how tall they are, which of them rain), a layer between six hundred and three thousand metres walked through step by step, ribs
// of a middle height and feathers of ice above. Drawn into a picture of the whole sky, a strip each frame, so that they cost the same wherever
// one looks; the finish, the sea and the wet streets read that picture (clouds_read.h). And their shadows on the land from the same field.
// Metres, y up, from the town's corner; the sky's own directions have y down (sky_atmo.h).
#pragma once
#include <string>
namespace trmod { namespace clouds {
using Loader = void* (*)(const char*);
struct Air {
    float eye[3] = {};                       // over the sea
    float sun[3] = {0, -1, 0}, moon[3] = {0, -1, 0};                             // towards them, y down
    float low[4][3] = {}, high[4][3] = {};   // sunlight at 1.3 and at 8 km where the sun stands 1 degree lower, a third, a third higher, 1 higher
    float moonc[3] = {}, amb[3] = {}, land[3] = {}, deck[3] = {};                // moonlight; the sky's light; what the ground gives back; an overcast's colour
    float cover = .3f, dull = 0, rain = 0, storm = 0, snow = 0;                  // share of the sky, 0..1; how closed; what falls
    float shower = 0, feather = .5f, ribs = .3f;                                 // cells that rain elsewhere; the high clouds
    float wind = .2f, from[2] = {-.7f, -.7f};
    float haze = 1, fog = 0, lamps = 0, wet = 0;                                 // wet: how damp the ground is, and with it the air
    double seconds = 0;
    float hour = 12;
    int day = 0, tier = 3;
    unsigned lut = 0;                        // the air now (home_sky.inl): its lower half
};
bool open(Loader load, std::string& why);    // the noise is made by a worker: a second or two
void close();
void turn(const Air& air);                   // once a frame, before anybody reads; leaves the state of the card as it was
bool there();
void bind(unsigned program, bool with = true);  // its units and uniforms (clouds_read.h); a set has no clouds
void none();                                 // this picture has no sky of ours
float here();                                // what they leave of the sun where she is, 0..1
bool whole(const Air& air, int looks);       // all of it at once
float milliseconds();
constexpr int kUnitA = 102, kUnitB = 103, kUnitShade = 104, kUnitBeams = 110;
}}
