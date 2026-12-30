// city_physics_test [CITY.TRC]: the city's physics against a yard built here, then against the real city when its file
// is
// given. What the module says is checked with the raw sections of the file, not with its own outlines.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include "../src/city_data.h"
#include "../src/city_physics.h"
#include "../src/foot_search.h"
using namespace trmod;
using namespace trmod::cityphys;

static int errors = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d  %s\n", __LINE__, #x); ++errors; } } while (0)

struct BodyRow { uint8_t kind, matter, flags, parts; uint32_t first;
    float mass, friction, bounce, snap, half[3], mid[3]; };
struct PartRow { uint16_t shape, turn; float share, half[3], mid[3]; };
struct WallRow { float a[2], b[2], half, low, high; uint32_t matter; };
struct PrismRow { uint32_t first, count; float low, high; };
struct PlatRow { float a[3], b[3], half, thick; uint32_t surface, pad[3]; };

// ---------------------------------------------------------------------------------------------- where sections come
// from
// 64 blocks of flat stone with a road, a dock, a bridge, two houses and some props
struct Yard {
    std::vector<int16_t> high;
    std::vector<uint8_t> surf;
    std::vector<float> ring;
    std::vector<PrismRow> prism;
    std::vector<BodyRow> body;
    std::vector<PartRow> part;
    std::vector<city::Thing> thing;
    std::vector<city::Mesh> mesh;
    std::vector<city::Chunk> chunk;
    std::vector<PlatRow> plat;
    std::vector<WallRow> wall;
};
static Yard yard;
static city::File file;
static bool whole = true;               // false: only ground and houses

template<class T> static const void* give(const std::vector<T>& v, size_t& n)
    { n = v.size() * sizeof(T); return v.empty() ? nullptr : v.data(); }
static const void* from_yard(const char* tag, size_t& n) {
    n = 0;
    if (!strcmp(tag, "HGHT")) return give(yard.high, n);
    if (!strcmp(tag, "SURF")) return give(yard.surf, n);
    if (!strcmp(tag, "RING")) return give(yard.ring, n);
    if (!strcmp(tag, "PRSM")) return give(yard.prism, n);
    if (!whole) return nullptr;
    if (!strcmp(tag, "BODY")) return give(yard.body, n);
    if (!strcmp(tag, "PART")) return give(yard.part, n);
    if (!strcmp(tag, "THNG")) return give(yard.thing, n);
    if (!strcmp(tag, "MESH")) return give(yard.mesh, n);
    if (!strcmp(tag, "CHNK")) return give(yard.chunk, n);
    if (!strcmp(tag, "PLAT")) return give(yard.plat, n);
    if (!strcmp(tag, "WALL")) return give(yard.wall, n);
    return nullptr;
}
static const void* from_file(const char* tag, size_t& n) { return file.get<uint8_t>(tag, n); }

enum { CRATE, LAMP, SKIP };             // the yard's props
constexpr float kArch = 900;
static void lay() {
    const int S = 64, H = 2 * S + 1, Q = 4 * S;
    yard.high.assign(size_t(H) * H, 0);
    yard.surf.assign(size_t(Q) * Q, 1);
    for (int i = 0; i < Q; ++i) for (int j = 0; j < Q; ++j) {
        uint8_t& s = yard.surf[size_t(i) * Q + j];
        if (j >= 80 && j < 104) s = 8;                          // a road along x, z 20 to 26
        if (j >= 200) s = i >= 100 && i < 124 ? 32 | 1 : 6;     // a dock from z 50, a bridge over it at x 25 to 31
    }
    const auto house = [](std::initializer_list<float> blocks, float low, float high) {
        yard.prism.push_back({uint32_t(yard.ring.size() / 2), uint32_t(blocks.size() / 2), low, high});
        for (float b : blocks) yard.ring.push_back(b * 1024);
    };
    house({30, 30, 34, 30, 34, 36, 30, 36}, -200, 4000);
    house({34, 30, 38, 30, 38, 34, 36, 34, 36, 36, 34, 36}, -200, 3000);    // wall to wall with the first, and an L
    house({54, 28, 58, 28, 58, 34, 54, 34}, kArch, 4000);                   // on posts: one walks under it
    house({58, 28, 59, 28, 59, 34, 58, 34}, -200, 2000);                    // and a lower one beside
    house({40, 40, 44, 40, 44, 41, 40, 41}, -200, 2600);                    // a block with a house in the middle that touches no street
    house({40, 44, 44, 44, 44, 45, 40, 45}, -200, 2600);
    house({40, 41, 41, 41, 41, 44, 40, 44}, -200, 2600);
    house({43, 41, 44, 41, 44, 44, 43, 44}, -200, 2600);
    house({41, 41, 43, 41, 43, 44, 41, 44}, -200, 2000);
    house({54, 40, 62, 40, 62, 41, 54, 41}, -200, 3000);                    // four rows round a court
    house({54, 47, 62, 47, 62, 48, 54, 48}, -200, 3000);
    house({54, 41, 55, 41, 55, 47, 54, 47}, -200, 3000);
    house({61, 41, 62, 41, 62, 47, 61, 47}, -200, 3000);
    house({46, 6, 52.6f, 6, 52.6f, 6.3f, 46, 6.3f}, -200, 2000);            // a thin wall, and five cupboards along it
    for (float x : {46.f, 47.5f, 49.f, 50.5f, 52.f}) house({x, 6.3f, x + .6f, 6.3f, x + .6f, 7, x, 7}, -200, 900);
    yard.part = {{0, 0, 1, {156, 150, 156}, {0, 150, 0}}, {1, 0, 1, {60, 1900, 60}, {0, 1900, 0}},
        {0, 0, 1, {660, 290, 350}, {0, 290, 0}}};
    yard.body = {{2, WOOD, 0, 1, 0, 22, .55f, .2f, 0, {156, 150, 156}, {0, 150, 0}},
        {1, STEEL, 3, 1, 1, 115, .45f, .1f, 4500, {60, 1900, 60}, {0, 1900, 0}},
                 {1, STEEL, 0, 1, 2, 4000, .45f, .1f, 0, {660, 290, 350}, {0, 290, 0}}};
    yard.mesh.resize(4);
    yard.chunk.resize(1);
    const auto thing = [](int kind, float x, float y, float z, float turn = 0) {
        city::Thing t = {};
        t.p[0] = x * 1024; t.p[1] = y; t.p[2] = z * 1024;
        t.yaw = uint16_t(int(turn / 6.2831853f * 65536) & 65535);
        t.scale = 4096; t.mesh = uint16_t(kind); t.reach = 50 * 1024;
        yard.thing.push_back(t);
    };
    for (int k = 0; k < 4; ++k) thing(CRATE, 10, 300.f * k, 10);            // 0 to 3: a stack
    thing(LAMP, 20, 0, 15);                                                 // 4
    thing(SKIP, 40, 0, 15, .5f);                                            // 5
    thing(CRATE, 15, 0, 40);                                                // 6
    thing(CRATE, 34, 0, 29.8f);                                             // 7: against a house
    thing(CRATE, 50, 0, 40);                                                // 8, 9: a block apart
    thing(CRATE, 51, 0, 40);
    yard.plat = {{{10 * 1024.f, 0, 50.6f * 1024}, {13 * 1024.f, -2420, 50.6f * 1024}, 691, 1e6f, 1, {}}};
    yard.wall = {{{45 * 1024.f, 10 * 1024.f}, {45 * 1024.f, 30 * 1024.f}, 60, -60, 760, BRICK}};
}

// ---------------------------------------------------------------------------------------------- the raw file as
// referee
static const float* g_ring;
static const PrismRow* g_prism;
static size_t g_prisms;
static std::vector<std::vector<uint32_t>> g_near;       // prisms by squares of 8 blocks
static int g_side;

static void referee(Section get) {
    size_t n = 0;
    g_ring = static_cast<const float*>(get("RING", n));
    g_prism = static_cast<const PrismRow*>(get("PRSM", n));
    g_prisms = n / sizeof(PrismRow);
    get("SURF", n);
    g_side = int(sqrt(double(n)) / 32 + .5);
    g_near.assign(size_t(g_side) * g_side, {});
    for (uint32_t i = 0; i < g_prisms; ++i) {
        float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
        for (uint32_t k = 0; k < g_prism[i].count; ++k) {
            const float* p = g_ring + 2 * size_t(g_prism[i].first + k);
            x0 = (std::min)(x0, p[0]); x1 = (std::max)(x1, p[0]); z0 = (std::min)(z0, p[1]); z1 = (std::max)(z1, p[1]);
        }
        for (int a = (std::max)(0, int(x0 - 2048) / 8192); a <= (std::min)(g_side - 1, int(x1 + 2048) / 8192); ++a)
            for (int b = (std::max)(0, int(z0 - 2048) / 8192); b <= (std::min)(g_side - 1, int(z1 + 2048) / 8192);
                ++b) g_near[size_t(a) * g_side + b].push_back(i);
    }
}
// How far a point is outside the nearest house that stands between low and high; negative inside.
static float outside(float x, float z, float low, float high) {
    float best = 1e9f;
    const int a = int(x) / 8192, b = int(z) / 8192;
    if (a < 0 || b < 0 || a >= g_side || b >= g_side) return best;
    for (uint32_t i : g_near[size_t(a) * g_side + b]) {
        const PrismRow& p = g_prism[i];
        if (p.low >= high || p.high <= low) continue;
        bool in = false;
        float d = 1e18f;
        for (uint32_t k = 0, j = p.count - 1; k < p.count; j = k++) {
            const float *u = g_ring + 2 * size_t(p.first + j), *v = g_ring + 2 * size_t(p.first + k);
            if ((u[1] > z) != (v[1] > z) && x < (v[0] - u[0]) * (z - u[1]) / (v[1] - u[1]) + u[0]) in = !in;
            const float ex = v[0] - u[0], ez = v[1] - u[1],
                t = (std::min)((std::max)(((x - u[0]) * ex + (z - u[1]) * ez) / (ex * ex + ez * ez), 0.f), 1.f);
            d = (std::min)(d, (x - u[0] - ex * t) * (x - u[0] - ex * t) + (z - u[1] - ez * t) * (z - u[1] - ez * t));
        }
        best = (std::min)(best, in ? -sqrtf(d) : sqrtf(d));
    }
    return best;
}
static void rest(const float* focus, int steps = 1) { for (int i = 0; i < steps; ++i) step(focus); }
static void settle(const float* focus) {        // until the ground round the focus is in
    for (const auto t = std::chrono::steady_clock::now();
        std::chrono::steady_clock::now() - t < std::chrono::seconds(20);) {
        step(focus);
        if (!stats().waiting) return;
        std::this_thread::yield();
    }
    CHECK(!"the ground never came");
}
static const Moved* find(const Snapshot& s, int thing) {
    for (int i = 0; i < s.count; ++i) if (int(s.item[i].thing) == thing) return s.item + i;
    return nullptr;
}
static Stand walk(float x, float y, float z, float dx, float dz, int who = -1) {
    Walk w;
    w.from[0] = x; w.from[1] = y; w.from[2] = z;
    w.to[0] = x + dx; w.to[1] = y; w.to[2] = z + dz;
    w.who = who;
    return slide(w);
}

// ---------------------------------------------------------------------------------------------- the yard
static std::atomic<bool> g_reading{true};
static std::atomic<int> g_torn{0}, g_read{0};
static void reader() {                  // the render thread: every snapshot is whole and none is older than the last
    uint32_t last = 0;
    while (g_reading) {
        const Snapshot& s = moved();
        bool good = s.step >= last && s.count >= 0 && s.count <= 512;
        for (int i = 0; good && i < s.count; ++i) {
            const Moved& m = s.item[i];
            good = m.thing < yard.thing.size()
                && fabsf(m.q[0] * m.q[0] + m.q[1] * m.q[1] + m.q[2] * m.q[2] + m.q[3] * m.q[3] - 1) < 1e-3f;
        }
        good = good && s.step >= last;
        last = s.step;
        g_torn += !good;
        ++g_read;
    }
}
static void nothing_loaded() {
    const float a[3] = {1000, 0, 1000}, b[3] = {2000, 0, 3000};
    CHECK(!ready());
    step(a);
    const Stand s = walk(1000, 0, 1000, 50, 60);
    CHECK(s.pos[0] == 1050 && s.pos[2] == 1060 && s.kind == NOTHING);
    Box c;
    c.to[0] = 70;
    CHECK(push_box(c).pos[0] == 70);
    CHECK(!ray(a, b).hit);
    impulse(3, a, b);
    blast(a, 500, 500);
    restore();
    CHECK(moved().count == 0 && stats().bodies == 0 && ground(5, 0, 5) == 0 && under(5, 5, 5).y == 0);
    close();
}
// Under a storey that juts out, and on a roof: what is met going up or down ends the way there and throws nobody aside.
static void over_and_on() {
    const auto at = [](float x, float y, float z, float dx = 0, float dz = 0, float climb = 170) {
        Walk w;
        w.from[0] = x * 1024; w.from[2] = z * 1024; w.from[1] = w.to[1] = y;
        w.to[0] = w.from[0] + dx; w.to[2] = w.from[2] + dz;
        w.climb = climb; w.who = -1;
        return slide(w);
    };
    int thrown = 0, told = 0, tries = 0;
    for (float x = 53.6f; x < 59.6f; x += .05f) for (float z = 27.6f; z < 34.4f; z += .05f) {
        const Stand foot = at(x, 0, z, 0, 0, 110);
        if (std::hypot(foot.pos[0] - x * 1024, foot.pos[2] - z * 1024) > 1) continue;      // the lower house, or against it
        for (float y = 0; y <= 700; y += 40) {              // (higher her head never gets: walk() in city_game.cpp ends the rise at once)
            ++tries;
            const Stand s = at(x, y, z);
            thrown += s.stuck || std::hypot(s.pos[0] - x * 1024, s.pos[2] - z * 1024) > 4;       // a hair's breadth at its rim
            const bool under_ = x > 54 && x < 58 && z > 28 && z < 34;
            if (under_) told += (s.over == kArch) != (y + 760 > kArch);
        }
    }
    CHECK(tries > 100000 && thrown == 0 && told == 0);
    // In: walking under it; not in: leaping at its side.
    CHECK(std::fabs(at(53.7f, 0, 31, 900, 0, 110).pos[0] - (53.7f * 1024 + 900)) < 1);
    const Stand side = at(53.7f, 400, 31, 900, 0);
    CHECK(side.kind == BUILDING && side.pos[0] < 54 * 1024 - 105 && side.over > 1e8f);
    // Down on its roof, from anywhere over it; and from there off its edge.
    int slid = 0;
    for (float x = 54.3f; x < 57.8f; x += .1f) for (float z = 28.3f; z < 33.8f; z += .1f) for (float deep : {20.f, 150.f, 400.f}) {
        const Stand s = at(x, 4000 - deep, z);               // less than her step: it is one, and nothing is said
        slid += s.stuck || (deep > 170 ? s.on != 4000 : s.on > 0) || std::hypot(s.pos[0] - x * 1024, s.pos[2] - z * 1024) > 1;
    }
    CHECK(slid == 0);
    const Under roof = over(56 * 1024.f, 4010, 31 * 1024.f, 170, 40, nullptr, 0), street = over(56 * 1024.f, 0, 31 * 1024.f, 170, 40, nullptr, 0);
    CHECK(roof.kind == BUILDING && roof.y == 4000 && street.kind == NOTHING);
    CHECK(std::fabs(at(54.2f, 4000, 31, -900, 0, 110).pos[0] - (54.2f * 1024 - 900)) < 1);
    // A passage: the storey over it does not make its side wall into air. (The lower house ends the arch at x 58.)
    const Stand along_ = at(57.6f, 0, 31, 700, 0, 110), leaping = at(57.6f, 120, 31, 700, 0);
    CHECK(along_.kind == BUILDING && along_.pos[0] < 58 * 1024 - 105 && leaping.pos[0] < 58 * 1024 - 105);
    // And a house shut in on every side by its neighbours has a roof all the same.
    const Under court = over(42 * 1024.f, 2050, 42.5f * 1024.f, 170, 40, nullptr, 0);
    CHECK(court.kind == BUILDING && court.y == 2000 && at(42, 1700, 42.5f).on == 2000);
    // Between two cupboards the wall behind them is a wall.
    int gone = 0;
    for (float x : {47.05f, 48.55f, 50.05f, 51.55f}) gone += at(x, 0, 6.8f, 0, -900, 110).pos[2] < 6.3f * 1024 + 105;
    CHECK(gone == 0);
    // Whom something has been put into, deep down: he still comes out.
    const Stand deep = at(58.5f, 0, 31);
    CHECK(!deep.stuck && deep.on < 0 && std::hypot(deep.pos[0] - 58.5f * 1024, deep.pos[2] - 31 * 1024.f) > 500);
}
// Is she shut in? In the court, yes; in the street before it, no; and from the roof over it one gets down on either side.
static void shut_in() {
    const auto ask = [](float x, float y, float z) {
        foot::Search s;
        s.begin({x * 1024, y, z * 1024, false});
        int ticks = 0;
        while (s.step(24) == foot::Search::Looking && ++ticks < 100000) {}
        return std::pair<foot::Search::Verdict, size_t>(s.verdict(), s.places());
    };
    const auto court = ask(58, 0, 44), street = ask(50, 0, 44), roof = ask(58, 3000, 40.5f);
    CHECK(court.first == foot::Search::ShutIn && court.second > 80 && court.second < 200);
    CHECK(street.first == foot::Search::Free && roof.first == foot::Search::Free);
    foot::Search s;
    s.begin({58 * 1024.f, 0, 44 * 1024.f, false});
    while (s.step(24) == foot::Search::Looking) {}
    CHECK(s.knows(56 * 1024.f, 43 * 1024.f, 700) && !s.knows(50 * 1024.f, 44 * 1024.f, 700));
    // Down to the water and out of it: only where it is low enough. The yard's dock has no stairs but one.
    foot::Spot to;
    char how = 0;
    CHECK(foot::go({20 * 1024.f, 0, 49.8f * 1024.f, false}, 0, 512, to, how) && how == 's' && to.swims);
    CHECK(!foot::go({20 * 1024.f, foot::kWaterY, 50.4f * 1024.f, true}, 4, 512, to, how));
}
static void in_yard() {
    constexpr float B = 1024;
    std::string why;
    CHECK(load(from_yard, why));
    if (!ready()) { printf("yard: %s\n", why.c_str()); return; }
    const float focus[3] = {20 * B, 0, 20 * B};
    settle(focus);
    over_and_on();
    shut_in();

    // A wall, head on and slanting, faster than he is wide.
    Stand s = walk(32 * B, 0, 29 * B, 0, 1500);
    CHECK(s.kind == BUILDING && s.index == 0 && fabsf(s.pos[2] - (30 * B - 112)) < .1f && s.normal[2] < -.999f);
    s = walk(32 * B, 0, 29.8f * B, 150, 200);
    CHECK(fabsf(s.pos[0] - (32 * B + 150)) < .1f && fabsf(s.pos[2] - (30 * B - 112)) < .1f);
    // Along two houses that share a front: no catching at the joint, from either side.
    for (float way : {1.f, -1.f}) {
        float x = (34 - way) * B, slow = 1e9f;
        for (int i = 0; i < 40; ++i) {
            const Stand t = walk(x, 0, 30 * B - 112, way * 47, 30);
            slow = (std::min)(slow, (t.pos[0] - x) * way);
            CHECK(fabsf(t.pos[2] - (30 * B - 112)) < .6f);
            x = t.pos[0];
        }
        CHECK(slow > 46.9f);
    }
    // The inner corner of the L: he goes in and stays put.
    float x = 36.6f * B, z = 34.6f * B, wander = 0;
    for (int i = 0; i < 60; ++i) {
        const Stand t = walk(x, 0, z, -55, -40);
        const float nx = roundf(t.pos[0]), nz = roundf(t.pos[2]);
        if (i > 20) wander = (std::max)(wander, fabsf(nx - x) + fabsf(nz - z));
        x = nx; z = nz;
    }
    CHECK(wander == 0 && fabsf(x - (36 * B + 112)) <= 1 && fabsf(z - (34 * B + 112)) <= 1);
    // A garden wall 760 high, over it when he is up there.
    CHECK(walk(44.8f * B, 0, 20 * B, 200, 0).kind == WALL);
    CHECK(walk(44.8f * B, 700, 20 * B, 200, 0).kind == NOTHING);
    // The turned skip, and under its height.
    s = walk(40 * B, 0, 13 * B, 0, 3000);
    CHECK(s.kind == PROP && s.index == 5 && s.matter == STEEL);
    CHECK(walk(40 * B, 600, 14 * B, 0, 200).kind == NOTHING);

    // Floors.
    CHECK(ground(5 * B, 0, 22 * B) == -48 && ground(5 * B, 0, 10 * B) == 0);
    CHECK(ground(5 * B, 0, 55 * B) == -4260);
    CHECK(ground(27 * B, 0, 55 * B) == 0 && ground(27 * B, -2560, 55 * B) == -4260);
    CHECK(fabsf(ground(11.5f * B, 0, 50.6f * B) + 1210) < 1);
    CHECK(under(40 * B, 600, 15 * B).kind == PROP && under(40 * B, 600, 15 * B).y == 580
        && under(40 * B, 0, 15 * B).kind == GROUND);
    // Up and down the stairs, on the engine's slope.
    x = 13 * B;
    for (int i = 0; i < 80 && x > 10.1f * B; ++i) x = walk(x, ground(x, 0, 50.6f * B), 50.6f * B, -47, 0).pos[0];
    CHECK(x <= 10.1f * B);
    for (int i = 0; i < 180; ++i) x = walk(x, ground(x, 0, 50.6f * B), 50.6f * B, 20, 0).pos[0];
    CHECK(x > 12 * B);
    // From the water the stairs are a wall.
    CHECK(walk(11 * B, -2560, 52 * B, 0, -1024).kind == GROUND);

    // Rays.
    const auto shoot = [&](float ax, float ay, float az, float bx, float by, float bz, unsigned see = SEE_ALL) {
        const float a[3] = {ax * B, ay, az * B}, b[3] = {bx * B, by, bz * B};
        return ray(a, b, see);
    };
    Ray r = shoot(32, 700, 20, 32, 700, 40);
    CHECK(r.hit && r.kind == BUILDING && fabsf(r.at[2] - 30 * B) < 1 && r.normal[2] < -.99f);
    r = shoot(5, 700, 10, 5, -700, 12);
    CHECK(r.hit && r.kind == GROUND && fabsf(r.at[1]) < 1 && r.normal[1] > .99f && r.matter == COBBLES);
    r = shoot(5, 100, 22, 5, -47, 22);
    CHECK(!r.hit);
    r = shoot(5, -30, 23, 5, -30, 30);
    CHECK(r.hit && fabsf(r.at[2] - 26 * B) < 1 && r.normal[2] < -.99f);     // the kerb
    r = shoot(5, 0, 55, 5, -4000, 55);
    CHECK(r.hit && r.matter == WATER && fabsf(r.at[1] + 2560) < 1);
    r = shoot(27, -2000, 55, 27, 500, 55);
    CHECK(r.hit && fabsf(r.at[1] + 420) < 1 && r.normal[1] < -.99f);        // the bridge from below
    r = shoot(5, -1000, 55, 5, -1000, 40);
    CHECK(r.hit && fabsf(r.at[2] - 50 * B) < 1 && r.matter == STONE);       // the quay
    // The front of the turned skip is where city_shaders.h puts it: p + (cos*x + sin*z, y, sin*x - cos*z).
    const float yaw = yard.thing[5].yaw * (6.2831853f / 65536), nx = sinf(yaw), nz = -cosf(yaw),
        sx = 40 + nx * 350 / B, sz = 15 + nz * 350 / B;
    r = shoot(sx + nx * .5f, 290, sz + nz * .5f, sx - nx * .1f, 290, sz - nz * .1f);
    CHECK(r.hit && r.index == 5 && fabsf(r.t - 5 / 6.f) < .01f && r.normal[0] * nx + r.normal[2] * nz > .999f);
    r = shoot(10, 450, 5, 10, 450, 20);
    CHECK(r.hit && r.kind == PROP && r.index == 1 && r.matter == WOOD);
    CHECK(!shoot(10, 450, 5, 10, 450, 18, SEE_FIXED).hit);

    // The stack: hit softly it shivers and sleeps again, all of it.
    CHECK(moved().count == 0 && stats().bodies == 0);
    const float at[3] = {10 * B, 450, 10 * B - 156}, soft[3] = {0, 0, 4}, hard[3] = {0, 0, 160};
    impulse(1, at, soft);
    rest(focus, 90);
    CHECK(stats().awake == 0);
    for (int i = 0; i < moved().count; ++i) CHECK(fabsf(moved().item[i].p[2] - 10 * B) < 40);
    impulse(1, at, hard);
    rest(focus, 3);
    CHECK(find(moved(), 1) && find(moved(), 1)->p[2] > find(moved(), 1)->p0[2]);
    rest(focus, 240);
    CHECK(stats().awake == 0 && stats().lost == 0);
    for (int i = 0; i < moved().count; ++i) {      // and a ray finds each crate as it lies
        const Moved& m = moved().item[i];
        const float *q = m.q, up[3] = {2 * (q[0] * q[1] - q[2] * q[3]), 1 - 2 * (q[0] * q[0] + q[2] * q[2]),
            2 * (q[1] * q[2] + q[0] * q[3])};
        float a[3], b[3];
        for (int k = 0; k < 3; ++k) { a[k] = m.p[k] + up[k] * 500; b[k] = m.p[k] + up[k] * 200; }
        const Ray t = ray(a, b);
        CHECK(t.hit && t.kind == PROP && (t.index != int(m.thing) || fabsf(t.t - 2 / 3.f) < .02f));
    }
    int low = 0;
    for (int i = 0; i < moved().count; ++i) {
        CHECK(moved().item[i].p[1] > -60);
        low += moved().item[i].p[1] < 200;
    }
    CHECK(moved().count >= 2 && low >= 1);
    restore();
    CHECK((step(focus), moved().count == 0));

    // He kicks a crate along and is not held up by it; between him and a wall it stops him.
    float px = 14 * B, bump = 0;
    for (int i = 0; i < 40; ++i) {
        const Stand t = walk(px, 0, 40 * B, 47, 0, 0);
        bump = (std::max)(bump, 47 - (t.pos[0] - px));
        px = t.pos[0];
        step(focus);
    }
    CHECK(bump < .01f && find(moved(), 6) && find(moved(), 6)->p[0] > px);
    z = 29 * B;
    for (int i = 0; i < 40; ++i) { z = walk(34 * B, 0, z, 0, 47, 0).pos[2]; step(focus); }
    CHECK(z < 30 * B - 112 + .1f);
    restore();

    // Slowly, a crate into the next: that one is still there after three seconds.
    px = 49.5f * B;
    int met = 0, inside = 0;
    for (int i = 0; i < 160; ++i) {
        px = walk(px, 0, 40 * B, 8, 0, 0).pos[0];
        step(focus);
        const Moved *a = find(moved(), 8), *b = find(moved(), 9);
        met += b != nullptr;
        inside += a && (b ? b->p[0] : 51 * B) - a->p[0] < 285;
    }
    CHECK(met > 20 && inside == 0);
    restore();

    // Cars: 60 mph is 388 units a step.
    const auto crash = [&](float cx, float cz, float vz, Push& last, int& hits) {
        Box c;
        c.from[0] = cx * B; c.from[1] = 400; c.from[2] = cz * B;
        c.vel[2] = vz;
        c.who = 1;
        hits = 0;
        Touch first = {};
        for (int i = 0; i < 30; ++i) {
            for (int k = 0; k < 3; ++k) c.to[k] = c.from[k] + c.vel[k];
            last = push_box(c);
            if (last.count && !hits++) first = last.touch[0];
            memcpy(c.from, last.pos, sizeof c.from);
            memcpy(c.vel, last.vel, sizeof c.vel);
            c.spin = 0;
            step(focus);
        }
        return first;
    };
    Push p;
    int hits = 0;
    Touch t = crash(32, 24, 388, p, hits);
    CHECK(hits && t.kind == BUILDING && !t.gave && t.normal[2] < -.99f && p.pos[2] <= 30 * B - 900 && p.vel[2] <= 0);
    CHECK(fabsf(t.impulse * 2 - 1200 * 388 / kPerStep * 1.12f) < 400);      // two points share it
    t = crash(20, 10, 388, p, hits);
    CHECK(t.kind == PROP && t.index == 4 && t.gave && p.pos[2] > 17 * B);
    CHECK(fabsf(1200 * (388 - p.vel[2]) / kPerStep - t.impulse) < 50);
    CHECK(find(moved(), 4) && (find(moved(), 4)->state & BROKEN));
    rest(focus, 360);
    const Moved* lamp = find(moved(), 4);
    CHECK(lamp && 1 - 2 * (lamp->q[0] * lamp->q[0] + lamp->q[2] * lamp->q[2]) < .3f);       // it lies
    CHECK(stats().awake == 0);
    restore();
    t = crash(20, 13.9f, 25, p, hits);                                      // four miles an hour bend no lamp
    CHECK(t.index == 4 && !t.gave && !find(moved(), 4) && p.pos[2] < 15 * B - 900);
    t = crash(15, 36, 388, p, hits);
    CHECK(t.index == 6 && t.gave && p.vel[2] > 370 && find(moved(), 6));
    CHECK(find(moved(), 6) && find(moved(), 6)->p[2] > 42 * B);
    const float boom[3] = {10 * B, 50, 9.5f * B};
    blast(boom, 3 * B, 400);
    rest(focus, 5);
    CHECK(find(moved(), 0) && find(moved(), 3));
    rest(focus, 300);
    CHECK(stats().awake == 0 && stats().lost == 0);
    close();
    CHECK(!ready() && moved().count == 0);
    nothing_loaded();

    whole = false;                      // an old file: no props, no stairs, no walls
    CHECK(load(from_yard, why));
    settle(focus);
    CHECK(walk(32 * B, 0, 29 * B, 0, 1500).kind == BUILDING && walk(44.8f * B, 0, 20 * B, 200, 0).kind == NOTHING);
    close();
    whole = true;
    yard.prism[1].count = 4000;
    CHECK(!load(from_yard, why) && why == "PRSM" && !ready());
    yard.prism[1].count = 6;
    for (float far_ : {3e11f, -4e9f, std::nanf("")}) {          // numbers of a damaged file: refused, and not walked along step by step
        const float was = yard.ring[3];
        yard.ring[3] = far_;
        CHECK(!load(from_yard, why) && why == "RING" && !ready());
        yard.ring[3] = was;
    }
    CHECK(load(from_yard, why));
    close();
}

// ---------------------------------------------------------------------------------------------- the city
// city::ground of src/city_gl.cpp, written again from it.
static float reference(float x, float y, float z) {
    static size_t nh, ns, np;
    static const auto* h = static_cast<const int16_t*>(from_file("HGHT", nh));
    static const auto* s = static_cast<const uint8_t*>(from_file("SURF", ns));
    static const auto* p = static_cast<const PlatRow*>(from_file("PLAT", np));
    const int S = g_side * 8, H = 2 * S + 1;
    const int f = s[size_t(int(x / 256)) * S * 4 + int(z / 256)];
    const float u = (std::min)(x / 512, H - 1.001f), v = (std::min)(z / 512, H - 1.001f), a = u - int(u),
        b = v - int(v);
    const int16_t* q = h + size_t(int(u)) * H + int(v);
    const float land = (q[0] * (1 - a) + q[H] * a) * (1 - b) + (q[1] * (1 - a) + q[H + 1] * a) * b;
    float out = ((f & 32) && y < -420) || (f & 7) == 6 ? -2560.f - 1700.f : land - (f & 8 ? 48.f : 0.f);
    for (size_t k = 0; k < np / sizeof *p; ++k) {
        const float dx = p[k].b[0] - p[k].a[0], dz = p[k].b[2] - p[k].a[2], l = dx * dx + dz * dz, rx = x - p[k].a[0],
            rz = z - p[k].a[2];
        const float t = (rx * dx + rz * dz) / l, w = rx * dz - rz * dx;
        if (t < 0 || t > 1 || w * w > p[k].half * p[k].half * l) continue;
        const float top = p[k].a[1] + (p[k].b[1] - p[k].a[1]) * t;
        if (y >= top - p[k].thick && top >= out) out = top;
    }
    return out;
}
static bool crosses(const float* a, const float* b, float low, float high) {     // a step through a house's wall
    const int i = int(a[0]) / 8192, j = int(a[2]) / 8192;
    if (i < 0 || j < 0 || i >= g_side || j >= g_side) return false;
    for (uint32_t n : g_near[size_t(i) * g_side + j]) {
        const PrismRow& p = g_prism[n];
        if (p.low >= high || p.high <= low) continue;
        for (uint32_t k = 0, l = p.count - 1; k < p.count; l = k++) {
            const float *u = g_ring + 2 * size_t(p.first + l), *v = g_ring + 2 * size_t(p.first + k);
            const auto side = [](float ax, float az, float bx, float bz, float cx, float cz)
                { return (bx - ax) * (cz - az) - (bz - az) * (cx - ax); };
            if ((side(a[0], a[2], b[0], b[2], u[0], u[1]) > 0) != (side(a[0], a[2], b[0], b[2], v[0], v[1]) > 0) &&
                (side(u[0], u[1], v[0], v[1], a[0], a[2]) > 0) != (side(u[0], u[1], v[0], v[1], b[0], b[2]) > 0))
                    return true;
        }
    }
    return false;
}

static void in_city(const wchar_t* path) {
    std::string why;
    if (!file.load(path, why)) { printf("city: %s\n", why.c_str()); ++errors; return; }
    CHECK(load(from_file, why));
    if (!ready()) { printf("city: %s\n", why.c_str()); return; }
    referee(from_file);
    std::mt19937 rng(7);
    const auto roll = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    const float whole_ = g_side * 8192.f;
    size_t ns = 0, nt = 0, np = 0;
    const auto* surf = static_cast<const uint8_t*>(from_file("SURF", ns));
    const auto* thing = file.get<city::Thing>("THNG", nt);
    const auto* plat = static_cast<const PlatRow*>(from_file("PLAT", np));
    np /= sizeof(PlatRow);
    const auto lies = [&](float x, float z) { return int(surf[size_t(int(x / 256)) * g_side * 32 + int(z / 256)]); };

    // The floor is the engine's, everywhere, and on the stairs.
    float worst = 0;
    for (int i = 0; i < 400000; ++i) {
        const float x = roll(1, whole_ - 1), z = roll(1, whole_ - 1), y = i & 1 ? 0.f : -2400.f;
        const float g = ground(x, y, z), r = reference(x, y, z);
        worst = (std::max)(worst, r < -4000 && g < r ? 0.f : fabsf(g - r));     // (the harbour is dredged deeper than the river)
    }
    for (int i = 0; i < 100000 && np; ++i) {
        const PlatRow& p = plat[size_t(rng()) % np];
        const float t = roll(-.1f, 1.1f), x = p.a[0] + (p.b[0] - p.a[0]) * t + roll(-900, 900),
            z = p.a[2] + (p.b[2] - p.a[2]) * t + roll(-900, 900);
        if (x < 0 || z < 0 || x >= whole_ || z >= whole_) continue;             // the roads into the town
        const float g = ground(x, -500, z), r = reference(x, -500, z);
        worst = (std::max)(worst, r < -4000 && g < r ? 0.f : fabsf(g - r));
    }
    printf("floor: %.3f units from city::ground at worst\n", worst);
    CHECK(worst < .1f);

    // Random paths, positions rounded as the engine rounds them, turned off the straight now and then.
    struct { long long steps = 0, stopped = 0, inside = 0, through = 0, stuck = 0, wet = 0; float nearest = 1e9f; } n;
    const int paths = 6000, length = 400;
    for (int i = 0; i < paths; ++i) {
        float p[3] = {};
        for (;;) {
            p[0] = roundf(roll(2048, whole_ - 2048)); p[2] = roundf(roll(2048, whole_ - 2048));
            const int s = lies(p[0], p[2]);
            if ((s & 7) == 6 || (s & 16)) continue;
            p[1] = roundf(ground(p[0], 0, p[2]));
            const Stand s0 = walk(p[0], p[1], p[2], 0, 0);              // not in a hedge or a container
            if (outside(p[0], p[2], p[1] + 110, p[1] + 760) > 130 && s0.pos[0] == p[0] && s0.pos[2] == p[2]) break;
        }
        float way = roll(0, 6.2832f);
        const float speed = i % 4 ? roll(20, 60) : roll(120, 200);
        for (int k = 0; k < length; ++k) {
            if (rng() % 50 == 0) way += roll(-1.5f, 1.5f);
            Walk w;
            memcpy(w.from, p, sizeof p);
            memcpy(w.to, p, sizeof p);
            w.to[0] += cosf(way) * speed; w.to[2] += sinf(way) * speed;
            w.who = -1;
            const Stand s = slide(w);
            ++n.steps;
            n.stopped += s.kind != NOTHING;
            n.stuck += s.stuck;
            float q[3] = {roundf(s.pos[0]), 0, roundf(s.pos[2])};
            if (!(q[0] > 300 && q[2] > 300 && q[0] < whole_ - 300 && q[2] < whole_ - 300)) break;
            n.through += crosses(p, q, p[1] + 110, p[1] + 760);
            const float d = outside(q[0], q[2], p[1] + 112, p[1] + 758);
            n.nearest = (std::min)(n.nearest, d);
            n.inside += d < 108;
            if (s.kind != NOTHING && rng() % 12 == 0) way += roll(-2, 2);
            q[1] = roundf(ground(q[0], p[1], q[2]));
            if (q[1] < -2560) { ++n.wet; break; }       // over a quay without a railing
            // a cellar wall his floor uncovers: none known
            if (outside(q[0], q[2], q[1] + 112, q[1] + 758) < 0) break;
            memcpy(p, q, sizeof p);
        }
    }
    printf("walk: %d paths, %lld steps, %lld at a wall, %lld nearer than 108, "
           "%lld through, nearest %.1f, %lld stuck, %lld into the water\n", paths, n.steps,
           n.stopped, n.inside, n.through, n.nearest, n.stuck, n.wet);
    // (Who runs between two stools that stand closer together than he is wide has a hand's breadth of one in his side.)
    CHECK(n.inside <= 3 && n.nearest > 60 && n.through == 0 && n.stuck == 0 && n.steps > 1000000);

    // Pressed against whatever stops him: he comes to rest, or slides on evenly.
    int corners = 0, shaky = 0, flutter = 0;
    for (int i = 0; i < 4000; ++i) {
        float p[3] = {roundf(roll(20480, whole_ - 20480)), 0, roundf(roll(20480, whole_ - 20480))};
        const int s0 = lies(p[0], p[2]);
        if ((s0 & 7) == 6 || (s0 & 16)) continue;
        const float way = roll(0, 6.2832f), dx = cosf(way) * 47, dz = sinf(way) * 47;
        float last[2] = {}, way_ = 0, net[2] = {};
        int flips = 0, held = 0;
        for (int k = 0; k < 500; ++k) {
            p[1] = roundf(ground(p[0], p[1], p[2]));
            if (p[1] < -2000 || p[0] < 4096 || p[2] < 4096 || p[0] > whole_ - 4096 || p[2] > whole_ - 4096) break;
            const Stand s = walk(p[0], p[1], p[2], dx, dz);
            const float mx = roundf(s.pos[0]) - p[0], mz = roundf(s.pos[2]) - p[2];
            if (k > 440) {
                held += fabsf(mx) + fabsf(mz) <= 1;
                if (mx * last[0] + mz * last[1] < -2.5f) ++flips;           // back and forth
                way_ += hypotf(mx, mz); net[0] += mx; net[1] += mz;
            }
            last[0] = mx; last[1] = mz;
            p[0] += mx; p[2] += mz;
        }
        corners += held > 50;
        const float idle = way_ - hypotf(net[0], net[1]) * 1.5f;    // going about without getting anywhere
        if (flips > 2 || idle > 90) ++shaky;
        else if (idle > 30) ++flutter;              // the last whole unit, back and forth
    }
    printf("corners: %d ended in one, %d shake, %d flutter by one unit\n", corners, shaky, flutter);
    CHECK(corners > 300 && shaky == 0 && flutter < 20);

    // Down every stair of the town, in the houses and on the quays, and up again.
    int stairs = 0, flights = 0;
    for (size_t i = 0; i < np; ++i) {
        const PlatRow& p = plat[i];
        const float rise = p.b[1] - p.a[1], l = hypotf(p.b[0] - p.a[0], p.b[2] - p.a[2]);
        if (fabsf(rise) < 300 || l < 300) continue;
        const float *top = rise > 0 ? p.b : p.a, *foot = rise > 0 ? p.a : p.b, dx = (foot[0] - top[0]) / l, dz = (foot[2] - top[2]) / l;
        float x = roundf(top[0] + dx * 60), z = roundf(top[2] + dz * 60);
        if (x < 1024 || z < 1024 || x > whole_ - 1024 || z > whole_ - 1024) continue;
        float y = ground(x, top[1] + 60, z);
        if (y > top[1] + 60) continue;                              // a shore that begins under the quay
        ++flights;
        const auto go = [&](float from, float to) {                 // along its middle, 40 units a step
            const int steps = int(ceilf(fabsf(to - from) / 40));
            for (int k = 1; k <= steps; ++k) {
                const float at = from + (to - from) * k / steps, gx = top[0] + dx * at - x, gz = top[2] + dz * at - z, far_ = (std::max)(hypotf(gx, gz), 1e-3f), much = (std::min)(1.f, 48 / far_);
                Walk w;                                             // with Lara's step, not a passer-by's
                w.from[0] = x; w.from[1] = w.to[1] = y; w.from[2] = z;
                w.to[0] = x + gx * much; w.to[2] = z + gz * much;
                w.climb = 170; w.who = -1;
                const Stand s = slide(w);
                x = roundf(s.pos[0]); z = roundf(s.pos[2]); y = ground(x, y + 170, z);
            }
            return hypotf(top[0] + dx * to - x, top[2] + dz * to - z);
        };
        const float down = go(60, l - 60), low = y, up = go(l - 60, 60);
        const bool good = down < 160 && up < 160 && low > foot[1] - 60 && y > top[1] - 60 - fabsf(rise) / l * 220;
        stairs += good;
        if (!good) printf("  stair %d at %.1f %.1f, %.0f to %.0f: %.0f short of its foot at %.0f, %.0f short of its top at %.0f\n", int(i), top[0] / 1024, top[2] / 1024, top[1], foot[1], down, low, up, y);
    }
    printf("stairs: %d of %d down and up\n", stairs, flights);
    CHECK(flights > 0 && stairs == flights);

    // Cars at 60 mph from every street into whatever comes. No corner of one ends up in a house.
    int crashes = 0, deep = 0, gave = 0, wedged = 0;
    float worst_in = 1e9f;
    for (int i = 0; i < 400; ++i) {
        Box c;
        for (;;) {
            c.from[0] = roll(20480, whole_ - 20480); c.from[2] = roll(20480, whole_ - 20480);
            const int s = lies(c.from[0], c.from[2]);
            if ((s & 8) && !(s & 32) && outside(c.from[0], c.from[2], 0, 6000) > 1100) break;
        }
        const float way = roll(0, 6.2832f);
        c.turn[1] = sinf(way / 2); c.turn[3] = cosf(way / 2);
        c.vel[0] = sinf(way) * 388; c.vel[2] = cosf(way) * 388;
        c.who = 1;
        c.from[1] = ground(c.from[0], 0, c.from[2]) + 380;
        settle(c.from);
        float turn = way;
        for (int k = 0; k < 45; ++k) {
            for (int q = 0; q < 3; ++q) c.to[q] = c.from[q] + c.vel[q];
            c.to[1] = ground(c.to[0], 0, c.to[2]) + 380;
            const float was = turn;
            turn += c.spin;
            c.turn[1] = sinf(turn / 2); c.turn[3] = cosf(turn / 2);
            const Push p = push_box(c);
            for (int q = 0; q < p.count; ++q) { crashes += !p.touch[q].gave; gave += p.touch[q].gave; }
            if (p.stuck) { turn = was; ++wedged; }
            if (p.pos[0] < 8192 || p.pos[2] < 8192 || p.pos[0] > whole_ - 8192 || p.pos[2] > whole_ - 8192) break;
            if ((lies(p.pos[0], p.pos[2]) & 7) == 6) break;
            for (int q = 0; q < 8; ++q) {
                static const float u[8] = {-1, 1, -1, 1, 0, 0, 1, -1}, v[8] = {-1, -1, 1, 1, 1, -1, 0, 0};
                const float lx = u[q] * c.half[0], lz = v[q] * c.half[2];
                const float d = outside(p.pos[0] + lx * cosf(turn) + lz * sinf(turn),
                    p.pos[2] - lx * sinf(turn) + lz * cosf(turn), p.pos[1] - 200, p.pos[1] + 250);
                worst_in = (std::min)(worst_in, d);
                deep += d < -40;
            }
            memcpy(c.from, p.pos, sizeof c.from);
            for (int q = 0; q < 3; ++q) c.vel[q] = p.vel[q] * .99f;
            c.spin = p.spin * .9f;
            step(c.from);
        }
        restore();
    }
    printf("cars: 400 runs at 60 mph, %d wall contacts, %d things knocked loose, corners at most %.1f units "
           "inside a house, %d deeper than 40, %d turns that did not fit, %u lost bodies\n", crashes,
           gave, (std::max)(-worst_in, 0.f), deep, wedged, stats().lost);
    CHECK(deep == 0 && crashes > 300 && gave > 100);

    // Everything that can fall, one of each stack of containers and a few hundred others: a nudge, and all sleeps
    // again.
    int woken = 0, restless = 0, never = 0;
    size_t nb = 0, nm = 0, nc = 0;
    const auto* row = file.get<BodyRow>("BODY", nb);
    file.get<city::Mesh>("MESH", nm);
    file.get<city::Chunk>("CHNK", nc);
    const size_t first = nm - nc - nb;
    for (size_t i = 0; i < nt && row; i += 1 + rng() % 12) {
        const BodyRow& r = row[thing[i].mesh - first];
        if (r.kind != 2) continue;
        const float at[3] = {thing[i].p[0], thing[i].p[1] + r.mid[1], thing[i].p[2]}, v[3] = {r.mass * .5f, 0, 0};
        settle(at);
        impulse(int(i), at, v);
        rest(at, 150);
        ++woken;
        if (stats().awake) {
            ++restless;
            rest(at, 450);
            const Moved* m = find(moved(), int(i));
            for (int k = 0; k < moved().count; ++k) if (moved().item[k].state & AWAKE) m = moved().item + k;
            if (stats().awake) {
                ++never;
                printf("  thing %u mesh %d still goes about at %.0f %.0f %.0f, %.2f %.2f %.2f a step\n", m ? m->thing
                    : 0,
                       m ? int(thing[m->thing].mesh - first) : -1, m ? m->p[0] : 0, m ? m->p[1] : 0, m ? m->p[2] : 0,
                       m ? m->p[0] - m->p0[0] : 0, m ? m->p[1] - m->p0[1] : 0, m ? m->p[2] - m->p0[2] : 0);
            }
        }
        restore();
    }
    printf("sleep: %d nudged, %d still awake after 5 s, %d after 20 s, %u lost bodies\n", woken, restless, never,
           stats().lost);
    CHECK(woken > 100 && restless <= woken / 50 && never == 0);

    // A car at 60 mph into one of every kind: what is fixed stands, what breaks off breaks, what is loose flies.
    int kinds = 0, odd = 0;
    for (size_t k = 0; k < nb && row; ++k) {
        const BodyRow& r = row[k];
        if (!r.kind) continue;
        bool met = false;
        int there = 0;
        for (size_t i = 0; i < nt && !met; ++i) {
            if (thing[i].mesh - first != k || (i & 1 && there > 20)) continue;
            if (++there > 60) break;
            const float* p = thing[i].p;
            if (fabsf(ground(p[0], p[1] + 10, p[2]) - p[1]) > 100) break;       // on a roof
            settle(p);
            for (int turn = 0; turn < 8 && !met; ++turn) {
                Box c;
                const float way = float(turn) * .7854f, dx = sinf(way), dz = cosf(way);
                c.turn[1] = sinf(way / 2); c.turn[3] = cosf(way / 2);
                c.from[0] = p[0] - dx * 4200; c.from[1] = p[1] + 380; c.from[2] = p[2] - dz * 4200;
                c.vel[0] = dx * 388; c.vel[2] = dz * 388;
                c.who = 1;
                if (outside(c.from[0], c.from[2], p[1], p[1] + 900) < 1100) continue;
                for (int s = 0; s < 9 && !met; ++s) {
                    for (int q = 0; q < 3; ++q) c.to[q] = c.from[q] + c.vel[q];
                    const Push a = push_box(c);
                    if (a.count && a.touch[0].index != int(i)) break;
                    if (a.count) {
                        met = true;
                        const bool flew = a.touch[0].gave, should = r.kind == 2 || r.snap > 0;
                        rest(p, 400);
                        const Moved* m = find(moved(), int(i));
                        const bool good = flew == should && (m != nullptr) == should && stats().awake <= 1;
                        if (!good) printf("  kind %d thing %d: gave %d, should %d, awake %d\n", int(k), int(i), flew,
                            should, stats().awake);
                        odd += !good;
                        ++kinds;
                    }
                    memcpy(c.from, a.pos, sizeof c.from);
                    memcpy(c.vel, a.vel, sizeof c.vel);
                }
                restore();
            }
        }
        if (there && !met) printf("  kind %d: no way to one of %d\n", int(k), there);
    }
    printf("kinds: %d run into, %d not as they should\n", kinds, odd);
    CHECK(kinds >= 15 && odd == 0);

    // A felled lamp stays felled while one can see it, also when its ground has gone meanwhile; then it stands again.
    int lamp = -1;
    for (size_t i = 0; i < nt && row && lamp < 0; ++i) {
        const BodyRow& r = row[thing[i].mesh - first];
        if (r.snap > 0 && thing[i].reach > 150 * 1024 && thing[i].p[0] > 100 * 1024 && thing[i].p[0] < 200 * 1024
            && fabsf(thing[i].p[2] - 200 * 1024) < 40 * 1024) lamp = int(i);
    }
    CHECK(lamp >= 0);
    if (lamp >= 0) {
        float at[3] = {thing[lamp].p[0], thing[lamp].p[1] + 300, thing[lamp].p[2]}, lies_[3] = {};
        const float hit[3] = {7000, 0, 0}, soft[3] = {700, 0, 0};
        const auto go = [&](float blocks) {
            const float f[3] = {at[0] + blocks * 1024, 0, at[2]};
            settle(f);
            rest(f, 60);
            return find(moved(), lamp);
        };
        settle(at);
        impulse(lamp, at, soft);
        CHECK(!go(0));
        impulse(lamp, at, hit);
        rest(at, 400);
        const Moved* m = find(moved(), lamp);
        CHECK(m && (m->state & BROKEN) && !(m->state & AWAKE) && ray(at, thing[lamp].p).index != lamp);
        if (m) memcpy(lies_, m->p, sizeof lies_);
        m = go(100);
        CHECK(m && m->p[0] == lies_[0] && m->p[2] == lies_[2] && stats().bodies >= 1);
        m = go(0);
        CHECK(m && fabsf(m->p[0] - lies_[0]) < 1 && fabsf(m->p[1] - lies_[1]) < 1 && !(m->state & AWAKE));
        CHECK(!go(250) && stats().bodies == 0);
        printf("lamp %d: felled, kept, and stood up again out of sight\n", lamp);
    }
    close();
}

int wmain(int argc, wchar_t** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    lay();
    nothing_loaded();
    in_yard();
    // With a renderer looking on; and what was taken is given back.
    std::thread other(reader);
    for (int i = 0; i < 4; ++i) {
        std::string why;
        const float at[3] = {10 * 1024.f, 50, 9.5f * 1024};
        CHECK(load(from_yard, why));
        settle(at);
        for (int k = 0; k < 300; ++k) {
            if (k % 60 == 0) blast(at, 6 * 1024, 500);
            if (k == 200) restore();
            step(at);
        }
        CHECK(stats().bytes > 0);
        if (i) close();                 // once without: load() closes what is open
    }
    g_reading = false;
    other.join();
    CHECK(g_torn == 0 && g_read > 1000);
    CHECK(stats().bytes == 0);
    if (argc > 1) in_city(argv[1]);
    printf("%s  %d checks, %d failed\n", errors ? "RESULT FAIL" : "ALL PASS", checks, errors);
    return errors != 0;
}

#include "stubs_section.h"
