// Two steps of a level's volume of mist (rock.cpp build_fog_volume): the air's light carried on into the rock beside it, and which way gusts blow.
// At Lara's Home that is 39 million cells, two seconds of every start on one core. A layer z of the first and a height y of the second need nothing
// of their neighbours' results, so they are worked out side by side. No GL, no Windows: test/mist_volume_test.cpp.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <exception>
#include <thread>
#include <vector>

namespace trmod { namespace mist {
// f(0) .. f(n - 1), on half of the processor's threads, eight at most. What one of them throws is thrown here, when all have ended: on
// its own thread nobody would catch it, and that ends the game.
template<class F> void side_by_side(int n, const F& f) {
    const int k = (std::max)(1, (std::min)({8, n, int(std::thread::hardware_concurrency() / 2)}));
    std::atomic<int> next{0};
    std::exception_ptr wrong;
    std::atomic<bool> out{false};
    const auto run = [&] {
        try { for (int i; !out && (i = next.fetch_add(1)) < n;) f(i); } catch (...) { if (!out.exchange(true)) wrong = std::current_exception(); }
    };
    std::vector<std::thread> with;
    for (int i = 1; i < k; ++i) try { with.emplace_back(run); } catch (...) { break; }      // (no thread to be had: then with fewer)
    run();
    for (auto& t : with) t.join();
    if (out) std::rethrow_exception(wrong);
}
struct Volume {
    uint8_t* fog;                   // four numbers a cell: the mist, the air's light, and the gust (z, then x)
    const uint8_t* inside;          // 1: a cell of air
    int nx, ny, nz;
    size_t at(int x, int y, int z) const { return size_t(x) + size_t(nx) * (size_t(y) + size_t(ny) * z); }
};
// The filtering must not darken the air near a wall: a cell of rock takes the brightest air beside it.
inline void light_into_rock(const Volume& v) {
    std::vector<uint8_t> rock(size_t(v.nx) * v.ny * v.nz, 0);
    side_by_side(v.nz, [&](int z) {
        for (int y = 0; y < v.ny; ++y)
            for (int x = 0; x < v.nx; ++x) {
                const size_t c = v.at(x, y, z);
                if (v.inside[c]) continue;
                int best = 0;
                const auto look = [&](bool there, size_t d) { if (there && v.inside[d] && v.fog[d * 4 + 1] > best) best = v.fog[d * 4 + 1]; };
                const size_t row = size_t(v.nx), layer = row * v.ny;
                look(x + 1 < v.nx, c + 1); look(x > 0, c - 1); look(y + 1 < v.ny, c + row); look(y > 0, c - row); look(z + 1 < v.nz, c + layer); look(z > 0, c - layer);
                rock[c] = uint8_t(best);
            }
    });
    side_by_side(v.nz, [&](int z) { for (size_t c = v.at(0, 0, z), e = v.at(0, 0, z + 1); c < e; ++c) if (!v.inside[c]) v.fog[c * 4 + 1] = rock[c]; });
}
// From the lit side into the dark, down the air's light smoothed over a few blocks (each height on its own); as strong as the light changes there
// (by 0.1 a block or more: full). How many cells of air have a strong one.
inline int gusts(const Volume& v) {
    std::atomic<int> strong{0};
    const int nx = v.nx, nz = v.nz;
    side_by_side(v.ny, [&](int y) {
        std::vector<float> lt(size_t(nx) * nz), tmp(size_t(nx) * nz);
        const auto at = [nx](int x, int z) { return size_t(x) + size_t(nx) * z; };
        for (int z = 0; z < nz; ++z) for (int x = 0; x < nx; ++x) lt[at(x, z)] = v.fog[v.at(x, y, z) * 4 + 1] / 255.0f;
        for (int pass = 0; pass < 3; ++pass) {
            for (int z = 0; z < nz; ++z)
                for (int x = 0; x < nx; ++x) tmp[at(x, z)] = (lt[at((std::max)(x - 1, 0), z)] + lt[at(x, z)] + lt[at((std::min)(x + 1, nx - 1), z)]) / 3.0f;
            for (int z = 0; z < nz; ++z)
                for (int x = 0; x < nx; ++x) lt[at(x, z)] = (tmp[at(x, (std::max)(z - 1, 0))] + tmp[at(x, z)] + tmp[at(x, (std::min)(z + 1, nz - 1))]) / 3.0f;
        }
        int n = 0;
        for (int z = 0; z < nz; ++z)
            for (int x = 0; x < nx; ++x) {
                const float gx = 0.5f * (lt[at((std::min)(x + 1, nx - 1), z)] - lt[at((std::max)(x - 1, 0), z)]);
                const float gz = 0.5f * (lt[at(x, (std::min)(z + 1, nz - 1))] - lt[at(x, (std::max)(z - 1, 0))]);
                const float len = std::sqrt(gx * gx + gz * gz);
                const float s = len * 10.0f > 1.0f ? 1.0f : len * 10.0f;
                const float vx = len > 1e-4f ? -gx / len * s : 0.0f, vz = len > 1e-4f ? -gz / len * s : 0.0f;
                const size_t c = v.at(x, y, z);
                v.fog[c * 4 + 2] = uint8_t((0.5f + 0.5f * vx) * 255.0f + 0.5f);
                v.fog[c * 4 + 3] = uint8_t((0.5f + 0.5f * vz) * 255.0f + 0.5f);
                n += v.inside[c] && s > 0.5f;
            }
        strong += n;
    });
    return strong;
}
} }
