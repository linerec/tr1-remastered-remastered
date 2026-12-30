// Things brought back before the gallery opened.
#include "museum.h"

namespace trmod { namespace museum {
namespace {
using namespace kit;
constexpr float pi = 3.14159265f, tau = 2 * pi;
const Paint brass{0xeaba65, .25f, .92f}, antique{0xbb853e, .43f, .84f, CAST},
    shadow{0x573619, .6f, .6f, CAST, .57f}, ebony{0x321d17, .41f, 0, WOOD},
    silver{0xe2ddd2, .28f, .96f, kit::BRUSHED}, plainGlass{0xf6ffff, .06f, 0, GLASS};

float sat(float x) { return std::clamp(x, 0.f, 1.f); }
float ease(float x) { x = sat(x); return x * x * (3 - 2 * x); }
float sq(float x) { return x * x; }
float wave(float a) { return std::atan2(std::sin(a), std::cos(a)); }
float bearing(V3 a) { return std::atan2(a.x, a.z); }
int detail(int lod, int a, int b, int c) { return !lod ? a : lod == 1 ? b : c; }
V3 radial(float a, float r, float y) { return {r * std::sin(a), y, r * std::cos(a)}; }
float grain(float a) {
    const float f = std::sin(a * 71.17f + 3.83f) * 761.141f;
    return f - std::floor(f);
}
uint32_t stain(uint32_t a, uint32_t b, float t) {
    t = sat(t);
    const auto c = [&](int k) { return uint32_t(float((a >> k) & 255) * (1 - t) + float((b >> k) & 255) * t + .5f) << k; };
    return c(0) | c(8) | c(16);
}
// The poles are single vertices. Normals follow the ellipsoid even for a hammered nail head.
void oval(Mesh& m, V3 mid, V3 r, int n, int h) {
    const uint32_t base = m.vertex(mid - V3{0,r.y,0}, {0,-1,0});
    for (int j = 1; j < h; ++j) {
        const float a = pi * (float(j) / float(h) - .5f);
        for (int k = 0; k < n; ++k) {
            const V3 d = radial(tau * float(k) / float(n), std::cos(a), std::sin(a));
            m.vertex(mid + V3{r.x*d.x,r.y*d.y,r.z*d.z}, {d.x/r.x,d.y/r.y,d.z/r.z});
        }
    }
    const uint32_t tip = m.vertex(mid + V3{0,r.y,0}, {0,1,0});
    for (int k = 0; k < n; ++k) {
        uint32_t a = base + 1 + k, b = base + 1 + (k + 1) % n;
        m.tri(base, b, a);
        for (int j = 2; j < h; ++j) { m.face(a,b,b+n,a+n); a += n; b += n; }
        m.tri(a,b,tip);
    }
}
void screw(Mesh& m, Mat at, float r, float angle) {
    m.put(at * ry(angle) * scale(r)).with(brass).lathe({{1,-.3f},{1,0},{.84f,.21f},{0,.24f}},10);
    m.with(shadow).box({-.83f,.207f,-.112f},{.83f,.25f,.112f});
}
// Each trip through the room starts a new story. Count an absence just once.
struct Absence {
    int visit = -1, turns = 0;
    float last = -1;
    bool changed = false, looked = false;
    bool begin(const Look& l) {
        const bool fresh = visit != l.visits || l.time < last;
        if (fresh) { visit = l.visits; turns = 0; changed = looked = false; }
        last = l.time;
        if (l.seen) { changed = false; looked = true; }
        return fresh;
    }
    bool passed(const Look& l, float wait) {
        if (changed || l.seen || l.unseen < wait) return false;
        ++turns;
        changed = true;
        return true;
    }
};

#include "museum_a_carving.inl"
#include "museum_a_mask.inl"
#include "museum_a_diver.inl"
#include "museum_a_clock.inl"
#include "museum_a_compass.inl"
}

const Thing things_a[6] = {
    {"helmet", 248, 222, 238, 8, helmet_make, helmet_pose, nullptr},
    {"orrery", 296, 296, 184, 11, orrery_make, orrery_pose, clock_paint},
    {"hand", 166, 166, 108, 2, hand_make, hand_pose, nullptr},
    {"clay", 392, 82, 94, 2, clay_make, clay_pose, nullptr},
    {"mask", 182, 162, 272, 16, mask_make, mask_pose, nullptr},
    {"compass", 90, 136, 116, 3, compass_make, compass_pose, compass_paint},
};
}  }  // namespace trmod::museum
