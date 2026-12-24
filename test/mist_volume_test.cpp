// Offline test for mist_volume.h: byte for byte what the one long loop made (kept here as it stood), and how long both take.
#include "../src/mist_volume.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
using std::max; using std::min;
static int before(std::vector<uint8_t>& fog, const std::vector<uint8_t>& inside, int nx, int ny, int nz) {
    const size_t cells = size_t(nx) * ny * nz;
    auto at = [&](int x, int y, int z) { return static_cast<size_t>(x) + nx * (static_cast<size_t>(y) + static_cast<size_t>(ny) * z); };
    // the air's light spread into the texels around (walls, the rock between rooms): the filtering then does not
    // darken the air near them
    std::vector<uint8_t> g2(cells, 0);
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                const size_t c = at(x, y, z);
                if (inside[c]) continue;
                int best = 0;
                const int nb[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
                for (const auto& o : nb) {
                    const int X = x + o[0], Y = y + o[1], Z = z + o[2];
                    if (X < 0 || Y < 0 || Z < 0 || X >= nx || Y >= ny || Z >= nz) continue;
                    const size_t d = at(X, Y, Z);
                    if (inside[d] && fog[d * 4 + 1] > best) best = fog[d * 4 + 1];
                }
                g2[c] = static_cast<uint8_t>(best);
            }
    for (size_t c = 0; c < cells; ++c)
        if (!inside[c]) fog[c * 4 + 1] = g2[c];
    // the way gusts blow (b, a): from the lit side into the dark, down the air's light smoothed over a few blocks
    // (each height on its own); as strong as the light changes there (by 0.1 a block or more: full)
    std::vector<float> lt(cells), tmp(cells);
    for (size_t c = 0; c < cells; ++c) lt[c] = fog[c * 4 + 1] / 255.0f;
    for (int pass = 0; pass < 3; ++pass) {
        for (int z = 0; z < nz; ++z)
            for (int y = 0; y < ny; ++y)
                for (int x = 0; x < nx; ++x)
                    tmp[at(x, y, z)] = (lt[at(max(x - 1, 0), y, z)] + lt[at(x, y, z)] + lt[at(min(x + 1, nx - 1), y, z)]) / 3.0f;
        for (int z = 0; z < nz; ++z)
            for (int y = 0; y < ny; ++y)
                for (int x = 0; x < nx; ++x)
                    lt[at(x, y, z)] = (tmp[at(x, y, max(z - 1, 0))] + tmp[at(x, y, z)] + tmp[at(x, y, min(z + 1, nz - 1))]) / 3.0f;
    }
    int gusty = 0;
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                const float gx = 0.5f * (lt[at(min(x + 1, nx - 1), y, z)] - lt[at(max(x - 1, 0), y, z)]);
                const float gz = 0.5f * (lt[at(x, y, min(z + 1, nz - 1))] - lt[at(x, y, max(z - 1, 0))]);
                const float len = sqrtf(gx * gx + gz * gz);
                const float s = len * 10.0f > 1.0f ? 1.0f : len * 10.0f;
                const float vx = len > 1e-4f ? -gx / len * s : 0.0f, vz = len > 1e-4f ? -gz / len * s : 0.0f;
                uint8_t* t = &fog[at(x, y, z) * 4];
                t[2] = static_cast<uint8_t>((0.5f + 0.5f * vx) * 255.0f + 0.5f);
                t[3] = static_cast<uint8_t>((0.5f + 0.5f * vz) * 255.0f + 0.5f);
                gusty += inside[at(x, y, z)] && s > 0.5f;
            }
    return gusty;
}
int main() {
    int bad = 0;
    std::mt19937 dice(3);
    const int sizes[][3] = {{1, 1, 1}, {1, 7, 5}, {9, 1, 4}, {31, 40, 1}, {64, 134, 90}, {130, 150, 250}};
    for (const auto& n : sizes) {
        const size_t cells = size_t(n[0]) * n[1] * n[2];
        std::vector<uint8_t> a(cells * 4), in(cells);
        for (size_t c = 0; c < cells; ++c) {
            in[c] = uint32_t(c / 7 * 2654435761u) >> 28 < 9;
            a[c * 4] = uint8_t(dice());
            a[c * 4 + 1] = in[c] ? uint8_t(dice()) : 0;
        }
        std::vector<uint8_t> b = a;
        const auto t0 = std::chrono::steady_clock::now();
        const int g = before(a, in, n[0], n[1], n[2]);
        const auto t1 = std::chrono::steady_clock::now();
        const trmod::mist::Volume v = {b.data(), in.data(), n[0], n[1], n[2]};
        trmod::mist::light_into_rock(v);
        const int h = trmod::mist::gusts(v);
        const auto t2 = std::chrono::steady_clock::now();
        const bool same = a == b && g == h;
        bad += !same;
        printf("%s %d x %d x %d: %s, %d strong gusts; %.0f ms before, %.0f now\n", same ? "ok  " : "FAIL", n[0], n[1], n[2], same ? "the same bytes" : "ANOTHER RESULT", h,
               std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(t2 - t1).count());
    }
    for (const int at : {0, 7, 999}) {       // no memory in one of the threads: the caller hears of it, the program goes on
        bool heard = false;
        try { trmod::mist::side_by_side(1000, [at](int i) { if (i == at) throw std::bad_alloc(); }); } catch (const std::bad_alloc&) { heard = true; }
        bad += !heard;
        printf("%s what a thread throws comes to the caller\n", heard ? "ok  " : "FAIL");
    }
    printf(bad ? "%d FAILED\n" : "mist volume: all right\n", bad);
    return bad;
}
