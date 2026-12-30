// The lens behind her, wherever the last word on it is ours: the town, its rooms, the line below, a wall she hangs on.
//
// Which way it looks is the mouse's affair and nobody else's. Nothing in here turns the view or tips it, ever, not by a degree: what stands in
// the way only brings the lens nearer, along the very line it looks along, at once, and lets it out again softly. Where there is no room behind
// her at all it ends at her shoulder, and she is left out of the picture until there is (she_is_in_the_way of city_game.cpp).
//
// Everything is measured from her, not from the point the lens looks at: with a gun in her hand that point lies a good step before her, behind the
// very wall she stands at. By itself, for test/rooms_eye_test.cpp. Any units; y up or down.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace city { namespace sight {
struct V {
    float x = 0, y = 0, z = 0;
    V operator+(const V& q) const { return {x + q.x, y + q.y, z + q.z}; }
    V operator-(const V& q) const { return {x - q.x, y - q.y, z - q.z}; }
    V operator*(float k) const { return {x * k, y * k, z * k}; }
};
inline float dot(const V& a, const V& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(const V& a) { return std::sqrt(dot(a, a)); }
struct State { bool on = false; V her; float side = 1, back = 0; };      // of the way to her shoulder; from there to the lens
constexpr float kM = 434.f, kPad = .15f * kM;                            // so far it stays off what is in the way

// her: the middle of her. eye, look: the lens and the point it looks at. most: it stands no farther from her than this. seconds: since the last
// picture. way(a, b): how much of the way from a to b is open, 0 .. 1. Returns how far the lens is from the middle of her.
template<class Way> float behind(const V& her, V& eye, V& look, State& s, float seconds, float most, Way way) {
    V d = look - eye;
    const float far_ = len(d);
    if (far_ < 1) { s.on = false; return len(eye - her); }
    d = d * (1 / far_);
    const float full = dot(her - eye, d);
    if (full < 1) { s.on = false; return len(eye - her); }              // it stands before her: somebody else's view
    const bool fresh = !s.on || len(her - s.her) > .9f * kM;
    const V off = eye + d * full - her;                                 // over her shoulder, square to the view
    const float l = len(off);
    float side = 1;
    if (l > 1) {
        const float open = way(her, her + off * (1 + kPad / l));
        if (open < 1) side = (std::max)(0.f, (std::min)(1.f, (open * (l + kPad) - kPad) / l));
    }
    s.side = fresh || side < s.side ? side : (std::min)(side, s.side + seconds / .35f);
    const V from = her + off * s.side;
    const float want = (std::min)(full, most), flat = std::hypot(d.x, d.z);
    const V right = flat > .02f ? V{d.z / flat, 0, -d.x / flat} : V{1, 0, 0};
    const V up = {right.y * d.z - right.z * d.y, right.z * d.x - right.x * d.z, right.x * d.y - right.y * d.x};
    // The middle and the four corners of the picture close before the lens.
    static constexpr float corner[5][2] = {{0, 0}, {.16f, .09f}, {-.16f, .09f}, {.16f, -.09f}, {-.16f, -.09f}};
    float back = want;
    for (const auto& c : corner) {
        const float open = way(from, from - d * (want + kPad) + right * (c[0] * kM) + up * (c[1] * kM));
        if (open < 1) back = (std::min)(back, (std::max)(0.f, open * (want + kPad) - kPad));
    }
    s.back = fresh || back < s.back ? back : (std::min)(back, s.back + 3.2f * kM * seconds);
    s.on = true; s.her = her;
    if (s.side < 1 || s.back < full - .5f) {
        eye = from - d * s.back;
        look = eye + d * far_;
    }
    return len(eye - her);
}
// How much of the way from a to b is open before coordinate `limit`, upwards or downwards. Who stands beyond it already may go no farther.
inline float before(float a, float b, float limit, bool below) {
    if (below ? b <= limit || b <= a : b >= limit || b >= a) return 1;
    return (std::max)(0.f, (std::min)(1.f, (limit - a) / (b - a)));
}
// The same for anything of which one can only say whether a point is free. What is not free at a itself does not count.
template<class Free> float until(const V& a, const V& b, Free free, int parts = 24) {
    if (!free(a)) return 1;
    for (int i = 1; i <= parts; ++i) if (!free(a + (b - a) * (float(i) / parts))) {
        float lo = float(i - 1) / parts, hi = float(i) / parts;
        for (int k = 0; k < 5; ++k) { const float m = (lo + hi) * .5f; (free(a + (b - a) * m) ? lo : hi) = m; }
        return lo;
    }
    return 1;
}
} } }
