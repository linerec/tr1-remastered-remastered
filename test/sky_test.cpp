// Offline test for sky_atmo.h: the sun's path, the air's colours by the hour, the photograph's hour, the weather.
#include <chrono>
#include <cmath>
#include <cstdio>

#include "../src/sky_atmo.h"

using namespace trmod;
using namespace trmod::sky;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static float deg(float r) { return r / kDeg; }
// the baked sky toward (azimuth, elevation) in degrees, exposed
static V3 at(const Sky& s, float az, float el) {
    const int i = static_cast<int>(std::fmod(az / 360.f + 1.f, 1.f) * kSW) % kSW;
    int j = static_cast<int>(sky_v(el * kDeg) * kSH);
    j = j < 0 ? 0 : (j >= kSH ? kSH - 1 : j);
    const float* p = &s.rgba[(j * kSW + i) * 4];
    return {p[0], p[1], p[2]};
}
// the hour the sun crosses the horizon between a and b (bisection)
static float crossing(float a, float b) {
    for (int i = 0; i < 40; ++i) {
        const float m = .5f * (a + b);
        if ((elevation(sun_dir(m)) > 0) == (elevation(sun_dir(a)) > 0)) a = m; else b = m;
    }
    return .5f * (a + b);
}

int main() {
    printf("sky_test\n");
    // the sun
    const V3 s7 = sun_dir(kPhotoHour);
    check(std::fabs(deg(azimuth(s7)) - kPhotoAz) < .05f && std::fabs(deg(elevation(s7)) - kPhotoEl) < .05f,
          "at 07:00 the sun is where the photograph has it");
    check(std::fabs(s7.x - kPhotoSun[0]) < 2e-3f && std::fabs(s7.y - kPhotoSun[1]) < 2e-3f && std::fabs(s7.z - kPhotoSun[2]) < 2e-3f,
          "the photograph's table agrees (sky_photo.h)");
    const float rise = crossing(3.f, 9.f), set = crossing(16.f, 23.f);
    printf("    sunrise %.2f, sunset %.2f, noon elevation %.1f\n", rise, set, deg(elevation(sun_dir(kNoon))));
    check(std::fabs(rise - 6.17f) < .15f && std::fabs(set - 19.08f) < .15f, "it rises and sets with the town's golden light");
    // By the season: as high at noon as it should be, never backwards, and the photographed morning, sunrise and sunset as they were.
    for (float want : {16.f, 39.f, 53.f, 62.5f}) {
        float last = -90.f;
        bool up = true;
        for (float h = 5.f; h <= kNoon; h += .05f) { const float e = deg(elevation(sun_dir(h, want * kDeg))); up = up && e > last; last = e; }
        const V3 p = sun_dir(kPhotoHour, want * kDeg), n = sun_dir(kNoon, want * kDeg), d = sun_dir(10.f, want * kDeg);
        check(up && std::fabs(deg(elevation(n)) - want) < .2f && std::fabs(deg(elevation(p)) - kPhotoEl) < .05f && std::fabs(len(d) - 1.f) < 1e-3f &&
              std::fabs(azimuth(d) - azimuth(sun_dir(10.f))) < 1e-3f && std::fabs(sun_dir(6.f, want * kDeg).y - sun_dir(6.f).y) < 1e-6f, "the sun of another season keeps its hours and its place, not its height");
    }
    check(deg(elevation(sun_dir(kNoon))) > 45.f && deg(elevation(sun_dir(1.f))) < -20.f, "high at noon, far down at night");
    const V3 m = moon_dir(23.f);
    check(std::fabs(dot(m, sun_dir(23.f)) + 1.f) < .05f && elevation(m) > 0, "the full moon is up at night, across from the sun");
    for (float v : {-1.f, -.3f, 0.f, .2f, 1.f})
        if (std::fabs(sky_v(sky_el(v * .5f + .5f)) - (v * .5f + .5f)) > 1e-4f) { check(false, "the sky table's rows round-trip"); break; }

    // the weather's numbers
    check(overcast(0, 0) == 0.f && overcast(1, 0) == 1.f && overcast(0, 1) == 1.f && overcast(.03f, 0) > .1f,
          "a drizzle already greys the sky, a downpour or a blizzard covers it");
    check(photo_share(7.f, 0) == 1.f && photo_share(12.5f, 0) == 0.f && photo_share(7.f, 1.f) == 0.f,
          "the photograph at its own hour in clear weather only");

    // the air (the clear tables once, as the worker makes them)
    Tables clear;
    clear.build(1.f);
    const float k = calibrate(clear);
    Sky p;
    bake(clear, kPhotoHour, k, 1.f, p);
    const float a = adapt_light(clear, p.amb * (1.f / p.exposure), p.sun);
    bake(clear, kPhotoHour, k, a, p);
    Sky noon, dusk, night;
    {   // (what the worker spends on an hour: the tables are made only when the haze changes)
        const auto t0 = std::chrono::steady_clock::now();
        bake(clear, 12.6f, k, a, noon);
        const auto t1 = std::chrono::steady_clock::now();
        Tables wet;
        wet.build(haze_of(1.f));
        const auto t2 = std::chrono::steady_clock::now();
        printf("    a bake %.1f ms, the tables for a new haze %.1f ms\n",
               std::chrono::duration<double, std::milli>(t1 - t0).count(),
               std::chrono::duration<double, std::milli>(t2 - t1).count());
    }
    bake(clear, 19.1f, k, a, dusk);
    bake(clear, 23.f, k, a, night);
    const V3 zen = at(noon, 0, 89), hz = at(noon, 0, 2);
    printf("    noon zenith %.3f %.3f %.3f, horizon %.3f %.3f %.3f\n", zen.x, zen.y, zen.z, hz.x, hz.y, hz.z);
    check(zen.z > zen.x * 1.8f && zen.z > zen.y, "the noon sky is blue overhead");
    check(hz.z / hz.x < zen.z / zen.x, "and paler toward the horizon");
    const float saz = deg(azimuth(dusk.sun));
    const V3 glow = at(dusk, saz, 1.f), east = at(dusk, saz + 180.f, 20.f);
    printf("    sunset glow %.3f %.3f %.3f, opposite %.3f %.3f %.3f\n", glow.x, glow.y, glow.z, east.x, east.y, east.z);
    check(glow.x > glow.z * 1.5f, "the sunset is red over the sun");
    check(lum(at(night, 0, 60)) < lum(at(noon, 0, 60)) * .5f && lum(at(night, 0, 60)) > 0.f, "the night is darker, not black");
    // the photographed hour: its own haze, its own picture
    float u[15][4], haze[4];
    Look l;
    l.hour = kPhotoHour;
    uniforms(p, p, l, u, haze);
    check(std::fabs(haze[0] - 1.f) < 1e-3f && std::fabs(haze[2] - 1.f) < 1e-3f && u[0][1] == 1.f,
          "at 07:00 in clear weather the haze and the sky are the photograph's");
    l.hour = 12.6f;
    uniforms(noon, p, l, u, haze);
    check(haze[2] > haze[0] && u[0][1] == 0.f, "at noon the haze is bluer than the golden morning's");
    l.rain = 1.f;
    uniforms(noon, p, l, u, haze);
    check(u[0][2] == 1.f && u[1][3] == 0.f && lum({u[10][0], u[10][1], u[10][2]}) > .1f, "in rain: a cloud deck, no sun");

    printf(g_fail ? "RESULT: %d FAIL\n" : "ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
