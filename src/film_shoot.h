// Shoots a film picture by picture: `film shoot NAME DIR 30 [TURN]` in the test channel. Every picture drawn is exactly 1/30 s (or 1/60 s)
// of the film further than the one before, however long the card and the disk take for it, and lies in DIR as 00000.jpg, 00001.jpg ...
// The sounds are not heard: when what is to be heard stands in DIR\cues.json, and laras_home/films/mix.py makes a film of both.
// A film in the live level: the engine asks a function of the program how many ticks are due and how far the picture lies between two of
// them (game_tr1.h, RVA_DRAW_PHASE); while a film is shot it is answered here. What lives by a clock of its own on another thread (the
// physics of the town's loose things) goes on by the real one.
#pragma once
#include <windows.h>

#include <string>

namespace trmod { namespace filmshoot {
bool ask(const std::string& folder, int fps);                  // the next film that begins is shot; 30 or 60 pictures a second. False: not such a folder
bool start(const std::string& film, bool live);                // filmplay, when a film begins: true, it is being shot
bool on();
bool wanted();                                                 // the next film that begins is to be shot
float step();                                                  // milliseconds of film from one picture to the next
void cue(const char* kind, const std::string& name, float ms, float gain, const float* at = nullptr, const std::string& words = "", int length = 0);
// `film way DIR`: what the player sees between a film's last picture and the level: one every 100 ms for eight seconds, each called by its
// milliseconds since then (00000.jpg, 00104.jpg ...). way_on(): the film is over. Not while a film is shot.
bool way(const std::string& folder);
void way_on(const std::string& film);
void swap(HDC dc);                                             // before the finished picture goes to the window: into the folder with it
void finish(float length_ms);                                  // the film is over: the last pictures are written, cues.json too
double seconds(double real);                                   // the clock of grass, water, clouds, smoke: the film's while it is shot, and no jump behind it
} }
