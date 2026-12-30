// See year_models.h.
#include "year_models.h"

namespace trmod { namespace yearmodel {
using namespace kit;
namespace {
constexpr float kPi = 3.14159265f;
constexpr Kind FIRE = GRILLE, SMOKE_ = Kind(14);               // year_gl.cpp
V3 v(float x, float y, float z) { return {x, y, z}; }
float dice(uint32_t& s) { s = s * 1664525u + 1013904223u; return float(s >> 8 & 0xFFFF) / 65535.f; }
uint32_t shade(uint32_t c, float k) {
    const auto b = [&](int s) { return uint32_t((std::min)(255.f, float(c >> s & 255) * k)) << s; };
    return b(16) | b(8) | b(0);
}

Mesh sheet() { Mesh m; m.with({0xFFFFFF, .85f, 0, PAPER}).sheet(-.5f, -.5f, .5f, .5f, 0); return m; }
Mesh two() {
    Mesh m;
    m.with({0xFFFFFF, .7f, 0, PRINT}).sheet(-.5f, -.5f, .5f, .5f, .02f);
    m.put(ry(kPi)).sheet(-.5f, -.5f, .5f, .5f, .02f).put(Mat());
    m.with({0x8A7A60, .8f, 0, PLAIN}).box(v(-.5f, -.5f, -.018f), v(.5f, .5f, .018f));
    return m;
}
Mesh box() { Mesh m; m.with({0xFFFFFF, .75f, 0, PLAIN}).box(v(-.5f, -.5f, -.5f), v(.5f, .5f, .5f)); return m; }
Mesh ball() {
    Mesh m;
    m.with({0xFFFFFF, .5f, 0, PLAIN}).lathe({{0, -1}, {.38f, -.92f}, {.71f, -.71f}, {.92f, -.38f}, {1, 0}, {.92f, .38f}, {.71f, .71f}, {.38f, .92f}, {0, 1}}, 14);
    return m;
}
Mesh rod() { Mesh m; m.with({0xFFFFFF, .6f, 0, PLAIN}).put(rz(-kPi / 2)).lathe({{1, 0}, {1, 1}}, 7); return m; }
Mesh cloth(int nx, int ny, float x0, float x1) {
    Mesh m;
    m.with({0xFFFFFF, .95f, 0, CLOTH});
    for (int j = 0; j <= ny; ++j) for (int i = 0; i <= nx; ++i) {
        const float u = float(i) / float(nx), w = float(j) / float(ny);
        m.vertex(v(x0 + (x1 - x0) * u, -w, 0), v(0, 0, 1), u, w);
    }
    for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) { const uint32_t q = uint32_t(j * (nx + 1) + i); m.face(q + uint32_t(nx) + 1, q + uint32_t(nx) + 2, q + 1, q); }
    return m;
}
Mesh pennant() {
    Mesh m;
    m.with({0xFFFFFF, .95f, 0, CLOTH});
    m.vertex(v(-.5f, 0, 0), v(0, 0, 1), 0, 0); m.vertex(v(.5f, 0, 0), v(0, 0, 1), 1, 0); m.vertex(v(0, -1, 0), v(0, 0, 1), .5f, 1);
    m.tri(0, 2, 1);
    return m;
}
Mesh bulb() {
    Mesh m;
    m.with({0xFFFFFF, .2f, 0, LAMP}).lathe({{0, -34}, {9, -31}, {14, -23}, {14, -15}, {8, -4}, {6, 0}}, 8);
    m.with({0x202224, .5f, 0, PLAIN}).lathe({{7, -4}, {8, 0}, {8, 12}, {0, 14}}, 8);
    return m;
}
Mesh decal(Kind k) { Mesh m; m.with({0xFFFFFF, .9f, 0, k}).quad(v(-.5f, 0, .5f), v(.5f, 0, .5f), v(.5f, 0, -.5f), v(-.5f, 0, -.5f)); return m; }
Mesh a_board() {
    Mesh m;
    for (int s : {0, 1}) {
        m.put(ry(kPi * float(s)) * move(v(0, 0, 130)) * rx(-.135f));
        m.with({0xFFFFFF, .7f, 0, PRINT}).sheet(-135, 60, 135, 440, 5);
        m.with({0x5A4632, .7f, 0, PLAIN});
        m.box(v(-150, 0, -8), v(-134, 452, 8)).box(v(134, 0, -8), v(150, 452, 8)).box(v(-134, 440, -8), v(134, 454, 8)).box(v(-134, 48, -8), v(134, 62, 8));
        m.box(v(-134, 60, -4), v(134, 440, 2));
    }
    return m;
}
Mesh stake() {
    Mesh m;
    m.with({0xFFFFFF, .7f, 0, PRINT}).sheet(-125, 400, 125, 740, 12);
    m.put(ry(kPi)).sheet(-125, 400, 125, 740, 12).put(Mat());
    m.with({0xB08A5A, .9f, 0, PLAIN}).box(v(-14, -40, -11), v(14, 720, 11));
    m.with({0xD8D0BC, .9f, 0, PLAIN}).box(v(-126, 399, -11.5f), v(126, 741, 11.5f));
    return m;
}
Mesh cone() {
    Mesh m;
    m.with({0xD8481C, .5f, 0, PLAIN}).box(v(-75, 0, -75), v(75, 14, 75));
    m.lathe({{52, 14}, {38, 92}}, 14); m.lathe({{26, 160}, {10, 236}, {0, 240}}, 14);
    m.with({0xE8E8E2, .4f, 0, PLAIN}).lathe({{38, 92}, {26, 160}}, 14);
    return m;
}
Mesh barrier() {
    Mesh m;
    m.with({0xA8ACAE, .35f, .8f, PLAIN});
    m.tube({v(-490, 0, 0), v(-490, 470, 0), v(490, 470, 0), v(490, 0, 0)}, 9, 6);
    m.tube({v(-490, 110, 0), v(490, 110, 0)}, 7, 6);
    for (int i = 1; i < 14; ++i) m.tube({v(-490 + 70.f * float(i), 110, 0), v(-490 + 70.f * float(i), 470, 0)}, 4, 5);
    for (int s : {-1, 1}) m.tube({v(float(s) * 380, 8, -130), v(float(s) * 380, 60, 0), v(float(s) * 380, 8, 130)}, 8, 5);
    return m;
}
Mesh trestle() {
    Mesh m;
    m.with({0xFFFFFF, .9f, 0, PLAIN}).round(v(-400, 312, -150), v(400, 326, 150), 5, 1);
    m.with({0xF0F0F0, .95f, 0, CLOTH}).box(v(-404, 120, 148), v(404, 324, 152)).box(v(-404, 200, -152), v(404, 324, -148));
    m.box(v(-404, 150, -152), v(-400, 324, 152)).box(v(400, 150, -152), v(404, 324, 152));
    m.with({0x7A5C3A, .8f, 0, PLAIN});
    for (int s : {-1, 1}) for (int t : {-1, 1}) m.tube({v(float(s) * 340, 0, float(t) * 130), v(float(s) * 330, 312, float(t) * 30)}, 9, 5);
    return m;
}
Mesh chair() {
    Mesh m;
    m.with({0xFFFFFF, .5f, 0, PLAIN}).round(v(-92, 186, -80), v(92, 200, 92), 6, 1).round(v(-92, 290, -100), v(92, 390, -88), 6, 1);
    m.with({0x4A4C4E, .4f, .7f, PLAIN});
    for (int s : {-1, 1}) {
        m.tube({v(float(s) * 92, 0, 90), v(float(s) * 92, 190, 80)}, 6, 5);
        m.tube({v(float(s) * 92, 0, -110), v(float(s) * 92, 190, -84), v(float(s) * 92, 388, -100)}, 6, 5);
    }
    return m;
}
Mesh deckchair() {
    Mesh m;
    m.with({0xB88A52, .7f, 0, PLAIN});
    for (int s : {-1, 1}) {
        const float x = float(s) * 118;
        m.tube({v(x, 0, 210), v(x, 390, -190)}, 9, 5); m.tube({v(x * .92f, 0, -170), v(x * .92f, 170, 200)}, 9, 5); m.tube({v(x, 190, 14), v(x * .95f, 6, -260)}, 8, 5);
    }
    m.tube({v(-118, 390, -190), v(118, 390, -190)}, 9, 5); m.tube({v(-110, 170, 200), v(110, 170, 200)}, 9, 5);
    m.with({0xFFFFFF, .95f, 0, CLOTH});
    const int n = 10;
    const auto at = [](float t) { return V3{0, 388 + (168 - 388) * t - 150 * std::sin(t * kPi), -188 + (200 + 188) * t + 10 * std::sin(t * kPi)}; };
    for (int i = 0; i < n; ++i) {
        const V3 a = at(float(i) / n), b = at(float(i + 1) / n);
        m.quad(v(-104, b.y, b.z), v(104, b.y, b.z), v(104, a.y, a.z), v(-104, a.y, a.z), 0, float(i) / n, 1, float(i + 1) / n);
    }
    return m;
}
Mesh windbreak() {
    Mesh m;
    const auto z = [](int i) { return i % 2 ? 60.f : -20.f; };
    const auto x = [](int i) { return -600 + 400.f * float(i); };
    m.with({0xC09A68, .8f, 0, PLAIN});
    for (int i = 0; i < 4; ++i) m.tube({v(x(i), -30, z(i)), v(x(i), 480, z(i))}, 9, 5);
    m.with({0xFFFFFF, .95f, 0, CLOTH});
    for (int i = 0; i < 3; ++i) m.quad(v(x(i), 40, z(i)), v(x(i + 1), 40, z(i + 1)), v(x(i + 1), 460, z(i + 1)), v(x(i), 460, z(i)), float(i) / 3, 0, float(i + 1) / 3, 1);
    return m;
}
Mesh bath() {
    Mesh m;
    m.with({0xEDEBE2, .18f, 0, PLAIN});
    // Rings of a rounded box: the outside up, over the rim, the inside down.
    static const float r[7][3] = {{.55f, 60, 0}, {.86f, 100, 0}, {1, 230, 0}, {1.05f, 250, 0}, {.99f, 252, 0}, {.93f, 236, 1}, {.90f, 214, 1}};
    const auto pow_ = [](float q) { return (q < 0 ? -1.f : 1.f) * std::pow(std::fabs(q), .55f); };
    uint32_t last = 0;
    const int n = 28;
    for (int k = 0; k < 7; ++k) {
        const uint32_t b = uint32_t(m.v.size());
        for (int i = 0; i <= n; ++i) {
            const float a = 2 * kPi * float(i) / n, c = std::cos(a), s = std::sin(a);
            m.vertex(v(pow_(c) * 330 * r[k][0], r[k][1], pow_(s) * 150 * r[k][0]), v(r[k][2] > 0 ? -c : c, k == 4 ? 3.f : k < 2 ? -.6f : .15f, r[k][2] > 0 ? -s : s));
        }
        if (k) for (int i = 0; i < n; ++i) m.face(last + uint32_t(i) + 1, last + uint32_t(i), b + uint32_t(i), b + uint32_t(i) + 1);
        last = b;
    }
    m.with({0xE8B62C, .25f, 0, PLAIN});                            // what it is full of: custard
    const uint32_t c = m.vertex(v(0, 212, 0), v(0, 1, 0));
    for (int i = 0; i <= n; ++i) {
        const float a = 2 * kPi * float(i) / n;
        m.vertex(v(pow_(std::cos(a)) * 300, 210, pow_(std::sin(a)) * 136), v(0, 1, 0));
        if (i) m.tri(c, c + uint32_t(i), c + uint32_t(i) + 1);
    }
    m.with({0x3A3A3C, .4f, .6f, PLAIN});
    for (int s : {-1, 1}) for (int t : {-1, 1}) m.put(move(v(float(s) * 210, 0, float(t) * 90))).lathe({{0, 0}, {24, 0}, {16, 30}, {26, 76}}, 8);
    m.put(Mat()).with({0xC8CCCE, .15f, .9f, PLAIN});
    for (int s : {-1, 1}) m.tube({v(-318, 250, float(s) * 36), v(-318, 292, float(s) * 36), v(-270, 292, float(s) * 36), v(-262, 270, float(s) * 36)}, 9, 7);
    return m;
}
Mesh duck() {
    Mesh m;
    m.with({0xF2C21A, .4f, 0, PLAIN});
    m.put(scale(1, .8f, 1.25f)).lathe({{0, -26}, {22, -22}, {34, -6}, {32, 10}, {18, 22}, {0, 24}}, 12);
    m.put(move(v(0, 34, 22))).lathe({{0, -20}, {14, -15}, {20, 0}, {14, 15}, {0, 20}}, 10);
    m.put(move(v(0, 12, -44)) * rx(-.7f)).lathe({{12, -6}, {10, 10}, {0, 26}}, 8);
    m.put(move(v(0, 32, 40)) * rx(1.4f)).with({0xE07818, .5f, 0, PLAIN}).lathe({{9, 0}, {7, 12}, {0, 16}}, 8);
    m.with({0x141414, .2f, 0, PLAIN});
    for (int s : {-1, 1}) m.put(move(v(float(s) * 13, 40, 35)) * scale(3.6f)).lathe({{0, -1}, {.8f, -.5f}, {1, 0}, {.8f, .5f}, {0, 1}}, 6);
    return m;
}
Mesh heap(uint32_t rgb, float r, float h, uint32_t seed) {
    Mesh m;
    m.with({rgb, .95f, 0, PLAIN, .8f});
    const int n = 18;
    uint32_t last = 0;
    for (int k = 0; k < 5; ++k) {
        const uint32_t b = uint32_t(m.v.size());
        const float t = float(k) / 4;
        for (int i = 0; i <= n; ++i) {
            uint32_t s = seed + uint32_t(i % n) * 7919u + uint32_t(k) * 104729u;
            dice(s);
            const float a = 2 * kPi * float(i) / n, q = r * (1 - t) * (.82f + .36f * dice(s)), y = h * std::sin(t * kPi / 2) * (.85f + .3f * dice(s));
            m.vertex(v(std::cos(a) * q, k ? y : -6, std::sin(a) * q), v(std::cos(a) * .7f + dice(s) - .5f, .8f, std::sin(a) * .7f + dice(s) - .5f), float(i) / n, t);
        }
        if (k) for (int i = 0; i < n; ++i) m.face(last + uint32_t(i) + 1, last + uint32_t(i), b + uint32_t(i), b + uint32_t(i) + 1);
        last = b;
    }
    return m;
}
Mesh leaves() {
    Mesh m = heap(0x9A5A22, 300, 110, 5);
    uint32_t s = 77;
    for (int i = 0; i < 90; ++i) {                                 // loose ones on top and round about
        const float a = 2 * kPi * dice(s), q = 420 * std::sqrt(dice(s)), y = q < 280 ? 116 * std::cos(q / 280 * 1.45f) + 5 : 4;
        static const uint32_t c[] = {0xB8741E, 0x8A4A1A, 0xC8942A, 0x6E3A18, 0xA85A20};
        m.with({c[i % 5], .9f, 0, PLAIN}).put(move(v(std::cos(a) * q, y, std::sin(a) * q)) * ry(a * 5) * rx(-1.4f + .5f * dice(s)));
        m.sheet(-15, -11, 15, 11, 0);
    }
    return m;
}
Mesh wreath(uint32_t a, uint32_t b, float r) {
    Mesh m;
    uint32_t s = 9;
    for (int i = 0; i < 46; ++i) {
        const float t = 2 * kPi * float(i) / 46, w = (dice(s) - .5f) * r * .26f;
        m.with({i % 5 == 0 ? b : a, .8f, 0, PLAIN}).put(move(v(std::cos(t) * (r + w), std::sin(t) * (r + w), 6 + 10 * dice(s))) * scale(r * .15f));
        m.lathe({{0, -1}, {.8f, -.5f}, {1, .1f}, {.6f, .7f}, {0, .8f}}, 6);
    }
    return m;
}
void flower(Mesh& m, V3 at, float size) { m.put(move(at) * scale(size)).lathe({{0, -10}, {13, 0}, {18, 11}, {9, 14}, {0, 8}}, 7); }
Mesh bucket() {
    Mesh m;
    m.with({0x7C8488, .4f, .6f, PLAIN}).lathe({{0, 4}, {58, 4}, {78, 170}, {74, 170}, {70, 150}, {0, 150}}, 16);
    uint32_t s = 5;
    for (int i = 0; i < 26; ++i) {
        const float a = float(i) * 2.4f, q = 14 + 72 * std::sqrt(float(i) / 26), h = 250 + 60 * (1 - q / 90) + 30 * dice(s);
        m.with({0x3E6A32, .8f, 0, PLAIN}).put(Mat()).tube({v(std::cos(a) * q * .4f, 150, std::sin(a) * q * .4f), v(std::cos(a) * q, h, std::sin(a) * q)}, 2.4f, 4);
        m.with({0xFFFFFF, .7f, 0, PLAIN});
        flower(m, v(std::cos(a) * q, h, std::sin(a) * q), .9f + .3f * dice(s));
    }
    return m;
}
Mesh bunch() {
    Mesh m;
    m.with({0xF2EEE2, .7f, 0, PLAIN}).lathe({{0, 0}, {16, 4}, {20, 60}, {62, 190}}, 9);
    uint32_t s = 21;
    for (int i = 0; i < 15; ++i) {
        const float a = float(i) * 2.4f, q = 52 * std::sqrt(float(i) / 15);
        m.with({i % 4 == 3 ? 0x4C7A3Au : 0xFFFFFFu, .7f, 0, PLAIN});
        flower(m, v(std::cos(a) * q, 196 + 24 * dice(s), std::sin(a) * q), 1 + .4f * dice(s));
    }
    return m;
}
// Boughs in dense overlapping rings: thick drooping pine fronds from trunk to tip.
Mesh fir(float h, float r, int rings, uint32_t seed) {
    Mesh m;
    m.with({0x4A3626, .9f, 0, PLAIN}).lathe({{h * .024f, 0}, {h * .020f, h * .14f}, {3, h}}, 8);
    uint32_t s = seed;
    const int tiers = (rings * 3) / 2;
    for (int k = 0; k < tiers; ++k) {
        const float t = float(k) / float(tiers), y = h * (.07f + .91f * t), q = r * std::pow(1 - t, .80f) + h * .018f;
        const int n = (std::max)(8, int(34 * (1 - t) + 7));
        for (int i = 0; i < n; ++i) {
            const float a = 2 * kPi * (float(i) + .5f * float(k % 2) + .28f * dice(s)) / float(n), l = q * (.88f + .22f * dice(s)), w = l * .38f + h * .012f;
            const float drop = l * (.30f + .12f * dice(s));
            m.with({shade(0x183E22, .78f + .44f * dice(s)), .9f, 0, PLAIN, .42f + .52f * t}).put(move(v(0, y, 0)) * ry(a));
            const V3 o = v(0, h * .035f, 0), tip = v(l, -drop, 0), side = v(0, -h * .016f, w), mid = v(l * .52f, -drop * .38f, 0);
            m.quad(o, mid + side, tip, mid - side);
            m.quad(o, mid - side, tip, mid + side);
        }
    }
    return m;
}
constexpr std::array<float, 2> kGlobe[5] = {{0, -1}, {.8f, -.6f}, {1, 0}, {.8f, .6f}, {0, 1}};
void globe(Mesh& m, V3 at, float r, int n = 6) { m.put(move(at) * scale(r)).lathe({kGlobe[0], kGlobe[1], kGlobe[2], kGlobe[3], kGlobe[4]}, n); }
Mesh star(bool bell) {
    Mesh m;
    std::vector<V3> p;
    if (bell) {
        for (int i = 0; i <= 24; ++i) { const float t = -1 + 2 * float(i) / 24; p.push_back(v(t * (150 + 190 * std::pow(std::fabs(t), 3.f)), 330 * (1 - std::pow(std::fabs(t), 2.6f)), 0)); }
        for (int i = 1; i <= 10; ++i) p.push_back(v(340 - 68.f * float(i), -20 * std::sin(float(i) / 10 * kPi), 0));
    } else for (int i = 0; i <= 10; ++i) { const float a = kPi / 2 + kPi * float(i) / 5, q = i % 2 ? 150.f : 370.f; p.push_back(v(std::cos(a) * q, std::sin(a) * q + 100, 0)); }
    m.with({0x3A3E40, .5f, .5f, PLAIN}).tube(p, 5, 4);
    float run = 0;
    for (size_t i = 0; i + 1 < p.size(); ++i) {
        const float l = length(p[i + 1] - p[i]);
        for (; run < l; run += 46) { m.with({0xFFFFFF, .2f, 0, LAMP}); globe(m, lerp(p[i], p[i + 1], run / l) + v(0, 0, 9), 13); }
        run -= l;
    }
    return m;
}
Mesh lantern() {
    Mesh m;
    m.with({0xFFFFFF, .9f, 0, LAMP}).put(move(v(0, 700, 60)));
    m.lathe({{30, -90}, {74, -60}, {86, 0}, {74, 60}, {30, 90}}, 8, true);
    m.with({0x4A3420, .8f, 0, PLAIN}).lathe({{0, 88}, {34, 88}, {34, 96}, {0, 100}}, 8);
    m.put(Mat()).tube({v(0, 380, -160), v(0, 800, 60)}, 6, 5);
    return m;
}
Mesh guy() {
    Mesh m;
    m.with({0x5A6A5A, .8f, 0, PLAIN}).put(move(v(0, 150, 0)) * rx(-.5f)).round(v(-130, -40, -170), v(130, 40, 190), 30, 2);       // the barrow
    m.with({0x2E3032, .7f, 0, PLAIN}).put(move(v(0, 70, 230)) * rz(kPi / 2)).lathe({{0, -14}, {66, -14}, {70, 0}, {66, 14}, {0, 14}}, 16);
    m.put(Mat()).with({0x7A5C3A, .8f, 0, PLAIN});
    for (int s : {-1, 1}) { m.tube({v(float(s) * 100, 40, -140), v(float(s) * 110, 170, -100)}, 8, 5); m.tube({v(float(s) * 120, 210, 160), v(float(s) * 130, 250, -330)}, 10, 5); }
    m.with({0x3A4658, .95f, 0, PLAIN}).put(move(v(0, 310, -30)) * rx(-.35f)).round(v(-95, -110, -62), v(95, 130, 62), 48, 3);     // a jacket full of newspaper
    m.with({0x4A4038, .95f, 0, PLAIN});
    for (int s : {-1, 1}) {
        m.put(move(v(float(s) * 60, 230, 70)) * rx(.2f)).round(v(-38, -34, -40), v(38, 34, 190), 30, 2);
        m.put(move(v(float(s) * 125, 320, 10)) * rz(float(s) * .5f) * rx(.8f)).round(v(-30, -120, -30), v(30, 100, 30), 26, 2);
    }
    m.with({0xD8B890, .8f, 0, PLAIN}).put(move(v(0, 486, -70))).round(v(-58, -70, -54), v(58, 66, 54), 46, 3);
    m.with({0x1E1A18, .8f, 0, PLAIN}).put(move(v(0, 540, -72))).lathe({{0, -8}, {112, -8}, {112, 0}, {60, 8}, {54, 70}, {0, 74}}, 18);
    m.put(move(v(0, 486, -14)));
    for (int s : {-1, 1}) { m.box(v(float(s) * 24 - 12, 8, 0), v(float(s) * 24 + 12, 18, 6)); m.tube({v(0, -18, 5), v(float(s) * 34, -10, 3)}, 6, 5); }
    m.tube({v(0, -26, 4), v(0, -62, 8)}, 7, 5);
    return m;
}
Mesh pyre() {
    Mesh m;
    uint32_t s = 3;
    static const uint32_t c[] = {0x6A5238, 0x4E3C2A, 0x7A6248, 0x5A4634};
    for (int i = 0; i < 110; ++i) {
        const float a = 2 * kPi * dice(s), q = 900 * (.55f + .45f * dice(s)), h = 1500 + 700 * dice(s);
        m.with({shade(c[i % 4], .7f + .5f * dice(s)), .95f, 0, PLAIN, .75f});
        m.tube({v(std::cos(a) * q, 0, std::sin(a) * q), v(std::cos(a) * q * .3f + 80 * (dice(s) - .5f), h * .62f, std::sin(a) * q * .3f), v(-std::cos(a) * q * .12f, h, -std::sin(a) * q * .12f)}, 14 + 22 * dice(s), 5);
    }
    for (int i = 0; i < 14; ++i) {                                 // pallets, a door, somebody's wardrobe
        const float a = float(i) * 2.4f, q = 640 - 26.f * float(i);
        m.with({i % 5 ? 0x9A7A50u : 0x7C8A84u, .9f, 0, PLAIN}).put(move(v(std::cos(a) * q, 120 + 70.f * float(i), std::sin(a) * q)) * ry(-a + kPi / 2) * rx(-1.0f));
        for (int k = 0; k < 6; ++k) m.box(v(-250, -200 + 76.f * float(k), -8), v(250, -150 + 76.f * float(k), 8));
        for (int k : {-1, 0, 1}) m.box(v(float(k) * 220 - 20, -200, -44), v(float(k) * 220 + 20, 230, -8));
    }
    return m;
}
Mesh flame() {
    Mesh m;
    m.with({0xFFFFFF, 1, 0, FIRE});
    for (int i = 0; i < 3; ++i) m.put(ry(kPi * float(i) / 3)).quad(v(-.5f, 0, 0), v(.5f, 0, 0), v(.5f, 1, 0), v(-.5f, 1, 0));
    return m;
}
Mesh smoke() { Mesh m; m.with({0xFFFFFF, 1, 0, SMOKE_}).sheet(-.5f, -.5f, .5f, .5f, 0); return m; }
Mesh telescope() {
    Mesh m;
    m.with({0x6A4A2C, .5f, 0, PLAIN});
    for (int i = 0; i < 3; ++i) { const float a = 2 * kPi * float(i) / 3 + .5f; m.tube({v(std::cos(a) * 230, 0, std::sin(a) * 230), v(0, 540, 0)}, 11, 6); }
    m.with({0x2A2C30, .4f, .5f, PLAIN}).lathe({{0, 530}, {30, 530}, {30, 580}, {0, 590}}, 12);
    m.with({0xEDEAE0, .25f, 0, PLAIN}).put(move(v(0, 620, 0)) * rx(kPi / 2 - .5f));
    m.lathe({{0, -300}, {22, -300}, {24, -210}, {44, -200}, {46, 330}, {54, 336}, {54, 400}, {48, 400}, {46, 380}, {0, 380}}, 20);
    m.with({0x18191C, .3f, 0, PLAIN}).lathe({{0, -340}, {14, -340}, {15, -298}, {0, -298}}, 12);
    return m;
}
Mesh handbell() {
    Mesh m;
    m.with({0xC89A3C, .22f, .85f, PLAIN}).lathe({{58, 0}, {66, 2}, {64, 12}, {50, 34}, {42, 66}, {37, 92}, {24, 108}, {0, 112}}, 28);
    m.with({0x3A2616, .5f, 0, PLAIN}).lathe({{0, 108}, {13, 110}, {11, 124}, {17, 160}, {18, 196}, {13, 226}, {0, 232}}, 16);
    m.with({0x6A6258, .4f, .6f, PLAIN}).lathe({{0, -16}, {11, -12}, {12, 0}, {5, 10}, {4, 60}, {0, 60}}, 12);
    return m;
}
Mesh eyepiece() {
    Mesh m;
    m.with({0x000000, 1, 0, PLAIN});
    for (int i = 0; i < 96; ++i) {
        const float a = 2 * kPi * float(i) / 96, b = 2 * kPi * float(i + 1) / 96;
        const V3 p = v(std::cos(a), std::sin(a), 0), q = v(std::cos(b), std::sin(b), 0);
        m.quad(p, q, q * 9.f, p * 9.f);
    }
    return m;
}
Mesh binocular() {
    Mesh m;
    m.with({0x3E5A66, .35f, .3f, PLAIN}).lathe({{0, 0}, {120, 0}, {116, 26}, {48, 60}, {40, 480}, {58, 520}, {0, 524}}, 20);
    m.put(move(v(0, 600, 0))).round(v(-130, -80, -110), v(130, 90, 130), 44, 3);
    m.with({0x1C1E20, .3f, 0, PLAIN});
    for (int s : {-1, 1}) {
        m.put(move(v(float(s) * 56, 610, 128)) * rx(kPi / 2)).lathe({{0, 0}, {44, 0}, {46, 46}, {38, 48}, {36, 30}, {0, 28}}, 16);
        m.put(move(v(float(s) * 34, 606, -108)) * rx(-kPi / 2)).lathe({{0, 0}, {24, 0}, {28, 36}, {20, 38}, {0, 30}}, 12);
    }
    m.with({0xD8C060, .3f, .6f, PLAIN}).put(Mat()).box(v(-26, 540, -116), v(26, 590, -108));
    return m;
}
Mesh booth() {                                                     // open to +z, its canvas in stripes
    Mesh m;
    const float w = 640, d = 420, h = 1040;
    m.with({0x5A5048, .7f, 0, PLAIN});
    for (int s : {-1, 1}) for (int t : {-1, 1}) m.tube({v(float(s) * w, 0, float(t) * d), v(float(s) * w, h, float(t) * d)}, 14, 6);
    const int n = 12;
    for (int i = 0; i < n; ++i) {
        const float a = -w + 2 * w * float(i) / n, b = -w + 2 * w * float(i + 1) / n, low = h - 110 - (i % 2 ? 0.f : 34.f);
        m.with({i % 2 ? 0xF2EDE0u : 0xB0463Cu, .95f, 0, CLOTH});
        m.quad(v(a, h, d + 120), v(b, h, d + 120), v(b, h + 330, 0), v(a, h + 330, 0)); m.quad(v(a, h + 330, 0), v(b, h + 330, 0), v(b, h, -d - 20), v(a, h, -d - 20));
        m.quad(v(a, low, d + 124), v(b, low, d + 124), v(b, h, d + 120), v(a, h, d + 120));
        m.quad(v(a, 0, -d), v(b, 0, -d), v(b, h, -d), v(a, h, -d));
        m.quad(v(a, 0, d), v(b, 0, d), v(b, 380, d), v(a, 380, d));
    }
    for (int s : {-1, 1}) {
        const float x = float(s) * w;
        m.with({0xB0463C, .95f, 0, CLOTH}).quad(v(x, 0, d), v(x, 0, -d), v(x, h, -d), v(x, h, d));
        m.quad(v(x, h, d + 120), v(x, h, -d - 20), v(x, h + 330, 0), v(x, h + 330, 0));
    }
    m.with({0x8A6A44, .6f, 0, PLAIN}).box(v(-w - 10, 380, d - 60), v(w + 10, 400, d + 50));
    for (int k = 0; k < 2; ++k) m.box(v(-w + 20, 560 + 220.f * float(k), -d + 10), v(w - 20, 574 + 220.f * float(k), -d + 130));
    return m;
}
V3 round_(float a, float q, float y) { return v(std::cos(a) * q, y, std::sin(a) * q); }
Mesh ride_post() {
    Mesh m;
    m.with({0xB03A30, .4f, 0, PLAIN}).lathe({{0, 0}, {820, 0}, {820, 90}, {640, 96}, {300, 150}, {210, 160}, {200, 2700}, {0, 2700}}, 24, true);
    m.with({0xF0E6CC, .5f, 0, PLAIN});
    for (int i = 0; i < 12; ++i) m.put(ry(2 * kPi * float(i) / 12)).box(v(-22, 160, 196), v(22, 2650, 214));
    m.put(Mat()).with({0x9AA0A2, .3f, .8f, PLAIN});
    for (int i = 0; i < 20; ++i) {
        const float a = 2 * kPi * float(i) / 20, b = 2 * kPi * float(i + 1) / 20;
        m.tube({round_(a, 2300, 0), round_(a, 2300, 430)}, 10, 5);
        if (i != 4) m.tube({round_(a, 2300, 430), round_(b, 2300, 430)}, 9, 5);
    }
    return m;
}
Mesh ride_top() {
    Mesh m;
    const int n = 16;
    for (int i = 0; i < n; ++i) {
        const float a = 2 * kPi * float(i) / n, b = 2 * kPi * float(i + 1) / n;
        m.put(Mat()).with({i % 2 ? 0xF2EDE0u : 0xB0463Cu, .9f, 0, CLOTH}).quad(round_(b, 1500, 2700), round_(a, 1500, 2700), round_(a, 120, 3300), round_(b, 120, 3300));
        m.with({i % 2 ? 0x2E6A72u : 0xE8D49Au, .5f, 0, PLAIN}).quad(round_(b, 1510, 2520), round_(a, 1510, 2520), round_(a, 1500, 2700), round_(b, 1500, 2700));
        for (int k = 0; k < 3; ++k) { m.with({0xFFFFFF, .2f, 0, LAMP}); globe(m, round_(a + (b - a) * (float(k) + .5f) / 3, 1524, 2610), 20); }
        m.put(Mat()).with({0x6A6258, .6f, 0, PLAIN}).tube({round_(a, 60, 2600), round_(a, 1500, 2560)}, 16, 5);
    }
    m.with({0xD8A83A, .3f, .6f, PLAIN});
    globe(m, v(0, 3380, 0), 90, 12);
    return m;
}
Mesh ride_seat() {                                                 // hangs from its middle, 1.9 m of chain; it flies along +x
    Mesh m;
    m.with({0x8A9092, .3f, .8f, PLAIN});
    for (int s : {-1, 1}) for (int t : {-1, 1}) m.tube({v(float(t) * 20, 0, 0), v(float(t) * 80, -1560, float(s) * 100)}, 4, 4);
    m.with({0xFFFFFF, .5f, 0, PLAIN}).round(v(-95, -1590, -105), v(95, -1570, 105), 8, 1).round(v(-100, -1570, -105), v(-84, -1390, 105), 8, 1);
    return m;
}
Mesh maypole() {
    Mesh m;
    m.with({0xF0EADC, .6f, 0, PLAIN}).lathe({{0, 0}, {40, 0}, {34, 2500}, {0, 2520}}, 12);
    m.add(wreath(0x3E6A32, 0xD8607A, 190), move(v(0, 2430, 0)) * rx(kPi / 2));
    m.with({0xD8A83A, .3f, .5f, PLAIN});
    globe(m, v(0, 2570, 0), 56, 10);
    return m;
}
Mesh sheaf() {
    Mesh m;
    uint32_t s = 31;
    for (int i = 0; i < 46; ++i) {
        const float a = float(i) * 2.4f, q = std::sqrt(float(i) / 46);
        m.with({i % 3 ? 0xC8A24Cu : 0xA88438u, .9f, 0, PLAIN}).tube({round_(a, q * 90, 0), round_(a, q * 30, 200), round_(a, q * 110, 400 + 50 * dice(s))}, 6, 4);
    }
    m.with({0x8A3A2A, .8f, 0, PLAIN}).lathe({{38, 180}, {40, 200}, {38, 220}}, 12);
    return m;
}
Mesh castle() {
    Mesh m = heap(0xC4A672, 260, 60, 8);
    const Paint sand{0xC8AA78, 1, 0, PLAIN, .95f};
    m.with(sand).put(move(v(0, 40, 0))).box(v(-130, 0, -130), v(130, 90, 130));
    for (int x : {-1, 1}) for (int z : {-1, 1}) {
        m.put(move(v(float(x) * 130, 40, float(z) * 130))).lathe({{52, 0}, {40, 130}, {46, 132}, {46, 146}, {0, 146}}, 12);
        m.lathe({{30, 146}, {0, 190}}, 10);
    }
    m.put(move(v(0, 130, 0))).lathe({{70, 0}, {54, 110}, {62, 112}, {62, 130}, {0, 130}}, 14);
    m.put(Mat());
    for (int i = -2; i <= 2; ++i) for (int s : {-1, 1}) m.box(v(float(i) * 44 - 13, 130, float(s) * 124 - 9), v(float(i) * 44 + 13, 154, float(s) * 124 + 9));
    m.with({0x8A6A44, .9f, 0, PLAIN}).tube({v(0, 260, 0), v(0, 400, 0)}, 4, 4);
    m.with({0xD8402C, .9f, 0, CLOTH}).quad(v(0, 330, 0), v(90, 350, 0), v(90, 390, 0), v(0, 400, 0));
    return m;
}
Mesh tag() {                                                       // hangs from its string's knot
    Mesh m;
    m.with({0x8A7A5A, .9f, 0, PLAIN}).tube({v(-6, 0, 0), v(-3, -20, 1), v(0, -38, 1)}, 1.1f, 4).tube({v(6, 0, 0), v(3, -20, 1), v(0, -38, 1)}, 1.1f, 4);
    for (int s : {0, 1}) m.put(move(v(0, -36, 0)) * ry(kPi * float(s))).with({0xFFFFFF, .9f, 0, PRINT}).sheet(-19, -72, 19, 4, .8f);
    m.put(move(v(0, -36, 0))).with({0xC8A068, .9f, 0, PLAIN}).box(v(-19, -72, -.7f), v(19, 4, .7f));
    return m;
}
Mesh ladder() {
    Mesh m;
    m.with({0xB08A56, .8f, 0, PLAIN});
    for (int s : {-1, 1}) { m.tube({v(float(s) * 110, 0, 160), v(float(s) * 80, 1000, 0)}, 12, 5); m.tube({v(float(s) * 110, 0, -170), v(float(s) * 80, 1000, -10)}, 9, 5); }
    for (int i = 1; i < 6; ++i) { const float t = float(i) / 6; m.box(v(-105 + 28 * t, 1000 * t - 8, 160 * (1 - t) - 30), v(105 - 28 * t, 1000 * t + 8, 160 * (1 - t) + 30)); }
    m.round(v(-95, 992, -40), v(95, 1014, 40), 6, 1);
    return m;
}
Mesh clock_face() {
    Mesh m;
    m.with({0x2C3A36, .35f, .2f, PLAIN}).put(rx(kPi / 2)).lathe({{0, -44}, {190, -44}, {205, -36}, {205, 36}, {190, 44}, {0, 44}}, 32);
    m.put(Mat()).tube({v(0, 200, 0), v(0, 280, 0), v(0, 280, -60)}, 14, 6);
    for (int s : {0, 1}) m.put(ry(kPi * float(s))).with({0xFFFFFF, .4f, 0, SCREEN}).plate(-182, -182, 182, 182, 44, 46, 181, 0, 12); // JOY keep
    return m;
}
Mesh hand() { Mesh m; m.with({0x16181A, .4f, 0, PLAIN}).box(v(-.05f, -.16f, 0), v(.05f, 1, .04f)); return m; }
Mesh ballot() {
    Mesh m;
    m.with({0x17191B, .35f, .3f, PLAIN}).round(v(-70, 0, -50), v(70, 170, 50), 6, 1).round(v(-76, 168, -56), v(76, 182, 56), 5, 1);
    m.with({0x000000, .9f, 0, PLAIN}).box(v(-44, 182, -4), v(44, 183, 4));
    m.with({0xFFFFFF, .8f, 0, PRINT}).sheet(-52, 40, 52, 130, 51);
    return m;
}
Mesh pumpkin() {
    Mesh m;
    m.with({0xD8741C, .5f, 0, PLAIN});
    for (int i = 0; i < 9; ++i) m.put(ry(2 * kPi * float(i) / 9) * move(v(34, 58, 0)) * scale(42, 56, 42)).lathe({{0, -1}, {.7f, -.7f}, {1, 0}, {.7f, .7f}, {0, 1}}, 7);
    m.put(Mat()).with({0x4E5A2A, .8f, 0, PLAIN}).tube({v(0, 104, 0), v(6, 140, 4)}, 9, 5);
    m.with({0xFFC040, .8f, 0, LAMP});
    for (int s : {-1, 1}) m.quad(v(float(s) * 30 - 14, 66, 74), v(float(s) * 30 + 14, 66, 74), v(float(s) * 30, 90, 72), v(float(s) * 30, 90, 72));
    m.quad(v(-36, 34, 74), v(36, 34, 74), v(30, 50, 77), v(-30, 50, 77));
    return m;
}
Mesh diya() {
    Mesh m;
    m.with({0x9A5232, .9f, 0, PLAIN}).lathe({{0, 0}, {16, 0}, {30, 16}, {26, 18}, {0, 10}}, 12);
    m.with({0xFFD070, .8f, 0, LAMP}).put(move(v(16, 16, 0))).lathe({{0, 0}, {5, 8}, {4, 18}, {0, 30}}, 6);
    return m;
}
Mesh sledge() {
    Mesh m;
    m.with({0xA87844, .6f, 0, PLAIN});
    for (int s : {-1, 1}) m.tube({v(float(s) * 90, 90, 260), v(float(s) * 90, 20, 200), v(float(s) * 90, 8, -240)}, 10, 5);
    for (int i = 0; i < 5; ++i) m.box(v(-100, 88, -220 + 86.f * float(i)), v(100, 98, -160 + 86.f * float(i)));
    return m;
}
Mesh sacks() {
    Mesh m;
    uint32_t s = 4;
    for (int i = 0; i < 7; ++i) {
        const float x = float(i % 4) * 150.f - 225 + (i > 3 ? 75.f : 0.f), y = i > 3 ? 210.f : 0.f;
        m.with({0x9A927E, .95f, 0, PLAIN}).put(move(v(x, y, 40 * dice(s))) * ry(dice(s))).lathe({{0, 0}, {70, 6}, {88, 70}, {80, 160}, {30, 220}, {40, 250}, {0, 244}}, 12);
    }
    return m;
}

// ---- the museum. Eight sides, one room, a slate hat with a lantern on it. 5.4 m across. Side 0 looks to +z: the door. Side 4 has
// the chimney breast and no window.
constexpr float kR = 1180, kWall = 1250, kRi = 1130, kHi = 1180;
V3 corner(int i, float r, float y) { const float a = -kPi / 8 + kPi / 4 * float(i); return v(std::sin(a) * r, y, std::cos(a) * r); }
struct Side {
    V3 mid, along, out;
    float half;
    Side(int i, float r) {
        const V3 a = corner(i, r, 0), b = corner(i + 1, r, 0);
        mid = (a + b) * .5f; along = unit(b - a); half = length(b - a) * .5f; out = unit(v(mid.x, 0, mid.z));
    }
    V3 at(float x, float y, float z) const { return mid + along * x + v(0, y, 0) + out * z; }
    void bar(Mesh& m, float x0, float y0, float x1, float y1, float z0, float z1) const {
        const V3 q[8] = {at(x0, y0, z0), at(x1, y0, z0), at(x1, y1, z0), at(x0, y1, z0), at(x0, y0, z1), at(x1, y0, z1), at(x1, y1, z1), at(x0, y1, z1)};
        static const int f[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {0, 4, 7, 3}, {5, 1, 2, 6}, {7, 6, 2, 3}, {0, 1, 5, 4}};
        for (const auto& k : f) m.quad(q[k[0]], q[k[1]], q[k[2]], q[k[3]]);
    }
    void wall(Mesh& m, float x0, float y0, float x1, float y1) const { m.quad(at(x0, y0, 0), at(x1, y0, 0), at(x1, y1, 0), at(x0, y1, 0), x0 / 600, -y1 / 600, x1 / 600, -y0 / 600); }
};
Mesh tollhouse() {
    Mesh m;
    const Paint stone{0xA89E88, .9f, 0, PLAIN}, trim{0xD0C8B4, .8f, 0, PLAIN}, slate{0x444A52, .7f, 0, PLAIN}, green{0x24443C, .35f, 0, PLAIN}, white{0xEDE8DA, .5f, 0, PLAIN};
    for (int i = 0; i < 8; ++i) {
        const Side s(i, kR);
        const bool door = i == 0, blind = i == 4;
        const float w = door ? 235.f : 170.f, y0 = door ? 0.f : 430.f, y1 = door ? 980.f : 1000.f;
        m.with(stone);
        if (blind) s.wall(m, -s.half, 0, s.half, kWall);
        else { s.wall(m, -s.half, 0, -w, kWall); s.wall(m, w, 0, s.half, kWall); s.wall(m, -w, y1, w, kWall); if (!door) s.wall(m, -w, 0, w, y0); }
        for (int k = 0; k < 6; ++k) {                              // the corners in dressed blocks
            m.with({shade(0xC4BBA4, .94f + .02f * float((k * 5 + i) % 4)), .85f, 0, PLAIN});
            const float l = k % 2 ? 120.f : 80.f, y = 110 + 185.f * float(k);
            s.bar(m, -s.half, y + 6, -s.half + l, y + 180, -10, 16); s.bar(m, s.half - l, y + 6, s.half, y + 180, -10, 16);
        }
        if (!blind) {
            m.with(trim);
            s.bar(m, -w - 40, y0, -w, y1 + 60, -60, 26); s.bar(m, w, y0, w + 40, y1 + 60, -60, 26); s.bar(m, -w - 40, y1, w + 40, y1 + 60, -60, 30);
            if (door) {
                m.with(green); s.bar(m, -w, 30, w, y1, -60, -40);
                m.with({0x2F5850, .35f, 0, PLAIN}); s.bar(m, -w + 40, 90, -30, 440, -40, -28); s.bar(m, 30, 90, w - 40, 440, -40, -28); s.bar(m, -w + 40, 500, w - 40, 900, -40, -28);
                m.with({0xD8B44A, .25f, .8f, PLAIN}); s.bar(m, w - 60, 460, w - 34, 486, -40, 0); s.bar(m, -70, 520, 70, 545, -30, -22);
                m.with({0xC0B8A4, .85f, 0, PLAIN}); s.bar(m, -w - 60, 0, w + 60, 30, -40, 180);
            } else {
                s.bar(m, -w - 60, y0 - 46, w + 60, y0, -60, 60);
                m.with(white); s.bar(m, -7, y0, 7, y1, -56, -34); s.bar(m, -w, (y0 + y1) / 2 - 7, w, (y0 + y1) / 2 + 7, -56, -34);
            }
        }
        m.with(trim);
        s.bar(m, -s.half - 14, 0, s.half + 14, 110, -10, 38); s.bar(m, -s.half - 30, kWall - 60, s.half + 30, kWall + 40, -10, 86);
        m.with(slate).quad(corner(i, kR + 130, kWall + 30), corner(i + 1, kR + 130, kWall + 30), corner(i + 1, 150, kWall + 860), corner(i, 150, kWall + 860));
        m.with({0x2A2E34, .8f, 0, PLAIN}).quad(corner(i + 1, kR + 130, kWall + 30), corner(i, kR + 130, kWall + 30), corner(i, kR, kWall + 20), corner(i + 1, kR, kWall + 20));
        m.with(white).quad(corner(i, 150, kWall + 860), corner(i + 1, 150, kWall + 860), corner(i + 1, 136, kWall + 900), corner(i, 136, kWall + 900));
        m.with({0xFFD890, .3f, 0, LAMP}).quad(corner(i, 130, kWall + 900), corner(i + 1, 130, kWall + 900), corner(i + 1, 126, kWall + 1180), corner(i, 126, kWall + 1180));
        m.with(white).tube({corner(i, 134, kWall + 890), corner(i, 130, kWall + 1190)}, 9, 4);
        m.with(slate).quad(corner(i, 190, kWall + 1180), corner(i + 1, 190, kWall + 1180), v(0, kWall + 1400, 0), v(0, kWall + 1400, 0));
    }
    m.with({0x8A4A36, .9f, 0, PLAIN}).box(v(-130, kWall + 100, -kR - 60), v(130, kWall + 940, -kR + 170));
    m.with({0xB06A48, .9f, 0, PLAIN});
    for (int k : {-1, 1}) m.put(move(v(float(k) * 62, kWall + 940, -kR + 55))).lathe({{44, 0}, {36, 110}, {42, 116}, {42, 130}, {30, 130}}, 12);
    return m;
}
Mesh tollroom() {
    Mesh m;
    for (int i = -12; i < 12; ++i) {                               // boards, cut to eight sides
        const float x0 = float(i) * 95, z = std::fabs(x0 + 46), in = kRi * .924f, reach = z < in * .4142f ? in : in - (z - in * .4142f);
        if (z > in) continue;
        m.with({i % 3 ? 0x6A4A30u : 0x5E4028u, .5f, 0, PLAIN, .85f}).box(v(x0, -10, -reach), v(x0 + 93, 0, reach));
    }
    for (int i = 0; i < 8; ++i) {
        Side s(i, kRi);
        s.out = s.out * -1.f;                                      // now into the room
        m.with({0xE8E2D2, .8f, 0, PLAIN, .9f}).quad(corner(i + 1, kRi, kHi), corner(i, kRi, kHi), v(0, kHi + 60, 0), v(0, kHi + 60, 0));
        if (i != 0) {
            m.with({0x3A5A50, .5f, 0, PLAIN, .9f}); s.bar(m, -s.half, 0, s.half, 300, 0, 10); s.bar(m, -s.half, 296, s.half, 320, 0, 24);
            for (int k = 0; k < 5; ++k) s.bar(m, -s.half + 2 * s.half * float(k) / 5 + 24, 60, -s.half + 2 * s.half * float(k + 1) / 5 - 24, 260, 8, 14);
        }
        const Paint white{0xEDE8DA, .5f, 0, PLAIN};
        if (i == 0) {
            m.with({0x24443C, .4f, 0, PLAIN}); s.bar(m, -235, 0, 235, 980, -30, -10);
            m.with(white); s.bar(m, -275, 0, -235, 1020, -10, 20); s.bar(m, 235, 0, 275, 1020, -10, 20); s.bar(m, -275, 980, 275, 1020, -10, 20);
        } else if (i != 4) {
            m.with(white);
            s.bar(m, -190, 420, -166, 1016, -10, 20); s.bar(m, 166, 420, 190, 1016, -10, 20); s.bar(m, -190, 1000, 190, 1024, -10, 20); s.bar(m, -206, 404, 206, 428, -10, 90);
            s.bar(m, -7, 428, 7, 1000, -30, -12); s.bar(m, -170, 708, 170, 722, -30, -12);
        }
    }
    return m;
}
Mesh tollwalls() {
    Mesh m;
    m.with({0xD8CDB4, .9f, 0, PLAIN, .9f});
    for (int i = 0; i < 8; ++i) {
        const Side s(i, kRi);
        const auto wall = [&](float x0, float y0, float x1, float y1) { m.quad(s.at(x1, y0, 0), s.at(x0, y0, 0), s.at(x0, y1, 0), s.at(x1, y1, 0)); };
        if (i == 0) { wall(-s.half, 0, -235, kHi); wall(235, 0, s.half, kHi); wall(-235, 980, 235, kHi); }
        else if (i == 4) wall(-s.half, 0, s.half, kHi);
        else { wall(-s.half, 0, -170, kHi); wall(170, 0, s.half, kHi); wall(-170, 1000, 170, kHi); wall(-170, 0, 170, 428); }
    }
    return m;
}
Mesh case_() {
    Mesh m;
    m.with({0x6A4326, .4f, 0, PLAIN}).round(v(-520, 0, -200), v(520, 300, 200), 8, 1).round(v(-540, 300, -220), v(540, 330, 220), 8, 1);
    m.with({0x5A2A30, .95f, 0, PLAIN}).box(v(-510, 330, -190), v(510, 334, 190));
    m.with({0x6A4326, .4f, 0, PLAIN});
    for (int s : {-1, 1}) for (int t : {-1, 1}) m.box(v(float(s) * 520 - 10, 330, float(t) * 200 - 10), v(float(s) * 520 + 10, 640, float(t) * 200 + 10));
    m.box(v(-530, 640, -210), v(530, 656, -190)).box(v(-530, 640, 190), v(530, 656, 210)).box(v(-530, 640, -210), v(-510, 656, 210)).box(v(510, 640, -210), v(530, 656, 210));
    return m;
}
Mesh case_glass() {
    Mesh m;
    m.with({0xFFFFFF, .05f, 0, GLASS});
    m.quad(v(-520, 334, 200), v(520, 334, 200), v(520, 640, 200), v(-520, 640, 200)); m.quad(v(-520, 650, 200), v(520, 650, 200), v(520, 650, -200), v(-520, 650, -200));
    for (int s : {-1, 1}) m.quad(v(float(s) * 520, 334, 200), v(float(s) * 520, 334, -200), v(float(s) * 520, 640, -200), v(float(s) * 520, 640, 200));
    return m;
}
Mesh figurehead() {                                                // a lady who has seen weather, on a bracket
    Mesh m;
    const Paint gown{0x2E5A7A, .5f, 0, PLAIN}, skin{0xD8B090, .5f, 0, PLAIN}, hair{0x3A2418, .6f, 0, PLAIN}, gold{0xC89A3A, .35f, .5f, PLAIN};
    const Mat lean = rx(.45f);
    m.put(lean).with(gown).lathe({{0, 0}, {60, 40}, {110, 200}, {120, 360}, {86, 470}, {120, 570}, {128, 640}, {96, 700}, {40, 720}}, 18);
    m.with(gold).lathe({{118, 192}, {126, 200}, {118, 208}}, 18); m.lathe({{122, 352}, {130, 360}, {122, 368}}, 18); m.lathe({{88, 462}, {96, 470}, {88, 478}}, 18);
    m.with(skin).lathe({{38, 700}, {32, 760}, {40, 780}, {58, 830}, {58, 880}, {36, 930}, {0, 940}}, 16);
    m.with(hair).put(lean * move(v(0, 876, -34)) * scale(70, 82, 58)).lathe({{0, -1}, {.6f, -.8f}, {.92f, -.4f}, {1, 0}, {.92f, .45f}, {.6f, .82f}, {0, 1}}, 18);
    for (int s : {-1, 1}) {                                          // her eyes were done again in every port
        const auto ball = [&](V3 p, V3 r) { m.put(lean * move(p) * scale(r.x, r.y, r.z)).lathe({{0, -1}, {.7f, -.7f}, {1, 0}, {.7f, .7f}, {0, 1}}, 12); };
        m.with({0xF2EEE4, .3f, 0, PLAIN}); ball(v(float(s) * 21, 868, 49), v(13, 7, 8));
        m.with({0x2A4A6A, .2f, 0, PLAIN}); ball(v(float(s) * 21, 868, 55), v(5, 6, 4));
        m.with({0xD88878, .5f, 0, PLAIN}); ball(v(float(s) * 34, 838, 40), v(11, 8, 8));
        m.with(hair); ball(v(float(s) * 21, 884, 48), v(15, 3, 6));
    }
    m.with(skin).put(lean).tube({v(0, 872, 52), v(0, 850, 66), v(0, 842, 56)}, 6, 6);
    m.with({0xB03A34, .3f, 0, PLAIN}).put(lean * move(v(0, 822, 47)) * scale(15, 5, 8)).lathe({{0, -1}, {.7f, -.7f}, {1, 0}, {.7f, .7f}, {0, 1}}, 12);
    m.with(hair).put(lean);
    for (int s : {-1, 1}) m.tube({v(float(s) * 56, 850, -10), v(float(s) * 90, 760, 0), v(float(s) * 80, 660, 60)}, 22, 7);
    m.with(gown);
    for (int s : {-1, 1}) m.tube({v(float(s) * 118, 640, 0), v(float(s) * 150, 520, 60), v(float(s) * 40, 460, 130)}, 34, 8);
    m.with({0x5A4632, .8f, 0, PLAIN}).put(Mat()).round(v(-60, -40, -260), v(60, 60, 60), 14, 2);
    return m;
}
Mesh stove() {
    Mesh m;
    m.with({0x1E2022, .5f, .3f, PLAIN}).lathe({{0, 0}, {150, 0}, {150, 30}, {110, 50}, {130, 120}, {130, 420}, {150, 440}, {150, 460}, {60, 480}, {52, 490}, {52, 1180}}, 20);
    m.with({0xE86A20, .8f, 0, LAMP}).box(v(-60, 160, 122), v(60, 250, 134));
    m.with({0x1E2022, .5f, .3f, PLAIN});
    for (int i = 0; i < 6; ++i) m.box(v(-66 + 24.f * float(i), 150, 130), v(-58 + 24.f * float(i), 260, 140));
    return m;
}
Mesh sail() {
    Mesh m;
    m.with({0xFFFFFF, .9f, 0, CLOTH});
    m.vertex(v(0, 0, 0), v(0, 0, 1), 0, 1); m.vertex(v(1, 0, 0), v(0, 0, 1), 1, 1); m.vertex(v(0, 1, 0), v(0, 0, 1), 0, 0); m.vertex(v(.36f, .34f, .12f), v(0, 0, 1), .4f, .5f);
    m.tri(0, 1, 3); m.tri(1, 2, 3); m.tri(2, 0, 3);
    return m;
}
#include "city_play_models.inl"
#include "city_play_street.inl"
Mesh kite() { Mesh m; m.with({0xFFFFFF, .8f, 0, CLOTH}).quad(v(0, -1, 0), v(.6f, .2f, 0), v(0, .7f, 0), v(-.6f, .2f, 0)); return m; }
}

Mesh make(Id id) {
    switch (id) {
    case SHEET: return sheet();
    case TWO: return two();
    case BOX: return box();
    case BALL: return ball();
    case ROD: return rod();
    case CLOTH_: return cloth(12, 6, -.5f, .5f);
    case FLAG_: return cloth(16, 4, 0, 1);
    case PENNANT: return pennant();
    case BULB: return bulb();
    case DECAL: return decal(PAPER);
    case SOFT: return decal(SHADE);
    case A_BOARD: return a_board();
    case STAKE: return stake();
    case CONE: return cone();
    case BARRIER: return barrier();
    case TRESTLE: return trestle();
    case CHAIR: return chair();
    case DECKCHAIR: return deckchair();
    case WINDBREAK: return windbreak();
    case BATH: return bath();
    case DUCK: return duck();
    case LEAVES: return leaves();
    case WREATH: return wreath(0xC0221C, 0x2A4A26, 120);
    case BUCKET: return bucket();
    case BUNCH: return bunch();
    case FIR: return fir(3900, 1150, 26, 3);
    case FIR_OUT: return fir(700, 230, 11, 8);
    case STAR: return star(false);
    case BELL: return star(true);
    case LANTERN: return lantern();
    case GUY: return guy();
    case PYRE: return pyre();
    case FLAME: return flame();
    case SMOKE: return smoke();
    case TELESCOPE: return telescope();
    case BINOCULAR: return binocular();
    case HANDBELL: return handbell();
    case EYEPIECE: return eyepiece();
    case BOOTH: return booth();
    case RIDE_POST: return ride_post();
    case RIDE_TOP: return ride_top();
    case RIDE_SEAT: return ride_seat();
    case MAYPOLE: return maypole();
    case SHEAF: return sheaf();
    case CASTLE: return castle();
    case TAG: return tag();
    case LADDER: return ladder();
    case CLOCK_FACE: return clock_face();
    case HAND: return hand();
    case BALLOT: return ballot();
    case PUMPKIN: return pumpkin();
    case DIYA: return diya();
    case WREATH_DOOR: return wreath(0x2A5A2C, 0xC0281E, 110);
    case SLEDGE: return sledge();
    case SACKS: return sacks();
    case TOLLHOUSE: return tollhouse();
    case TOLLROOM: return tollroom();
    case TOLLWALLS: return tollwalls();
    case CASE_: return case_();
    case CASE_GLASS: return case_glass();
    case FIGUREHEAD: return figurehead();
    case STOVE: return stove();
    case SAIL: return sail();
    case KITE: return kite();
    case SHIRT: case DENIM: case LINEN: case STOCKINGS: case MUFFLER: return laundry(id);
    case COCK_: case COLLAR_: return weatherbird(id==COLLAR_);
    case FRAME_: case COVER_: case POOL_: return casting(id);
    case BASKET_: case BASKET_FAR: return basket(id==BASKET_);
    case HALL_: case HALL_B: case HALL_C: return passage(int(id)-int(HALL_));
    case DRAPE_: return drape();
    case PARCEL_: case LETTER_: case APPLE_: case CHINA_: case DART_: return sundry(id);
    default: return Mesh();
    }
}
} }
