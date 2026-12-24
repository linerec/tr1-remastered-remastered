// Words spoken and keys to press, from whoever has them, to the one place that draws them (quest_ui.cpp).
//
// Whoever has something says it again every tick or frame; what is not said again for a third of a second is gone. One
// speaker at a time and one line of keys: the first of the list below that has something. Any thread.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace trmod {
namespace hud {

enum From { Machine, Emergency, Room, Radio, Froms };        // the first that speaks is heard; quest_ui's own talks go before them all
struct Said {
    std::wstring who, words;
    float done = 1;                               // how far it has been spoken, 0..1: long words are shown a piece at a time
    uint32_t ink = 0;                             // 0xRRGGBB, 0: the ordinary one
};
using Hints = std::vector<std::pair<std::wstring, std::wstring>>;      // key, what it does

void say(From from, const Said& s);               // empty words: nothing any more
void keys_for(From from, const Hints& h);
void note(const std::wstring& words, float age);  // a line at the top, for five seconds of its age
void tell(const std::wstring& words);              // to the player, once: what the mod itself has to say. Eight seconds at the top, by itself
void clock(const std::wstring& words, int medal);  // a job's time and distance, at the top; medal 0..3 when it is over, else -1
// Something to read fills the picture: a sheet she holds up, a letter, a near look at a thing. It keeps the picture from kReadTop down
// to kReadFoot (of 1080); words and keys share the strip under that, what lasts goes to the side, and notes wait until she has done.
// side: how much is free at its left, of a picture 1080 high; 0: nothing is. Said again every frame. Whoever draws a sheet takes its
// place from here, whoever moves the camera near leaves kNearUp and kNearOut: then nothing ever stands on what is to be read.
constexpr float kReadTop = 26, kReadFoot = 862;
constexpr float kNearUp = .15f, kNearOut = 1.15f;  // what was the middle goes up by so much of half the picture, and the picture shows so much more
void reading(float side);
void lasting(bool there);                         // quest_ui.cpp: a job's time or a watch is up; a sheet that leaves no room beside it leaves some above
// Her eyes are elsewhere than behind her back: at a telephone, a page, a table, a film. The minimap is away meanwhile. Said every frame.
void away();
inline bool is_away(uint64_t now_ms);              // in this file: the map is linked without the rest
// A film has the whole picture, with words of its own (film_words.h): nothing of the hud is drawn. Said every frame.
void film();
inline bool is_film(uint64_t now_ms);
struct Place { float x, y, w, h; };
Place sheet(int w, int h, float wide, float high);  // in dots of a picture of w x h; wide, high: its own measure. Says reading() as well
inline void corner_from(float y);                 // the minimap stands at the bottom left from this line of 1080 on (1080: it does not)

// A list she chooses from, at the right of the picture, so that she and what stands before her are seen.
struct Panel {
    struct Row { std::wstring text, value; bool off = false, turns = false; };   // off: not now; turns: < value >
    std::wstring title, side, under;              // side: at the end of the title's line, a sum or a page
    std::vector<Row> rows;
    int at = -1;                                  // the chosen one
    std::wstring foot;                            // about it, or what has just come of it
    Hints keys;
};
void panel(const Panel* p);                       // null: shut
// What the mouse has done on the list that is up, since its owner last asked (once a tick).
struct Hand {
    int row = -1;                                 // the pointer is on this one
    bool moved = false;                           // it has come there now
    int clicks = 0, backs = 0, notches = 0;       // left, right; the wheel, up positive
};
Hand hand();
void hand_on(const Hand& h);                      // quest_ui.cpp

struct Seen {
    Said said;
    std::wstring keys;                            // one line, as look::line reads it: "{use}  Answer it"
    std::wstring note;
    float note_age = 0;
    bool speaks = false;
    std::wstring clock;
    int medal = -1;
    Panel panel;
    bool has_panel = false;
    float corner = 1080;
    bool reads = false;                           // reading() is said
    float side = 0;
    uint64_t of = 0;                              // changes with any of it
};
Seen seen(uint64_t now_ms);
uint64_t clock_ms();                              // the time by which things go away: GetTickCount64
void still(uint64_t ms);                          // a test holds it there, so that a slow PC draws the same picture; 0: it goes on
bool speaking();                                  // somebody of the list above has words up

// "E" -> "{use}", "Esc" -> "{back}", an arrow -> its token: what the hints have always been called.
std::wstring token(const std::wstring& key);
std::wstring line_of(const Hints& h, bool pad, bool korean);
// Long words in pieces of at most two lines: which piece it is when so much of it has been spoken.
std::wstring piece(const std::vector<std::wstring>& rows, float done, int lines);

inline std::atomic<float>& corner() { static std::atomic<float> y{1080.f}; return y; }
inline void corner_from(float y) { corner().store(y, std::memory_order_relaxed); }
inline std::atomic<uint64_t>& away_ms() { static std::atomic<uint64_t> t{0}; return t; }
inline bool is_away(uint64_t now_ms) { const uint64_t t = away_ms().load(std::memory_order_relaxed); return t && now_ms < t + 330; }
inline std::atomic<uint64_t>& film_ms() { static std::atomic<uint64_t> t{0}; return t; }
inline bool is_film(uint64_t now_ms) { const uint64_t t = film_ms().load(std::memory_order_relaxed); return t && now_ms < t + 330; }

}  // namespace hud
}  // namespace trmod
