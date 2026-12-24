// The rider of Kingsmere's two-wheelers. Every movement is one Lara has already: the motorbike's of her Home, fitted to
// that machine by laras_home/bike/ride.py, the bicycle clips of GYM.MOT, and her own way of picking something up. Here a
// pose of these goes over to another machine: hips, hands and feet that are at a place of the old one move to the same
// place of the new one, the back straightens until the arms bend as they did, and what is in between keeps its movement.
// Places are x to the right, y down, z ahead, about the ground between the wheels. Pure, so test/two_rider_test.cpp runs it.
#pragma once
#include "contact_ik.h"

namespace trmod { namespace rider {
using street::Frame;
using street::Mat;
using street::Rig;
using street::V;

struct Machine {
    V hips, grip, ankle, head;          // the hip joint of the seated rider; the right wrist and ankle; on the steering axis
    float rake = 0;
};
// Home's motorbike as ride.py seats her (model.py: GRIP, PEG, STEER with WRIST, ANKLE), and its bicycle (cycle.py).
inline Machine home_bike() { return {{0, -396, -159}, {120, -417, 128}, {94, -185, -134}, {0, -378.3f, 170.6f}, .47997f}; }
inline Machine home_cycle() { return {{-3, -444, -81}, {106, -440, 105}, {58, -182, 4}, {0, -348, 143}, .31416f}; }
constexpr float kCycleArm = 68.f;       // its cranks

inline float smooth(float u) { u = std::fmax(0.f, std::fmin(1.f, u)); return u * u * (3 - 2 * u); }
inline Mat turn(V k, float a) {
    const float c = std::cos(a), s = std::sin(a), t = 1 - c;
    return {{t * k.x * k.x + c, t * k.x * k.y + s * k.z, t * k.x * k.z - s * k.y},
            {t * k.x * k.y - s * k.z, t * k.y * k.y + c, t * k.y * k.z + s * k.x},
            {t * k.x * k.z + s * k.y, t * k.y * k.z - s * k.x, t * k.z * k.z + c}};
}
// A place on the bars with these turned, + to the right.
inline V on_bars(const Machine& m, V p, float a) {
    return m.head + turn({0, -std::cos(m.rake), -std::sin(m.rake)}, -a) * (p - m.head);
}
inline V flip(V p, bool left) { return left ? V{-p.x, p.y, p.z} : p; }

struct Fit { V hips; float tilt = 0; };                    // how far the hips move, how far she sits up
struct Holds {                                              // index 0 left, 1 right: where it is on the old, on the new machine
    V hand0[2], hand1[2], foot0[2], foot1[2];
};

namespace detail {
struct Pose { V p[15]; Mat w[15]; };
inline void read(const Frame& f, const Rig& r, Pose& s) {
    s.p[0] = {float(f.root[0]), float(f.root[1]), float(f.root[2])};
    s.w[0] = street::decode(f.rot[0]);
    for (int k = 1; k < 15; ++k) {
        const auto& b = r.bones[k];
        s.p[k] = s.p[b.parent] + s.w[b.parent] * V{float(b.x), float(b.y), float(b.z)};
        s.w[k] = s.w[b.parent] * street::decode(f.rot[k]);
    }
}
// Hips moved, pelvis and chest leant back by their shares, the face kept where it looked.
inline void sit(Frame& f, const Pose& s, V hips, float tilt) {
    const Mat a = turn({1, 0, 0}, tilt * .4f) * s.w[0], b = turn({1, 0, 0}, tilt) * s.w[7];
    f.root[0] = int16_t(std::lround(s.p[0].x + hips.x));
    f.root[1] = int16_t(std::lround(s.p[0].y + hips.y));
    f.root[2] = int16_t(std::lround(s.p[0].z + hips.z));
    f.rot[0] = street::encode(a);
    f.rot[7] = street::encode(a.inv() * b);
    f.rot[14] = street::encode(b.inv() * s.w[14]);
}
}
inline bool fits(const Frame& f, const Rig& r) { return f.n == 15 && r.n == 15; }

// The seat's part of it, found once from the pose of riding straight on. reach: how long her arms are at least, for a
// machine one sits on upright.
inline Fit fit(const Frame& seated, const Rig& rig, const Machine& from, const Machine& to, float reach = 0) {
    Fit k;
    k.hips = to.hips - from.hips;
    if (!fits(seated, rig)) return k;
    detail::Pose s, q;
    detail::read(seated, rig, s);
    const auto arm = [&](const detail::Pose& p, const Machine& m) {
        return street::norm(p.p[8] - flip(m.grip, false)) + street::norm(p.p[11] - flip(m.grip, true));
    };
    const float want = std::fmax(arm(s, from), reach * 2);
    float lo = -.35f, hi = .95f;
    for (int i = 0; i < 14; ++i) {
        const float mid = (lo + hi) / 2;
        Frame f = seated;
        detail::sit(f, s, k.hips, mid);
        detail::read(f, rig, q);
        (arm(q, to) < want ? lo : hi) = mid;
    }
    k.tilt = (lo + hi) / 2;
    return k;
}

// How much something is where the old machine has it: 1 within a hand's breadth, 0 two feet away.
inline float held(V p, V place, float free_ = 230.f) { return 1 - smooth((street::norm(p - place) - 45.f) / (free_ - 45.f)); }

// body: how much of the seat counts; below 0 it follows from where the hips are.
inline bool pass(Frame& f, const Rig& rig, const Machine& from, const Fit& k, const Holds& h, float body = -1) {
    if (!fits(f, rig)) return false;
    detail::Pose s;
    detail::read(f, rig, s);
    if (body < 0) body = held(s.p[0], from.hips, 330.f);
    detail::sit(f, s, k.hips * body, k.tilt * body);
    motionkit::Goals g;
    for (int i = 0; i < 2; ++i) {
        const int leg = i ? 4 : 1, arm = i ? 8 : 11;
        auto& a = g.leg[i];                                 // the solver has the left leg first, and the right arm
        const V df = (h.foot1[i] - h.foot0[i]) * held(s.p[leg + 2], h.foot0[i]);
        a.target = s.p[leg + 2] + df;
        a.pole = s.p[leg + 1] + (df + k.hips * body) * .5f;
        a.weight = 1;
        auto& b = g.arm[1 - i];
        const V dh = (h.hand1[i] - h.hand0[i]) * held(s.p[arm + 2], h.hand0[i]);
        b.target = s.p[arm + 2] + dh;
        b.pole = s.p[arm + 1] + (dh + k.hips * body) * .5f;
        b.weight = 1;
    }
    return motionkit::solve(f, rig, g);
}

// Hands on two places while she stands beside it: weight 0 leaves them to the animation.
inline bool grasp(Frame& f, const Rig& rig, V left, V right, float weight) {
    if (!fits(f, rig) || weight <= 0) return false;
    detail::Pose s;
    detail::read(f, rig, s);
    motionkit::Goals g;
    for (int i = 0; i < 2; ++i) {
        const int arm = i ? 8 : 11;
        auto& b = g.arm[1 - i];
        b.target = s.p[arm + 2] * (1 - weight) + (i ? right : left) * weight;
        b.pole = s.p[arm + 1] + V{i ? 60.f : -60.f, 40.f, -40.f} * weight;
        b.weight = 1;
    }
    return motionkit::solve(f, rig, g);
}

// The bicycle's feet. crank: how far it has turned, + forward, 0 as TWOS has the pedals; right: where the right one is then.
struct Pedals { V bb, right; };
inline V pedal(const Pedals& p, float crank, bool left) {
    const float y = p.right.y - p.bb.y, z = p.right.z - p.bb.z, s = left ? -1.f : 1.f, c = std::cos(crank), n = std::sin(crank);
    return {s * p.right.x, p.bb.y + s * (y * c + z * n), p.bb.z + s * (z * c - y * n)};
}
// Which moment of the clip has the feet there. Its feet go round the other way, front up; the clip is as good backwards.
inline float cycle_time(const Pedals& p, float crank, int frames) {
    const V r = pedal(p, crank, false);
    const float up = std::atan2(-(r.y - p.bb.y), r.z - p.bb.z);     // of the right pedal, from the front
    const float t = up / (2 * street::pi) * frames;
    return t < 0 ? t + frames : t;
}
inline V cycle_pedal(float time, int frames, bool left) {           // of Home's bicycle at that moment
    const float a = time * 2 * street::pi / frames, s = left ? -1.f : 1.f;
    return {s * 58, -131 - s * kCycleArm * std::sin(a), -26 + s * kCycleArm * std::cos(a)};
}
} }
