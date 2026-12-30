// Of the stories of Kingsmere what can be reckoned without the game: somebody who walks with Lara or shows her the way, how
// hard a car is driven, who is seen, and how long a line stays. No game in here; quest_people.inl binds it, test/quest_test.cpp
// tries it. Level coordinates, y down, 434 units to a metre, yaw 0 along +z and pi/2 along +x.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include "city_data.h"

namespace trmod { namespace errand {
constexpr float kMetre = 434.f, kTick = 1 / 30.f;
struct P3 { float x = 0, y = 0, z = 0; };
inline float flat(const P3& a, const P3& b) { return std::hypot(a.x - b.x, a.z - b.z) / kMetre; }      // metres
inline float toward(const P3& a, const P3& b) { return std::atan2(b.x - a.x, b.z - a.z); }
inline float turned(float yaw, float want, float most) {
    const float d = std::remainder(want - yaw, 6.2831853f);
    return yaw + (std::max)(-most, (std::min)(most, d));
}

// Where she has walked. Whoever goes with her steps where she has stepped, so he needs no map: only what she climbed or
// jumped he cannot follow, and that is remembered as a break.
class Trail {
public:
    void clear() { node_.clear(); }
    void add(const P3& p) {
        if (node_.empty()) { node_.push_back({p, 0.f, false}); return; }
        const Node& last = node_.back();
        const float d = flat(last.p, p), up = std::fabs(last.p.y - p.y) / kMetre;
        const bool broken = d > 2.f || up > .62f + d * .9f;
        if (d < .25f && !broken) return;
        node_.push_back({p, last.s + (broken ? 0.f : d), broken});
        if (node_.size() > kMost) node_.erase(node_.begin(), node_.begin() + kMost / 4);
    }
    bool empty() const { return node_.empty(); }
    float from() const { return node_.empty() ? 0.f : node_.front().s; }
    float length() const { return node_.empty() ? 0.f : node_.back().s; }
    // The place s metres along the way. At a break there are two of the same s: before it, or after.
    P3 at(float s, bool before = false) const {
        if (node_.empty()) return {};
        size_t i = node_.size() - 1;
        while (i > 0 && (node_[i].s > s || (before && node_[i].broken && node_[i].s >= s))) --i;
        if (i + 1 >= node_.size() || node_[i + 1].broken || node_[i + 1].s <= node_[i].s) return node_[i].p;
        const Node &a = node_[i], &b = node_[i + 1];
        const float u = (std::min)(1.f, (std::max)(0.f, (s - a.s) / (b.s - a.s)));
        return {a.p.x + (b.p.x - a.p.x) * u, a.p.y + (b.p.y - a.p.y) * u, a.p.z + (b.p.z - a.p.z) * u};
    }
    // Where on it somebody is who stands no further off than so many metres; the latest such place, -1 nowhere.
    float nearest(const P3& p, float metres) const {
        for (size_t i = node_.size(); i-- > 0;) if (flat(node_[i].p, p) < metres && std::fabs(node_[i].p.y - p.y) < kMetre) return node_[i].s;
        return -1;
    }
    // How far one gets from s on before there is a break; kFar: none.
    static constexpr float kFar = 1e9f;
    float stop(float s) const {
        for (const Node& n : node_) if (n.broken && n.s >= s) return n.s;
        return kFar;
    }
private:
    static constexpr size_t kMost = 1200;               // three hundred metres of it
    struct Node { P3 p; float s; bool broken; };
    std::vector<Node> node_;
};

struct Pace { float walk = 1.25f, hurry = 1.9f, run = 0; };        // metres a second; 0: he does not
enum class Gait { Stands, Walks, Hurries, Runs };
struct Mover {
    P3 p;
    float yaw = 0, walked = 0;                          // radians; metres since he was put there
    Gait gait = Gait::Stands;
    void go(const P3& to, float want, const Pace&) { walked += flat(p, to); p = to; yaw = turned(yaw, want, .16f); }
    float speed(const Pace& a) const { return gait == Gait::Runs ? a.run : gait == Gait::Hurries ? a.hurry : gait == Gait::Walks ? a.walk : 0.f; }
};

// Behind her, as one goes with a friend: he walks when she walks, stops a step short of her, hurries when he has fallen behind.
class Companion : public Mover {
public:
    float gap = 1.5f;                                   // metres behind her; the second one of two has more
    bool joined = false, stuck = false;                 // joined: he is on her way; stuck: she climbed, and he cannot
    void put(const P3& at, float turn) { p = at; yaw = turn; joined = stuck = false; gait = Gait::Stands; walked = 0; }
    void behind(const Trail& t, float turn) { s_ = (std::max)(t.from(), t.length() - gap); p = t.at(s_); yaw = turn; joined = true; stuck = false; off_[0] = off_[1] = 0; gait = Gait::Stands; }
    void at(const Trail& t, float s, float turn) { s_ = s; p = t.at(s); yaw = turn; joined = true; stuck = false; off_[0] = off_[1] = 0; gait = Gait::Stands; }
    void step(const Trail& t, const P3& her, const Pace& pace) {
        stuck = false;
        const float goal = (std::max)(t.from(), t.length() - gap);
        if (!joined) {                                  // across to where she has walked, straight on
            const P3 to = t.at(goal);
            const float d = flat(p, to);
            if (t.empty() || flat(p, her) < gap + .3f) { stand(her); return; }
            const float here = t.nearest(p, .45f);
            if (here >= 0) {
                joined = true; s_ = (std::min)(here, goal);
                const P3 on = t.at(s_);
                off_[0] = p.x - on.x; off_[1] = p.z - on.z;
                return;
            }
            gait = d > 5 && pace.hurry > 0 ? Gait::Hurries : Gait::Walks;
            const float u = (std::min)(1.f, speed(pace) * kTick / d);
            go({p.x + (to.x - p.x) * u, p.y + (to.y - p.y) * u, p.z + (to.z - p.z) * u}, toward(p, to), pace);
            return;
        }
        s_ = (std::max)(s_, t.from());
        const float left = goal - s_;
        if (left < (gait == Gait::Stands ? .8f : .04f)) { stand(her); return; }
        const Gait want = left > 9 && pace.run > 0 ? Gait::Runs : left > 3.2f && pace.hurry > 0 ? Gait::Hurries : Gait::Walks;
        if (want > gait || left < (gait == Gait::Runs ? 4.f : 1.5f) || gait == Gait::Stands) gait = want;
        const float end = t.stop(s_), next = (std::min)(s_ + (std::min)(speed(pace) * kTick, left), end);
        if (next <= s_ + 1e-5f) { stuck = true; stand(her); return; }
        P3 to = t.at(next, true), look = t.at((std::min)(next + .5f, end), true);
        for (float& o : off_) o *= .94f;                // from beside her way onto it
        to.x += off_[0]; to.z += off_[1]; look.x += off_[0]; look.z += off_[1];
        const float turn = flat(to, look) > .05f ? toward(to, look) : toward(p, to);
        s_ = next;
        go(to, turn, pace);
    }
    float behind_by(const Trail& t) const { return joined ? t.length() - s_ : 0.f; }
private:
    void stand(const P3& her) { gait = Gait::Stands; yaw = turned(yaw, toward(p, her), .06f); }
    float s_ = 0, off_[2] = {};
};

// Ahead of her along points somebody has chosen; he waits when she falls behind, and is there when both are.
class Guide : public Mover {
public:
    size_t next = 0;
    bool there = false, waiting = false;
    int paused = 0;
    void put(const P3& at, float turn) { p = at; yaw = turn; next = 0; paused = 0; there = waiting = false; gait = Gait::Stands; walked = 0; }
    // way: x z .. in units; waits: metres. The height is the game's business.
    void step(const std::vector<double>& way, const P3& her, float waits, const Pace& pace,
              bool hurry = false, int pause = 0, float facing = 0) {
        const float d = flat(p, her);
        if (next * 2 + 1 >= way.size()) {
            gait = Gait::Stands;
            if (pause) {
                yaw = turned(yaw, facing, .08f);
                if (paused < pause) ++paused;
                there = paused >= pause && (!waits || d < waits);
            } else if (!waits) there = true;
            else {
                yaw = turned(yaw, toward(p, her), .08f);
                there = there || d < (std::min)(waits, 5.f);
            }
            return;
        }
        waiting = waits > 0 && d > waits * (waiting ? .55f : 1.f);
        if (waiting) { gait = Gait::Stands; yaw = turned(yaw, toward(p, her), .08f); return; }
        const P3 to = {float(way[next * 2]), p.y, float(way[next * 2 + 1])};
        const float left = flat(p, to);
        if (left < .12f) { ++next; return; }
        gait = hurry && pace.hurry > pace.walk ? Gait::Hurries : Gait::Walks;
        const float u = (std::min)(1.f, speed(pace) * kTick / left);
        go({p.x + (to.x - p.x) * u, p.y, p.z + (to.z - p.z) * u}, toward(p, to), pace);
    }
};

// Counts what would break something that lies beside her: the car against a wall, a kerb taken at speed, a fall of her own.
// Speeds in metres a second. Braking hard is about .3 a tick and does no harm.
class Knocks {
public:
    int count = 0;
    float hardest = 0;
    void clear() { *this = Knocks(); }
    bool step(float vx, float vy, float vz, bool rides) {
        const bool same = known_ && rides == rides_;
        const float hit = same ? std::sqrt((vx - x_) * (vx - x_) + (vz - z_) * (vz - z_) + (vy - y_) * (vy - y_) * .45f) : 0.f;
        x_ = vx; y_ = vy; z_ = vz; rides_ = rides; known_ = true;
        rest_ -= kTick;
        if (rest_ > 0 || hit < (rides ? 1.9f : 4.6f)) return false;
        rest_ = .9f;
        hardest = (std::max)(hardest, hit);
        ++count;
        return true;
    }
private:
    float x_ = 0, y_ = 0, z_ = 0, rest_ = 0;
    bool rides_ = false, known_ = false;
};

// Chest and LAMP are both in city units (y up). Use the strongest pool, narrowing its fringe
// for recognition. At noon everybody gets full range. lamps is the calendar's dusk blend.
inline float sight_scale(const P3& chest, const city::Lamp* list, size_t count, float lamps, bool window, bool shade) {
    if (lamps <= 0) return 1;
    float light = window ? 1.f : 0.f;
    for (size_t i = 0; i < count && light < 1 && !shade; ++i) {
        const auto& l = list[i];
        if (l.reach <= 0 || !l.power) continue;
        const float x = l.x - chest.x, z = l.z - chest.z, y = l.y - chest.y;
        const float k = 1 - (x*x + y*y + z*z) / (l.reach*l.reach);
        if (k > 0) light = (std::max)(light, k*k*k*k * std::fabs(l.power));
    }
    const float night = shade ? .24f : .36f + .64f * (std::min)(1.f, light);
    return 1 - (std::min)(1.f, lamps) * (1 - night);
}

// A shop window adds a narrow cone straight behind him. Walls are still the caller's business.
inline bool in_view(const P3& eye, float yaw, const P3& her, float metres, bool glass = false) {
    const float d = flat(eye, her);
    if (std::fabs(eye.y - her.y) > 3.2f * kMetre) return false;
    const float off = std::fabs(std::remainder(toward(eye, her) - yaw, 6.2831853f));
    return d < 1.6f || (d < metres && (off < 1.05f || (glass && off > 2.86f)));
}

// How long somebody needs to read a line that goes by, in ticks: Korean says more in a letter.
inline int reading(size_t letters, bool ko) { return 48 + int(letters) * (ko ? 5 : 2); }
} }
