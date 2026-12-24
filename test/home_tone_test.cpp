// The colour of daylight in Lara's Home (src/home_tone.h): white by day, gold in its hours, seven o'clock as it always was.
#include "../src/home_tone.h"
#include "../src/home_daylight.h"

#include <cstdio>
#include <vector>

using namespace trmod;
static int bad = 0;
static void check(bool ok, const char* what) { if (!ok) ++bad; std::printf("%s %s\n", ok ? "pass" : "FAIL", what); }
static float lin(int c) { return std::pow(c / 255.f, 2.2f); }
static float lum(const float* c) { return .2126f * c[0] + .7152f * c[1] + .0722f * c[2]; }

int main() {
    using namespace tone;
    check(gold(7.f) > .999f && gold(6.6f) > .999f, "seven in the morning is golden, whole");
    bool white = true;
    for (float h = 8.1f; h < 17.1f; h += .05f) white = white && gold(h) == 0.f;
    check(white, "from eight to five there is none");
    bool none = true;
    for (float h = 20.f; h < 29.f; h += .05f) none = none && gold(std::fmod(h, 24.f)) == 0.f;
    check(none, "nor at night");
    check(gold(18.3f) > .9f && gold(18.8f) > .99f, "gold before sunset");
    float most = 0;
    for (float h = 0; h < 24; h += .01f) most = (std::max)(most, std::fabs(gold(std::fmod(h + .01f, 24.f)) - gold(h)));
    check(most < .025f, "it comes and goes softly");
    bool runs = true;   // the shader's part runs only while there is night in the hour: the gold must not outlast that
    for (int t = 0; t < 1440 * 90; t += 97) { const auto l = daylight::sample(t); if (gold(l.hour) > .02f && l.night <= 0.f) runs = false; }
    check(runs, "the shader works while there is gold to give");

    float s[3];
    sun_of(0, 1, s);
    check(neutral(s), "in Kingsmere too");
    sun_of(0, 0, s);
    check(neutral(s) && !golden(s), "by day the engine's sun is the neutral one");
    sun_of(1, 1, s);
    check(s[0] / s[2] > 1.8f && std::fabs(lum(s) / lum(kNeutral) - 1) < .04f, "in Kingsmere it is golden by itself");
    sun_of(1, 0, s);
    for (int i = 0; i < 3; ++i) s[i] *= kBack[i];
    check(golden(s), "at seven it is the old one, once the shader has turned it");
    check(std::fabs(lum(kNeutral) / lum(kGold) - 1) < .03f, "and as bright");

    // The light baked into the level, before and after: what the shader puts back is what was taken out (laras_home, home_night.inl).
    const struct { int was[3], is[3]; float k[3]; const char* what; } bake[] = {
        {{177, 164, 136}, {168, 165, 160}, {1.1221f, .9869f, .700f}, "the country's sun"},
        {{110, 108, 95}, {104, 107, 109}, {1.1325f, 1.0224f, .7353f}, "the country's shade"}};
    for (const auto& b : bake) {
        float worst = 0, w[3], n[3];
        for (int i = 0; i < 3; ++i) w[i] = lin(b.was[i]), n[i] = lin(b.is[i]), worst = (std::max)(worst, std::fabs(n[i] * b.k[i] / w[i] - 1));
        char line[120];
        std::snprintf(line, sizeof line, "%s: back within %.1f %%, brightness %.2f of the old", b.what, worst * 100, lum(n) / lum(w));
        check(worst < .03f && std::fabs(lum(n) / lum(w) - 1) < .05f, line);
    }

    // The coast's and the hill's: every hue pressed together, and drawn apart again as rk_gold does.
    const int suns[][6] = {{255, 196, 128, 214, 206, 193}, {182, 142, 94, 154, 148, 139}, {177, 164, 136, 167, 165, 160}, {200, 200, 200, 200, 200, 200}};
    for (const auto& u : suns) {
        const float was[3] = {lin(u[0]), lin(u[1]), lin(u[2])}, now[3] = {lin(u[3]), lin(u[4]), lin(u[5])}, top = (std::max)({now[0], now[1], now[2]});
        const float full = (std::max)({was[0], was[1], was[2]});
        float n[3], o[3], q[3];
        for (int i = 0; i < 3; ++i) n[i] = std::pow(was[i] / full, kPressed), q[i] = now[i] / top, o[i] = std::pow(q[i], 1 / kPressed);
        float off = 0, back = 0;
        for (int i = 0; i < 3; ++i) {
            off = (std::max)(off, std::fabs(255 * std::pow(n[i] * lum(was) / lum(n), 1 / 2.2f) - u[3 + i]));
            const float k = o[i] * lum(q) / lum(o) / q[i];
            back = (std::max)(back, std::fabs(255 * std::pow(now[i] * k, 1 / 2.2f) - u[i]));
        }
        char line[120];
        std::snprintf(line, sizeof line, "a sun of %d %d %d by the hill: %d %d %d by day, back within %.1f", u[0], u[1], u[2], u[3], u[4], u[5], back);
        check(off < 1.f && back < 5.f, line);
    }

    // The cubes of light: 40 of one kind are the country's, the others rooms.
    const uint8_t land[4] = {142, 134, 112, 255}, wood[4] = {140, 84, 40, 255}, stone[4] = {120, 122, 124, 255}, dark[4] = {14, 6, 2, 255};
    std::vector<uint8_t> c;
    const auto put = [&](const uint8_t* q, int n) { for (int i = 0; i < n * 6; ++i) c.insert(c.end(), q, q + 4); };
    put(wood, 9); put(land, 40); put(stone, 9); put(dark, 3);
    std::vector<uint8_t> old = c, fresh = c;
    const Cured a = cure(old.data(), 61, true), b = cure(fresh.data(), 61, false);
    check(a.country == 40 && b.country == 0, "an old level's country is turned, a neutral one's is not");
    {   // the level's own: from above, the sides, from below
        const int own[6][3] = {{131, 130, 117}, {124, 111, 86}, {157, 133, 80}, {155, 164, 170}, {138, 130, 111}, {145, 133, 111}};
        std::vector<uint8_t> real, half;
        for (int n = 0; n < 20; ++n) for (const auto& q : own) for (int i = 0; i < 4; ++i) {
            real.push_back(uint8_t(i < 3 ? q[i] : 255));
            half.push_back(uint8_t(i < 3 ? (std::min)(255, int(q[i] * std::pow(1 / kCube[i], 1 / 2.2f) + .5f)) : 255));
        }
        cure(real.data(), 20, true);
        cure(half.data(), 20, false);
        float lo = 9, hi = 0;
        std::printf("     its six sides:");
        for (int q = 0; q < 6; ++q) { const uint8_t* const v = &real[q * 4]; std::printf(" %d %d %d |", v[0], v[1], v[2]); lo = (std::min)(lo, float(v[0]) / v[2]); hi = (std::max)(hi, float(v[0]) / v[2]); }
        std::printf("\n");
        check(lo > .78f && hi < 1.2f, "no side of it is blue or orange");
        check(real == half, "a neutral level comes to the very same");
        float worst = 0;
        for (int i = 0; i < 3; ++i) {
            float was = 0, now = 0;
            for (int q = 0; q < 6; ++q) was += lin(own[q][i]), now += lin(real[q * 4 + i]) * kBack[i];
            worst = (std::max)(worst, std::fabs(now / was - 1));
        }
        check(worst < .02f, "and at seven the light round her is the old one");
    }
    check(a.rooms == 9 && b.rooms == 9, "of the rooms only what is orange");
    const uint8_t* const l = &old[9 * 24], * const w = &old[0];
    std::printf("     country 142 134 112 -> %d %d %d;  a wooden room 140 84 40 -> %d %d %d\n", l[0], l[1], l[2], w[0], w[1], w[2]);
    check(std::abs(l[0] - 129) < 3 && l[1] == 134 && std::abs(l[2] - 140) < 3, "the country's cube is neutral");
    check(w[0] > w[1] && w[1] > w[2] && float(w[0]) / w[2] < 1.45f, "the wooden room is warm, not orange");
    const float x[3] = {lin(140), lin(84), lin(40)}, y[3] = {lin(w[0]), lin(w[1]), lin(w[2])};
    check(std::fabs(lum(y) / lum(x) - 1) < .03f, "and as bright as it was");
    check(!std::memcmp(&old[49 * 24], stone, 4) && !std::memcmp(&old[58 * 24], dark, 4) && w[3] == 255, "stone, dark corners and the fourth byte stay");
    std::vector<uint8_t> twice = old;
    cure(twice.data(), 61, false);
    int off = 0;
    for (size_t i = 0; i < twice.size(); ++i) off = (std::max)(off, std::abs(int(twice[i]) - int(old[i])));
    check(off <= 4, "a second time changes next to nothing");

    const float own[3] = {.928f, -.155f, .338f}, town[3] = {.35f, -.74f, -.57f};
    float t[3];
    turn(own, town, 0, t);
    check(std::fabs(t[0] - own[0]) < .01f && std::fabs(t[1] - own[1]) < .01f, "at Home the sun stands where it stood");
    turn(own, town, 1, t);
    check(std::fabs(t[1] - town[1]) < .01f, "in Kingsmere it is the town's");
    check(in_town(400 * 1024.f) == 0.f && in_town(500 * 1024.f) == 1.f, "and it turns on the road between");
    std::printf(bad ? "RESULT: %d failed\n" : "RESULT: all passed\n", bad);
    return bad != 0;
}
