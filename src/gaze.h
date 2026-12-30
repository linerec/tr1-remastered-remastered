// The look has weight. Three things together, all of them only for the chase view:
//   * what the mouse asks for is given a little later and a little rounder than it was asked (Look), as if a head of some weight were turned.
//     Nothing is ever added, held back or corrected: the view ends exactly where the hand has put it;
//   * her own head turns first, her shoulders after it, and the lens comes after them (Neck);
//   * the lens stands close behind her shoulder, she a little left of the middle, and it comes after her as something with weight does (Trail).
// This header is the arithmetic, by itself, for test/gaze_test.cpp; gaze.cpp has the game's side of it, camera.cpp the lens.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace trmod { namespace gaze {
constexpr double kTurn = 65536, kTick = 1. / 30;
constexpr int kPitchMost = 0x2000;                   // the game's own limit, up and down

// A critically damped spring toward `to`, exact for any step: no overshoot, however long the step.
struct Spring {
    double x = 0, v = 0;
    double step(double to, double w, double dt) {
        const double e = x - to, b = v + w * e, k = std::exp(-w * dt);
        x = to + (e + b * dt) * k; v = (b - w * (e + b * dt)) * k; return x;
    }
    void put(double at) { x = at; v = 0; }
};
// How long the view is behind the hand, in seconds, for a weight 0 .. 1 of the setting; and how much of the hand's way it goes.
inline double behind(double weight) { return .11 * weight; }
inline double gain(double weight) { return 1 - .16 * weight; }

// One axis of the look. asked: what the hand has turned this tick; returns what the view turns this tick.
struct Look {
    double owed = 0, v = 0, rest = 0;                // still to come; how fast it comes; less than one unit of the game's angles
    int step(double asked, double weight, double dt = kTick) {
        if (weight < .01) { const double all = asked + owed + rest; owed = v = 0; const int whole = int(std::lround(all)); rest = all - whole; return whole; }
        owed += asked * gain(weight);
        const double w = 2 / behind(weight), b = w * owed - v, k = std::exp(-w * dt), left = (owed + b * dt) * k;
        const double moved = owed - left + rest; v = -(b - w * (owed + b * dt)) * k; owed = left;
        if (std::fabs(owed) < .5 && std::fabs(v) < 8) { const double all = moved + owed; owed = v = 0; const int whole = int(std::lround(all)); rest = all - whole; return whole; }
        const int whole = int(std::lround(moved)); rest = moved - whole; return whole;
    }
    void drop() { owed = v = rest = 0; }
};
inline double wrap(double a) { a = std::fmod(a, kTurn); return a >= kTurn / 2 ? a - kTurn : a < -kTurn / 2 ? a + kTurn : a; }
constexpr double deg(double d) { return d * kTurn / 360; }

// Her neck. yaw, pitch: where the look goes, against the way she faces (units of the game, pitch up = +). most: how far she turns in all.
// share: 0 lets go of it. What cannot be seen over a shoulder is not looked at: she turns back to the front, she never strains.
struct Neck {
    Spring yaw, pitch, hold; double side = 0;        // which shoulder it went over last
    int16_t out[4] = {};                             // head yaw, head pitch, torso yaw, torso pitch, as the game wants them (up = +)
    void step(double to_yaw, double to_pitch, double most, double share, double dt = kTick) {
        double y = wrap(to_yaw); const double far_ = std::fabs(y), f = std::clamp((deg(140) - far_) / deg(40), 0., 1.), front = f * f * (3 - 2 * f);
        hold.step(share * front, 9, dt);
        y = std::clamp(y, -most, most);
        const double was = yaw.x, fast = deg(430) * dt;
        yaw.step(y * front, 45, dt);
        if (std::fabs(yaw.x - was) > fast) { yaw.x = was + (yaw.x > was ? fast : -fast); yaw.v = (yaw.x > was ? fast : -fast) / dt; }
        pitch.step(std::clamp(to_pitch, -deg(34), deg(30)) * front, 45, dt);
        const double k = std::clamp(hold.x, 0., 1.), turn = yaw.x * k, nod = pitch.x * k, body = turn * .24;
        out[0] = int16_t(std::lround(turn - body)); out[1] = int16_t(std::lround(nod * .82)); out[2] = int16_t(std::lround(body)); out[3] = int16_t(std::lround(nod * .12));
    }
    void drop() { *this = Neck(); }
};

// Where the lens holds on to her: a point that comes after her, never farther behind than `most` (units).
struct Trail {
    Spring x, y, z; bool on = false;
    void step(const double at[3], double lag, double most, double dt, double out[3]) {
        if (!on || std::fabs(at[0] - x.x) + std::fabs(at[2] - z.x) > 700 || std::fabs(at[1] - y.x) > 500 || lag < .004) { x.put(at[0]); y.put(at[1]); z.put(at[2]); on = true; }
        else {
            const double w = 2 / lag; x.step(at[0], w, dt); y.step(at[1], w * 1.35, dt); z.step(at[2], w, dt);
            const double dx = x.x - at[0], dy = y.x - at[1], dz = z.x - at[2], l = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (l > most) { const double k = most / l; x.x = at[0] + dx * k; y.x = at[1] + dy * k; z.x = at[2] + dz * k; }
        }
        out[0] = x.x; out[1] = y.x; out[2] = z.x;
    }
};

// ---- the settings, [camera] of trr.ini and the page "Controls and view"
inline std::atomic<bool> close_{true}, head_{true};
inline std::atomic<float> sight{-.1f};               // how high the drawn view looks, radians, up +
inline float turned[4] = {}; inline bool turns = false;       // what her neck does this tick, for the pose (gaze_pose.h): head yaw, head pitch, chest yaw, chest pitch, radians
inline std::atomic<float> farther{1};               // the town says: on a wall or a line she needs to see her way
inline std::atomic<int> near_{720}, place_{41}, weight_{50};   // units behind her; hundredths across the picture; 0 .. 100

// ---- the game's side (gaze.cpp)
void init();                                         // reads trr.ini
void save();
void poll(void* block, int16_t yaw, int16_t pitch);  // after the game's input poll: what its look was before it
void hand(int yaw, int pitch, int ticks);              // a test: the mouse turns so much a tick, for so many ticks
void rest();                                         // whoever holds the view drops what is owed
void after();                                        // her neck, once a tick, after everything else of the control
double wanted();                                     // where the hand points already, against the drawn view (units)
} }
