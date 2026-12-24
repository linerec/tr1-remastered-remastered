// What a film's picture has over the set itself: soft things (dust, fire, smoke, light in the air), moving models of our own, ropes, and at
// the end the film's own finish (exposure, colours, a shallow lens, the curtain). film_stage.h draws the set. Render thread.
#pragma once
#include <string>

#include "city_gl.h"
#include "film_stage.h"
#include "film_words.h"

namespace trmod { namespace filmgl {
bool open(city::Loader gl, std::string& why);
int ahead(city::Loader gl);                                       // as city::ahead
void close();
// Moving models of our own and ropes, by filmstage::draw: posed first, then into the shadow maps, then after the set and before the sky.
void pose_all(const filmstage::Scene& s);
void cast(const float* centre);
void solid(const filmstage::Scene& s, const city::View& v);
// Where a Spot is just now, metres of the set; false: nobody knows.
bool where(const filmstage::Scene& s, const films::Spot& at, float* metres);
bool muzzle(const filmstage::Scene& s, const films::Fx& f, float* tip, float* way);      // of `fx muzzle`: metres, and a way of length 1
bool stands_in(const filmstage::Scene& s, const std::string& part, films::Pose& out);       // "heli.sill": place and turn of a part of a model of ours
// The sky, behind all that is there. ahead: the hours a film will show, so that nobody waits for them. mist: the colour its distance takes (linear).
void sky_ahead(float hour, float cloud, float rain);
void sky_mist(const city::View& v, float* mist);
void sky(const city::View& v);
// Models that stand in the live level without a film: posed into the list of the next pass. at: level units; then cast() and solid_now()
// belong round the draw of whatever Backlot is current (its origin is asked).
struct Standing { std::string model, clip; float seconds = 0, yaw = 0, scale = 1; double at[3] = {}; };
size_t pose_standing(const Standing* list, size_t n);          // -> bit i: there was a model for the i-th
void solid_now(const city::View& v);
// The soft things alone, into the live picture: its depth is copied out of the framebuffer that is bound.
void soft(const filmstage::Scene& s, const city::View& v);
void all_the_time(bool yes);                                     // nobody waits for the pictures: the finest there is (film shoot, the viewer)
void keep_depth(int width, int height);                          // of the live picture, for its focus; while its framebuffer is bound
void regrade(const filmstage::Scene& s, int width, int height, float snow);  // the finished live picture in the shot's colours, and out of focus where it says
// After the sky: soft things, then the finish, into the framebuffer that is bound. depth: a copy of its depth (24 bits or 32), not attached.
void draw(const filmstage::Scene& s, const city::View& v, unsigned depth);
unsigned drawn(int& w, int& h);                                 // the picture in a set before the lens' work on it: a texture of half floats (filmview.cpp counts in it)
bool whole();                                                    // every program is there, those one can do without, too
double milliseconds();
void forget();                                                     // the models: they are read anew when they are wanted
// A whole picture of a film of sets into the window, bars above and below: set, models, sky, soft things, finish. now: the game's own air.
void picture(const filmstage::Scene& s, const filmstage::Moment* now, int width, int height);
constexpr float kShape = 2.37f;                                    // how wide a picture is by its height
// Over whatever is there: words (y: the middle, size: of a letter, both of the window's height) and a sheet of one colour from y0 to y1.
void letters(const std::wstring& text, float y, float size, bool serif, float much, int width, int height);
void veil(const float* rgb, float much, float y0, float y1, int width, int height);
void sheet(const filmwords::Sheet& s, int which, int width, int height);      // words of the game's own look (film_words.h); which: 0 .. filmwords::Parts - 1
} }
