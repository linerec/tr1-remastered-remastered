// Offline test for country_floor.h: GYM.LND read as laras_home/shire/build.py writes it, and refused when it does not fit.
#include <cstdio>
#include <string>

#include "../src/country_floor.h"
#include "../src/country_year.h"
using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

// 3 x 3 blocks from (10, 20): height 100 a block to the east, 40 to the north; the block (12, 21) keeps its own floor.
static std::vector<uint8_t> file(uint32_t phd) {
    const int32_t n = 7;
    const int32_t head[] = {10, 20, n, n, 2};
    std::vector<uint8_t> b(60 + 3 * n * n);
    memcpy(b.data(), "LND1", 4);
    memcpy(b.data() + 4, head, sizeof head);
    memcpy(b.data() + 24, &phd, 4);
    b[28 + 120 / 8] = 1 << (120 % 8);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            int16_t h = int16_t(i * 50 + j * 20);
            if (i == 5 && j == 3) h = country::OWN;
            memcpy(&b[60 + 2 * (i * n + j)], &h, 2);
            b[60 + 2 * n * n + i * n + j] = uint8_t(i == 2 ? country::Asphalt : country::Grass);
        }
    return b;
}

int main() {
    country::Field f;
    const auto good = file(15656128);
    check(country::parse(good.data(), good.size(), 15656128, f) == nullptr && f.nx == 7 && f.x0 == 10 && f.has(120) && !f.has(121),
          "a file made with the level is taken");
    float up = 0;
    check(country::height(f, 10.25f * 1024, 20.f * 1024, up) && fabsf(up - 25.f) < .01f, "between two samples the slope is even");
    check(country::height(f, 11.f * 1024, 21.5f * 1024, up) && fabsf(up - 160.f) < .01f, "a sample is itself");
    check(!country::height(f, 12.6f * 1024, 21.4f * 1024, up) && !country::height(f, 12.2f * 1024, 21.8f * 1024, up),
          "a block with a house on it keeps the floor of its sector");
    check(country::height(f, 11.9f * 1024, 21.4f * 1024, up) && country::height(f, 12.5f * 1024, 22.1f * 1024, up), "its neighbours do not");
    check(!country::height(f, 9.9f * 1024, 21.f * 1024, up) && !country::height(f, 13.1f * 1024, 21.f * 1024, up) &&
          !country::height(f, 11.f * 1024, 40.f * 1024, up), "outside the field there is no answer");
    check(country::ground(f, 12, 21, up) && fabsf(up - 100.f) < .01f && !country::ground(f, 14, 21, up), "the horizon keeps to the lowest ground around a post");
    check(country::parse(good.data(), good.size(), 15656129, f) != nullptr && f.h.empty(), "a file for another GYM.PHD is refused");
    check(!country::height(f, 11.f * 1024, 21.f * 1024, up) && !country::ground(f, 11, 21, up), "and then the engine keeps to the sectors");
    check(country::parse(good.data(), good.size() - 1, 15656128, f) != nullptr && f.h.empty(), "a file cut short is refused");
    check(country::parse(good.data(), 40, 15656128, f) != nullptr && country::parse(nullptr, 0, 15656128, f) != nullptr, "so is a stump, and none at all");
    auto bad = good;
    // JOY home: a saddle where bilinear interpolation would miss the drawn plane by 64.
    auto saddle = good;
    const int16_t high = 326;
    memcpy(&saddle[60+2*8], &high, 2);
    saddle.insert(saddle.end(), {'D','I','A','G',7,0,0,0,3,0,0,0,0,0,0});
    check(!country::parse(saddle.data(), saddle.size(), 15656128, f) &&
          country::height(f, 10.25f*1024, 20.25f*1024, up) && up==163 &&
          country::height(f, 10.25f*1024, 20.75f*1024, up) && up==183, "both cuts follow the ground triangles");
    saddle.pop_back();
    check(country::parse(saddle.data(), saddle.size(), 15656128, f)!=nullptr, "a short diagonal mask is refused");
    country::Footing planes;
    country::Footing::Plane plane={82,{0,100,0},{0,200,1024},{1024,100,0}};
    const auto* raw=reinterpret_cast<const uint8_t*>(&plane);
    check(planes.load(raw,sizeof plane) && planes.floor(82,256,512,100)==150 &&
          planes.floor(82,800,800,100)==100 && planes.floor(81,256,512,100)==100 &&
          planes.floor(82,256,512,500)==500, "only the lawn in this room and at this height");
    plane.c.x=3000;
    country::Footing broken;
    check(!broken.load(raw,sizeof plane), "an oversized plane is refused");
    bad[3] = '2';
    check(country::parse(bad.data(), bad.size(), 15656128, f) != nullptr, "and another kind of file");
    bad = good;
    const int32_t huge = 1 << 30;
    memcpy(&bad[12], &huge, 4);
    check(country::parse(bad.data(), bad.size(), 15656128, f) != nullptr, "and a size out of a broken head");
    check(country::pale(171) == 0.f && country::pale(19) == 1.f && country::pale(364) == 1.f && country::pale(310) > .3f && country::pale(310) < .8f &&
          country::stands(19) < .6f && country::stands(171) == 1.f, "the turf is green in June and pale in January, and shorter");
    int white = 0, summer = 0;
    float worst = 0, noon = 0, was = country::frost(364, 23.9f, 0, 0);
    for (int d = 0; d < 365; ++d)
        for (int m = 0; m < 48; ++m) {
            const float now = country::frost(d, m * .5f, 0, 0);
            if (m == 14 && now > .5f) ++white;
            if (d > 135 && d < 250) summer += now > 0.f;
            if (m >= 26 && m <= 36) noon = (std::max)(noon, now);
            worst = (std::max)(worst, fabsf(now - was));
            was = now;
        }
    printf("  frost at seven on %d mornings; the most it changes in half an hour %.2f\n", white, worst);
    check(white >= 12 && white <= 45 && summer == 0 && noon == 0.f, "hoar frost on some winter mornings, none in summer, none in the afternoon");
    check(worst < .35f, "and it comes and goes by itself, midnight included");
    check(country::frost(19, 7, 1, 0) == 0.f && country::frost(19, 7, 0, 1) == 0.f, "none in the wet, none under snow");
    printf(g_fail ? "%d FAILED\n" : "ALL PASS\n", g_fail);
    return g_fail != 0;
}
