// The stage of the films: a set (laras_home/films/setkit.py) in Kingsmere's renderer, the air of a shot, people and things on their marks,
// and the soft things (film_gl.h) over it. The DLL and tools/filmview.cpp both draw with it. Knows nothing of the game. Render thread,
// but for what is said to be for any.
#pragma once
#include <string>
#include <vector>

#include "city_gl.h"
#include "film.h"

namespace trmod { namespace filmstage {
constexpr float kMetre = 434.f, kHalf = 262144.f;                  // units a metre; the set's middle in its file
std::wstring folder();                                            // the same again
void game(const wchar_t* folder);                                 // the player's own game: the folder that holds 1, 2 and 3
std::wstring game();
void lara_wears(const std::string& outfit);                       // the name of her model, OUTFIT_TR1_CLASSIC ...; any thread
std::string lara_wears();
void lara_expedition(const std::string& outfit);                  // `outfit expedition`: what she wears in the levels
std::string lara_expedition();
void root(const wchar_t* folder);                                 // where sets\ and models\ lie
bool mark(const std::string& set, const std::string& name, float* xyzyaw);        // any thread, reads the disk the first time
float ground(const std::string& set, float x, float z);          // metres; any thread
bool open(const std::string& set, city::Loader gl, std::string& why);             // the set's file on the card; the one before is given back
const std::string& current();
void close();
int ahead(city::Loader gl);                                       // the programs a set has of its own, as city::ahead
// Where the set's middle lies in the level: units, y down.
void place(double x, double y, double z);
using Loud = const uint8_t* (*)(const char* who, const char* words, int* steps);        // how loud a line is, for lips (film_face.h)
void voices(Loud f);
Loud voices();
void motions(const std::string& film);                            // whose NAME.ppl is lent to the people from the next picture on
void quality(int tier);                                           // the player's setting, 0 low .. 3 ultra; never without shadows
int quality();
int slot();                                                       // of the Backlot: where the set that is open lies
const float* base();                                              // where 0 0 0 of the film lies in the renderer's own units (y up)
// In the live level a mark without a height stands on the level's floor: whoever knows it is asked. Pose: where somebody really stands.
using Standing = bool (*)(const films::Shot& s, const std::string& who, float ms, films::Pose& out);
void standing(Standing f);
bool at_home(const films::Shot& s);                               // `set home`
void to_level(const float* metres, float* level);
// The air of a shot into a view whose rows, projection and size are there. moment: what the game's own air is just now, for `air game`.
struct Moment { float v[films::Air::Values]; bool told = false; float mist[3] = {}; };       // told: only the colour of the distance (linear) is known, or that as well
void air(const films::Shot& s, const Moment* now, double seconds, city::View& v);
// The picture: rows and projection are the caller's (the game's camera, or look_from below).
struct Scene { const films::Shot* shot = nullptr; const std::vector<films::Cast>* cast = nullptr; float ms = 0; double seconds = 0; const films::Shot* next = nullptr; };
void draw(const Scene& s, const city::View& v);
// What a film puts into the live level, into the framebuffer that is bound: models, people, ropes, lamps' light on them, soft things.
void draw_live(const Scene& s, const city::View& v, city::Loader gl);
films::Pose pose(const Scene& s, const std::string& who);        // metres, with the ground under it
films::View camera(const Scene& s);
// Rows and projection of a camera of our own, as the game would have them. fov: of lens 1, degrees from below to above.
void look_from(const films::View& c, int width, int height, city::View& v, float fov = 64.f);
double milliseconds();
} }
