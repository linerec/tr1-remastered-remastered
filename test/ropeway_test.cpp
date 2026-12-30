// The cable car: its round, the four stops and their doors, how it swings with somebody in it, its floor, glass and roof.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>

#include "../src/ropeway.h"

using namespace trmod::rope;

// A round as the town has it: two wheels, a bend that crawls in the middle, spans that run. Metres and seconds.
static std::vector<Point> round_trip() {
    std::vector<Point> p;
    double t = 0;
    float v = .3f;
    V last;
    const auto put = [&](float x, float y, float z, float want) {
        const V q{x * M, y * M, z * M};
        if (!p.empty()) {
            const float d = len(q - last) / M;
            const float next = want > v ? (std::fmin)(want, std::sqrt(v * v + 2 * d)) : want;
            t += 2 * d / (v + next);
            v = next;
        }
        p.push_back({{q.x, q.y, q.z}, float(t)});
        last = q;
    };
    const float g = 2.6f, L = 160;
    const auto h = [](float z) { return z < 40 ? 6 + z * .5f : z > 120 ? 6 + (160 - z) * .5f : 26.f; };
    const auto speed = [](float s) { const float a = (std::fmin)(std::fabs(s - 80), (std::fmin)(s, 160 - s)); return a < 4 ? .3f : (std::fmin)(4.6f, std::sqrt(.09f + 2 * (a - 4))); };
    for (float s = 0; s < L; s += 1) put(g, h(s), s, speed(s));
    for (int i = 0; i < 24; ++i) put(g * std::cos(i * kPi / 24), 6, L + g * std::sin(i * kPi / 24), .3f);
    for (float s = L; s > 0; s -= 1) put(-g, h(s), s, speed(s));
    for (int i = 0; i <= 24; ++i) put(-g * std::cos(i * kPi / 24), 6, -g * std::sin(i * kPi / 24), .3f);
    return p;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::vector<Point> p = round_trip();
    for (size_t i = 1; i < p.size(); ++i) assert(p[i].w > p[i - 1].w);
    Line l;
    assert(!l.route.bind(p.data(), 3));
    assert(l.route.bind(p.data(), int(p.size())));
    const Route& r = l.route;
    // Two wheels with the platform outside, the crawl in the middle once each way.
    int outside = 0;
    for (const Stop& s : r.stops) outside += s.side == Right;
    assert(r.stops.size() == 4 && outside == 2);
    assert(!r.bumps.empty());

    // Even going: no step along the whole round is a jerk, and the way back begins where the way out ended.
    for (double t = 0; t < r.round; t += 1. / 30) {
        const Place a = r.place(t), b = r.place(t + 1. / 30);
        assert(len(b.p - a.p) < 5.2f / 30 * M);
        assert(dot(a.way, b.way) > .985f);
    }
    assert(len(r.place(0).p - r.place(r.round).p) < 2);

    // Doors: shut everywhere but at a stop, on the platform's side only, wide open for a good while there.
    for (const Stop& s : r.stops) {
        const Side other = s.side == Right ? Left : Right;
        float wide = 0;
        for (float d = 0; d < s.to - s.from; d += .1f) {
            const float t = r.wrap(s.from + d);
            assert(r.door(t, other) == 0);
            if (r.door(t, s.side) > .95f) wide += .1f;
        }
        assert(wide > 8);
        assert(r.door(r.wrap(s.from + .1f), s.side) == 0 && r.door(r.wrap(s.to - .1f), s.side) == 0);
        assert(r.door(r.wrap(s.to + 2), s.side) == 0);
    }

    for (unsigned k = 0; k < 9; ++k) { l.add(k, k * r.round / 9, 2.35f); l.add(k, k * r.round / 9, 4.35f); }
    assert(l.cabin.size() == 9 && l.roof == 2.35f && l.floor == 4.35f && l.cabin[7].tied && !l.cabin[0].tied);

    // A whole round of all cabins in a gale: the swing stays what a body can stand in, and dies down.
    l.wind = 1;
    float most = 0, step = 0;
    double t = 0;
    for (; t < r.round + 5; t += 1. / 30) {
        l.tick(t, r.place(t).p);
        for (int k = 0; k < 9; ++k) {
            const Cabin& c = l.cabin[size_t(k)];
            most = (std::fmax)(most, std::hypot(c.hang.x, c.hang.z));
            step = (std::fmax)(step, len(l.middle(k, l.floor) - l.middle(k, l.floor, true)));
        }
    }
    printf("swing in a gale %.1f degrees, floor %.0f units a step\n", most * 57.3f, step);
    assert(most < .2f && step < 100);
    // She jumps about on one side: it answers, and never turns over.
    l.wind = .2f;
    float hers = 0;
    for (int i = 0; i < 600; ++i, t += 1. / 30) {
        l.tick(t, r.place(t).p);
        l.weigh(0, right(l.cabin[0].now.way) * .8f, i % 30 == 0 ? right(l.cabin[0].now.way) * 3.f : V{});
        hers = (std::fmax)(hers, std::hypot(l.cabin[0].hang.x, l.cabin[0].hang.z));
    }
    printf("with her in it %.1f degrees\n", hers * 57.3f);
    assert(hers > .02f && hers < .25f);

    // Floor: through its middle, lower on the side it leans to.
    const V hang{.1f, 0, 0}, at = Line::below({0, 5000, 0}, hang, 4.35f);
    assert(std::fabs(Line::level(at, hang, at.x, at.z) - at.y) < .01f);
    assert(Line::level(at, hang, at.x + 200, at.z) > at.y + 15);

    // Glass all round when shut; a gap towards the platform when a door is open, big enough for her and only there.
    Cabin& c = l.cabin[1];
    const auto glass = [&](V way) {
        int hit = 0;
        const V m = l.middle(1, l.floor);
        l.walls(1, m, [&](float ax, float az, float bx, float bz) {
            const V mid{(ax + bx) / 2 - m.x, 0, (az + bz) / 2 - m.z};
            hit += dot(unit(mid), way) > .95f;
        });
        return hit;
    };
    const V side = unit(right(c.now.way));
    c.door[0] = c.door[1] = 0;
    assert(glass(side) > 0 && glass(side * -1.f) > 0);
    c.door[Right] = 1;
    assert(glass(side) == 0 && glass(side * -1.f) > 0);
    c.door[Right] = 0; c.door[Left] = 1;
    assert(glass(side) > 0 && glass(side * -1.f) == 0);

    // Her hand: only between stops, only the door she faces, never the one that is tied; the next platform shuts it again.
    l.aboard = 1;
    double free = t;
    while (r.stop(r.wrap(free + c.phase))) free += 1;
    l.tick(free - 1. / 30, c.now.p); l.tick(free, c.now.p);
    const V feet = l.middle(1, l.floor), out = unit(right(c.now.way));
    assert(l.door_at(feet, std::atan2(out.x, out.z)) == Right);
    assert(l.door_at(feet, std::atan2(-out.x, -out.z)) == Left);
    assert(l.door_at(feet, Line::yaw(c.now)) == -1);
    l.on_roof = true; assert(l.door_at(feet, std::atan2(out.x, out.z)) == -1); l.on_roof = false;
    c.wants[Right] = true;
    for (int i = 0; i < 60; ++i) l.tick(free += 1. / 30, c.now.p);
    assert(c.door[Right] > .95f || r.stop(r.wrap(free + c.phase)));
    while (!r.stop(r.wrap(free + c.phase))) l.tick(free += 1. / 30, c.now.p);
    l.tick(free += 1. / 30, c.now.p);
    assert(!c.wants[Right]);

    // The benches look at each other across the middle.
    V e0, o0, e1, o1;
    l.bench(1, 0, e0, o0); l.bench(1, 1, e1, o1);
    assert(dot(o0, o1) < -.99f && dot(e1 - e0, o0) > 0);
    // A cabin that comes between her and the lens: from outside only, and not when it goes over them.
    const V body{0, 1300, 0};
    const auto open = [&](V a, V b) { return open_before(a, b, body, 1.14f * M, 700, 1900); };
    assert(std::fabs(open({-4 * M, 1300, 0}, {4 * M, 1300, 0}) - 2.86f / 8) < .01f);
    assert(open({-4 * M, 2100, 0}, {4 * M, 2100, 0}) == 1 && open({-4 * M, 1300, 1.3f * M}, {4 * M, 1300, 1.3f * M}) == 1);
    assert(open({0, 1300, 0}, {4 * M, 1300, 0}) == 1 && open({-4 * M, 1300, 0}, {-2 * M, 1300, 0}) == 1);
    assert(open({-2 * M, 2700, 0}, {2 * M, 1100, 0}) < 1);
    // Whoever sits at one end leaves her the other, seen from either bench; two leave her nothing.
    const float one[] = {-.43f}, two[] = {-.43f, .43f};
    RiderHealth rider;
    rider.hurt(3,60,1);
    assert(rider.remaining==40);
    rider.hurt(3,60,2);
    assert(rider.remaining==0);
    rider.hurt(4,10,3);
    assert(rider.remaining==90);
    assert(std::hypot(kSeatDepth+.08f,kSeatSide+.235f)<.887f);
    assert(full(0, one, 0) == 0 && full(1, one, 1) == 3 && full(0, one, 1) == 5 && full(0, two, 2) == 7 && full(1, two, 2) == 7);
    puts("ropeway: ok");
}
