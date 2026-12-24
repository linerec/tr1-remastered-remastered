// What goes by itself in Kingsmere without a will of its own: boats on the swell, the big wheel, the trains
// (tables BOBS, TRAK, TRKP, STOK: laras_home/city/landmarks.py and tracks.py). City units, y up.
#pragma once
#include <vector>

#include "city_gl.h"

namespace trmod { namespace city {
struct Moves {
    double seconds = 0;                 // of the picture's clock; may stand still
    float hour = 13, rain = 0;
    float ex = 0, ez = 0;               // the camera
    float wind = .2f, lamps = 0;
};
void moves_draw(std::vector<Moving>& out, const Moves& m);     // render thread, before move()
bool moves_push(float& x, float y, float& z, float radius, Touch& t);       // control thread: out of the trains
// For the ear: the carriage of each train that is nearest to a point, metres a second (below 0: it leaves), seconds until it
// goes, or -1 on the way. 0 and 1 the trains, 2 the shunter on the docks. How many are out of the hill; -1: no railway.
struct TrainAt { int train; float p[3], speed, wait; };
// A round starts between the second train's arrival and departure. Keep its number even
// while the station is out of sight. Published together with the carriages under one lock.
struct TrainClock {
    static constexpr float period = 360, hold = 215;
    static constexpr float arrival[2] = {85, 205}, departure[2] = {230, 60};
    double phase = 0;
    int rounds = 0;
    static bool night(float hour) { return hour > .9f && hour < 5.2f; }
    void advance(double step, float hour) {                 // moves_draw bounds step to [0,1]
        const double before = phase;
        phase += step;
        if (night(hour) && before <= hold && phase > hold) phase = hold;
        if (phase >= period) { phase -= period; ++rounds; }
    }
    int count(int i) const { return rounds + int(phase > departure[i]); }
    float until(float point) const { return float(point - phase + (phase > point ? period : 0)); }
};
int moves_heard(const float near_[3], TrainAt out[3], TrainClock* clock = nullptr);
// A carriage of the two passenger trains, as the last picture had it: the one of that row, or (-1) the nearest to a point.
// ax az: the way it leaves; speed: metres a second that way, below 0 as it comes in; wait: seconds until it goes, -1 under way; away: metres from its side.
struct Carriage { int train = -1, row = -1; float p[3] = {}, ax = 0, az = 1, half = 0, speed = 0, wait = -1, away = 1e9f; };
bool moves_carriage(int row, const float near_[3], Carriage& out);          // false: none; that one is in the hill
struct CarPose;
int moves_round(float x, float y, float z, float reach, CarPose* out, int room);    // control thread: boats and carriages near there, as the last picture had them
bool moves_pose(int row, CarPose& out);
void moves_shut();
const char* moves_story();              // for tests: where the trains are
} }
