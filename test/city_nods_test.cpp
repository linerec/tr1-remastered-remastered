// src/city_nods.cpp without a game or a graphics card: hours, dates, weather, the birds, the balloon.
//   cl /std:c++17 /EHsc /W4 test\city_nods_test.cpp src\city_nods.cpp
#include "../src/almanac.h"
#include "../src/weather.h"
#include "../src/city_data.h"
#include "../src/city_nods.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace trmod { namespace city {
static const char* const kProps[] = {"lamp", "nod_scarf", "nod_bag", "nod_top", "nod_swing_hat", "nod_red_balloon", "nod_wedding_dress", "nod_spout", "nod_lantern", "nod_lantern_out",
                                     "nod_tv_picture0", "nod_tv_picture1", "nod_crow", "nod_frogs"};
static std::vector<Thing> things;
static std::map<unsigned, bool> gone;
const void* section(const char* tag, size_t& bytes) { bytes = things.size() * sizeof(Thing); return memcmp(tag, "THNG", 4) || things.empty() ? nullptr : things.data(); }
int prop(const char* name) { for (int i = 0; i < int(sizeof kProps / sizeof kProps[0]); ++i) if (!strcmp(name, kProps[i])) return i; return -1; }
unsigned first_prop() { return 50; }
void hide(unsigned row, bool on) { gone[row] = on; }
bool thing(unsigned row, Moving& out) { out = {}; out.mesh = things[row].mesh - 50u; out.scale = 1; out.q[3] = 1; return row < things.size(); }
} }
using namespace trmod;
using namespace trmod::city;
static int bad = 0;
#define OK(x) do { if (!(x)) { ++bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static int add(const char* name, float u, float v, float y, uint32_t seed, uint32_t flags = 0x2000) {
    Thing t = {};
    t.p[0] = u * 1024; t.p[1] = y; t.p[2] = v * 1024; t.mesh = uint16_t(50 + prop(name)); t.flags = uint16_t(flags); t.seed = seed; t.scale = 4096; t.reach = 60 * 1024.f;
    things.push_back(t);
    return int(things.size()) - 1;
}
static Walker at(float u, float v, float lx = 0, float lz = 1, float speed = 0) {
    Walker w;
    w.x = w.ex = u * 1024 + kX * 1024; w.z = v * 1024 + kZ * 1024; w.ez = w.z; w.y = 2560; w.ey = 2560 - 700;
    w.lx = lx; w.lz = lz; w.vx = lx * speed; w.vz = lz * speed;
    return w;
}
static Air clock_air;
static std::vector<Moving> run(const Walker& w, const Air& a, int ticks, Blocked b = nullptr) {
    clock_air = a;
    weather::state().rain = a.rain;
    weather::state().wet = a.wet;
    weather::state().cover = a.snow;
    std::vector<Moving> out;
    for (int i = 0; i < ticks; ++i) { out.clear(); nods_air(a); nods_step(w, b); nods_draw(out, .5f); }
    for (const auto& m : out) {
        const float n = m.q[0] * m.q[0] + m.q[1] * m.q[1] + m.q[2] * m.q[2] + m.q[3] * m.q[3];
        OK(std::fabs(n - 1) < 1e-3f);
        for (float p : m.p) OK(std::isfinite(p));
    }
    return out;
}
static uint32_t when(int from, int to, int month = 0, int day = 0, int wet = 0, int snow = 0, int dry = 0) {
    return uint32_t(from | to << 5 | month << 10 | day << 14 | wet << 19 | snow << 20 | dry << 21);
}
static int count(const std::vector<Moving>& v, const char* name) { int n = 0; for (const auto& m : v) n += int(m.mesh) == prop(name); return n; }

int main() {
    const int lamp = add("lamp", 100, 100, 0, 5, 0), hat = add("lamp", 101, 100, 0, when(18, 4)), dawn = add("lamp", 102, 100, 0, when(5, 8)), dated = add("lamp", 103, 100, 0, when(0, 0, 2, 2)),
              frogs = add("nod_frogs", 104, 100, 0, when(0, 0, 0, 0, 1)), snow = add("lamp", 105, 100, 0, when(0, 0, 0, 0, 0, 1));
    add("nod_scarf", 100, 104, 500, 0); add("nod_bag", 101, 104, 300, 0); add("nod_top", 102, 104, 300, 0); add("nod_swing_hat", 103, 104, 900, 0);
    add("nod_wedding_dress", 104, 104, -3000, 0);
    const int spout = add("nod_spout", 130, 100, 0, 0), balloon = add("nod_red_balloon", 160, 100, 1000, 0);
    int lit[4], out[4], birds[30];
    for (int i = 0; i < 4; ++i) { lit[i] = add("nod_lantern", 110.f + i, 110, 1000, uint32_t(i + 1) << 25 | 1u << 24); out[i] = add("nod_lantern_out", 110.f + i, 110, 1000, uint32_t(i + 1) << 25); }
    for (int i = 0; i < 30; ++i) birds[i] = add("nod_crow", 100.f + .1f * i, 140, 1000, uint32_t(i + 12) << 25);
    add("nod_tv_picture0", 100, 108, 300, when(16, 3)); add("nod_tv_picture1", 100, 108, 300, when(16, 3));

    Air noon, night;
    night.hour = 22;
    auto v = run(at(100, 100), noon, 12);
    OK(!gone[lamp]); OK(gone[hat]); OK(gone[dawn]); OK(gone[dated]); OK(gone[frogs]); OK(gone[snow]);
    OK(count(v, "nod_scarf") == 1 && count(v, "nod_bag") == 1 && count(v, "nod_top") == 1 && count(v, "nod_swing_hat") == 1 && count(v, "nod_wedding_dress") == 1);
    OK(count(v, "nod_tv_picture0") + count(v, "nod_tv_picture1") == 0);
    v = run(at(100, 100), night, 12);
    OK(!gone[hat]);
    int seen = 0;
    for (int i = 0; i < 60; ++i) { v = run(at(100, 100), night, 1); const int n = count(v, "nod_tv_picture0"), m = count(v, "nod_tv_picture1"); OK(n + m == 1); seen |= n ? 1 : 2; }
    OK(seen == 3);
    Air a;
    a.hour = 6.5f; run(at(100, 100), a, 12); OK(!gone[dawn]);
    a = {}; a.day = almanac::day_of(2, 2); run(at(100, 100), a, 12); OK(!gone[dated]);
    a = {}; a.rain = .8f; a.wet = .9f; run(at(100, 100), a, 12); OK(!gone[frogs]);
    a.rain = 0; a.wet = .6f; run(at(100, 100), a, 12); OK(!gone[frogs]);           // they stay till it dries
    a.wet = .1f; run(at(100, 100), a, 12); OK(gone[frogs]);
    a = {}; a.snow = 1; run(at(100, 100), a, 12); OK(!gone[snow]);
    // One door an evening, another the next; after midnight still the evening before.
    for (int day = 0; day < 8; ++day) {
        a = {}; a.day = day; a.hour = 20; run(at(110, 100), a, 12);
        int n = 0, which = -1;
        for (int i = 0; i < 4; ++i) { OK(gone[lit[i]] != gone[out[i]]); if (!gone[lit[i]]) { ++n; which = i; } }
        OK(n == 1 && which == day % 4);
        a.day = day + 1; a.hour = .5f; run(at(110, 100), a, 12); OK(!gone[lit[day % 4]]);
        a.hour = 12; run(at(110, 100), a, 12); for (int i = 0; i < 4; ++i) OK(gone[lit[i]]);
    }
    OK(gone[spout]); run(at(129, 100), noon, 12); OK(!gone[spout]); run(at(120, 100), noon, 12); OK(gone[spout]);
    // The birds: none more while she looks, more each time she looked away.
    const auto flock = [&]() { int n = 0; for (int b : birds) n += !gone[b]; return n; };
    run(at(100, 120), noon, 300); OK(flock() == 0);
    run(at(100, 120, 0, -1), noon, 80); OK(flock() == 9);
    run(at(100, 120), noon, 300); OK(flock() == 9);
    run(at(100, 120, 0, -1), noon, 80); OK(flock() == 18);
    for (int i = 0; i < 4; ++i) { run(at(100, 120), noon, 20); run(at(100, 120, 0, -1), noon, 80); }
    OK(flock() == 30);
    // The balloon: tied, comes along with whoever walks by, never into her, never far; goes home when she drives off.
    v = run(at(100, 100), noon, 12); OK(count(v, "nod_red_balloon") == 1 && gone[balloon]);
    float far_ = 0;
    for (int i = 0; i < 1500; ++i) {
        const float u = 158 + i * .02f;
        v = run(at(u, 100, 1, 0, 20.5f), noon, 1);
        for (const auto& m : v) if (int(m.mesh) == prop("nod_red_balloon") && i > 300) far_ = (std::max)(far_, std::hypot(m.p[0] / 1024 - u, m.p[2] / 1024 - 100));
    }
    OK(nods_stats().follows); OK(far_ > .1f && far_ < 3.f);
    printf("balloon: at most %.2f blocks behind\n", far_);
    Walker w = at(188, 100, 1, 0, 200); w.riding = true;
    run(w, noon, 30 * 60); OK(!nods_stats().follows);
    v = run(at(161, 101), noon, 12);
    for (const auto& m : v) if (int(m.mesh) == prop("nod_red_balloon")) OK(std::hypot(m.p[0] / 1024 - 160, m.p[2] / 1024 - 100) < .2f && std::fabs(m.p[1] - 1000) < 60);
    // A wall in front of it: it does not go through.
    run(at(159, 100, 1, 0, 20), noon, 5);
    v = run(at(170, 100, 1, 0, 20), noon, 200, [](const float p[3], const float q[3]) { return p[0] < 165 * 1024.f && q[0] >= 165 * 1024.f; });
    for (const auto& m : v) if (int(m.mesh) == prop("nod_red_balloon")) OK(m.p[0] < 165 * 1024.f);
    things.clear();
    nods_step(at(1, 1), nullptr); v.clear(); nods_draw(v, 1); OK(v.empty());
    printf(bad ? "%d FAILED\n" : "all good\n", bad);
    return bad;
}

namespace trmod {
namespace year {
int today() { return clock_air.day; }
float hour() { return clock_air.hour; }
}
namespace market { void frame_up(unsigned, bool) {} }
}
