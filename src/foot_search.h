// Where can she get to on her own feet? Steps, drops, leaps, pulling herself up, swimming, as the game does them in Kingsmere
// (city_game.cpp walk() and her_floor(), city_world.cpp), over city_physics.h. tools/stuck.cpp goes over the whole town with
// it; the game asks it about the place where she stands: is she shut in, and where is the nearest street?
// City units, y up. Nothing here moves or pushes anything.
#pragma once
#include "tide_bay.h" // JOY tide
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "city_physics.h"

namespace trmod { namespace foot {
constexpr float kWaterY = -2560, kStepUp = 384, kProp = 110.75f, kLeap = 170, kTall = 760, kVault = 1900, kOut = 500, kDeadly = 5000;
struct Spot { float x = 0, y = 0, z = 0; bool swims = false; };

inline float floor_of(float x, float feet, float z, float climb) {
    float y = cityphys::ground(x, feet + 762, z);
    const cityphys::Under u = cityphys::over(x, feet, z, climb, 40, nullptr, 0);
    if (u.kind != cityphys::NOTHING && u.y > y) y = u.y;
    return y;
}
// Off an edge: down by and by, as she falls, so that a roof half way is met.
inline float below(float x, float feet, float z) {
    float y = feet, f = floor_of(x, y, z, kProp);
    while (f < y - 600) {
        y -= 500;
        const float g = floor_of(x, y, z, kProp);
        if (g > f) f = g;
        if (y < tide::sea(x,z) - 3000) break;
    }
    return f;
}
inline bool wet(float x, float z, float feet) { return cityphys::ground(x, feet + 100, z) < tide::sea(x,z) - tide::wade; }
inline cityphys::Walk step_(const float* p, float dx, float dz, float climb, float tall) {
    cityphys::Walk w;
    w.from[0] = p[0]; w.from[1] = w.to[1] = p[1]; w.from[2] = p[2];
    w.to[0] = p[0] + dx; w.to[2] = p[2] + dz;
    w.radius = 105; w.climb = climb; w.height = tall; w.who = -1;
    return w;
}
inline void way_of(int d, float& dx, float& dz) { dx = std::sin(d * .7853982f); dz = std::cos(d * .7853982f); }
// So far in one of eight directions. how: w walked, f dropped, v pulled herself up, s into the water, o out of it.
inline bool go(const Spot& a, int d, float cell, Spot& to, char& how) {
    float dx, dz;
    way_of(d, dx, dz);
    const float far_ = cell * (d & 1 ? 1.4143f : 1.f);
    const int steps = int(std::ceil(far_ / 110));
    const float len = far_ / float(steps);
    float p[3] = {a.x, a.y, a.z};
    bool swims = a.swims;
    how = 'w';
    for (int s = 0; s < steps; ++s) {
        cityphys::Walk w = step_(p, dx * len, dz * len, swims ? 0.f : kProp, swims ? 260.f : kTall);
        if (swims) w.from[1] = w.to[1] = tide::sea(p[0],p[2]) - 130;
        const cityphys::Stand t = cityphys::slide(w);
        const float nx = t.pos[0], nz = t.pos[2];
        if (t.stuck || std::hypot(nx - p[0], nz - p[2]) < len * .25f) return false;
        if (swims) {
            p[1]=tide::sea(nx,nz);
            const float f = cityphys::ground(nx, p[1] + 762, nz);
            p[0] = nx; p[2] = nz;
            if (f <= p[1] - tide::wade) continue;
            if (f > p[1] + kOut) return false;           // a quay: too high from the water
            p[1] = f; swims = false; how = 'o';
            break;
        }
        const float f = below(nx, p[1], nz);
        if (f > p[1] + kStepUp) {                           // a wall of ground; a ledge she can pull herself up to?
            if (f > p[1] + kVault || f < p[1] + 500) return false;
            cityphys::Walk v = step_(p, dx * 220, dz * 220, kProp, kTall);
            v.from[1] = v.to[1] = f;
            const cityphys::Stand u = cityphys::slide(v);
            if (u.stuck || u.done <= .9f || u.over < f + kTall) return false;
            p[0] = u.pos[0]; p[1] = floor_of(u.pos[0], f, u.pos[2], kProp); p[2] = u.pos[2]; how = 'v';
            break;
        }
        if (wet(nx, nz, p[1])) { p[0] = nx; p[1] = tide::sea(nx,nz); p[2] = nz; swims = true; how = 's'; break; }
        if (p[1] - f > kDeadly) return false;
        if (p[1] - f > kStepUp) how = 'f';
        p[0] = nx; p[1] = f; p[2] = nz;
    }
    if (std::hypot(p[0] - a.x, p[2] - a.z) <= 40) return false;
    to = {p[0], p[1], p[2], swims};
    return true;
}
// A running leap that way.
inline bool leap(const Spot& a, int d, Spot& to) {
    if (a.swims) return false;
    float dx, dz, q[3] = {a.x, a.y, a.z}, vy = 100;
    way_of(d, dx, dz);
    for (int s = 0; s < 90; ++s) {
        const float was = q[1];
        q[1] += vy;
        vy -= vy > -128 ? 6.f : 1.f;
        const cityphys::Stand t = cityphys::slide(step_(q, dx * 50, dz * 50, kLeap, kTall));
        if (!t.stuck) { q[0] = t.pos[0]; q[2] = t.pos[2]; }
        if (t.over < q[1] + kTall) { q[1] = (std::max)((std::min)(was, q[1]), t.over - kTall - 4); vy = (std::min)(vy, -1.f); }
        if (t.on > q[1] && vy <= 0) q[1] = t.on;
        if (vy > 0) continue;
        const float sea=tide::sea(q[0],q[2]);
        if (q[1] <= sea && wet(q[0], q[2], sea)) { to = {q[0], sea, q[2], true}; return true; }
        const float f = floor_of(q[0], (std::max)(q[1], was - 200), q[2], kLeap);
        if (q[1] > f) continue;
        if (a.y - f > kDeadly || f > was + kLeap + 200) return false;
        to = {q[0], f, q[2], false};
        return true;
    }
    return false;
}

// Is she shut in? A few places a tick; free as soon as `enough` have been reached, for then it is no yard any more.
class Search {
public:
    enum Verdict { Looking, Free, ShutIn };
    void begin(const Spot& at, int enough = 1500, float cell = 512) {
        spot_.clear(); here_.clear();
        next_ = 0; dir_ = 0; enough_ = enough; cell_ = cell;
        verdict_ = Looking;
        visit(at);
    }
    Verdict step(int directions) {
        for (int k = 0; k < directions && verdict_ == Looking; ++k) {
            if (next_ >= spot_.size()) { verdict_ = ShutIn; break; }
            const Spot a = spot_[next_];
            Spot to;
            char how;
            const bool went = go(a, dir_, cell_, to, how);
            if (went) visit(to);
            if ((!went || how != 'w') && leap(a, dir_, to)) visit(to);
            if (++dir_ == 8) { dir_ = 0; ++next_; }
            if (int(spot_.size()) >= enough_) verdict_ = Free;
        }
        return verdict_;
    }
    Verdict verdict() const { return verdict_; }
    size_t places() const { return spot_.size(); }
    // Did it come within so far of a place? Of an exit that would lead back into the same yard.
    bool knows(float x, float z, float near_) const {
        for (const Spot& s : spot_) if (std::hypot(s.x - x, s.z - z) < near_) return true;
        return false;
    }
private:
    void visit(const Spot& s) {
        auto& here = here_[uint64_t(uint32_t(int(s.x / cell_))) << 32 | uint32_t(int(s.z / cell_))];
        for (int k : here) if (spot_[size_t(k)].swims == s.swims && std::fabs(spot_[size_t(k)].y - s.y) < 200) return;
        here.push_back(int(spot_.size()));
        spot_.push_back(s);
    }
    std::vector<Spot> spot_;
    std::unordered_map<uint64_t, std::vector<int>> here_;
    size_t next_ = 0;
    int dir_ = 0, enough_ = 1500;
    float cell_ = 512;
    Verdict verdict_ = Looking;
};
} }
