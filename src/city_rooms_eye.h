// Where the camera stands while she is in a room: behind her as far as there is air, through the open street door if that is
// where behind her lies, and round to her shoulder where a wall is too near. By itself, for test/rooms_eye_test.cpp.
// Metres of the room: x along the front, y up, z out of it; the front wall fills z -.35 .. 0.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace city { namespace roomeye {
struct V { float x = 0, y = 0, z = 0; };
struct Frame {
    float w = 6, d = 6, h = 2.6f;
    float cut[4] = {};                              // a second front: x and z along [0] [1] reach [2]; [3]: there is one
    float door = 0, half = .45f;                    // the middle of the way in, and half of it
    bool open = false;                              // and one can see through it
    float leaf[4] = {};                             // the leaf of it, where it stands now: from x z, along x z (its length); none: 0 0
};
struct State { bool on = false; V t; float turn = 0, far_ = 0; };     // turn: off the way the game wants it, radians
constexpr float kOff = .17f, kMost = 2.15f, kGood = 1.05f;            // off the plaster; from her at most; as near as is pleasant

inline float away(float have, float per) { return per > 1e-4f ? (std::max)(0.f, have / per) : 1e9f; }
// The way from t along ux uz to the street leads through the door, a hand's breadth off its jambs.
inline bool leads_out(const Frame& f, const V& t, float ux, float uz) {
    if (uz < .2f) return false;
    const float clear = f.half - .15f;
    for (const float z : {-.35f, 0.f, .25f}) if (z > t.z && std::fabs(t.x + ux / uz * (z - t.z) - f.door) > clear) return false;
    return std::fabs(t.x - f.door) < clear + .1f || t.z < -.35f;
}
// How far one may go from t along ux uz (of length one).
inline float air(const Frame& f, const V& t, float ux, float uz, float most) {
    const float w = f.w * .5f - kOff, back = -.35f - f.d + kOff, front = -.35f - kOff;
    float r = (std::min)({away(w - t.x, ux), away(t.x + w, -ux), away(t.z - back, -uz)});
    if (f.cut[3] > 0) r = (std::min)(r, away(f.cut[2] + front - t.x * f.cut[0] - t.z * f.cut[1], ux * f.cut[0] + uz * f.cut[1]));
    if (f.open && leads_out(f, t, ux, uz) && r >= away(-.35f - t.z, uz)) r = most;       // outside no wall of the room counts any more
    else r = (std::min)({most, r, away(front - t.z, uz)});
    const float det = f.leaf[2] * uz - f.leaf[3] * ux, wx = f.leaf[0] - t.x, wz = f.leaf[1] - t.z;
    if (std::fabs(det) > 1e-3f) {                           // the leaf that stands in the room; while she passes it closely it is no wall
        const float s = (f.leaf[2] * wz - f.leaf[3] * wx) / det, along = (ux * wz - uz * wx) / det;
        if (s > .55f && s < r + kOff && along > -.1f && along < 1.1f) r = (std::min)(r, s - kOff);
    }
    return r;
}
// e: where the game would have the camera. Once a step.
inline V place(const Frame& f, const V& t, V e, State& s) {
    const float dx = e.x - t.x, dy = e.y - t.y, dz = e.z - t.z, flat = std::hypot(dx, dz), l = std::sqrt(flat * flat + dy * dy);
    if (flat < .05f) { s.on = false; return e; }
    // Out of doors it stands farther off than within: it draws near while she goes in.
    const float k = (std::min)(1.f, (std::max)(0.f, (-.15f - t.z) / 2.2f)), near_ = flat * (std::min)(1.f, kMost / l);
    const float most = (std::min)(flat, f.open && t.z > -2.4f ? flat + (near_ - flat) * k : near_), want = std::atan2(dx, dz);
    const auto at = [&](float turn, float far_) { return air(f, t, std::sin(want + turn), std::cos(want + turn), far_); };
    const bool fresh = !s.on || std::hypot(t.x - s.t.x, t.z - s.t.z) > .9f;
    // The least turn that leaves room enough; the one it has is kept while another is hardly better.
    float best = 0, least = 1e9f;
    const float good = (std::min)(kGood, most);
    for (int i = -27; i <= 27; ++i) {
        const float turn = i * .06f, r = at(turn, most);
        float cost = std::fabs(turn) + 2.4f * (std::max)(0.f, good - r);
        if (!fresh) cost += .10f * std::fabs(turn - s.turn) + .9f * (std::max)(0.f, s.far_ - .1f - r);       // and not with a leap
        if (cost < least) { least = cost; best = turn; }
    }
    s.turn = fresh ? best : s.turn + (std::max)(-.11f, (std::min)(.11f, best - s.turn));
    const float r = at(s.turn, most), ux = std::sin(want + s.turn), uz = std::cos(want + s.turn);
    if (fresh || r < s.far_) {                              // back through a door that is about to close it walks; from behind the leaf too; before a wall it is there at once
        Frame g = f;
        g.open = true;
        g.leaf[2] = g.leaf[3] = 0;
        s.far_ = fresh ? r : (std::max)(r, (std::min)(s.far_ - .14f, air(g, t, ux, uz, most)));
    } else s.far_ = (std::min)(r, s.far_ + .09f);
    s.on = true;
    s.t = t;
    const float part = s.far_ / flat;
    e = {t.x + ux * s.far_, t.y + dy * part + (part < 1 ? .12f * (std::min)(1.f, (1 - part) * 4) : 0.f), t.z + uz * s.far_};
    if (s.far_ < .9f) e.y += (.9f - s.far_) * .7f;          // in a corner: over her shoulder, not into her hair
    e.y = (std::min)(f.h - .28f, e.y);
    if (e.z > -.55f) e.y = (std::min)(e.y, 1.95f);          // under the lintel
    return e;
}
} } }
