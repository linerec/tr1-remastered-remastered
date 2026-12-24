// The upper side of a thing as something to stand on: the highest face over each cell of its floor plan, read from a mesh.
// Its own axes: y up. Nothing of the game or the city in here.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace trmod {
struct Deck {
    static constexpr float kNone = -1e9f;
    int nx = 0, nz = 0;
    float x0 = 0, z0 = 0, cell = 48;
    std::vector<float> h;

    // The box of the floor plan first, then every triangle, then done().
    bool begin(float ax, float bx, float az, float bz, float finest = 48.f) {
        if (!(bx - ax > 60.f && bz - az > 60.f) || bx - ax > 90000.f || bz - az > 90000.f) return false;
        cell = (std::max)(finest, (std::max)(bx - ax, bz - az) / 700.f);
        x0 = ax; z0 = az;
        nx = int((bx - ax) / cell) + 1; nz = int((bz - az) / cell) + 1;
        h.assign(size_t(nx) * nz, kNone);
        return true;
    }
    void add(const float* a, const float* b, const float* c) {
        const float det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
        if (std::fabs(det) < 1.f) return;
        const int i0 = (std::max)(0, int(((std::min)({a[0], b[0], c[0]}) - x0) / cell)), i1 = int(((std::max)({a[0], b[0], c[0]}) - x0) / cell);
        const int j0 = (std::max)(0, int(((std::min)({a[2], b[2], c[2]}) - z0) / cell)), j1 = int(((std::max)({a[2], b[2], c[2]}) - z0) / cell);
        for (int j = j0; j <= j1 && j < nz; ++j) for (int i = i0; i <= i1 && i < nx; ++i) {
            const float x = x0 + (i + .5f) * cell, z = z0 + (j + .5f) * cell;
            const float u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / det;
            const float w = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / det;
            if (u < 0 || w < 0 || u + w > 1) continue;
            float& y = h[size_t(j) * nx + i];
            y = (std::max)(y, u * a[1] + w * b[1] + (1 - u - w) * c[1]);
        }
    }
    // Aerials, masts and the tips of mirrors go; a rail, a rope or a derrick, less than three cells wide, is no floor.
    void done() {
        std::vector<float> s(h.size());
        for (int j = 0; j < nz; ++j) for (int i = 0; i < nx; ++i) {
            float n[9]; int c = 0;
            for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a)
                if (i + a >= 0 && i + a < nx && j + b >= 0 && j + b < nz) n[c++] = h[size_t(j + b) * nx + i + a];
            std::nth_element(n, n + c / 2, n + c);
            s[size_t(j) * nx + i] = n[c / 2];
        }
        h.swap(s);
        for (int high = 0; high < 2; ++high) {                  // the least of nine, then the most of nine: what is thin does not come back
            for (int j = 0; j < nz; ++j) for (int i = 0; i < nx; ++i) {
                float y = h[size_t(j) * nx + i];
                for (int b = (std::max)(0, j - 1); b <= (std::min)(nz - 1, j + 1); ++b) for (int a = (std::max)(0, i - 1); a <= (std::min)(nx - 1, i + 1); ++a) {
                    const float q = h[size_t(b) * nx + a];
                    y = high ? (std::max)(y, q) : (std::min)(y, q);
                }
                s[size_t(j) * nx + i] = y;
            }
            h.swap(s);
        }
    }
    float at(float x, float z) const {
        const float u = (x - x0) / cell - .5f, w = (z - z0) / cell - .5f;
        const int i = int(std::floor(u)), j = int(std::floor(w));
        const auto in = [&](int a, int b) { return a < 0 || b < 0 || a >= nx || b >= nz ? kNone : h[size_t(b) * nx + a]; };
        const float a = in(i, j), b = in(i + 1, j), c = in(i, j + 1), d = in(i + 1, j + 1), fu = u - i, fw = w - j;
        const float high = (std::max)({a, b, c, d});
        if ((std::min)({a, b, c, d}) < high - 260.f) return high;      // at the rim: the thing, not half way down to the road
        return (a * (1 - fu) + b * fu) * (1 - fw) + (c * (1 - fu) + d * fu) * fw;
    }
    // How much it rises for each unit along x and along z. Over an edge it does not say: there one falls.
    void rise(float x, float z, float& gx, float& gz) const {
        const auto way = [&](float dx, float dz) {
            const float a = at(x - dx, z - dz), m = at(x, z), b = at(x + dx, z + dz), k = std::hypot(dx, dz);
            const bool l = std::fabs(m - a) < 3.f * k && a > kNone / 2, r = std::fabs(b - m) < 3.f * k && b > kNone / 2;
            return l && r ? (b - a) / (2 * k) : l ? (m - a) / k : r ? (b - m) / k : 0.f;
        };
        gx = way(cell * 1.5f, 0); gz = way(0, cell * 1.5f);
    }
    bool empty() const { return h.empty(); }
};
}
