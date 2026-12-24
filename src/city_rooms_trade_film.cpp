// See city_rooms_trade_film.h. Every shape is a piece of paper: it throws a small shadow, it has a grain, and it never lies
// quite where it lay a moment ago, because somebody's hand moved it between two pictures.
#include "city_rooms_trade_film.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace film {
namespace {
constexpr float kPi = 3.14159265f, kTau = 6.2831853f;
using Colour = uint32_t;                            // 0xRRGGBB
struct P { float x, y; };
using Shape = std::vector<P>;

uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
float rnd(uint32_t k) { return float(mix(k) >> 8) / 16777216.f; }
float clamp01(float x) { return (std::min)(1.f, (std::max)(0.f, x)); }
float ease(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
float span(float t, float a, float b) { return clamp01((t - a) / (b - a)); }
float lerp(float a, float b, float k) { return a + (b - a) * k; }
Colour blend(Colour a, Colour b, float k) {
    k = clamp01(k);
    const auto c = [&](int s) { return uint32_t(lerp(float(a >> s & 255), float(b >> s & 255), k)) << s; };
    return c(16) | c(8) | c(0);
}

class Table {                                       // under the camera
public:
    uint32_t tick = 0;                              // which picture this is
    float shadow = .30f, wobble = .55f, dx = 0, dy = 0, zoom = 1;    // the camera itself: zoom about the middle, then moved
    std::vector<float> px;                          // r g b
    uint32_t piece = 0;
    explicit Table(uint32_t k) : tick(k), px(size_t(kWide) * kHigh * 3) {}

    void grade(std::initializer_list<Colour> c, float y0 = 0, float y1 = float(kHigh)) {    // from above to below
        const std::vector<Colour> s(c);
        const Grain rough(3);
        for (int y = (std::max)(0, int(y0)); y < (std::min)(kHigh, int(y1)); ++y) {
            const float k = (float(y) - y0) / (y1 - y0) * float(s.size() - 1);
            const int i = (std::min)(int(s.size()) - 2, int(k));
            const Colour q = s.size() == 1 ? s[0] : blend(s[size_t(i)], s[size_t(i) + 1], k - float(i));
            const float* const rag = rough.row(y);
            for (int x = 0; x < kWide; ++x) {
                const float g = rough.at(rag, x);
                float* o = &px[size_t(y * kWide + x) * 3];
                for (int j = 0; j < 3; ++j) o[j] = float(q >> (16 - 8 * j) & 255) * g;
            }
        }
    }
    // Coordinates 0 .. 320, 0 .. 240, y down.
    void cut(const Shape& s, Colour c, float alpha = 1, float lift = 1.6f) {
        if (s.size() < 3) return;
        ++piece;
        Shape q;
        q.reserve(s.size());
        const uint32_t hand = piece * 977 + tick / 2 * 131;             // a piece keeps its place for two pictures
        const float ox = (rnd(hand) - .5f) * wobble, oy = (rnd(hand + 1) - .5f) * wobble, turn = (rnd(hand + 2) - .5f) * .010f * wobble;
        P m = {0, 0};
        for (const P& p : s) { m.x += p.x; m.y += p.y; }
        m.x /= float(s.size()); m.y /= float(s.size());
        for (const P& p : s) {
            const float x = p.x - m.x, y = p.y - m.y;
            const P a = {m.x + x - y * turn + ox, m.y + y + x * turn + oy};
            q.push_back({(a.x - 160) * zoom + 160 + dx, (a.y - 120) * zoom + 120 + dy});
        }
        if (lift > 0 && shadow > 0 && alpha > .9f) fill(q, 0x000000, shadow, lift * zoom * .8f, lift * zoom, false);
        fill(q, c, alpha, 0, 0, true);
    }
    void box(float x0, float y0, float x1, float y1, Colour c, float alpha = 1, float lift = 1.6f) { cut({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, c, alpha, lift); }
    void disc(float x, float y, float r, Colour c, float ry = 0, float alpha = 1, float lift = 1.6f, float turn = 0) {
        Shape s;
        const int n = (std::max)(12, (std::min)(64, int(r * 1.2f)));
        ry = ry > 0 ? ry : r;
        for (int i = 0; i < n; ++i) {
            const float a = kTau * float(i) / float(n), u = r * std::cos(a), v = ry * std::sin(a);
            s.push_back({x + u * std::cos(turn) - v * std::sin(turn), y + u * std::sin(turn) + v * std::cos(turn)});
        }
        cut(s, c, alpha, lift);
    }
    void line(const Shape& p, float w, Colour c, float alpha = 1, float lift = 1.2f) {      // a strip of paper with round ends, in one piece
        if (p.size() < 2) return;
        Shape a, b;
        for (size_t i = 0; i < p.size(); ++i) {
            const P f = p[i ? i - 1 : 0], t = p[i + 1 < p.size() ? i + 1 : i];
            float x = t.x - f.x, y = t.y - f.y;
            const float l = (std::max)(1e-3f, std::hypot(x, y));
            x /= l; y /= l;
            if (i == 0) for (int k = 0; k < 5; ++k) { const float g = kPi * (.5f + float(k + 1) / 6.f); a.push_back({p[i].x + (x * std::cos(g) - y * std::sin(g)) * w * .5f, p[i].y + (y * std::cos(g) + x * std::sin(g)) * w * .5f}); }
            a.push_back({p[i].x + y * w * .5f, p[i].y - x * w * .5f});
            b.push_back({p[i].x - y * w * .5f, p[i].y + x * w * .5f});
            if (i + 1 == p.size()) for (int k = 0; k < 5; ++k) { const float g = kPi * (-.5f + float(k + 1) / 6.f); a.push_back({p[i].x + (x * std::cos(g) - y * std::sin(g)) * w * .5f, p[i].y + (y * std::cos(g) + x * std::sin(g)) * w * .5f}); }
        }
        a.insert(a.end(), b.rbegin(), b.rend());
        cut(a, c, alpha, lift);
    }
    void glow(float x, float y, float r, Colour c, float much) {
        x = (x - 160) * zoom + 160 + dx; y = (y - 120) * zoom + 120 + dy; r *= zoom;
        for (int j = (std::max)(0, int(y - 2.5f * r)); j < (std::min)(kHigh, int(y + 2.5f * r)); ++j)
            for (int i = (std::max)(0, int(x - 2.5f * r)); i < (std::min)(kWide, int(x + 2.5f * r)); ++i) {
                const float d = ((float(i) - x) * (float(i) - x) + (float(j) - y) * (float(j) - y)) / (r * r), k = much * std::exp(-d);
                float* o = &px[size_t(j * kWide + i) * 3];
                for (int q = 0; q < 3; ++q) o[q] += (float(c >> (16 - 8 * q) & 255) - o[q]) * k;
            }
    }
    void dim(float k) { for (float& v : px) v *= k; }
private:
    struct Grain {                                  // one sheet of rough paper, every piece cut from another part of it
        const float* p; uint32_t x, y;
        explicit Grain(uint32_t seed) : p(paper_().data()), x(mix(seed) >> 8 & 511), y(mix(seed) & 255) {}
        const float* row(int j) const { return p + size_t((uint32_t(j) + y) & 255) * 512; }
        float at(const float* r, int i) const { return r[(uint32_t(i) + x) & 511]; }
    };
    static const std::vector<float>& paper_() {
        static const std::vector<float> p = [] {
            std::vector<float> q(256 * 512);
            for (uint32_t y = 0; y < 256; ++y) for (uint32_t x = 0; x < 512; ++x) q[y * 512 + x] = .955f + .06f * rnd((y * 641 + x) * 2654435u + 7919u) + .03f * rnd(((y >> 2) * 97 + (x >> 2)) * 40503u);
            return q;
        }();
        return p;
    }
    void fill(const Shape& s, Colour c, float alpha, float ox, float oy, bool paper) {
        float lo = 1e9f, hi = -1e9f;
        for (const P& p : s) { lo = (std::min)(lo, p.y + oy); hi = (std::max)(hi, p.y + oy); }
        const float col[3] = {float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)};
        static thread_local std::vector<float> cover;
        struct Edge { float x; int way; };
        static thread_local std::vector<Edge> at;
        cover.assign(size_t(kWide) + 2, 0);
        const Grain rough(piece);
        for (int y = (std::max)(0, int(std::floor(lo))); y <= (std::min)(kHigh - 1, int(hi)); ++y) {
            std::fill(cover.begin(), cover.end(), 0.f);
            int from = kWide, to = -1;
            for (int k = 0; k < 4; ++k) {
                const float sy = float(y) + (float(k) + .5f) * .25f;
                at.clear();
                for (size_t i = 0; i < s.size(); ++i) {
                    const P &a = s[i], &b = s[(i + 1) % s.size()];
                    const float ay = a.y + oy, by = b.y + oy;
                    if ((ay <= sy) == (by <= sy)) continue;
                    at.push_back({a.x + ox + (b.x - a.x) * (sy - ay) / (by - ay), by > ay ? 1 : -1});
                }
                std::sort(at.begin(), at.end(), [](const Edge& a, const Edge& b) { return a.x < b.x; });
                for (size_t i = 0, turns = 0; i + 1 < at.size(); ++i) {              // paper that overlaps itself is still paper
                    turns = size_t(int(turns) + at[i].way);
                    if (!turns) continue;
                    const float a = (std::max)(0.f, at[i].x), b = (std::min)(float(kWide), at[i + 1].x);
                    if (b <= a) continue;
                    const int ia = int(a), ib = (std::min)(kWide - 1, int(b));
                    from = (std::min)(from, ia); to = (std::max)(to, ib);
                    if (ia == ib) { cover[size_t(ia)] += (b - a) * .25f; continue; }
                    cover[size_t(ia)] += (float(ia + 1) - a) * .25f;
                    for (int x = ia + 1; x < ib; ++x) cover[size_t(x)] += .25f;
                    cover[size_t(ib)] += (b - float(ib)) * .25f;
                }
            }
            const float* const rag = rough.row(y);
            for (int x = from; x <= to; ++x) {
                const float k = (std::min)(1.f, cover[size_t(x)]) * alpha;
                if (k <= 0) continue;
                float* o = &px[size_t(y * kWide + x) * 3];
                const float g = paper ? rough.at(rag, x) : 1.f;
                for (int q = 0; q < 3; ++q) o[q] += (col[q] * g - o[q]) * k;
            }
        }
    }
};

// ------------------------------------------------------------------------------------------------ letters, cut with scissors
const char* strokes(char c) {                       // on a grid 4 wide and 6 high, from below; the comma lifts the scissors
    switch (c) {
        case 'A': return "00 26 40,12 32"; case 'B': return "00 06 36 45 44 33 03,33 42 41 30 00"; case 'C': return "45 36 16 05 01 10 30 41"; case 'D': return "00 06 26 44 42 20 00";
        case 'E': return "40 00 06 46,03 33"; case 'F': return "00 06 46,03 33"; case 'G': return "45 36 16 05 01 10 30 41 43 23"; case 'H': return "00 06,40 46,03 43"; case 'I': return "20 26";
        case 'J': return "01 10 20 31 36"; case 'K': return "00 06,46 02,13 40"; case 'L': return "06 00 40"; case 'M': return "00 06 22 46 40"; case 'N': return "00 06 40 46";
        case 'O': return "10 01 05 16 36 45 41 30 10"; case 'P': return "00 06 36 45 44 33 03"; case 'Q': return "10 01 05 16 36 45 41 30 10,22 40"; case 'R': return "00 06 36 45 44 33 03,23 40";
        case 'S': return "45 36 16 05 04 13 33 42 41 30 10 01"; case 'T': return "20 26,06 46"; case 'U': return "06 01 10 30 41 46"; case 'V': return "06 20 46"; case 'W': return "06 10 24 30 46";
        case 'X': return "00 46,06 40"; case 'Y': return "06 23 46,23 20"; case 'Z': return "06 46 00 40"; case '0': return "10 01 05 16 36 45 41 30 10"; case '1': return "14 26 20";
        case '2': return "05 16 36 45 44 00 40"; case '3': return "06 46 23 33 42 41 30 10 01"; case '4': return "30 36 02 42"; case '5': return "46 06 03 33 42 41 30 10 01";
        case '6': return "36 16 05 01 10 30 41 42 33 03"; case '7': return "06 46 10"; case '8': return "13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33"; case '9': return "10 30 41 45 36 16 05 04 13 43";
        case '.': return "20 21"; case '-': return "13 33"; case '\'': return "26 24"; case ',': return "21 10"; case '!': return "26 22,20 21"; case ':': return "20 21,23 24"; case '?': return "05 16 36 45 44 22,20 21";
        default: return "";
    }
}
float advance(char c) { return c == 'I' || c == '.' || c == '\'' || c == '!' || c == ',' || c == ':' ? 3.1f : c == ' ' ? 3.6f : c == 'M' || c == 'W' ? 7.6f : c == '1' ? 4.4f : 5.6f; }
float width(const char* s, float high) { float w = 0; for (; *s; ++s) w += advance(*s); return (w - 1.5f) * high / 6; }
// Its middle at x, its foot at y.
void words(Table& t, const char* s, float x, float y, float high, Colour c, float thick = .17f) {
    const float k = high / 6;
    x -= width(s, high) * .5f;
    for (; *s; ++s) {
        const float w = advance(*s) - 1.5f, squeeze = *s == 'M' || *s == 'W' ? w / 4 : *s == '1' ? .72f : 1.f, off = w < 2 ? 2 - w * .5f : 0;
        const float lean = (rnd(uint32_t(*s) * 31u + uint32_t(x)) - .5f) * .10f;
        for (const char* q = strokes(*s); *q;) {
            Shape p;
            while (*q && *q != ',') {
                if (*q == ' ') { ++q; continue; }
                const float u = (float(q[0] - '0') - off) * squeeze * k, v = float(q[1] - '0') * k;
                p.push_back({x + u + lean * v, y - v});
                q += 2;
            }
            if (*q) ++q;
            Shape part;                             // a strip that turns sharply is two strips
            for (size_t i = 0; i < p.size(); ++i) {
                part.push_back(p[i]);
                if (i && i + 1 < p.size()) {
                    const float ax = p[i].x - p[i - 1].x, ay = p[i].y - p[i - 1].y, bx = p[i + 1].x - p[i].x, by = p[i + 1].y - p[i].y;
                    if (ax * bx + ay * by < .35f * std::hypot(ax, ay) * std::hypot(bx, by)) { t.line(part, high * thick, c, 1, high * .05f); part = {p[i]}; }
                }
            }
            t.line(part, high * thick, c, 1, high * .05f);
        }
        x += advance(*s) * k;
    }
}
void words_fit(Table& t, const char* s, float x, float y, float high, float wide, Colour c, float thick = .17f) {
    const float w = width(s, high);
    words(t, s, x, y, w > wide ? high * wide / w : high, c, thick);
}

// ------------------------------------------------------------------------------------------------ who and what is in it
constexpr Colour SEA = 0x2E6E86, SEA2 = 0x3F8CA0, SEA3 = 0x1F5068, FOAM = 0xEDF2E8, SKIN = 0xEBB98F, COAT = 0x3C4A3E, CAP = 0x6B5A44, SCARF = 0xC23B33, PAPER = 0xF4EEDC, CHIP = 0xF2B93B, CHIP2 = 0xD8952A,
                 GULL = 0xF6F5EF, WING = 0xA9B2BA, BEAK = 0xF0A92E, INKY = 0x20242A, WOOD = 0x8A6246, IRON = 0x33424A;

void chip(Table& t, float x, float y, float l, float turn, float fat = 1) {
    const float c = std::cos(turn), s = std::sin(turn), a = l * .5f, b = l * .11f * fat;
    const auto at = [&](float u, float v) { return P{x + u * c - v * s, y + u * s + v * c}; };
    t.cut({at(-a, -b), at(a * .96f, -b * .9f), at(a, b), at(-a * .97f, b * 1.05f)}, CHIP);
    t.cut({at(-a * .9f, b * .25f), at(a * .92f, b * .2f), at(a * .95f, b * .9f), at(-a * .92f, b * .92f)}, CHIP2, .55f, 0);
}
void waves(Table& t, float y, float time, float deep = 90, float swing = 7) {
    const Colour c[4] = {SEA3, SEA, SEA2, SEA};
    for (int k = 0; k < 4; ++k) {
        Shape s;
        const float yy = y + deep * float(k) / 4.f, o = std::sin(time * (.8f + .13f * float(k)) + float(k) * 1.9f) * swing * (1 + .5f * float(k)), w = 34 + 9 * float(k);
        for (float x = -60; x <= 380; x += 4) s.push_back({x + o, yy - (3 + float(k)) * std::fabs(std::sin((x + float(k) * 17) / w * kPi))});
        s.push_back({380, 300}); s.push_back({-60, 300});
        t.cut(s, c[k]);
        for (int i = 0; i < 5; ++i) { const float x = float(i) * 80 + 40 * float(k % 2) + o - 20; t.line({{x, yy + 7}, {x + 14, yy + 5}, {x + 28, yy + 7}}, 1.6f, FOAM, .75f, 0); }
    }
}
// Standing or sitting by its feet at x y; s: its height. wing: 0 folded .. 1 up, .5 level; look: the beak, radians.
void gull(Table& t, float x, float y, float s, int way, float wing, float look = 0, bool feet = true, bool flying = false) {
    const float d = float(way);
    if (feet) for (float q : {-.06f, .10f}) { t.line({{x + q * s * d, y - s * .24f}, {x + q * s * d, y}, {x + (q + .09f) * s * d, y}}, s * .03f, BEAK, 1, .5f); }
    const float by = y - s * .42f, tilt = flying ? -.05f * d : -.30f * d;
    t.cut({{x - d * s * .56f, by - s * .02f}, {x - d * s * .30f, by - s * .12f}, {x - d * s * .26f, by + s * .08f}}, WING);
    t.disc(x, by, s * .36f, GULL, s * .20f, 1, 1.6f, tilt);
    const float hx = x + d * s * .30f, hy = by - s * (flying ? .10f : .32f);
    if (!flying) t.cut({{x + d * s * .10f, by - s * .06f}, {hx - d * s * .10f, hy}, {hx + d * s * .10f, hy + s * .06f}, {x + d * s * .33f, by + s * .02f}}, GULL, 1, 0);
    t.disc(hx, hy, s * .135f, GULL);
    const float c = std::cos(look), n = std::sin(look), bx = hx + d * s * .11f * c, byy = hy + s * .11f * n;
    t.cut({{bx + d * s * .04f * n, byy - s * .045f * c}, {bx + d * s * .25f * c, byy + s * .25f * n + s * .02f}, {bx - d * s * .03f * n, byy + s * .05f * c}}, BEAK);
    t.disc(hx + d * s * .045f, hy - s * .025f, s * .024f, INKY, 0, 1, 0);
    const float a = (wing - .5f) * 2.2f, l = s * (flying ? .95f : .52f);
    if (wing > .02f) {
        for (int q = 0; q < 2; ++q) {
            const float o = q ? d * s * .10f : -d * s * .04f, len = l * (q ? 1.f : .86f), ex = x + o - d * len * .55f * std::cos(a), ey = by - s * .10f - len * std::sin(a);
            t.cut({{x + o + d * s * .17f, by - s * .08f}, {lerp(x + o, ex, .55f) + d * s * .12f, lerp(by - s * .16f, ey, .62f) - s * .07f}, {ex, ey}, {lerp(x + o, ex, .5f) - d * s * .10f, lerp(by, ey, .45f) + s * .03f}, {x + o - d * s * .17f, by + s * .02f}}, q ? WING : 0x8E99A3);
            t.cut({{ex, ey}, {lerp(ex, x + o, .22f) + d * s * .02f, lerp(ey, by, .20f) - s * .03f}, {lerp(ex, x + o, .24f) - d * s * .06f, lerp(ey, by, .24f) + s * .02f}}, INKY, 1, 0);
        }
    } else t.cut({{x + d * s * .16f, by - s * .12f}, {x - d * s * .30f, by - s * .06f}, {x - d * s * .60f, by + s * .02f}, {x - d * s * .18f, by + s * .10f}, {x + d * s * .14f, by + s * .06f}}, WING);
}
// On the bench, seen from before him. arm: 0 the hand in the paper .. 1 at his mouth; mood: brows. cone 0: there is none.
void man(Table& t, float x, float y, float s, float arm, float mood, float cone, float look = 0, float lean = 0) {
    const float hx = x + lean * s * .20f, hy = y - s * .80f;
    for (float q : {-.13f, .13f}) {
        t.line({{x + q * s, y - s * .24f}, {x + q * s * 1.7f, y - s * .22f}, {x + q * s * 1.7f, y + s * .10f}}, s * .13f, 0x4A4C5C);
        t.line({{x + q * s * 1.7f, y + s * .13f}, {x + q * s * 1.7f + (q > 0 ? s * .07f : -s * .07f), y + s * .14f}}, s * .08f, INKY);
    }
    t.cut({{x - s * .21f, y - s * .18f}, {x + s * .21f, y - s * .18f}, {hx + s * .22f, y - s * .60f}, {hx + s * .12f, y - s * .68f}, {hx - s * .12f, y - s * .68f}, {hx - s * .22f, y - s * .60f}}, COAT);
    for (int i = 0; i < 3; ++i) t.disc(lerp(x, hx, .3f + .3f * float(i)), y - s * (.28f + .11f * float(i)), s * .017f, 0xC9B98E, 0, 1, 0);
    t.disc(hx, hy, s * .135f, SKIN, s * .155f);
    for (float q : {-1.f, 1.f}) t.disc(hx + q * s * .135f, hy, s * .03f, SKIN, s * .045f, 1, 0);
    t.disc(hx + look * s * .03f, hy + s * .02f, s * .03f, 0xD99A74, s * .04f, 1, .6f);
    for (float q : {-1.f, 1.f}) {
        t.disc(hx + q * s * .055f + look * s * .025f, hy - s * .03f, s * .014f, INKY, s * .019f, 1, 0);
        t.line({{hx + q * s * .085f + look * s * .02f, hy - s * (.065f + .015f * mood)}, {hx + q * s * .025f + look * s * .02f, hy - s * (.065f - .025f * mood)}}, s * .020f, 0x6A5442, 1, 0);
    }
    t.line({{hx - s * .07f, hy + s * .075f}, {hx, hy + s * .060f}, {hx + s * .07f, hy + s * .075f}}, s * .035f, 0x8A7560, 1, .4f);
    t.line({{hx - s * .13f, y - s * .655f}, {hx, y - s * .625f}, {hx + s * .13f, y - s * .655f}}, s * .085f, SCARF);
    t.cut({{hx + s * .05f, y - s * .64f}, {hx + s * .13f, y - s * .64f}, {hx + s * .12f, y - s * .42f}, {hx + s * .04f, y - s * .42f}}, SCARF);
    t.cut({{hx - s * .16f, hy - s * .07f}, {hx - s * .13f, hy - s * .18f}, {hx, hy - s * .215f}, {hx + s * .14f, hy - s * .17f}, {hx + s * .16f, hy - s * .07f}}, CAP);
    t.cut({{hx - s * .13f, hy - s * .085f}, {hx + s * .19f, hy - s * .085f}, {hx + s * .23f, hy - s * .045f}, {hx - s * .09f, hy - s * .055f}}, 0x57493A);
    // the arms, the paper
    const float px = x - s * .05f, py = y - s * .30f;
    if (cone > 0) {
        for (int i = 0; i < int(cone * 6 + .5f); ++i) chip(t, px - s * .06f + s * .028f * float(i), py - s * .11f - s * .02f * float(i % 3), s * .12f, 1.3f + .16f * float(i % 4), 1.3f);
        t.cut({{px - s * .11f, py - s * .09f}, {px + s * .12f, py - s * .10f}, {px + s * .03f, py + s * .12f}, {px - s * .03f, py + s * .12f}}, PAPER);
        t.cut({{px - s * .06f, py - s * .085f}, {px + s * .12f, py - s * .10f}, {px + s * .03f, py + s * .12f}}, 0xDCD4BE, .8f, 0);
    }
    t.line({{hx - s * .20f, y - s * .56f}, {x - s * .27f, y - s * .36f}, {px - s * .05f, py + s * .03f}}, s * .095f, 0x334036);
    t.disc(px - s * .03f, py + s * .03f, s * .045f, SKIN);
    const float ax = lerp(px + s * .06f, hx + s * .06f, arm), ay = lerp(py - s * .08f, hy + s * .11f, arm);
    t.line({{hx + s * .20f, y - s * .56f}, {lerp(x + s * .29f, x + s * .33f, arm), lerp(y - s * .36f, y - s * .48f, arm)}, {ax + s * .03f, ay + s * .01f}}, s * .095f, 0x334036);
    t.disc(ax, ay, s * .045f, SKIN);
}
void bench(Table& t, float x0, float x1, float y) {
    for (float q : {x0 + 14, x1 - 14}) { t.line({{q, y + 24}, {q, y - 34}}, 5, IRON); t.line({{q - 9, y + 24}, {q + 9, y + 24}}, 4, IRON); }
    for (int i = 0; i < 3; ++i) t.box(x0, y - 34 + 10 * float(i), x1, y - 27 + 10 * float(i), i % 2 ? 0x7C573E : WOOD);
    t.box(x0 - 2, y, x1 + 2, y + 6, 0x9A7050);
}
void promenade(Table& t, float time, float dusk, float sun) {
    t.grade({blend(0x9CC4D4, 0x2B2F58, dusk), blend(0xE8DDB8, 0xC9606A, dusk), blend(0xF6E6B4, 0xF6A85C, dusk)}, 0, 130);
    t.glow(236, sun, 46, blend(0xFFF6CC, 0xFFC46A, dusk), .8f);
    t.disc(236, sun, 17, blend(0xFFF2B0, 0xFF9A4C, dusk));
    for (int i = 0; i < 3; ++i) {
        const float x = std::fmod(40 + 110 * float(i) + time * 3.f, 380.f) - 30, y = 30 + 13 * float(i % 2);
        t.disc(x, y, 20, blend(0xFBFAF2, 0xE6A79A, dusk), 7); t.disc(x + 14, y - 5, 13, blend(0xFBFAF2, 0xE6A79A, dusk), 8);
    }
    waves(t, 122, time, 50, 5);
    if (dusk > 0) for (int i = 0; i < 6; ++i) t.line({{236 - 12.f + float(i % 2) * 8, 128 + 7 * float(i)}, {236 + 10.f - float(i % 2) * 5, 128 + 7 * float(i)}}, 2.4f, 0xFFC27A, .7f * dusk, 0);
    for (float x = 6; x < 320; x += 44) t.line({{x, 150}, {x, 186}}, 4, IRON);
    t.box(-6, 146, 326, 151, 0x486068); t.box(-6, 164, 326, 167, 0x486068);
    t.box(-6, 184, 326, 246, blend(0xCDBE9E, 0x8C7484, dusk));
    for (int i = 0; i < 6; ++i) t.line({{float(i) * 62 - 10, 240}, {float(i) * 52 + 24, 186}}, 1.4f, blend(0xB0A184, 0x6E5A6C, dusk), .8f, 0);
}
void eye(Table& t, float x, float y, float r, Colour iris, float open, float reflected) {      // with a chip in it
    t.disc(x, y, r, iris);
    for (int i = 0; i < 18; ++i) { const float a = kTau * float(i) / 18; t.line({{x + r * .52f * std::cos(a), y + r * .52f * std::sin(a)}, {x + r * .9f * std::cos(a + .06f), y + r * .9f * std::sin(a + .06f)}}, 2, blend(iris, 0x000000, .25f), .7f, 0); }
    t.disc(x, y, r * .50f, 0x0C0D10, 0, 1, 0);
    if (reflected > 0) chip(t, x, y, r * .62f * reflected, -.9f, 1.5f);
    t.disc(x - r * .28f, y - r * .30f, r * .10f, 0xFFFFFF, 0, .9f, 0);
    (void)open;
}

// ------------------------------------------------------------------------------------------------ The Last Chip
void chip_film(Table& t, float s) {
    if (s < 3.2f) {                                 // the leader
        t.grade({0xD9D3C2, 0xC9C2AE});
        const float k = s / 3.2f * 3, a = (k - std::floor(k)) * kTau;
        Shape w = {{160, 120}};
        for (int i = 0; i <= 40; ++i) w.push_back({160 + 230 * std::sin(a * float(i) / 40), 120 - 230 * std::cos(a * float(i) / 40)});
        t.cut(w, 0xA8A08C, 1, 0);
        for (float r : {84.f, 74.f}) { Shape q; for (int i = 0; i <= 60; ++i) q.push_back({160 + r * std::cos(kTau * float(i) / 60), 120 + r * std::sin(kTau * float(i) / 60)}); t.line(q, 2.4f, INKY, 1, 0); }
        t.line({{0, 120}, {320, 120}}, 1.6f, INKY, 1, 0); t.line({{160, 0}, {160, 240}}, 1.6f, INKY, 1, 0);
        const char n[2] = {char('3' - (std::min)(2, int(k))), 0};
        words(t, n, 160, 158, 76, INKY, .15f);
        return;
    }
    if (s < 6.6f) {                                 // the title
        t.grade({0x24506A, 0x2E6E86});
        waves(t, 168, s, 70, 9);
        const char* const a = "THE LAST CHIP";
        words_fit(t, a, 160, 112 - 4 * std::sin(s * 2), 44, 286, 0xF6E9C6, .20f);
        chip(t, 160, 134, 70 * ease((s - 3.7f) / .7f), .02f, 1.2f);
        if (s > 4.6f) words(t, "A FILM BY K. ORR", 160, 164, 13, 0xF6E9C6);
        return;
    }
    if (s < 13.f) {                                 // he eats
        promenade(t, s, .05f, 72);
        bench(t, 70, 206, 194);
        const float k = s * 1.25f, f = k - std::floor(k), arm = f < .3f ? ease(f / .3f) : f < .55f ? 1.f : 1 - ease((f - .55f) / .35f);
        man(t, 132, 196, 118, arm, 0, 1, 0);
        if (arm > .5f && f < .5f) chip(t, 139, 107, 11, 1.1f, 1.2f);
        const float g = ease((s - 9.6f) / 1.6f);
        if (s > 9.6f) gull(t, lerp(340, 262, g), lerp(40, 146, g), 40, -1, g < 1 ? .5f + .5f * std::sin(s * 14) : 0, .15f, g > .9f, g < 1);
        return;
    }
    if (s < 16.4f) {                                // one after the other
        t.grade({0x3C4A3E, 0x2E3A31});
        const int left = s < 13.9f ? 4 : s < 14.7f ? 3 : s < 15.5f ? 2 : 1;
        const float at[4][3] = {{150, 96, 1.45f}, {128, 104, 1.85f}, {172, 100, 1.15f}, {190, 110, .95f}};
        for (int i = left; i-- > 0;) chip(t, at[i][0], at[i][1], 88, at[i][2], 1.25f);
        t.cut({{84, 118}, {236, 112}, {186, 246}, {134, 246}}, PAPER);
        t.cut({{120, 118}, {236, 112}, {186, 246}}, 0xDDD5BF, .8f, 0);
        for (int i = 0; i < 4; ++i) t.line({{104 + 11 * float(i), 140 + 12 * float(i)}, {214 - 9 * float(i), 135 + 12 * float(i)}}, 1.2f, 0xB9B09A, .8f, 0);
        for (float q : {13.5f, 14.3f, 15.1f}) {     // the hand
            const float k = span(s, q - .1f, q + .75f), d = std::sin(k * kPi);
            if (k <= 0 || k >= 1) continue;
            const float x = lerp(360, 200, d), y = lerp(20, 74, d);
            t.line({{x + 110, y - 60}, {x + 30, y - 12}}, 46, 0x334036);
            t.disc(x + 14, y, 21, SKIN, 17); t.line({{x + 6, y + 4}, {x - 12, y + 13}}, 11, SKIN); t.line({{x + 10, y + 12}, {x - 7, y + 21}}, 10, SKIN);
            if (k > .5f) chip(t, x - 14, y + 24, 80, 1.2f, 1.25f);
        }
        return;
    }
    const auto beak = [&](float zoom) {
        t.grade({0xF6F5EF, 0xDADCD6});
        for (int i = 0; i < 16; ++i) t.line({{float(i) * 24 - 12, 30 + 26 * float(i % 3)}, {float(i) * 24 - 2, 44 + 26 * float(i % 3)}}, 2, 0xC2C6C2, .7f, 0);
        t.cut({{230, 120}, {330, 96}, {330, 214}, {248, 178}}, BEAK);
        t.cut({{250, 150}, {330, 146}, {330, 152}, {250, 154}}, 0xB87A1C, 1, 0);
        eye(t, 142, 112, 62 * zoom, 0xF2D24A, 1, 1);
        const float lid = 18 * ease((s - 17.2f) / .8f);
        t.cut({{40, 30}, {250, 30}, {238, 62 + lid}, {142, 46 + lid}, {60, 66 + lid}}, 0xE4E5DE);
        t.line({{58, 66 + lid}, {142, 45 + lid}, {238, 62 + lid}}, 4, 0x8E99A3, 1, 0);
    };
    const auto brows = [&](float zoom) {
        t.grade({SKIN, 0xDFA67C});
        for (float q : {-1.f, 1.f}) {
            const float x = 160 + q * 68 * zoom;
            t.disc(x, 128, 34 * zoom, 0xF6F1E4, 19 * zoom);
            t.disc(x + 3, 128, 13 * zoom, 0x5E7C8A, 0, 1, 0); t.disc(x + 3, 128, 7 * zoom, INKY, 0, 1, 0); t.disc(x, 124, 2.4f * zoom, 0xFFFFFF, 0, 1, 0);
            const float lid = 9 * ease((s - 19.2f) / .8f);
            t.cut({{x - 44 * zoom, 96}, {x + 44 * zoom, 96}, {x + 44 * zoom, 120 + lid - q * 3}, {x - 44 * zoom, 120 + lid + q * 3}}, 0xE2AB82);
            t.line({{x - 40 * zoom, 104 + q * 12}, {x + 40 * zoom, 104 - q * 12}}, 13 * zoom, 0x6A5442);
            for (int i = 0; i < 3; ++i) t.line({{x + q * 40 * zoom, 134 + 6 * float(i)}, {x + q * (54 + 4 * float(i)) * zoom, 136 + 9 * float(i)}}, 2, 0xB9805A, 1, 0);
        }
        t.cut({{-4, -4}, {324, -4}, {324, 66}, {160, 78}, {-4, 66}}, CAP);
        t.cut({{-4, 58}, {324, 58}, {324, 84}, {160, 94}, {-4, 84}}, 0x57493A);
        t.cut({{140, 128}, {180, 128}, {196, 220}, {124, 220}}, 0xE6B089, 1, 1);
    };
    if (s < 18.6f) return beak(1);
    if (s < 20.6f) return brows(1);
    if (s < 21.7f) { t.zoom = 1.35f; return beak(1.02f); }
    if (s < 22.7f) { t.zoom = 1.3f; t.dy = -14; return brows(1.04f); }
    if (s < 23.6f) {
        t.grade({0x3C4A3E, 0x20281F});
        t.glow(160, 100, 90, 0xFFE28A, .5f);
        chip(t, 160, 96, 150, 1.35f, 1.3f);
        t.cut({{60, 176}, {262, 168}, {240, 246}, {90, 246}}, PAPER);
        const float k = std::sin(span(s, 22.9f, 23.5f) * kPi) * 16;
        t.cut({{186, 40 - k}, {189, 37}, {186 + k, 34}, {189, 31}, {186, 28 - k * .2f}, {183, 31}, {186 - k, 34}, {183, 37}}, 0xFFFFFF, 1, 0);
        return;
    }
    if (s < 27.6f) {                                // both at once
        const float k = s - 23.6f, dive = ease(k / 1.1f), up = span(k, 1.1f, 4.f);
        promenade(t, s, .30f, 86);
        bench(t, 70, 206, 194);
        const float grab = k < 1.1f ? 0 : ease((k - 1.1f) / .3f);
        man(t, 132, 196 - 10 * grab, 118, grab, 1, .02f, .8f, .5f * grab);
        const float gx = k < 1.1f ? lerp(262, 150, dive) : lerp(150, -40, up), gy = k < 1.1f ? lerp(146, 150, dive) - 46 * std::sin(dive * kPi) : lerp(150, 30, up);
        gull(t, gx, gy, 46, -1, .5f + .5f * std::sin(s * 16), .3f, false, true);
        if (k < 1.1f) chip(t, 130, 146, 20, 1.3f, 1.3f);
        else chip(t, lerp(134, 176, up), 146 - 190 * std::sqrt(up), 20, 1.3f + k * 7, 1.3f);
        if (k > 1.05f && k < 1.45f) for (int i = 0; i < 9; ++i) { const float a = kTau * float(i) / 9; t.line({{140 + 16 * std::cos(a), 142 + 16 * std::sin(a)}, {140 + 34 * std::cos(a), 142 + 34 * std::sin(a)}}, 3.4f, 0xFFF4C2, 1, 0); }
        return;
    }
    if (s < 32.6f) {                                // it has all the time in the world
        const float k = s - 27.6f, space = ease(k / 2.4f);
        t.grade({blend(0x5E7FA8, 0x070A18, space), blend(0xE8B090, 0x1A1C3C, space)});
        for (int i = 0; i < 46; ++i) t.disc(rnd(uint32_t(i) * 3 + 1) * 320, rnd(uint32_t(i) * 3 + 2) * 240, .6f + rnd(uint32_t(i) * 3 + 3), 0xFFF8E0, 0, space * (.6f + .4f * std::sin(s * 5 + float(i))), 0);
        t.disc(lerp(300, 246, space), lerp(260, 66, space), 34, 0xF0E8CC);
        t.disc(lerp(300, 246, space) - 9, lerp(260, 66, space) + 6, 7, 0xD6CDB0, 0, 1, 0); t.disc(lerp(300, 246, space) + 11, lerp(260, 66, space) - 9, 5, 0xD6CDB0, 0, 1, 0);
        const float turn = 1.3f + k * 1.15f;
        t.glow(140, 128, 60, 0xFFD98A, .22f);
        chip(t, 140 + 6 * std::sin(k), 128 - 8 * std::sin(k * .7f), 110 * (.55f + .45f * std::fabs(std::cos(k * .5f))) , turn, 1.4f);
        return;
    }
    if (s < 35.4f) {                                // and then it has not
        const float k = s - 32.6f;
        t.grade({0x9A6A74, 0xD88A62}, 0, 90);
        waves(t, 84, s, 160, 6);
        if (k < .7f) chip(t, 160, lerp(-20, 128, k / .7f * k / .7f), 34, 1.3f + k * 9, 1.4f);
        else {
            for (int i = 0; i < 3; ++i) { const float r = (k - .7f - .28f * float(i)) * 48; if (r > 0) { Shape q; for (int j = 0; j <= 40; ++j) q.push_back({160 + r * std::cos(kTau * float(j) / 40), 132 + r * .32f * std::sin(kTau * float(j) / 40)}); t.line(q, 3, FOAM, clamp01(1.4f - r / 70), 0); } }
            if (k < 1.3f) for (int i = 0; i < 7; ++i) { const float a = -kPi * (.15f + .7f * float(i) / 6), q = (k - .7f) / .6f; t.disc(160 + 44 * q * std::cos(a), 130 + 70 * q * std::sin(a) + 60 * q * q, 3.4f * (1 - q * .5f), FOAM); }
        }
        return;
    }
    if (s < 38.f) {                                 // two heads over the rail
        t.grade({0x33375E, 0xC9606A, 0xF6A85C});
        t.zoom = 1.9f; t.dy = 26; t.dx = 14;
        const float nod = std::sin((s - 35.4f) * 2.4f) * 2;
        man(t, 118, 196 + nod, 118, 0, -.8f, 0, .6f, .1f);
        t.box(-60, 150, 380, 200, 0x33375E, 0, 0);
        gull(t, 196, 152 - nod, 44, -1, 0, .75f, true);
        t.box(-60, 150, 400, 157, 0x486068); t.box(-60, 157, 400, 260, 0x6E4A5C);
        return;
    }
    if (s < 47.4f) {                                // side by side
        const float k = s - 38.f, d = ease(k / 8);
        promenade(t, s, .45f + .55f * d, lerp(92, 124, d));
        bench(t, 70, 206, 194);
        const float share = ease((k - 3.2f) / 1.2f);
        man(t, 116, 196, 118, 0, -.3f, .02f, .7f * share, .25f * share);
        gull(t, 176, 194, 50, k < 4.4f ? 1 : -1, k > 5.2f && k < 5.9f ? .3f : 0, k < 4.4f ? .15f : .05f);
        if (k > 4.6f) {                             // half of the scarf
            const float a = ease((k - 4.6f) / .9f);
            t.line({{128 + 6 * share, 128}, {lerp(134, 152, a), lerp(140, 146, a)}, {lerp(136, 174, a), lerp(160, 152, a)}, {lerp(136, 184, a), lerp(172, 158, a)}}, 9, SCARF);
        }
        return;
    }
    if (s < 54.6f) {                                // somebody else's view of it
        const float k = s - 47.4f, x = 178 + 4 * std::sin(k * 1.3f), y = 16 + 104 * ease(k / 2.9f), in = ease((k - 1.f) / 2.f), bite = k > 3.f ? 1.f : 0.f;
        t.grade({0x2F7F8E, 0x14485E, 0x0B2A3E});
        for (int i = 0; i < 4; ++i) t.cut({{40 + 76 * float(i), 0}, {62 + 76 * float(i), 0}, {30 + 70 * float(i), 240}, {-14 + 70 * float(i), 240}}, 0x7CC2C0, .16f, 0);
        for (int i = 0; i < 6; ++i) { const float bx = 20 + 56 * float(i), sway = 8 * std::sin(s * 1.1f + float(i)); t.line({{bx, 246}, {bx + sway * .4f, 206}, {bx + sway, 170 - 8 * float(i % 3)}}, 9, i % 2 ? 0x2F6A48 : 0x3F7E50); }
        t.cut({{-4, 226}, {90, 214}, {200, 226}, {324, 212}, {324, 246}, {-4, 246}}, 0xB29A6A);
        const float fx = lerp(-70, 118, in), fy = 122 + 4 * std::sin(k * 2), open = bite > 0 ? (k < 4.6f ? .5f + .5f * std::sin(k * 15) : 0) : clamp01((k - 2.2f) / .6f);
        t.cut({{fx - 48, fy}, {fx - 84, fy - 24}, {fx - 76, fy}, {fx - 84, fy + 25}}, 0xD8752E);
        t.disc(fx, fy, 56, 0xEB8A38, 35);
        t.cut({{fx - 20, fy - 30}, {fx + 10, fy - 52}, {fx + 24, fy - 28}}, 0xD8752E);
        for (int i = 0; i < 9; ++i) { const float u = fx - 26 + 11 * float(i % 4), v = fy - 12 + 11 * float(i / 4) + 3 * float(i % 2); t.line({{u, v - 4}, {u + 4, v}, {u, v + 4}}, 1.7f, 0xC8662A, .9f, 0); }
        t.cut({{fx - 6, fy + 6}, {fx - 26, fy + 22}, {fx - 2, fy + 20}}, 0xD8752E);
        const float face = k > 5.f ? ease((k - 5.f) / .3f) : 0;            // it has noticed us
        t.cut({{fx + 58, fy + 4}, {fx + 34, fy + 6 - 11 * open}, {fx + 34, fy + 9 + 11 * open}}, 0x5A2418, 1, 0);
        t.disc(fx + 26 - 5 * face, fy - 11, 11.5f, 0xFBF8EC); t.disc(fx + lerp(30, 21, face), fy - 11, 5.4f, INKY, 0, 1, 0); t.disc(fx + lerp(32, 23, face), fy - 13, 1.6f, 0xFFFFFF, 0, 1, 0);
        if (face > 0) t.disc(fx + 4 - 5 * face, fy - 14, 9 * face, 0xFBF8EC), t.disc(fx + 4, fy - 14, 4.4f * face, INKY, 0, 1, 0);
        if (!bite) chip(t, x, y, 34, .5f + .5f * std::sin(k * 1.7f), 1.4f);
        if (k > 5.6f) for (int i = 0; i < 3; ++i) { const float b = k - 5.6f - .3f * float(i); if (b > 0) t.disc(fx + 62 + 5 * std::sin(b * 6), fy - 60 * b, 3 + 2 * float(i), 0xBFE6E4, 0, .8f); }
        return;
    }
    if (s < 61.f) {
        t.grade({0x24506A, 0x2E6E86});
        waves(t, 172, s, 70, 9);
        words(t, "THE END", 160, 104, 42, 0xF6E9C6, .20f);
        if (s > 56.4f) words(t, "NO FISH WERE HARMED.", 160, 134, 12, 0xF6E9C6);
        if (s > 57.9f) words(t, "ONE WAS FED.", 160, 154, 12, 0xF6E9C6);
        t.dim(1 - ease((s - 60.2f) / .8f));
        return;
    }
    t.grade({0x050507});
}

// ------------------------------------------------------------------------------------------------ over the counter
void limpet(Table& t, float x, float y, float s, float eyes, uint32_t seed) {
    t.cut({{x - s, y}, {x - s * .72f, y - s * .42f}, {x - s * .20f, y - s * .86f}, {x + s * .06f, y - s * .92f}, {x + s * .40f, y - s * .66f}, {x + s * .80f, y - s * .30f}, {x + s, y}}, rnd(seed) < .5f ? 0x9A8E72 : 0x867E6A);
    for (int i = 0; i < 7; ++i) { const float q = -.84f + .28f * float(i); t.line({{x + s * q, y - s * .05f}, {x + s * .02f + s * q * .10f, y - s * .84f}}, s * .035f, 0x5C5646, .8f, 0); }
    if (eyes > 0) for (float q : {-.26f, .22f}) { t.disc(x + s * q, y - s * .36f, s * .13f, 0xFF3A22, s * .13f * eyes, 1, 0); t.disc(x + s * q, y - s * .36f, s * .045f, 0x180404, s * .10f * eyes, 1, 0); }
}
void title(Table& t, const char* a, const char* b, float s, Colour back, Colour ink) {
    t.grade({back, blend(back, 0, .55f)});
    const float k = 1 + .10f * (1 - ease(s / .25f)) + .012f * s;
    t.zoom = k;
    if (!b[0]) { words_fit(t, a, 160, 138, 40, 280, ink, .21f); return; }
    words_fit(t, a, 160, 110, 40, 280, ink, .21f);
    words_fit(t, b, 160, 172, 40, 280, ink, .21f);
}
void nun(Table& t, float x, float y, float s, float step, Colour c) {
    const float a = std::sin(step) * s * .16f;
    t.line({{x, y - s * .3f}, {x + a, y}}, s * .08f, c, 1, 0); t.line({{x, y - s * .3f}, {x - a, y}}, s * .08f, c, 1, 0);
    t.cut({{x - s * .20f, y - s * .10f}, {x + s * .22f, y - s * .10f}, {x + s * .12f, y - s * .72f}, {x - s * .10f, y - s * .72f}}, c, 1, 0);
    t.disc(x + s * .02f, y - s * .84f, s * .13f, c, s * .15f, 1, 0);
    t.cut({{x + s * .02f, y - s * .98f}, {x - s * .22f, y - s * .60f}, {x + s * .02f, y - s * .62f}}, c, 1, 0);
    t.disc(x + s * .07f, y - s * .83f, s * .065f, 0xF3D9BE, s * .08f, 1, 0);
}
void copter(Table& t, float x, float y, float s, float spin) {
    t.disc(x, y, s * .30f, 0xF6C828, s * .18f);
    t.cut({{x + s * .12f, y - s * .10f}, {x + s * .92f, y - s * .13f}, {x + s * .92f, y - s * .06f}, {x + s * .12f, y + s * .09f}}, 0xF6C828);
    t.cut({{x + s * .86f, y - s * .08f}, {x + s * .98f, y - s * .30f}, {x + s * 1.03f, y - s * .30f}, {x + s * .96f, y - s * .02f}}, 0xF6C828);
    t.box(x - s * .02f, y - s * .27f, x + s * .02f, y - s * .14f, 0xF6C828);
    const float w = s * .78f * std::fabs(std::cos(spin));
    t.box(x - w, y - s * .29f, x + w, y - s * .26f, 0x4A4250);
    t.disc(x - s * .12f, y - s * .02f, s * .12f, 0xF6D9A0, s * .09f, 1, 0);
    for (float q : {-.14f, .13f}) t.line({{x + s * q, y + s * .13f}, {x + s * q, y + s * .24f}}, s * .025f, 0x2B2430);
    t.line({{x - s * .32f, y + s * .25f}, {x + s * .28f, y + s * .25f}}, s * .03f, 0x2B2430);
}
void sponge(Table& t, float x, float y, float s, float open, float band) {      // the Sergeant
    t.cut({{x - s * .80f, y - s * .62f}, {x + s * .80f, y - s * .62f}, {x + s, y + s * .66f}, {x + s * .90f, y + s * .80f}, {x - s * .90f, y + s * .80f}, {x - s, y + s * .66f}}, 0xEEBA5C);
    for (int i = 0; i < 14; ++i) t.disc(x + s * (1.7f * rnd(uint32_t(i) * 2 + 900) - .85f), y + s * (.9f * rnd(uint32_t(i) * 2 + 901) - .2f), s * (.02f + .03f * rnd(uint32_t(i) + 950)), 0xCE923E, 0, 1, 0);
    t.disc(x, y - s * .60f, s * .80f, 0xFFEC96, s * .24f);
    const float drop[6][2] = {{-.72f, .30f}, {-.44f, .10f}, {-.12f, .22f}, {.22f, .06f}, {.50f, .26f}, {.74f, .12f}};
    for (const auto& d : drop) t.line({{x + s * d[0], y - s * .60f}, {x + s * d[0], y - s * (.40f - d[1] * .6f)}}, s * .24f, 0xFFEC96, 1, 0);
    t.disc(x + s * .06f, y - s * .92f, s * .17f, 0xD61828); t.disc(x, y - s * .98f, s * .05f, 0xFFB0B0, 0, 1, 0);
    if (band > 0) {                                 // a tea towel, checked, its hem showing
        const Colour linen = 0xF6F2E4, check = 0x2856A8;
        const float end = x - s * .92f + s * 1.84f * band;
        if (band >= 1) {
            t.cut({{x + s * .84f, y - s * .15f}, {x + s * 1.24f, y - s * .36f}, {x + s * 1.36f, y - s * .08f}, {x + s * 1.10f, y - s * .04f}, {x + s * 1.34f, y + s * .20f}, {x + s * 1.12f, y + s * .32f}, {x + s * .84f, y + s * .05f}}, linen);
            t.line({{x + s * 1.24f, y - s * .36f}, {x + s * 1.36f, y - s * .08f}}, s * .05f, check, .6f, 0); t.line({{x + s * 1.34f, y + s * .20f}, {x + s * 1.12f, y + s * .32f}}, s * .05f, check, .6f, 0);
            t.line({{x + s * .96f, y - s * .20f}, {x + s * 1.05f, y - s * .02f}}, s * .035f, check, 1, 0); t.line({{x + s * .96f, y + s * .10f}, {x + s * 1.06f, y - s * .02f}}, s * .035f, check, 1, 0);
        }
        t.box(x - s * .92f, y - s * .17f, end, y + s * .06f, linen);
        for (int i = 0; i < 13; ++i) if (const float q = x + s * (-.86f + .143f * float(i)); q < end - s * .02f) t.line({{q, y - s * .17f}, {q, y + s * .06f}}, s * .035f, check, 1, 0);
        for (float q : {-.105f, -.02f, .045f}) t.line({{x - s * .92f, y + s * q}, {end, y + s * q}}, s * .03f, check, q > 0 ? .55f : .8f, 0);
    }
    for (float q : {-1.f, 1.f}) {
        if (open > .05f) { t.disc(x + q * s * .34f, y + s * .26f, s * .15f, 0xFCFAF4, s * .11f * open); t.disc(x + q * s * .34f, y + s * .27f, s * .06f, INKY, s * .06f * open, 1, 0); }
        else t.line({{x + q * s * .34f - s * .14f, y + s * .27f}, {x + q * s * .34f + s * .14f, y + s * .27f}}, s * .04f, 0x784619, 1, 0);
        t.line({{x + q * s * .34f - s * .19f, y + s * (q > 0 ? .20f : .10f)}, {x + q * s * .34f + s * .19f, y + s * (q > 0 ? .10f : .20f)}}, s * .07f, 0x784619, 1, 0);
    }
    t.line({{x - s * .26f, y + s * .58f}, {x + s * .24f, y + s * .52f}}, s * .06f, 0x783C1E, 1, 0);
}
constexpr float kLimpets = 18, kNuns = 15.5f, kSergeant = 14.5f;
void trailers(Table& t, float s) {
    if (s < kLimpets) {
        const Colour slime = 0x9CF26A, night = 0x0B1C20;
        if (s < 2) return title(t, "FROM THE", "DEEP", s, night, slime);
        if (s < 3.6f) return title(t, "OR NEARLY", "", s - 2, night, slime);
        if (s < 14.6f && !(s > 6.6f && s < 8.2f) && !(s > 11.4f && s < 12.8f)) {
            const float shut = s < 8.2f ? 0.f : 1.f, z = s < 6.6f ? 1 + .05f * (s - 3.6f) : s < 11.4f ? 1.5f + .07f * (s - 8.2f) : 2.3f + .1f * (s - 12.8f);
            t.zoom = z; t.dy = s < 6.6f ? 0.f : -26 * (z - 1);
            t.grade({0x14323A, 0x2F5A56, 0x1A3034});
            t.glow(250, 50, 30, 0xD8E6C8, .7f); t.disc(250, 50, 13, 0xE6EED6);
            waves(t, 118, s, 40, 4);
            t.cut({{-90, 176}, {30, 150}, {150, 158}, {270, 140}, {420, 168}, {420, 330}, {-90, 330}}, 0x2A2E30);
            t.box(96, 186, 236, 193, 0xE8D9A0);                              // a ruler: one wants to be fair to them
            for (int i = 0; i <= 14; ++i) t.line({{98 + 10 * float(i - (i == 14)), 186}, {98 + 10 * float(i - (i == 14)), i % 5 ? 189.f : 191.f}}, 1, INKY, 1, 0);
            const float gone = s < 6.6f ? 0 : s < 11.4f ? 1.5f : 3.f;
            const float eyes = shut * ease((s < 11.4f ? s - 9.f : 1.f) / .4f);
            limpet(t, 52, 178, 26, eyes, 3); limpet(t, 262, 172, 30, eyes, 9); limpet(t, 126 + gone, 186, 24, eyes, 5); limpet(t, 206, 214, 34, eyes, 12);
            return;
        }
        if (s > 6.6f && s < 8.2f) return title(t, "THEY ARE", "COMING", s - 6.6f, night, slime);
        if (s > 11.4f && s < 12.8f) return title(t, s < 12.1f ? "WEDNESDAY" : "MARCH", "", s < 12.1f ? s - 11.4f : s - 12.1f, night, slime);
        if (s < 17.f) { title(t, "ATTACK OF", "THE LIMPETS", s - 14.6f, 0x0E2C28, slime); return; }
        return title(t, "TWO HOURS", "FORTY-FOUR", s - 17.f, night, slime);
    }
    s -= kLimpets;
    if (s < kNuns) {
        const Colour night = 0x2B2430, gold = 0xFFD84A;
        if (s < 5.2f) {                             // over the hill, and counted
            t.grade({0x46A0D2, 0x96D2E8, 0xDEF0EC});
            t.cut({{-4, 170}, {60, 118}, {130, 160}, {230, 104}, {324, 156}, {324, 246}, {-4, 246}}, 0x78B096);
            t.cut({{-4, 190}, {90, 172}, {200, 186}, {324, 166}, {324, 246}, {-4, 246}}, 0x4E8C52);
            const float run = s * 74;
            int seen = 0;
            for (int i = 0; i < 11; ++i) {
                const float x = run - float(i) * 30 - (i == 10 ? 34.f : 0.f), hill = x < 90 ? lerp(190, 172, (x + 4) / 94) : x < 200 ? lerp(172, 186, (x - 90) / 110) : lerp(186, 166, (x - 200) / 124);
                if (x > 10) ++seen;
                if (x > -20 && x < 350) nun(t, x, hill + 2, 34, s * 13 + float(i) * 1.7f, night);
            }
            char n[3] = {seen > 9 ? '1' : char('0' + seen), seen > 9 ? char('0' + seen - 10) : char(0), 0};
            if (seen) words(t, n, 44, 66, 38, night, .2f);
            return;
        }
        if (s < 6.6f) return title(t, "THE LIMIT", "IS TEN", s - 5.2f, night, gold);
        if (s < 11.6f) {                            // one holds on to the other
            const float k = s - 6.6f, up = ease(k / 4);
            t.grade({0x46A0D2, 0x96D2E8, 0xDEF0EC});
            t.cut({{-4, 214 + 60 * up}, {80, 176 + 60 * up}, {170, 204 + 60 * up}, {324, 180 + 60 * up}, {324, 310}, {-4, 310}}, 0x78B096);
            t.cut({{-4, 226 + 60 * up}, {324, 222 + 60 * up}, {324, 310}, {-4, 310}}, 0x3E7A92);
            const float x = 196 - 30 * up + 5 * std::sin(k * 2.2f), y = 74 - 22 * up;
            copter(t, x, y, 84, s * 21);
            float px = x - 4, py = y + 22;
            for (int i = 0; i < 5; ++i) {
                const float sw = std::sin(k * 2 - float(i) * .5f) * 3 * float(i), nx = x - 4 + sw, ny = y + 44 + 25 * float(i);
                t.line({{px, py}, {nx, ny - 22}}, 2.2f, night, 1, 0);
                nun(t, nx, ny, 27, k * 6 + float(i), night);
                px = nx; py = ny - 2;
            }
            return;
        }
        if (s < 14.f) return title(t, "ELEVEN NUNS", "OF ST AGNES ROAD", s - 11.6f, 0x1E6A92, gold);
        return title(t, "PRAY", "FOR WIND", s - 14.f, night, gold);
    }
    s -= kNuns;
    const Colour khaki = 0x2E3A26, white = 0xFAF6EA;
    if (s < 1.7f) return title(t, "THEY RETIRED", "HIM", s, khaki, white);
    if (s < 9.f && !(s > 5.f && s < 6.4f)) {
        t.grade({0x1E2A30, 0x4A5A4A});
        if (s > 6.4f) for (int i = 0; i < 16; ++i) { const float a = kTau * float(i) / 16 + s * .1f; t.cut({{160, 150}, {160 + 400 * std::cos(a), 150 + 400 * std::sin(a)}, {160 + 400 * std::cos(a + .19f), 150 + 400 * std::sin(a + .19f)}}, 0xE8C860, .30f, 0); }
        t.box(-4, 196, 324, 246, 0x5A4030);
        t.disc(160, 202, 92, 0xE8E8E4, 13);
        const float lift = ease((s - 2.5f) / 1.4f), eyes = s < 4.2f ? 0.f : ease((s - 4.2f) / .4f), z = s > 6.4f ? 1 + .12f * (s - 6.4f) : 1.f;
        sponge(t, 160, 146, 52 * z, eyes, s > 6.4f ? ease((s - 6.5f) / .8f) : 0.f);
        for (int i = 0; i < 5; ++i) { const float k = std::fmod(s * .5f + .2f * float(i), 1.f); t.disc(110 + 25 * float(i) + 6 * std::sin(s * 3 + float(i)), 96 - 70 * k, 8 + 10 * k, 0xE6EAE4, 0, .38f * (1 - k) * lift, 0); }
        const float y = 200 - 190 * lift;           // the lid
        if (y > -90) {
            Shape q;
            for (int i = 0; i <= 24; ++i) q.push_back({160 + 82 * std::cos(kPi * (1 + float(i) / 24)), y + 104 * std::sin(kPi * (1 + float(i) / 24))});
            t.cut(q, 0xB4BAC0); t.line({{104, y - 40}, {126, y - 74}, {150, y - 88}}, 6, 0xE6EAEE, .9f, 0); t.disc(160, y - 108, 8, 0x8E949A); t.box(74, y - 3, 246, y + 4, 0x9AA0A6);
        }
        return;
    }
    if (s > 5.f && s < 6.4f) return title(t, "THEN THEY", "REHEATED HIM", s - 5.f, khaki, white);
    if (s < 12.4f) return title(t, "SERGEANT", "PUDDING", s - 9.f, 0x8A1A16, 0xFFEC96);
    title(t, "SERVES", "FOUR", s - 12.4f, khaki, white);
}

// ------------------------------------------------------------------------------------------------ what the tape does to it
void finish(Table& t, double when, float worn, std::vector<uint32_t>& out) {
    out.resize(size_t(kWide) * kHigh);
    const uint32_t k = uint32_t(when * kRate);
    const float roll = std::fmod(float(when) * 23.f, 900.f);        // a band that wanders up the picture now and then
    uint32_t noise = mix(k + 77);
    for (int y = 0; y < kHigh; ++y) {
        float shift = 0, dirt = 0;
        if (worn > 0) {
            const float d = std::fabs(float(kHigh - y) - roll);
            if (d < 9) { shift += (rnd(k * 31 + uint32_t(y)) - .5f) * 14 * worn * (1 - d / 9); dirt = .5f * worn * (1 - d / 9); }
            if (y > kHigh - 7) { shift += (6 + 8 * rnd(k * 17 + uint32_t(y))) * worn; dirt = .35f * worn; }         // the heads change over
            shift += .6f * worn * std::sin(float(y) * .21f + float(when) * 9);
        }
        const float* const row = &t.px[size_t(y * kWide) * 3];
        for (int x = 0; x < kWide; ++x) {
            const float at = (std::min)(float(kWide - 2), (std::max)(0.f, float(x) + shift)), f = at - std::floor(at);
            const int i = int(at);
            const float *const a = row + size_t(i) * 3, *const b = a + 3;
            float c[3];
            for (int q = 0; q < 3; ++q) c[q] = a[q] * (1 - f) + b[q] * f;
            if (worn > 0) {                         // colour is written coarser than light, and a little late
                const float light = c[0] * .30f + c[1] * .59f + c[2] * .11f;
                const float *const m4 = row + size_t((std::max)(0, i - 4)) * 3, *const m2 = row + size_t((std::max)(0, i - 2)) * 3, *const p2 = row + size_t((std::min)(kWide - 1, i + 2)) * 3;
                float far_[3];
                for (int q = 0; q < 3; ++q) far_[q] = (m4[q] + (m2[q] + a[q]) * 2 + p2[q]) * (1 / 6.f);
                const float dim_ = far_[0] * .30f + far_[1] * .59f + far_[2] * .11f;
                for (int q = 0; q < 3; ++q) c[q] += (light + (far_[q] - dim_) * 1.08f - c[q]) * worn;
                noise = noise * 1664525u + 1013904223u;
                const float n = float(noise >> 24) / 255.f;
                for (float& q : c) q += (n - .5f) * 16 * worn;
                if (dirt > 0 && rnd(k * 131 + uint32_t(y * 53 + x / 9)) < dirt) for (float& q : c) q = q * .4f + 150;
            }
            const auto byte = [](float v) { return uint32_t((std::min)(255.f, (std::max)(0.f, v))); };
            out[size_t(y * kWide + x)] = 0xFF000000u | byte(c[2]) << 16 | byte(c[1]) << 8 | byte(c[0]);
        }
    }
}
}

double length(int reel) { return reel == LastChip ? 62. : double(kLimpets + kNuns + kSergeant); }
void frame(int reel, double when, float worn, std::vector<uint32_t>& rgba) {
    when = (std::max)(0., when);
    const uint32_t k = uint32_t(when * kRate);
    Table t(k);
    const float s = float(double(k) / kRate);
    if (reel == LastChip) chip_film(t, s);
    else trailers(t, float(std::fmod(double(s), length(Trailers))));
    finish(t, when, worn, rgba);
}
void card(const char* text, uint32_t back, double when, std::vector<uint32_t>& rgba) {
    Table t(uint32_t(when * kRate));
    char a[2][40] = {};
    const char* const cut = strchr(text, '|');
    const size_t n = cut ? size_t(cut - text) : strlen(text);
    memcpy(a[0], text, (std::min)(n, sizeof a[0] - 1));
    if (cut) memcpy(a[1], cut + 1, (std::min)(strlen(cut + 1), sizeof a[1] - 1));
    title(t, a[0], a[1], float(when), back, 0xFAF3E2);
    t.dim(ease(float(when) / .5f));
    finish(t, when, .6f, rgba);
}
void snow(double when, std::vector<uint32_t>& rgba) {
    rgba.resize(size_t(kWide) * kHigh);
    const uint32_t k = uint32_t(when * 25) * 7919u;
    for (int y = 0; y < kHigh; ++y) for (int x = 0; x < kWide; ++x) {
        const uint32_t v = uint32_t(20 + 170 * rnd(k + uint32_t(y * 173 + x / 2)) * (.7f + .3f * rnd(k + uint32_t(y) * 3 + 5)));
        rgba[size_t(y * kWide + x)] = 0xFF000000u | v << 16 | v << 8 | v;
    }
}
} } }
