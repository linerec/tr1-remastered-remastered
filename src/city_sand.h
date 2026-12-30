// The foreshore continues through low water. SAND is the vertex lattice of
// fit_b_sand.sheet, in city coordinates, including the submerged apron.
#pragma once
#include <cstdint>
#include <cstddef>

namespace trmod { namespace sand {
struct Grid {
    static constexpr int rows = 1025, cols = 193;
    const int16_t* y = nullptr;
    void set(const int16_t* data, size_t count) { y = count == rows*cols ? data : nullptr; }
    bool covers(float x,float z) const {
        return y && x >= 328*1024 && x < 376*1024 && z >= 0 && z < 128*1024;
    }
    float at(float x,float z) const {
        if (!covers(x,z)) return -4260.f;
        const float u = x/256 - 328*4, v = z/128;
        const int i = int(u), j = int(v);
        const int16_t* p = y + i*rows + j;
        const float f = u-i, g = v-j;
        return f > g ? (1-f)*p[0]+(f-g)*p[rows]+g*p[rows+1]
                     : (1-g)*p[0]+(g-f)*p[1]+f*p[rows+1];
    }
};
} }
