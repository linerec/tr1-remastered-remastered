// The sea from within: what its water leaves of the light, the beams the waves throw down, their net of light on the bed and on whoever swims
// there, what drifts in it, and the clouds of air under a breaking wave. Laid over the finished picture while the lens is under the surface.
// How that surface looks from beneath: home_ocean_glsl.h (uLens).
#pragma once
#include "airborne.h"
namespace trmod { namespace murk {
struct Lens {
    bool in = false;                                     // the lens is under the sea
    float under = -9, level = 0;                         // how far (metres), and where the surface stands over it (over the built sea)
    float share = 0;                                     // how much of all this belongs here (1; 0 where a place under the sea has its own light)
};
extern Lens lens;                                        // for the picture that is being drawn (city_pass.inl)
extern bool on;                                          // [weather] under
// The water over the lens and round it as it is really drawn (metres over the built sea), at a place in the town a picture or two ago.
struct Felt { float x = 0, z = 0, here = 0, crest = 0; int age = 1000; bool good(float ax, float az) const { const float a = ax - x, b = az - z; return age < 12 && a * a + b * b < 6.f; } };      // metres
extern Felt felt;
void feel(airborne::Loader load, float x, float z);      // before the sea is drawn
void fed();                                              // after it
void brew();                                             // the nets of light are worked out on a thread of their own
bool open(airborne::Loader load, std::string& why);
void close();
void words(const std::string& folder, bool to);          // a test: its shader written out, or read again
inline bool near_() { return on && lens.in && lens.share > .004f; }
// into the picture that is bound, which is `picture` as well. storm: 0..1; spark: the sea sparkle; her: where she is (metres in the town, over the
// built sea) and how fast she moves (m/s); surf: how the shore's fields lie (corner, share)
void paint(const airborne::View& v, unsigned picture, float storm, float spark, const float her[4], const float surf[2]);
}}
