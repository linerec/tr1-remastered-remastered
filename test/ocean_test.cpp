// Offline test for ocean_spec.h: the spectrum's size and shape, the waves' starting amplitudes, a real sea.
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>

#include "../src/ocean_spec.h"

using namespace ocean_spec;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

int main() {
    // 1. the spreading integrates to one round the circle
    for (float s : {2.f, 6.f, 40.f}) {
        double sum = 0.0;
        for (int i = 0; i < 3600; ++i) sum += spreading(-kPi + (i + .5f) * 2.f * kPi / 3600.f, s) * 2.0 * kPi / 3600.0;
        char msg[96];
        snprintf(msg, sizeof msg, "spreading s=%g integrates to %.4f", s, sum);
        check(std::fabs(sum - 1.0) < 0.01, msg);
    }
    // 2. JONSWAP's height against the fetch-limited growth law (Hs ~ 1.6e-3 U sqrt(F / g))
    for (float U : {6.f, 13.f}) {
        const float F = 60000.f;
        double var = 0.0;
        for (float w = 0.05f; w < 20.f; w += 0.0005f) var += jonswap(w, U, F) * 0.0005;
        const float hs = 4.f * static_cast<float>(std::sqrt(var)), law = 1.6e-3f * U * std::sqrt(F / kG);
        char msg[128];
        snprintf(msg, sizeof msg, "JONSWAP U=%g F=%g: Hs %.2f m (growth law %.2f m)", U, F, hs, law);
        check(hs > law * 0.7f && hs < law * 1.4f, msg);
    }
    // 3. the swell's height is what it was asked for
    {
        double var = 0.0;
        for (float w = 0.05f; w < 5.f; w += 0.0002f) var += swell(w, 0.5f, 10.f) * 0.0002;
        char msg[96];
        snprintf(msg, sizeof msg, "swell Hs %.3f m (asked 0.5)", 4.0 * std::sqrt(var));
        check(std::fabs(4.0 * std::sqrt(var) - 0.5) < 0.02, msg);
    }
    // 4. the grids' starting amplitudes hold the spectrum's variance (the cascades together), and the sea they make is
    // real (h0 and conj h0(-k) paired so; its imaginary part nothing)
    Setup st;
    const Sea calm = {6.f, 60000.f, 6.f, 0.45f, 10.f}, storm = {12.f, 100000.f, 4.f, 0.8f, 11.f};
    for (const Sea* s : {&calm, &storm}) {
        std::vector<float> h;
        const auto t0 = std::chrono::steady_clock::now();
        ocean_spec::h0(st, *s, h);
        const Slopes sl = slopes(st, *s);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        double var = 0.0;
        for (size_t i = 0; i < h.size(); i += 4) var += h[i] * h[i] + h[i + 1] * h[i + 1] + h[i + 2] * h[i + 2] + h[i + 3] * h[i + 3];
        const float hs = 4.f * static_cast<float>(std::sqrt(var));
        char msg[160];
        snprintf(msg, sizeof msg, "U=%g: the grids' Hs %.2f m, the spectrum's %.2f m (made in %.0f ms)", s->wind, hs, sl.hs, ms);
        check(std::fabs(hs - sl.hs) < 0.2f * sl.hs, msg);
        float mss = sl.sub;
        for (int c = 0; c < kCascades; ++c) mss += sl.total[c];
        snprintf(msg, sizeof msg, "U=%g: mean square slope %.4f (grids %.4f %.4f %.4f, finer %.4f; Cox-Munk %.4f)", s->wind,
                 mss, sl.total[0], sl.total[1], sl.total[2], sl.sub, 0.003f + 0.00512f * s->wind);
        check(mss > 0.005f && mss < 0.12f, msg);
        bool mono = true;
        for (int c = 0; c < kCascades; ++c)
            for (int l = 1; l < 8; ++l) mono = mono && sl.lost[c][l] >= sl.lost[c][l - 1] && sl.lost[c][l] <= sl.total[c] * 1.0001f;
        check(mono, "the slope lost grows with the mip level, up to the cascade's own");
    }
    // the sea is real: a small grid summed directly at a time
    {
        Setup s2;
        s2.n = 16;
        s2.size[0] = 40.f; s2.size[1] = 9.f; s2.size[2] = 2.f;
        std::vector<float> h;
        ocean_spec::h0(s2, calm, h);
        const int n = s2.n;
        double re_max = 0.0, im_max = 0.0;
        const float t = 3.7f;
        for (int x = 0; x < n; ++x)
            for (int z = 0; z < n; ++z) {
                std::complex<double> sum = 0.0;
                for (int kz = 0; kz < n; ++kz)
                    for (int kx = 0; kx < n; ++kx) {
                        const float* o = &h[(static_cast<size_t>(kz) * n + kx) * 4];
                        const float k = std::sqrt(wavenumber(kx, n, s2.size[0]) * wavenumber(kx, n, s2.size[0]) +
                                                  wavenumber(kz, n, s2.size[0]) * wavenumber(kz, n, s2.size[0]));
                        const double w = std::sqrt(kG * k);
                        const std::complex<double> e(std::cos(w * t), std::sin(w * t));
                        const std::complex<double> hk = std::complex<double>(o[0], o[1]) * e + std::complex<double>(o[2], o[3]) * std::conj(e);
                        const double ph = 2.0 * kPi * (static_cast<double>(kx) * x + static_cast<double>(kz) * z) / n;
                        sum += hk * std::complex<double>(std::cos(ph), std::sin(ph));
                    }
                re_max = std::fmax(re_max, std::fabs(sum.real()));
                im_max = std::fmax(im_max, std::fabs(sum.imag()));
            }
        char msg[96];
        snprintf(msg, sizeof msg, "the sea's height is real (largest %.3g m, imaginary %.3g)", re_max, im_max);
        check(re_max > 0.0 && im_max < 1e-5 * (1.0 + re_max), msg);
    }
    printf(g_fail ? "RESULT: %d FAIL\n" : "ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
