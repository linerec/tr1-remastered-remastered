// The gallery's furniture: stands, cases, dust sheets, picture lamps, the counter, the lamp table, frames and plates.
#include "dagger_play_cut.h"
#include "museum.h"
#include <array>
#include <cwchar>

namespace trmod { namespace museum {
using kit::Mesh;
using kit::Paint;
using kit::move;
using kit::rx;
using kit::ry;
using kit::rz;
namespace {
constexpr float pi = 3.14159265f;
const Paint oak{0x8a5230, .34f, 0, WOOD}, deep{0x5e331d, .40f, 0, WOOD}, brass{0xc79a4b, .28f, 1}, old{0x8f6b32, .42f, 1},
    felt{0x2b3a33, .95f, 0, kit::CLOTH}, linen{0xcfc4ad, .93f, 0, kit::CLOTH}, glass{0xffffff, .05f, 0, kit::GLASS},
    gilt{0xb98a3d, .40f, .9f}, black{0x17120f, .6f}, iron{0x2a2a2c, .5f, .7f};

float hash(float a, float b) { const float s = std::sin(a * 127.1f + b * 311.7f) * 43758.5453f; return s - std::floor(s); }
float noise(float x, float y) {
    const float i = std::floor(x), j = std::floor(y);
    float f = x - i, h = y - j;
    f *= f * (3 - 2 * f); h *= h * (3 - 2 * h);
    return (hash(i, j) * (1 - f) + hash(i + 1, j) * f) * (1 - h) + (hash(i, j + 1) * (1 - f) + hash(i + 1, j + 1) * f) * h;
}

// A moulding run round a rectangle: the profile (how far out, how high) carried over the four mitres.
void moulding(Mesh& m, float w, float d, const std::vector<V3>& line, const Paint& paint) {
    m.with(paint);
    for (size_t k = 0; k + 1 < line.size(); ++k) {
        const V3 a = line[k], b = line[k + 1];
        const float aw = w * .5f + a.x, ad = d * .5f + a.x, bw = w * .5f + b.x, bd = d * .5f + b.x;
        m.quad({-aw, a.y, ad}, {aw, a.y, ad}, {bw, b.y, bd}, {-bw, b.y, bd});
        m.quad({aw, a.y, -ad}, {-aw, a.y, -ad}, {-bw, b.y, -bd}, {bw, b.y, -bd});
        m.quad({aw, a.y, ad}, {aw, a.y, -ad}, {bw, b.y, -bd}, {bw, b.y, bd});
        m.quad({-aw, a.y, -ad}, {-aw, a.y, ad}, {-bw, b.y, bd}, {-bw, b.y, -bd});
    }
}
// A sunk panel in a front: bevels into the wood, its field standing up again.
void panel(Mesh& m, float x0, float y0, float x1, float y1, float z, int lod) {
    if (lod > 1) return;
    const auto ring = [&](float a, float za, float b, float zb, const Paint& p) {
        m.with(p);
        m.quad({x0 + a, y0 + a, za}, {x1 - a, y0 + a, za}, {x1 - b, y0 + b, zb}, {x0 + b, y0 + b, zb});
        m.quad({x1 - a, y1 - a, za}, {x0 + a, y1 - a, za}, {x0 + b, y1 - b, zb}, {x1 - b, y1 - b, zb});
        m.quad({x1 - a, y0 + a, za}, {x1 - a, y1 - a, za}, {x1 - b, y1 - b, zb}, {x1 - b, y0 + b, zb});
        m.quad({x0 + a, y1 - a, za}, {x0 + a, y0 + a, za}, {x0 + b, y0 + b, zb}, {x0 + b, y1 - b, zb});
    };
    Paint shade = deep;
    shade.open = .45f;
    ring(0, z + .5f, 5, z + 5, oak);
    ring(5, z + 5, 11, z + 1, shade);
    ring(11, z + 1, 17, z + .6f, shade);
    ring(17, z + .6f, 34, z + 4, oak);
    m.with(oak).sheet(x0 + 34, y0 + 34, x1 - 34, y1 - 34, z + 4);
}
void joinery(Mesh& m, float w, float d, float h, int across, int deepwise, int lod) {
    const float bw = w - 36, bd = d - 36;
    m.put({}).with(oak).box({-bw * .5f, 50, -bd * .5f}, {bw * .5f, h - 34, bd * .5f});
    moulding(m, bw, bd, {{20, 0, 0}, {20, 44, 0}, {17, 50, 0}, {11, 55, 0}, {9, 62, 0}, {3, 70, 0}, {0, 72, 0}}, deep);
    moulding(m, bw, bd, {{0, h - 58, 0}, {4, h - 52, 0}, {5, h - 44, 0}, {13, h - 34, 0}, {15, h - 28, 0}, {26, h - 21, 0},
        {27, h - 9, 0}, {24, h - 2, 0}, {19, h, 0}}, oak);
    m.with(oak).quad({-bw * .5f - 19, h, bd * .5f + 19}, {bw * .5f + 19, h, bd * .5f + 19}, {bw * .5f + 19, h, -bd * .5f - 19},
        {-bw * .5f - 19, h, -bd * .5f - 19});
    if (!lod) moulding(m, bw, bd, {{27.6f, h - 18, 0}, {27.8f, h - 15, 0}, {27.6f, h - 12, 0}}, brass);
    const auto side = [&](float length, float out, int n) {
        const float one = (length - 24) / float(n);
        for (int k = 0; k < n; ++k) panel(m, -length * .5f + 20 + one * float(k), 92, -length * .5f + 4 + one * float(k + 1), h - 74, out, lod);
    };
    side(bw, bd * .5f, across);
    m.put(ry(pi)); side(bw, bd * .5f, across);
    m.put(ry(pi * .5f)); side(bd, bw * .5f, deepwise);
    m.put(ry(-pi * .5f)); side(bd, bw * .5f, deepwise);
    m.put({});
}
// The brass of a case: posts, rails, small feet at the corners.
void cage(Mesh& m, float w, float d, float h, float y, int lod) {
    const float x = w * .5f, z = d * .5f, r = 4.2f;
    for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) {
        m.put(move({a * x, y, b * z})).with(brass);
        if (lod < 2) m.round({-r, 0, -r}, {r, h, r}, 1.6f, lod ? 1 : 2);
        else m.box({-r, 0, -r}, {r, h, r});
        if (!lod) {
            m.with(old).lathe({{0, 0}, {11, 0}, {11, 3}, {8, 7}, {6, 8}}, 14);
            m.put(move({a * x, y + h, b * z})).with(brass).lathe({{5, -1}, {6.4f, 1}, {6, 4}, {3.4f, 7}, {0, 8}}, 14);
        }
    }
    m.put(move({0, y, 0})).with(brass);
    for (float yy : {3.5f, h - 3.5f}) {
        for (float b : {-1.f, 1.f}) m.box({-x, yy - 3.2f, b * z - 3.2f}, {x, yy + 3.2f, b * z + 3.2f});
        for (float a : {-1.f, 1.f}) m.box({a * x - 3.2f, yy - 3.2f, -z}, {a * x + 3.2f, yy + 3.2f, z});
    }
    m.put({});
}
void panes(Mesh& m, float w, float d, float h, float y) {
    const float x = w * .5f - 1, z = d * .5f - 1;
    m.put(move({0, y, 0})).with(glass);
    m.quad({-x, 4, z}, {x, 4, z}, {x, h - 4, z}, {-x, h - 4, z});
    m.quad({x, 4, -z}, {-x, 4, -z}, {-x, h - 4, -z}, {x, h - 4, -z});
    m.quad({x, 4, z}, {x, 4, -z}, {x, h - 4, -z}, {x, h - 4, z});
    m.quad({-x, 4, -z}, {-x, 4, z}, {-x, h - 4, z}, {-x, h - 4, -z});
    m.quad({-x, h - 4, z}, {x, h - 4, z}, {x, h - 4, -z}, {-x, h - 4, -z});
    m.put({});
}
// Linen thrown over a stand and its case. It lies on the top, breaks at the edges and falls in folds that open downwards.
void dust(Mesh& m, int lod) {
    const int around = lod == 0 ? 168 : lod == 1 ? 84 : 42, down = lod == 0 ? 34 : lod == 1 ? 18 : 9;
    const float top = kStand + 302, foot = 128;
    std::vector<V3> p;
    std::vector<float> dark;
    const auto at = [&](int k, int j) -> V3 {
        const float a = 2 * pi * float(k) / float(around), t = float(j) / float(down);
        const float c = std::cos(a), s = std::sin(a);
        // The square of the case, softened; then the wider square of the stand's cornice.
        const float square = std::pow(std::pow(std::abs(c), 5.f) + std::pow(std::abs(s), 5.f), -.2f);
        const float n = noise(c * 2.1f + 7, s * 2.1f + 3), q = noise(c * 5 + 1, s * 5 + 9);
        if (t < .30f) {                                  // on the glass: it sags between the rails
            const float f = t / .30f;
            return {c * square * 156 * f, top + 4 - 9 * std::sin(f * pi) * (.6f + .4f * n) + 3 * (n - .5f) * f, s * square * 126 * f};
        }
        const float f = (t - .30f) / .70f, hem = foot + 96 * (n - .35f) - 70 * std::pow(std::abs(std::sin(2 * a)), 3.f);
        const float y = top - (top - hem) * f;
        const float folds = std::sin(a * 9 + 3.1f * n + 1.3f * std::sin(a * 2)) * .62f + std::sin(a * 17 + 5 * q) * .38f;
        const float corner = std::pow(std::abs(std::sin(2 * a)), 2.f);
        const float rest = y < kStand + 10 ? 1.f : (top - y) / (top - kStand - 10);         // 0 at the case, 1 at the cornice
        const float wide = 160 + (252 - 160) * std::pow(rest, 2.2f), dw = 130 + (218 - 130) * std::pow(rest, 2.2f);
        const float out = 1 + (.035f + .10f * f) * folds + .11f * corner * f;
        return {c * square * wide * out, y, s * square * dw * out};
    };
    for (int j = 0; j <= down; ++j) for (int k = 0; k <= around; ++k) p.push_back(at(k, j));
    m.put({}).with(linen);
    const auto id = [&](int k, int j) { return p[size_t(j * (around + 1) + k)]; };
    const uint32_t base = uint32_t(m.v.size());
    for (int j = 0; j <= down; ++j) for (int k = 0; k <= around; ++k) {
        const V3 u = id((k + 1) % around, j) - id((k + around - 1) % around, j), v = id(k, j < down ? j + 1 : j) - id(k, j ? j - 1 : 0);
        V3 n = j ? kit::unit(kit::cross(u, v)) : V3{0, 1, 0};
        if (n.y < -.2f || (std::abs(n.y) < .2f && n.x * id(k, j).x + n.z * id(k, j).z < 0)) n = n * -1.f;
        const float a = 2 * pi * float(k) / float(around), t = float(j) / float(down);
        const float fold = std::sin(a * 9 + 3.1f * noise(std::cos(a) * 2.1f + 7, std::sin(a) * 2.1f + 3) + 1.3f * std::sin(a * 2));
        Paint q = linen;
        q.open = t < .30f ? 1.f : .72f + .28f * fold * std::min(1.f, (t - .3f) * 4);
        m.with(q).vertex(id(k, j), n, float(k) / float(around), t);
    }
    for (int j = 0; j < down; ++j) for (int k = 0; k < around; ++k) {
        const uint32_t a = base + uint32_t(j * (around + 1) + k), b = a + uint32_t(around) + 1;
        m.face(b, b + 1, a + 1, a);
    }
}
// A picture lamp on a swan's neck: brass, its shade open downwards, the bulb inside.
void arm(Mesh& m, int lod) {
    const int n = lod == 0 ? 28 : lod == 1 ? 16 : 9;
    m.put(rx(pi * .5f)).with(brass).lathe({{0, 0}, {30, 0}, {30, 5}, {24, 9}, {12, 12}, {8, 16}, {0, 16}}, n);
    std::vector<V3> neck;
    const int steps = lod == 0 ? 22 : 11;
    for (int k = 0; k <= steps; ++k) {
        const float a = pi * 1.02f * float(k) / float(steps);
        neck.push_back({0, 6 + 92 * std::sin(a) * .92f, 14 + 118 - 118 * std::cos(a)});
    }
    m.put({}).with(brass).tube(neck, 6.2f, lod ? 7 : 12);
    const Mat head = move(neck.back()) * rx(-.10f);
    m.put(head).with(brass).lathe({{0, 10}, {9, 9}, {12, 2}, {13, -8}, {24, -16}, {58, -40}, {73, -62}, {75, -70}, {72, -70}, {56, -44},
        {22, -20}, {0, -14}}, n);
    Paint white{0xfff1cf, .7f, 0, kit::LAMP};
    m.put(head * move({0, -46, 0})).with(white).lathe({{0, -22}, {13, -17}, {18, -4}, {15, 10}, {8, 22}, {0, 24}}, lod ? 10 : 18);
    m.put({});
}
void counter(Mesh& m, int lod) {
    joinery(m, 372, 3.72f * 1024, kCounter, 1, 7, lod);
    m.put({}).with(felt).box({-150, kCounter, -1880}, {150, kCounter + 3, 1880});
}
void bench(Mesh& m, int lod) {
    const float w = kGlassW * .5f, d = kGlassD * .5f, h = 391;
    for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) {
        m.put(move({a * (w + 12), 0, b * (d + 12)})).with(oak)
            .lathe({{0, 0}, {11, 0}, {15, 8}, {15, 20}, {10, 30}, {13, 60}, {19, 180}, {21, 250}, {16, 262}, {21, 270}, {21, 284}, {15, 292},
                {15, 300}}, lod ? 10 : 20);
        m.with(oak).box({-20, 298, -20}, {20, h, 20});
        if (!lod) m.with(brass).lathe({{0, 0}, {12.5f, 0}, {13.5f, 3}, {15.6f, 9}, {15.6f, 16}, {15, 18}}, 20);
    }
    m.put({}).with(oak);
    for (float b : {-1.f, 1.f}) m.box({-w, 308, b * (d + 14) - 9}, {w, h - 4, b * (d + 14) + 9});
    for (float a : {-1.f, 1.f}) m.box({a * (w + 14) - 9, 308, -d}, {a * (w + 14) + 9, h - 4, d});
    m.with(black).box({-w, 306, -d}, {w, 312, d});
    moulding(m, kGlassW, kGlassD, {{0, h - 9, 0}, {0, h + 3, 0}, {3, h + 5, 0}, {9, h + 5, 0}, {12, h + 2, 0}, {12, h - 3, 0}}, brass);
    moulding(m, kGlassW, kGlassD, {{12, h - 2, 0}, {34, h - 2, 0}, {40, h - 6, 0}, {40, h - 16, 0}, {34, h - 22, 0}, {22, h - 24, 0}}, oak);
    // A drawer with two pulls, the flex and its switch.
    panel(m, -w * .62f, 316, w * .62f, h - 14, d + 23, lod);
    for (float x : {-80.f, 80.f}) {
        m.put(move({x, 350, d + 28})).with(brass).lathe({{0, -4}, {6, -4}, {6, 0}, {0, 0}}, 10);
        m.tube({{-24, 6, 0}, {-22, -4, 10}, {-12, -10, 13}, {12, -10, 13}, {22, -4, 10}, {24, 6, 0}}, 2.6f, lod ? 6 : 10);
    }
    m.put({}).with(black).tube({{w + 23, 330, 0}, {w + 30, 250, 6}, {w + 34, 120, 14}, {w + 40, 14, 20}, {w + 70, 4, 10}, {w + 160, 3, -40}}, 3, 7);
    m.with(old).round({w + 23, 344, -14}, {w + 31, 372, 14}, 3, 2);
    m.with(black).round({w + 30, 352, -4}, {w + 40, 366, 4}, 2, 1);
}
void picture_frame(Mesh& m, int lod) {
    const float w = kPaintW * .5f, h = kPaintH * .5f;
    const auto rail = [&](float a, float z, float b, float zz, const Paint& p) {
        m.with(p);
        m.quad({-w - a, -h - a, z}, {w + a, -h - a, z}, {w + b, -h - b, zz}, {-w - b, -h - b, zz});
        m.quad({w + a, h + a, z}, {-w - a, h + a, z}, {-w - b, h + b, zz}, {w + b, h + b, zz});
        m.quad({w + a, -h - a, z}, {w + a, h + a, z}, {w + b, h + b, zz}, {w + b, -h - b, zz});
        m.quad({-w - a, h + a, z}, {-w - a, -h - a, z}, {-w - b, -h - b, zz}, {-w - b, h + b, zz});
    };
    static const float line[][3] = {{66, 0, 0}, {66, 30, 0}, {62, 38, 0}, {52, 40, 1}, {47, 34, 1}, {40, 30, 2}, {24, 22, 2}, {16, 20, 0},
        {12, 22, 1}, {5, 21, 1}, {0, 13, 1}, {-2, 12, 1}};
    for (size_t k = 0; k + 1 < sizeof line / sizeof *line; ++k) {
        if (lod > 1 && k % 2) continue;
        const auto& a = line[k]; const auto& b = line[lod > 1 ? std::min(k + 2, sizeof line / sizeof *line - 1) : k + 1];
        rail(a[0], a[1], b[0], b[1], a[2] == 0 ? deep : a[2] == 1 ? gilt : Paint{0x7a4a22, .4f, .25f, WOOD});
    }
}
void writing(Mesh& m) {                                  // a brass plate: what is engraved on it is drawn over it (museum_gl.inl)
    m.put({}).with(brass).plate(-79, -41, 79, 41, 0, 4, 5, 1.2f);
    for (float x : {-73.f, 73.f}) for (float y : {-35.f, 35.f}) m.put(move({x, y, 4}) * rx(pi * .5f)).with(old).lathe({{3.4f, 0}, {3, 1}, {0, 1.4f}}, 10);
    m.put({});
}
void base(Mesh& m, float w, float d, float h, int lod) {              // for the large things: low, black, a step to stand off
    m.put({}).with(black).round({-w * .5f, 0, -d * .5f}, {w * .5f, h, d * .5f}, 5, lod ? 1 : 2);
}
}  // namespace

Spot region_spot(int n) {
    static const float b = 1024, off = 236;
    if (n < 4) return {kX1 - off, (42.95f - 1.6f * float(n)) * b, East, kStand};
    if (n < 9) return {(42.6f - 1.55f * float(n - 4)) * b, kZ0 + off, South, kStand};
    return {kX0 + off, (38.2f + 1.6f * float(n - 9)) * b, West, kStand};
}
Spot thing_spot(int n) {
    // Along the counter from the door: orrery, compass, hand, clay, amber, cast, stone. Under the north wall: the large ones.
    static const Spot at[kThings] = {
        {38.05f * 1024, kZ1 - 250, North, kStand},       // helmet
        {39.5f * 1024, 43.62f * 1024, West, kCounter},   // orrery
        {39.5f * 1024, 42.46f * 1024, West, kCounter},   // hand
        {39.5f * 1024, 41.94f * 1024, West, kCounter},   // clay
        {40.95f * 1024, kZ1 - 250, North, kStand},       // mask
        {39.5f * 1024, 43.02f * 1024, West, kCounter},   // compass
        {42.3f * 1024, kZ1 - 250, North, kStand},        // jar
        {39.5f * 1024, kZ1 - 330, North, 40},            // crate
        {39.5f * 1024, 41.44f * 1024, West, kCounter},   // amber
        {39.5f * 1024, 40.94f * 1024, West, kCounter},   // cast
        {36.5f * 1024, kZ1 - 300, North, 92},            // figurehead
        {39.5f * 1024, 40.42f * 1024, West, kCounter}};  // stone
    return at[n];
}
const Thing& thing(int n) { return n < 6 ? things_a[n] : things_b[n - 6]; }
Mat frame(V3 t, Side side) {
    Mat a;
    const float x[4] = {0, 0, -1, 1}, z[4] = {-1, 1, 0, 0};              // where "right" goes
    const float ox[4] = {-1, 1, 0, 0}, oz[4] = {0, 0, 1, -1};            // and "towards the room"
    const int s = int(side);
    a.m[0][0] = x[s]; a.m[0][1] = 0; a.m[0][2] = ox[s];
    a.m[1][0] = 0; a.m[1][1] = -1; a.m[1][2] = 0;
    a.m[2][0] = z[s]; a.m[2][1] = 0; a.m[2][2] = oz[s];
    a.t = t;
    return a;
}
Mat table() { return frame({39.5f * 1024, kFloor - 391, 38.98f * 1024}, South); }

void furnish(Part part, int lod, Mesh& m) {
    switch (part) {
    case Stand:
        joinery(m, 430, 370, kStand, 1, 1, lod);
        m.put({}).with(felt).box({-168, kStand, -138}, {168, kStand + 3, 138});
        break;
    case Case: cage(m, 344, 284, 300, kStand + 1, lod); break;
    case CaseGlass: panes(m, 344, 284, 300, kStand + 1); break;
    case Dust: dust(m, lod); break;
    case Arm: arm(m, lod); break;
    case Counter: counter(m, lod); break;
    case CounterGlass:                                   // a dome's worth of case over each thing on the counter: posts and panes in one
        break;
    case Bench: bench(m, lod); break;
    case BenchGlass:
        m.put({}).with({0xf6ead0, .5f, 0, kit::LAMP}).box({-kGlassW * .5f, 384, -kGlassD * .5f}, {kGlassW * .5f, 391, kGlassD * .5f});
        break;
    case Frame: picture_frame(m, lod); break;
    case Canvas: m.put({}).with({0xffffff, .5f, 0, kit::PRINT}).sheet(-kPaintW * .5f, -kPaintH * .5f, kPaintW * .5f, kPaintH * .5f, 13); break;
    case Plate: writing(m); break;
    case Base: base(m, 1, 1, 1, lod); break;
    default: break;
    }
}

namespace {
// The three pieces of one gold thing that was never meant to be apart, and what came back from the island.
void lobe(Mesh& m, int lod, float turn) {
    const Paint gold{0xe0ae46, .24f, 1, CAST}, worn{0x9a6a24, .45f, 1, CAST, .5f};
    const int n = lod ? 14 : 34;
    m.put(move({0, 96, 0}) * ry(turn) * rx(pi * .5f - .22f)).with(gold)
        .lathe({{20, -12}, {34, -15}, {60, -15}, {72, -9}, {76, 0}, {72, 9}, {60, 15}, {34, 15}, {20, 12}, {15, 0}, {20, -12}}, n);
    for (int k = 0; k < 9; ++k) {
        const float a = 2 * pi * float(k) / 9;
        const V3 c{std::cos(a) * 48, 15, std::sin(a) * 48};
        m.with(worn).tube({c + V3{0, 0, 0}, {std::cos(a + .28f) * 60, 17, std::sin(a + .28f) * 60}, {std::cos(a + .5f) * 68, 11, std::sin(a + .5f) * 68}},
            2.6f, lod ? 4 : 7);
    }
    m.with({0x3b8d7c, .12f, .1f}).lathe({{0, 21}, {7, 20}, {12, 16}, {14, 10}}, lod ? 10 : 22);
    // The broken edge: three pins that fit nothing here.
    for (float a : {-.5f, 0.f, .5f}) m.with(gold).tube({{std::cos(a) * 74, 0, std::sin(a) * 74}, {std::cos(a) * 92, 0, std::sin(a) * 92}}, 4, lod ? 6 : 12);
    m.put({}).with(brass).tube({{-40, 3, 26}, {-30, 40, 20}, {-34, 62, 12}}, 3, 8).tube({{40, 3, 26}, {30, 40, 20}, {34, 62, 12}}, 3, 8)
        .tube({{0, 3, -40}, {0, 60, -22}, {0, 84, -14}}, 3, 8);
}
}
// Mr Shen's dragon, home from its last performance: eleven plates of pierced hide on two loops of thread between brass posts, the rods
// laid down before it. Part 0 the posts, 1 the hide (its sheet: hide(), whose holes are holes).
void dragon(int part, int lod, Mesh& m) {
    const int n = lod ? 6 : 12;
    const auto spine = [](float t) { return V3{-112 + 206 * t, 160 + 42 * std::sin(t * 6.1f + 2.4f) * (1 - .25f * t), 0}; };
    if (!part) {
        m.put({}).with({0x24160f, .45f, 0, WOOD}).box({-150, 3, -34}, {150, 15, 34});
        for (float x : {-126.f, 126.f}) {
            m.put(move({x, 15, 0})).with(brass).lathe({{0, 0}, {13, 0}, {13, 4}, {6, 8}, {3.2f, 14}, {3.2f, 262}, {6, 268}, {3, 276}, {0, 279}}, n);
        }
        m.put({}).with(brass).tube({{-126, 271, 0}, {126, 271, 0}}, 2.4f, n);
        for (float t : {.2f, .8f}) m.with({0xd9c49a, .8f, 0, kit::SHADE}).tube({{spine(t).x, 271, 0}, {spine(t).x, spine(t).y + 6, 1}}, .55f, 4);
        for (int k = 0; k < 3; ++k) {                    // the rods, their grips worn pale
            const float z = 17 + 6.f * float(k), a = .035f * float(k - 1);
            m.with({0x1d120d, .5f, 0, kit::SHADE}).tube({{-118, 18.5f, z}, {60, 18.5f, z + 178 * a}}, 1.5f, 5);
            m.with({0xa97545, .5f, 0, WOOD}).tube({{60, 18.5f, z + 178 * a}, {118, 18.5f, z + 236 * a}}, 3.1f, 6);
        }
        return;
    }
    m.with({0xffffff, .5f, 0, kit::PRINT});
    const auto plate = [&](int cell, float x, float y, float w, float h, float turn, float z) {
        const float c = std::cos(turn), s = std::sin(turn), u = float(cell % 4) * .25f, v = float(cell / 4) * .25f;
        const auto at = [&](float a, float b) { return V3{x + a * c - b * s, y + a * s + b * c, z}; };
        const V3 p[4] = {at(-w, -h), at(w, -h), at(w, h), at(-w, h)};
        const float t[4][2] = {{u, v + .25f}, {u + .25f, v + .25f}, {u + .25f, v}, {u, v}};
        const uint32_t from = uint32_t(m.v.size());
        for (int i = 0; i < 4; ++i) m.vertex(p[i], {0, 0, 1}, t[i][0], t[i][1]);
        m.tri(from, from + 1, from + 2); m.tri(from, from + 2, from + 3);
    };
    constexpr int links = 10;
    for (int k = 0; k <= links; ++k) {
        const float t = float(k) / links;
        const V3 p = spine(t), q = spine(t + .02f);
        const float turn = std::atan2(q.y - p.y, q.x - p.x), r = 24 + 6 * std::sin(t * 3.0f);
        if (k == 3 || k == 7) plate(3, p.x + 5, p.y - 24, 17, 19, -.12f + .07f * float(k), .5f * float(k) + .3f);
        plate(k ? 1 : 2, p.x, p.y, r, .87f * r, turn, .5f * float(k));
        if (k == 6) plate(4, p.x, p.y, 8, 8, 0, .5f * float(k) + .25f);
    }
    const V3 h = spine(1.06f);
    plate(0, h.x + 17, h.y + 8, 46, 46, .10f, .5f * links + .5f);
}
// The winged one of the wreck: gilt bronze, a foot and a half high, under the sea for longer than anybody has said. Three pairs of wings, one raised
// over the head, one spread, one folded down before the robe. The gold is worn where the sand ran over it and green in every fold.
namespace winged_ {
constexpr float kFoot = 14;
inline uint32_t mix_(uint32_t a, uint32_t b, float t) {
    uint32_t o = 0;
    for (int k = 0; k < 24; k += 8) o |= uint32_t(std::lround(float(a >> k & 255) * (1 - t) + float(b >> k & 255) * t)) << k;
    return o;
}
float bump(float x, float at, float wide) { const float d = (x - at) / wide; return std::exp(-d * d); }
float ease(float a, float b, float x) { const float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
// A closed surface over angle and height: the point is a function, the normals come from its neighbours, the patina from how deep a place lies.
template <class F> void turned(Mesh& m, int around, int up, F at, float wear) {
    std::vector<uint32_t> id(size_t(around + 1) * size_t(up + 1));
    for (int j = 0; j <= up; ++j) for (int i = 0; i <= around; ++i) {
        const float u = float(i % around) / float(around), v = float(j) / float(up), e = 1.f / float(around), g = .5f / float(up);
        const V3 p = at(u, v), a = at(u + e, v) - at(u - e, v), b = at(u, std::min(1.f, v + g)) - at(u, std::max(0.f, v - g));
        const V3 n = kit::unit(kit::cross(a, b));
        // Hollow: the neighbours stand farther out than this place does.
        const V3 round = (at(u + 2 * e, v) + at(u - 2 * e, v)) * .5f - p;
        const float deep = std::min(1.f, std::max(0.f, kit::dot(round, n) * .55f + wear));
        m.with({mix_(0xd6a549, 0x3f7a69, deep), .27f + .5f * deep, 1 - .8f * deep, deep > .6f ? STONE : CAST, 1 - .35f * deep});
        id[size_t(j) * size_t(around + 1) + size_t(i)] = m.vertex(p, n, float(i) / float(around), v);
    }
    for (int j = 0; j < up; ++j) for (int i = 0; i < around; ++i) {
        const size_t k = size_t(j) * size_t(around + 1) + size_t(i), l = k + size_t(around + 1);
        m.face(id[k], id[k + 1], id[l + 1], id[l]);
    }
}
// One feather: a blade with a quill, thin at both edges, full below its middle and rounded at the end; it bends along `sag` and curls back at the tip.
void feather(Mesh& m, V3 root, V3 along, V3 face, float length, float width, float sag, float green, int steps) {
    along = kit::unit(along); V3 side = kit::unit(kit::cross(face, along)); face = kit::unit(kit::cross(along, side));
    std::vector<std::array<uint32_t, 5>> front(size_t(steps + 1)), back(size_t(steps + 1));
    for (int j = 0; j <= steps; ++j) {
        const float t = float(j) / float(steps), w = width * std::pow(std::sin(pi * std::min(.985f, .16f + .84f * std::pow(t, .86f))), .55f) * (t > .985f ? .35f : 1.f);
        const V3 c = root + along * (length * t) - V3{0, sag * t * t, 0} + face * (length * (.035f * std::sin(pi * t) - .05f * t * t));
        const float notch = .10f * width * std::sin(26 * t + length);
        for (int k = 0; k < 5; ++k) {
            const float s = float(k - 2) / 2, out = s * (w + (k == 0 || k == 4 ? notch * t : 0)), high = 1.7f * (1 - std::fabs(s)) + (k == 2 ? .9f * (1 - t) : 0);
            const V3 p = c + side * out + face * high;
            const float deep = std::min(1.f, std::max(0.f, green + (k == 1 || k == 3 ? .22f : 0) + .5f * (1 - t) * (k != 2) - .25f * t));
            const V3 n = kit::unit(face * 1.f + side * (s * .75f + (k == 1 ? -.35f : k == 3 ? .35f : 0)));
            m.with({mix_(0xdaaa4c, 0x44806f, deep), .25f + .5f * deep, 1 - .8f * deep, deep > .6f ? STONE : CAST, 1 - .4f * (1 - t)});
            front[size_t(j)][size_t(k)] = m.vertex(p, n, s, t);
            const float under = std::min(1.f, .12f + green + (k == 1 || k == 3 ? .30f : 0) + .35f * (1 - t));
            m.with({mix_(0xc4923f, 0x3b7364, under), .34f + .4f * under, 1 - .7f * under, CAST, .85f});
            back[size_t(j)][size_t(k)] = m.vertex(p - face * (.8f + 2.f * high), kit::unit(face * -1.f + side * (s * .75f + (k == 1 ? -.45f : k == 3 ? .45f : 0))), s, t);
        }
    }
    for (int j = 0; j < steps; ++j) for (int k = 0; k < 4; ++k) {
        const auto &a = front[size_t(j)], &b = front[size_t(j + 1)], &c = back[size_t(j)], &d = back[size_t(j + 1)];
        m.face(a[size_t(k)], a[size_t(k + 1)], b[size_t(k + 1)], b[size_t(k)]);
        m.face(d[size_t(k)], d[size_t(k + 1)], c[size_t(k + 1)], c[size_t(k)]);
    }
}
// A wing: its arm goes up and out in an S and carries three rows of feathers, the long ones behind.
struct Wing { V3 root, elbow, wrist, tip; float first, last, length, sag; V3 face; int count; float bone; };
void wing(Mesh& m, const Wing& w, float sign, int lod) {
    const auto flip = [&](V3 v) { return V3{v.x * sign, v.y, v.z}; };
    const auto arm = [&](float t) {
        const float a = (1 - t) * (1 - t) * (1 - t), b = 3 * t * (1 - t) * (1 - t), c = 3 * t * t * (1 - t), d = t * t * t;
        return flip(w.root * a + w.elbow * b + w.wrist * c + w.tip * d);
    };
    const int rows = lod == 2 ? 2 : lod ? 3 : 4, steps = lod == 2 ? 3 : lod ? 6 : 12;
    for (int row = 0; row < rows; ++row) {
        const int n = std::max(4, int(float(w.count) * (row ? 1.15f : 1.f) * (lod == 2 ? .62f : lod ? .85f : 1.f)));
        const float part[] = {1, .60f, .36f, .20f};
        for (int k = 0; k < n; ++k) {
            const float t = (float(k) + (row & 1 ? .5f : 0)) / float(n), turn = w.first + (w.last - w.first) * std::pow(t, .85f);
            const V3 way = flip({std::cos(turn), std::sin(turn), 0});
            const float reach = w.length * part[row] * (.50f + .50f * std::sin(pi * (.18f + .62f * t))) * (1 + .03f * float((k * 7) % 5 - 2));
            const V3 f = kit::unit(flip(w.face) + way * (.10f * float((k * 5) % 3 - 1)));
            feather(m, arm(.04f + .95f * t) + f * (-3.2f + 2.4f * float(row) + .5f * float(k % 2)), way, f, reach, (row ? 5.6f : 6.6f) * (lod == 2 ? 1.45f : lod ? 1.15f : 1.f) * (1 - .12f * float(row)), w.sag * part[row],
                .10f * float(row) + .18f * float((k * 11 + row * 5) % 7 == 0), steps);
        }
    }
    std::vector<V3> bone;
    for (int j = 0; j <= (lod ? 6 : 14); ++j) bone.push_back(arm(float(j) / (lod ? 6.f : 14.f)) + flip(w.face) * 2.2f);
    const size_t third = bone.size() / 3;
    const std::vector<V3> thick(bone.begin(), bone.begin() + long(third) + 1), mid(bone.begin() + long(third), bone.begin() + long(2 * third) + 1), thin(bone.begin() + long(2 * third), bone.end() - 1);
    m.with({0xcf9c42, .33f, 1, CAST}).tube(thick, w.bone, lod ? 5 : 10).tube(mid, w.bone * .78f, lod ? 5 : 10).tube(thin, w.bone * .52f, lod ? 5 : 10);
}
// Head and neck, looking a little down: brow, sockets with closed lids, nose, lips and chin; the hair waved back and bound.
V3 head(float u, float v) {
    const float a = 2 * pi * u, up = pi * (v - .5f), c = std::cos(up), y = std::sin(up);
    const V3 d{std::sin(a) * c, y, std::cos(a) * c};                                       // a = 0 looks at whoever stands before it
    const float ahead = std::max(0.f, d.z), x = d.x, side = std::fabs(x);
    float r = 1;
    r += -.13f * side * side * (y < .2f ? 1.f : .6f);                                       // cheeks
    r += .085f * ahead * bump(y, .17f, .10f) * bump(x, 0, .42f);                            // brow
    r += -.115f * ahead * bump(y, .015f, .085f) * (bump(side, .27f, .12f));                 // sockets
    r += .060f * ahead * bump(y, .0f, .042f) * (bump(side, .27f, .085f));                   // lids
    r += .20f * ahead * bump(x, 0, .055f + .07f * ease(.1f, -.2f, y)) * ease(.18f, -.16f, y) * ease(-.30f, -.21f, y);   // nose
    r += .055f * ahead * bump(x, 0, .15f) * (bump(y, -.36f, .035f) + bump(y, -.45f, .045f));                            // lips
    r += -.030f * ahead * bump(x, 0, .13f) * bump(y, -.405f, .018f);
    r += .070f * ahead * bump(x, 0, .20f) * bump(y, -.67f, .12f);                           // chin
    const float hair = std::max(ease(.44f, .56f, y + .12f * side), ease(.25f, -.15f, d.z) * ease(-.75f, -.45f, y));
    const float back = std::atan2(1.1f - d.z, .35f + side);                                 // along a strand: from the parting over the ear to the knot
    const float strand = std::sin(26 * std::atan2(d.y + .55f, .30f + side) + 1.4f * std::sin(5 * back));
    r += hair * (.095f + .026f * strand + .012f * std::sin(9 * back + 6 * side) - .05f * bump(x, 0, .035f) * ease(.3f, .6f, y));
    r += .24f * bump(y, -.12f, .26f) * ease(-.80f, -.97f, d.z);                             // the knot in her neck
    r += .045f * bump(y - .28f * (1 - ahead), .47f, .028f) * hair;                         // the band
    return V3{d.x * 9.0f * r, d.y * 12.0f * r, d.z * 10.2f * r};
}
// The robe: belted, falling in folds that open downwards and gather to the left, and one bare foot before the other under its hem.
V3 robe(float u, float v) {
    const float a = 2 * pi * u, h = v * 142;
    const float skirt = 1 - ease(0, 96, h);
    float r = 12.2f + 14.5f * std::pow(skirt, 1.35f) + 4.6f * bump(h, 122, 13) - 1.9f * bump(h, 101, 6) - 5.2f * ease(131, 142, h);
    const float s = a + .010f * h * (1 - .4f * std::sin(a));
    const float fold = std::sin(9 * s) + .45f * std::sin(17 * s + 1.3f) + .25f * std::sin(31 * s);
    r += fold * (.25f + 2.6f * std::pow(skirt, .8f)) * (h < 99 ? 1.f : .25f) + 1.3f * bump(h, 100, 2.6f) + .5f * std::sin(5 * a + h * .30f) * bump(h, 114, 12);
    const float knee = bump(std::remainder(a - .42f, 2 * pi), 0, .38f) * bump(h, 62, 26);     // one leg stands forward under the cloth
    r += 4.4f * knee;
    const float breast = (bump(std::remainder(a - .52f, 2 * pi), 0, .36f) + bump(std::remainder(a + .52f, 2 * pi), 0, .36f)) * bump(h, 122, 7.5f);
    r += 3.1f * breast;
    const float wide = 1.05f + .17f * ease(100, 128, h), thick = .98f - .16f * ease(96, 126, h);
    return V3{std::sin(a) * r * wide, kFoot + h, std::cos(a) * r * thick};
}
V3 shoulders(float u, float v) {                                                             // from the robe's collar to the neck
    const float a = 2 * pi * u, t = v;
    const float x = 13.6f * (1 - ease(0, .62f, t)) + 4.9f, z = 7.2f * (1 - ease(0, .62f, t)) + 4.7f;
    return V3{std::sin(a) * x, kFoot + 138 + 23 * t - 5.5f * std::pow(std::fabs(std::sin(a)), 2.f) * (1 - ease(0, .7f, t)), std::cos(a) * z + 1.6f * t};
}
V3 wave(float u, float v) {                                                                  // the foot of it: a wave that stands round the hem
    const float a = 2 * pi * u, k = std::pow(v, .8f), swell = .5f + .5f * std::sin(5 * a + .8f), hook = ease(.55f, 1, v);
    const float r = 47 - 15 * k + 2.2f * std::sin(5 * a + 2.4f * v) * v + 5.5f * hook * swell + .8f * std::sin(23 * a + 9 * v) * v;
    return V3{std::sin(a) * r, 3 + 11 * k + 15 * swell * std::pow(v, 1.6f) - 7 * hook * hook * swell, std::cos(a) * r};
}
}  // namespace winged_
void winged(Mesh& m, int lod) {
    using namespace winged_;
    const int q = lod == 2 ? 4 : lod ? 2 : 1;
    const size_t first = m.v.size();
    m.put({});
    m.with({0x2f4d45, .7f, .2f, STONE}).lathe({{0, 3}, {47, 3}, {47, 3.4f}, {44, 6}, {20, 16}, {0, 17}}, 72 / q);
    turned(m, 144 / q, lod ? 12 : 20, wave, .30f);
    turned(m, lod == 2 ? 72 : lod ? 120 : 176, 96 / q, robe, .02f);
    turned(m, 64 / q, 20 / q, shoulders, .0f);
    m.put(move({0, kFoot + 167, 4.6f}) * rx(.13f));
    turned(m, 128 / q, 96 / q, head, .02f);
    m.put({});
    for (const float s : {-1.f, 1.f}) {
        wing(m, {{8, 150, -8}, {44, 168, -14}, {26, 214, -15}, {50, 268, -9}, .55f, 1.50f, 92, -4, {-.10f, .10f, 1}, 13, 3.4f}, s, lod);        // raised
        wing(m, {{10, 144, -6}, {38, 186, -12}, {78, 176, -13}, {122, 184, -6}, -1.72f, -.02f, 96, 6, {-.12f, .12f, 1}, 17, 3.6f}, s, lod);      // spread
        wing(m, {{11, 139, 6}, {27, 136, 14}, {27, 108, 21}, {13, 82, 25}, -1.40f, -1.90f, 78, 0, {.42f, .10f, .9f}, 12, 2.2f}, s, lod);         // folded down
    }
    // What the sea bed gave it.
    const Paint lime{0xb7b5a0, .93f, 0, STONE};
    for (const V3& p : {V3{-15, 146, 6}, V3{-19, 141, 2}, V3{-12, 149, 1}, V3{33, 15, 27}, V3{-37, 12, 20}, V3{-32, 14, 25}, V3{21, 47, 13}})
        m.put(move(p) * rx(.5f)).with(lime).lathe({{4.2f, -1.5f}, {3.6f, 1.2f}, {2.2f, 3.2f}, {1.3f, 3.4f}, {1.1f, 1.8f}, {0, 1.4f}}, lod ? 7 : 16);
    m.put({});
    // Worked out large; under its glass it is two feet across and stands as high as a hand and a forearm.
    for (size_t k = first; k < m.v.size(); ++k) { float* p = m.v[k].p; p[0] *= .76f; p[1] = 3 + (p[1] - 3) * .76f; p[2] *= .76f; }
}
void relic(int region, int part, int lod, Mesh& m) {
    if (region == Wall) return dragon(part, lod, m);
    if (part && region != Venice) return;
    if (region == Rig) return winged(m, lod);
    if (region <= Egypt) return lobe(m, lod, float(region) * 2.1f - .6f);
    if (region == Venice) {                              // part 0: the half of a ticket that the sea left her, on a little brass easel; 1: with the other half, from the seat in the box
        const Mat lean = move({0, 5, 19}) * rx(-.36f);
        m.put({}).with(brass).tube({{-34, 8, 27}, {-34, 2, 25}, {-34, 5, 10}, {-26, 50, -6}}, 1.7f, lod ? 5 : 8);
        m.with(brass).tube({{34, 8, 27}, {34, 2, 25}, {34, 5, 10}, {26, 50, -6}}, 1.7f, lod ? 5 : 8);
        m.with(brass).tube({{-34, 4, 14}, {34, 4, 14}}, 1.5f, lod ? 5 : 8);
        m.with(brass).tube({{-26, 50, -6}, {0, 2, -44}, {26, 50, -6}}, 1.3f, lod ? 4 : 7);
        // Torn along its right side: every tooth of the tear has its own place on the printed sheet (cells 26 and 27).
        m.put(lean).with({0xffffff, .8f, 0, kit::PRINT});
        static constexpr float tear[] = {.86f, .93f, .88f, .97f, .90f, .95f, .85f, .92f, .89f};
        constexpr int n = 8;
        const float left = part ? -93.f : -62.f;
        const auto at = [&](float u, float v, float z) { return V3{left + 124 * u, 62 - 62 * v, z}; };
        uint32_t k[n + 1][2];
        for (int j = 0; j <= n; ++j) for (int c = 0; c < 2; ++c) {
            const float u = c ? tear[j] : 0, v = float(j) / n;
            k[j][c] = m.vertex(at(u, v, 1.f + (c ? 3.f * v : 0)), {0, 0, 1}, .5f + .25f * u, .75f + .125f * v);
        }
        for (int j = 0; j < n; ++j) m.face(k[j + 1][0], k[j + 1][1], k[j][1], k[j][0]);
        if (!part) return;
        for (int j = 0; j <= n; ++j) for (int c = 0; c < 2; ++c) {               // the two do not quite meet: paper that has been two winters apart
            const float u = c ? 1.5f : tear[j] + .012f, v = float(j) / n;
            k[j][c] = m.vertex(at(u, v, 1.6f + (c ? 0 : 2.f * (1 - v))), {0, 0, 1}, .75f + .25f * (u - .5f), .75f + .125f * v);
        }
        for (int j = 0; j < n; ++j) m.face(k[j + 1][0], k[j + 1][1], k[j][1], k[j][0]);
        return;
    }
    if (region == Island) {                              // it still breathes; the pass lets LAMP rise and fall
        const int n = lod ? 14 : 40;
        m.put(move({0, 92, 0})).with({0x2a0f0c, .3f, 0, STONE}).lathe({{0, -70}, {26, -64}, {50, -40}, {60, -6}, {54, 30}, {34, 60}, {12, 74}, {0, 76}}, n);
        for (int k = 0; k < 7; ++k) {
            const float a = 2 * pi * float(k) / 7;
            std::vector<V3> vein;
            for (int j = 0; j <= 8; ++j) {
                const float t = float(j) / 8, y = -58 + 122 * t, r = 60 * std::sqrt(std::max(0.f, 1 - std::pow((y + 4) / 80, 2.f))) + 1.5f;
                const float b = a + .5f * std::sin(t * 5 + float(k));
                vein.push_back({r * std::cos(b), y, r * std::sin(b)});
            }
            m.with({0xe0400f, .4f, 0, kit::LAMP}).tube(vein, .8f + .45f * float(k % 3), lod ? 4 : 6);
        }
        m.put({}).with(brass).lathe({{0, 3}, {44, 3}, {44, 8}, {30, 13}, {32, 26}, {42, 38}, {40, 40}, {28, 28}, {0, 20}}, n);
    }
}

void hide(uint32_t* sheet) {
    static constexpr silk::Plate k_cells[] = {silk::Head, silk::Scale, silk::Tail, silk::Talon, silk::Heart};
    std::vector<uint32_t> one(65536);
    for (int k = 0; k < 5; ++k) {
        silk::Knife{one.data()}.make(k_cells[k]);
        for (int y = 0; y < 256; ++y) std::memcpy(sheet + size_t(k / 4 * 256 + y) * 1024 + size_t(k % 4) * 256, one.data() + size_t(y) * 256, 1024);
    }
}

// The brass plates, 4 across and 8 down: 256 x 128 dots each.
void plates(paint::Canvas& c, bool ko) {
    struct Line { const wchar_t *en, *ko, *a, *b; };
    static const Line line[26] = {
        {L"PERU", L"\uD398\uB8E8", L"The lost valley", L"\uC783\uC5B4\uBC84\uB9B0 \uACC4\uACE1"},
        {L"GREECE", L"\uADF8\uB9AC\uC2A4", L"St Francis\u2019 folly", L"\uC131 \uD504\uB780\uCE58\uC2A4\uCF54\uC758 \uC7A5\uB09C"},
        {L"EGYPT", L"\uC774\uC9D1\uD2B8", L"The valley of the cat", L"\uACE0\uC591\uC774\uC758 \uACC4\uACE1"},
        {L"THE ISLAND", L"\uC12C", L"On no chart", L"\uC5B4\uB290 \uC9C0\uB3C4\uC5D0\uB3C4 \uC5C6\uC74C"},
        {L"THE GREAT WALL", L"\uB9CC\uB9AC\uC7A5\uC131", L"Forty-six sheets", L"\uB9C8\uD754\uC5EC\uC12F \uC7A5\uC758 \uD0C1\uBCF8"},
        {L"VENICE", L"\uBCA0\uB2C8\uC2A4", L"", L""}, {L"THE NORTH SEA", L"\uBD81\uD574", L"", L""}, {L"TIBET", L"\uD2F0\uBCA0\uD2B8", L"", L""},
        {L"CHINA", L"\uC911\uAD6D", L"", L""}, {L"INDIA", L"\uC778\uB3C4", L"", L""}, {L"THE SOUTH SEAS", L"\uB0A8\uD0DC\uD3C9\uC591", L"", L""},
        {L"LONDON", L"\uB7F0\uB358", L"", L""}, {L"NEVADA", L"\uB124\uBC14\uB2E4", L"", L""}, {L"THE ICE", L"\uB0A8\uADF9", L"", L""}};
    struct Old { const wchar_t *en, *ko, *a, *b; };
    static const Old things[kThings] = {
        {L"DIVER\u2019S HELMET", L"\uC7A0\uC218\uBD80\uC758 \uD5EC\uBA67", L"1989. Still full.", L"1989\uB144. \uC544\uC9C1 \uBB3C\uC774 \uCC28 \uC788\uC74C."},
        {L"ORRERY", L"\uD589\uC131 \uC2DC\uACC4", L"One too many.", L"\uD558\uB098\uAC00 \uB354 \uC788\uC74C."},
        {L"HAND, BASALT", L"\uD604\uBB34\uC554 \uC190", L"1991. Do not turn.", L"1991\uB144. \uB3CC\uB9AC\uC9C0 \uB9D0 \uAC83."},
        {L"SEVEN FIGURES", L"\uC778\uD615 \uC77C\uACF1", L"Count them.", L"\uC138\uC5B4 \uBCFC \uAC83."},
        {L"MASK", L"\uAC00\uBA74", L"Face to the wall.", L"\uC5BC\uAD74\uC740 \uBCBD \uCABD\uC73C\uB85C."},
        {L"COMPASS", L"\uB098\uCE68\uBC18", L"Not north.", L"\uBD81\uCABD\uC774 \uC544\uB2D8."},
        {L"JAR, SEALED", L"\uBD09\uD55C \uD56D\uC544\uB9AC", L"1987. Leave it so.", L"1987\uB144. \uADF8\uB300\uB85C \uB458 \uAC83."},
        {L"CRATE", L"\uB098\uBB34 \uC0C1\uC790", L"Not yet.", L"\uC544\uC9C1\uC740 \uC548 \uB428."},
        {L"WATCH IN AMBER", L"\uD638\uBC15 \uC18D\uC758 \uC2DC\uACC4", L"Forty million years.", L"\uC0AC\uCC9C\uB9CC \uB144."},
        {L"LEFT FOOT", L"\uC67C\uBC1C", L"Both times.", L"\uB450 \uBC88 \uB2E4."},
        {L"FIGUREHEAD", L"\uBC43\uBA38\uB9AC \uC5EC\uC778", L"Name lost.", L"\uC774\uB984\uC740 \uC804\uD574\uC9C0\uC9C0 \uC54A\uC74C."},
        {L"STONE", L"\uB3CC", L"See its shadow.", L"\uADF8\uB9BC\uC790\uB97C \uBCFC \uAC83."}};
    const auto one = [&](int cell, const wchar_t* big, const wchar_t* small) {
        const float x = float(cell % 4) * 256, y = float(cell / 4) * 128;
        const wchar_t* face = ko ? L"Batang" : L"Times New Roman";
        c.frame(x + 9, y + 9, 238, 110, 0xff4a3010, 2.5f, 5);
        const float size = (std::min)(34.f, 34 * 206 / (std::max)(1.f, c.width(big, face, 34, true)));
        const bool two = small && *small;
        c.text(big, face, size, 0xff1a0d02, x + 14, y + (two ? 26.f : 42.f), 228, paint::Canvas::CENTRE, true);
        if (two) c.text(small, face, ko ? 21.f : 23.f, 0xff241304, x + 12, y + 71, 232, paint::Canvas::CENTRE, false, !ko);
    };
    for (int k = 0; k < Regions; ++k) one(k, ko ? line[k].ko : line[k].en, ko ? line[k].b : line[k].a);
    {                                                    // cell 26: the ticket, in Italian for everybody; 27: its other half, torn from .35 on
        const float x = 512, y = 768;
        const wchar_t* face = L"Times New Roman";
        c.box(x, y, 262, 128, 0xffe9d9b4);
        c.frame(x + 7, y + 7, 262, 114, 0xff8a2018, 2.f, 1);
        c.text(L"TEATRO SAN LUCIO", face, 21, 0xff8a2018, x + 12, y + 13, 214, paint::Canvas::CENTRE, true);
        c.text(L"VENEZIA", face, 15, 0xff2a1a10, x + 12, y + 38, 214, paint::Canvas::CENTRE, false);
        c.text(L"PALCO 14", face, 28, 0xff2a1a10, x + 12, y + 57, 214, paint::Canvas::CENTRE, true);
        c.text(L"ore 20.30        N. 00471", face, 14, 0xff5a4030, x + 12, y + 95, 214, paint::Canvas::CENTRE, false);
        c.box(x + 262, y, 250, 128, 0xffe5d3aa);
        c.frame(x + 250, y + 7, 255, 114, 0xff8a2018, 2.f, 1);
        c.text(L"POSTO 2", face, 21, 0xff2a1a10, x + 372, y + 15, 130, paint::Canvas::CENTRE, true);
        c.text(L"INGRESSO", face, 15, 0xff8a2018, x + 372, y + 46, 130, paint::Canvas::CENTRE, false);
        c.text(L"DAL PALCO", face, 15, 0xff8a2018, x + 372, y + 66, 130, paint::Canvas::CENTRE, false);
        c.text(L"N. 00471", face, 14, 0xff5a4030, x + 372, y + 95, 130, paint::Canvas::CENTRE, false);
    }
    for (int k = 0; k < kThings; ++k) one(Regions + k, ko ? things[k].ko : things[k].en, ko ? things[k].b : things[k].a);
}
}  }  // namespace trmod::museum
