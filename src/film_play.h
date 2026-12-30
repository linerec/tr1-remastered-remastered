// Plays the films of the mod in the game (laras_home/films/*.film -> 1\trr_films). Two ways, by the film's sets:
//   `set home`: the live level is the set. The film runs over the game's own ticks and pictures: the eye is film_home's, Lara is the game's
//     own Lara on the film's marks (film_live.inl), house, country, town, hour, weather and season are what they are just now.
//   any other set: whole pictures of our own in a loop inside the call (film_loop.h), the game stands still meanwhile.
// STAGES' hook asks (film_hook.h), the menu's page "Films" may ask again (film_menu.h).
#pragma once
#include <string>

#include "film.h"
#include "film_hook.h"

namespace trmod { namespace city { struct View; } }

namespace trmod { namespace filmplay {
void open();                                                  // once, when the mod starts
bool ask(const film::Due& d);                                 // the hook: true, a film of ours was shown or has begun, or is left out on purpose
bool answers(const char* place);                              // would one of ours be shown there now (the quests ask before they say a word)
bool on();                                                    // a film runs: keys shut, nothing over the picture. Any thread
int expedition();                                             // the clothes of `outfit expedition`, their number
bool came_by_itself();                                        // the game's own thread: the hook began it, not the menu or a test
bool live();                                                  // and it is one in the live level
// The control thread's, while Home is live:
void tick();                                                  // once a tick, before the game moves: clock, sounds, words, the end
bool shot(films::Shot& out, float& ms);                       // what plays just now; any thread, a copy
bool cast(std::vector<films::Cast>& out);
bool ends(films::Mark& out);                                  // `then stand X Z YAW`: where she is when the film is over, watched or skipped
// Where somebody of the cast really stands just now, metres of the film: whoever puts him there tells it, the lens asks.
void stands(const std::string& who, const films::Pose& p);
films::Pose where(const films::Shot& s, const std::string& who, float ms);
float snow_at_most();                                         // `air game lies .05`: how deep the fresh snow may lie, metres; below 0: as it lies. Any thread
void without_her(bool yes);                                   // she is not in this picture of a live film: film_live.inl says it,
bool without_her();                                           // whoever draws her asks (facing.cpp, city_game.cpp). Any thread
int begun();                                                  // counts up with every live film that begins
bool watch_file(const char* name, int turn = -1);                            // from Home, at the next tick, though none is due: by its file's name
void by_itself(bool yes);                                     // tests: may a film begin that nobody asked for by its name?
void key_at(int at, int length);                              // tests: the key that leaves a film is held from so many ms into it, for so long; at < 0: never
void stop();                                                  // at once (another level, the title)
// Prints of the film's own people in the live level's snow: whoever walks tells them, the snow's map takes them (snow_tracks.inl).
struct Print { float x, z, yaw, along, across, deep = .9f; };  // level units, radians; half the sole's length and width; how deep, of the snow's own depth
void print(const Print& p);
bool take_print(Print& p);
// The picture's:
void house_drawn();                                           // the house's own things are in the picture, too (home_props_gl.inl): its depth, for the focus
void picture(const city::View& v);                            // our models, people and soft things into the live picture, behind the town's pass
void colours(int width, int height);                          // the finished picture of the live level in the shot's own colours; before overlay()
// The way out of a film: the colour it ended in stays over whatever the game shows, until the level is there, and lifts from that.
bool sheet();                                                 // it lies there; the thread that draws, before the pictures are swapped
void lift(int width, int height, bool level);                 // level: this picture is one of a level
void overlay(int width, int height);                          // curtain, bars and words over the finished picture of the live level
int ahead(void* (*gl)(const char*));                          // its programs, handed over at the title: how many are not done yet
std::string story();                                          // for the log
} }
