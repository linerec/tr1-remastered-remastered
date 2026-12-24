// What a film sounds like: the files of 1\trr_films\sounds (made by laras_home/films/), NAME.wav or NAME.ogg (packed by pack.py there; the WAV
// goes first), played by the names the script calls them.
//
// sounds.txt beside them says what a name is, one a line:  NAME [loop [shot]] [vol .8] [sfx 20 [22 ..]]
//   loop: it goes round (its file is made so that one cannot hear where); shot: but only in the shot that names it; vol: how loud it is when the script says 1;
//   sfx: not a file of ours but samples of the player's own game, by their numbers, one of them each time.
// A name without a line is played once, at 1. NAME.wav, or takes NAME_1.wav, NAME_2.wav ..: never the same twice running.
//
// Rules, so that a script need not say them: what happens once rings on over a cut. What goes round is a bed; its family is the word
// before the first _ (wind_high, wind_wall): a new one of the same family takes over in 300 ms, the same one simply goes on (with another
// gain it swells or sinks in 800 ms), gain 0 ends it. Gain 0 also cuts off something that is played once, in 60 ms.
// The name `silence` is no file: it cuts off everything at once, music too; a bed that is to be there afterwards is named again. One marked `shot` (a blowtorch, a swimmer) is gone with the cut unless the next shot names it too. A new piece of music takes over from the old one in 400 ms;
// gain 0 stops it dead. While somebody speaks all of it steps back.
//
// No game and no OpenGL in here. One thread (or several that take turns) calls all but render(), files are read on a thread of its own,
// render() is the audio thread's and never waits.
#pragma once
#include <cstdint>
#include <string>

namespace trmod { namespace filmsound {
void open(const wchar_t* folder, const wchar_t* sfx = nullptr);     // when the mod starts; sfx: the player's MAIN.SFX, for the names that ask for it
void close();
void ready(const std::string& name);                      // it may be wanted soon; it is unpacked and waits
// at: metres from the eye (right, up, ahead), or null: all round. False: nobody knows the name (said once in the log).
bool play(const std::string& name, float gain = 1, const float* at = nullptr, bool music = false);
// Once a frame while a film runs. volume, music: the game's two sliders, 0..1; words: how far somebody's speech is to be heard, 0..1.
void step(bool paused, float volume = 1, float music = 1, float words = 0);
void cut();                                               // another picture begins: call it before the plays of the new shot
void end(int ms = 400);                                   // over, or skipped: everything fades, then the files are given back
bool on();                                                // between the first step() and the end of end(): the game's own sound is to be silent
void render(int16_t* stereo, int frames);                 // 44100 Hz; adds the film, and turns what is in the buffer down while on()
std::string story();                                      // for the log and the test channel
bool settled();                                           // everything asked for is unpacked (tools and tests)
} }
