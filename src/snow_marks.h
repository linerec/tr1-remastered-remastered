// What presses into the lying snow of the town and its hill: boots, shoes, paws, tyres, knees and backs, balls, chairs, whatever comes to lie on it.
// Anybody may tell a mark; the painter (snow_bed.inl) takes them on the thread that draws. City units, y up.
#pragma once
#include <atomic>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace trmod { namespace snowmarks {
enum Kind { Boot, Paw, Tyre, Bowl, Body, Box, Runner, Shoe };
struct Mark {
    float x, z, dx, dz;                  // the middle; the way it looks, of length one
    float along, across;                 // half of its length and width
    float kind, press;                   // Kind; 0..1 of the snow's depth
    float y, seed, grey, spare;          // the floor it lies on; how dirty it leaves the snow
};
struct Queue { std::mutex gate; std::vector<Mark> list; std::atomic<bool> on{false}; };
inline Queue& queue() { static Queue q; return q; }
inline bool on() { return queue().on.load(std::memory_order_relaxed); }
inline float (*floor_at)(float, float, float) = nullptr;       // the floor under a point; null: nobody knows (a viewer)
inline void add(const Mark& m) {
    Queue& q = queue();
    if (!on() || !std::isfinite(m.x + m.z + m.y + m.along + m.across)) return;
    const std::lock_guard<std::mutex> hold(q.gate);
    if (q.list.size() < 6000) q.list.push_back(m);
}
inline void add(Kind kind, float x, float y, float z, float yaw, float along, float across, float press, float grey = 0) {
    if (on()) add(Mark{x, z, std::sin(yaw), std::cos(yaw), along, across, float(kind), press, y, x * .013f + z * .0071f, grey, 0});
}
// What rolls, a tick's way of it. half: from the middle to each track (0: one track); wide: half a tyre's width.
inline void wheels(float x, float y, float z, float vx, float vz, float half, float wide) {
    const float gone = std::hypot(vx, vz);
    if (!on() || gone < 1.5f || gone > 1300.f) return;
    const float dx = vx / gone, dz = vz / gone;
    for (int i = half > 0 ? -1 : 1; i < 2; i += 2)
        add(Mark{x - vx * .5f + dz * half * i, z - vz * .5f - dx * half * i, dx, dz, gone * .5f + 9.f, wide, float(Tyre), .93f, y, float(i), wide > 20 ? .55f : .22f, 0});
}
// The same from where it was told last: far ones move every few ticks only, and the line must not break. (The game's thread alone.)
inline void rolls(uint32_t who, float x, float y, float z, float half, float wide) {
    static std::unordered_map<uint32_t, std::pair<float, float>> last;
    if (!on()) { if (!last.empty()) last.clear(); return; }
    if (last.size() > 4000) last.clear();
    const auto it = last.find(who);
    if (it == last.end()) { last.emplace(who, std::pair<float, float>(x, z)); return; }
    const float vx = x - it->second.first, vz = z - it->second.second;
    if (std::hypot(vx, vz) < 8) return;
    wheels(x, y, z, vx, vz, half, wide);
    it->second = {x, z};
}
// People: one print a stride, left and right in turn.
inline void step(float x, float y, float z, float yaw, int which, bool dog, bool run) {
    if (!on()) return;
    const float s = std::sin(yaw), c = std::cos(yaw), side = dog ? 26.f : 41.f;
    if (dog) {
        for (int i = 0; i < 4; ++i) {
            const float l = i & 1 ? side : -side, a = (i & 2 ? 118.f : -118.f) + (((which + i) & 1) ? 24.f : -24.f);
            add(Paw, x + s * a + c * l, y, z + c * a - s * l, yaw, 17, 14, .7f);
        }
        return;
    }
    const float l = which & 1 ? side : -side;
    add(Shoe, x + c * l, y, z - s * l, yaw + (which & 1 ? .11f : -.11f), run ? 62.f : 58.f, 21, run ? .95f : .82f, .06f);
}
} }
