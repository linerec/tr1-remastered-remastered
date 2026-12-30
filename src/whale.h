// The great whale of the sea sparkle: on one of the strong nights, for whoever stands in the sea and looks out. A light glides by under the water,
// the whole bay goes dark, and then it leaps. (GLOW.md; the body: laras_home/city/whale.py, trr_city/whale.bin)
// Everything is a function of the seconds since it began: the way of the body lies ready in a table, and drops, sheets and mist work out by
// themselves where they are.
#pragma once
#include <string>

namespace trmod::whale {
using Loader = void* (*)(const char*);
bool open(Loader load, const std::wstring& file, std::string& why);
void close();
// Once a picture. x, z: she, metres in the town; level: the still sea (metres over the built low water's zero at -5.9 m); invited: the night is strong,
// she stands in the sea and looks out over it. Once a night.
void step(double now, int evening, float x, float z, float level, bool invited);
bool on();
double at();                                              // seconds since it began, or -1, safe on the audio thread
bool waiting();                                           // JOY voice: a strong evening still to come, or armed
void arm();                                               // the cheat row: tonight it comes again, as soon as she looks out
void ask(double from, bool hold);                         // a test or the cheat row: now, from that second; and stay there
constexpr int kFacts = 8;
void facts(float (&to)[kFacts][4]);                       // for the sea's shaders (uWhale)
// Its light on what stands near, laid over the picture before the water is drawn.
void light(const float* rows, const float* back, const double corner[3], const float haze[4], unsigned deep, unsigned seen, bool encode);
void body(const float* rows, const float* proj, const double corner[3], const float haze[4], bool encode);                                    // with the world, after the water
// what flies and the light in the air: over the finished picture `into` of w by h, whose depth is `deep`
void air(const float* rows, const float* proj, const float* back, const double corner[3], const float haze[4], unsigned into, int w, int h, unsigned deep, bool encode);
float hush();                                             // how much of the bay's own sparkle there is meanwhile
void words(const std::string& folder, bool out);          // a test: its shaders written out, or read again
}
