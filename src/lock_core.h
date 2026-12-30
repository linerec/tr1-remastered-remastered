// How the gates of the lock move, without the game. Metres and seconds; along: from the lock's middle towards the sea,
// across: from its middle line. A pair points to the dock when it is shut and lies along the walls when it is open.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace lock {
constexpr float kWall = 15, kPair = 30, kAngle = .314159f, kRight = 1.570796f;     // half the width, each pair's place, shut, open
constexpr float kReach = 15.772f;                                                // one leaf: kWall / cos(kAngle)
constexpr float kOpens = 9, kShuts = 19;                                         // seconds
enum Sound { None, Horn, Run, Boom };

inline float smooth(float t) { t = (std::max)(0.f, (std::min)(1.f, t)); return t * t * (3 - 2 * t); }
// The bet's nineteen seconds: slowly off the walls, steadily over the water, the last yard with the weight of the water behind it.
inline float closing(float t) { return 1 - powf((std::max)(0.f, (std::min)(1.f, t / kShuts)), 1.6f); }
inline float angle(float open) { return kAngle + open * (kRight - kAngle); }
inline float gap(float open) { return 2 * (kWall - cosf(angle(open)) * kReach); }            // of clear water between the two ends

struct Gates {
    float open[2] = {0, 0}, was[2] = {0, 0};      // sea pair, dock pair
    float clock = -1;                             // of the bet, -1: none
    float rest = 0;                               // seconds they still stay as they are
    float along = 1e6f, across = 0, speed = 0;    // where the boat is, and how fast she comes in
    bool aboard = false, through = false, won = false, missed = false, held = false, wanted = false;
    int force = 0;                                // a test's word: 1 open, -1 shut
    unsigned heard = 0;                           // bits of Sound this step

    bool within() const { return along < kPair - 1 && along > -230 && fabsf(across) < 60; }
    bool between(int pair) const {                // she lies in the sweep of a pair: it waits for her
        const float at = pair ? -kPair : kPair;
        return along < at + 7 && along > at - kReach - 5 && fabsf(across) < kWall + 1;
    }
    void boat(float l, float c, float v, bool on) {
        if (clock >= 0 && along > kPair && l <= kPair && fabsf(c) < kWall && clock < kShuts) through = won = true;
        along = l; across = c; speed = v; aboard = on;
    }
    bool bet() {
        if (clock >= 0 || open[0] < .98f) return false;
        clock = 0; through = won = false; heard |= 1u << Horn;
        return true;
    }
    void step(float dt) {
        for (int k = 0; k < 2; ++k) was[k] = open[k];
        if (clock >= 0) {
            clock += dt;
            // Nobody is crushed in the last yard: with a hull between them the gates stand against it until she is out of their way.
            const float to = closing(clock);
            held = between(0) && gap(to) < 3.1f;
            if (!held) open[0] = (std::max)((std::min)(open[0], to), open[0] - 2.2f * dt / kShuts);     // no faster than that after a wait
            if (open[0] <= 0) { heard |= 1u << Boom; clock = -1; rest = 7; missed = !won; }
            return;
        }
        if (rest > 0) { rest -= dt; return; }
        const float away = hypotf(along - kPair, across);
        const bool want = force ? force > 0 : aboard && (away < 480 || within());
        if (want != wanted) { wanted = want; heard |= 1u << Run; }
        for (int k = 0; k < 2; ++k) {
            const float d = want ? dt / kOpens : -dt / kShuts;
            if (!want && between(k)) continue;
            const float old = open[k];
            open[k] = (std::max)(0.f, (std::min)(1.f, open[k] + d));
            if (old > 0 && open[k] <= 0 && !k) heard |= 1u << Boom;
        }
    }
};
} }
