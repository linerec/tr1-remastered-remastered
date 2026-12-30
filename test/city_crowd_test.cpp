// Lara among the people of Kingsmere: city_crowd.h and the real walkers, with a Lara who walks by a script.
//   city_crowd_test [CITY.TRC CITIZENS.DAT [SCENE [FOLDER]]]
// Without files only the arithmetic. With them every scene twice, by the old rule and by the new one, and the numbers side
// by side; SCENE: only that one; FOLDER: where everybody was, step by step, for pictures (crowd_strip.py).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/city_citizens.h"
#include "../src/city_crowd.h"
#include "../src/city_data.h"
#include "../src/city_net.h"
#include "../src/city_traffic.h"
#include "../src/city_walkers.h"

using namespace trmod;
namespace {
constexpr float M = traffic::kMetre, kB = traffic::kBlock, kDt = traffic::kStep, kPi = traffic::kPi;
int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Stall { float x, z, c, s; };
std::vector<Stall> stalls;
bool in_stall(float x, float z) {
    for (const Stall& t : stalls) {
        const float dx = x - t.x, dz = z - t.z;
        if (std::fabs(dx * t.c - dz * t.s) < 1.38f * M && std::fabs(dx * t.s + dz * t.c) < .88f * M) return true;
    }
    return false;
}
const traffic::Net* street = nullptr;
float hers_(float x, float z) { return !in_stall(x, z) && street->lies(x, z) >= 0 && !(street->lies(x, z) & 16) ? 1.f : 0.f; }

void arithmetic() {
    using namespace crowd;
    Body a = grown(0, 0, 0), b = grown(0, 1 * M, 0);
    CHECK(std::fabs(gap(a, b).d - (1 - .24f) * M) < 1.f && gap(a, b).n.z > .99f);
    b.z = 0; b.x = .5f * M;
    CHECK(std::fabs(gap(a, b).d - .04f * M) < 1.f);                         // shoulder by shoulder
    b.yaw = kPi / 2;
    CHECK(gap(a, b).d > .14f * M);                                          // he has turned: more room
    b.x = .05f * M;
    CHECK(gap(a, b).d < -.2f * M);
    CHECK(in_view(0, 5 * M, 0) == 1 && in_view(0, -2 * M, 0) == 0 && in_view(1 * M, -.1f * M, 0) > 0 && in_view(5 * M, 0, 0) == 0);
    const Pass p = pass({0, 4 * M}, {.1f * M, -2 * M});
    CHECK(std::fabs(p.in - 2) < .05f && std::fabs(p.off - .2f * M) < .02f * M);
    CHECK(pass({0, 4 * M}, {0, 2 * M}).in > 1e8f);
    // Somebody comes at him: he gives a little, softly, never backwards.
    Nearby s; s.aware = 1;
    Manners how;
    Body he = grown(0, 0, 0);
    Her her{.02f * M, 4.5f * M, 0, -1.3f * M};
    float u = 0, worst = 0, least = 9, off = 0, turned = 0;
    for (int k = 0; k < 90; ++k) {
        V2 go{0, 1.2f * M};
        give(s, how, he, her, go, 2 * M, 2 * M, kDt);
        worst = (std::max)(worst, std::fabs(go.x / M - u) / kDt);
        u = go.x / M;
        least = (std::min)(least, go.z / M);
        he.x += go.x * kDt; he.z += go.z * kDt;
        her.z += her.vz * kDt;
        off = (std::max)(off, std::fabs(he.x) / M);
        turned = (std::max)(turned, std::fabs(s.turned));
    }
    std::printf("head on, seen: he gives %.2f m with %.2f m/s2, never slower than %.2f m/s, turns %.0f degrees\n", off, worst, least, turned * 57.3f);
    CHECK(off > .10f && off < .42f && worst < 1.01f && least > .7f && turned > .3f && turned < 1.2f);
    // The way between two who stand .5 m apart: she comes through, sideways, and nobody is kept for ever.
    for (const float space : {.50f, .30f, .10f}) {
        Lara L;
        Body two[2] = {grown(-(.23f + space / 2) * M, 2 * M, 0), grown((.23f + space / 2) * M, 2 * M, 0)};
        two[0].who = 0; two[1].who = 1;
        const Body born[2] = {two[0], two[1]};
        float x = 0, z = 0, slip = 0, deep = 1, hand = 0;
        int k = 0;
        for (; k < 300 && z < 4 * M; ++k) {
            Outcome o;
            Going g; g.x0 = x; g.z0 = z; g.x1 = x; g.z1 = z + 1.3f * M * kDt;
            L.step(g, two, 2, Way(), kDt, o);
            x = o.x; z = o.z;
            for (int q = 0; q < o.n; ++q) { two[o.push[q].who].x += o.push[q].dx * kDt; two[o.push[q].who].z += o.push[q].dz * kDt; }
            slip = (std::max)(slip, L.shape().slip);
            hand = (std::max)(hand, (std::max)(L.shape().hand[0].w, L.shape().hand[1].w));
            Body she = grown(x, z, -L.shape().turned); she.half = .10f * M; she.deep = .11f * M;
            for (const Body& b2 : two) deep = (std::min)(deep, gap(she, b2).d / M);
        }
        std::printf("between two, %.2f m apart: %.1f s for four metres, sideways %.2f, hand %.2f, nearest %.3f m, they gave %.2f and %.2f m\n", space, k * kDt, slip, hand, deep,
                    std::hypot(two[0].x - born[0].x, two[0].z - born[0].z) / M, std::hypot(two[1].x - born[1].x, two[1].z - born[1].z) / M);
        CHECK(z >= 4 * M && k < 190 && deep > -.05f && (space > .45f || slip > .5f));
    }
    // She stands, and somebody who cannot get out of the way presses against her: she does not move.
    {
        Lara L;
        Body stuck = grown(.1f * M, .3f * M, kPi); stuck.who = 0;
        Way none; none.free = [](void*, int, float, float) { return false; };
        float moved = 0;
        for (int k = 0; k < 90; ++k) { Outcome o; Going g; g.yaw = 0; L.step(g, &stuck, 1, none, kDt, o); moved = (std::max)(moved, std::hypot(o.x, o.z)); stuck.z = (std::max)(.12f * M, stuck.z - .02f * M); }
        CHECK(moved == 0);
    }
    // A child: she goes round it.
    {
        Lara L;
        Body c = grown(.05f * M, 2 * M, kPi); as_child(c); c.who = 0;
        float x = 0, z = 0;
        const float was = c.x;
        int k = 0;
        for (; k < 300 && z < 4 * M; ++k) {
            Outcome o;
            Going g; g.x0 = x; g.z0 = z; g.x1 = x; g.z1 = z + 1.3f * M * kDt;
            L.step(g, &c, 1, Way(), kDt, o);
            x = o.x; z = o.z;
            for (int q = 0; q < o.n; ++q) { c.x += o.push[q].dx * kDt; c.z += o.push[q].dz * kDt; CHECK(o.push[q].hard < .45f); }
        }
        std::printf("a child in her way: %.1f s, she goes %.2f m aside, it %.2f\n", k * kDt, std::fabs(x) / M, std::fabs(c.x - was) / M);
        CHECK(std::fabs(x) > .15f * M && std::hypot(c.x - was, c.z - 2 * M) < .15f * M && k < 150);
    }
}

// An aisle 4.4 m wide and 14 m long, so full: nobody knows of her, a third of them walk slowly along it.
void throng_of(float dense, float speed, const char* folder) {
    using namespace crowd;
    const int n = int(dense * 4.4f * 14);
    std::vector<Body> all;
    std::vector<Nearby> by(static_cast<size_t>(n));
    std::vector<V2> born;
    traffic::Dice dice{uint32_t(dense * 100) + uint32_t(speed * 10)};
    for (int tries = 0; int(all.size()) < n && tries < 20000; ++tries) {
        Body b = grown(dice.between(-2.0f, 2.0f) * M, dice.between(1.5f, 15.5f) * M, dice.between(-kPi, kPi));
        if (dice.unit() < .33f) { b.yaw = dice.unit() < .5f ? 0.f : kPi; b.vz = (b.yaw == 0 ? .5f : -.5f) * M; }
        if (dice.unit() < .1f) as_child(b);
        if (dice.unit() < .12f) b.trait |= Aged;
        bool free = true;
        for (const Body& o : all) free = free && gap(b, o).d > .06f * M;
        if (!free) continue;
        b.who = int(all.size());
        all.push_back(b);
        born.push_back({b.x, b.z});
    }
    Lara L;
    float x = 0, z = 0, deep = 1, stood = 0, longest = 0, moved = 0, slow = 0, other = 1, knock_ = 0;
    int k = 0, steps = 0, hands = 0, touches = 0, hits = 0, slips = 0, child = 0;
    std::vector<uint8_t> met(all.size(), uint8_t(0));
    Way way;
    way.free = [](void*, int, float px, float) { return std::fabs(px) < 2.2f * M; };
    FILE* f = nullptr;
    if (folder) { char path[260]; snprintf(path, sizeof path, "%s/aisle_%02d_%s_new.txt", folder, int(dense * 10 + .5f), speed < 2 ? "walk" : speed < 4 ? "run" : "dash"); if (fopen_s(&f, path, "w")) f = nullptr; }
    for (; k < 120 * 30 && z < 17 * M; ++k) {
        Body sees[kNear];
        int m = 0;
        std::vector<std::pair<float, int>> order;
        for (const Body& b : all) { const float e = std::hypot(b.x - x, b.z - z); if (e < 2.2f * M) order.push_back({e, b.who}); }
        std::sort(order.begin(), order.end());
        for (const auto& o : order) if (m < kNear) sees[m++] = all[size_t(o.second)];
        Outcome o;
        Going g; g.x0 = x; g.z0 = z; g.yaw = std::atan2(-x * .4f, 4 * M);
        g.x1 = x + std::sin(g.yaw) * speed * M * kDt; g.z1 = z + std::cos(g.yaw) * speed * M * kDt;
        g.left = 2.2f * M + x; g.right = 2.2f * M - x;
        L.step(g, sees, m, way, kDt, o);
        const float on = (o.z - z) / (speed * M * kDt);
        stood = on < .2f ? stood + kDt : 0;
        longest = (std::max)(longest, stood);
        slow += o.x == o.x ? L.shape().pace : 0;
        x = o.x; z = o.z;
        ++steps;
        hands += L.shape().hand[0].w > .5f || L.shape().hand[1].w > .5f;
        slips += L.shape().slip > .5f;
        for (int q = 0; q < o.n; ++q) {
            const Push& p = o.push[q];
            Nearby& s = by[size_t(p.who)];
            s.px = p.dx; s.pz = p.dz;
            touches += p.touch != 0; hits += p.touch == RunInto;
            child += p.touch == RunInto && (all[size_t(p.who)].trait & Young);
            knock_ = (std::max)(knock_, p.hard);
        }
        Body she = grown(x, z, g.yaw - L.shape().turned); she.half = .10f * M; she.deep = .11f * M;
        if (f) {
            const Shape& q = L.shape();
            std::fprintf(f, "T %d %.0f %.0f %.3f %.3f %.2f %.2f %.0f %.0f %.2f %.0f %.0f %.2f\n", k, x, z, g.yaw, q.turned, q.slip, q.hand[0].w, q.hand[0].x, q.hand[0].z, q.hand[1].w, q.hand[1].x, q.hand[1].z, q.pace);
            for (const Body& b : all) { int hit = 0; for (int i = 0; i < o.n; ++i) if (o.push[i].who == b.who) hit = o.push[i].touch; std::fprintf(f, "P %d %.0f %.0f %.3f 0 %d %d 0 0 %d\n", b.who, b.x, b.z, b.yaw, b.vz != 0 ? 1 : 4, hit, (b.trait & Young) != 0); }
        }
        for (Body& b : all) {
            Nearby& s = by[size_t(b.who)];
            const float ax = s.px - s.ex, az = s.pz - s.ez, l = std::hypot(ax, az), most = (s.px != 0 || s.pz != 0 ? 14.f : 4.f) * M * kDt, c = l > most ? most / l : 1.f;
            s.ex += ax * c; s.ez += az * c; s.px = s.pz = 0;
            b.x += s.ex * kDt; b.z += (s.ez + b.vz) * kDt;
            if (std::hypot(b.x - x, b.z - z) < 1.2f * M) { const float q = gap(she, b).d / M; deep = (std::min)(deep, q); met[size_t(b.who)] |= q < .03f; }
        }
    }
    if (f) std::fclose(f);
    for (size_t i = 0; i < all.size(); ++i) if (all[i].vz == 0) moved = (std::max)(moved, std::hypot(all[i].x - born[i].x, all[i].z - born[i].z) / M);
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = i + 1; j < all.size(); ++j) other = (std::min)(other, gap(all[i], all[j]).d / M);
    (void)other;
    std::printf("an aisle with %.1f to the square metre (%d people) at %.2f m/s: %.2f m/s through it, longest standstill %.1f s, nearest %+.3f m, %d touched, %d run into (%d children), hand out %.0f %% of the time, sideways %.0f %%, moved %.2f m at most\n",
                dense, int(all.size()), speed, 17 / (k * kDt), longest, deep, touches, hits, child, 100.f * hands / steps, 100.f * slips / steps, moved);
    CHECK(z >= 17 * M && longest < 2.f && deep > -.13f && child == 0);
}

struct Sum {                                // one run
    int near_ = 0, met = 0, runs = 0, unseen = 0, unseen_moves = 0, into = 0, touches = 0, hits = 0, stagger = 0;
    std::vector<float> side, drift;
    std::vector<float> each;
    float least = 9, still = 0, longest = 0, pace = 0, ms = 0, worst_ms = 0;
    int deep = 0, ticks = 0, blind = 0;
    float dense = 0, pushed = 0, carried = 0;
};
float at_share(std::vector<float> v, float share) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[(std::min)(v.size() - 1, size_t(share * float(v.size())))];
}
struct Scene {
    const char* name;
    std::vector<crowd::V2> way;             // city units
    float speed;                            // metres a second
    int day; float hour;
    float lead = 0;                         // seconds before she sets out
    int more = 0;                           // so many more are in the market
    float stands = 0;                       // she only stands at the first point, so many seconds
    bool knots = false;                     // every twelve metres of her way four stand in a ring and talk
};
citizens::Citizens book;
// A Saturday on which so many more come to the market: they go from stall to stall. The book as it is keeps everybody else.
struct Throng : walkers::Book {
    int more = 0;
    std::vector<uint16_t> at;               // the stalls
    int citizens() const override { return book.citizens(); }
    int day(uint32_t c, int plan, walkers::Line* out, int room) const override {
        if (!more || at.empty() || c % uint32_t(book.citizens() / more) != 1 || room < 14) return book.day(c, plan, out, room);
        int n = 0;
        out[n] = walkers::Line(); out[n].from = 4; out[n].place = uint16_t(book.home(c)); out[n].inside = true; ++n;
        for (int i = 0; i < 12; ++i) {
            walkers::Line& l = out[n++];
            l = walkers::Line();
            l.from = 9.f + (float(traffic::mix(c * 31u) % 100) + 100.f * float(i)) * .0045f;
            l.place = at[traffic::mix(c * 7919u + uint32_t(i)) % at.size()];
            l.purpose = walkers::ToMarket;
        }
        return n;
    }
    float pace(uint32_t c) const override { return book.pace(c); }
    uint8_t extra(uint32_t c) const override { return book.extra(c); }
    int home(uint32_t c) const override { return book.home(c); }
} throng;

Sum play(const Scene& sc, traffic::Net& net, int rule, const char* folder) {        // 0 nobody there, 1 old, 2 new
    Sum sum;
    traffic::Traffic cars;
    walkers::Walkers folk;
    traffic::Settings a; a.most = 8;
    walkers::Settings b;
    cars.start(net, a);
    throng.more = sc.more;
    folk.start(net, b, &throng);
    traffic::Scene s;
    walkers::Scene v;
    float x = sc.way[0].x, z = sc.way[0].z;
    s.x = v.x = v.ex = x; s.z = v.z = v.ez = z;
    v.watched = true;
    s.hour = v.hour = sc.hour;
    v.day = sc.day; v.plan = (sc.day + 6) % 7;
    v.solid = [](float x0, float z0, float x1, float z1) { return in_stall(x1, z1) && !in_stall(x0, z0); };
    v.phalf = v.plen = 110;
    v.crowd = rule == 2 ? 1.f : 0.f;
    for (int k = 0; k < int((20 + sc.lead) * 30); ++k) { cars.step(s); folk.step(v, cars); }
    if (sc.knots) {
        uint32_t c = 101;
        float run = 0, next = 9 * M;
        for (size_t i = 1; i < sc.way.size(); ++i) {
            const crowd::V2 d = sc.way[i] - sc.way[i - 1];
            run += crowd::size(d);
            if (run < next) continue;
            next += 12 * M;
            for (int k = 0; k < 4; ++k) {
                const float turn = 1.5708f * k + .5f;
                do c += 7; while (book.age(c) < 20 || folk.slot_of(c) >= 0);
                const crowd::V2 at = sc.way[i] + crowd::V2{std::sin(turn), std::cos(turn)} * (.62f * M);
                if (net.lies(at.x, at.z) & 24 || folk.set_down(c, at.x, at.z, turn + kPi) < 0) continue;
                folk.hold(c, sc.way[i].x, sc.way[i].z, 300);
            }
        }
        for (int k = 0; k < 30; ++k) { cars.step(s); folk.step(v, cars); }
    }
    FILE* f = nullptr;
    if (folder && rule) {
        std::string path = std::string(folder) + "/" + sc.name + (rule == 1 ? "_old.txt" : "_new.txt");
        if (fopen_s(&f, path.c_str(), "w")) f = nullptr;
    }
    crowd::Lara L;
    size_t to = 1;
    float vx = 0, vz = 0, stood = 0, gone = 0, yaw = 0;
    struct Seen { uint32_t id = ~0u; crowd::V2 at, v; float yaw = 0; bool known = false, touched = false, near_ = false; float in_d = 0; crowd::V2 in_at, in_r; float out = 0, pulse = 0; };
    std::vector<Seen> seen(size_t(folk.size()));
    const crowd::Way way{[](void* o, int who, float px, float pz) { const auto& c = *static_cast<std::pair<walkers::Walkers*, walkers::Scene*>*>(o); return c.first->can_stand(who, px, pz, *c.second); }, nullptr};
    std::pair<walkers::Walkers*, walkers::Scene*> both{&folk, &v};
    crowd::Way w = way; w.own = &both;
    const crowd::V2 begun = sc.way[0];
    for (int k = 0; k < (sc.stands > 0 ? int(sc.stands * 30) : 90 * 30) && to < sc.way.size(); ++k) {
        // Her legs: towards the next point of the script.
        const float dx = sc.way[to].x - x, dz = sc.way[to].z - z, d = std::hypot(dx, dz);
        if (d < (std::max)(.5f, .35f * sc.speed) * M) { ++to; continue; }
        const float turn = traffic::turn_to(yaw, std::atan2(dx, dz));
        yaw += k ? (std::max)(-3.f * kDt, (std::min)(3.f * kDt, turn)) : turn;
        const float pace = sc.stands > 0 ? 0.f : sc.speed * M * kDt, x1 = x + std::sin(yaw) * pace, z1 = z + std::cos(yaw) * pace;
        const auto t0 = std::chrono::steady_clock::now();
        crowd::Outcome o;
        o.x = x1; o.z = z1;
        if (rule == 2) {
            crowd::Body all[crowd::kNear];
            const int n = folk.bodies(x, z, 2.2f * M, all, crowd::kNear);
            for (int i = 0; i < n; ++i) if (book.age(folk[all[i].who].id) < 18) all[i].trait |= crowd::Young;        // as life_bodies() has it
            crowd::Going g; g.x0 = x; g.z0 = z; g.x1 = x1; g.z1 = z1; g.yaw = yaw;
            const crowd::V2 f1 = crowd::ahead_of(yaw), r1 = crowd::right_of(f1);
            const float ahead = hers_(x + f1.x * .35f * M, z + f1.z * .35f * M) > 0 ? .35f * M : 0.f;
            for (float far_ = .05f; far_ < .95f; far_ += .05f) {
                const float px = x + f1.x * ahead, pz = z + f1.z * ahead, k1 = far_ * M;
                if (g.right > 1e8f && hers_(px + r1.x * k1, pz + r1.z * k1) <= 0) g.right = k1;
                if (g.left > 1e8f && hers_(px - r1.x * k1, pz - r1.z * k1) <= 0) g.left = k1;
            }
            L.step(g, all, n, w, kDt, o);
            for (int i = 0; i < o.n; ++i) { CHECK(o.push[i].touch != crowd::RunInto || book.age(folk[o.push[i].who].id) >= 18); folk.nudge(o.push[i]); sum.touches += o.push[i].touch != 0; sum.hits += o.push[i].touch == crowd::RunInto; }
            sum.stagger += o.stagger;
        }
        const float hers = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();     // the walls of the script's making in it
        if (hers_(o.x, o.z) <= 0 && hers_(x, z) > 0) {      // a wall, a stall: along it, as cityphys::slide has it in the game
            const float mx = o.x - x, mz = o.z - z;
            o.x = x; o.z = z;
            for (const float bend : {.5f, -.5f, 1.f, -1.f, 1.4f, -1.4f}) {
                const float nx = x + (mx * std::cos(bend) + mz * std::sin(bend)) * std::cos(bend), nz = z + (mz * std::cos(bend) - mx * std::sin(bend)) * std::cos(bend);
                if (hers_(nx, nz) > 0) { o.x = nx; o.z = nz; break; }
            }
        }
        vx = (o.x - x) / kDt; vz = (o.z - z) / kDt;
        const float on = ((o.x - x) * std::sin(yaw) + (o.z - z) * std::cos(yaw)) / (sc.speed * M * kDt);
        stood = on < .2f && sc.stands <= 0 ? stood + kDt : 0;
        if (sc.stands > 0) sum.pushed = (std::max)(sum.pushed, std::hypot(o.x - begun.x, o.z - begun.z) / M);
        sum.longest = (std::max)(sum.longest, stood);
        gone += std::hypot(o.x - x, o.z - z);
        x = o.x; z = o.z;
        v.person = rule != 0;
        v.px = v.x = x; v.pz = v.z = z; v.pvx = vx; v.pvz = vz; v.pyaw = yaw; v.pturned = rule == 2 ? L.shape().turned : 0.f;
        if (rule == 2 && L.shape().stagger <= 0 && sc.stands <= 0) sum.carried = (std::max)(sum.carried, std::hypot(vx, vz) / M / sc.speed);
        v.ex = x - std::sin(yaw) * 4 * M; v.ez = z - std::cos(yaw) * 4 * M; v.lx = std::sin(yaw); v.lz = std::cos(yaw);
        s.x = x; s.z = z;
        v.hour = sc.hour + k * kDt * 20 / 3600;
        cars.step(s);
        const auto t1 = std::chrono::steady_clock::now();
        folk.step(v, cars);
        const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t1).count() + hers;
        sum.each.push_back(ms);
        sum.ms += ms; sum.worst_ms = (std::max)(sum.worst_ms, ms);
        ++sum.ticks;
        crowd::Body she = crowd::grown(x, z, yaw - (rule == 2 ? L.shape().turned : 0));
        she.half = .10f * M; she.deep = .11f * M;
        if (f) std::fprintf(f, "T %d %.0f %.0f %.3f %.3f %.2f %.2f %.0f %.0f %.2f %.0f %.0f %.2f\n", k, x, z, yaw, rule == 2 ? L.shape().turned : 0.f, L.shape().slip, L.shape().hand[0].w, L.shape().hand[0].x, L.shape().hand[0].z,
                            L.shape().hand[1].w, L.shape().hand[1].x, L.shape().hand[1].z, L.shape().pace);
        for (int i = 0; i < folk.size(); ++i) {
            const auto& c = folk[i];
            Seen& q = seen[size_t(i)];
            if (c.doing == walkers::Away) { q.id = ~0u; continue; }
            const float ex = x - c.now.x, ez = z - c.now.z, e = std::hypot(ex, ez);
            if (e > 15 * M) { q.id = ~0u; continue; }
            const float turned = c.turned / 127.f * .5f;
            if (f && e < 14 * M) std::fprintf(f, "P %u %.0f %.0f %.3f %.3f %d %d %d %d %d\n", c.id, c.now.x, c.now.z, c.now.yaw, turned, c.doing, c.touch, c.sway[0], c.sway[1], (c.extra & walkers::Child) != 0);
            const crowd::V2 now{c.now.x, c.now.z};
            if (q.id != c.id) { q = Seen(); q.id = c.id; q.at = now; q.yaw = c.now.yaw; q.v = {(c.now.x - c.was.x) / kDt, (c.now.z - c.was.z) / kDt}; continue; }
            const crowd::V2 vel = (now - q.at) * (1 / kDt), acc = (vel - q.v) * (1 / kDt), r = crowd::right_of(crowd::ahead_of(q.yaw));
            const float side = std::fabs(crowd::dot(acc, r)) / M;
            const bool sat = c.doing == walkers::Sit || c.doing == walkers::Lie || c.doing == walkers::Board;
            q.known = q.known || crowd::in_view(ex, ez, c.now.yaw) > 0 || (c.glances && !c.touch);        // or he has looked round
            q.touched = q.touched || c.touch != 0;
            if (e < 2.5f * M) sum.dense += 1;
            if (rule == 2 && c.gives && !q.known && !q.touched && c.touch == 0) ++sum.blind;
            if (e < 2.5f * M && !sat) {
                sum.side.push_back(side);
                if (!q.near_) { q.near_ = true; ++sum.met; q.in_at = now; q.in_r = r; q.out = 0; q.pulse = 0; sum.runs += c.doing == walkers::Run; }
                q.out = (std::max)(q.out, std::fabs(crowd::dot(now - q.in_at, q.in_r)) / M);
                if (c.doing == walkers::Run && q.pulse < 90) { ++sum.near_; q.pulse = 99; }
                if (!q.known && !q.touched) {
                    // Has he moved to the side though he cannot know?
                    if (q.pulse == 0) { ++sum.unseen; q.pulse = .01f; }
                    if (q.pulse < 1 && crowd::size(vel) > .2f * M && side > 2.2f && std::fabs(crowd::dot(vel, r)) > .35f * M) { ++sum.unseen_moves; q.pulse = 1; }
                }
            } else if (q.near_ && e > 3 * M) { q.near_ = false; if (!sat) sum.drift.push_back(q.out); }
            if (e < 1.2f * M && rule) {
                crowd::Body he = crowd::grown(c.now.x, c.now.z, c.now.yaw - turned);
                if (c.extra & walkers::Child) crowd::as_child(he);
                const float g = crowd::gap(she, he).d / M;
                sum.least = (std::min)(sum.least, g);
                sum.deep += g < -.03f;
            }
            if (in_stall(c.now.x, c.now.z) && !in_stall(q.at.x, q.at.z) && e < 3 * M && (c.gives || rule == 1)) ++sum.into;
            const int lie = net.lies(c.now.x, c.now.z), lay = net.lies(q.at.x, q.at.z);
            if (e < 2 * M && (c.gives || rule == 1) && ((lie & 16 && !(lay & 16)) || (lie & 8 && !(lay & 8) && c.doing != walkers::Walk && c.doing != walkers::Hurry))) ++sum.into;
            q.at = now; q.v = vel; q.yaw = c.now.yaw;
        }
    }
    if (f) std::fclose(f);
    sum.pace = gone / M / (sum.ticks * kDt);
    sum.ms /= (std::max)(1, sum.ticks);
    sum.dense /= (std::max)(1, sum.ticks) * 19.6f;
    return sum;
}
void tell(const char* what, const Sum& s) {
    if (s.carried > 1.05f) std::printf("  %-7s at her fastest %.2f of what her legs do\n", what, s.carried);
    if (s.pushed > 0) std::printf("  %-7s pushed %.2f m from where she stood\n", what, s.pushed);
    std::printf("  %-7s met %3d | sideways m/s2: half %.2f, 95%% %.2f, 99%% %.2f | aside m: half %.2f, 90%% %.2f | runners %3d | unseen %3d, of them move %3d | nearest %+.3f m, steps deeper than 3 cm %4d | she %.2f m/s, "
                "stood %.1f s | touched %3d, run into %2d | into walls %d | %.2f people/m2 | give way blindly %d | step half %.3f ms, 95%% %.3f, all %.3f\n",
                what, s.met, at_share(s.side, .5f), at_share(s.side, .95f), at_share(s.side, .99f), at_share(s.drift, .5f), at_share(s.drift, .9f), s.near_, s.unseen, s.unseen_moves, s.least, s.deep, s.pace, s.longest, s.touches,
                s.hits, s.into, s.dense, s.blind, at_share(s.each, .5f), at_share(s.each, .95f), s.ms);
}
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    arithmetic();
    for (const float dense : {.5f, .9f, 1.3f, 1.8f}) for (const float speed : {1.04f, 3.25f, 5.2f}) throng_of(dense, speed, argc > 4 ? argv[4] : nullptr);
    if (argc < 3) { std::printf("%s: %d failed (no city given)\n", bad ? "FAIL" : "ALL PASS", bad); return bad != 0; }
    city::File file;
    traffic::Net net;
    std::string why;
    CHECK(book.load(std::wstring(argv[2], argv[2] + std::strlen(argv[2])).c_str()));
    CHECK(file.load(std::wstring(argv[1], argv[1] + std::strlen(argv[1])).c_str(), why) && net.bind(file, why));
    if (bad) { std::printf("%s\n", why.c_str()); return 1; }
    street = &net;
    {
        size_t n = 0, nt = 0;
        const char* s = file.get<char>("PNAM", n);
        const auto* t = file.get<city::Thing>("THNG", nt);
        int k = 0, stall = -1;
        for (size_t at = 0; s && at < n; ++k) { const size_t l = strnlen(s + at, n - at); if (l == 5 && !memcmp(s + at, "stall", 5)) stall = k; at += l + 1; }
        for (size_t i = 0; t && stall >= 0 && i < nt; ++i)
            if (t[i].mesh == file.first_prop + uint32_t(stall)) { const float a = t[i].yaw * (2 * kPi / 65536); stalls.push_back({t[i].p[0], t[i].p[2], std::cos(a), std::sin(a)}); }
        CHECK(stalls.size() > 20);
        for (uint32_t i = 0; i < net.places.n; ++i) if (net.places[i].kind == traffic::Stall) throng.at.push_back(uint16_t(i));
    }
    if (argc > 3 && !std::strcmp(argv[3], "stalls")) { for (const Stall& t : stalls) std::printf("%.2f %.2f yaw %.0f\n", t.x / kB, t.z / kB, std::atan2(t.s, t.c) * 57.3f); return 0; }
    // Down the High Street on its pavement: the network's own middle line, metre by metre.
    const auto on_foot = [&](std::vector<crowd::V2> rough) {
        std::vector<crowd::V2> out;
        for (size_t i = 0; i + 1 < rough.size(); ++i) {
            const crowd::V2 d = rough[i + 1] - rough[i];
            const int n = (std::max)(1, int(crowd::size(d) / (2 * M)));
            for (int k = 0; k <= n; ++k) {
                const crowd::V2 p = rough[i] + d * (float(k) / n);
                float least = 6 * M; crowd::V2 best{};
                for (uint32_t w = 0; w < net.ways.n; ++w) {
                    const auto& e = net.ways[w];
                    if (e.kind == traffic::Doorway || e.kind == traffic::Over || std::hypot(net.nodes[e.a].x - p.x, net.nodes[e.a].z - p.z) > e.length + least) continue;
                    float l, r;
                    for (float at = 0; at <= e.length; at += .5f * M) { const auto q = net.walk(w, at, 0, l, r); const float far_ = std::hypot(q.x - p.x, q.z - p.z); if (far_ < least) { least = far_; best = {q.x, q.z}; } }
                }
                if (least < 6 * M && (out.empty() || crowd::size(best - out.back()) > 1 * M)) out.push_back(best);
            }
        }
        return out;
    };
    const auto p = [](float u, float v) { return crowd::V2{u * kB, v * kB}; };
    const float side = 6.6f * M / kB;
    const std::vector<crowd::V2> high = on_foot({p(200 - side, 300), p(196 - side, 316), p(199 - side, 334)});
    std::vector<crowd::V2> back(high.rbegin(), high.rend());
    std::vector<Scene> scenes = {
        {"market_walk", {p(189.5f, 299.6f), p(209.5f, 292.1f)}, 1.04f, 6, 11},
        {"market_full", {p(189.5f, 299.6f), p(209.5f, 292.1f)}, 1.04f, 6, 11, 0, 350},
        {"market_full_run", {p(187.3f, 294.6f), p(206.2f, 287.6f), p(208, 290.3f), p(208, 292.65f), p(189.5f, 299.6f)}, 3.25f, 6, 11, 0, 350},
        {"market_stands", {p(196.0f, 297.15f), p(197, 297.0f)}, 1.f, 6, 11, 0, 0, 40},
        {"market_run", {p(187.3f, 294.6f), p(206.2f, 287.6f), p(208, 290.3f), p(208, 292.65f), p(189.5f, 299.6f)}, 3.25f, 6, 11},
        {"market_dash", {p(187.3f, 294.6f), p(206.2f, 287.6f), p(208, 290.3f), p(208, 292.65f), p(189.5f, 299.6f)}, 5.2f, 6, 11},
        {"high_walk", high, 1.04f, 6, 11.5f},
        {"high_run", high, 3.25f, 6, 11.5f},
        {"high_knots", high, 1.04f, 6, 11.5f, 0, 0, 0, true},
        {"high_knots_run", high, 3.25f, 6, 11.5f, 0, 0, 0, true},
        {"high_back", back, 3.25f, 6, 11.5f},
    };
    const char* only = argc > 3 ? argv[3] : nullptr;
    char* day = nullptr;
    if (_dupenv_s(&day, nullptr, "DAY") == 0 && day)
        for (Scene& s : scenes) s.day = std::atoi(day);   // 0 Sunday
    std::free(day);
    for (const Scene& s : scenes) {
        if (only && std::strcmp(only, "all") && std::strcmp(only, s.name)) continue;
        std::printf("%s: %.0f m at %.2f m/s, day %d, %.1f h\n", s.name, [&] { float l = 0; for (size_t i = 1; i < s.way.size(); ++i) l += crowd::size(s.way[i] - s.way[i - 1]); return l / M; }(), s.speed, s.day, s.hour);
        for (size_t i = 1; i < s.way.size(); ++i)
            for (float t = 0; t <= 1; t += .01f) { const crowd::V2 q = s.way[i - 1] + (s.way[i] - s.way[i - 1]) * t; if (hers_(q.x, q.z) <= 0) { std::printf("  the script leads into something at %.2f %.2f\n", q.x / kB, q.z / kB); break; } }
        const Sum none = play(s, net, 0, nullptr), old = play(s, net, 1, argc > 4 ? argv[4] : nullptr), now = play(s, net, 2, argc > 4 ? argv[4] : nullptr);
        tell("nobody", none);
        tell("old", old);
        tell("new", now);
        CHECK(now.blind == 0 && now.longest < 2.2f && now.into == 0 && now.pushed == 0 && now.carried < 1.25f && (s.speed > 2 || now.least > -.045f));
    }
    std::printf("%s: %d failed\n", bad ? "FAIL" : "ALL PASS", bad);
    return bad != 0;
}

#include "stubs_fight.h"
