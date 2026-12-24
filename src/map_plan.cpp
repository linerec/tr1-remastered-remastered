// The town plan: its file, its picture in tiles, the way along its streets. See map_plan.h; the names are in
// map_names.cpp.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef near
#undef far
#include "map_plan.h"
#include "shortage.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <queue>
#include <unordered_map>

namespace trmap { namespace plan {

// ---- the file

bool Sheet::load(const wchar_t* path, std::string& why) {
    std::vector<uint8_t> all;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) { why = "no file"; return false; }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 32 && n < 64 << 20) all.resize(size_t(n));
    const bool ok = !all.empty() && fread(all.data(), 1, all.size(), f) == all.size();
    fclose(f);
    if (!ok) { why = "cannot be read"; return false; }
    return take(std::move(all), why);
}

bool Sheet::take(std::vector<uint8_t> bytes, std::string& why) {
    raw_ = std::move(bytes);
    struct Head { char magic[8]; uint32_t sections, sorts; int32_t west, south; uint32_t fine, stamp; } h{};
    struct Row { char tag[4]; uint32_t stride, at, size; };
    static_assert(sizeof(Head) == 32 && sizeof(Row) == 16, "townplan.py");
    const auto fail = [&](const char* what) { why = what; raw_.clear(); return false; };
    if (raw_.size() < sizeof h) return fail("too short");
    memcpy(&h, raw_.data(), sizeof h);
    if (memcmp(h.magic, "TRPLAN01", 8) || h.sorts != Sorts || !h.fine || h.sections > 32 ||
        raw_.size() < sizeof h + size_t(h.sections) * sizeof(Row))
        return fail("not a plan of this version");
    west = h.west;
    south = h.south;
    unit = 1. / h.fine;
    span = 65536. / h.fine;
    const auto find = [&](const char* tag, size_t stride, size_t& n) -> const uint8_t* {
        for (uint32_t i = 0; i < h.sections; ++i) {
            Row r;
            memcpy(&r, raw_.data() + sizeof h + i * sizeof r, sizeof r);
            if (memcmp(r.tag, tag, 4) || r.at % 4 || r.at > raw_.size() || r.size > raw_.size() - r.at) continue;
            n = r.size / stride;
            return raw_.data() + r.at;
        }
        n = 0;
        return nullptr;
    };
    shapes = reinterpret_cast<const Shape*>(find("SHAP", sizeof(Shape), nshapes));
    rings = reinterpret_cast<const uint32_t*>(find("RING", 8, nrings));
    points = reinterpret_cast<const uint16_t*>(find("PNTS", 4, npoints));
    names = reinterpret_cast<const Name*>(find("NAME", sizeof(Name), nnames));
    nodes = reinterpret_cast<const uint16_t*>(find("NODE", 4, nnodes));
    edges = reinterpret_cast<const Edge*>(find("EDGE", sizeof(Edge), nedges));
    lines = reinterpret_cast<const uint16_t*>(find("LINE", 4, nlines));
    areas = reinterpret_cast<const Area*>(find("AREA", sizeof(Area), nareas));
    text = reinterpret_cast<const char*>(find("TEXT", 1, ntext));
    if (!check()) return fail("damaged");
    why.clear();
    return true;
}

bool Sheet::check() {
    if (!shapes || !rings || !points || !names || !nodes || !edges || !lines || !areas || !text || !ntext || text[ntext - 1])
        return false;
    const auto within = [](uint64_t first, uint64_t n, uint64_t all) { return first <= all && n <= all - first; };
    for (size_t i = 0; i < nshapes; ++i)
        if (shapes[i].sort >= Sorts || !within(shapes[i].first, shapes[i].rings, nrings)) return false;
    for (size_t i = 0; i < nrings; ++i)
        if (!within(rings[2 * i], rings[2 * i + 1], npoints)) return false;
    for (size_t i = 0; i < nnames; ++i) {
        const Name& n = names[i];
        if (!within(n.first, n.count, nlines) || n.en >= ntext || n.ko >= ntext || n.key >= ntext) return false;
    }
    for (size_t i = 0; i < nedges; ++i) {
        const Edge& e = edges[i];
        if (e.a >= nnodes || e.b >= nnodes || e.count < 2 || !within(e.first, e.count, nlines) || e.name >= int(nnames) ||
            !(e.length > 0))
            return false;
    }
    for (size_t i = 0; i < nareas; ++i)
        if (!within(areas[i].first, areas[i].count, nlines) || areas[i].name >= int(nnames)) return false;
    return true;
}

std::wstring Sheet::word(const Name& n, bool ko) const {
    const char* s = text + (ko ? n.ko : n.en);
    wchar_t out[96];
    const int k = MultiByteToWideChar(CP_UTF8, 0, s, -1, out, 96);
    return k > 0 ? std::wstring(out) : std::wstring();
}

int Sheet::area_at(double px, double pz, int rank) const {
    for (size_t i = 0; i < nareas; ++i) {
        const Area& a = areas[i];
        if (int(a.rank) != rank) continue;
        const uint16_t* p = lines + 2 * size_t(a.first);
        bool in = false;
        for (uint32_t k = 0, j = a.count - 1; k < a.count; j = k++) {
            const double x0 = x(p[2 * k]), z0 = z(p[2 * k + 1]), x1 = x(p[2 * j]), z1 = z(p[2 * j + 1]);
            if ((z0 > pz) != (z1 > pz) && px < (x1 - x0) * (pz - z0) / (z1 - z0) + x0) in = !in;
        }
        if (in) return a.name;
    }
    return -1;
}

int Sheet::find(const char* key) const {
    for (size_t i = 0; i < nnames; ++i) if (*key && !strcmp(text + names[i].key, key)) return int(i);
    return -1;
}

// ---- scales

double level_scale(int level, double ui) { return .9 * ui * std::pow(2., level / 3.); }
int level_near(double scale, double ui) {
    const int k = int(std::lround(std::log2(std::max(scale, 1e-6) / (.9 * ui)) * 3));
    return std::max(0, std::min(kLevels - 1, k));
}
int level_over(double scale, double ui) {
    const int k = int(std::ceil(std::log2(std::max(scale, 1e-6) / (.9 * ui)) * 3 - 1e-6));
    return std::max(0, std::min(kLevels - 1, k));
}

// ---- painting a tile

namespace {

constexpr uint32_t rgb(int r, int g, int b) { return 0xff000000u | uint32_t(r) << 16 | uint32_t(g) << 8 | uint32_t(b); }
struct Base { uint32_t sea, paper, ground, band[3]; };
constexpr Base kDay{rgb(189, 210, 218), rgb(238, 233, 218), rgb(226, 228, 204), {rgb(195, 215, 222), rgb(201, 220, 226), rgb(209, 226, 231)}};
constexpr Base kNight{rgb(20, 31, 42), rgb(25, 30, 34), rgb(37, 45, 43), {rgb(23, 35, 47), rgb(27, 40, 53), rgb(31, 46, 60)}};
constexpr const Base& base(bool night) { return night ? kNight : kDay; }

inline void blend(uint32_t& d, uint32_t c, float a) {       // onto something opaque
    if (a <= 0.004f) return;
    if (a >= .996f) { d = 0xff000000u | c; return; }
    const int k = int(a * 256.f + .5f);
    const uint32_t rb = ((d & 0xff00ff) * (256 - k) + (c & 0xff00ff) * k) >> 8 & 0xff00ff;
    const uint32_t g = ((d & 0xff00) * (256 - k) + (c & 0xff00) * k) >> 8 & 0xff00;
    d = 0xff000000u | rb | g;
}

// Coverage by signed areas: every edge adds what lies to its right, a running sum over the row makes it whole.
class Brush {
public:
    Brush() : sum_(size_t(kTile + 2) * kTile) {}
    void begin(double x0, double y0, double x1, double y1) {
        x0_ = std::max(0, int(std::floor(x0)));
        y0_ = std::max(0, int(std::floor(y0)));
        x1_ = std::min(kTile, int(std::ceil(x1)) + 1);
        y1_ = std::min(kTile, int(std::ceil(y1)) + 1);
        if (empty()) return;
        w_ = x1_ - x0_;
        h_ = y1_ - y0_;
        std::fill_n(sum_.begin(), size_t(w_ + 2) * h_, 0.f);
    }
    bool empty() const { return x0_ >= x1_ || y0_ >= y1_; }
    void edge(double ax, double ay, double bx, double by) {
        ax -= x0_; bx -= x0_; ay -= y0_; by -= y0_;
        if (ay == by || (ay <= 0 && by <= 0) || (ay >= h_ && by >= h_) || (ax >= w_ && bx >= w_)) return;
        // What is left of the picture counts as a wall along its edge, what is right of it not at all.
        if ((ax < 0) != (bx < 0) && ax != bx) {
            const double t = -ax / (bx - ax), y = ay + (by - ay) * t;
            if (ax < 0) { cut(0, ay, 0, y); cut(0, y, bx, by); }
            else { cut(ax, ay, 0, y); cut(0, y, 0, by); }
        } else if (ax < 0) cut(0, ay, 0, by);
        else cut(ax, ay, bx, by);
    }
    // A stretch of line `r` either side: always wound the same way round, so that stretches add up.
    void stroke(double ax, double ay, double bx, double by, double r) {
        double dx = bx - ax, dy = by - ay;
        const double n = std::hypot(dx, dy);
        if (n < 1e-6) return;
        dx *= r / n;
        dy *= r / n;
        edge(ax + dy, ay - dx, bx + dy, by - dx);
        edge(bx + dy, by - dx, bx - dy, by + dx);
        edge(bx - dy, by + dx, ax - dy, ay + dx);
        edge(ax - dy, ay + dx, ax + dy, ay - dx);
        if (r > 1.6) knee(bx, by, r);                   // a wide line needs its corners filled
    }
    void knee(double x, double y, double r) {
        const int n = r > 8 ? 16 : 10;
        double px = x + r, py = y;
        for (int i = 1; i <= n; ++i) {
            const double t = 6.283185307179586 * i / n, qx = x + r * std::cos(t), qy = y + r * std::sin(t);
            edge(px, py, qx, qy);
            px = qx;
            py = qy;
        }
    }
    template <class Fn> void each(Fn fn) const {        // fn(x, y, coverage)
        for (int y = 0; y < h_; ++y) {
            const float* s = sum_.data() + size_t(y) * (w_ + 2);
            float a = 0;
            for (int x = 0; x < w_; ++x) {
                a += s[x];
                const float c = std::min(1.f, std::fabs(a));
                if (c > .004f) fn(x0_ + x, y0_ + y, c);
            }
        }
    }
private:
    void cut(double ax, double ay, double bx, double by) {
        if (ax >= w_ && bx >= w_) return;
        if (ax > w_ || bx > w_) {
            const double y = ay + (by - ay) * (w_ - ax) / (bx - ax);
            if (ax > w_) { ax = w_; ay = y; }
            else { bx = w_; by = y; }
        }
        float dir = 1;
        if (ay > by) { std::swap(ax, bx); std::swap(ay, by); dir = -1; }
        if (by - ay < 1e-9) return;
        const double slope = (bx - ax) / (by - ay);
        double x = ax;
        if (ay < 0) { x -= ay * slope; ay = 0; }
        const int last = std::min(h_, int(std::ceil(by)));
        for (int y = int(ay); y < last; ++y) {
            float* s = sum_.data() + size_t(y) * (w_ + 2);
            const double dy = std::min(y + 1., by) - std::max(double(y), ay), next = x + slope * dy;
            const float d = float(dy) * dir;
            double lo = std::min(x, next), hi = std::max(x, next);
            x = next;
            lo = std::min(double(w_), std::max(0., lo));
            hi = std::min(double(w_), std::max(0., hi));
            const int i = int(lo), j = int(std::ceil(hi));
            if (j <= i + 1) {
                const float m = float(.5 * (lo + hi) - i);
                s[i] += d - d * m;
                s[i + 1] += d * m;
                continue;
            }
            const float k = float(1 / (hi - lo)), f = float(i + 1 - lo), a0 = .5f * k * f * f, g = float(hi - (j - 1)),
                        am = .5f * k * g * g;
            s[i] += d * a0;
            if (j == i + 2) s[i + 1] += d * (1 - a0 - am);
            else {
                const float a1 = k * (1.5f - float(lo - i));
                s[i + 1] += d * (a1 - a0);
                for (int q = i + 2; q < j - 1; ++q) s[q] += d * k;
                const float a2 = a1 + float(j - i - 3) * k;
                s[j - 1] += d * (1 - a2 - am);
            }
            s[j] += d * am;
        }
    }
    std::vector<float> sum_;
    int x0_ = 0, y0_ = 0, x1_ = 0, y1_ = 0, w_ = 0, h_ = 0;
};

// wide: of the outline in pixels at 1080 lines; from, edge: the scales from which the shape and its outline show
struct Ink { uint32_t fill, line; float wide, from, edge; };
Ink ink(int sort, bool night) {
    const auto two = [&](uint32_t day, uint32_t dark) { return night ? dark : day; };
    const uint32_t bank = two(rgb(112, 146, 160), rgb(74, 104, 122));
    switch (sort) {
        case Land: return {base(night).ground, bank, 1.1f, 0, 0};
        case Shoal: return {two(rgb(205, 222, 227), rgb(30, 46, 58)), 0, 0, 0, 0};
        case Hill: return {two(rgb(226, 212, 160), rgb(92, 88, 66)), 0, 0, 0, 0};
        case Plough: return {two(rgb(224, 211, 188), rgb(52, 49, 46)), 0, 0, 0, 0};
        case Corn: return {two(rgb(236, 226, 180), rgb(56, 56, 44)), 0, 0, 0, 0};
        case Sand: return {two(rgb(242, 231, 194), rgb(82, 76, 62)), two(rgb(214, 198, 152), rgb(98, 90, 72)), .7f, 0, 1.6f};
        case Rock: return {two(rgb(212, 206, 191), rgb(66, 66, 66)), two(rgb(170, 160, 142), rgb(96, 94, 92)), .8f, 0, 1.6f};
        case Snow: return {two(rgb(250, 250, 251), rgb(120, 126, 136)), two(rgb(196, 200, 206), rgb(150, 156, 166)), .8f, 0, 0};
        case Wood: return {two(rgb(198, 215, 174), rgb(38, 58, 46)), 0, 0, 0, 0};
        case Contour: return {0, two(rgb(196, 176, 136), rgb(92, 86, 70)), .8f, .8f, 0};
        case Hedge: return {two(rgb(150, 176, 126), rgb(62, 86, 66)), two(rgb(158, 182, 134), rgb(60, 82, 64)), 1.1f, 1.2f, 0};
        case Garden: return {two(rgb(207, 224, 182), rgb(46, 66, 50)), two(rgb(150, 170, 122), rgb(84, 106, 84)), .9f, 0, 0};
        case Pavement: return {two(rgb(244, 240, 230), rgb(48, 51, 55)), 0, 0, 0, 0};
        case Old: return {two(rgb(233, 215, 197), rgb(62, 56, 54)), 0, 0, 0, 0};
        case Homes: return {two(rgb(237, 226, 208), rgb(56, 55, 54)), 0, 0, 0, 0};
        case Trade: return {two(rgb(225, 220, 214), rgb(52, 55, 61)), 0, 0, 0, 0};
        case Estate: return {two(rgb(228, 229, 206), rgb(48, 55, 51)), 0, 0, 0, 0};
        case Yard: return {two(rgb(230, 222, 208), rgb(58, 57, 57)), 0, 0, 0, 0};
        case Park: return {two(rgb(199, 220, 172), rgb(42, 66, 50)), two(rgb(150, 178, 124), rgb(74, 102, 78)), .8f, 0, 2.f};
        case Square: return {two(rgb(248, 238, 214), rgb(74, 70, 60)), two(rgb(208, 190, 156), rgb(104, 96, 80)), .7f, 0, 3.f};
        case Rim: return {base(night).ground, 0, 0, 0, 0};
        case Water: return {base(night).sea, bank, 1.1f, 0, 0};
        case Pool: return {base(night).sea, 0, 0, 0, 0};
        case Track: return {0, two(rgb(168, 140, 100), rgb(130, 116, 92)), 1.5f, 1.4f, 0};
        case Lane: return {two(rgb(253, 252, 247), rgb(86, 90, 96)), two(rgb(196, 184, 164), rgb(34, 38, 42)), .8f, 0, 0};
        case Minor: return {two(rgb(255, 255, 252), rgb(98, 102, 108)), two(rgb(188, 175, 154), rgb(34, 38, 42)), .9f, 0, 0};
        case Major: return {two(rgb(252, 230, 158), rgb(132, 113, 73)), two(rgb(184, 148, 84), rgb(40, 38, 34)), 1.f, 0, 0};
        case Red: return {two(rgb(241, 178, 108), rgb(172, 110, 58)), two(rgb(164, 100, 52), rgb(48, 36, 28)), 1.1f, 0, 0};
        case Island: return {two(rgb(199, 220, 172), rgb(42, 66, 50)), two(rgb(164, 100, 52), rgb(48, 36, 28)), .8f, 1.6f, 0};
        case House: return {two(rgb(212, 191, 171), rgb(82, 75, 71)), two(rgb(176, 151, 129), rgb(108, 98, 91)), .8f, 1.3f, 3.f};
        case Sight: return {two(rgb(170, 116, 100), rgb(136, 92, 78)), two(rgb(122, 74, 62), rgb(176, 126, 108)), .9f, 0, 1.2f};
        case Open: return {two(rgb(190, 70, 56), rgb(196, 86, 68)), two(rgb(122, 38, 30), rgb(232, 146, 122)), 1.f, 1.6f, 0};
        case Deck: return {two(rgb(224, 211, 188), rgb(88, 82, 72)), two(rgb(150, 131, 106), rgb(120, 110, 94)), .9f, 0, 0};
        case Rail: return {two(rgb(250, 248, 242), rgb(44, 46, 50)), two(rgb(78, 76, 80), rgb(176, 176, 182)), 3.f, 0, 0};
        case Fade: return {base(night).paper, 0, 0, 0, 0};
        default: return {0, 0, 0, 1e9f, 0};
    }
}
bool road(int sort) { return sort >= Lane && sort <= Red; }

float scatter(int i, int j, int seed) {         // 0..1, the same wherever the tile's edge falls
    uint32_t v = uint32_t(i) * 0x9e3779b9u ^ uint32_t(j) * 0x85ebca6bu ^ uint32_t(seed) * 0xc2b2ae35u;
    v ^= v >> 15; v *= 0x2c1b3c6du; v ^= v >> 12; v *= 0x297a2d39u; v ^= v >> 15;
    return float(v >> 8) * (1.f / 16777216.f);
}

}  // namespace

void paint_tile(const Sheet& s, double ui, bool night, Tile& t) {
    static thread_local Brush brush;
    const double scale = level_scale(t.level, ui), z1080 = scale / ui, k = s.unit * scale;
    const double left = double(t.tx) * kTile, top = double(t.ty) * kTile, north = s.south + s.span;
    t.px.assign(size_t(kTile) * kTile, base(night).sea);
    const auto X = [&](uint16_t v) { return v * k - left; };
    const auto Y = [&](uint16_t v) { return (north - s.z(v)) * scale - top; };
    struct Box { double x0, y0, x1, y1; };
    const auto box = [&](const Shape& q) { return Box{X(q.box[0]), Y(q.box[3]), X(q.box[2]), Y(q.box[1])}; };
    const auto meets = [&](const Box& b, double r) { return b.x1 + r >= 0 && b.x0 - r <= kTile && b.y1 + r >= 0 && b.y0 - r <= kTile; };
    const auto fill = [&](const Shape& q, const Box& b, auto put) {
        brush.begin(b.x0, b.y0, b.x1, b.y1);
        if (brush.empty()) return;
        for (int i = 0; i < q.rings; ++i) {
            const uint32_t* r = s.rings + 2 * size_t(q.first + i);
            const uint16_t* p = s.points + 2 * size_t(r[0]);
            const uint32_t n = r[1];
            double ax = X(p[2 * (n - 1)]), ay = Y(p[2 * (n - 1) + 1]);
            for (uint32_t j = 0; j < n; ++j) {
                const double bx = X(p[2 * j]), by = Y(p[2 * j + 1]);
                brush.edge(ax, ay, bx, by);
                ax = bx;
                ay = by;
            }
        }
        brush.each(put);
    };
    const auto stroke = [&](const Shape& q, const Box& b, double r, uint32_t colour, float alpha, double on = 0, double off = 0) {
        brush.begin(b.x0 - r - 1, b.y0 - r - 1, b.x1 + r + 1, b.y1 + r + 1);
        if (brush.empty()) return;
        for (int i = 0; i < q.rings; ++i) {
            const uint32_t* v = s.rings + 2 * size_t(q.first + i);
            const uint16_t* p = s.points + 2 * size_t(v[0]);
            const uint32_t n = v[1];
            const uint32_t from = q.open ? 0 : n - 1;
            double ax = X(p[2 * from]), ay = Y(p[2 * from + 1]), run = 0;
            for (uint32_t j = q.open ? 1 : 0; j < n; ++j) {
                const double bx = X(p[2 * j]), by = Y(p[2 * j + 1]), len = std::hypot(bx - ax, by - ay);
                const bool far = std::max(ax, bx) + r < 0 || std::min(ax, bx) - r > kTile || std::max(ay, by) + r < 0 ||
                                 std::min(ay, by) - r > kTile;
                if (!far && on <= 0) brush.stroke(ax, ay, bx, by, r);
                if (!far && on > 0 && len > 0) {
                    const double whole = on + off;
                    for (double d = std::floor(run / whole) * whole; d < run + len; d += whole) {
                        const double a = std::max(0., d - run) / len, e = std::min(len, d + on - run) / len;
                        if (e > a) brush.stroke(ax + (bx - ax) * a, ay + (by - ay) * a, ax + (bx - ax) * e, ay + (by - ay) * e, r);
                    }
                }
                run += len;
                ax = bx;
                ay = by;
            }
        }
        brush.each([&](int x, int y, float c) { blend(t.px[size_t(y) * kTile + x], colour, c * alpha); });
    };
    const float thin = float(std::min(1.5, .72 + z1080 * .055));        // outlines grow a little as one comes nearer
    size_t i = 0;
    // The land comes up out of a sea that gets lighter towards it.
    for (size_t j = 0; j < s.nshapes && s.shapes[j].sort == Land; ++j) {
        const Box b = box(s.shapes[j]);
        const double reach = std::min(15., 5 + z1080 * 2) * ui;
        if (!meets(b, reach + 2)) continue;
        for (int n = 0; n < 3; ++n) stroke(s.shapes[j], b, reach * (3 - n) / 3, base(night).band[n], 1.f);
    }
    while (i < s.nshapes) {
        const int sort = s.shapes[i].sort;
        size_t end = i;
        while (end < s.nshapes && s.shapes[end].sort == sort) ++end;
        if (sort == Lane)                               // the edges of all roads first: they are open where they meet
            for (size_t j = i; j < s.nshapes && road(s.shapes[j].sort); ++j) {
                const Ink c = ink(s.shapes[j].sort, night);
                const double r = c.wide * thin * ui;
                const Box b = box(s.shapes[j]);
                if (meets(b, r + 1)) stroke(s.shapes[j], b, r, c.line, 1.f);
            }
        Ink c = ink(sort, night);
        if (road(sort)) {                               // near by the roads are ground like the rest: paler
            const float pale = float(std::max(0., std::min(.45, (z1080 - 3) * .09)));
            if (!night) blend(c.fill, rgb(255, 251, 236), pale);
        }
        if (z1080 < c.from) { i = end; continue; }
        for (size_t j = i; j < end; ++j) {
            const Shape& q = s.shapes[j];
            const Box b = box(q);
            const double wide = c.wide * thin * ui;
            if (!meets(b, wide + 1)) continue;
            if (sort == Contour) { stroke(q, b, wide * .5, c.line, z1080 < 2 ? .45f : .75f); continue; }
            if (sort == Track) { stroke(q, b, wide * .5, c.line, 1.f, 5 * ui, 3.5 * ui); continue; }
            if (sort == Hedge && q.open) { stroke(q, b, std::max(wide * .5, .16 * scale), c.line, .9f); continue; }
            if (sort == Rail) {
                const double r = std::min(2.2, .9 + z1080 * .18) * ui;
                stroke(q, b, r, c.line, 1.f);
                if (z1080 > 2) stroke(q, b, r * .5, c.fill, 1.f, 6 * ui, 6 * ui);
                continue;
            }
            float a = sort == Fade ? .24f : sort == Rim ? .34f : sort == Hill ? .2f : 1.f;
            if (sort == House) a = float(std::min(1., .35 + (z1080 - c.from) * .45));
            if (sort == Wood && z1080 > 1.7) {
                const double cell = 3.1, r = .82;
                fill(q, b, [&](int x, int y, float cov) {
                    uint32_t& d = t.px[size_t(y) * kTile + x];
                    blend(d, c.fill, cov);
                    if (cov < .99f) return;
                    const double u = (x + .5 + left) / scale, v = (y + .5 + top) / scale;
                    const int iu = int(u / cell), iv = int(v / cell);
                    float in = 0;
                    for (int m = -1; m <= 1; ++m) for (int n = -1; n <= 1; ++n) {
                        const double cu = (iu + m + .22 + .56 * scatter(iu + m, iv + n, 1)) * cell,
                                     cv = (iv + n + .22 + .56 * scatter(iu + m, iv + n, 2)) * cell,
                                     rr = r * (.7 + .6 * scatter(iu + m, iv + n, 3));
                        in = std::max(in, float((rr - std::hypot(u - cu, v - cv)) * scale + .5));
                    }
                    if (in > 0) blend(d, night ? rgb(50, 74, 58) : rgb(172, 196, 148), std::min(1.f, in));
                });
            } else if (c.fill) {
                fill(q, b, [&](int x, int y, float cov) { blend(t.px[size_t(y) * kTile + x], c.fill, cov * a); });
            }
            if (c.line && !road(sort)) {
                const float strength = c.edge > 0 ? float(std::min(1., (z1080 - c.edge) * .5)) : 1.f;
                if (strength > 0) stroke(q, b, wide * .5, c.line, strength);
            }
        }
        i = end;
    }
}

// ---- the store of tiles

struct Tiles::Impl {
    struct Slot { std::shared_ptr<Tile> tile; uint64_t used = 0; int state = 0; };      // 0 asked for, 1 in work, 2 there
    std::mutex lock;
    std::condition_variable work, done;
    std::shared_ptr<const Sheet> sheet;
    double ui = 1;
    bool night = false;
    uint64_t clock = 0, spent = 0, painted = 0;
    unsigned generation = 0;
    long version = 0;
    int threads = 0, busy = 0;
    bool quit = false;
    std::unordered_map<uint64_t, Slot> slots;
    std::deque<uint64_t> queue;
    static uint64_t key(int level, int tx, int ty) { return uint64_t(level) << 48 | uint64_t(uint32_t(tx) & 0xffffff) << 24 | (uint32_t(ty) & 0xffffff); }

    // One tile off the queue, by whoever calls. The lock is held on entry and on return.
    bool one(std::unique_lock<std::mutex>& hold) {
        while (!queue.empty()) {
            const uint64_t k = queue.front();
            queue.pop_front();
            const auto it = slots.find(k);
            if (it == slots.end() || it->second.state != 0) continue;
            it->second.state = 1;
            auto t = std::make_shared<Tile>();
            t->level = int(k >> 48);
            t->tx = int(k >> 24 & 0xffffff);
            t->ty = int(k & 0xffffff);
            const auto from = sheet;
            const double u = ui;
            const bool dark = night;
            const unsigned g = generation;
            ++busy;
            hold.unlock();
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            const bool ok = trmod::shortage::spare(trmod::shortage::Map, [&] { paint_tile(*from, u, dark, *t); });
            QueryPerformanceCounter(&b);
            hold.lock();
            --busy;
            if (g == generation) {
                spent += uint64_t(b.QuadPart - a.QuadPart);
                ++painted;
                const auto at = slots.find(k);
                if (at != slots.end()) { at->second.tile = ok ? t : nullptr; at->second.state = 2; }     // bare ground there, not asked for again
                ++version;
            }
            done.notify_all();
            return true;
        }
        return false;
    }
    static DWORD WINAPI worker(LPVOID p) {
        auto* me = static_cast<Impl*>(p);
        std::unique_lock<std::mutex> hold(me->lock);
        for (;;) {
            me->work.wait(hold, [me] { return me->quit || !me->queue.empty(); });
            if (me->quit) break;
            if (!trmod::shortage::spare(trmod::shortage::Map, [&] { me->one(hold); }) && !hold.owns_lock()) hold.lock();
        }
        --me->threads;
        me->done.notify_all();
        return 0;
    }
    void hire() {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        const int want = std::max(1, std::min(5, int(si.dwNumberOfProcessors) - 2));
        while (threads < want) {
            HANDLE h = CreateThread(nullptr, 1 << 20, worker, this, 0, nullptr);
            if (!h) break;
            SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);
            CloseHandle(h);
            ++threads;
        }
    }
};

Tiles::Tiles() : me_(new Impl) {}
Tiles::~Tiles() {
    std::unique_lock<std::mutex> hold(me_->lock);
    me_->quit = true;
    me_->queue.clear();
    me_->work.notify_all();
    // Threads that Windows has already ended with the process never answer: do not wait for them for ever.
    me_->done.wait_for(hold, std::chrono::milliseconds(500), [this] { return !me_->threads; });
    if (me_->threads) { hold.unlock(); me_.release(); }
}
void Tiles::open(std::shared_ptr<const Sheet> sheet, double ui, bool night) {
    const std::lock_guard<std::mutex> hold(me_->lock);
    if (me_->sheet == sheet && std::fabs(me_->ui - ui) < 1e-6 && me_->night == night) return;
    ++me_->generation;
    me_->slots.clear();
    me_->queue.clear();
    me_->sheet = std::move(sheet);
    me_->ui = ui;
    me_->night = night;
    ++me_->version;
}
void Tiles::close() { open(nullptr, 1); }
bool Tiles::ready() const { const std::lock_guard<std::mutex> hold(me_->lock); return me_->sheet != nullptr; }
long Tiles::version() const { const std::lock_guard<std::mutex> hold(me_->lock); return me_->version; }
size_t Tiles::bytes() const {
    const std::lock_guard<std::mutex> hold(me_->lock);
    size_t n = 0;
    for (const auto& s : me_->slots) if (s.second.tile) n += s.second.tile->px.size() * 4;
    return n;
}
double Tiles::paint_ms() const {
    const std::lock_guard<std::mutex> hold(me_->lock);
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return me_->painted ? double(me_->spent) * 1000 / double(f.QuadPart) / double(me_->painted) : 0;
}
void Tiles::trim(size_t most) {
    const std::lock_guard<std::mutex> hold(me_->lock);
    std::vector<std::pair<uint64_t, uint64_t>> age;
    for (const auto& s : me_->slots) if (s.second.state == 2) age.push_back({s.second.used, s.first});
    const size_t each = size_t(kTile) * kTile * 4;
    if (age.size() * each <= most) return;
    std::sort(age.begin(), age.end());
    for (size_t i = 0; i < age.size() && (age.size() - i) * each > most; ++i) me_->slots.erase(age[i].second);
}

bool Tiles::compose(uint32_t* pix, int pitch, int w, int h, double cx, double cz, double scale, bool wait) {
    Impl& m = *me_;
    std::unique_lock<std::mutex> hold(m.lock);
    if (!m.sheet || w <= 0 || h <= 0) return false;
    const Sheet& s = *m.sheet;
    const int near_ = level_near(scale, m.ui);
    const bool sharp = std::fabs(level_scale(near_, m.ui) / scale - 1) < 1e-6;
    const int level = sharp ? near_ : level_over(scale, m.ui);
    const double ls = level_scale(level, m.ui), step = sharp ? 1. : ls / scale;
    double X0 = (cx - s.west) * ls - w * .5 * step, Y0 = (s.south + s.span - cz) * ls - h * .5 * step;
    if (sharp) { X0 = std::round(X0); Y0 = std::round(Y0); }
    const int side = int(std::ceil(s.span * ls / kTile));
    const int ta = int(std::floor(X0 / kTile)), tb = int(std::floor((X0 + w * step) / kTile)),
              tc = int(std::floor(Y0 / kTile)), td = int(std::floor((Y0 + h * step) / kTile));
    ++m.clock;
    std::vector<uint64_t> asked;
    for (int ty = tc; ty <= td; ++ty) for (int tx = ta; tx <= tb; ++tx) {
        if (tx < 0 || ty < 0 || tx >= side || ty >= side) continue;
        auto& q = m.slots[Impl::key(level, tx, ty)];
        q.used = m.clock;
        if (q.state == 0) asked.push_back(Impl::key(level, tx, ty));
    }
    if (!asked.empty()) {
        // The middle first; what an earlier view asked for and this one does not want is forgotten.
        const double mx = (X0 + w * step * .5) / kTile - .5, my = (Y0 + h * step * .5) / kTile - .5;
        const auto off = [&](uint64_t k) { return std::hypot(double(k >> 24 & 0xffffff) - mx, double(k & 0xffffff) - my); };
        std::sort(asked.begin(), asked.end(), [&](uint64_t a, uint64_t b) { return off(a) < off(b); });
        for (uint64_t k : m.queue) {
            const auto it = m.slots.find(k);
            if (it != m.slots.end() && it->second.state == 0 && it->second.used != m.clock) m.slots.erase(it);
        }
        m.queue.assign(asked.begin(), asked.end());
        m.hire();
        m.work.notify_all();
        if (wait) {
            while (m.one(hold)) {}
            m.done.wait(hold, [&] { return !m.busy && m.queue.empty(); });
        }
    }
    // What is there now, held so that it can be copied without the lock.
    struct Piece { std::shared_ptr<Tile> t; int tx, ty; };
    std::vector<Piece> have;
    struct Gap { int tx, ty; };
    std::vector<Gap> gaps;
    std::vector<std::pair<int, std::shared_ptr<Tile>>> coarse;
    for (int ty = tc; ty <= td; ++ty) for (int tx = ta; tx <= tb; ++tx) {
        const auto it = tx < 0 || ty < 0 || tx >= side || ty >= side ? m.slots.end() : m.slots.find(Impl::key(level, tx, ty));
        if (it != m.slots.end() && it->second.state == 2 && it->second.tile) have.push_back({it->second.tile, tx, ty});
        else gaps.push_back({tx, ty});
    }
    if (!gaps.empty())
        for (auto& q : m.slots)
            if (q.second.state == 2 && q.second.tile && int(q.first >> 48) != level && std::abs(int(q.first >> 48) - level) <= 9)
                coarse.push_back({std::abs(int(q.first >> 48) - level), q.second.tile});
    const double ui = m.ui;
    const Base& bare_ = base(m.night);
    hold.unlock();

    // The part of the picture a square of some level covers.
    const auto copy = [&](const Tile& t, double ratio, int cx0, int cy0, int cx1, int cy1) {
        // ratio: pixels of that level to one of ours
        const double st = step * ratio, ox = X0 * ratio - double(t.tx) * kTile, oy = Y0 * ratio - double(t.ty) * kTile;
        const int x0 = std::max(cx0, int(std::ceil(-ox / st - .5 + 1e-9))), x1 = std::min(cx1, int(std::ceil((kTile - ox) / st - .5 + 1e-9)));
        const int y0 = std::max(cy0, int(std::ceil(-oy / st - .5 + 1e-9))), y1 = std::min(cy1, int(std::ceil((kTile - oy) / st - .5 + 1e-9)));
        if (x0 >= x1) return;
        const int64_t inc = int64_t(std::llround(st * 65536.));
        for (int y = y0; y < y1; ++y) {
            const int v = std::max(0, std::min(kTile - 1, int(std::floor(oy + (y + .5) * st))));
            const uint32_t* from = t.px.data() + size_t(v) * kTile;
            uint32_t* to = pix + size_t(y) * pitch;
            int64_t u = int64_t(std::llround((ox + (x0 + .5) * st) * 65536.));
            for (int x = x0; x < x1; ++x, u += inc) to[x] = from[std::max(0, std::min(kTile - 1, int(u >> 16)))];
        }
    };
    const auto rect = [&](int tx, int ty, int& x0, int& y0, int& x1, int& y1) {
        x0 = std::max(0, int(std::ceil((double(tx) * kTile - X0) / step - .5 + 1e-9)));
        x1 = std::min(w, int(std::ceil((double(tx + 1) * kTile - X0) / step - .5 + 1e-9)));
        y0 = std::max(0, int(std::ceil((double(ty) * kTile - Y0) / step - .5 + 1e-9)));
        y1 = std::min(h, int(std::ceil((double(ty + 1) * kTile - Y0) / step - .5 + 1e-9)));
    };
    std::sort(coarse.begin(), coarse.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const Gap& g : gaps) {
        int x0, y0, x1, y1;
        rect(g.tx, g.ty, x0, y0, x1, y1);
        if (x0 >= x1 || y0 >= y1) continue;
        const bool out = g.tx < 0 || g.ty < 0 || g.tx >= side || g.ty >= side;
        const uint32_t bare = g.tx >= side ? bare_.sea : out ? bare_.paper : bare_.ground;
        for (int y = y0; y < y1; ++y) std::fill(pix + size_t(y) * pitch + x0, pix + size_t(y) * pitch + x1, bare);
        if (!out) for (const auto& c : coarse) copy(*c.second, level_scale(c.second->level, ui) / ls, x0, y0, x1, y1);
    }
    for (const Piece& p : have) {
        if (!sharp) { copy(*p.t, 1., 0, 0, w, h); continue; }
        const int dx = p.tx * kTile - int(X0), dy = p.ty * kTile - int(Y0);
        const int x0 = std::max(0, dx), x1 = std::min(w, dx + kTile), y0 = std::max(0, dy), y1 = std::min(h, dy + kTile);
        if (x0 >= x1) continue;
        for (int y = y0; y < y1; ++y) memcpy(pix + size_t(y) * pitch + x0, p.t->px.data() + size_t(y - dy) * kTile + (x0 - dx), size_t(x1 - x0) * 4);
    }
    return gaps.empty();
}

// ---- small things

void disc(uint32_t* pix, int w, int h, double x, double y, double r, uint32_t c, float alpha) {
    const int x0 = std::max(0, int(x - r - 1)), x1 = std::min(w - 1, int(x + r + 1)), y0 = std::max(0, int(y - r - 1)),
              y1 = std::min(h - 1, int(y + r + 1));
    for (int j = y0; j <= y1; ++j) for (int i = x0; i <= x1; ++i) {
        const float a = float(std::min(1., r + .5 - std::hypot(i + .5 - x, j + .5 - y)));
        if (a > 0) blend(pix[size_t(j) * w + i], c, a * alpha);
    }
}
void line(uint32_t* pix, int w, int h, double ax, double ay, double bx, double by, double wide, uint32_t c, float alpha) {
    // In short stretches: the square round a long slanting line is mostly empty.
    const double len = std::hypot(bx - ax, by - ay), r = wide * .5;
    const int n = std::max(1, int(len / 48));
    for (int k = 0; k < n; ++k) {
        const double x0 = ax + (bx - ax) * k / n, y0 = ay + (by - ay) * k / n, x1 = ax + (bx - ax) * (k + 1) / n,
                     y1 = ay + (by - ay) * (k + 1) / n;
        const int ia = std::max(0, int(std::min(x0, x1) - r - 1)), ib = std::min(w - 1, int(std::max(x0, x1) + r + 1)),
                  ja = std::max(0, int(std::min(y0, y1) - r - 1)), jb = std::min(h - 1, int(std::max(y0, y1) + r + 1));
        const double dx = x1 - x0, dy = y1 - y0, l2 = std::max(1e-9, dx * dx + dy * dy);
        for (int j = ja; j <= jb; ++j) for (int i = ia; i <= ib; ++i) {
            double u = ((i + .5 - x0) * dx + (j + .5 - y0) * dy) / l2;
            // The joint between two stretches belongs to one of them only.
            if ((k && u < 0) || (k + 1 < n && u >= 1)) continue;
            u = std::max(0., std::min(1., u));
            const float a = float(std::min(1., r + .5 - std::hypot(i + .5 - x0 - dx * u, j + .5 - y0 - dy * u)));
            if (a > 0) blend(pix[size_t(j) * w + i], c, a * alpha);
        }
    }
}

// ---- the way

void Net::open(std::shared_ptr<const Sheet> sheet) {
    sheet_ = std::move(sheet);
    nodes_.clear();
    goal_ = {};
    if (!sheet_) return;
    nodes_.resize(sheet_->nnodes);
    for (size_t i = 0; i < nodes_.size(); ++i) {
        nodes_[i].x = sheet_->x(sheet_->nodes[2 * i]);
        nodes_[i].z = sheet_->z(sheet_->nodes[2 * i + 1]);
    }
    for (size_t i = 0; i < sheet_->nedges; ++i) {
        nodes_[sheet_->edges[i].a].edges.push_back(int(i));
        nodes_[sheet_->edges[i].b].edges.push_back(int(i));
    }
}

Net::Hold Net::nearest(double x, double z, double reach, double yaw) const {
    Hold best;
    double score = reach;
    if (!sheet_) return best;
    for (size_t i = 0; i < sheet_->nedges; ++i) {
        const Edge& e = sheet_->edges[i];
        const uint16_t* p = sheet_->lines + 2 * size_t(e.first);
        double run = 0;
        for (int k = 0; k + 1 < e.count; ++k) {
            const double x0 = sheet_->x(p[2 * k]), z0 = sheet_->z(p[2 * k + 1]), dx = sheet_->x(p[2 * k + 2]) - x0, dz = sheet_->z(p[2 * k + 3]) - z0;
            const double l2 = dx * dx + dz * dz, len = std::sqrt(l2);
            if (l2 <= 0) continue;
            const double u = std::max(0., std::min(1., ((x - x0) * dx + (z - z0) * dz) / l2)), qx = x0 + dx * u, qz = z0 + dz * u;
            const double d = std::hypot(x - qx, z - qz), dir = std::atan2(dx, dz);
            // A wide street reaches further, and one that goes my way is rather mine.
            double value = std::max(0., d - e.width * .5) + d * .05;
            if (yaw < 1e8) value += 5. * (1 - std::fabs(std::cos(dir - yaw)));
            if (value < score && d < reach) {
                score = value;
                best.edge = int(i);
                best.along = run + len * u;
                best.off = d;
                best.x = qx;
                best.z = qz;
                best.yaw = dir;
            }
            run += len;
        }
    }
    return best;
}

bool Net::target(double x, double z) {
    goal_ = nearest(x, z, 90);
    cost_[0].clear();
    cost_[1].clear();
    tx_ = x;
    tz_ = z;
    return goal_.edge >= 0;
}

void Net::spread(bool driving, std::vector<double>& far, std::vector<int>& next) const {
    far.assign(nodes_.size(), 1e18);
    next.assign(nodes_.size(), -1);
    using Row = std::pair<double, int>;
    std::priority_queue<Row, std::vector<Row>, std::greater<Row>> todo;
    const auto cost = [&](const Edge& e) { return driving && (e.flags & OnFoot) ? 8. : 1.; };
    const Edge& g = sheet_->edges[goal_.edge];
    const auto start = [&](int n, double d) { if (d < far[n]) { far[n] = d; next[n] = goal_.edge; todo.push({d, n}); } };
    start(g.a, goal_.along * cost(g));
    if (!(driving && (g.flags & Round))) start(g.b, (g.length - goal_.along) * cost(g));
    while (!todo.empty()) {
        const Row r = todo.top();
        todo.pop();
        if (r.first > far[r.second]) continue;
        for (int i : nodes_[r.second].edges) {
            const Edge& e = sheet_->edges[i];
            // Found backwards, from the goal: a ring may be left at its end only.
            if (driving && (e.flags & Round) && e.b != r.second) continue;
            const int o = e.a == r.second ? e.b : e.a;
            const double d = r.first + e.length * cost(e);
            if (d >= far[o]) continue;
            far[o] = d;
            next[o] = i;
            todo.push({d, o});
        }
    }
}

double Net::way(double x, double z, bool driving, std::vector<Step>& out) const {
    out.clear();
    if (goal_.edge < 0) return -1;
    auto& far = cost_[driving];
    auto& next = next_[driving];
    if (far.empty()) spread(driving, far, next);
    const Hold at = nearest(x, z, 60);
    if (at.edge < 0) return -1;
    const Edge& e = sheet_->edges[at.edge];
    const bool ring = driving && (e.flags & Round);
    const double weigh = driving && (e.flags & OnFoot) ? 8. : 1.;
    const double via_a = ring ? 1e18 : far[e.a] + at.along * weigh, via_b = far[e.b] + (e.length - at.along) * weigh;
    // A piece of an edge from one distance along it to another.
    const auto piece = [&](int i, double s0, double s1, bool foot) {
        const Edge& q = sheet_->edges[i];
        const uint16_t* p = sheet_->lines + 2 * size_t(q.first);
        std::vector<Step> all;
        double run = 0;
        const double lo = std::min(s0, s1), hi = std::max(s0, s1);
        for (int k = 0; k < q.count; ++k) {
            const double px = sheet_->x(p[2 * k]), pz = sheet_->z(p[2 * k + 1]);
            if (k) {
                const double ox = sheet_->x(p[2 * k - 2]), oz = sheet_->z(p[2 * k - 1]), len = std::hypot(px - ox, pz - oz);
                for (double s : {lo, hi})
                    if (s > run && s < run + len) all.push_back({ox + (px - ox) * (s - run) / len, oz + (pz - oz) * (s - run) / len, foot});
                run += len;
            }
            if (run >= lo && run <= hi) all.push_back({px, pz, foot});
        }
        if (s1 < s0) std::reverse(all.begin(), all.end());
        out.insert(out.end(), all.begin(), all.end());
    };
    // On the carriageway already: from where she is to the middle of it a little further on, without a corner.
    const bool on = at.off < e.width * .5 + 1;
    out.push_back({x, z, !on});
    if (!on) out.push_back({at.x, at.z, true});
    double total = at.off;
    const bool same = at.edge == goal_.edge && !(ring && goal_.along < at.along);
    if (same && std::fabs(goal_.along - at.along) * weigh <= std::min(via_a, via_b)) {
        piece(at.edge, at.along, goal_.along, (e.flags & OnFoot) != 0);
        total += std::fabs(goal_.along - at.along);
    } else {
        if (std::min(via_a, via_b) > 1e17) { out.clear(); return -1; }
        int n = via_a < via_b ? e.a : e.b;
        piece(at.edge, at.along, via_a < via_b ? 0. : e.length, (e.flags & OnFoot) != 0);
        total += via_a < via_b ? at.along : e.length - at.along;
        for (size_t guard = 0; guard < nodes_.size() && next[n] >= 0; ++guard) {
            const int i = next[n];
            const Edge& q = sheet_->edges[i];
            const bool foot = (q.flags & OnFoot) != 0;
            const double from = q.a == n ? 0. : q.length;
            // The goal's own edge is taken to the goal, unless the way only passes along it.
            const double straight = std::fabs(goal_.along - from) * (driving && foot ? 8. : 1.);
            if (i == goal_.edge && std::fabs(straight - far[n]) < 1e-6) {
                piece(i, from, goal_.along, foot);
                total += std::fabs(goal_.along - from);
                break;
            }
            piece(i, from, q.length - from, foot);
            total += q.length;
            n = q.a == n ? q.b : q.a;
        }
    }
    out.push_back({goal_.x, goal_.z, out.back().foot && out.size() > 1});
    if (on) while (out.size() > 3 && std::hypot(out[1].x - x, out[1].z - z) < 5) out.erase(out.begin() + 1);
    out.push_back({tx_, tz_, true});
    return total + goal_.off;
}
} }
