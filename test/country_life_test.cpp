// Offline test for country_herd.h and country_life.h: a herd keeps to its field, to its pace and out of each other's way
// for an hour, walks off when somebody comes near, and its hooves do not slide; the parts of GYM.LND read as written.
#include <cstdio>
#include <cstdlib>

#include "../src/country_life.h"
using namespace trmod;
using namespace trmod::country;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
static Gait stride() {                                      // no captured one here: a plain swing does for the arithmetic
    Gait g;
    for (int i = 0; i < 32; ++i) { g.thigh.push_back(.5f * std::sin(kTau * i / 32)); g.knee.push_back((std::max)(0.f, .9f * std::sin(kTau * i / 32 + 1))); }
    for (int i = 0; i < 64; ++i) { g.look.push_back(.01f * i); g.nod.push_back(0); }
    return g;
}
static void herd(bool cow) {
    printf("%s\n", cow ? "cows" : "sheep");
    Herd h;
    h.cow = cow;
    h.field = {{0, 0}, {30, 2}, {34, 26}, {18, 30}, {16, 18}, {-2, 20}};            // with a corner that goes in
    h.settle(5, 14, 12, 9, 11, false);
    check(h.beast.size() == 11, "eleven find room");
    bool in = true, slow = true, apart = true, turns = true;
    int doing[5] = {};
    const Habit& k = habits(cow);
    float walked = 0;
    for (int s = 0; s < 3600 * 30; ++s) {
        const auto was = h.beast;
        h.step(1.f / 30, 500, 500, 1, false, (s / 9000) & 1);
        for (size_t i = 0; i < h.beast.size(); ++i) {
            const Beast &a = h.beast[i], &b = was[i];
            in = in && inside(h.field, a.x, a.z);
            const float v = std::hypot(a.x - b.x, a.z - b.z) * kBlock / kMetre * 30;
            slow = slow && v < k.stroll * 1.8f;
            turns = turns && std::fabs(std::remainder(a.yaw - b.yaw, kTau)) < k.turn / 30 * 1.05f;
            walked += a.walked - b.walked;
            ++doing[a.doing];
        }
        if (s % 30 == 0) for (size_t i = 0; i < h.beast.size(); ++i) for (size_t j = 0; j < i; ++j)
            apart = apart && std::hypot(h.beast[i].x - h.beast[j].x, h.beast[i].z - h.beast[j].z) * kBlock > k.apart * kMetre * .8f;
    }
    check(in, "nobody leaves the field in an hour");
    check(slow && turns, "nobody goes faster or turns quicker than such an animal does");
    check(apart, "nobody stands in another");
    const float all = 11.f * 3600 * 30;
    printf("    grazes %.0f %%, steps %.0f %%, looks %.0f %%, walks %.0f %%, lies %.0f %%; %.0f m each\n", doing[0] * 100 / all, doing[1] * 100 / all, doing[2] * 100 / all, doing[3] * 100 / all, doing[4] * 100 / all, walked / 11);
    check(doing[0] > .35f * all && doing[1] > .02f * all && doing[4] < .5f * all, "most of the time it eats");
    // Somebody walks into the middle of them.
    float least = 1e9f;
    for (int s = 0; s < 20 * 30; ++s) h.step(1.f / 30, 14, 12, 1, false, true);
    for (const Beast& b : h.beast) if (b.doing != Lies) least = (std::min)(least, std::hypot(b.x - 14, b.z - 12) * kBlock / kMetre);
    printf("    the nearest one on its feet is %.1f m away after twenty seconds\n", least);
    check(least > k.shy * .45f, "they make room for whoever comes");
}

int main() {
    herd(false);
    herd(true);
    const Gait g = stride();
    check(std::fabs(g.idle(g.look, 5.9f) - g.idle(g.look, 6.1f)) < .02f, "a head goes there and back without a jump");
    // While a foot is down it goes back under the body as fast as the body goes on: over half a stride about half a stride.
    float swing = 0;
    for (int i = 0; i < 4; ++i) { float lo = 9, hi = -9; for (int s = 0; s < 64; ++s) { const Leg l = leg(g, i, s / 64.f, 1); lo = (std::min)(lo, l.upper); hi = (std::max)(hi, l.upper); } swing += (hi - lo) / 4; }
    check(swing > .3f && swing < 1.2f, "legs swing as far as legs do");

    // The parts of the file.
    std::vector<uint8_t> b(60 + 3 * 9, 0);
    const int32_t head[] = {0, 0, 3, 3, 2};
    memcpy(b.data(), "LND1", 4); memcpy(&b[4], head, sizeof head);
    const uint32_t phd = 7;
    memcpy(&b[24], &phd, 4);
    const auto part = [&](const char* tag, const void* p, uint32_t n) { const auto* c = static_cast<const uint8_t*>(p); b.insert(b.end(), tag, tag + 4); b.insert(b.end(), reinterpret_cast<const uint8_t*>(&n), reinterpret_cast<const uint8_t*>(&n) + 4); b.insert(b.end(), c, c + n); };
    struct { uint32_t n; Place p; } one = {1, {HerdSpot, 0, 9, 1, 2, 3, 0, 0, 5, 0, 0, 0, 11}};
    struct { uint32_t n, m; P2 at[3]; } line = {1, 3, {{0, 0}, {1, 0}, {1, 1}}};
    struct { uint32_t n; Season s[3]; } season = {3, {{6613, 100, 6700, 0}, {6613, 300, 6701, 0}, {6614, 10, 6702, 0}}};
    part("PLCE", &one, sizeof one); part("LINE", &line, sizeof line); part("SEAS", &season, sizeof season);
    Field f;
    Life l;
    check(parse(b.data(), b.size(), 7, f) == nullptr && f.more.size() == 3 && read(f, l) && l.place.size() == 1 && l.line[0].size() == 3 && l.place[0].n == 11, "places, lines and seasons read as written");
    check(season_file(l.season, 6613, 120) == 6700 && season_file(l.season, 6613, 340) == 6701 && season_file(l.season, 6613, 5) == 6701 && season_file(l.season, 1, 5) == 0,
          "a picture wears the last thing that was given to it, over the new year too");
    auto cut = b;
    cut.pop_back();
    check(parse(cut.data(), cut.size(), 7, f) != nullptr && f.h.empty() && f.more.empty(), "a part cut short spoils the file");
    b[60 + 27 + 8 + 4 + 40] = 5;                             // the herd's field is line 5 now
    check(parse(b.data(), b.size(), 7, f) == nullptr && !read(f, l) && l.place.empty(), "a place without its line, and nothing lives there");
    printf(g_fail ? "%d FAILED\n" : "ALL PASS\n", g_fail);
    return g_fail != 0;
}
