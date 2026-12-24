// A small modelling kit for things one stands close to: rounded boxes, plates, turned shapes, tubes, pictures. Units
// are the level's (434 to a metre): x to the right along the front, y up, z towards whoever looks at it.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace kit {
struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    V3 operator-(V3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    V3 operator*(float k) const { return {x * k, y * k, z * k}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { const float l = length(a); return l > 1e-9f ? a * (1 / l) : V3{0, 1, 0}; }
inline V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }

struct Mat {                                               // rows; p -> m * p + t
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    V3 t;
    V3 turn(V3 p) const {
        return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z,
            m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z};
    }
    V3 operator()(V3 p) const { return turn(p) + t; }
    Mat operator*(const Mat& b) const {
        Mat o;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) o.m[i][j] = m[i][0] * b.m[0][j] + m[i][1] * b.m[1][j] + m[i][2] * b.m[2][j];
        o.t = (*this)(b.t);
        return o;
    }
};
inline Mat move(V3 t) { Mat a; a.t = t; return a; }
inline Mat scale(float x, float y, float z) { Mat a; a.m[0][0] = x; a.m[1][1] = y; a.m[2][2] = z; return a; }
inline Mat scale(float k) { return scale(k, k, k); }
inline Mat rx(float a) {
    Mat r;
    const float c = std::cos(a), s = std::sin(a);
    r.m[1][1] = c;
    r.m[1][2] = -s;
    r.m[2][1] = s;
    r.m[2][2] = c;
    return r;
}
inline Mat ry(float a) {
    Mat r;
    const float c = std::cos(a), s = std::sin(a);
    r.m[0][0] = c;
    r.m[0][2] = s;
    r.m[2][0] = -s;
    r.m[2][2] = c;
    return r;
}
inline Mat rz(float a) {
    Mat r;
    const float c = std::cos(a), s = std::sin(a);
    r.m[0][0] = c;
    r.m[0][1] = -s;
    r.m[1][0] = s;
    r.m[1][1] = c;
    return r;
}
constexpr float kDeg = 3.14159265f / 180.f;

// How a surface looks. PRINT: the part's picture over the colour, where the picture is opaque.
enum Kind : uint8_t {
    PLAIN,
    PAPER,
    GLASS,
    SKIN,
    SCREEN,
    LIT,
    LAMP,
    BRUSHED,
    GRILLE,
    PRINT,
    HAMMER,
    SHADE,
    WALLS,
    CLOTH
};
struct Vertex {
    float p[3];
    int8_t n[4];
    float uv[2];
    uint8_t c[4];
    uint8_t k[4];
};    // k: rough, metal, kind, how open it lies
static_assert(sizeof(Vertex) == 32, "machine_gl.cpp");
struct Paint {
    uint32_t rgb = 0x808080;
    float rough = .5f, metal = 0;
    Kind kind = PLAIN;
    float open = 1;
};    // rgb as written: 0xRRGGBB

class Mesh {
public:
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    Mat at;                                                // where the next shape goes
    Paint paint;
    Mesh& with(const Paint& p) { paint = p; return *this; }
    Mesh& put(const Mat& m) { at = m; return *this; }

    uint32_t vertex(V3 p, V3 n, float u = 0, float w = 0) {
        const V3 q = at(p), m = unit(at.turn(n));
        const auto s = [](float f) { return int8_t(std::lround(std::max(-1.f, std::min(1.f, f)) * 127)); };
        const auto b = [](float f) { return uint8_t(std::lround(std::max(0.f, std::min(1.f, f)) * 255)); };
        v.push_back({{q.x, q.y, q.z}, {s(m.x), s(m.y), s(m.z), 0}, {u, w},
            {uint8_t(paint.rgb >> 16), uint8_t(paint.rgb >> 8), uint8_t(paint.rgb), 255},
            {b(paint.rough), b(paint.metal), uint8_t(paint.kind), b(paint.open)}});
        return uint32_t(v.size() - 1);
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { i.push_back(a); i.push_back(b); i.push_back(c); }
    void face(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(a, b, c); tri(a, c, d); }

    // A flat piece: corners from the lower left, anticlockwise; the picture upright in it (v 0 at the top).
    Mesh& quad(V3 a, V3 b, V3 c, V3 d, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
        const V3 n = cross(b - a, d - a);
        const uint32_t q = vertex(a, n, u0, v1);
        vertex(b, n, u1, v1); vertex(c, n, u1, v0); vertex(d, n, u0, v0);
        face(q, q + 1, q + 2, q + 3);
        return *this;
    }
    Mesh& sheet(
        float x0, float y0, float x1, float y1, float z, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
        return quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, u0, v0, u1, v1);
    }
    Mesh& box(V3 lo, V3 hi) {
        const V3 p[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z},
            {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
        static const int f[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {0, 4, 7, 3}, {5, 1, 2, 6}, {7, 6, 2, 3}, {0, 1, 5, 4}};
        for (const auto& q : f) quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]]);
        return *this;
    }
    // A box with its edges rounded by r, in n steps.
    Mesh& round(V3 lo, V3 hi, float r, int n = 2) {
        const V3 c = (lo + hi) * .5f, h = (hi - lo) * .5f;
        r = std::min(r, std::min(h.x, std::min(h.y, h.z)) * .98f);
        const int m = 2 * (n + 1);
        static const int axis[6][3] = {{0, 1, 2}, {0, 1, 2}, {2, 1, 0}, {2, 1, 0}, {0, 2, 1}, {0, 2, 1}};
        const float hh[3] = {h.x, h.y, h.z};
        for (int f = 0; f < 6; ++f) {
            const int a = axis[f][0], b = axis[f][1], w = axis[f][2];
            const float side = f % 2 ? -1.f : 1.f;
            const uint32_t base = uint32_t(v.size());
            // Lines of the grid: n steps over the rounding, by equal angles, then straight to the other side.
            const auto line = [&](int k, float half) {
                const int q = k <= n ? k : m - 1 - k;
                const float from = half - r * (1 - std::tan(.7853982f * float(n - q) / float(n)));
                return k <= n ? -from : from;
            };
            for (int j = 0; j < m; ++j) for (int k = 0; k < m; ++k) {
                float p[3];
                p[a] = line(k, hh[a]); p[b] = line(j, hh[b]); p[w] = side * hh[w];
                float in[3], d[3], l = 0;
                for (int q = 0; q < 3; ++q) {
                    in[q] = std::max(-hh[q] + r, std::min(hh[q] - r, p[q]));
                    d[q] = p[q] - in[q];
                    l += d[q] * d[q];
                }
                l = std::sqrt(l);
                V3 nn{d[0] / l, d[1] / l, d[2] / l}, q{in[0] + nn.x * r, in[1] + nn.y * r, in[2] + nn.z * r};
                vertex(q + c, nn, p[a] / (2 * hh[a]) + .5f, .5f - p[b] / (2 * hh[b]));
            }
            for (int j = 0; j + 1 < m; ++j)
                for (int k = 0; k + 1 < m; ++k) {
                    const uint32_t q = base + uint32_t(j * m + k);
                    face(q, q + 1, q + uint32_t(m) + 1, q + uint32_t(m));
                }
        }
        return *this;
    }
    static std::vector<V3> outline(float x0, float y0, float x1, float y1, float r, int n) {
        std::vector<V3> p;
        r = std::min(r, std::min(x1 - x0, y1 - y0) * .5f);
        const float cx[4] = {x1 - r, x0 + r, x0 + r, x1 - r}, cy[4] = {y1 - r, y1 - r, y0 + r, y0 + r};
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k <= n; ++k) {
                const float a = 1.5707963f * (float(c) + float(k) / float(n));
                p.push_back({cx[c] + r * std::cos(a), cy[c] + r * std::sin(a), 0});
            }
        return p;
    }
    // A plate with round corners standing out from z0 to z1, its front edge broken by b; the picture lies on its front.
    Mesh& plate(float x0, float y0, float x1, float y1, float z0, float z1, float corner, float b = 0, int n = 4,
        bool back = false) {
        const auto p = outline(x0, y0, x1, y1, corner, n);
        const size_t m = p.size();
        const float cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f, kx = b > 0 ? 1 - 2 * b / (x1 - x0) : 1,
                    ky = b > 0 ? 1 - 2 * b / (y1 - y0) : 1;
        const auto uv = [&](V3 q, float& u, float& w) { u = (q.x - x0) / (x1 - x0); w = 1 - (q.y - y0) / (y1 - y0); };
        std::vector<V3> in(m), nr(m);
        for (size_t k = 0; k < m; ++k) {
            in[k] = {cx + (p[k].x - cx) * kx, cy + (p[k].y - cy) * ky, z1};
            const V3 d = p[(k + 1) % m] - p[(k + m - 1) % m];
            nr[k] = unit({d.y, -d.x, 0});
        }
        float u, w;
        const uint32_t mid = vertex({cx, cy, z1}, {0, 0, 1}, .5f, .5f), first = uint32_t(v.size());
        for (size_t k = 0; k < m; ++k) { uv(in[k], u, w); vertex(in[k], {0, 0, 1}, u, w); }
        for (size_t k = 0; k < m; ++k) tri(mid, first + uint32_t(k), first + uint32_t((k + 1) % m));
        const uint32_t s = uint32_t(v.size());
        for (size_t k = 0; k < m; ++k) {
            uv(p[k], u, w);
            vertex({p[k].x, p[k].y, z0}, nr[k], u, w); vertex({p[k].x, p[k].y, z1 - b}, nr[k], u, w);
            vertex({p[k].x, p[k].y, z1 - b}, nr[k] + V3{0, 0, 1}, u, w); vertex(in[k], nr[k] + V3{0, 0, 1}, u, w);
        }
        for (size_t k = 0; k < m; ++k) {
            const uint32_t a = s + uint32_t(k * 4), c = s + uint32_t((k + 1) % m * 4);
            face(a, c, c + 1, a + 1);
            if (b > 0) face(a + 2, c + 2, c + 3, a + 3);
        }
        if (back) {
            const uint32_t q = vertex({cx, cy, z0}, {0, 0, -1}, .5f, .5f), f2 = uint32_t(v.size());
            for (size_t k = 0; k < m; ++k) {
                uv(p[k], u, w);
                vertex({p[k].x, p[k].y, z0}, {0, 0, -1}, u, w);
            }
            for (size_t k = 0; k < m; ++k) tri(q, f2 + uint32_t((k + 1) % m), f2 + uint32_t(k));
        }
        return *this;
    }
    // Turned round the y axis: pairs of radius and height, from below. sharp: every ring has its own shade.
    Mesh& lathe(std::initializer_list<std::array<float, 2>> list, int n = 20, bool sharp = false, float from = 0,
        float to = 6.2831853f) {
        const std::vector<std::array<float, 2>> p(list);
        const auto slope = [&](size_t a, size_t b) {
            const float dr = p[b][0] - p[a][0], dy = p[b][1] - p[a][1], l = std::sqrt(dr * dr + dy * dy) + 1e-6f;
            return std::array<float, 2>{dy / l, -dr / l};
        };
        const auto ring = [&](size_t k, std::array<float, 2> s) {
            const uint32_t b = uint32_t(v.size());
            for (int j = 0; j <= n; ++j) {
                const float a = from + (to - from) * float(j) / float(n);
                vertex({p[k][0] * std::sin(a), p[k][1], p[k][0] * std::cos(a)},
                    {s[0] * std::sin(a), s[1], s[0] * std::cos(a)}, float(j) / float(n),
                    float(k) / float(p.size() - 1));
            }
            return b;
        };
        uint32_t last = 0;
        for (size_t k = 0; k < p.size(); ++k) {
            const auto sa = k ? slope(k - 1, k) : slope(k, k + 1), sb = k + 1 < p.size() ? slope(k, k + 1) : sa;
            const float turn = sa[0] * sb[0] + sa[1] * sb[1];
            const bool edge = sharp || turn < .62f;
            const std::array<float, 2> mid{sa[0] + sb[0], sa[1] + sb[1]};
            const uint32_t a = ring(k, edge ? sa : mid);
            if (k)
                for (int j = 0; j < n; ++j)
                    face(last + uint32_t(j), last + uint32_t(j) + 1, a + uint32_t(j) + 1, a + uint32_t(j));
            last = edge && k + 1 < p.size() && k ? ring(k, sb) : a;
        }
        return *this;
    }
    Mesh& tube(const std::vector<V3>& p, float r, int n = 8, float ribs = 0) {
        if (p.size() < 2) return *this;
        V3 side = unit(cross(p[1] - p[0], std::fabs(unit(p[1] - p[0]).y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0}));
        uint32_t last = 0;
        float run = 0;
        for (size_t k = 0; k < p.size(); ++k) {
            const V3 d = unit(p[std::min(k + 1, p.size() - 1)] - p[k ? k - 1 : 0]);
            side = unit(side - d * dot(side, d));
            const V3 up = cross(d, side);
            if (k) run += length(p[k] - p[k - 1]);
            const uint32_t b = uint32_t(v.size());
            for (int j = 0; j <= n; ++j) {
                const float a = 6.2831853f * float(j) / float(n);
                const V3 o = side * std::cos(a) + up * std::sin(a);
                vertex(p[k] + o * (r * (ribs > 0 && k % 2 ? 1 - ribs : 1)), o, float(j) / float(n), run);
            }
            if (k)
                for (int j = 0; j < n; ++j)
                    face(last + uint32_t(j), b + uint32_t(j), b + uint32_t(j) + 1, last + uint32_t(j) + 1);
            last = b;
        }
        return *this;
    }
    Mesh& add(const Mesh& o, const Mat& m) {
        const uint32_t b = uint32_t(v.size());
        for (Vertex q : o.v) {
            const V3 p = m({q.p[0], q.p[1], q.p[2]}), n = unit(m.turn({float(q.n[0]), float(q.n[1]), float(q.n[2])}));
            q.p[0] = p.x; q.p[1] = p.y; q.p[2] = p.z;
            q.n[0] = int8_t(n.x * 127); q.n[1] = int8_t(n.y * 127); q.n[2] = int8_t(n.z * 127);
            v.push_back(q);
        }
        for (uint32_t k : o.i) i.push_back(b + k);
        return *this;
    }
};
} }
