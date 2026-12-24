// The machines of Kingsmere in play: telephone boxes, the lodging on Bankside (telephone, answerphone, television,
// recorder), Purbright's window, the pager on her belt, and the radio in the street. Worked by hand: the camera goes
// close, her hand goes where the mouse or the pad's stick leads it, keys press keys. exchange.h, citytape.h and
// teletext.h think, machine_show.h draws, machine_synth.h sounds; this joins them to the game.
#pragma once
#include <string>
#include "city_gl.h"
#include "machine_hooks.h"

struct HDC__;
namespace trmod { namespace machines {
void tick();                                               // control thread, after her own tick and the city's walls
int purse();                                               // what she has on her, in pence; -1: nobody knows yet
bool pay(int pence);                                       // out of her purse, the biggest coins that fit first; false: she has not got it, and keeps what she has
bool busy();                                               // she is at a machine: other prompts stay away
// What the stories of the quests have to do with the telephones: kStory of exchange.h.
void phone(const char* word, bool on);                     // a call is wanted, or has been taken note of
bool told(const char* word);                               // it has been had
int station();                                             // what the radio in her car is tuned to: 0 off, 1 Radio Kingsmere, 2 Undertow
bool holds_clock();    // called once a tick: true, the town's clock waits (at a machine it goes at a watch's pace)
// Saves of Lara's Home (home_archive.h) take the machines' state along in a file beside their own.
void keep_beside(const std::wstring& folder, unsigned long long save);
void recall_from(const std::wstring& folder, unsigned long long save);

bool open(city::Loader gl, std::string& why);                                // render thread, when the city has opened
void close();
void draw(const city::View& v);                            // right after city::draw
void overlay(HDC__* dc);                                    // before the picture goes to the screen
} }
