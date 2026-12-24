// The names on the town plan. For every scale they are placed once, on the whole sheet and by rank, so that nothing
// moves or vanishes while one pans; the words themselves are drawn when they are first seen. See map_plan.h.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef near
#undef far
#include "map_plan.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>

namespace trmap { namespace plan {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t rgb(int r, int g, int b) { return uint32_t(r) << 16 | uint32_t(g) << 8 | uint32_t(b); }
inline void blend(uint32_t& d, uint32_t c, float a) {
    if (a <= 0.004f) return;
    const int k = int(std::min(1.f, a) * 256.f + .5f);
    const uint32_t rb = ((d & 0xff00ff) * (256 - k) + (c & 0xff00ff) * k) >> 8 & 0xff00ff;
    const uint32_t g = ((d & 0xff00) * (256 - k) + (c & 0xff00) * k) >> 8 & 0xff00;
    d = 0xff000000u | rb | g;
}

struct Face {
    int px = 16;                    // height of an em
    bool bold = false, slant = false;
    int track = 0;                  // between letters
    bool operator<(const Face& o) const {
        return px != o.px ? px < o.px : bold != o.bold ? bold < o.bold : slant != o.slant ? slant < o.slant : track < o.track;
    }
};
// How a sort of name is written. until: the scale from which it is gone.
struct Style { Face face; uint32_t ink = 0; float halo = 2; double until = 1e9; };

struct Word {                       // coverage of the letters and of the paper round them
    int w = 0, h = 0, ox = 0, oy = 0;       // ox, oy: from the point it belongs to
    std::vector<uint8_t> ink, halo;
};

struct Letter { double x, y, turn; };       // a letter's middle, and its line's turn (0 to the right, clockwise)

// Letters by GDI, larger than needed and brought down: no hinting, the same width at every place.
struct Glyphs {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    uint32_t* pix = nullptr;
    int w = 0, h = 0;
    bool ko = false;
    std::map<Face, HFONT> fonts;
    ~Glyphs() {
        if (dc) DeleteDC(dc);
        if (bmp) DeleteObject(bmp);
        forget();
    }
    void forget() {
        for (auto& f : fonts) DeleteObject(f.second);
        fonts.clear();
    }
    static int fine(const Face& f) { return f.px < 26 ? 4 : f.px < 44 ? 3 : 2; }
    bool room(int nw, int nh) {
        if (dc && nw <= w && nh <= h) return true;
        if (dc) DeleteDC(dc);
        if (bmp) DeleteObject(bmp);
        w = std::max(w, (nw + 255) & ~255);
        h = std::max(h, (nh + 63) & ~63);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        dc = bmp ? CreateCompatibleDC(nullptr) : nullptr;
        if (!dc) { w = h = 0; return false; }
        SelectObject(dc, bmp);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        pix = static_cast<uint32_t*>(bits);
        return true;
    }
    void use(const Face& f) {
        auto& at = fonts[f];
        if (!at) {
            const bool slant = f.slant && !ko;
            at = CreateFontW(-f.px * fine(f), 0, 0, 0, f.bold ? FW_BOLD : FW_SEMIBOLD, slant, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                             slant ? L"Georgia" : ko ? L"Malgun Gothic" : L"Segoe UI");
        }
        SelectObject(dc, at);
        SetTextCharacterExtra(dc, f.track * fine(f));
    }
    // How wide a word is, in pixels of the picture; ends: up to the end of every letter.
    double measure(const std::wstring& s, const Face& f, std::vector<double>* ends = nullptr) {
        if (s.empty() || !room(64, 64)) return 0;
        use(f);
        std::vector<INT> dx(s.size());
        SIZE sz{};
        GetTextExtentExPointW(dc, s.c_str(), int(s.size()), 0, nullptr, dx.data(), &sz);
        const double k = 1. / fine(f);
        if (ends) {
            ends->clear();
            for (INT v : dx) ends->push_back((v - f.track * fine(f) * .5) * k);
        }
        return (sz.cx - f.track * fine(f)) * k;
    }
    // The word on one line, large, white on black, from (4, 4) on: its width and height there.
    SIZE strip(const std::wstring& s, const Face& f) {
        SIZE sz{};
        if (!room(64, 64)) return sz;
        use(f);
        GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &sz);
        sz.cx += f.px;                              // the last letter may lean out
        if (!room(int(sz.cx) + 8, int(sz.cy) + 8)) return SIZE{};
        use(f);
        for (int y = 0; y < std::min(h, int(sz.cy) + 8); ++y)
            memset(pix + size_t(y) * w, 0, size_t(std::min(w, int(sz.cx) + 8)) * 4);
        TextOutW(dc, 4, 4, s.c_str(), int(s.size()));
        GdiFlush();
        return sz;
    }
    // The strip at twice the picture's size, the rest averaged away: what a turned letter is read from.
    std::vector<float> twice;
    int tw = 0, th = 0;
    void halve(const SIZE& sz, int k) {
        const int step = std::max(1, k / 2);            // 4 and 5 to two, 3 and 2 stay as they are
        tw = (int(sz.cx) + 8 + step - 1) / step;
        th = (int(sz.cy) + 8 + step - 1) / step;
        twice.assign(size_t(tw) * th, 0.f);
        for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) {
            unsigned sum = 0;
            for (int j = 0; j < step && y * step + j < h; ++j)
                for (int i = 0; i < step && x * step + i < w; ++i) sum += pix[size_t(y * step + j) * w + x * step + i] & 255;
            twice[size_t(y) * tw + x] = float(sum) / float(step * step);
        }
    }
    float at(float x, float y) const {
        const float fx = x - .5f, fy = y - .5f;
        const int i = int(fx), j = int(fy);
        if (fx < 0 || fy < 0 || i + 1 >= tw || j + 1 >= th) return 0;
        const float u = fx - float(i), v = fy - float(j);
        const float* a = twice.data() + size_t(j) * tw + i;
        const float* b = a + tw;
        return (a[0] * (1 - u) + a[1] * u) * (1 - v) + (b[0] * (1 - u) + b[1] * u) * v;
    }
    static void soften(Word& out, float radius) {   // the paper round the letters: a blur made hard
        const int r = std::max(1, int(std::lround(radius)));
        std::vector<float> a(out.ink.begin(), out.ink.end()), b(a.size());
        for (int pass = 0; pass < 2; ++pass) {
            for (int y = 0; y < out.h; ++y) {
                float sum = 0;
                const float* s = a.data() + size_t(y) * out.w;
                float* d = b.data() + size_t(y) * out.w;
                for (int x = -r; x < out.w; ++x) {
                    if (x + r < out.w) sum += s[x + r];
                    if (x - r - 1 >= 0) sum -= s[x - r - 1];
                    if (x >= 0) d[x] = sum / float(2 * r + 1);
                }
            }
            for (int x = 0; x < out.w; ++x) {
                float sum = 0;
                for (int y = -r; y < out.h; ++y) {
                    if (y + r < out.h) sum += b[size_t(y + r) * out.w + x];
                    if (y - r - 1 >= 0) sum -= b[size_t(y - r - 1) * out.w + x];
                    if (y >= 0) a[size_t(y) * out.w + x] = sum / float(2 * r + 1);
                }
            }
        }
        out.halo.resize(a.size());
        for (size_t i = 0; i < a.size(); ++i) out.halo[i] = uint8_t(std::min(255.f, std::max(float(out.ink[i]), a[i] * 5.f)));
    }
    Word flat(const std::wstring& s, const Face& f, float halo) {
        Word out;
        const SIZE sz = strip(s, f);
        const int k = fine(f), pad = int(halo * 2) + 2;
        if (!sz.cx) return out;
        const int nw = (int(sz.cx) - f.px + k - 1) / k, nh = (int(sz.cy) + k - 1) / k;
        out.w = nw + 2 * pad;
        out.h = nh + 2 * pad;
        out.ink.assign(size_t(out.w) * out.h, 0);
        for (int y = 0; y < nh; ++y) for (int x = 0; x < nw; ++x) {
            unsigned sum = 0;
            for (int j = 0; j < k && 4 + y * k + j < h; ++j) {
                const uint32_t* row = pix + size_t(4 + y * k + j) * w + 4 + x * k;
                for (int i = 0; i < k && 4 + x * k + i < w; ++i) sum += row[i] & 255;
            }
            out.ink[size_t(y + pad) * out.w + x + pad] = uint8_t(sum / unsigned(k * k));
        }
        out.ox = -out.w / 2;
        out.oy = -out.h / 2;
        soften(out, halo);
        return out;
    }
    Word bent(const std::wstring& s, const Face& f, float halo, const std::vector<Letter>& put) {
        Word out;
        std::vector<double> ends;
        measure(s, f, &ends);
        const SIZE sz = strip(s, f);
        if (!sz.cx || put.size() != s.size()) return out;
        const int k = fine(f), pad = int(halo * 2) + 2;
        halve(sz, k);
        const double half = f.px * .85;
        double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
        for (const Letter& p : put) {
            x0 = std::min(x0, p.x);
            x1 = std::max(x1, p.x);
            y0 = std::min(y0, p.y);
            y1 = std::max(y1, p.y);
        }
        out.ox = int(std::floor(x0 - half)) - pad;
        out.oy = int(std::floor(y0 - half)) - pad;
        out.w = int(std::ceil(x1 + half)) + pad - out.ox;
        out.h = int(std::ceil(y1 + half)) + pad - out.oy;
        if (out.w > 4000 || out.h > 4000) return Word();
        out.ink.assign(size_t(out.w) * out.h, 0);
        const int step = std::max(1, k / 2);
        const float per = float(k) / float(step), middle = float(4 + sz.cy * .5) / float(step);     // pixels of `twice` to one
        const float hang = f.slant ? float(f.px) * .16f * per : .8f * per;                          // italics lean over
        for (size_t i = 0; i < s.size(); ++i) {
            const float a = float((i ? ends[i - 1] : 0) * k + 4) / float(step), b = float(ends[i] * k + 4) / float(step), c = float(std::cos(put[i].turn)),
                        n = float(std::sin(put[i].turn)), gx = float(put[i].x - out.ox), gy = float(put[i].y - out.oy), mid = (a + b) * .5f,
                        reach = std::hypot((b - a) * .5f / per, float(f.px) * .66f) + 1.5f;
            const int xa = std::max(0, int(gx - reach)), xb = std::min(out.w - 1, int(gx + reach)), ya = std::max(0, int(gy - reach)),
                      yb = std::min(out.h - 1, int(gy + reach));
            for (int y = ya; y <= yb; ++y) {
                uint8_t* row = out.ink.data() + size_t(y) * out.w;
                for (int x = xa; x <= xb; ++x) {
                    const float dx = float(x) + .5f - gx, dy = float(y) + .5f - gy, u = (dx * c + dy * n) * per + mid, v = (dy * c - dx * n) * per + middle;
                    if (u < a - hang - 1 || u > b + hang + 1 || v < 0 || v > float(th)) continue;
                    // Four points a quarter of a pixel from the middle, along the letter's own axes.
                    const float o = per * .25f;
                    float sum = 0;
                    for (int q = 0; q < 4; ++q) {
                        const float uu = u + (q & 1 ? o : -o);
                        if (uu >= a - hang && uu <= b + hang) sum += at(uu, v + (q & 2 ? o : -o));
                    }
                    if (sum > 0) row[x] = uint8_t(std::max(float(row[x]), std::min(255.f, sum * .25f)));
                }
            }
        }
        soften(out, halo);
        return out;
    }
};

// What is taken already: discs in pixels of the level, found by squares of 64.
struct Taken {
    struct Disc { double x, y, r; };
    std::vector<Disc> all;
    std::unordered_map<uint64_t, std::vector<int>> cells;
    static uint64_t key(int i, int j) { return uint64_t(uint32_t(i)) << 32 | uint32_t(j); }
    static int cell(double v) { return int(std::floor(v / 64)); }
    void add(double x, double y, double r) {
        const int n = int(all.size());
        all.push_back({x, y, r});
        for (int i = cell(x - r); i <= cell(x + r); ++i) for (int j = cell(y - r); j <= cell(y + r); ++j) cells[key(i, j)].push_back(n);
    }
    bool free(double x, double y, double r) const {
        for (int i = cell(x - r); i <= cell(x + r); ++i) for (int j = cell(y - r); j <= cell(y + r); ++j) {
            const auto it = cells.find(key(i, j));
            if (it == cells.end()) continue;
            for (int n : it->second) {
                const Disc& d = all[size_t(n)];
                const double dx = d.x - x, dy = d.y - y, s = d.r + r;
                if (dx * dx + dy * dy < s * s) return false;
            }
        }
        return true;
    }
};

struct Path {                                       // a line in pixels of the level
    std::vector<double> x, y, at;
    double length() const { return at.empty() ? 0 : at.back(); }
    void point(double s, double& px, double& py) const {
        size_t k = size_t(std::upper_bound(at.begin(), at.end(), s) - at.begin());
        k = std::max<size_t>(1, std::min(k, at.size() - 1));
        const double t = std::max(0., std::min(1., (s - at[k - 1]) / std::max(1e-9, at[k] - at[k - 1])));
        px = x[k - 1] + (x[k] - x[k - 1]) * t;
        py = y[k - 1] + (y[k] - y[k - 1]) * t;
    }
    double turn(double s, double reach) const {     // the way it goes there, over a letter's reach
        double ax, ay, bx, by;
        point(std::max(0., s - reach), ax, ay);
        point(std::min(length(), s + reach), bx, by);
        return std::atan2(by - ay, bx - ax);
    }
};

struct Put {
    int name = -1;                                  // of the sheet; -2 - i: an extra
    double x = 0, y = 0;                            // its point, whole pixels of the level
    bool sign = false, plate = false;
    int tx = 0, ty = 0;                             // the word's middle, from the point
    std::wstring text;
    Style style;
    std::vector<Letter> letters;                    // of a word along a line, from the point
    int hw = 0, hh = 0;                             // half the word's box
    std::shared_ptr<Word> word;
};
struct Plate { std::vector<Put> puts; uint64_t used = 0; };

}  // namespace

struct Names::Impl {
    std::shared_ptr<const Sheet> sheet;
    double ui = 1;
    bool ko = false, night = false;
    std::vector<Blot> blots;
    std::vector<Extra> extras;
    std::vector<uint8_t> known;
    Glyphs glyphs;
    std::map<int, Plate> levels;
    uint64_t clock = 0;
    std::vector<Box> boxes;
    std::unordered_map<uint32_t, std::vector<std::pair<double, double>>> written;       // while placing: where a street's name is already

    // At night the same colours, light on dark.
    static uint32_t lit(uint32_t c) {
        const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, low = std::min(r, std::min(g, b));
        const auto up = [&](int v) { return std::min(255, 200 + (v - low) / 2); };
        return rgb(up(r), up(g), up(b));
    }
    int px(double at1080) const { return std::max(ko ? 13 : 12, int(std::lround(at1080 * ui))); }
    double icon() const { return std::max(8., 10 * ui); }
    Style style(uint8_t what, double z, bool major) const {
        Style s;
        s.halo = float(std::max(1.6, 2.1 * ui));
        const double grow = std::min(1.2, .94 + z * .018);          // a little larger near by
        const auto as = [&](double size, uint32_t ink, bool bold = false) {
            s.face.px = px(size);
            s.face.bold = bold;
            s.ink = night && what != RoadNumber ? lit(ink) : ink;
        };
        switch (what) {
            case Quarter: as(ko ? 21 : 20, rgb(124, 104, 88), true); s.face.track = std::max(1, int(1.5 * ui)); s.until = 13; break;
            case Plaza: as(16 * grow, rgb(122, 88, 44)); break;
            case Green: as(16 * grow, rgb(58, 102, 48)); break;
            case Street: as((major ? 17 : 15.5) * grow, major ? rgb(50, 44, 40) : rgb(78, 70, 62)); break;
            case Landmark: as(16.5 * grow, rgb(118, 46, 36)); break;
            case Shop: as(16 * grow, rgb(150, 34, 28)); break;
            case Waters: as(19 * grow, rgb(62, 108, 136)); s.face.slant = true; s.face.track = std::max(1, int(2 * ui)); break;
            case Station: as(17 * grow, rgb(40, 40, 46), true); break;
            case Country: as(17 * grow, rgb(92, 74, 42)); break;
            case RoadNumber: as(15, rgb(255, 255, 250), true); break;
            case Mansion: as(20, rgb(118, 46, 36), true); s.until = 14; break;
            default: as(16, rgb(40, 60, 90)); break;
        }
        return s;
    }

    // A word on its own line: a row of discs. take: they are mine from now on.
    bool flat(Taken& taken, double cx, double cy, double wide, double tall, bool take) const {
        const double gap = 3 * ui, r = tall * .5 + gap;
        const int n = std::max(1, int(std::ceil(wide / (r * 1.1))));
        for (int i = 0; i <= n; ++i) {
            const double x = cx - wide * .5 + wide * i / n;
            if (take) taken.add(x, cy, r - gap * .5);
            else if (!taken.free(x, cy, r - gap * .5)) return false;
        }
        return true;
    }
    bool settle(Put& p, Taken& taken, double dx, double dy, double wide, Plate& out) const {
        const double tall = p.style.face.px;
        if (!flat(taken, p.x + dx, p.y + dy, wide, tall, false)) return false;
        flat(taken, p.x + dx, p.y + dy, wide, tall, true);
        p.tx = int(std::lround(dx));
        p.ty = int(std::lround(dy));
        p.hw = int(wide * .5) + 1;
        p.hh = int(tall * .6) + 1;
        out.puts.push_back(p);
        return true;
    }

    void place(int level, Plate& out) {
        const Sheet& s = *sheet;
        const double scale = level_scale(level, ui), z = scale / ui, north = s.south + s.span;
        const auto X = [&](double x) { return std::round((x - s.west) * scale); };
        const auto Y = [&](double v) { return std::round((north - v) * scale); };
        Taken taken;
        for (const Blot& b : blots) taken.add(X(b.x), Y(b.z), b.r);
        struct Turn { int rank; float scale, wide; int name; };
        std::vector<Turn> order;
        for (size_t i = 0; i < s.nnames; ++i)
            if (s.names[i].scale <= z && !(s.names[i].flags & Whole)) order.push_back({s.names[i].rank, s.names[i].scale, -s.names[i].width, int(i)});
        for (size_t i = 0; i < extras.size(); ++i) order.push_back({extras[i].rank, 0, 0, -2 - int(i)});
        std::sort(order.begin(), order.end(), [](const Turn& a, const Turn& b) {
            return a.rank != b.rank ? a.rank < b.rank : a.scale != b.scale ? a.scale < b.scale : a.wide != b.wide ? a.wide < b.wide : a.name < b.name;
        });
        written.clear();
        for (const Turn& t : order) {
            Put p;
            p.name = t.name;
            if (t.name < -1) {                      // from outside: a car, an objective that is told
                const Extra& e = extras[size_t(-2 - t.name)];
                p.style = style(Mine, z, false);
                if (e.colour) p.style.ink = night ? lit(e.colour) : e.colour;
                p.text = e.text;
                p.sign = e.sign != 0;
                p.x = X(e.x);
                p.y = Y(e.z);
                beside(p, taken, out, e.r);
                continue;
            }
            const Name& n = s.names[t.name];
            p.style = style(n.what, z, n.rank < 40);
            // The city's own name belongs to the view from afar only, as the quarters' do to the middle one.
            if (n.what == Quarter && n.rank < 10) {
                if (z >= 2.) continue;
                p.style.face.px = px(33);
                p.style.face.track = std::max(2, int(4 * ui));
                p.style.ink = night ? rgb(226, 214, 200) : rgb(96, 74, 60);
            }
            if (z >= p.style.until) continue;
            p.text = s.word(n, ko);
            if (n.what == RoadNumber) { plates(n, p, taken, scale, out); continue; }
            if (n.count > 1 && (n.flags & Part)) { along(n, p, taken, scale, z, out); continue; }
            p.x = X(s.x(n.at[0]));
            p.y = Y(s.z(n.at[1]));
            if (n.sign) {
                p.sign = true;
                if ((n.flags & Unseen) && !(size_t(t.name) < known.size() && known[size_t(t.name)])) p.text.clear();
                beside(p, taken, out);
                continue;
            }
            const double wide = glyphs.measure(p.text, p.style.face), tall = p.style.face.px;
            if (n.what == Landmark) {               // on its house, else next to it
                beside(p, taken, out);
                continue;
            }
            // A square's or a park's name stays on it.
            const double keep = n.what == Quarter || n.what == Mansion || n.what == Waters || n.what == Country ? 1e9 : n.width * scale * .5;
            for (double off : {0., -1.1, 1.1, -2.2, 2.2, -3.3, 3.3})
                if (std::fabs(off * tall) <= std::max(tall * .6, keep) && settle(p, taken, 0, off * tall, wide, out)) break;
        }
    }

    // A sign on the spot and the word to one side of it.
    void beside(Put& p, Taken& taken, Plate& out, double stands = 0) {
        const double sign = p.sign ? icon() : stands;
        if (p.sign && !taken.free(p.x, p.y, sign)) return;
        if (p.sign) taken.add(p.x, p.y, sign);
        if (p.text.empty()) { out.puts.push_back(p); return; }
        const double wide = glyphs.measure(p.text, p.style.face), tall = p.style.face.px;
        // On its own house if it can, a little higher or lower if need be.
        if (sign <= 0) for (double off : {0., -.7, .7, -1.4, 1.4}) if (settle(p, taken, 0, off * tall, wide, out)) return;
        const double side = sign + (sign > 0 ? 4 : 3) * ui + wide * .5, up = sign + tall * .74 + (sign > 0 ? 2 * ui : 0), slant = tall * .8;
        const double at[8][2] = {{side, 0}, {-side, 0}, {0, up}, {0, -up}, {side, slant}, {-side, slant}, {side, -slant}, {-side, -slant}};
        for (const auto& a : at) if (settle(p, taken, a[0], a[1], wide, out)) return;
        if (p.sign) { p.text.clear(); out.puts.push_back(p); }
    }

    Path path(const Name& n, double scale) const {
        const Sheet& s = *sheet;
        const double north = s.south + s.span;
        Path q;
        for (uint32_t i = 0; i < n.count; ++i) {
            const uint16_t* v = s.lines + 2 * size_t(n.first + i);
            const double x = (s.x(v[0]) - s.west) * scale, y = (north - s.z(v[1])) * scale;
            if (!q.x.empty() && std::hypot(x - q.x.back(), y - q.y.back()) < .5) continue;
            q.at.push_back(q.x.empty() ? 0 : q.at.back() + std::hypot(x - q.x.back(), y - q.y.back()));
            q.x.push_back(x);
            q.y.push_back(y);
        }
        return q;
    }

    void along(const Name& n, const Put& like, Taken& taken, double scale, double z, Plate& out) {
        const Path q = path(n, scale);
        const Face& f = like.style.face;
        std::vector<double> ends;
        const double wide = glyphs.measure(like.text, f, &ends), whole = q.length();
        if (q.x.size() < 2 || wide + f.px > whole) return;
        const double every = (n.what == Waters ? 1300 : z > 12 ? 1000 : 780) * ui;
        const int many = std::max(1, int(whole / every));
        // The same street's other stretches count as well: no name twice in one glance.
        auto& got = written[n.en];
        for (int i = 0; i < many; ++i) {
            const double home = whole * (i + .5) / many, step = f.px * .8, reach = many > 1 ? whole / many * .42 : whole * .5;
            for (int k = 0; k * step * .5 <= reach; ++k) {
                const double mid = home + (k & 1 ? 1 : -1) * ((k + 1) / 2) * step;
                if (mid - wide * .5 < f.px * .4 || mid + wide * .5 > whole - f.px * .4) continue;
                double x, y;
                q.point(mid, x, y);
                bool apart = true;
                for (const auto& g : got) apart = apart && std::hypot(g.first - x, g.second - y) > every * .62;
                if (apart && write(like, q, mid, wide, ends, taken, out)) { got.push_back({x, y}); break; }
            }
        }
    }
    bool write(const Put& like, const Path& q, double mid, double wide, const std::vector<double>& ends, Taken& taken, Plate& out) const {
        const Face& f = like.style.face;
        double ax, ay, bx, by;
        q.point(mid - wide * .5, ax, ay);
        q.point(mid + wide * .5, bx, by);
        const bool back = bx < ax - 1e-6 || (std::fabs(bx - ax) <= 1e-6 && by > ay);        // words read from left to right
        Put p = like;
        p.letters.resize(p.text.size());
        double last = 0, least = 1e9, most = -1e9;
        for (size_t i = 0; i < p.text.size(); ++i) {
            const double at = ((i ? ends[i - 1] : 0) + ends[i]) * .5 - wide * .5, s = mid + (back ? -at : at);
            Letter& l = p.letters[i];
            q.point(s, l.x, l.y);
            l.turn = q.turn(s, f.px * .9) + (back ? kPi : 0);
            while (l.turn > kPi) l.turn -= 2 * kPi;
            while (l.turn <= -kPi) l.turn += 2 * kPi;
            if (i) {
                while (l.turn - last > kPi) l.turn -= 2 * kPi;
                while (l.turn - last < -kPi) l.turn += 2 * kPi;
                if (std::fabs(l.turn - last) > .42) return false;
            }
            last = l.turn;
            least = std::min(least, l.turn);
            most = std::max(most, l.turn);
        }
        if (most - least > 1.15) return false;
        const double r = f.px * .5 + 1.5 * ui;
        const int discs = std::max(2, int(std::ceil(wide / (r * 1.2))));
        std::vector<Taken::Disc> mine;
        for (int i = 0; i <= discs; ++i) {
            Taken::Disc d{0, 0, r};
            q.point(mid - wide * .5 + wide * i / discs, d.x, d.y);
            if (!taken.free(d.x, d.y, r)) return false;
            mine.push_back(d);
        }
        for (const auto& d : mine) taken.add(d.x, d.y, d.r);
        p.x = std::round((mine.front().x + mine.back().x) * .5);
        p.y = std::round((mine.front().y + mine.back().y) * .5);
        for (Letter& l : p.letters) {
            l.x -= p.x;
            l.y -= p.y;
            p.hw = std::max(p.hw, int(std::fabs(l.x) + f.px * .6));
            p.hh = std::max(p.hh, int(std::fabs(l.y) + f.px * .6));
        }
        out.puts.push_back(std::move(p));
        return true;
    }

    void plates(const Name& n, const Put& like, Taken& taken, double scale, Plate& out) {
        const Path q = path(n, scale);
        const double wide = glyphs.measure(like.text, like.style.face), tall = like.style.face.px * 1.3, whole = q.length(), every = 620 * ui;
        if (q.x.size() < 2) return;
        const int many = std::max(1, int(whole / every));
        for (int i = 0; i < many; ++i) for (int k = 0; k < 9; ++k) {
            const double s = whole * (i + .5) / many + (k & 1 ? 1 : -1) * ((k + 1) / 2) * 40 * ui;
            if (s < 20 * ui || s > whole - 20 * ui) continue;
            double x, y;
            q.point(s, x, y);
            if (!flat(taken, x, y, wide + tall * .5, tall, false)) continue;
            flat(taken, x, y, wide + tall * .5, tall, true);
            Put p = like;
            p.plate = true;
            p.x = std::round(x);
            p.y = std::round(y);
            p.hw = int(wide * .5 + tall * .4);
            p.hh = int(tall * .55);
            out.puts.push_back(p);
            break;
        }
    }

    static void print(uint32_t* pix, int pitch, int w, int h, const Word& q, int x, int y, uint32_t colour, uint32_t paper, float alpha) {
        const int x0 = std::max(0, x), x1 = std::min(w, x + q.w), y0 = std::max(0, y), y1 = std::min(h, y + q.h);
        for (int j = y0; j < y1; ++j) {
            const size_t row = size_t(j - y) * q.w;
            uint32_t* d = pix + size_t(j) * pitch;
            for (int i = x0; i < x1; ++i) {
                const uint8_t a = q.halo[row + size_t(i - x)], b = q.ink[row + size_t(i - x)];
                if (a) blend(d[i], paper, a * (.86f / 255.f) * alpha);
                if (b) blend(d[i], colour, b * (1.f / 255.f) * alpha);
            }
        }
    }
    static void board(uint32_t* pix, int pitch, int w, int h, int x, int y, int hw, int hh, double ui, float alpha) {
        const int r = std::max(2, int(3 * ui)), x0 = x - hw, x1 = x + hw, y0 = y - hh, y1 = y + hh;
        for (int j = std::max(0, y0 - 1); j <= std::min(h - 1, y1 + 1); ++j)
            for (int i = std::max(0, x0 - 1); i <= std::min(w - 1, x1 + 1); ++i) {
                const double dx = std::max(0., std::max(double(x0 + r - i), double(i - (x1 - r)))),
                             dy = std::max(0., std::max(double(y0 + r - j), double(j - (y1 - r)))), d = std::hypot(dx, dy);
                blend(pix[size_t(j) * pitch + i], d > r - std::max(1., ui) ? rgb(250, 248, 238) : rgb(38, 96, 72),
                      float(std::max(0., std::min(1., r + .7 - d))) * alpha);
            }
    }
};

Names::Names() : me_(new Impl) {}
Names::~Names() = default;
void Names::open(std::shared_ptr<const Sheet> sheet, double ui, bool ko, bool night) {
    Impl& m = *me_;
    if (m.sheet == sheet && std::fabs(m.ui - ui) < 1e-6 && m.ko == ko && m.night == night) return;
    m.sheet = std::move(sheet);
    m.ui = ui;
    if (m.ko != ko) m.glyphs.forget();
    m.ko = m.glyphs.ko = ko;
    m.night = night;
    m.levels.clear();
}
void Names::around(std::vector<Blot> blots, std::vector<Extra> extras, std::vector<uint8_t> known) {
    Impl& m = *me_;
    const auto same = [&] {
        if (blots.size() != m.blots.size() || extras.size() != m.extras.size() || known != m.known) return false;
        for (size_t i = 0; i < blots.size(); ++i) {
            const Blot &a = blots[i], &b = m.blots[i];
            if (std::fabs(a.x - b.x) > .02 || std::fabs(a.z - b.z) > .02 || a.r != b.r) return false;
        }
        for (size_t i = 0; i < extras.size(); ++i) {
            const Extra &a = extras[i], &b = m.extras[i];
            if (std::fabs(a.x - b.x) > .02 || std::fabs(a.z - b.z) > .02 || a.text != b.text || a.colour != b.colour) return false;
        }
        return true;
    };
    if (same()) return;
    m.blots = std::move(blots);
    m.extras = std::move(extras);
    m.known = std::move(known);
    m.levels.clear();
}

void Names::draw(uint32_t* pix, int pitch, int w, int h, double cx, double cz, int level, float alpha, const std::vector<Hole>& holes) {
    Impl& m = *me_;
    m.boxes.clear();
    if (!m.sheet || alpha <= 0) return;
    auto it = m.levels.find(level);
    if (it == m.levels.end()) {
        if (m.levels.size() > 5) {                  // the words of a scale long left
            auto old = m.levels.begin();
            for (auto k = m.levels.begin(); k != m.levels.end(); ++k) if (k->second.used < old->second.used) old = k;
            m.levels.erase(old);
        }
        it = m.levels.emplace(level, Plate{}).first;
        m.place(level, it->second);
    }
    it->second.used = ++m.clock;
    const Sheet& s = *m.sheet;
    const double scale = level_scale(level, m.ui), r = m.icon();
    // The same corner as Tiles::compose has.
    const int X0 = int(std::round((cx - s.west) * scale - w * .5)), Y0 = int(std::round((s.south + s.span - cz) * scale - h * .5));
    for (Put& p : it->second.puts) {
        const int x = int(p.x) - X0, y = int(p.y) - Y0;
        if (x + p.tx + p.hw + 40 < 0 || x + p.tx - p.hw - 40 > w || y + p.ty + p.hh + 40 < 0 || y + p.ty - p.hh - 40 > h) continue;
        const Extra* extra = p.name < -1 ? &m.extras[size_t(-2 - p.name)] : nullptr;
        const bool seen = x > r && y > r && x < w - r && y < h - r;
        if (p.sign && !seen) continue;              // a word without its sign says nothing
        bool covered = false;
        if (p.sign) for (const Hole& o : holes) covered = covered || (x + r > o.x0 && x - r < o.x1 && y + r > o.y0 && y - r < o.y1);
        if (covered) continue;
        if (p.sign) {
            const uint8_t what = extra ? uint8_t(Mine) : s.names[p.name].what;
            const uint32_t c = extra ? (extra->colour ? extra->colour : rgb(40, 60, 90)) : what == Shop ? rgb(172, 48, 38)
                               : what == Station ? rgb(52, 52, 60) : what == Landmark || what == Mansion ? rgb(118, 46, 36) : rgb(92, 74, 42);
            sign_icon(pix, pitch, h, x + .5, y + .5, r, extra ? extra->sign : s.names[p.name].sign, c, alpha);
            m.boxes.push_back({p.name, x - r, y - r, x + r, y + r, true});
        }
        if (p.text.empty()) continue;
        // A name is there when all of it is: over the last few pixels to the window's edge it comes and goes softly.
        double in = std::min(std::min(x + p.tx - p.hw, w - (x + p.tx + p.hw)), std::min(y + p.ty - p.hh, h - (y + p.ty + p.hh)));
        for (const Hole& o : holes)
            in = std::min(in, double(std::max(std::max(o.x0 - (x + p.tx + p.hw), x + p.tx - p.hw - o.x1), std::max(o.y0 - (y + p.ty + p.hh), y + p.ty - p.hh - o.y1))));
        const float a = alpha * float(std::max(0., std::min(1., in / (7 * m.ui))));
        if (a <= .02f) continue;
        if (p.plate) Impl::board(pix, pitch, w, h, x, y, p.hw, p.hh, m.ui, a);
        if (!p.word)
            p.word = std::make_shared<Word>(p.letters.empty() ? m.glyphs.flat(p.text, p.style.face, p.plate ? 1.f : p.style.halo)
                                                              : m.glyphs.bent(p.text, p.style.face, p.style.halo, p.letters));
        Impl::print(pix, pitch, w, h, *p.word, x + p.tx + p.word->ox, y + p.ty + p.word->oy, p.style.ink,
                    p.plate ? rgb(38, 96, 72) : m.night ? rgb(18, 22, 26) : rgb(251, 249, 241), a);
        m.boxes.push_back({p.name, double(x + p.tx - p.hw), double(y + p.ty - p.hh), double(x + p.tx + p.hw), double(y + p.ty + p.hh), false});
    }
}
const std::vector<Names::Box>& Names::drawn() const { return me_->boxes; }
size_t Names::placed() const {
    size_t n = 0;
    for (const auto& l : me_->levels) n += l.second.puts.size();
    return n;
}
int Names::clashes() const {
    const Plate* last = nullptr;
    for (const auto& l : me_->levels) if (!last || l.second.used > last->used) last = &l.second;
    struct Dot { double x, y, r; const Put* of; };
    std::vector<Dot> dots;
    if (last) for (const Put& p : last->puts) {
        const double r = p.style.face.px * .4;
        for (const Letter& l : p.letters) dots.push_back({p.x + l.x, p.y + l.y, r, &p});
        if (p.letters.empty() && !p.text.empty())
            for (double x = -p.hw + r; x <= p.hw - r; x += r) dots.push_back({p.x + p.tx + x, p.y + p.ty, r, &p});
        if (p.sign) dots.push_back({p.x, p.y, me_->icon(), &p});
    }
    int n = 0;
    for (size_t i = 0; i < dots.size(); ++i) for (size_t j = i + 1; j < dots.size(); ++j)
        n += dots[i].of != dots[j].of && std::hypot(dots[i].x - dots[j].x, dots[i].y - dots[j].y) < dots[i].r + dots[j].r - .5;
    return n;
}
int Names::at(int px, int py) const {
    for (const Box& b : me_->boxes)
        if (b.name >= 0 && b.sign && px >= b.x0 - 3 && px <= b.x1 + 3 && py >= b.y0 - 3 && py <= b.y1 + 3) return b.name;
    return -1;
}

// ---- signs: a disc of one colour, what it stands for left white in it

void sign_icon(uint32_t* pix, int pitch, int h, double cx, double cy, double r, uint8_t sign, uint32_t colour, float alpha) {
    const auto put = [&](auto shape, uint32_t c) {          // shape(u, v): how far inside, in radii
        const double reach = r * 1.2;
        const int x0 = std::max(0, int(cx - reach - 1)), x1 = std::min(pitch - 1, int(cx + reach + 1)), y0 = std::max(0, int(cy - reach - 1)),
                  y1 = std::min(h - 1, int(cy + reach + 1));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            const float a = float(std::max(0., std::min(1., shape((x + .5 - cx) / r, (y + .5 - cy) / r) * r + .5)));
            if (a > 0) blend(pix[size_t(y) * pitch + x], c, a * alpha);
        }
    };
    const auto any = [](std::initializer_list<double> v) { return std::max(v); };
    const auto ball = [](double u, double v, double x, double y, double q) { return q - std::hypot(u - x, v - y); };
    const auto ring = [&](double u, double v, double x, double y, double outer, double inner) {
        return std::min(ball(u, v, x, y, outer), -ball(u, v, x, y, inner));
    };
    const auto box = [](double u, double v, double x0, double y0, double x1, double y1) {
        return std::min(std::min(u - x0, x1 - u), std::min(v - y0, y1 - v));
    };
    const auto bar = [](double u, double v, double x0, double y0, double x1, double y1, double t) {
        const double dx = x1 - x0, dy = y1 - y0, k = std::max(0., std::min(1., ((u - x0) * dx + (v - y0) * dy) / (dx * dx + dy * dy)));
        return t - std::hypot(u - x0 - dx * k, v - y0 - dy * k);
    };
    put([&](double u, double v) { return ball(u, v, 0, 0, 1.16); }, rgb(252, 250, 243));
    put([&](double u, double v) { return ball(u, v, 0, 0, 1.); }, colour);
    put([&](double u, double v) {
        switch (sign) {
            case Pub: return any({box(u, v, -.44, -.5, .24, .52), ring(u, v, .26, .06, .3, .16)});            // a mug
            case Cafe:                                                                                        // a cup, steam over it
                return any({std::min(box(u, v, -.5, -.08, .36, .56), ball(u, v, -.07, -.06, .6)), ring(u, v, .36, .14, .25, .13),
                            bar(u, v, -.24, -.5, -.18, -.24, .065), bar(u, v, .06, -.5, .12, -.24, .065)});
            case Food:                                                                                        // knife and fork
                return any({bar(u, v, .24, -.5, .24, .54, .09), box(u, v, .2, -.52, .42, .02), bar(u, v, -.26, -.1, -.26, .54, .085),
                            bar(u, v, -.44, -.52, -.44, -.2, .05), bar(u, v, -.26, -.52, -.26, -.2, .05), bar(u, v, -.08, -.52, -.08, -.2, .05),
                            bar(u, v, -.44, -.16, -.08, -.16, .07)});
            case Goods: return any({box(u, v, -.44, -.2, .44, .5), v < -.18 ? ring(u, v, 0, -.2, .3, .19) : -1.});    // a bag
            case Play: return any({ring(u, v, 0, 0, .56, .42), bar(u, v, 0, -.18, 0, .18, .1)});                     // a coin
            case Books: return any({box(u, v, -.54, -.38, -.05, .4), box(u, v, .05, -.38, .54, .4)});
            case Church: return any({box(u, v, -.1, -.6, .1, .58), box(u, v, -.36, -.3, .36, -.1)});
            case Home: return any({box(u, v, -.38, -.06, .38, .48), std::min(-.02 - v, (.58 + v - std::fabs(u)) * .7)});
            case Museum:                                                                                      // columns under a gable
                return any({std::min(-.2 - v, (.62 + v - std::fabs(u) * .62) * .8), box(u, v, -.52, .4, .52, .54), box(u, v, -.42, -.12, -.26, .34),
                            box(u, v, -.08, -.12, .08, .34), box(u, v, .26, -.12, .42, .34)});
            case Trains:
                return any({std::min(box(u, v, -.38, -.56, .38, .3), -box(u, v, -.26, -.42, .26, -.1)), bar(u, v, -.24, .36, -.42, .6, .07),
                            bar(u, v, .24, .36, .42, .6, .07)});
            case Port:                                                                                        // an anchor
                return any({ring(u, v, 0, -.46, .16, .07), bar(u, v, 0, -.3, 0, .5, .075), v > .1 ? ring(u, v, 0, .02, .56, .4) : -1.,
                            bar(u, v, -.24, -.16, .24, -.16, .07)});
            case Light:                                                                                       // a tower and its beams
                return any({std::min(box(u, v, -.3, -.2, .3, .56), .2 + v * .2 - std::fabs(u)), box(u, v, -.12, -.5, .12, -.26),
                            bar(u, v, .26, -.38, .58, -.5, .055), bar(u, v, -.26, -.38, -.58, -.5, .055)});
            case Car: case Garage:
                return any({box(u, v, -.58, -.02, .58, .26), box(u, v, -.34, -.32, .34, .02), ball(u, v, -.32, .28, .15), ball(u, v, .32, .28, .15)});
            case Post:                                                                                        // a letter
                return std::min(box(u, v, -.56, -.36, .56, .38), -std::max(bar(u, v, -.56, -.34, 0, .1, .05), bar(u, v, .56, -.34, 0, .1, .05)));
            case Police: {                                                                                    // a badge: a shield, a star cut out of it
                const double down = std::max(0., v + .02), side = .47 * std::sqrt(std::max(0., 1 - down * down / .40)), a = std::atan2(u, -.06 - v);
                const double star = .27 * (.70 + .30 * std::cos(5 * a)) - std::hypot(u, v + .06);
                return std::min(std::min(side - std::fabs(u), v + .54), -star);
            }
            case Care: return any({box(u, v, -.42, -.52, -.2, .52), box(u, v, .2, -.52, .42, .52), box(u, v, -.3, -.11, .3, .11)});       // the H of every road sign
            case Press:                                                                                       // a page: its head, its lines
                return std::min(box(u, v, -.46, -.54, .46, .54), -any({box(u, v, -.32, -.4, .32, -.2), bar(u, v, -.28, .0, .28, .0, .045), bar(u, v, -.28, .18, .28, .18, .045),
                                                                       bar(u, v, -.28, .36, .28, .36, .045)}));
            case Air:                                                                                         // a mast and what goes out from it
                return any({ball(u, v, 0, -.24, .13), bar(u, v, 0, -.2, 0, .56, .06), std::fabs(u) > std::fabs(v + .24) ? any({ring(u, v, 0, -.24, .37, .27), ring(u, v, 0, -.24, .6, .5)}) : -1.});
            case Bed:
                return any({box(u, v, -.56, -.36, -.44, .44), box(u, v, .44, .02, .56, .44), box(u, v, -.5, .1, .5, .28), ball(u, v, -.26, -.06, .14), box(u, v, -.06, -.12, .5, .06)});
            case Film:                                                                                        // a strip of it
                return std::min(box(u, v, -.58, -.42, .58, .42), -any({box(u, v, -.24, -.24, .24, .24), box(u, v, -.5, -.3, -.36, -.14), box(u, v, -.5, -.07, -.36, .07),
                                                                       box(u, v, -.5, .14, -.36, .3), box(u, v, .36, -.3, .5, -.14), box(u, v, .36, -.07, .5, .07), box(u, v, .36, .14, .5, .3)}));
            default: return ball(u, v, 0, 0, .4);
        }
    }, rgb(255, 253, 246));
}
} }
