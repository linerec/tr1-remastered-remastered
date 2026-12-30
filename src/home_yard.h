// The churchyard in both pictures. YARD in GYM.LND comes from the same boxes as the stonework.
#pragma once
#include "country_floor.h"
#include "world_contacts.h"

namespace trmod { namespace yard {
constexpr int room = 86;
struct Stone { int32_t x0, x1, top, bottom, z0, z1; };
static_assert(sizeof(Stone) == 24, "yard.py");

struct Yard {
    std::vector<Stone> stones;
    contacts::Field sides;

    void clear() { stones.clear(); sides.clear(); }

    void load(const country::Field& land) {
        clear();
        for (const auto& part : land.more) {
            if (std::strcmp(part.tag, "YARD")) continue;
            if (part.data.empty() || part.data.size() % sizeof(Stone)) return;
            stones.resize(part.data.size() / sizeof(Stone));
            std::memcpy(stones.data(), part.data.data(), part.data.size());
            for (const auto& s : stones) {
                if (s.x0 < 106*1024 || s.x1 > 133*1024 || s.x1 <= s.x0 ||
                    s.z0 < 76*1024 || s.z1 > 92*1024 || s.z1 <= s.z0 ||
                    s.top < -14336 || s.bottom > 2560 || s.bottom <= s.top) { clear(); return; }
                // Low kerbs and plinths are steps. The swept contact follows the shaft and arms.
                const int r = (s.x1-s.x0)/2, x = s.x0+r;
                if (r > 0 && r <= 100 && s.z1-s.z0 >= 2*r)
                    sides.add({x,s.z0+r,x,s.z1-r,s.top,s.bottom,r,room});
            }
            return;
        }
    }

    int floor(int x, int z, int ground) const {
        for (const auto& s : stones)
            if (x >= s.x0 && x < s.x1 && z >= s.z0 && z < s.z1 && s.top < ground)
                ground = s.top;
        return ground;
    }
};

inline Yard& get() { static Yard yard; return yard; }
} } // namespace trmod::yard
