// How she stands with her fists up, laid over the finished pose of a tick. The level's own keys hold her hands where the chest once was: with
// the chest open (posture.h) they stood before her eyes, flat, and her boots side by side. After photographs of women who box and kickbox:
// the left boot ahead, the right one behind on its ball and turned out, hips and shoulders a third of a turn to the right, both knees soft,
// the chin down, the fists at the height of cheek and chin, the right one at her jaw, the elbows before the ribs.
// The blows stay the level's own: the arm that strikes goes where it always went, and so does what is hit.
#pragma once
#include "posture.h"
#include "spar.h"

namespace trmod { namespace spar {
using posture::Joint;
using street::Mat;
using street::V;

struct Shown { Move move = Rest; int tick = 0; float legs = 0, chest = 0, hand[2] = {0, 0}; bool told = false; };       // hand: right, left; told: by the fight, this tick
inline Shown& shown() { static Shown s; return s; }

// One tick: how much of the stance each part has. A blow lends its own arm and the chest until it has landed.
inline void follow(Shown& s, Move move, int tick) {
    s.move = move; s.tick = tick;
    const bool up = move != Rest && move != Lower, kick = move == Kick;
    const bool strikes = (move >= Left && move <= SlapRight) || kick;
    const bool out = strikes && tick < contact[move] + 2;
    const auto go = [](float& v, float to, float step) { v = to > v ? (std::fmin)(to, v + step) : (std::fmax)(to, v - step); };
    const float quick = strikes ? 1.f / (contact[move] - 1) : 1 / 7.f;
    const bool right = move == Right || move == SlapRight;
    go(s.legs, up && !(kick && out) ? 1.f : 0.f, kick && !out ? 1 / 12.f : quick);
    const bool slips = (move == WeaveLeft || move == WeaveRight) && tick < 5;      // (the level's own keys lean her aside)
    go(s.chest, up ? out ? 0.f : slips ? .4f : 1.f : 0.f, out ? quick : 1 / 8.f);
    go(s.hand[0], up ? out && (right || kick) ? kick ? .4f : 0.f : 1.f : 0.f, out ? quick : 1 / 8.f);
    go(s.hand[1], up ? out && !right && !kick ? 0.f : 1.f : 0.f, out ? quick : 1 / 8.f);
}
inline bool any(const Shown& s) { return s.legs + s.chest + s.hand[0] + s.hand[1] > .001f; }

namespace stance {
constexpr float degree = street::pi / 180;
inline Mat mix(const Mat& a, const Mat& b, float t) {
    using namespace street::blend_detail;
    return t <= 0 ? a : t >= 1 ? b : quatToMat(slerpQuat(matToQuat(a), matToQuat(b), t));
}
inline V mix(V a, V b, float t) { return a + (b - a) * t; }
// A piece from its own long axis (y) and the axis its joint bends about (x).
inline Mat piece(V down, V hinge) {
    const V y = street::unit(down, {0, 1, 0}), x = street::unit(hinge - y * street::dot(hinge, y), {1, 0, 0});
    return {x, y, street::cross(x, y)};
}
// Two bones from a to c, the joint between them towards `side`. sign: which way round it bends (an elbow 1, a knee -1).
inline void limb(Joint* j, V from, V to, V side, float sign, float w) {
    const float l1 = street::norm(j[1].p - j[0].p), l2 = street::norm(j[2].p - j[1].p);
    V way = to - from;
    const float far_ = street::norm(way), d = (std::fmin)((std::fmax)(far_, std::fabs(l1 - l2) + 1), (l1 + l2) * .998f);
    way = street::unit(way, {0, 1, 0});
    const float x = (l1 * l1 - l2 * l2 + d * d) / (2 * d), y = std::sqrt((std::fmax)(0.f, l1 * l1 - x * x));
    const V out = street::unit(side - way * street::dot(side, way), {0, 0, 1});
    const V mid = from + way * x + out * y, end = from + way * d;
    const V hinge = street::cross(mid - from, end - mid) * sign;
    // What is left of the pose below goes with its bones: the hand or the boot at the end of them stays as it was.
    const Mat first = street::swing(j[1].p - j[0].p, mid - from) * j[0].r, second = street::swing(j[2].p - j[1].p, end - mid) * j[1].r;
    j[0].r = mix(first, piece(mid - from, hinge), w); j[1].r = mix(second, piece(end - mid, hinge), w);
    j[0].p = from; j[1].p = mid; j[2].p = end;
}
inline V bent(const Joint* j) {                             // where the joint between lies now, seen from the line
    const V way = street::unit(j[2].p - j[0].p, {0, 1, 0}), m = j[1].p - j[0].p;
    return street::unit(m - way * street::dot(m, way), {0, 0, 1});
}
}  // namespace stance

// j: her fifteen pieces round her own place on the ground, y down; ahead: where she faces, level.
inline void lay(Joint* j, const Shown& s, V ahead) {
    using namespace stance;
    using street::norm; using street::unit; using street::dot;
    enum { ThighL = posture::ThighL, ThighR = posture::ThighR, Chest = posture::Chest, ArmR = posture::ArmR, ArmL = posture::ArmL, Head = posture::Head };
    const auto soft = [](float t) { return posture::soft(t); };
    const V right{ahead.z, 0, -ahead.x}, up{0, 1, 0};
    const auto at = [&](float x, float y, float z) { return right * x + up * y + ahead * z; };
    const Mat face{right, up, ahead};
    const auto turned = [&](float yaw, float pitch, float roll = 0) {      // degrees: to her right, ahead and down, onto her right side
        const auto about = [](V k, float a) { return posture::spin(k, a * degree); };
        return about(up, yaw) * about(right, -pitch) * about(ahead, roll) * face;
    };
    const Joint was[posture::Pieces] = {j[0], j[1], j[2], j[3], j[4], j[5], j[6], j[7], j[8], j[9], j[10], j[11], j[12], j[13], j[14]};
    const float beat = s.tick * 2 * street::pi / 48, breath = s.move == Guard ? std::sin(beat) : 0, sway = s.move == Guard ? std::sin(beat + 1.1f) : 0;

    // The boots: ankles 55 over the soles, the ball of the foot 40 before them.
    const auto boot = [&](float x, float z, float yaw, float heel, V& ankle) {
        const Mat r = turned(yaw, heel);
        ankle = at(x, 0, z) + r.z * 0 - r.y * 55 - r.z * 40;
        return r;
    };
    V foot[2];
    const Mat sole[2] = {boot(-52, 132, 9, 0, foot[0]), boot(70, -52, 48, 15, foot[1])};          // left, right
    const Mat hips = turned(30, 3, 0);
    // As low as both knees want to be: 27 and 34 degrees.
    V waist = at(6 + 3 * sway, 0, 6 + 5 * sway);
    float low = -1e9f;
    const Mat was_hips = posture::square(was[0].r), back = was_hips.inv();
    for (int k = 0; k < 2; ++k) {
        const int t = k ? ThighR : ThighL;
        const V hip = waist + hips * (back * (was[t].p - was[0].p));
        const float l1 = norm(was[t + 1].p - was[t].p), l2 = norm(was[t + 2].p - was[t + 1].p), d = posture::apart(l1, l2, (k ? 34 : 27) * degree);
        const V a = foot[k] - hip;
        low = (std::fmax)(low, foot[k].y - std::sqrt((std::fmax)(1.f, d * d - a.x * a.x - a.z * a.z)) - hip.y);
    }
    waist.y += low + 2.5f * breath;

    const float legs = soft(s.legs);
    j[0].p = mix(was[0].p, waist, legs);
    j[0].r = mix(was[0].r, hips, legs);
    for (int k = 0; k < 2; ++k) {
        // The left boot goes ahead first, then the right one back.
        const int t = k ? ThighR : ThighL;
        const float go = soft(k ? s.legs * 1.5f - .5f : s.legs * 1.5f), lift = 4 * go * (1 - go) * (k ? 26 : 34) * (s.move == Kick ? 0 : 1);
        const V ankle = mix(was[t + 2].p, foot[k], go) - up * lift;
        const V hip = j[0].p + j[0].r * (back * (was[t].p - was[0].p));
        const V knee = unit(mix(bent(was + t), unit(sole[k].z - up * dot(sole[k].z, up)), go));
        limb(j + t, hip, ankle, knee, -1, legs);
        j[t + 2].r = mix(was[t + 2].r, sole[k], go);
    }

    // The chest hangs on the hips; the head looks on ahead, the chin down.
    const float chest = soft(s.chest);
    const V off = j[0].r * (back * (was[Chest].p - was[0].p));
    const Mat ribs = turned(36, 8 + breath, 2), was_ribs = posture::square(was[Chest].r), in = was_ribs.inv();
    j[Chest].p = j[0].p + off;
    j[Chest].r = mix(was[Chest].r, ribs, chest);
    j[Head].p = j[Chest].p + j[Chest].r * (in * (was[Head].p - was[Chest].p));
    j[Head].r = mix(was[Head].r, turned(3, 9), chest);

    for (int k = 0; k < 2; ++k) {
        const int a = k ? ArmL : ArmR;
        const float w = soft(s.hand[k]), side = k ? -1.f : 1.f;
        const V shoulder = j[Chest].p + j[Chest].r * (in * (was[a].p - was[Chest].p) + V{side * -2.f, -6, 8} * w);
        // The wrists, from the joint of her head; the fist is a hand's breadth further on.
        const V fist = j[Head].p + (k ? at(-50, 38 + 2 * breath, 150) : at(52, 34 + 2 * breath, 86));
        const V hand = mix(was[a + 2].p, fist, w);
        const V elbow = unit(mix(bent(was + a), k ? at(-.42f, 1, .05f) : at(.55f, 1, -.12f), w));
        limb(j + a, shoulder, hand, elbow, 1, w);
        // The wrist straight, the knuckles on in the line of the forearm and a little in; a slap keeps the wrist its keys have.
        const V along = unit(j[a + 2].p - j[a + 1].p), hinge = j[a + 1].r.x;
        const Mat palm = slap(s.move) ? was[a + 2].r : street::swing(was[a + 2].r.y, along) * was[a + 2].r;
        j[a + 2].r = mix(palm, piece(along + right * (-.16f * side) + ahead * .12f, hinge), w);
    }
}
} }  // namespace trmod::spar
