// How far one sees behind her in a room: to its walls and its ceiling, through the open street door if that is where behind her lies. Which way
// one looks it leaves alone (city_sight.h). By itself, for test/rooms_eye_test.cpp.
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
constexpr float kOff = .17f, kMost = 2.15f;         // off the plaster; from her at most in a small room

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
    if (t.z > -.5f && t.z < .05f) {                         // she stands in the doorway: its jambs, until one is past them
        const float jamb = (std::min)(away(f.door + f.half - .1f - t.x, ux), away(t.x - f.door + f.half - .1f, -ux)), past = uz > 0 ? away(.05f - t.z, uz) : away(t.z + .4f, -uz);
        if (jamb < past) r = (std::min)(r, jamb);
    }
    const float det = f.leaf[2] * uz - f.leaf[3] * ux, wx = f.leaf[0] - t.x, wz = f.leaf[1] - t.z;
    if (std::fabs(det) > 1e-3f) {                           // the leaf that stands in the room; while she passes it closely it is no wall
        const float s = (f.leaf[2] * wz - f.leaf[3] * wx) / det, along = (ux * wz - uz * wx) / det;
        if (s > .55f && s < r + kOff && along > -.1f && along < 1.1f) r = (std::min)(r, s - kOff);
    }
    return r;
}
// How far the lens may stand from her at all: near in a shop, as out of doors in a hall, and it draws in while she comes through the door.
inline float most(const Frame& f, const V& t, float full) {
    const float hall = (std::min)(1.f, (std::max)(0.f, ((std::min)({f.w, f.d, f.h * 3.2f}) - 8) / 8));
    const float in = (std::min)(full, kMost), k = (std::min)(1.f, (std::max)(0.f, (-.15f - t.z) / 2.2f));
    return full + (in - full) * (f.open && t.z > -2.4f ? k : 1.f) * (1 - hall);
}
// How much of the way from a to b lies in the air of the room, 0 .. 1.
inline float clear(const Frame& f, const V& a, const V& b) {
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, flat = std::hypot(dx, dz);
    float k = 1;
    if (flat > .01f) k = (std::min)(k, air(f, a, dx / flat, dz / flat, flat) / flat);
    const float top = f.h - .28f + kOff;
    if (b.y > top && dy > 1e-4f) k = (std::min)(k, (std::max)(0.f, (top - a.y) / dy));
    if (b.y < .08f && dy < -1e-4f) k = (std::min)(k, (std::max)(0.f, (.08f - a.y) / dy));
    if (dz > 1e-4f && a.z < -.55f && b.z > -.55f) {         // under the lintel, or not through the door at all
        const float s = (-.55f - a.z) / dz;
        if (a.y + dy * s > 1.95f) k = (std::min)(k, s);
    }
    return k;
}
} } }
