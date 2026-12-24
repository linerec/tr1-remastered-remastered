// Lara among people in the game: who is near her, what her body and theirs do about it (city_crowd.h), and how she bears
// herself meanwhile, for home_motion.inl. Control thread; [city] crowd in trr.ini: 0 the old way, 1 as it is meant, up to 1.5.
#pragma once
#include "city_crowd.h"

namespace trmod { namespace city {
float crowd_strength();
// After all that moves her in this step and before her picture for it is made: she is slowed, led aside, never through anybody.
// led: a story walks her to a mark; then nobody holds her up.
void crowd_lara(unsigned char* item, bool led = false);
void crowd_missed(unsigned char* item);     // once a step, later: does it if nobody has
bool crowd_she_was(float at[3]);            // city_game.cpp: level place at the beginning of this step; false: not on foot in the city
struct CrowdPose {
    bool on = false;
    crowd::Shape shape;                     // the hands' places in level units, y down
    float lag = 0;                          // frames her legs are behind the engine's: she goes slower than it thinks
    float gone = 0;                         // units she has gone sideways through a gap
};
struct Pressing { int kind=-1, age=0; bool held=false; };
const Pressing& crowd_guard();
void crowd_release();
void crowd_press(int kind, int age, bool held);
const CrowdPose& crowd_pose();
// How much higher the lens should be to look over the heads that stand between it and her; city units, y up. Half a metre at most.
float crowd_heads(const float eye[3], const float at_her[3]);
// crowd pair GAP AHEAD | back AHEAD [ASIDE] | child AHEAD | group AHEAD | throng N | off | say: people before her, for a test
// crowd meet AHEAD: true, and where to put her: so far before somebody on a footpath, facing him.
bool crowd_test(const char* line, int to[4]);
} }
