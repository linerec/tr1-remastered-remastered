// A tiling field of sea foam, worked out once. A value says how long the foam at a spot lasts while its cover thins: the walls between
// the bubbles longest, the middles of the cells first. The field is levelled, so a cover of a third shows just that much of it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

namespace trmod::froth {
constexpr int side = 512;
namespace detail {
inline float chance(uint32_t x, uint32_t y, uint32_t seed) {
    uint32_t h = x * 0x8DA6B343u ^ y * 0xD8163841u ^ seed * 0xCB1AB31Fu;
    h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15; h *= 0x27D4EB2Fu; h ^= h >> 14;
    return float(h & 0xFFFFFF) / 16777216.f;
}
inline float noise(float x, float y, int n, uint32_t seed) {
    x *= n; y *= n; const float fx = std::floor(x), fy = std::floor(y); float u = x - fx, v = y - fy; u *= u * (3 - 2 * u); v *= v * (3 - 2 * v);
    const auto at = [&](int i, int j) { return chance(uint32_t(((int(fx) + i) % n + n) % n), uint32_t(((int(fy) + j) % n + n) % n), seed); };
    return (at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - v) + (at(0, 1) * (1 - u) + at(1, 1) * u) * v;
}
// how near a wall between two cells lies: 1 on it, falling over `thick` cells
inline float wall(float x, float y, int n, uint32_t seed, float thick) {
    x *= n; y *= n; const int ix = int(std::floor(x)), iy = int(std::floor(y)); float one = 9, two = 9;
    for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) {
        const uint32_t a = uint32_t(((ix + i) % n + n) % n), b = uint32_t(((iy + j) % n + n) % n);
        const float px = ix + i + .5f + (chance(a, b, seed) - .5f) * .94f, py = iy + j + .5f + (chance(a, b, seed + 1) - .5f) * .94f;
        const float d = std::sqrt((x - px) * (x - px) + (y - py) * (y - py)) - .24f * chance(a, b, seed + 2);
        if (d < one) { two = one; one = d; } else if (d < two) two = d;
    }
    return std::exp(-(two - one) / thick);
}
}
inline std::vector<uint8_t> field() {
    using namespace detail;
    std::vector<float> t(size_t(side) * side);
    for (int j = 0; j < side; ++j) for (int i = 0; i < side; ++i) {
        const float x = (i + .5f) / side, y = (j + .5f) / side;
        const float wx = x + .034f * (noise(x, y, 5, 1) - .5f) + .014f * (noise(x, y, 13, 2) - .5f), wy = y + .034f * (noise(x, y, 5, 3) - .5f) + .014f * (noise(x, y, 13, 4) - .5f);
        const float big = noise(x, y, 4, 5) * .6f + noise(x, y, 9, 6) * .4f;
        const float a = wall(wx, wy, 7, 11, .16f), b = wall(wx, wy, 17, 21, .20f), c = wall(x + .006f * noise(x, y, 31, 9), y, 47, 31, .34f);
        float v = 1 - (1 - a * (.55f + .75f * big)) * (1 - .62f * b * (.35f + 1.1f * noise(x, y, 6, 7)));
        t[size_t(j) * side + i] = v * (.84f + .22f * c) + .10f * c + .11f * (noise(x, y, 73, 8) - .5f);
    }
    std::vector<uint32_t> order(t.size()); std::iota(order.begin(), order.end(), 0u);
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return t[a] < t[b]; });
    std::vector<uint8_t> out(t.size());
    for (size_t k = 0; k < order.size(); ++k) out[order[k]] = uint8_t(k * 256 / order.size());
    return out;
}
}
