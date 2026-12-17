// Relief maps (relief.h). The joints between stones, the gaps between planks and the strokes of carvings are drawn
// darker than what is around them, and they are thin: they become grooves, and the stones rise from them with rounded
// edges. Dark patches that are wide (stains, moss, the shading painted on a stone) do not, nor do tiny specks: they
// would turn into pits. Everything wraps around the edges, as the textures tile.
#include "relief.h"

#include "model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trmod {
namespace {

constexpr int S = kReliefSize;
constexpr int SM = S - 1;
constexpr float kDark = -0.8f;   // a groove: this many standard deviations darker than its neighbourhood
constexpr int kWide = 5;         // a dark line more than 2 x this wide (texels) is not a groove but a patch
constexpr int kBevel = 6;        // texels from a groove to the flat top of a stone
constexpr int kLong = 40;        // a groove runs on at least this far (texels)...
constexpr int kBig = 700;        // ...or is this big (texels): the rest are pits and pocks

inline int ix(int x, int y) { return (y & SM) * S + (x & SM); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// box blur of radius r, wrapping (twice in a row is close to a Gaussian)
void box_blur(std::vector<float>& a, int r) {
    std::vector<float> t(a.size());
    const float k = 1.0f / static_cast<float>(2 * r + 1);
    for (int y = 0; y < S; ++y) {
        float s = 0.0f;
        for (int i = -r; i <= r; ++i) s += a[ix(i, y)];
        for (int x = 0; x < S; ++x) {
            t[ix(x, y)] = s * k;
            s += a[ix(x + r + 1, y)] - a[ix(x - r, y)];
        }
    }
    for (int x = 0; x < S; ++x) {
        float s = 0.0f;
        for (int i = -r; i <= r; ++i) s += t[ix(x, i)];
        for (int y = 0; y < S; ++y) {
            a[ix(x, y)] = s * k;
            s += t[ix(x, y + r + 1)] - t[ix(x, y - r)];
        }
    }
}

// the largest (take_max) or smallest value over a (2r + 1)^2 square around each texel, wrapping
void square_filter(std::vector<float>& a, int r, bool take_max) {
    std::vector<float> t(a.size());
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            float v = a[ix(x - r, y)];
            for (int i = -r + 1; i <= r; ++i) v = take_max ? std::max(v, a[ix(x + i, y)]) : std::min(v, a[ix(x + i, y)]);
            t[ix(x, y)] = v;
        }
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            float v = t[ix(x, y - r)];
            for (int i = -r + 1; i <= r; ++i) v = take_max ? std::max(v, t[ix(x, y + i)]) : std::min(v, t[ix(x, y + i)]);
            a[ix(x, y)] = v;
        }
}

// distance (thirds of a texel, 3-4 chamfer, wrapping, up to 64 texels) of every texel from the set `seed`
void chamfer(const std::vector<uint8_t>& seed, std::vector<uint16_t>& d) {
    constexpr uint16_t kCap = 3 * 64;
    d.resize(seed.size());
    for (size_t i = 0; i < seed.size(); ++i) d[i] = seed[i] ? 0 : kCap;
    auto relax = [&](int x, int y, uint16_t w, uint16_t& v) {
        const uint16_t n = static_cast<uint16_t>(d[ix(x, y)] + w);
        if (n < v) v = n;
    };
    for (int it = 0; it < 2; ++it) {   // (twice: the wrap brings distances in from the far side)
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x) {
                uint16_t v = d[ix(x, y)];
                if (!v) continue;
                relax(x - 1, y, 3, v);
                relax(x, y - 1, 3, v);
                relax(x - 1, y - 1, 4, v);
                relax(x + 1, y - 1, 4, v);
                d[ix(x, y)] = v;
            }
        for (int y = SM; y >= 0; --y)
            for (int x = SM; x >= 0; --x) {
                uint16_t v = d[ix(x, y)];
                if (!v) continue;
                relax(x + 1, y, 3, v);
                relax(x, y + 1, 3, v);
                relax(x + 1, y + 1, 4, v);
                relax(x - 1, y + 1, 4, v);
                d[ix(x, y)] = v;
            }
    }
}

// The 8-connected parts of `m` that are not long (their extent, across the wrap, under `long_px` texels) and not big
// (under `big_px` texels) taken out: the joints between stones run on, across a stone or the whole texture; the pits
// and pocks on a stone's face are short.
void drop_short(std::vector<uint8_t>& m, int long_px, int big_px) {
    std::vector<uint8_t> seen(m.size(), 0);
    std::vector<int> stack, part, ux(m.size()), uy(m.size());   // (unwrapped positions)
    for (int i = 0; i < S * S; ++i) {
        if (!m[i] || seen[i]) continue;
        part.clear();
        stack.assign(1, i);
        seen[i] = 1;
        ux[i] = i & SM;
        uy[i] = i / S;
        int x0 = ux[i], x1 = x0, y0 = uy[i], y1 = y0;
        while (!stack.empty()) {
            const int p = stack.back();
            stack.pop_back();
            part.push_back(p);
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int q = ix(ux[p] + dx, uy[p] + dy);
                    if (!m[q] || seen[q]) continue;
                    seen[q] = 1;
                    ux[q] = ux[p] + dx;
                    uy[q] = uy[p] + dy;
                    x0 = ux[q] < x0 ? ux[q] : x0;
                    x1 = ux[q] > x1 ? ux[q] : x1;
                    y0 = uy[q] < y0 ? uy[q] : y0;
                    y1 = uy[q] > y1 ? uy[q] : y1;
                    stack.push_back(q);
                }
        }
        const int extent = (x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0) + 1;
        if (extent < long_px && static_cast<int>(part.size()) < big_px)
            for (int p : part) m[p] = 0;
    }
}

}  // namespace

float relief_height(const uint32_t* rgba, int n, uint8_t* out) {
    const int f = n / S > 0 ? n / S : 1;
    // see-through parts (grates, fences, leaves): the parallax would make their holes swim; such a texture stays flat
    size_t clear = 0;
    for (size_t i = 0; i < static_cast<size_t>(n) * n; ++i) clear += (rgba[i] >> 24) < 128;
    if (clear * 200 > static_cast<size_t>(n) * n) {
        for (int i = 0; i < S * S; ++i) out[i] = 255;
        return 0.0f;
    }
    std::vector<float> lum(static_cast<size_t>(S) * S);
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            float s = 0.0f;
            for (int j = 0; j < f; ++j)
                for (int i = 0; i < f; ++i) {
                    const uint32_t c = rgba[static_cast<size_t>(y * f + j) * n + (x * f + i) % n];
                    s += 0.299f * (c & 0xFF) + 0.587f * ((c >> 8) & 0xFF) + 0.114f * ((c >> 16) & 0xFF);
                }
            lum[ix(x, y)] = s / (255.0f * f * f);
        }
    // the texture a little softened (the BC7 blocks' noise), and its neighbourhood's mean and spread (~20 texels)
    std::vector<float> soft = lum;
    box_blur(soft, 1);
    std::vector<float> fine = lum;   // its small detail, for a grain on the tops
    box_blur(fine, 2);
    std::vector<float> mean = soft, sq(soft.size());
    for (size_t i = 0; i < sq.size(); ++i) sq[i] = soft[i] * soft[i];
    box_blur(mean, 10);
    box_blur(mean, 10);
    box_blur(sq, 10);
    box_blur(sq, 10);
    // the dark lines: the texture "closed" (every dark line narrower than 2 x kWide filled in by the light on both its
    // sides: the largest value around, then the smallest of those) less the texture itself. A wide dark patch is not
    // filled, nor is its edge (light on one side only), so neither stands out (the black top-hat of image processing).
    std::vector<float> closed = soft;
    square_filter(closed, kWide, true);
    square_filter(closed, kWide, false);
    std::vector<float> z(soft.size());
    std::vector<uint8_t> groove(soft.size());
    for (size_t i = 0; i < z.size(); ++i) {
        const float sd = std::sqrt(std::max(sq[i] - mean[i] * mean[i], 0.0f));
        z[i] = (soft[i] - mean[i]) / std::max(sd, 0.03f);
        groove[i] = z[i] < kDark && closed[i] - soft[i] > std::max(0.5f * sd, 0.035f);
    }
    drop_short(groove, kLong, kBig);
    std::vector<uint16_t> from_groove;
    int count = 0;
    for (uint8_t g : groove) count += g;
    // the stones rise from the grooves, rounded over kBevel texels; their tops a little uneven where darker / lighter
    chamfer(groove, from_groove);
    for (size_t i = 0; i < groove.size(); ++i) {
        const float e = std::min(from_groove[i] / (3.0f * kBevel), 1.0f);
        const float hb = 1.0f - (1.0f - e) * (1.0f - e);
        const float grain = clampf((lum[i] - fine[i]) / 0.05f, -1.5f, 1.5f);
        const float h = hb * (0.86f + 0.07f * clampf(z[i], -1.5f, 1.5f) + 0.05f * grain);
        out[i] = static_cast<uint8_t>(clampf(h, 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    return static_cast<float>(count) / static_cast<float>(S * S);
}

bool relief_load(const wchar_t* game_dir, int id, std::vector<uint8_t>* out, float* grooves) {
    wchar_t path[520];
    swprintf_s(path, L"%s\\TEX\\%d.DDS", game_dir, id);
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    // the mip that is kReliefSize across (or the largest, if the texture is smaller: then it is scaled up)
    if (!dds_bc7_file(path, 1, &px, &w, &h) || w != h) return false;
    if (w > S) {
        int mip = 1;
        for (int m = w; m > S; m /= 2) ++mip;
        if (!dds_bc7_file(path, mip, &px, &w, &h) || w != h) return false;
    }
    if (w < S) {
        std::vector<uint32_t> up(static_cast<size_t>(S) * S);
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x) up[static_cast<size_t>(y) * S + x] = px[static_cast<size_t>(y * w / S) * w + x * w / S];
        px.swap(up);
        w = S;
    }
    out->resize(static_cast<size_t>(S) * S);
    *grooves = relief_height(px.data(), w, out->data());
    return true;
}

bool relief_material(const wchar_t* game_dir, int id, std::vector<uint8_t>* rg) {
    wchar_t path[520];
    swprintf_s(path, L"%s\\trr_materials\\%d.DDS", game_dir, id);
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    if (!dds_bc7_file(path, 1, &px, &w, &h) || w != S || h != S) return false;
    rg->resize(px.size() * 2);
    for (size_t i = 0; i < px.size(); ++i) {
        (*rg)[2 * i] = static_cast<uint8_t>(px[i]);
        (*rg)[2 * i + 1] = static_cast<uint8_t>(px[i] >> 8);
    }
    return true;
}

}  // namespace trmod
