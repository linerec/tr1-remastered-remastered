// The number on a bus stop's flag: a cream plate over the Corporation's flag, both sides alike, and on it whatever stops
// there, as large as there is room. Knows nothing of the game; city_life.cpp puts them up (stop_board_test.cpp).
#pragma once
#include <cmath>
#include <vector>

#include "machine_kit.h"

namespace trmod { namespace stopboard {
constexpr float kMid = 172, kUp = 985, kHalf = 150, kHalfUp = 135, kOut = 13;     // the plate on the pole of props.py's bus_stop(): along the flag, up, half its size, how far before its middle
constexpr uint32_t kCream = 0xF4EFDC, kInk = 0x12351A, kGreen = 0x1E5A2A;

// A stroke along points, flat, at z.
inline void stroke(kit::Mesh& m, const std::vector<kit::V3>& p, float w, float z, bool ring = false) {
    const size_t n = p.size(), all = ring ? n : n - 1;
    std::vector<kit::V3> a, b;
    for (size_t k = 0; k < n; ++k) {
        const kit::V3 in = kit::unit(p[k] - p[k ? k - 1 : ring ? n - 1 : 0]), out = kit::unit(p[k + 1 < n ? k + 1 : ring ? 0 : n - 1] - p[k]);
        const kit::V3 u = !ring && !k ? out : !ring && k + 1 == n ? in : kit::unit(in + out);
        const kit::V3 to = !ring && !k ? out : in;
        const float wide = w * .5f / (std::max)(.5f, kit::dot(u, to));          // a corner is cut to a point, but not to a long one
        a.push_back(p[k] + kit::V3{-u.y * wide, u.x * wide, 0});
        b.push_back(p[k] - kit::V3{-u.y * wide, u.x * wide, 0});
    }
    for (size_t k = 0; k < all; ++k) {
        const size_t j = (k + 1) % n;
        kit::V3 q[4] = {b[k], b[j], a[j], a[k]};
        for (kit::V3& v : q) v.z = z;
        m.quad(q[0], q[1], q[2], q[3]);
    }
}
inline std::vector<kit::V3> arc(float x, float y, float rx, float ry, float from, float to, int n = 20) {       // degrees, 0 to the right, anticlockwise
    std::vector<kit::V3> p;
    for (int k = 0; k <= n; ++k) {
        const float a = (from + (to - from) * float(k) / float(n)) * kit::kDeg;
        p.push_back({x + rx * std::cos(a), y + ry * std::sin(a), 0});
    }
    return p;
}
inline std::vector<kit::V3> round(float x, float y, float rx, float ry) { auto p = arc(x, y, rx, ry, 0, 360, 28); p.pop_back(); return p; }

// One figure, 1 high and .62 wide, its left lower corner at 0.
constexpr float kWide = .62f;
inline kit::Mesh figure(int d) {
    kit::Mesh m;
    m.with({kInk, .55f, 0});
    constexpr float w = .15f, h = w * .5f;
    const auto tail = [&](bool up) {                        // of a 9; turned upside down of a 6
        std::vector<kit::V3> p = {{.545f, .69f, 0}, {.538f, .55f, 0}, {.505f, .40f, 0}, {.44f, .24f, 0}, {.285f, .0f, 0}};
        if (up) for (kit::V3& q : p) q = {kWide - q.x, 1 - q.y, 0};
        return p;
    };
    const auto add = [](std::vector<kit::V3> a, const std::vector<kit::V3>& b) { a.insert(a.end(), b.begin(), b.end()); return a; };
    switch (d) {
    case 0: stroke(m, round(.31f, .5f, .31f - h, .5f - h), w, 0, true); break;
    case 1: stroke(m, {{.12f, .74f, 0}, {.36f, .90f, 0}, {.36f, 0, 0}}, w, 0); break;
    case 2: stroke(m, add(arc(.31f, .69f, .225f, .235f, 170, -25), {{.075f, h, 0}, {.58f, h, 0}}), w, 0); break;
    case 3: stroke(m, arc(.29f, .715f, .20f, .21f, 145, -90), w, 0); stroke(m, arc(.29f, .295f, .235f, .22f, 90, -150), w, 0); break;
    case 4: stroke(m, {{.58f, .27f, 0}, {.09f, .27f, 0}, {.40f, .92f, 0}, {.40f, 0, 0}}, w, 0); break;
    case 5: stroke(m, add({{.54f, 1 - h, 0}, {.15f, 1 - h, 0}, {.115f, .52f, 0}}, arc(.29f, .32f, .245f, .245f, 105, -150)), w, 0); break;
    case 6: stroke(m, round(.31f, .31f, .235f, .235f), w, 0, true); stroke(m, tail(true), w, 0); break;
    case 7: stroke(m, {{.04f, 1 - h, 0}, {.53f, 1 - h, 0}, {.21f, 0, 0}}, w, 0); break;
    case 8: stroke(m, round(.31f, .715f, .19f, .21f), w, 0, true); stroke(m, round(.31f, .295f, .235f, .22f), w, 0, true); break;
    default: stroke(m, round(.31f, .69f, .235f, .235f), w, 0, true); stroke(m, tail(false), w, 0); break;
    }
    return m;
}
// The plate, its middle at 0, both faces; the green of the flag goes round it.
inline kit::Mesh plate() {
    kit::Mesh m;
    m.with({kGreen, .5f, 0}).box({-kHalf, -kHalfUp, -kOut}, {kHalf, kHalfUp, kOut});
    m.with({kCream, .6f, 0});
    for (float s : {1.f, -1.f}) m.quad({-kHalf + 14, -kHalfUp + 14, s * (kOut + 1)}, {kHalf - 14, -kHalfUp + 14, s * (kOut + 1)}, {kHalf - 14, kHalfUp - 14, s * (kOut + 1)}, {-kHalf + 14, kHalfUp - 14, s * (kOut + 1)});
    return m;
}
struct Glyph { int figure; float x, y, size; };             // on the plate, from its middle; size: how high
// Up to four numbers: one fills it, two stand one above the other, more in two columns.
inline std::vector<Glyph> layout(const uint8_t* no, int n) {
    std::vector<Glyph> out;
    n = n > 4 ? 4 : n;
    const int rows = n > 1 ? 2 : 1, columns = n > 2 ? 2 : 1;
    const float w = (2 * kHalf - 44) / float(columns), h = (2 * kHalfUp - 60) / float(rows);
    for (int k = 0; k < n; ++k) {
        const int digits = no[k] > 99 ? 3 : no[k] > 9 ? 2 : 1;
        const float wide = float(digits) * kWide + float(digits - 1) * .1f, size = (std::min)(h * (rows > 1 ? .84f : 1.f), w * (columns > 1 ? .82f : .94f) / wide);
        const float x = (float(k % columns) + .5f) * w - w * float(columns) * .5f - wide * size * .5f, y = (float(rows) * .5f - .5f - float(k / columns)) * h - size * .5f;
        int v = no[k];
        for (int j = digits; j-- > 0; v /= 10) out.push_back({v % 10, x + float(j) * (kWide + .1f) * size, y, size});
    }
    return out;
}
// A face of it: the flag stands out to the right of the road's direction (yaw, 0 north, a quarter turn east). side 0 is read by those who come, 1 by those
// who go the other way. The town's axes are left-handed (right is east when one looks north), so this is a turn and a mirror, as yearplace::face().
inline kit::Mat face(float yaw, int side) {
    const float s = std::sin(yaw), c = std::cos(yaw), k = side ? -1.f : 1.f;
    kit::Mat m;
    m.m[0][0] = c * k; m.m[2][0] = -s * k;                  // to the right as one reads it
    m.m[0][2] = -s * k; m.m[2][2] = -c * k;                 // towards whoever reads it
    return m;
}
inline kit::V3 middle(float yaw) { return {std::cos(yaw) * kMid, kUp, -std::sin(yaw) * kMid}; }        // from the pole's foot
} }
