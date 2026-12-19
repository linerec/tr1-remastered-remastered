// Small, game-independent steps shared by the runtime and its offline tests.
#pragma once
#include <cmath>
#include "quest.h"

namespace trmod {
namespace quest {

inline bool builtin_place(const std::string& id) { return id == "outdoors" || id == "indoors"; }

// Call even while busy: leaving rearms, but only a successful eligible entry consumes it.
inline bool enter_place(char& armed, bool inside, bool free, bool ready, int talk) {
    if (!inside) { armed = 1; return false; }
    if (!armed || !free || !ready || talk < 0) return false;
    armed = 0;
    return true;
}

inline double smooth(double t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

// Duration includes the two half-second ramps; a short look has two equal shorter ramps.
struct LookEase {
    double age = 0, duration = 0, release_age = -1, release_weight = 0;
    double weight() const {
        if (release_age >= 0) return release_weight * (1 - smooth(release_age / 0.5));
        if (duration <= 0 || age >= duration) return 0;
        const double ramp = duration < 1 ? duration / 2 : 0.5;
        return smooth(age / ramp) * smooth((duration - age) / ramp);
    }
    void cancel() {
        if (release_age < 0) { release_weight = weight(); release_age = 0; }
    }
    void step(double dt) { age += dt; if (release_age >= 0) release_age += dt; }
    bool done() const { return release_age >= 0 ? release_age >= 0.5 : age >= duration; }
};

struct RouteRun {
    int target = 0, direction = 1;
    int wait_ticks = 0;
    bool waiting = false;
    bool advance = true;
};

inline void route_next(RouteRun& r, int count, bool back) {
    if (count < 2) { r.target = 0; return; }
    int next = r.target + r.direction;
    if (back && (next < 0 || next >= count)) { r.direction = -r.direction; next = r.target + r.direction; }
    r.target = (next + count) % count;
}

inline void route_arrive(RouteRun& r, const Npc& n) {
    r.waiting = true;
    r.advance = true;
    r.wait_ticks = static_cast<int>(std::ceil(n.route[r.target].wait * 30));
}

inline void route_reverse(RouteRun& r, int count, bool back = false) {
    r.direction = -r.direction;
    int next = r.target + r.direction;
    // an open path has no leg between its ends: blocked on the way to one, she goes to its only neighbour
    if (back && (next < 0 || next >= count)) { r.direction = -r.direction; next = r.target + r.direction; }
    r.target = count > 1 ? (next + count) % count : 0;
    r.waiting = true;
    r.advance = false;
    r.wait_ticks = 15;   // let the stop animation settle before turning back
}

inline int16_t route_turn(int16_t from, int16_t to, int step = 0x300) {
    const int d = static_cast<int16_t>(to - from);
    return static_cast<int16_t>(from + (d > step ? step : d < -step ? -step : d));
}

// Units in/out. Follow the straight leg, slowing for a corner while yaw catches up.
inline bool route_step(double x, double z, double tx, double tz, int speed, int16_t& yaw,
                       double& nx, double& nz) {
    const double dx = tx - x, dz = tz - z, dist = std::hypot(dx, dz);
    nx = x; nz = z;
    if (dist < 0.5) { nx = tx; nz = tz; return true; }
    const int16_t want = static_cast<int16_t>(static_cast<int>(std::lround(std::atan2(dx, dz) * 32768 / 3.141592653589793)));
    yaw = route_turn(yaw, want);
    const double off = static_cast<int16_t>(want - yaw) * 3.141592653589793 / 32768;
    const double alignment = std::cos(off);
    const double step = alignment > 0.7 ? speed * alignment : 0;
    if (dist <= step) { nx = tx; nz = tz; return true; }
    nx += dx / dist * step; nz += dz / dist * step;
    return false;
}

// Would the step from (ox, oz) to (x, z) bring someone nearer than `gap` to (px, pz)? Moving apart is always allowed.
inline bool step_blocked(double ox, double oz, double x, double z, double px, double pz, double gap) {
    const double next = std::hypot(x - px, z - pz);
    return next < gap && next < std::hypot(ox - px, oz - pz);
}

inline bool route_floor(int y, int floor, int ceiling, int no_height) {
    return floor != no_height && ceiling != no_height && std::abs(floor - y) <= 300 && floor - ceiling >= 768;
}

// Sweep a square footprint, following the centre's floor and room through short substeps. Probe returns false
// for a wall, tall step or low ceiling; otherwise it supplies floor height and the room reached through portals.
template<class Probe>
bool route_clear(int ox, int oz, int y, int16_t room, int x, int z, int radius, Probe probe) {
    const int steps = 1 + static_cast<int>(std::hypot(double(x - ox), double(z - oz)) / 64);
    const int offsets[9][2] = {{0, 0}, {radius, 0}, {-radius, 0}, {0, radius}, {0, -radius},
                               {radius, radius}, {-radius, radius}, {radius, -radius}, {-radius, -radius}};
    for (int i = 1; i <= steps; ++i) {
        const int px = ox + (x - ox) * i / steps, pz = oz + (z - oz) * i / steps;
        int centre = y;
        for (const auto& off : offsets) {
            int16_t probe_room = room;
            int h = y;
            if (!probe(px + off[0], y, pz + off[1], probe_room, h)) return false;
            if (off[0] == 0 && off[1] == 0) { centre = h; room = probe_room; }
        }
        y = centre;
    }
    return true;
}

// Hold Space for kHoldMs (1500 ms) to skip an event scene that holds player control.
// Short taps do nothing; once triggered (or if already down when the scene begins),
// Space must be released before another skip can start.
struct SkipHold {
    static constexpr uint64_t kHoldMs = 1500;
    static constexpr uint64_t kShowMs = 120;
    bool active = false;
    bool latched = false;
    uint64_t start_ms = 0;
    float progress = 0.0f;

    void reset(bool latch = false) {
        active = false;
        latched = latch;
        start_ms = 0;
        progress = 0.0f;
    }

    bool step(bool eligible, bool down, uint64_t now_ms) {
        if (!eligible) {
            reset(down);
            return false;
        }
        if (!down) {
            active = false;
            latched = false;
            progress = 0.0f;
            return false;
        }
        if (latched) {
            progress = 0.0f;
            return false;
        }
        if (!active) {
            active = true;
            start_ms = now_ms;
            progress = 0.0f;
            return false;
        }
        const uint64_t held = now_ms >= start_ms ? (now_ms - start_ms) : 0;
        if (held >= kHoldMs) {
            reset(true);
            return true;
        }
        progress = held >= kShowMs
            ? static_cast<float>(held - kShowMs) / static_cast<float>(kHoldMs - kShowMs)
            : 0.0f;
        return false;
    }
};

// Finds the last authored mark in a talk's cues for Lara (partner == false) or the partner NPC (partner == true).
inline bool final_cue_mark(const Talk& t, bool partner, Mark& out) {
    for (size_t i = t.cues.size(); i > 0; --i) {
        const auto& path = partner ? t.cues[i - 1].partner : t.cues[i - 1].path;
        if (!path.empty()) {
            out = path.back();
            return true;
        }
    }
    return false;
}

// Fast-forwards one talk (from start_pc, optionally applying its final cue marks first) and any chained
// `do = play <next>` talks (one continuous story beat, up to depth 8).
template <class Sink>
int skip_chain(const Script& s, int talk_idx, size_t start_pc, bool apply_cues, int initial_play, int depth, Sink& sink) {
    int count = 0;
    int ti = talk_idx;
    size_t pc = start_pc;
    bool cues = apply_cues;
    int play = initial_play;
    while (ti >= 0 && static_cast<size_t>(ti) < s.talks.size() && depth <= 8) {
        const Talk& t = s.talks[ti];
        ++count;
        sink.on_seen(t);
        if (cues) {
            Mark m;
            if (final_cue_mark(t, false, m)) sink.on_cue_mark(t, false, m);
            if (final_cue_mark(t, true, m)) sink.on_cue_mark(t, true, m);
        }
        int next_play = play;
        for (size_t i = pc; i < t.actions.size(); ++i) {
            const Action& a = t.actions[i];
            if (a.kind == Action::kPlay) next_play = s.talk_index(a.arg);
            else sink.on_action(t, a);
        }
        if (next_play < 0 || depth >= 8) break;
        ti = next_play;
        pc = 0;
        cues = true;
        play = -1;
        ++depth;
    }
    return count;
}

}  // namespace quest
}  // namespace trmod
