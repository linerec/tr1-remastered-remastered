// The sea's waves at Lara's Home (home_ocean.inl): the starting spectrum of Tessendorf's FFT ocean, made on the CPU
// once (calm and storm, from the same random numbers, so the GPU blends them as the weather turns), and what the
// shading needs to know of it. Plain C++: test/ocean_test.cpp checks it.
//
// The sea is a sum of waves k (wave vectors on a square grid, one patch of the sea L metres across, N x N of them),
// each a complex amplitude h0(k) from a Gaussian draw scaled by the spectrum, each running at its own speed:
// h(k, t) = h0(k) e^(iwt) + conj(h0(-k)) e^(-iwt), w = sqrt(g k) (deep water). The spectrum is JONSWAP (the North Sea's
// measured wind sea: a wind blowing over a fetch, its peak and its sharpened crest), spread round the wind's direction
// by cos^2s of half the angle (none against the wind), and a swell from afar, long and narrow, rolling onto the beach.
// Three patches (cascades) of different sizes each take a band of the wave numbers, so nothing repeats where you look.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace ocean_spec {
constexpr float kG = 9.81f;
constexpr float kPi = 3.14159265f;
constexpr int kCascades = 3;

struct Sea {               // one state of the sea
    float wind;            // the wind (m/s, at 10 m)
    float fetch;           // the stretch of sea it has blown over (m)
    float spread;          // the wind sea's spreading exponent s (cos^2s of half the angle off the wind)
    float swell_h;         // the swell's significant height (m)
    float swell_t;         // its period (s)
};
struct Setup {
    int n = 256;                                  // waves per side of a patch (a power of two)
    float size[kCascades] = {420.f, 67.f, 11.f};  // the patches (m): incommensurate, so their pattern never lines up
    float wind_dir = 3.49f;                       // where the wind sea travels (radians: atan2(z, x), x east, z north)
    float swell_dir = 3.14159f;                   // where the swell travels (west: onto the beach)
    float chop = 0.85f;                           // the choppiness (the crests pulled sharp, the troughs wide)
    uint32_t seed = 20261217u;
    float period = 600.f;                         // the waves' speeds rounded so the sea repeats after this (s)
};

// JONSWAP: the energy over the angular frequency w (m^2 s) for a wind U (m/s) over a fetch F (m).
inline float jonswap(float w, float U, float F) {
    if (w <= 1e-4f || U <= 0.f || F <= 0.f) return 0.f;
    const float wp = 22.f * std::pow(kG * kG / (U * F), 1.f / 3.f);
    const float alpha = 0.076f * std::pow(U * U / (F * kG), 0.22f);
    const float sigma = w <= wp ? 0.07f : 0.09f;
    const float r = std::exp(-(w - wp) * (w - wp) / (2.f * sigma * sigma * wp * wp));
    return alpha * kG * kG / std::pow(w, 5.f) * std::exp(-1.25f * std::pow(wp / w, 4.f)) * std::pow(3.3f, r);
}
// The swell: a narrow band round its period, scaled to its significant height (Hs = 4 sqrt(variance)).
inline float swell(float w, float hs, float t) {
    if (hs <= 0.f || t <= 0.f) return 0.f;
    const float ws = 2.f * kPi / t, sg = 0.06f * ws;
    return hs * hs / 16.f * std::exp(-(w - ws) * (w - ws) / (2.f * sg * sg)) / (sg * 2.5066283f);
}
// cos^2s of half the angle off the mean direction, normalised over the circle
inline float spreading(float theta, float s) {
    const float q = std::exp(std::lgamma(s + 1.f) - std::lgamma(s + 0.5f)) / (2.f * 1.7724539f);
    return q * std::pow(std::fabs(std::cos(theta * 0.5f)), 2.f * s);
}
inline float angle_off(float a, float b) {
    float d = std::fmod(a - b, 2.f * kPi);
    if (d > kPi) d -= 2.f * kPi;
    if (d < -kPi) d += 2.f * kPi;
    return d;
}
// The energy over the wave vector (m^4: per unit of kx and kz), deep water.
inline float energy(float kx, float kz, const Sea& s, const Setup& st) {
    const float k = std::sqrt(kx * kx + kz * kz);
    if (k < 1e-6f) return 0.f;
    const float w = std::sqrt(kG * k), dwdk = kG / (2.f * w);
    const float th = std::atan2(kz, kx);
    const float e = jonswap(w, s.wind, s.fetch) * spreading(angle_off(th, st.wind_dir), s.spread) +
                    swell(w, s.swell_h, s.swell_t) * spreading(angle_off(th, st.swell_dir), 40.f);
    const float damp = std::exp(-(k * 0.004f) * (k * 0.004f));   // (the smallest ripples, below the grid's last)
    return e * dwdk / k * damp;
}
// the wave number of the grid's i-th row (FFT order: 0, 1, .. n/2 - 1, -n/2, .. -1)
inline float wavenumber(int i, int n, float size) { return 2.f * kPi * static_cast<float>(i < n / 2 ? i : i - n) / size; }
// the band of wave numbers a cascade takes: up to six of the next patch's longest waves, the rest to it
inline void band(const Setup& st, int c, float& lo, float& hi) {
    lo = c == 0 ? 0.f : 2.f * kPi / st.size[c] * 6.f;
    hi = c + 1 < kCascades ? 2.f * kPi / st.size[c + 1] * 6.f : 1e9f;
}

inline float hash01(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return (static_cast<float>(h >> 8) + 0.5f) / 16777216.f;
}
// two standard normal numbers for wave (c, x, z)
inline void gauss(const Setup& st, int c, int x, int z, float& a, float& b) {
    const float u1 = hash01(st.seed, static_cast<uint32_t>(c), static_cast<uint32_t>(x), static_cast<uint32_t>(z) * 2u);
    const float u2 = hash01(st.seed, static_cast<uint32_t>(c), static_cast<uint32_t>(x), static_cast<uint32_t>(z) * 2u + 1u);
    const float r = std::sqrt(-2.f * std::log(u1));
    a = r * std::cos(2.f * kPi * u2);
    b = r * std::sin(2.f * kPi * u2);
}

// h0 of every wave of every cascade: out[((c * n + z) * n + x) * 4] = h0(k).re, .im, conj(h0(-k)).re, .im (metres).
// E|h0|^2 = E(k) dk^2 / 2, so the height's variance is the spectrum's integral.
inline void h0(const Setup& st, const Sea& sea, std::vector<float>& out) {
    const int n = st.n;
    out.assign(static_cast<size_t>(kCascades) * n * n * 4, 0.f);
    std::vector<float> re(static_cast<size_t>(n) * n), im(static_cast<size_t>(n) * n);
    for (int c = 0; c < kCascades; ++c) {
        float lo, hi;
        band(st, c, lo, hi);
        const float dk = 2.f * kPi / st.size[c];
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                const float kx = wavenumber(x, n, st.size[c]), kz = wavenumber(z, n, st.size[c]);
                const float k = std::sqrt(kx * kx + kz * kz);
                float a = 0.f, b = 0.f;
                if (k > lo && k <= hi && k > 1e-6f) {
                    gauss(st, c, x, z, a, b);
                    const float amp = std::sqrt(energy(kx, kz, sea, st)) * dk * 0.5f;
                    a *= amp;
                    b *= amp;
                }
                re[static_cast<size_t>(z) * n + x] = a;
                im[static_cast<size_t>(z) * n + x] = b;
            }
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                const size_t i = static_cast<size_t>(z) * n + x, j = static_cast<size_t>((n - z) % n) * n + (n - x) % n;
                float* o = &out[((static_cast<size_t>(c) * n + z) * n + x) * 4];
                o[0] = re[i];
                o[1] = im[i];
                o[2] = re[j];
                o[3] = -im[j];
            }
    }
}

// What the shading needs: for each cascade the slope variance (the mean square slope, both axes) its waves above
// each mip level's reach hold (lost[c][l - 1]: what a texture read at mip l has averaged away), and what lies beyond
// the finest grid (sub: the ripples no texture holds), from the spectrum itself.
struct Slopes {
    float lost[kCascades][8];
    float total[kCascades];
    float sub;
    float hs;   // the significant wave height the grids hold (m)
};
inline Slopes slopes(const Setup& st, const Sea& sea) {
    Slopes r = {};
    const int n = st.n;
    double var = 0.0;
    for (int c = 0; c < kCascades; ++c) {
        float lo, hi;
        band(st, c, lo, hi);
        const float dk = 2.f * kPi / st.size[c], nyq = kPi * static_cast<float>(n) / st.size[c];
        double lost[8] = {}, tot = 0.0;
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                const float kx = wavenumber(x, n, st.size[c]), kz = wavenumber(z, n, st.size[c]);
                const float k = std::sqrt(kx * kx + kz * kz);
                if (!(k > lo && k <= hi)) continue;
                const double e = static_cast<double>(energy(kx, kz, sea, st)) * dk * dk;
                var += e;
                tot += e * k * k;
                const float km = std::fmax(std::fabs(kx), std::fabs(kz));
                for (int l = 1; l <= 8; ++l)
                    if (km > nyq / static_cast<float>(1 << l)) lost[l - 1] += e * k * k;
            }
        for (int l = 0; l < 8; ++l) r.lost[c][l] = static_cast<float>(lost[l]);
        r.total[c] = static_cast<float>(tot);
    }
    // beyond the finest grid: the spectrum's slope integral, radially (the spreading integrates to one)
    float lo, hi;
    band(st, kCascades - 1, lo, hi);
    const float k0 = kPi * static_cast<float>(n) / st.size[kCascades - 1];
    double sub = 0.0;
    for (float k = k0; k < 400.f; k *= 1.02f) {
        const float dkk = k * 0.02f, w = std::sqrt(kG * k), dwdk = kG / (2.f * w);
        const float e = (jonswap(w, sea.wind, sea.fetch) + swell(w, sea.swell_h, sea.swell_t)) * dwdk *
                        std::exp(-(k * 0.004f) * (k * 0.004f));
        sub += static_cast<double>(e) * k * k * dkk;
    }
    r.sub = static_cast<float>(sub);
    r.hs = 4.f * static_cast<float>(std::sqrt(var));
    return r;
}
}   // namespace ocean_spec
