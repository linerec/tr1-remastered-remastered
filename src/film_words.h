// The words over a film in the game: a place and a year, what is said, and the key that leaves it. They look like everything else the mod
// writes (look.h). Nothing of the graphics card here: the pictures made here go to film_gl, film_play.cpp says when.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "quest_logic.h"

namespace trmod { namespace filmwords {

enum Part { Caption, Line, Hint, Parts };
struct Say {
    std::wstring caption, line;
    float caption_in = 1;                 // 0..1: how dense it is
    float said = -1;                      // so much of the line is spoken, for one of more than two rows; -1: its beginning
    float hint = 0, held = 0;             // Leave's two
    float bar = 0;                        // the black above and below, each as a part of the picture's height
    bool korean = false;
    bool thought = false;                 // the line is only in somebody's head: a third dimmer
};
struct Sheet {                            // in pixels of the window, the first row on top, colours multiplied by their alpha
    int x = 0, y = 0, w = 0, h = 0;       // w 0: nothing
    float density = 0;                    // to be drawn as dense as this
    unsigned serial = 0;                  // another one: the pixels have changed
    std::vector<uint32_t> bgra;
};
const Sheet* draw(const Say& s, int width, int height);      // Parts of them, good until the next call; one thread at a time

// Leaving a film: the same hold of the same key as in our scenes. A key that was down before does not count, and any key shows for a while
// which one it is and that it wants to be held.
class Leave {
public:
    static constexpr uint64_t kShown = 3000, kIn = 150, kOut = 400;
    void reset() { *this = Leave(); hold_.reset(true); }
    // may: the film runs and is in front. down: a key that leaves it. any: any key at all. True once: it has been held long enough.
    bool step(bool may, bool down, bool any, uint64_t now) {
        if (may && any && !was_) show(now);
        was_ = any;
        fresh_ = may && down && !down_;
        down_ = down;
        now_ = now;
        const bool out = hold_.step(may, down, now);
        if (hold_.active) show(now);
        return out;
    }
    bool pressed() const { return fresh_; }          // a key that leaves it, just now
    float held() const { return hold_.progress; }
    float hint() const {
        if (!shown_) return 0;
        const float in = float(now_ - from_) / float(kIn), late = now_ > shown_ + kShown ? float(now_ - shown_ - kShown) / float(kOut) : 0.f;
        const float k = (in < 1 ? in : 1.f) - late;
        return k < 0 ? 0 : k;
    }
private:
    void show(uint64_t now) { if (!shown_ || now > shown_ + kShown + kOut) from_ = now; shown_ = now; }
    quest::SkipHold hold_;
    bool down_ = true, fresh_ = false;
    bool was_ = true;
    uint64_t shown_ = 0, from_ = 0, now_ = 0;
};
bool leaving();                           // Space, Enter, Escape or what the pad has for them, with the game in front
bool touched();                           // any key a player would try

} }
