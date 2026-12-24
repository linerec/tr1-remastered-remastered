// Special occasions: who is in town just now, and whether he may come or go without being seen to. No game in here
// (occasions.inl binds it to the level's items); test/quest_test.cpp plays a year of it.
#pragma once
#include <cmath>
#include <vector>

#include "quest.h"

namespace trmod { namespace quest { namespace occasions {
struct Role { int occasion = -1, cast = -1; bool on() const { return occasion >= 0; } };

// One role for each [npc], by its row: of two occasions that want the same man the first in the file has him.
inline std::vector<Role> today(const Script& s, int level, const Moment& now, const World& w) {
    std::vector<Role> out(s.npcs.size());
    for (size_t i = 0; i < s.occasions.size(); ++i) {
        const Occasion& o = s.occasions[i];
        if ((o.level >= 0 && o.level != level) || !due(o, now, w)) continue;
        for (size_t k = 0; k < o.cast.size(); ++k) {
            const int n = s.npc_index(o.cast[k].npc);
            if (n >= 0 && !out[n].on()) out[n] = {int(i), int(k)};
        }
    }
    return out;
}

// The eye, where it looks (flat, need not be a unit vector) and Lara.
struct View { double ex = 0, ez = 0, lx = 0, lz = 1, px = 0, pz = 0; };
enum class Sight { Never, Walls, Seen };        // Walls: out of sight if something solid stands between
constexpr double kNear = 7 * 1024., kFar = 90 * 1024.;
inline Sight sight(const View& v, double x, double z) {
    const double dx = x - v.ex, dz = z - v.ez, d = std::hypot(dx, dz), l = std::hypot(v.lx, v.lz);
    if (std::hypot(x - v.px, z - v.pz) < kNear) return Sight::Seen;      // she would hear his shoes
    if (d > kFar) return Sight::Never;
    if (l > 0 && d > 1 && (dx * v.lx + dz * v.lz) / (d * l) < .2) return Sight::Never;       // behind the widest screen
    return Sight::Walls;
}
} } }
