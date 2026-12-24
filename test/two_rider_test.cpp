// Offline test for two_rider.h: a seated pose made here goes over to three other machines; her hands must be on their
// bars and her feet on their pegs or pedals, and what is not near the old machine must stay as it was.
#include <cstdio>

#include "../src/two_rider.h"

using namespace trmod;
using namespace trmod::rider;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

static Rig lara() {
    static const int parent[15] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 7, 11, 12, 7};
    static const int16_t bone[15][3] = {{0, 0, 0}, {-42, 20, 2}, {9, 185, 3}, {1, 192, -8}, {43, 20, 2}, {-10, 185, 2}, {0, 193, -2}, {-1, -49, 11},
                                        {59, -142, -12}, {10, 95, -2}, {1, 101, -1}, {-57, -143, -12}, {-9, 98, -2}, {-1, 99, -1}, {2, -198, -23}};
    Rig r{};
    r.n = 15;
    for (int i = 0; i < 14; ++i) r.joint[i] = uint8_t(i + (i >= 7));
    for (int i = 1; i < 15; ++i) r.bones[i] = {int16_t(parent[i]), bone[i][0], bone[i][1], bone[i][2]};
    return r;
}
// Leaning forward by so much, hands and feet where a machine wants them.
static Frame seated(const Rig& r, const Machine& m, float forward, V left, V right) {
    Frame f{};
    f.n = 15;
    f.root[0] = int16_t(m.hips.x); f.root[1] = int16_t(m.hips.y); f.root[2] = int16_t(m.hips.z);
    f.rot[7] = street::encode(turn({1, 0, 0}, -forward));
    motionkit::Goals g;
    for (int i = 0; i < 2; ++i) {
        g.leg[i] = {i ? right : left, {i ? 90.f : -90.f, -300, 200}, 1};
        g.arm[i] = {flip(m.grip, i == 1), {i ? -300.f : 300.f, -300, -100}, 1};
    }
    check(motionkit::solve(f, r, g), "a pose to begin with");
    return f;
}
static float gap(const Frame& f, const Rig& r, int joint, V to) {
    detail::Pose s;
    detail::read(f, r, s);
    return street::norm(s.p[joint] - to);
}

int main() {
    const Rig r = lara();
    // round a steering head
    const Machine home = home_bike();
    const V right = on_bars(home, home.grip, .3f), left = on_bars(home, flip(home.grip, true), .3f);
    check(right.z < home.grip.z && left.z > home.grip.z, "bars turned to the right bring the right grip back");

    Machine to[2];
    to[0] = {{0, -432, -151}, {148, -471, 86}, {93, -192, -85}, {0, -417, 157}, .4922f};       // a roadster
    to[1] = {{0, -397, -151}, {134, -448, 80}, {53, -195, 44}, {0, -408, 148}, .2967f};        // a moped
    const Frame straight = seated(r, home, 1.12f, flip(home.ankle, true), home.ankle);
    for (const Machine& m : to) {
        const Fit k = fit(straight, r, home, m);
        check(k.tilt > .03f && k.tilt < .8f, "higher bars: she sits up");
        for (const float a : {-.23f, 0.f, .23f}) {
            Frame f = straight;
            Holds h;
            for (int i = 0; i < 2; ++i) {
                h.hand0[i] = flip(home.grip, !i); h.hand1[i] = on_bars(m, flip(m.grip, !i), a);
                h.foot0[i] = flip(home.ankle, !i); h.foot1[i] = flip(m.ankle, !i);
            }
            check(pass(f, r, home, k, h, 1), "passed on");
            for (int i = 0; i < 2; ++i) {
                check(gap(f, r, i ? 10 : 13, h.hand1[i]) < (a == 0 ? 9 : 32), "hand on the grip");     // her back does not turn here
                check(gap(f, r, i ? 6 : 3, h.foot1[i]) < 9, "foot on the peg");
            }
        }
        // Standing beside it she has nothing to do with it yet.
        Frame f = straight;
        f.root[0] = 380;
        const Frame was = f;
        Holds h;
        for (int i = 0; i < 2; ++i) {
            h.hand0[i] = flip(home.grip, !i); h.hand1[i] = flip(m.grip, !i);
            h.foot0[i] = flip(home.ankle, !i); h.foot1[i] = flip(m.ankle, !i);
        }
        check(pass(f, r, home, k, h) && !std::memcmp(f.root, was.root, sizeof f.root), "beside it: untouched");
        detail::Pose a, b;
        detail::read(was, r, a); detail::read(f, r, b);
        float most = 0;
        for (int i = 0; i < 15; ++i) most = std::fmax(most, street::norm(a.p[i] - b.p[i]));
        check(most < 9, "beside it: every joint where it was");
    }

    // the bicycle: right pedal ahead at rest, down after a quarter forward
    const Pedals p{{0, -126, -30}, {51, -126, 41}};
    check(std::fabs(pedal(p, 0, false).z - 41) < .1f && std::fabs(pedal(p, 0, true).z + 101) < .1f, "level pedals");
    check(pedal(p, street::pi / 2, false).y > -126 + 70 && pedal(p, street::pi / 2, true).y < -126 - 70, "forward pushes the front one down");
    for (int i = 0; i < 40; ++i) {
        const float c = i * 2 * street::pi / 40 - street::pi, t = cycle_time(p, c, 40);
        check(t >= 0 && t <= 40, "a moment of the clip");
        for (const bool l : {false, true}) {
            const V a = pedal(p, c, l), b = cycle_pedal(t, 40, l);
            check(std::fabs((a.y + 126) - (b.y + 131)) < 5 && std::fabs((a.z + 30) - (b.z + 26)) < 5, "whose pedals are there");
        }
    }

    // Hands on something before her.
    Frame f = straight;
    const V a{-80, -420, 60}, b{70, -400, 70};
    check(grasp(f, r, a, b, 1) && gap(f, r, 13, a) < 9 && gap(f, r, 10, b) < 9, "both hands on it");
    Frame g = straight;
    check(!grasp(g, r, a, b, 0) && !std::memcmp(&g, &straight, 80), "no weight, no change");
    Frame dog = straight;
    dog.n = 14;
    check(!pass(dog, r, home, {}, {}), "another skeleton is refused");
    std::printf("two riders: %d failures\n", failures);
    return failures != 0;
}
