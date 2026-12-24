// See machine_models.h.
#include "machine_models.h"

namespace trmod { namespace model {
using namespace kit;
namespace {
constexpr uint32_t GREEN = 0x15402F, CREAM = 0xEDE4CB, STEEL = 0xB4B8B6, DARK = 0x17191A, CHARCOAL = 0x2A2E30,
                   STONE = 0x8E8B84;
const Paint kEnamel{GREEN, .38f, 0, HAMMER}, kSmooth{GREEN, .30f, 0, PLAIN}, kSteel{0xB9BDBA, .46f, .42f, BRUSHED},
    kPolished{0xCDD0CE, .20f, .72f, PLAIN}, kBlack{DARK, .42f, 0, PLAIN}, kRubber{0x1B1D1E, .85f, 0, PLAIN},
    kGlass{0xA8B8AC, .05f, 0, GLASS};
V3 v(float x, float y, float z) { return {x, y, z}; }

// ---------------------------------------------------------------------------------------------------- the box
// Our own: four round posts, tall panes, and a roof like an upturned boat, since the town had more boats than roofs.
Mesh shell() {
    Mesh m;
    m.with({STONE, .85f, 0, PLAIN}).round(v(-218, -30, -218), v(218, 42, 218), 9);
    m.with({0x3A3D3E, .8f, 0, PLAIN, .8f}).box(v(-180, 42, -180), v(180, 47, 180));
    for (int i = -4; i <= 4; ++i)
        m.with({0x26292A, .85f, 0, PLAIN, .8f})
            .box(v(-176, 47, float(i) * 38 - 9), v(176, 50, float(i) * 38 + 9));    // ribs to stand on
    m.with(kSmooth);
    for (int x : {-1, 1})
        for (int z : {-1, 1}) {
            m.put(move(v(float(x) * 192, 0, float(z) * 192)));
            m.lathe({{0, 42}, {31, 42}, {31, 60}, {25, 70}, {25, 968}, {31, 976}, {31, 992}, {0, 992}}, 14);
        }
    m.put(Mat());
    // Sides: enamel below, one tall pane above a rail.
    for (int s : {-1, 1}) {
        const float x = float(s) * 192;
        m.with(kEnamel).round(v(x - 8, 56, -170), v(x + 8, 268, 170), 5, 1);
        m.with(kSmooth).round(v(x - 12, 262, -172), v(x + 12, 286, 172), 6);
        m.round(v(x - 12, 940, -172), v(x + 12, 972, 172), 6);
        m.with({0x2C5C48, .4f, 0, PLAIN}).round(v(x - 9, 612, -172), v(x + 9, 624, 172), 4);
        m.with(kGlass).quad(v(x, 280, -170), v(x, 280, 170), v(x, 944, 170), v(x, 944, -170));
    }
    // The back carries the telephone: no window.
    m.with(kEnamel).round(v(-172, 56, -204), v(172, 972, -186), 6, 1);
    for (float y : {340.f, 650.f}) m.with(kSmooth).round(v(-172, y, -210), v(172, y + 16, -200), 4, 1);
    // Over the door: a rail, the lit band stands on it, then the boat.
    m.with(kSmooth).round(v(-172, 940, 180), v(172, 972, 204), 6);
    m.round(v(-222, 968, -222), v(222, 988, 222), 8);
    m.round(v(-222, 1078, -222), v(222, 1098, 222), 8);
    for (int x : {-1, 1})
        for (int z : {-1, 1})
            m.round(
                v(float(x) * 212 - 9, 984, float(z) * 212 - 9), v(float(x) * 212 + 9, 1084, float(z) * 212 + 9), 4, 1);
    // The hull: a keel along the top, planks that curve down to a drip edge.
    const auto hull = [](float u, float w) {
        const float a = u * 1.5707963f;
        const float lift = 1 - .16f * w * w;
        return V3{236 * std::sin(a) * (1 - .05f * w * w), 1096 + 116 * std::cos(a) * lift, 238 * w};
    };
    m.with({0x1D5340, .34f, 0, PLAIN});
    const int nu = 20, nw = 10;
    const uint32_t b = uint32_t(m.v.size());
    for (int j = 0; j <= nw; ++j) for (int i = 0; i <= nu; ++i) {
        const float u = float(i) / nu * 2 - 1, w = float(j) / nw * 2 - 1, e = .01f;
        m.vertex(hull(u, w), cross(hull(u, w + e) - hull(u, w - e), hull(u + e, w) - hull(u - e, w)), u, w);
    }
    for (int j = 0; j < nw; ++j)
        for (int i = 0; i < nu; ++i) {
            const uint32_t q = b + uint32_t(j * (nu + 1) + i);
            m.face(q, q + 1, q + nu + 2, q + nu + 1);
        }
    for (int s : {-1, 1}) {                                          // its two ends, planked
        const uint32_t mid = m.vertex(v(0, 1096, float(s) * 236), v(0, 0, float(s)));
        const uint32_t f = uint32_t(m.v.size());
        for (int i = 0; i <= nu; ++i) {
            V3 p = hull(float(i) / nu * 2 - 1, float(s));
            p.z = float(s) * 236;
            m.vertex(p, v(0, 0, float(s)), p.x / 480 + .5f, (1212 - p.y) / 120);
        }
        for (int i = 0; i < nu; ++i) m.tri(mid, f + uint32_t(i), f + uint32_t(i) + 1);
        std::vector<V3> rim;
        for (int i = 0; i <= nu; ++i) rim.push_back(hull(float(i) / nu * 2 - 1, float(s)));
        m.with(kSmooth).tube(rim, 9, 6);
        m.with({0x1D5340, .34f, 0, PLAIN});
    }
    std::vector<V3> keel;
    for (int j = 0; j <= 14; ++j) { const float w = float(j) / 14 * 2 - 1; keel.push_back(hull(0, w) + v(0, 5, 0)); }
    m.with(kSmooth).tube(keel, 11, 8);
    m.put(move(v(0, 1206, 0)))
        .lathe({{0, -4}, {15, 0}, {12, 14}, {5, 22}, {5, 40}, {9, 48}, {6, 57}, {0, 60}}, 12)
        .put(Mat());
    // The ceiling hides the works of the lamp.
    m.with({0xCFCBB8, .7f, 0, PLAIN, .9f}).box(v(-184, 962, -184), v(184, 966, 184));
    return m;
}
Mesh door() {                                                        // hinge at x 0; it opens outwards
    Mesh m;
    m.with(kSmooth);
    m.round(v(0, 58, -11), v(24, 938, 11), 6); m.round(v(316, 58, -11), v(340, 938, 11), 6);
    m.round(v(0, 910, -11), v(340, 938, 11), 6);
    m.round(v(0, 58, -11), v(340, 84, 11), 6);
    m.round(v(4, 262, -10), v(336, 286, 10), 6);
    m.with(kSteel).round(v(22, 82, -5), v(318, 264, 5), 3, 1);        // kicked, so steel
    m.with(kGlass).quad(v(22, 284, 0), v(318, 284, 0), v(318, 912, 0), v(22, 912, 0));
    m.with({0x2C5C48, .4f, 0, PLAIN}).round(v(20, 612, -8), v(320, 624, 8), 4);
    m.with(kPolished);
    for (int s : {-1, 1}) {
        const float z = float(s) * 40;
        m.tube({v(298, 520, float(s) * 8), v(298, 520, z), v(298, 540, z + float(s) * 5), v(298, 700, z + float(s) * 5),
                   v(298, 720, z), v(298, 720, float(s) * 8)},
            8, 10);
    }
    for (float y : {130.f, 480.f, 850.f}) {
        m.put(move(v(-6, y, 0)));
        m.with(kPolished).lathe({{0, 0}, {8, 0}, {8, 56}, {0, 56}}, 10);
    }
    m.put(Mat());
    return m;
}
Mesh inside() {
    Mesh m;
    // The wall behind the telephone: pale enamel, a steel panel, a shelf worn bright at the edge.
    m.with({0xB9BFB2, .5f, 0, HAMMER, .85f}).box(v(-178, 50, -186), v(178, 960, -181));
    m.with({0xA9AFAC, .52f, .35f, BRUSHED, .9f}).plate(-128, 520, 172, 836, -181, -178, 14, 1);
    for (int x : {-1, 1})
        for (int y : {0, 1})
            m.with(kPolished)
                .put(move(v(22 + float(x) * 138, y ? 822.f : 534.f, -178)) * rx(1.5708f))
                .lathe({{6, 0}, {5, 2.5f}, {0, 3.4f}}, 10);
    m.put(Mat());
    m.with({0xB4B9B6, .40f, .5f, BRUSHED}).round(v(-158, kShelfY - 9, -181), v(164, kShelfY, -62), 4);
    m.with(kPolished).tube({v(-158, kShelfY - 3, -60), v(164, kShelfY - 3, -60)}, 5, 8);
    for (int x : {-1, 1})
        m.with(kSmooth).round(v(float(x) * 120 - 5, kShelfY - 70, -180), v(float(x) * 120 + 5, kShelfY - 8, -90), 3, 1);
    // The rack that keeps the directory from falling, and its chain.
    m.with(kPolished).tube({v(60, kShelfY + 2, -128), v(60, kShelfY + 34, -128), v(66, kShelfY + 38, -128),
                               v(158, kShelfY + 38, -128), v(164, kShelfY + 34, -128), v(164, kShelfY + 2, -128)},
        2.6f, 8);
    for (int s : {-1, 1})
        m.with({0xB9BFB2, .5f, 0, PLAIN, .8f}).box(v(float(s) * 181 - 1, 60, -180), v(float(s) * 181 + 1, 262, 172));
    // A frame for the notice.
    m.with(kSmooth).round(v(-154, 838, -181), v(154, 846, -172), 3, 1);
    return m;
}
Mesh box_sign(bool side) {
    Mesh m;
    m.with({0xFFFFFF, .35f, 0, LIT});
    if (side) { for (int s : {-1, 1}) { m.put(ry(float(s) * 1.5708f)); m.sheet(-204, 987, 204, 1079, 214); } }
    else for (int s : {0, 1}) { m.put(ry(float(s) * 3.14159f)); m.sheet(-204, 987, 204, 1079, 214); }
    m.put(Mat());
    return m;
}
Mesh box_lamp() {
    Mesh m;
    m.with({0xFFF4DC, .4f, 0, LAMP}).put(move(v(0, 962, 0))).lathe({{0, -26}, {40, -24}, {62, -14}, {68, 0}}, 24);
    m.with(kSmooth).lathe({{70, -8}, {76, -8}, {78, 0}, {68, 0}}, 24).put(Mat());
    return m;
}

// ---------------------------------------------------------------------------------------------------- the telephone
Mesh phone() {
    Mesh m;
    m.with({0x1E4B3A, .42f, 0, HAMMER}).round(v(-72, -98, 0), v(72, 98, 40), 10, 3);
    m.with({0x101314, .5f, 0, PLAIN}).plate(-66, -92, 66, 92, 38, 41.2f, 8, .5f);
    m.with(kSteel).plate(-65, -91, 65, 91, 40, kFace, 7, 1.1f, 5);
    // The cradle: a black bed with two cups.
    m.with(kBlack).plate(-64, -50, -28, 66, kFace - 2, kFace + 1.6f, 7, .6f);
    m.put(move(v(-46, 46, kFace))).put(move(v(-46, 46, kFace)) * rx(1.5708f));
    m.lathe({{16.5f, 0}, {16.5f, 6}, {13.5f, 7.5f}, {12.5f, 3}, {0, 3}}, 24);
    m.put(move(v(-46, -30, kFace)) * rx(1.5708f));
    m.lathe({{16.5f, 0}, {16.5f, 6}, {13.5f, 7.5f}, {12.5f, 3}, {0, 3}}, 24);
    m.put(Mat());
    m.round(v(-64, 58, kFace), v(-28, 68, kFace + 15), 4);
    // The slot for coins: a thick lip, and the dark behind it.
    m.with(kPolished).plate(46, 34, 58, 57, kFace - 1, kFace + 3.4f, 4, 1.2f);
    m.with({0x050606, .9f, 0, PLAIN}).box(v(51, 38, kFace + 2), v(53, 53, kFace + 3.7f));
    // The slot for cards.
    m.with(kBlack).plate(-16, -38, 44, -28, kFace - 1, kFace + 4.4f, 3, 1);
    m.with({0x040505, .9f, 0, PLAIN}).box(v(-9, -34.2f, kFace + 3), v(37, -32, kFace + 4.7f));
    // The window of the display.
    m.with(kBlack).plate(-18, 60, 62, 84, kFace - 1, kFace + 2.2f, 4, .8f);
    // The bowl the coins come back to.
    m.with({0x0B0D0D, .7f, 0, PLAIN, .6f}).box(v(5, -88, kFace - .4f), v(53, -52, kFace + .6f));
    m.with(kPolished);
    m.round(v(1, -92, kFace - 1), v(57, -86, kFace + 9), 2.4f);
    m.round(v(1, -92, kFace - 1), v(6, -50, kFace + 5), 2);
    m.round(v(52, -92, kFace - 1), v(57, -50, kFace + 5), 2);
    m.round(v(1, -54, kFace - 1), v(57, -49, kFace + 5), 2);
    // A frame of steel round the keys, and the lock the man with the bag opens.
    m.with(kBlack).plate(-20, -24, 40, 31, kFace - 1, kFace + 1.2f, 5, .5f);
    m.with(kPolished)
        .put(move(v(-46, -76, kFace)) * rx(1.5708f))
        .lathe({{9, 0}, {9, 2}, {7.6f, 3}, {0, 3}}, 20)
        .put(Mat());
    m.with({0x060707, .8f, 0, PLAIN}).box(v(-47, -80, kFace + 2.6f), v(-45, -72, kFace + 3.3f));
    for (int x : {-1, 1})
        for (int y : {-1, 1})
            m.with(kPolished)
                .put(move(v(float(x) * 59, float(y) * 85.5f, kFace)) * rx(1.5708f))
                .lathe({{2.8f, 0}, {2.4f, 1}, {0, 1.4f}}, 10);
    // Where the cord goes in.
    m.with(kPolished).put(move(v(-46, -90, 24)) * rx(1.5708f * .0f)).lathe({{7, -14}, {7, 0}, {0, 0}}, 14).put(Mat());
    return m;
}
Mesh receiver() {    // hangs with its cups to the wall; the middle of the grip at 0
    Mesh m;
    const Paint black{0x16181A, .36f, 0, PLAIN};
    m.with(black);
    // The grip: a bow of oval rings.
    const int n = 16, k = 16;
    uint32_t last = 0;
    for (int j = 0; j <= n; ++j) {
        const float t = float(j) / n * 2 - 1, y = t * 40, z = 14.5f - 6.5f * t * t, w = 9.2f - 1.4f * (1 - t * t),
                    h = 6.8f - .8f * (1 - t * t);
        const uint32_t b = uint32_t(m.v.size());
        for (int i = 0; i <= k; ++i) {
            const float a = 6.2831853f * float(i) / k, c = std::cos(a), s = std::sin(a);
            const auto sq = [](float q) { return (q < 0 ? -1.f : 1.f) * std::pow(std::fabs(q), .72f); };
            m.vertex(v(w * sq(c), y, z + h * sq(s)), v(c / w, t * .10f, s / h));
        }
        if (j)
            for (int i = 0; i < k; ++i)
                m.face(last + uint32_t(i), last + uint32_t(i) + 1, b + uint32_t(i) + 1, b + uint32_t(i));
        last = b;
    }
    for (int s : {-1, 1}) {                                          // the ear at the top, the mouth below
        const float y = float(s) * 38;
        m.put(move(v(0, y, 4)) * rx(-1.5708f));                      // open towards the wall
        m.with(black).lathe(
            {{0, -12}, {7, -12}, {12, -9}, {14.6f, -3}, {15, 6}, {13.6f, 9}, {11.5f, 9.4f}, {11, 7.6f}, {0, 7.2f}}, 28);
        m.with({0x24282A, .6f, 0, GRILLE}).put(move(v(0, y, 4)) * rx(-1.5708f) * move(v(0, 7.7f, 0)) * rx(-1.5708f));
        m.plate(-10, -10, 10, 10, 0, .2f, 10, 0, 8);
    }
    m.put(Mat());
    m.with(kPolished).put(move(v(0, -52, 7))).lathe({{0, -8}, {4, -8}, {4.4f, 2}, {0, 2}}, 12).put(Mat());
    return m;
}
Mesh directory() {    // 90 x 126 x 15, spine to the left, its middle at 0
    Mesh m;
    m.with({0xE9E2CC, .9f, 0, PLAIN, .8f}).box(v(-42, -61, -6.4f), v(43, 61, 6.4f));
    m.with({0x1B5A42, .55f, 0, PLAIN}).box(v(-45, -63, -7.6f), v(-42, 63, 7.6f));
    m.box(v(-45, -63, -7.6f), v(45, 63, -6.4f));
    m.with({0xFFFFFF, .5f, 0, PAPER}).box(v(-45, -63, 6.4f), v(45, 63, 7.0f));
    m.with({0xFFFFFF, .5f, 0, PAPER}).sheet(-45, -63, 45, 63, 7.5f);
    return m;
}
Mesh round_coin(int sides) {                                         // radius 1, 0.28 thick, lying flat; the head up
    Mesh m;
    const int n = sides ? 7 * 4 : 32;
    const auto edge = [&](int i, float r) {
        const float a = 6.2831853f * float(i) / float(n);
        if (!sides) return V3{r * std::sin(a), 0, r * std::cos(a)};
        const float q = std::fmod(a + .4488f, .8976f) - .4488f;
        const float k = r * (.955f + .045f * std::cos(q * 1.f) / 1.f - .035f * std::fabs(std::cos(q * 3.5f) - 1) * .0f -
                                .05f * std::cos(q * 7.f) * .35f);
        return V3{k * std::sin(a), 0, k * std::cos(a)};
    };
    m.with({0xFFFFFF, .30f, 1, PAPER});
    for (int s : {1, -1}) {
        const uint32_t c = m.vertex(v(0, s * .14f, 0), v(0, float(s), 0), .5f, .5f), f = uint32_t(m.v.size());
        for (int i = 0; i <= n; ++i) {
            const V3 p = edge(i, .96f);
            m.vertex(v(p.x, s * .14f, p.z), v(0, float(s), 0), .5f + .5f * p.x, .5f + .5f * p.z);
        }
        for (int i = 0; i < n; ++i) m.tri(c, f + uint32_t(i), f + uint32_t(i) + 1);
    }
    const uint32_t f = uint32_t(m.v.size());
    for (int i = 0; i <= n; ++i) {
        const V3 p = edge(i, 1), d = unit(p);
        for (float y : {-.12f, .12f}) m.vertex(v(p.x, y, p.z), d, .02f, .02f);
    }
    for (int i = 0; i < n; ++i) { const uint32_t q = f + uint32_t(i * 2); m.face(q, q + 2, q + 3, q + 1); }
    return m;
}
Mesh cassette() {    // 43.5 x 27.7 x 5, lying in the x y plane, its middle at 0
    Mesh m;
    m.with({0x2B2E33, .40f, 0, PLAIN}).plate(-21.8f, -13.9f, 21.8f, 13.9f, -2.2f, 2.2f, 1.6f, .4f, 3, true);
    m.with({0x23262B, .45f, 0, PLAIN}).box(v(-14.5f, -13.6f, -2.9f), v(14.5f, -7.6f, 2.9f));
    m.with({0xFFFFFF, .65f, 0, PAPER}).sheet(-19.6f, -5.6f, 19.6f, 12.2f, 2.3f);
    m.with({0x1A1C20, .3f, 0, PLAIN}).plate(-12.4f, -3.4f, 12.4f, 4.2f, 2.2f, 2.55f, 1.4f, .1f);
    m.with({0x0A0B0C, .10f, 0, PLAIN}).plate(-5.6f, -2.4f, 5.6f, 3.2f, 2.5f, 2.62f, .6f);
    for (int s : {-1, 1}) {
        m.with({0xE8E6DE, .5f, 0, PLAIN}).put(move(v(float(s) * 9.2f, .4f, 2.5f)) * rx(1.5708f));
        m.lathe({{2.5f, 0}, {2.5f, .25f}, {1.6f, .25f}, {1.6f, -.8f}}, 16, true);
    }
    m.put(Mat());
    for (int s : {-1, 1})
        for (int t : {-1, 1})
            m.with(kPolished)
                .put(move(v(float(s) * 20, float(t) * 12.2f, 2.2f)) * rx(1.5708f))
                .lathe({{.7f, 0}, {0, .3f}}, 6);
    m.put(Mat());
    return m;
}
Mesh reel() {    // seen through the window: the wound tape of radius 1, and the hub's teeth
    Mesh m;
    m.with({0x3A2418, .42f, 0, PLAIN}).put(rx(1.5708f)).lathe({{1, -.05f}, {1, .05f}, {.0f, .05f}}, 40, true);
    m.put(Mat());
    return m;
}
Mesh pencil() {
    Mesh m;
    m.with({0xC8A21E, .35f, 0, PLAIN}).lathe({{1.55f, -34}, {1.55f, 26}}, 6, true);
    m.with({0xD9B98A, .8f, 0, PLAIN}).lathe({{1.55f, 26}, {.42f, 33}}, 6, true);
    m.with({0x2A2A2C, .4f, 0, PLAIN}).lathe({{.42f, 33}, {0, 35.4f}}, 6);
    m.with(kPolished).lathe({{1.6f, -38}, {1.6f, -34}}, 12);
    m.with({0xC86A6A, .9f, 0, PLAIN}).lathe({{0, -42}, {1.4f, -41.5f}, {1.5f, -38}}, 12);
    return m;
}
Mesh pager() {                                                       // 26 x 18 x 7.5
    Mesh m;
    m.with({0x1C1E22, .45f, 0, PLAIN}).round(v(-15, -10.5f, -4), v(15, 10.5f, 4), 3, 3);
    m.with({0x0B0C0D, .12f, 0, PLAIN}).plate(-12.6f, -1.6f, 12.6f, 8.6f, 3.4f, 4.25f, 1.6f, .25f);
    m.with({0x3A3E44, .5f, 0, PLAIN}).round(v(-4, 9, -5), v(4, 12, 1), 1);
    for (int i = 0; i < 6; ++i)
        m.with({0x050606, .9f, 0, PLAIN})
            .put(move(v(7.f + float(i % 3) * 1.6f, -5.2f - float(i / 3) * 1.6f, 4)) * rx(1.5708f))
            .lathe({{.5f, 0}, {0, .06f}}, 8);
    m.put(Mat());
    return m;
}

// ---------------------------------------------------------------------------------------------------- the lodging
constexpr float kRW = 760, kRD = 620, kRH = 1130,
                kTop = 330;    // half its width, half its depth, its height, the table's top
Mesh room() {    // the window is in the wall at -z; the table stands under it
    Mesh m;
    m.with({0x5A3E28, .55f, 0, PLAIN, .8f});
    for (int i = 0; i < 16; ++i) {
        const float x = -kRW + float(i) * 95;
        m.with({i % 3 ? 0x5C4029u : 0x523722u, .5f, 0, PLAIN, .8f}).box(v(x + 1, -6, -kRD), v(x + 94, 0, kRD));
    }
    m.with({0x7A3028, .95f, 0, CLOTH, .8f}).plate(0, 0, 1, 1, 0, 1, 0);       // (a rug, below)
    m.with({0xE7E1D2, .9f, 0, PLAIN, .85f}).box(v(-kRW, kRH, -kRD), v(kRW, kRH + 8, kRD));
    const Paint wood{0xEAE4D4, .45f, 0, PLAIN, .9f};
    // Skirting, picture rail.
    for (float y : {0.f, 900.f})
        for (int s : {0, 1, 2, 3}) {
            m.put(ry(1.5708f * float(s)));
            const float half = s % 2 ? kRD : kRW, at = s % 2 ? kRW : kRD;
            if (y > 1 && s == 2) {
                m.with(wood).round(v(-half, y, -at), v(-330, y + 24, -at + 14), 4, 1);
                m.round(v(330, y, -at), v(half, y + 24, -at + 14), 4, 1);
            } else m.with(wood).round(v(-half, y, -at), v(half, y > 1 ? y + 24 : 82, -at + 14), 4, 1);
        }
    m.put(Mat());
    // The window: frame, a sash that has been painted shut, a sill.
    const float z = -kRD;
    m.with(wood);
    m.round(v(-318, 372, z - 30), v(-286, 1010, z + 22), 5);
    m.round(v(286, 372, z - 30), v(318, 1010, z + 22), 5);
    m.round(v(-330, 1000, z - 30), v(330, 1040, z + 26), 6);
    m.round(v(-340, 350, z - 34), v(340, 376, z + 44), 6);
    m.round(v(-290, 680, z - 24), v(290, 702, z - 2), 4);
    m.round(v(-9, 374, z - 24), v(9, 684, z - 6), 3);
    m.round(v(-9, 700, z - 20), v(9, 1002, z - 2), 3);
    m.with({0xA8B8AC, .05f, 0, GLASS})
        .quad(v(-288, 376, z - 14), v(288, 376, z - 14), v(288, 1002, z - 14), v(-288, 1002, z - 14));
    // The gas fire on the left, with a mirror nobody looks into; a bed's end on the right.
    m.with({0xB8A58A, .6f, 0, PLAIN}).round(v(-kRW, 0, -40), v(-kRW + 70, 560, 420), 8);
    m.with({0x2A2622, .7f, 0, PLAIN}).box(v(-kRW + 60, 40, 70), v(-kRW + 76, 330, 310));
    for (int i = 0; i < 4; ++i)
        m.with({0xD8C8A8, .8f, 0, PLAIN})
            .round(v(-kRW + 70, 70, 88 + float(i) * 54), v(-kRW + 88, 300, 130 + float(i) * 54), 6, 1);
    m.with({0x6A4326, .4f, 0, PLAIN}).round(v(340, 0, 240), v(372, 470, 600), 8);
    m.with({0xC9A98E, .95f, 0, CLOTH}).round(v(372, 120, 250), v(kRW, 330, 596), 40, 3);
    m.with({0xE9E2D2, .95f, 0, CLOTH}).round(v(600, 300, 280), v(750, 420, 560), 40, 3);
    // Pipes, a socket with too much in it.
    m.with({0xD8D2C2, .4f, 0, PLAIN}).tube({v(-kRW + 20, 40, z + 26), v(560, 40, z + 26)}, 8, 8);
    m.with({0xEDE8DA, .4f, 0, PLAIN}).round(v(420, 130, z), v(490, 200, z + 14), 4);
    m.round(v(430, 140, z + 10), v(456, 190, z + 40), 6);
    m.round(v(460, 140, z + 10), v(484, 190, z + 36), 6);
    return m;
}
Mesh room_walls() {                                                  // wallpaper, with the hole for the window
    Mesh m;
    m.with({0xFFFFFF, .9f, 0, WALLS, .9f});
    const float s = 1.f / 300, z = -kRD;
    const auto part = [&](float x0, float y0, float x1, float y1) {
        m.quad(v(x0, y0, z), v(x1, y0, z), v(x1, y1, z), v(x0, y1, z), x0 * s, -y1 * s, x1 * s, -y0 * s);
    };
    part(-kRW, 0, -300, kRH); part(300, 0, kRW, kRH); part(-300, 0, 300, 360); part(-300, 1020, 300, kRH);
    m.quad(v(kRW, 0, z), v(kRW, 0, kRD), v(kRW, kRH, kRD), v(kRW, kRH, z), 0, -kRH * s, 2 * kRD * s, 0);
    m.quad(v(kRW, 0, kRD), v(-kRW, 0, kRD), v(-kRW, kRH, kRD), v(kRW, kRH, kRD), 0, -kRH * s, 2 * kRW * s, 0);
    m.quad(v(-kRW, 0, kRD), v(-kRW, 0, z), v(-kRW, kRH, z), v(-kRW, kRH, kRD), 0, -kRH * s, 2 * kRD * s, 0);
    return m;
}
Mesh curtain() {                                                     // the pair, drawn back
    Mesh m;
    m.with({0xA8603E, .95f, 0, CLOTH});
    for (int s : {-1, 1}) {
        const int n = 26, k = 8;
        const uint32_t b = uint32_t(m.v.size());
        for (int j = 0; j <= k; ++j) for (int i = 0; i <= n; ++i) {
            const float u = float(i) / n, w = float(j) / k, tie = 1 - .30f * std::exp(-(w - .42f) * (w - .42f) * 18);
            const float x = float(s) * (400 - (400 - 262) * (1 - u) * tie), fold = std::sin(u * 30) * 13 * tie;
            m.vertex(v(x, 336 + 700 * w, -kRD + 46 + fold), v(std::cos(u * 30) * .42f, 0, 1), u, w);
        }
        for (int j = 0; j < k; ++j)
            for (int i = 0; i < n; ++i) {
                const uint32_t q = b + uint32_t(j * (n + 1) + i);
                m.face(q, q + 1, q + uint32_t(n) + 2, q + uint32_t(n) + 1);
            }
    }
    m.with({0x8A6A3A, .4f, 1, PLAIN}).tube({v(-440, 1046, -kRD + 44), v(440, 1046, -kRD + 44)}, 8, 8);
    return m;
}
Mesh table() {                                                       // its top at y 0, 760 wide
    Mesh m;
    m.with({0x7A4E2C, .34f, 0, PLAIN}).round(v(-380, -16, -160), v(380, 0, 190), 6);
    m.with({0x633C20, .42f, 0, PLAIN}).round(v(-350, -74, -140), v(350, -16, 160), 4, 1);
    for (int x : {-1, 1})
        for (int z : {0, 1})
            m.round(
                v(float(x) * 340 - 18, -kTop, z ? 130.f : -140.f), v(float(x) * 340 + 18, -16, z ? 166.f : -104.f), 5);
    m.with({0xC9C0A6, .9f, 0, CLOTH}).plate(0, 0, 1, 1, 0, 1, 0);
    return m;
}
Mesh lamp_stand() {
    Mesh m;
    m.with({0x3E6A6A, .25f, 0, PLAIN})
        .lathe({{0, 0}, {34, 0}, {36, 8}, {20, 18}, {26, 50}, {30, 80}, {18, 118}, {8, 130}, {7, 150}, {0, 150}}, 24);
    m.with({0x8A6A3A, .3f, 1, PLAIN}).lathe({{5, 148}, {5, 186}, {0, 186}}, 10);
    return m;
}
Mesh cal_back() {                                                   // a card with a picture, a tin strip, a nail; the picture from the middle up
    Mesh m;
    m.with({0xFFFFFF, .5f, 0, PRINT}).plate(-92, -318, 92, 0, 0, 3, 5);
    m.with({0x9AA0A4, .3f, 1, PLAIN}).box(v(-62, -152, 3), v(62, -140, 8));
    m.with({0x55585C, .3f, 1, PLAIN}).lathe({{0, 0}, {2.4f, 0}, {2.4f, 12}, {5, 12}, {5, 14}, {0, 14}}, 10);
    return m;
}
Mesh cal_block() {                                                  // what is left of the year; thinner every day (scaled in z)
    Mesh m;
    m.with({0xEFE9DA, .9f, 0, PLAIN, .9f}).box(v(-58, -300, 3), v(58, -146, 4));
    return m;
}
Mesh cal_page() {
    Mesh m;
    m.with({0xFFFFFF, .9f, 0, PAPER});
    const int n = 8;
    for (int i = 0; i < n; ++i) {                                   // the lower edge lifts a little: it has been thumbed
        const auto z = [](float t) { return 5 * t * t * t; };
        const float a = float(i) / n, b = float(i + 1) / n;
        m.quad(v(-58, -146 - 154 * b, z(b)), v(58, -146 - 154 * b, z(b) + 1.5f * b), v(58, -146 - 154 * a, z(a) + 1.5f * a), v(-58, -146 - 154 * a, z(a)), 0, a, 1, b);
    }
    return m;
}
Mesh alarm() {
    Mesh m;
    m.with({0x2F5D58, .28f, 0, PLAIN}).put(move(v(0, 34, 0)) * rx(1.5708f)).lathe({{0, -16}, {24, -16}, {30, -10}, {30, 12}, {27, 15}, {25, 12}, {0, 12}}, 32);
    m.with({0xC8B27A, .25f, 1, PLAIN});
    for (int s : {-1, 1}) {
        m.put(move(v(float(s) * 17, 64, 0)) * rz(float(s) * -.5f)).lathe({{0, 13}, {5, 12}, {11, 6}, {13, 0}, {12, 0}, {0, 9}}, 18);
        m.put(move(v(float(s) * 19, 6, 0)) * rz(float(s) * .5f)).lathe({{0, -8}, {3, -6}, {3, 8}, {0, 8}}, 10);
    }
    m.put(Mat()).tube({v(0, 63, 0), v(0, 78, 0)}, 1.6f, 6);
    m.round(v(-5, 74, -3), v(5, 82, 3), 2, 1);
    return m;
}
Mesh alarm_face() {
    Mesh m;
    m.with({0xF6F0DC, .6f, 0, PRINT}).plate(-24, 10, 24, 58, 12, 12.6f, 23.9f, 0, 10);
    return m;
}
Mesh lamp_shade() { Mesh m; m.with({0xF0DDB4, .9f, 0, CLOTH}).lathe({{78, 150}, {46, 244}}, 30); return m; }
Mesh dish() {
    Mesh m;
    m.with({0xD9DDE2, .18f, 0, PLAIN})
        .lathe({{0, 0}, {16, 0}, {18, 4}, {40, 13}, {41, 15}, {38, 14.5f}, {17, 6}, {0, 5}}, 32);
    m.with({0x2E5E8C, .2f, 0, PLAIN}).lathe({{33, 12.9f}, {36, 14.2f}}, 32);
    return m;
}
Mesh jar() {
    Mesh m;
    m.with({0xB8C4BE, .08f, 0, GLASS}).lathe({{17, 0}, {19, 3}, {19, 38}, {17, 42}}, 24);
    m.with({0x9AA69E, .1f, 0, PLAIN}).lathe({{0, 0}, {17, 0}, {17, 2}, {0, 2}}, 24);
    return m;
}
Mesh house_phone() {    // 86 x 92, a wedge; the receiver lies across its back
    Mesh m;
    m.with({0xD8D0BC, .38f, 0, PLAIN});
    m.put(rx(.16f)); m.round(v(-44, 0, -46), v(44, 20, 46), 7, 3);
    m.with({0x3A3C3E, .5f, 0, PLAIN}).put(rx(.16f) * move(v(0, 20, 16)) * rx(-1.5708f));
    m.plate(-28, -26, 28, 26, 0, .8f, 3, .3f);
    m.with({0xC4BCA6, .42f, 0, PLAIN}).put(rx(.16f));
    for (int s : {-1, 1}) m.round(v(float(s) * 34 - 11, 18, -44), v(float(s) * 34 + 11, 27, -20), 4);
    m.put(Mat());
    return m;
}
Mesh answer() {    // 100 x 24 x 74: a lid of smoked glass with a little cassette under it
    Mesh m;
    m.with({0x26292C, .42f, 0, PLAIN}).put(rx(.10f)).round(v(-52, 0, -38), v(52, 20, 38), 5, 3);
    m.with({0x14171A, .06f, 0, PLAIN})
        .put(rx(.10f) * move(v(-14, 20, -10)) * rx(-1.5708f))
        .plate(-30, -20, 30, 18, 0, 1.6f, 3, .5f);
    m.with({0x35393D, .5f, 0, GRILLE})
        .put(rx(.10f) * move(v(36, 20, -12)) * rx(-1.5708f))
        .plate(-12, -16, 12, 16, 0, .5f, 2);
    m.put(Mat());
    return m;
}
Mesh tv() {                                                          // a portable, 190 x 170 x 170; its front at z 85
    Mesh m;
    const Paint shell_{0x23262A, .45f, 0, PLAIN};
    m.with(shell_).round(v(-98, 8, 6), v(98, 180, 86), 9, 3);
    m.round(v(-80, 18, -76), v(80, 166, 20), 22, 3);
    m.with({0x15171A, .5f, 0, PLAIN}).plate(-88, 34, 88, 172, 84, 88, 9, 1.4f);
    m.with({0x3A3E44, .5f, 0, GRILLE}).plate(-86, 14, 20, 30, 85, 87.4f, 2, .3f);
    m.with({0x2C3036, .4f, 0, PLAIN}).plate(28, 14, 86, 30, 85, 87.6f, 2, .3f);
    for (int i = 0; i < 5; ++i)
        m.with({0xB8BCC0, .3f, 0, PLAIN}).round(v(34 + float(i) * 8, 19, 87), v(39 + float(i) * 8, 25, 89), 1, 1);
    m.with(shell_); for (int s : {-1, 1}) m.round(v(float(s) * 70 - 12, 0, 0), v(float(s) * 70 + 12, 10, 70), 3, 1);
    std::vector<V3> loop;                                            // the aerial that comes with it
    for (int i = 0; i <= 30; ++i) {
        const float a = 6.2831853f * float(i) / 30 - 1.5708f;
        loop.push_back(v(46 + 38 * std::cos(a) * .98f, 222 + 40 * std::sin(a), -20));
    }
    m.with(kPolished).tube(loop, 1.8f, 8);
    m.with(shell_).round(v(38, 176, -28), v(54, 188, -12), 3);
    return m;
}
Mesh video() {                                                       // the recorder under it, 214 x 30 x 150: a flap, six keys, a clock nobody has set
    Mesh m;
    m.with({0x17191C, .42f, 0, PLAIN}).round(v(-107, 3, -66), v(107, 30, 84), 3, 2);
    m.with({0x0C0D0F, .25f, 0, PLAIN}).plate(-96, 13, -8, 26, 84, 85.4f, 1.5f, .3f);
    m.with({0x2C3036, .4f, 0, PLAIN}).plate(2, 9, 48, 26, 84, 84.8f, 1.5f, .3f);
    for (int i = 0; i < 6; ++i) m.with({0x6A7076, .35f, 0, PLAIN}).round(v(54 + float(i % 3) * 15, i < 3 ? 18.f : 10.f, 83), v(66 + float(i % 3) * 15, i < 3 ? 23.f : 15.f, 86.5f), 1, 1);
    m.with({0x101214, .7f, 0, PLAIN}); for (int s : {-1, 1}) m.round(v(float(s) * 92 - 8, 0, -50), v(float(s) * 92 + 8, 4, 70), 1, 1);
    return m;
}
Mesh screen(float w, float h, float bulge) {                         // a tube's face, its middle at 0
    Mesh m;
    m.with({0x101211, .06f, 0, SCREEN});
    const int n = 16;
    for (int j = 0; j <= n; ++j) for (int i = 0; i <= n; ++i) {
        const float u = float(i) / n * 2 - 1, q = float(j) / n * 2 - 1, k = 1 - .035f * u * u * q * q;
        m.vertex(v(u * w * k, q * h * k, bulge * (1 - .5f * (u * u + q * q))), v(u * bulge / w, q * bulge / h, 1),
            float(i) / n, 1 - float(j) / n);
    }
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const uint32_t q = uint32_t(j * (n + 1) + i);
            m.face(q, q + 1, q + n + 2, q + n + 1);
        }
    return m;
}
Mesh remote() {                                                      // lies on its back: 26 x 74, its keys up
    Mesh m;
    m.with({0x1D1F22, .5f, 0, PLAIN}).round(v(-13, 0, -38), v(13, 7, 38), 3, 3);
    m.with({0x0C0D10, .1f, 0, PLAIN}).round(v(-9, 1.4f, -39.4f), v(9, 5.6f, -36), 1.4f);
    return m;
}
Mesh deck() {                                                        // the recorder: 250 x 128 x 56, its front at z 28
    Mesh m;
    const Paint body{0x3A3D42, .42f, 0, PLAIN}, silver{0xAEB2B6, .36f, 1, BRUSHED};
    m.with(body).round(v(-128, 0, -28), v(128, 128, 28), 9, 3);
    m.with(silver).plate(-122, 6, 122, 122, 26, 29.4f, 6, .8f);
    for (int s : {-1, 1}) {                                          // two loudspeakers
        m.with({0x1C1E20, .6f, 0, GRILLE}).put(move(v(float(s) * 84, 46, 29.2f)));
        m.plate(-33, -33, 33, 33, 0, 1.4f, 33, .8f, 10);
        m.with(kPolished).put(move(v(float(s) * 84, 46, 29.2f)) * rx(1.5708f));
        m.lathe({{36, 0}, {36, 2.4f}, {33.4f, 2.4f}, {33.4f, 0}}, 40, true);
    }
    m.put(Mat());
    m.with({0x101214, .5f, 0, PLAIN}).plate(-44, 14, 44, 76, 28, 30.2f, 4, .6f);    // the well of the cassette
    m.with({0x15171A, .3f, 0, PLAIN}).plate(-118, 88, 118, 116, 28, 30.6f, 3, .6f);    // the scale of the radio
    m.with({0xFFFFFF, .4f, 0, PRINT}).sheet(-112, 91, 70, 113, 30.8f);
    // The six keys lie along the top, the handle over them; the aerial.
    m.with({0x0E1012, .6f, 0, PLAIN}).box(v(-62, 126, -16), v(62, 129, 18));
    m.with(body); for (int s : {-1, 1}) m.round(v(float(s) * 118 - 7, 100, -8), v(float(s) * 118 + 7, 160, 8), 5);
    m.with({0x26282C, .7f, 0, PLAIN}).tube({v(-118, 158, 0), v(-110, 166, 0), v(110, 166, 0), v(118, 158, 0)}, 7, 10);
    m.with(kPolished).tube({v(116, 128, -20), v(178, 330, -26)}, 1.6f, 8);
    m.tube({v(116, 128, -20), v(140, 206, -22)}, 2.4f, 8);
    for (int s : {-1, 1})
        for (int z : {-1, 1})
            m.with(kRubber).round(
                v(float(s) * 104 - 8, -4, float(z) * 16 - 5), v(float(s) * 104 + 8, 3, float(z) * 16 + 5), 2, 1);
    return m;
}
Mesh front_door() {    // a brass plate with four bells, for beside the door
    Mesh m;
    m.with({0xC9A24A, .28f, .7f, PLAIN}).plate(214, 482, 270, 600, 0, 5, 4, 1);
    for (int i = 0; i < 4; ++i) {
        m.with({0xE8E4D8, .4f, 0, PLAIN}).put(move(v(232, 586 - float(i) * 29, 5)) * rx(1.5708f));
        m.lathe({{5.4f, 0}, {5.2f, 2.4f}, {0, 3.4f}}, 14);
    }
    m.put(Mat());
    return m;
}

// ---------------------------------------------------------------------------------------------------- the shop
constexpr float kSW = 720, kSH = 1240, kSD = 206;    // half its width, its height, how far it stands out: a bay
Mesh shop() {
    Mesh m;
    const Paint wood{0x1E3A5C, .30f, 0, PLAIN};
    m.with(wood);
    for (int s : {-1, 1}) m.box(v(float(s) * (kSW + 30) - 30, 0, 0), v(float(s) * (kSW + 30) + 30, kSH - 40, kSD));
    m.box(v(-kSW, 0, 0), v(kSW, 208, kSD)); m.box(v(-kSW - 60, kSH - 180, 0), v(kSW + 60, kSH - 40, kSD));
    m.with({0x5A625C, .6f, 1, PLAIN})
        .quad(v(-kSW - 90, kSH + 40, 0), v(-kSW - 90, kSH - 4, kSD + 96), v(kSW + 90, kSH - 4, kSD + 96),
            v(kSW + 90, kSH + 40, 0));
    m.put(move(v(0, 0, kSD))).with(wood);
    m.round(v(-kSW - 60, 0, 0), v(-kSW, kSH, 46), 6);
    m.round(v(kSW, 0, 0), v(kSW + 60, kSH, 46), 6);
    m.round(v(-kSW - 60, kSH - 180, 0), v(kSW + 60, kSH - 40, 40), 6);
    m.round(v(-kSW - 80, kSH - 44, 0), v(kSW + 80, kSH, 92), 8);
    m.round(v(-kSW, 0, 0), v(kSW, 210, 20), 6); m.round(v(-kSW, 204, -10), v(kSW, 226, 52), 6);
    for (int s : {-1, 1}) m.round(v(float(s) * 245 - 9, 220, 0), v(float(s) * 245 + 9, kSH - 176, 26), 4);
    for (int i = -3; i <= 3; ++i)
        m.with({0x17304E, .32f, 0, PLAIN}).plate(float(i) * 200 - 84, 40, float(i) * 200 + 84, 180, 19, 25, 3, 4);
    return m;
}
Mesh shop_back() {                                                   // what stands behind the glass; its own light
    Mesh m;
    const Paint felt{0x3C3F3A, .95f, 0, CLOTH, .8f}, card{0xCFC7B0, .8f, 0, PLAIN, .8f};
    m.with(card).box(v(-kSW, 210, 2), v(kSW, 655, 5));
    m.box(v(-kSW, 655, 2), v(kSW, kSH - 170, 92));    // the house's own pier stands behind it
    m.box(v(-kSW, 210, 2), v(-kSW + 5, kSH - 170, kSD)); m.box(v(kSW - 5, 210, 2), v(kSW, kSH - 170, kSD));
    m.with({0xD8D4C4, .8f, 0, PLAIN, .7f}).box(v(-kSW, kSH - 186, 2), v(kSW, kSH - 178, kSD));
    m.with(felt).box(v(-kSW, 206, 2), v(kSW, 226, kSD));
    m.with({0x7C2A24, .95f, 0, CLOTH, .8f}).round(v(-420, 440, 3), v(420, 452, kSD - 12), 4);
    for (int s : {-1, 1})
        for (int k = 0; k < 2; ++k)
            m.with({0x9A9E9C, .3f, 1, PLAIN})
                .put(move(v(float(s) * 414, 226, k ? 180.f : 20.f)))
                .lathe({{5, 0}, {5, 216}}, 10);
    m.put(Mat());
    // Boxes with nothing in them, and a stack of radios.
    for (int s : {-1, 1}) {
        m.with({s > 0 ? 0xB98A4Au : 0xC89A5Au, .85f, 0, PLAIN})
            .round(v(float(s) * 570 - 100, 440, 20), v(float(s) * 570 + 100, 590, 160), 4, 1);
        m.with({s > 0 ? 0x2A5A7Au : 0x7A3A2Au, .45f, 0, PLAIN})
            .round(v(float(s) * 560 - 70, 590, 40), v(float(s) * 560 + 70, 668, 120), 8);
        m.with({0x1C1E20, .6f, 0, GRILLE}).plate(float(s) * 560 - 60, 598, float(s) * 560 + 10, 660, 119, 121, 4);
        m.with(kPolished)
            .put(move(v(float(s) * 560 + 42, 634, 120)) * rx(1.5708f))
            .lathe({{13, 0}, {12, 7}, {0, 8}}, 20)
            .put(Mat());
    }
    m.with({0x8A5A30, .8f, 0, PLAIN}).box(v(-716, 430, 4), v(-440, 440, kSD - 20));
    m.box(v(440, 430, 4), v(716, 440, kSD - 20));
    return m;
}
Mesh big_tv() {                                                      // 250 x 220: the sort one needs two men for
    Mesh m;
    const Paint shell_{0x26282B, .4f, 0, PLAIN}, wood{0x5B3A22, .35f, 0, PLAIN};
    m.with(wood).round(v(-128, 0, -90), v(128, 212, 92), 7, 2);
    m.with(shell_).plate(-120, 8, 120, 204, 90, 98, 9, 2);
    m.with({0x3A3E44, .5f, 0, GRILLE}).plate(-112, 14, 40, 32, 97, 99, 2);
    for (int i = 0; i < 6; ++i)
        m.with({0xB8BCC0, .3f, 0, PLAIN}).round(v(52 + float(i) * 10, 20, 97), v(58 + float(i) * 10, 27, 100), 1, 1);
    return m;
}
}

V3 key_place(int i) { return {10 + (float(i % 3) - 1) * 17.5f, 22 - float(i / 3) * 12.4f, kFace + 1}; }
Mesh leaf(float t) {    // hinged at x 0, 88 wide, 124 high; flat to the right at 0, to the left at 1
    Mesh m;
    m.with({0xFFFFFF, .8f, 0, PAPER});
    const int n = 14;
    const float a = t * 3.14159265f, bend = std::sin(a) * .9f;
    float x = 0, y = 0;
    for (int i = 0; i <= n; ++i) {
        const float s = float(i) / n, dir = a - bend * (s - .3f) * (t < .5f ? 1.f : -1.f) * 1.2f;
        const V3 nn{-std::sin(dir), 0, std::cos(dir)};
        for (int j = 0; j <= 1; ++j) m.vertex(v(x, j ? 62.f : -62.f, y + .4f), nn, t < .5f ? s : 1 - s, j ? 0.f : 1.f);
        x += std::cos(dir) * 88 / n; y += std::sin(dir) * 88 / n;
    }
    for (int i = 0; i < n; ++i) { const uint32_t q = uint32_t(i * 2); m.face(q, q + 2, q + 3, q + 1); }
    return m;
}
Mesh cord(V3 a, V3 da, V3 b, V3 db, float slack, bool steel) {
    std::vector<V3> p;
    const float l = length(b - a) * .55f + slack;
    const V3 c = a + unit(da) * l, d = b + unit(db) * l;
    const int n = steel ? 72 : 120;
    for (int i = 0; i <= n; ++i) {
        const float t = float(i) / float(n), u = 1 - t;
        V3 q = a * (u * u * u) + c * (3 * u * u * t) + d * (3 * u * t * t) + b * (t * t * t);
        if (!steel) {
            const float w = t * float(n) * .9f, k = std::min(1.f, std::min(t, 1 - t) * 14) * 3.4f;
            q = q + v(std::cos(w) * k, std::sin(w) * k * .5f, std::sin(w) * k);
        }    // coiled
        p.push_back(q);
    }
    Mesh m;
    if (steel) m.with({0xA9ADAC, .30f, 1, PLAIN}).tube(p, 3.1f, 8, .22f);
    else m.with({0xD8D0BC, .4f, 0, PLAIN}).tube(p, 1.3f, 6);
    return m;
}
Mesh make(Id id) {
    Mesh m;
    switch (id) {
    case BOX: return shell();
    case BOX_DOOR: return door();
    case BOX_INSIDE: return inside();
    case BOX_SIGN: return box_sign(false);
    case BOX_SIDE_SIGN: return box_sign(true);
    case BOX_LAMP: return box_lamp();
    case BOX_SHADE: m.with({0, 1, 0, SHADE}); m.quad(v(-1, 0, 1), v(1, 0, 1), v(1, 0, -1), v(-1, 0, -1)); return m;
    case NOTICE: m.with({0xFFFFFF, .35f, 0, PAPER}); m.sheet(-.5f, -.5f, .5f, .5f, 0); return m;
    case POSTER: m.with({0xFFFFFF, .7f, 0, PAPER}); m.sheet(-.5f, -.5f, .5f, .5f, 0); return m;
    case ADVERT: m.with({0xFFFFFF, .75f, 0, PAPER}); m.sheet(-.5f, -.5f, .5f, .5f, 0); return m;
    case PHONE: return phone();
    case PHONE_FACE:
        m.with({0xB9BDBA, .46f, .42f, PRINT});
        m.sheet(-65, -91, 65, 91, kFace + .12f, 5.f / 140, 4.f / 190, 135.f / 140, 186.f / 190);
        return m;
    case PHONE_KEY:
        m.with({0xC4C8C6, .36f, .5f, PLAIN}).plate(-6.9f, -5.1f, 6.9f, 5.1f, -1, 3.0f, 2, .8f, 4);
        m.with({0xC4C8C6, .36f, .5f, PRINT}).sheet(-4.6f, -4.3f, 4.6f, 4.3f, 3.06f);
        return m;
    case PHONE_DISPLAY: m.with({0xFFFFFF, .1f, 0, LIT}).sheet(-34, -9, 34, 9, 0); return m;
    case PHONE_BUTTON:
        m.with({0x2A5A9A, .35f, 0, PLAIN})
            .put(rx(1.5708f))
            .lathe({{5.4f, -1}, {5.4f, 2.2f}, {4.4f, 3.2f}, {0, 3.4f}}, 20)
            .put(Mat());
        return m;
    case PHONE_FLAP:
        m.with(kPolished).round(v(-22, -34, -1), v(22, 0, 1.6f), .9f, 1);
        return m;    // hangs from its upper edge
    case PHONE_HOOK: m.with(kPolished).round(v(-6, -3, 0), v(6, 3, 12), 2.4f); return m;
    case RECEIVER: return receiver();
    case DIRECTORY: return directory();
    case LEAF: return leaf(0);
    case COIN: return round_coin(0);
    case COIN_SEVEN: return round_coin(7);
    case CARD:
        m.with({0xFFFFFF, .28f, 0, PAPER}).plate(-18.6f, -11.7f, 18.6f, 11.7f, -.2f, .2f, 1.4f, 0, 3, true);
        return m;
    case CASSETTE: return cassette();
    case REEL: return reel();
    case PENCIL: return pencil();
    case PAGER: return pager();
    case PAGER_FACE: m.with({0xFFFFFF, .2f, 0, PAPER}).sheet(-11.6f, -.9f, 11.6f, 7.8f, 4.3f); return m;
    case PAGER_KEY: m.with({0x5A6068, .5f, 0, PLAIN}).round(v(-2.6f, -1.6f, -1), v(2.6f, 1.6f, 1.2f), 1, 2); return m;
    case ROOM: return room();
    case ROOM_WALLS: return room_walls();
    case ROOM_CURTAIN: return curtain();
    case CAL_BACK: return cal_back();
    case CAL_BLOCK: return cal_block();
    case CAL_PAGE: return cal_page();
    case ALARM: return alarm();
    case ALARM_FACE: return alarm_face();
    case TABLE: return table();
    case LAMP_STAND: return lamp_stand();
    case LAMP_SHADE: return lamp_shade();
    case DISH: return dish();
    case JAR: return jar();
    case HOUSE_PHONE: return house_phone();
    case HOUSE_RECEIVER:
        m.add(receiver(), rz(1.5708f) * rx(0));
        for (auto& q : m.v) {
            const bool dark = q.c[0] < 40 && q.k[1] < 10;
            if (dark) {
                q.c[0] = 0xD8;
                q.c[1] = 0xD0;
                q.c[2] = 0xBC;
            }
        }
        return m;
    case HOUSE_KEY:
        m.with({0xEDE8DA, .4f, 0, PLAIN}).round(v(-5.4f, -1, -4.2f), v(5.4f, 3, 4.2f), 1.6f, 2);
        m.put(move(v(0, 3.06f, 0)) * rx(-1.5708f));
        m.with({0xEDE8DA, .4f, 0, PRINT}).sheet(-3.6f, -3.4f, 3.6f, 3.4f, 0).put(Mat());
        return m;
    case ANSWER: return answer();
    case ANSWER_LAMP:
        m.with({0xE02818, .3f, 0, LAMP}).round(v(-2.6f, 0, -2.6f), v(2.6f, 2.4f, 2.6f), 1.1f, 2);
        return m;
    case ANSWER_KEY: m.with({0xB8BCC0, .35f, 0, PLAIN}).round(v(-9, 0, -5), v(9, 3.4f, 5), 1.6f, 2); return m;
    case ANSWER_FIGURE:
        m.with({0xFFFFFF, .1f, 0, LIT}).put(rx(-1.5708f)).sheet(-11, -7, 11, 7, 0);
        m.put(Mat());
        return m;
    case TV: return tv();
    case VIDEO: return video();
    case VIDEO_CLOCK: m.with({0xFFFFFF, .3f, 0, LIT}).sheet(-19, -6, 19, 6, 0); return m;
    case TV_SCREEN: return screen(80, 62, 7);
    case REMOTE: return remote();
    case REMOTE_KEY: m.with({0x55595E, .7f, 0, PLAIN}).round(v(-2.8f, 0, -2.2f), v(2.8f, 1.8f, 2.2f), .9f, 2); return m;
    case DECK: return deck();
    case DECK_KEY: m.with({0xC2C6CA, .30f, 1, PLAIN}).round(v(-9.4f, -2, -13), v(9.4f, 8, 15), 2.4f, 2); return m;
    case DECK_LID:
        m.with({0x202428, .10f, 0, GLASS}).plate(-38, 0, 38, 52, 0, 2, 3, .5f, 3, true);
        m.with({0x3A3E44, .4f, 0, PLAIN}).round(v(-38, 46, -.5f), v(38, 54, 3.4f), 1.6f);
        return m;    // hinged at its lower edge
    case DECK_NEEDLE: m.with({0xE8421E, .4f, 0, LAMP}).box(v(-.7f, -10, 0), v(.7f, 10, .8f)); return m;
    case DECK_KNOB:
        m.with({0x9CA0A4, .3f, 1, BRUSHED}).put(rx(1.5708f)).lathe({{13, 0}, {13, 8}, {11.4f, 10}, {0, 10}}, 28);
        m.with({0x202224, .5f, 0, PLAIN}).put(Mat()).box(v(-.9f, 4, 9.8f), v(.9f, 11, 10.4f));
        return m;
    case DECK_COUNTER: m.with({0xFFFFFF, .3f, 0, PAPER}).sheet(-11, -4, 11, 4, 0); return m;
    case FRONT_DOOR: return front_door();
    case BELL_LABEL: m.with({0xFFFFFF, .7f, 0, PAPER}).sheet(-.5f, -.5f, .5f, .5f, 0); return m;
    case SHEET: m.with({0xFFFFFF, .85f, 0, PAPER}).sheet(-.5f, -.5f, .5f, .5f, 0); return m;
    case SHOP: return shop();
    case SHOP_GLASS:
        m.with({0xA8B8AC, .05f, 0, GLASS});
        m.quad(
            v(-kSW, 222, kSD + 10), v(kSW, 222, kSD + 10), v(kSW, kSH - 176, kSD + 10), v(-kSW, kSH - 176, kSD + 10));
        return m;
    case SHOP_SIGN:
        m.with({0xFFFFFF, .35f, 0, LIT}).sheet(-kSW - 40, kSH - 172, kSW + 40, kSH - 50, kSD + 42);
        return m;
    case SHOP_PAD:
        m.with({0xD8D6CC, .5f, 0, PLAIN}).plate(-44, -58, 44, 58, 0, 3, 6, 1);
        m.with({0xFFFFFF, .5f, 0, PRINT}).sheet(-42, -56, 42, 56, 3.1f);
        return m;
    case SHOP_BACK: return shop_back();
    case BIG_TV: return big_tv();
    case BIG_SCREEN: return screen(108, 82, 9);
    case NAME_PLATE:
        m.with({0xFFFFFF, .5f, 0, PAPER});
        for (int s : {0, 1}) {
            m.put(ry(3.14159f * float(s)));
            m.sheet(-160, 0, 160, 54, 4);
        }
        m.put(Mat());
        m.with({0x2A2C2C, .5f, 0, PLAIN}).box(v(-162, -2, -3.6f), v(162, 56, 3.6f));
        return m;
    case POST:
        m.with({0x26302C, .5f, 0, PLAIN});
        for (int s : {-1, 1}) {
            m.put(move(v(float(s) * 140, 0, -7)));
            m.lathe({{0, -30}, {8, -30}, {8, 330}, {0, 334}}, 10);
        }
        m.put(Mat());
        return m;
    default: return m;
    }
}
} }
