// The shell of a film of our own: what the game's own film loop (0x73A60) does round its pictures. The pictures, their clock,
// their sound and their words are the film's. The game's own thread only.
//
//     film::Loop loop(due.live);
//     int w, h;
//     if (!loop.begin(w, h)) return false;             // the old film plays, if one is due
//     while (loop.picture() && !done) {
//         if (loop.pressed()) break;                   // skipped
//         ... draw into framebuffer 0 ...
//         loop.show();
//     }
//     return true;
//
// Behind it all is as the old films leave it: keys count only once they were let go, the music at the player's volume (and
// Home's track plays on, if Home is live), the whole window as framebuffer 0 with viewport and scissor, the vertical sync as the
// game had it, the tick's clock from now on. What else a film changes in OpenGL (program, vertex array, pictures, blending,
// depth) it puts back itself.
#pragma once
#include <cstdint>

namespace trmod { namespace film {
struct Loop {
    explicit Loop(bool live = false);      // live: Home is live (film::Due::live)
    ~Loop();
    Loop(const Loop&) = delete;
    Loop& operator=(const Loop&) = delete;

    bool begin(int& width, int& height);   // the window in points; the game's context is current on this thread. False: not now
    bool picture();                        // once before each picture: Steam, the test channel, the window's messages, the keys. False: the player closes the game, leave at once
    void size(int& width, int& height) const;     // it may change while a film runs
    bool held() const { return now_ != 0; }       // one of the old films' skip keys (enter, escape, the pad's two) is down; what was down at the start does not count until let go
    bool pressed() const { return (now_ & ~was_) != 0; }   // and has just gone down
    bool paused() const;                   // the window is minimised: there the game stands still (losing the focus alone does not stop it)
    void show();                           // the picture to the window, by the program's own way: the frame limit, the vertical sync, the hooks on it
private:
    bool live_, on_ = false;
    int track_ = 0;
    uint32_t block_ = ~0u, now_ = 0, was_ = 0;
};

// The test channel, "film watch NAME": NAME is an old film's (SNOW, or SNOW.FMV) or a place's (film_hook.h). At Home's next tick
// film::player() is asked for it although nothing is due.
bool watch(const char* name);
bool watching();                           // one is wanted
void watch_now();                          // stages.cpp, before a tick of Home
}}  // namespace trmod::film
