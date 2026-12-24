// The country's ground is one sheet of 660,000 triangles. It lies in the card's memory square by square, and only the squares the eye can
// have in the picture are drawn. No GL in here: test/land_tiles_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace trmod { namespace land {
struct Tile { unsigned first = 0, count = 0; float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}; };
struct Run { unsigned first, count; };

// The triangles of a sheet of w x h corners, square after square of `side` cells. at(corner, xyz): where a corner is.
template<class At> void tiles(unsigned w, unsigned h, unsigned side, At at, std::vector<unsigned>& idx, std::vector<Tile>& out) {
    idx.clear(); out.clear();
    if (w < 2 || h < 2 || !side) return;
    idx.reserve(size_t(w - 1) * (h - 1) * 6);
    for (unsigned z0 = 0; z0 + 1 < h; z0 += side)
        for (unsigned x0 = 0; x0 + 1 < w; x0 += side) {
            Tile t;
            t.first = unsigned(idx.size());
            for (unsigned z = z0; z < (std::min)(z0 + side, h - 1); ++z)
                for (unsigned x = x0; x < (std::min)(x0 + side, w - 1); ++x) {
                    const unsigned p = (z + 1) * w + x + 1;
                    for (unsigned i : {p - w - 1, p - w, p, p - w - 1, p, p - 1}) {
                        idx.push_back(i);
                        float q[3];
                        at(i, q);
                        for (int k = 0; k < 3; ++k) { t.lo[k] = (std::min)(t.lo[k], q[k]); t.hi[k] = (std::max)(t.hi[k], q[k]); }
                    }
                }
            t.count = unsigned(idx.size()) - t.first;
            out.push_back(t);
        }
}
// Which of them the eye may see. view: three rows, the axis in xyz and the eye's place in w, looking along -z of its own; proj by columns.
// A box is left out only when all of it lies beyond one side of the picture or behind the eye. Never because it is far: a hill that has
// taken the air's colour still hides the sea behind it. Neighbours go in one draw.
inline void seen(const std::vector<Tile>& all, const float* view, const float* proj, std::vector<Run>& out) {
    out.clear();
    // sides of the picture in the eye's own axes: a x + b y + c z + d >= 0 inside, from the rows of proj
    float side[5][4];
    for (int k = 0; k < 4; ++k) {
        const float x = proj[4 * k], y = proj[4 * k + 1], w = proj[4 * k + 3];
        side[0][k] = w + x; side[1][k] = w - x; side[2][k] = w + y; side[3][k] = w - y; side[4][k] = w;
    }
    for (const Tile& t : all) {
        float mid[3], half[3];
        for (int k = 0; k < 3; ++k) {
            const float eye = view[4 * k + 3];
            mid[k] = (t.lo[k] + t.hi[k]) * .5f - eye;
            half[k] = (t.hi[k] - t.lo[k]) * .5f;
        }
        bool in = true;
        for (int s = 0; s < 5 && in; ++s) {
            float n[3], at = side[s][3], r = 0;
            for (int k = 0; k < 3; ++k) {
                n[k] = side[s][0] * view[k] + side[s][1] * view[4 + k] + side[s][2] * view[8 + k];
                at += n[k] * mid[k];
                r += std::fabs(n[k]) * half[k];
            }
            in = at + r >= -.01f * (std::fabs(at) + r);
        }
        if (!in) continue;
        if (!out.empty() && out.back().first + out.back().count == t.first) out.back().count += t.count; else out.push_back({t.first, t.count});
    }
}
} }
