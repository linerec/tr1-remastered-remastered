// See machine_hand.h.
#define NOMINMAX
#include "machine_hand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>

namespace trmod { namespace hand {
using namespace kit;
namespace {
struct Raw {
    std::vector<V3> p, n;
    std::vector<float> uv;
    std::vector<uint8_t> layer;
    std::vector<uint16_t> i;
    std::vector<int> picture;
};
bool read(const std::wstring& path, Raw& r) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    std::vector<uint8_t> d;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size > 64 && size < 64 << 20) {
        d.resize(size_t(size));
        if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear();
    }
    fclose(f);
    if (d.empty() || memcmp(d.data(), "TRM\x02", 4)) return false;
    size_t o = 4;
    bool good = true;
    const auto u32 = [&] {
        uint32_t v = 0;
        if (o + 4 <= d.size()) memcpy(&v, d.data() + o, 4);
        else good = false;
        o += 4;
        return v;
    };
    const uint32_t shaders = u32();
    if (shaders > 64) return false;
    o += size_t(shaders) * 44;
    const uint32_t pictures = u32();
    if (pictures > 64 || o + pictures * 2 > d.size()) return false;
    for (uint32_t k = 0; k < pictures; ++k) { uint16_t v; memcpy(&v, d.data() + o + 2 * k, 2); r.picture.push_back(v); }
    o = (o + pictures * 2 + 3) & ~size_t(3);
    const uint32_t bones = u32();
    if (bones) {
        o += 48ull * bones;
        const uint32_t a = u32();
        o += 8ull * a;
        const uint32_t b = u32();
        o += 4ull * b;
        const uint32_t c = u32() & 0xFFFF;
        o += 48ull * b * c;
    }
    const uint32_t ni = u32(), nv = u32();
    if (!good || !ni || !nv || ni > 300000 || nv > 65535 || o + ni * 2ull > d.size()) return false;
    r.i.resize(ni);
    memcpy(r.i.data(), d.data() + o, ni * 2ull);
    o = (o + ni * 2ull + 3) & ~size_t(3);
    if (o + nv * 24ull > d.size()) return false;
    for (uint32_t k = 0; k < nv; ++k) {
        const uint8_t* q = d.data() + o + 24ull * k;
        float p[3];
        memcpy(p, q, 12);
        if (!(std::fabs(p[0]) < 1e5f && std::fabs(p[1]) < 1e5f && std::fabs(p[2]) < 1e5f)) return false;
        r.p.push_back({p[0], p[1], p[2]});
        r.n.push_back({q[12] / 127.5f - 1, q[13] / 127.5f - 1, q[14] / 127.5f - 1});
        r.uv.push_back(q[19] / 255.f); r.uv.push_back(q[23] / 255.f);
        r.layer.push_back(q[15]);
    }
    for (uint16_t k : r.i) if (k >= nv) return false;
    return true;
}
float step(float a, float b, float x) {
    x = std::max(0.f, std::min(1.f, (x - a) / (b - a)));
    return x * x * (3 - 2 * x);
}
// Bends a finger at its three joints towards the palm (-x in the game's piece, whose fingers run along +y).
void curl(std::vector<V3>& p, std::vector<V3>& n, const std::vector<int>& which, float knuckle, float tip,
    const float* joint) {
    const float l = tip - knuckle;
    float cx[48];
    for (float& q : cx) q = 0;
    // The middle line of the finger, by height.
    int count[48] = {};
    const auto slot = [&](float y) { return std::max(0, std::min(47, int((y - knuckle) / l * 47))); };
    for (int k : which) { cx[slot(p[size_t(k)].y)] += p[size_t(k)].x; ++count[slot(p[size_t(k)].y)]; }
    float last = 0;
    for (int k = 0; k < 48; ++k) if (count[k]) { last = cx[k] / float(count[k]); break; }
    for (int k = 0; k < 48; ++k) { if (count[k]) last = cx[k] / float(count[k]); cx[k] = last; }
    for (int pass = 0; pass < 6; ++pass)
        for (int k = 1; k < 47; ++k) cx[k] = (cx[k - 1] + cx[k] * 2 + cx[k + 1]) * .25f;
    const auto angle = [&](float s) {
        return joint[0] * step(-.06f, .20f, s) + joint[1] * step(.34f, .52f, s) + joint[2] * step(.66f, .82f, s);
    };
    for (int k : which) {
        V3& q = p[size_t(k)];
        const float s = (q.y - knuckle) / l;
        if (s <= 0) continue;
        float y = 0, x = 0;
        const int m = 24;
        for (int j = 0; j < m; ++j) {
            const float a = angle(s * (float(j) + .5f) / m);
            y += std::cos(a) * s * l / m;
            x -= std::sin(a) * s * l / m;
        }
        const float a = angle(s), off = q.x - cx[slot(q.y)], base = cx[0] + (cx[slot(q.y)] - cx[0]) * std::cos(a);
        q.x = base + x + off * std::cos(a);
        q.y = knuckle + y + off * std::sin(a);
        const V3 m0 = n[size_t(k)];
        n[size_t(k)] = {m0.x * std::cos(a) - m0.y * std::sin(a), m0.x * std::sin(a) + m0.y * std::cos(a), m0.z};
    }
}
}
Shape load(const wchar_t* dir, bool gloves, Pose pose) {
    Shape s;
    Raw r;
    const bool holds = pose == GRIP;
    const std::wstring name = std::wstring(gloves ? L"HAND_" : L"HAND_BARE_") + (holds       ? L"SODA"
                                                                                    : gloves ? L"GLOVES_REST"
                                                                                             : L"REST");
    if (!read(std::wstring(dir) + L"\\ITEM\\" + name + L".TRM", r)) return s;
    // The right hand is on the side of +x; what it holds in the game has pictures of its own.
    const auto keep = [&](int layer) {
        const int t = layer >= 1 && layer <= int(r.picture.size()) ? r.picture[size_t(layer - 1)] : 0;
        return t >= 8000 && t < 8050;
    };
    std::vector<uint8_t> in(r.p.size(), 0);
    std::vector<uint32_t> tri;
    for (size_t k = 0; k + 2 < r.i.size(); k += 3) {
        const int a = r.i[k], b = r.i[k + 1], c = r.i[k + 2];
        if (r.p[size_t(a)].x < 0 || r.p[size_t(b)].x < 0 || r.p[size_t(c)].x < 0 || !keep(r.layer[size_t(a)])) continue;
        for (int q : {a, b, c}) { in[size_t(q)] = 1; tri.push_back(uint32_t(q)); }
    }
    if (tri.empty()) return s;
    std::vector<V3> p = r.p, n = r.n;
    // Fingers: what hangs together beyond the knuckles. Vertices are doubled at seams, so places count, not numbers.
    if (!holds) {
        const float cut = 50, knuckle = 43;
        std::vector<int> up(p.size());
        std::iota(up.begin(), up.end(), 0);
        const auto root = [&](int k) {
            while (up[size_t(k)] != k) k = up[size_t(k)] = up[size_t(up[size_t(k)])];
            return k;
        };
        for (size_t k = 0; k + 2 < tri.size(); k += 3)
            if (p[tri[k]].y > cut && p[tri[k + 1]].y > cut && p[tri[k + 2]].y > cut) {
                up[size_t(root(int(tri[k])))] = root(int(tri[k + 1]));
                up[size_t(root(int(tri[k + 1])))] = root(int(tri[k + 2]));
            }
        std::vector<int> far_;
        for (size_t k = 0; k < p.size(); ++k) if (in[k] && p[k].y > cut) far_.push_back(int(k));
        for (size_t a = 0; a < far_.size(); ++a)
            for (size_t b = a + 1; b < far_.size(); ++b)
                if (length(p[size_t(far_[a])] - p[size_t(far_[b])]) < .05f) up[size_t(root(far_[a]))] = root(far_[b]);
        struct Finger { float z = 0, top = 0; int n = 0, id = 0; };
        std::vector<Finger> f;
        for (int k : far_) {
            const int q = root(k);
            auto it = std::find_if(f.begin(), f.end(), [&](const Finger& g) { return g.id == q; });
            if (it == f.end()) {
                f.push_back({0, 0, 0, q});
                it = f.end() - 1;
            }
            it->z += p[size_t(k)].z;
            ++it->n;
            it->top = std::max(it->top, p[size_t(k)].y);
        }
        for (Finger& g : f) g.z /= float(g.n);
        f.erase(std::remove_if(f.begin(), f.end(), [](const Finger& g) { return g.top < 58 || g.n < 12; }), f.end());
        std::sort(f.begin(), f.end(), [](const Finger& a, const Finger& b) { return a.z > b.z; });    // the index first
        for (size_t k = 0; k < f.size() && k < 4; ++k) {
            // A finger takes along the part of the palm it grows from.
            const float lo = k + 1 < f.size() ? (f[k].z + f[k + 1].z) * .5f : -1e9f,
                        hi = k ? (f[k].z + f[k - 1].z) * .5f : 1e9f;
            std::vector<int> mine;
            for (size_t q = 0; q < p.size(); ++q)
                if (in[q] && p[q].y > knuckle) {
                    if (p[q].y > cut ? root(int(q)) == f[k].id : (p[q].z > lo && p[q].z <= hi && p[q].z < f[0].z + 6))
                        mine.push_back(int(q));
                }
            static const float bend[kPoses][4][3] = {
                {{.05f, .10f, .05f}, {.12f, .18f, .10f}, {.20f, .24f, .12f}, {.26f, .28f, .14f}},
                {{-.02f, .10f, .06f}, {1.05f, 1.45f, .55f}, {1.12f, 1.50f, .60f}, {1.12f, 1.50f, .60f}},
                {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
                {{-.06f, .02f, .0f}, {-.04f, .03f, .0f}, {-.02f, .04f, .0f}, {.02f, .05f, .0f}},
                {{.55f, .62f, .30f}, {.75f, .85f, .40f}, {.95f, 1.1f, .50f}, {1.05f, 1.25f, .50f}}};
            curl(p, n, mine, knuckle, f[k].top, bend[pose][k]);
        }
    }
    // Into the kit's axes: the fingers run away from us (-z), the palm looks down, the thumb is on the left.
    const auto laid = [](V3 q) { return V3{-q.z, q.x, -q.y}; };
    V3 wrist;
    float wx = 0, wy = 0;
    int nw = 0;
    for (size_t k = 0; k < p.size(); ++k) if (in[k] && r.p[k].y < 12) { wrist = wrist + laid(p[k]); ++nw; }
    if (nw) wrist = wrist * (1.f / float(nw));
    for (size_t k = 0; k < p.size(); ++k)
        if (in[k] && r.p[k].y < 12) {
            const V3 q = laid(p[k]) - wrist;
            wx = std::max(wx, std::fabs(q.x));
            wy = std::max(wy, std::fabs(q.y));
        }
    float best = 1e9f;
    V3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    std::vector<int> number(p.size(), -1);
    for (size_t k = 0; k < tri.size(); ++k) {
        const size_t q = tri[k];
        const bool glove = r.picture[size_t(r.layer[q] - 1)] != 8002;
        Mesh& m = glove ? s.glove : s.skin;
        (glove ? s.glove_picture : s.skin_picture) = r.picture[size_t(r.layer[q] - 1)];
        if (number[q] < 0) {
            m.with({0xFFFFFF, glove ? .75f : .45f, 0, SKIN});
            number[q] = int(m.vertex(laid(p[q]), laid(n[q]), r.uv[2 * q], r.uv[2 * q + 1]));
            const V3 w = laid(p[q]);
            low = {std::min(low.x, w.x), std::min(low.y, w.y), std::min(low.z, w.z)};
            high = {std::max(high.x, w.x), std::max(high.y, w.y), std::max(high.z, w.z)};
            if (!glove && w.z < best) { best = w.z; s.tip = w; }
        }
        m.i.push_back(uint32_t(number[q]));
    }
    s.grip = holds ? V3{(low.x + high.x) * .5f, low.y + 14, low.z + 28} : (low + high) * .5f;
    s.wrist = wrist; s.wide = wx; s.thick = wy;
    float near_ = 1e9f;
    for (size_t k = 0; k < p.size(); ++k)
        if (in[k] && r.picture[size_t(r.layer[k] - 1)] == 8002) {
            const float d = std::fabs(r.p[k].y - 14);
            if (d < near_) {
                near_ = d;
                s.u = r.uv[2 * k];
                s.v = r.uv[2 * k + 1];
            }
        }
    s.ok = true;
    return s;
}
// It leaves the wrist the way the hand lies and bends towards the elbow: an oval that swells, then narrows again.
Mesh arm(const Shape& s, const Mat& hand, V3 elbow, bool gloves) {
    Mesh m;
    m.with({0xFFFFFF, .5f, 0, SKIN});
    const V3 back = unit(hand.turn({0, 0, 1})), from = hand(s.wrist) + back * (gloves ? -5.f : -7.f);
    const float all = length(elbow - from);
    if (all < 1) return m;
    const V3 bend = from + back * (std::min)(70.f, all * .35f);
    const int rings = 20, sides = 24;
    V3 x = hand.turn({1, 0, 0});
    for (int j = 0; j <= rings; ++j) {
        const float t = float(j) / rings, w = 1 - t, d = t * all;
        const V3 c = from * (w * w) + bend * (2 * w * t) + elbow * (t * t),
                 along = unit((bend - from) * w + (elbow - bend) * t + back * 1e-3f);
        x = unit(x - along * dot(x, along));
        const V3 y = cross(along, x);
        const float swell = step(0, 95, d),
                    grow = (gloves ? .76f + .16f * step(0, 14, d) : .85f + .08f * step(0, 40, d)) + .52f * swell -
                           .10f * step(130, 230, d);
        // Flat at the wrist, round further up.
        const float a = s.wide * grow, b = (s.thick + (s.wide - s.thick) * .55f * swell) * grow;
        for (int i = 0; i <= sides; ++i) {
            const float q = 6.2831853f * float(i) / sides, cs = std::cos(q), sn = std::sin(q);
            m.vertex(c + x * (cs * a) + y * (sn * b), unit(x * (cs / a) + y * (sn / b)), s.u, s.v);
        }
    }
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < sides; ++i) {
            const uint32_t q = uint32_t(j * (sides + 1) + i);
            m.face(q, q + 1, q + sides + 2, q + sides + 1);
        }
    return m;
}
Mesh mirrored(const Mesh& m) {
    Mesh o = m;
    for (Vertex& q : o.v) { q.p[0] = -q.p[0]; q.n[0] = int8_t(-q.n[0]); }
    for (size_t k = 0; k + 2 < o.i.size(); k += 3) std::swap(o.i[k + 1], o.i[k + 2]);
    return o;
}
} }
