// See machine_paint.h.
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
#pragma warning(push)
#pragma warning(disable : 4458)
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma warning(pop)
#include "machine_paint.h"

#include <cmath>
#include <cstring>
#include <memory>

#include "almanac.h"
#include "city_address.h"
#pragma comment(lib, "gdiplus.lib")

namespace trmod { namespace paint {
namespace {
using namespace Gdiplus;
bool begin() {
    static ULONG_PTR token = 0;
    static const bool ok = [] { GdiplusStartupInput in; return GdiplusStartup(&token, &in, nullptr) == Ok; }();
    return ok;
}
uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
Color ink(uint32_t c) { return Color(c); }
constexpr uint32_t GREEN = 0xFF144230, CREAM = 0xFFF0E8CF, BLACK = 0xFF16181A, RED = 0xFFA82A20, BLUE = 0xFF1C3F73,
                   PAPER_ = 0xFFF3EEE0;
void path_round(GraphicsPath& p, float x, float y, float w, float h, float r) {
    r = (std::min)(r, (std::min)(w, h) * .5f);
    if (r <= 0) { p.AddRectangle(RectF(x, y, w, h)); return; }
    p.AddArc(x, y, 2 * r, 2 * r, 180, 90);
    p.AddArc(x + w - 2 * r, y, 2 * r, 2 * r, 270, 90);
    p.AddArc(x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90);
    p.AddArc(x, y + h - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
}
std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
const wchar_t *const SANS = L"Arial", *const SERIF = L"Georgia", *const HAND = L"Segoe Print",
                     *const TYPE = L"Courier New", *const NARROW = L"Arial Narrow";
}
Canvas::Canvas(int ww, int hh, uint32_t argb) : w(ww), h(hh) {
    if (!begin()) return;
    auto* b = new Bitmap(ww, hh, PixelFormat32bppARGB);
    auto* g = new Graphics(b);
    g->SetSmoothingMode(SmoothingModeAntiAlias);
    g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g->SetPixelOffsetMode(PixelOffsetModeHalf);
    g->Clear(ink(argb));
    bitmap_ = b; g_ = g;
}
Canvas::~Canvas() { delete static_cast<Graphics*>(g_); delete static_cast<Bitmap*>(bitmap_); }
void Canvas::box(float x, float y, float ww, float hh, uint32_t c, float r) {
    if (!g_) return;
    SolidBrush b(ink(c));
    if (r <= 0) { static_cast<Graphics*>(g_)->FillRectangle(&b, x, y, ww, hh); return; }
    GraphicsPath p;
    path_round(p, x, y, ww, hh, r);
    static_cast<Graphics*>(g_)->FillPath(&b, &p);
}
void Canvas::frame(float x, float y, float ww, float hh, uint32_t c, float t, float r) {
    if (!g_) return;
    Pen p(ink(c), t);
    GraphicsPath q;
    path_round(q, x + t / 2, y + t / 2, ww - t, hh - t, r);
    static_cast<Graphics*>(g_)->DrawPath(&p, &q);
}
void Canvas::line(float x0, float y0, float x1, float y1, uint32_t c, float t) {
    if (!g_) return;
    Pen p(ink(c), t);
    static_cast<Graphics*>(g_)->DrawLine(&p, x0, y0, x1, y1);
}
void Canvas::lines(const std::vector<float>& xy, uint32_t c, float t) {
    if (!g_ || xy.size() < 4) return;
    std::vector<PointF> p;
    for (size_t i = 0; i + 1 < xy.size(); i += 2) p.push_back({xy[i], xy[i + 1]});
    Pen q(ink(c), t);
    q.SetLineJoin(LineJoinRound); q.SetStartCap(LineCapRound); q.SetEndCap(LineCapRound);
    static_cast<Graphics*>(g_)->DrawLines(&q, p.data(), int(p.size()));
}
void Canvas::shape(const std::vector<float>& xy, uint32_t c) {
    if (!g_ || xy.size() < 6) return;
    std::vector<PointF> p;
    for (size_t i = 0; i + 1 < xy.size(); i += 2) p.push_back({xy[i], xy[i + 1]});
    SolidBrush b(ink(c));
    static_cast<Graphics*>(g_)->FillPolygon(&b, p.data(), int(p.size()));
}
void Canvas::ring(float cx, float cy, float r, uint32_t c, float t, float from, float sweep) {
    if (!g_) return;
    Pen p(ink(c), t);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    static_cast<Graphics*>(g_)->DrawArc(&p, cx - r, cy - r, 2 * r, 2 * r, from, sweep);
}
void Canvas::oval(float cx, float cy, float rx, float ry, uint32_t c, float t) {
    if (!g_) return;
    Pen p(ink(c), t);
    static_cast<Graphics*>(g_)->DrawEllipse(&p, cx - rx, cy - ry, 2 * rx, 2 * ry);
}
void Canvas::zoom(float k) { if (g_) static_cast<Graphics*>(g_)->ScaleTransform(k, k); }
void Canvas::disc(float cx, float cy, float rx, float ry, uint32_t c) {
    if (!g_) return;
    SolidBrush b(ink(c));
    static_cast<Graphics*>(g_)->FillEllipse(&b, cx - rx, cy - ry, 2 * rx, 2 * ry);
}
static Font* face(const wchar_t* font, float px, bool bold, bool italic) {
    auto* f = new Font(font, px, (bold ? FontStyleBold : 0) | (italic ? FontStyleItalic : 0), UnitPixel);
    if (f->GetLastStatus() == Ok) return f;
    delete f;
    return new Font(L"Segoe UI", px, (bold ? FontStyleBold : 0) | (italic ? FontStyleItalic : 0), UnitPixel);
}
float Canvas::text(const std::wstring& s, const wchar_t* font, float px, uint32_t c, float x, float y, float ww,
    Align a, bool bold, bool italic, bool wrap, float narrow) {
    if (!g_ || s.empty()) return 0;
    auto& g = *static_cast<Graphics*>(g_);
    std::unique_ptr<Font> f(face(font, px, bold, italic));
    StringFormat q(StringFormat::GenericTypographic());
    q.SetAlignment(a == LEFT ? StringAlignmentNear : a == CENTRE ? StringAlignmentCenter : StringAlignmentFar);
    INT flags = q.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces;
    if (!wrap) flags |= StringFormatFlagsNoWrap;
    q.SetFormatFlags(flags);
    SolidBrush b(ink(c));
    const float inner = ww / narrow;
    RectF where, room(0, 0, inner, 4000);
    g.MeasureString(s.c_str(), int(s.size()), f.get(), room, &q, &where);
    const GraphicsState keep = g.Save();
    g.TranslateTransform(x, y);
    if (narrow != 1) g.ScaleTransform(narrow, 1);
    g.DrawString(s.c_str(), int(s.size()), f.get(), room, &q, &b);
    g.Restore(keep);
    return where.Height;
}
float Canvas::width(const std::wstring& s, const wchar_t* font, float px, bool bold, bool italic) {
    if (!g_) return 0;
    std::unique_ptr<Font> f(face(font, px, bold, italic));
    StringFormat q(StringFormat::GenericTypographic());
    q.SetFormatFlags(q.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    RectF where;
    static_cast<Graphics*>(g_)->MeasureString(s.c_str(), int(s.size()), f.get(), RectF(0, 0, 8000, 4000), &q, &where);
    return where.Width;
}
void Canvas::turn(float degrees, float cx, float cy) {
    if (!g_) return;
    auto& g = *static_cast<Graphics*>(g_);
    g.ResetTransform();
    if (degrees != 0) {
        g.TranslateTransform(cx, cy);
        g.RotateTransform(degrees);
        g.TranslateTransform(-cx, -cy);
    }
}
void Canvas::speckle(uint32_t seed, float much) {
    if (!bitmap_) return;
    static_cast<Graphics*>(g_)->Flush(FlushIntentionSync);
    BitmapData d;
    Rect all(0, 0, w, h);
    if (static_cast<Bitmap*>(bitmap_)->LockBits(
            &all, ImageLockModeRead | ImageLockModeWrite, PixelFormat32bppARGB, &d) != Ok)
        return;
    for (int y = 0; y < h; ++y) {
        auto* p = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.Scan0) + ptrdiff_t(y) * d.Stride);
        for (int x = 0; x < w; ++x) {
            const float fine = float(mix(uint32_t(x) * 7919u + uint32_t(y) * 104729u + seed) & 255) / 255.f - .5f,
                        slow = std::sin(float(x) * .011f + float(seed % 7)) *
                               std::sin(float(y) * .009f + float(seed % 5));
            const float k = 1 + much * (fine * .6f + slow * .4f);
            uint32_t o = p[x] & 0xFF000000u;
            for (int c = 0; c < 24; c += 8)
                o |= uint32_t((std::max)(0.f, (std::min)(255.f, float(p[x] >> c & 255) * k))) << c;
            p[x] = o;
        }
    }
    static_cast<Bitmap*>(bitmap_)->UnlockBits(&d);
}
const std::vector<uint32_t>& Canvas::rgba() {
    out_.assign(size_t(w) * h, 0);
    if (!bitmap_) return out_;
    static_cast<Graphics*>(g_)->Flush(FlushIntentionSync);
    BitmapData d;
    Rect all(0, 0, w, h);
    if (static_cast<Bitmap*>(bitmap_)->LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &d) != Ok) return out_;
    for (int y = 0; y < h; ++y) {
        const auto* p = reinterpret_cast<const uint32_t*>(
            static_cast<const uint8_t*>(d.Scan0) + ptrdiff_t(y) * d.Stride);
        for (int x = 0; x < w; ++x)
            out_[size_t(y) * w + x] = (p[x] & 0xFF00FF00u) | (p[x] & 255) << 16 | (p[x] >> 16 & 255);
    }
    static_cast<Bitmap*>(bitmap_)->UnlockBits(&d);
    return out_;
}

// A drop over still water, and what it does to it.
void ripple(Canvas& c, float cx, float cy, float s, uint32_t argb) {
    const float y = cy + s * .24f;
    for (int i = 1; i <= 3; ++i)
        c.oval(cx, y, s * .17f * float(i), s * .068f * float(i), argb, s * (.075f - .008f * float(i)));
    std::vector<float> drop;
    for (int i = 0; i <= 24; ++i) {
        const float a = .2618f * float(i), r = s * .115f, k = std::pow((1 - std::cos(a)) * .5f, 1.6f);
        drop.push_back(cx + r * std::sin(a));
        drop.push_back(cy - s * .16f + r * (k * 1.f) - (1 - (1 - std::cos(a)) * .5f) * s * .27f);
    }
    c.shape(drop, argb);
}
void sign(Canvas& c, bool long_side) {
    c.box(0, 0, float(c.w), float(c.h), CREAM);
    const float px = c.h * .56f;
    if (long_side) {
        ripple(c, c.h * .62f, c.h * .46f, c.h * .62f, GREEN);
        c.text(L"TELEPHONE", SANS, px, GREEN, c.h * 1.12f, c.h * .19f, c.w - c.h * 1.3f, Canvas::CENTRE, true, false,
            false, .92f);
    } else c.text(L"TELEPHONE", SANS, px, GREEN, 0, c.h * .19f, float(c.w), Canvas::CENTRE, true);
}
void notice(Canvas& c, const Exchange& x, int box) {
    const float w = float(c.w);
    c.box(0, 0, w, float(c.h), PAPER_);
    c.box(0, 0, w, 66, GREEN);
    ripple(c, 40, 30, 44, CREAM);
    c.text(L"Kingsmere Telephones", SERIF, 32, CREAM, 78, 15, w - 80);
    c.text(L"THIS TELEPHONE IS", SANS, 17, BLACK, 24, 84, w);
    wchar_t t[64];
    swprintf_s(t, L"Kingsmere 960%d", 200 + box);
    c.text(t, SANS, 47, RED, 22, 102, w, Canvas::LEFT, true);
    const std::string own = x.box_street(box),
                      cross = box >= 0 && box < int(x.boxes.size()) ? x.street(x.boxes[size_t(box)].cross) : "";
    c.text(L"It stands in", SANS, 17, BLACK, 24, 166, w);
    c.text(widen(own), SERIF, 34, BLACK, 22, 184, w - 30, Canvas::LEFT, true);
    c.text(L"near " + widen(cross), SERIF, 23, BLACK, 24, 226, w - 30, Canvas::LEFT, false, true);
    c.line(22, 266, w - 22, 266, GREEN, 2);
    const struct {
        const wchar_t *a, *b;
    } how[] = {{L"1", L"Lift the receiver. Listen for the tone."}, {L"2", L"Put in money, 10p or more, or a card."},
        {L"3", L"Press the number."}, {L"4", L"Speak. They can hear you."},
        {L"5", L"Hang up. Take what is left. It is yours."}};
    float y = 280;
    for (const auto& q : how) {
        c.disc(38, y + 14, 13, 13, GREEN);
        c.text(q.a, SANS, 18, CREAM, 25, y + 3, 26, Canvas::CENTRE, true);
        c.text(q.b, SANS, 20, BLACK, 62, y + 3, w - 70);
        y += 34;
    }
    c.line(22, y + 4, w - 22, y + 4, GREEN, 2);
    y += 14;
    const struct {
        const wchar_t *a, *b;
    } num[] = {{L"100", L"Operator (free). She can ask them to pay."}, {L"123", L"The time"}, {L"151", L"Faults"},
        {L"1471", L"Who rang this box last"}, {L"999", L"Fire, police, ambulance"}};
    for (const auto& q : num) {
        c.text(q.a, SANS, 21, RED, 24, y, 70, Canvas::LEFT, true);
        c.text(q.b, SANS, 19, BLACK, 92, y + 1, w - 96);
        y += 28;
    }
    c.speckle(uint32_t(box) + 9, .05f);
}
void plan(Canvas& c, float x, float z, float span, bool here, const char* mark) {
    const float k = float(c.w) / span, x0 = x - span * .5f, z1 = z + span * .5f * float(c.h) / float(c.w);
    const auto X = [&](float a) { return (a - x0) * k; };
    const auto Y = [&](float b) { return (z1 - b) * k; };
    c.box(0, 0, float(c.w), float(c.h), 0xFFE9E3CF);
    for (int pass = 0; pass < 3; ++pass) for (int i = 0; i < city::kStreets; ++i) {
        const auto& s = city::kStreet[i];
        std::vector<float> xy;
        for (int q = 0; q < s.count; ++q) {
            const short* p = city::kStreetPoint[s.first + q];
            xy.push_back(X(p[0] / 16.f));
            xy.push_back(Y(p[1] / 16.f));
        }
        const float wide = (std::max)(2.f, s.width / 8.f * k);
        const bool big = s.width >= 76;
        if (pass == 0) c.lines(xy, 0xFF8D8672, wide + 2.5f);
        else if (pass == 1) c.lines(xy, big ? 0xFFF4DE8C : 0xFFFFFFFF, wide);
        else if (s.count >= 2) {
            // The name lies along the street's longest straight piece that is on the sheet.
            float best = 0, bx = 0, by = 0, turn = 0;
            for (size_t q = 0; q + 3 < xy.size(); q += 2) {
                const float dx = xy[q + 2] - xy[q], dy = xy[q + 3] - xy[q + 1], l = std::hypot(dx, dy),
                            mx = (xy[q] + xy[q + 2]) * .5f, my = (xy[q + 1] + xy[q + 3]) * .5f;
                if (l > best && mx > 24 && my > 14 && mx < c.w - 24 && my < c.h - 14) {
                    best = l;
                    bx = mx;
                    by = my;
                    turn = std::atan2(dy, dx) * 57.29578f;
                }
            }
            const std::wstring n = widen(s.name);
            const float px = (std::max)(9.f, (std::min)(17.f, wide * .62f));
            const float len = c.width(n, SANS, px);
            float whole = 0;
            for (size_t q = 0; q + 3 < xy.size(); q += 2) whole += std::hypot(xy[q + 2] - xy[q], xy[q + 3] - xy[q + 1]);
            if (best <= 0 || len > whole * 1.05f) continue;
            if (turn > 90) turn -= 180;
            if (turn < -90) turn += 180;
            c.turn(turn, bx, by);
            c.text(n, SANS, px, 0xFF2A2A26, bx - len * .5f - 2, by - px * .60f, len + 8);
            c.turn(0, 0, 0);
        }
    }
    static const struct {
        const wchar_t* n;
        float x, z;
    } place[] = {{L"THE MINSTER", 172, 276}, {L"MARKET PLACE", 198, 295}, {L"CENTRAL STATION", 260, 420},
        {L"CITY HALL", 275, 272}, {L"POWER STATION", 37, 277}, {L"QUEEN'S PARK", 309, 397},
        {L"PLEASURE BEACH", 329, 88}, {L"CASTLE MOUND", 168, 317}, {L"RIVER", 236, 226}, {L"RIVER", 300, 212},
        {L"ABBEY MEADOWS", 92, 266}};
    for (const auto& p : place) {
        const float a = X(p.x), b = Y(p.z);
        if (a < 10 || b < 10 || a > c.w - 10 || b > c.h - 10) continue;
        const bool wet = p.n[0] == L'R';
        c.text(p.n, SERIF, 13, wet ? 0xFF3A6A94 : 0xFF7A3A22, a - 90, b - 8, 180, Canvas::CENTRE, true);
    }
    if (here) {
        const float a = X(x), b = Y(z);
        c.disc(a, b, 9, 9, RED);
        c.disc(a, b, 4, 4, CREAM);
        c.box(a + 12, b - 11, 108, 21, 0xE0F3EEE0, 4);
        c.text(mark ? widen(mark) : L"YOU ARE HERE", SANS, 13, RED, a + 16, b - 8, 110, Canvas::LEFT, true);
    }
    c.frame(0, 0, float(c.w), float(c.h), 0xFF5A5646, 3);
}
void phone_face(Canvas& c, int number) {    // 140 x 190 units, origin in the middle; type sizes for 4 px a unit
    c.zoom(c.w / 560.f);
    const auto X = [&](float a) { return (a + 70) * 4; };
    const auto Y = [&](float b) { return (95 - b) * 4; };
    wchar_t t[40];
    swprintf_s(t, L"960%d", number);
    ripple(c, X(-9), Y(88), 30, GREEN);
    c.text(L"KINGSMERE", SANS, 17, GREEN, X(-3), Y(90.8f), 200, Canvas::LEFT, true);
    c.text(t, SANS, 25, BLACK, X(31), Y(92.3f), 160, Canvas::LEFT, true);
    c.text(L"INSERT COINS", SANS, 15, BLACK, X(4), Y(54.5f), 160, Canvas::CENTRE, true);
    c.text(L"10p  20p  50p  \u00a31", SANS, 19, BLACK, X(4), Y(49), 160, Canvas::CENTRE, true);
    c.text(L"no change given", SANS, 13, BLACK, X(4), Y(42.5f), 160, Canvas::CENTRE, false, true);
    c.shape({X(43), Y(50), X(40), Y(48.4f), X(40), Y(51.6f)}, RED);
    c.text(L"CARD BACK", SANS, 11.5f, BLACK, X(43), Y(24.5f), 80, Canvas::CENTRE, true);
    c.text(L"SPEAK UP", SANS, 11.5f, BLACK, X(43), Y(3.3f), 80, Canvas::CENTRE, true);
    c.text(L"PHONECARD", SANS, 13, BLUE, X(-16), Y(-24.4f), 120, Canvas::LEFT, true);
    c.shape({X(34), Y(-24.8f), X(40), Y(-24.8f), X(37), Y(-27.2f)}, BLUE);
    c.text(L"picture this way up", SANS, 12, BLUE, X(-6), Y(-38.6f), 160, Canvas::CENTRE, false, true);
    c.text(L"RETURNED COINS", SANS, 14, BLACK, X(4), Y(-44.4f), 200, Canvas::CENTRE, true);
    c.text(L"999 is free", SANS, 14, RED, X(-64), Y(-58), 110, Canvas::LEFT, true);
    c.text(L"100 operator", SANS, 13, BLACK, X(-64), Y(-63), 110);
    // Somebody had a key and a long call.
    c.lines({X(-62), Y(-72), X(-60), Y(-78), X(-58), Y(-72)}, 0x70404848, 1.6f);
    c.lines({X(-55), Y(-72), X(-55), Y(-78), X(-51), Y(-78), X(-51), Y(-72)}, 0x70404848, 1.6f);
    c.lines({X(-48), Y(-78), X(-48), Y(-72), X(-44), Y(-78), X(-44), Y(-72)}, 0x60404848, 1.6f);
}
void keys(Canvas& c) {
    const float q = c.w / 4.f, r = c.h / 3.f;
    static const wchar_t* const n[12] = {L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"*", L"0", L"#"};
    for (int i = 0; i < 12; ++i) {
        const bool star = i == 9;
        c.text(n[i], SANS, r * (star ? .92f : .70f), 0xFF14181A, q * float(i % 4),
            r * (float(i / 4) + (star ? .10f : .11f)), q, Canvas::CENTRE, true);
    }
}
void figures(Canvas& c, const char* s, bool dim, uint32_t on) {
    c.box(0, 0, float(c.w), float(c.h), 0xFF080A08);
    // Strokes: top, upper left, upper right, middle, lower left, lower right, bottom.
    static const uint8_t seg[] = {0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F};
    const int n = 4;
    const float cw = c.w / 4.6f, x0 = c.w * .085f, top = c.h * .16f, hh = c.h * .68f, ww = cw * .60f, t = hh * .115f;
    std::string d;
    std::vector<bool> point;
    for (const char* p = s; *p; ++p) {
        if (*p == '.') {
            if (!point.empty()) point.back() = true;
        } else {
            d += *p;
            point.push_back(false);
        }
    }
    while (int(d.size()) < n) { d.insert(d.begin(), ' '); point.insert(point.begin(), false); }
    const uint32_t ghost = (on & 0x00FFFFFF) | 0x14000000, lit = dim ? ((on & 0x00FFFFFF) | 0x14000000) : on;
    for (int i = 0; i < n; ++i) {
        const float x = x0 + cw * float(i), lean = hh * .06f;
        const char ch = d[d.size() - size_t(n) + size_t(i)];
        const int bits = ch >= '0' && ch <= '9' ? seg[ch - '0'] : ch == '-' ? 8 : 0;
        const auto bar = [&](int b, float ax, float ay, float bx, float by) {
            const uint32_t col = bits >> b & 1 ? lit : ghost;
            const auto L = [&](float yy) { return lean * (1 - (yy - top) / hh); };
            const bool flat = ay == by;
            if (flat)
                c.shape(
                    {ax + t * .7f + L(ay), ay - t / 2, bx - t * .7f + L(ay), ay - t / 2, bx - t * .15f + L(ay), ay,
                        bx - t * .7f + L(ay), ay + t / 2, ax + t * .7f + L(ay), ay + t / 2, ax + t * .15f + L(ay), ay},
                    col);
            else
                c.shape(
                    {ax + L(ay), ay + t * .15f, ax + t / 2 + L(ay), ay + t * .7f, ax + t / 2 + L(by), by - t * .7f,
                        ax + L(by), by - t * .15f, ax - t / 2 + L(by), by - t * .7f, ax - t / 2 + L(ay), ay + t * .7f},
                    col);
        };
        const float m = top + hh / 2, b = top + hh;
        bar(0, x, top, x + ww, top);
        bar(1, x, top, x, m);
        bar(2, x + ww, top, x + ww, m);
        bar(3, x, m, x + ww, m);
        bar(4, x, m, x, b);
        bar(5, x + ww, m, x + ww, b);
        bar(6, x, b, x + ww, b);
        c.disc(x + ww + t * 1.1f, b, t * .55f, t * .55f, point[d.size() - size_t(n) + size_t(i)] ? lit : ghost);
    }
}
void coin(Canvas& c, int k) {    // our own mint: a number, a heron, a ring of beads
    using namespace exchange;
    const float r = c.w * .5f;
    const uint32_t metal = k == C2     ? 0xFFB06A3E
                           : k == C100 ? 0xFFCBA54A
                                       : 0xFFBFC3C4,
                   dark = k == C2     ? 0xFF6E3B1E
                          : k == C100 ? 0xFF7E6122
                                      : 0xFF6D7375;
    c.box(0, 0, float(c.w), float(c.h), metal);
    for (int i = 0; i < 40; ++i) {
        const float a = float(i) * .15708f;
        c.disc(r + std::cos(a) * r * .86f, r + std::sin(a) * r * .86f, r * .025f, r * .025f, dark);
    }
    static const wchar_t* const n[] = {L"2", L"10", L"20", L"50", L"50", L"1"};
    c.text(n[k], SERIF, r * (k == C2 || k == C100 ? .95f : .80f), dark, 0, r * .30f, float(c.w), Canvas::CENTRE, true);
    c.text(k == C100 ? L"POUND" : L"PENCE", SANS, r * .20f, dark, 0, r * 1.28f, float(c.w), Canvas::CENTRE, true);
    ripple(c, r, r * .24f, r * .30f, dark);
}
namespace {
const wchar_t* const kCardName[] = {L"", L"Old Bridge, 6 a.m.", L"The Comet, from the Gasworks",
    L"Men Looking at a Hole", L"The Lady Constance, Late", L"Minster, With Scaffolding", L"Snow, 6 May",
    L"Number 9 Bus (One of Two)", L"The Weathercock", L"Fog", L"Queue for an Egg", L"Heron, Bankside",
    L"The Last Deckchair", L"The Swan That Was Not There"};
}
void card(Canvas& c, int k) {
    const float w = float(c.w), h = float(c.h);
    const uint32_t r = mix(uint32_t(k) * 77u);
    const auto sky = [&](uint32_t a, uint32_t b) {
        for (int y = 0; y < c.h; ++y) {
            const float t = float(y) / h;
            uint32_t o = 0xFF000000u;
            for (int q = 0; q < 24; q += 8) o |= uint32_t(float(a >> q & 255) * (1 - t) + float(b >> q & 255) * t) << q;
            c.box(0, float(y), w, 1.5f, o);
        }
    };
    const auto water = [&](float from, uint32_t col, uint32_t light) {
        c.box(0, from, w, h - from, col);
        for (int i = 0; i < 46; ++i) {
            const uint32_t q = mix(r + uint32_t(i));
            const float y = from + (h - from) * float(q & 255) / 255.f, l = 10 + 40 * (y - from) / (h - from + 1);
            c.line(float(q >> 8 & 1023) / 1023.f * w, y, float(q >> 8 & 1023) / 1023.f * w + l, y, light, 1.5f);
        }
    };
    const auto roofs = [&](float base, float tall, uint32_t col) {
        for (int i = 0; i < 16; ++i) {
            const uint32_t q = mix(r * 3u + uint32_t(i));
            const float x = w * float(i) / 15.f - 20, hh = tall * (.5f + float(q & 127) / 127.f * .5f), ww = w / 14.f;
            c.box(x, base - hh, ww + 2, hh, col);
            if (q & 256) c.shape({x, base - hh, x + ww * .5f, base - hh - tall * .25f, x + ww, base - hh}, col);
        }
    };
    switch (k) {
    case 1:
        sky(0xF2C9A0, 0xE8E0D0);
        roofs(h * .56f, 70, 0xFF6A6468);
        water(h * .56f, 0xFF8FA3AC, 0x60FFFFFF);
        for (int i = 0; i < 4; ++i) {
            c.box(40 + 118.f * float(i), h * .46f, 26, h * .26f, 0xFF4C4541);
            c.ring(112 + 118.f * float(i), h * .60f, 46, 0xFF4C4541, 12, 180, 180);
        }
        c.box(0, h * .43f, w, 18, 0xFF4C4541);
        break;
    case 2:
        sky(0x0A1226, 0x33304C);
        for (int i = 0; i < 90; ++i) {
            const uint32_t q = mix(r + uint32_t(i));
            c.disc(float(q % 512) / 512.f * w, float(q >> 9 & 255) / 255.f * h * .7f, .9f, .9f, 0xB0FFFFFF);
        }
        c.shape({w * .34f, h * .38f, w * .74f, h * .06f, w * .80f, h * .18f}, 0x50D8E4FF);
        c.shape({w * .34f, h * .38f, w * .60f, h * .02f, w * .66f, h * .07f}, 0x4078A0F0);
        c.disc(w * .34f, h * .38f, 7, 7, 0xFFF4F8FF);
        c.ring(w * .72f, h * .74f, 52, 0xFF11141C, 5, 180, 180);
        c.box(w * .72f - 54, h * .74f, 108, 90, 0xFF11141C);
        roofs(h, 60, 0xFF0D1018);
        break;
    case 3:
        sky(0xC9D2D6, 0xE3E0D6);
        c.box(0, h * .62f, w, h, 0xFF8A8478);
        c.disc(w * .5f, h * .80f, 86, 24, 0xFF2A2622);
        for (int i = 0; i < 5; ++i) {
            const float x = w * (.20f + .15f * float(i));
            c.disc(x, h * .42f, 13, 15, 0xFFB58A6C);
            c.box(x - 17, h * .47f, 34, 66, i % 2 ? 0xFFE07A18 : 0xFF3D4A5C, 8);
            c.box(x - 15, h * .47f + 60, 11, 40, 0xFF2B3038);
            c.box(x + 4, h * .47f + 60, 11, 40, 0xFF2B3038);
            c.disc(x, h * .385f, 14, 7, 0xFFE8C22A);
        }
        break;
    case 4:
        sky(0x7E8E9C, 0xC4C8C6);
        water(h * .62f, 0xFF46606A, 0x50FFFFFF);
        c.shape({w * .16f, h * .60f, w * .86f, h * .60f, w * .80f, h * .74f, w * .22f, h * .74f}, 0xFFF1EDE0);
        c.box(w * .26f, h * .66f, w * .52f, 6, 0xFFA82A20);
        c.box(w * .32f, h * .47f, w * .34f, h * .13f, 0xFFE4DDCA, 3);
        c.box(w * .47f, h * .30f, 28, h * .18f, 0xFF1C3F73);
        for (int i = 0; i < 5; ++i) c.disc(w * (.36f + .065f * float(i)), h * .535f, 6, 6, 0xFF33424C);
        for (int i = 0; i < 5; ++i)
            c.disc(w * .50f + 22.f * float(i), h * (.26f - .035f * float(i)), 12 + 4.f * float(i), 9 + 3.f * float(i),
                0x60606468);
        break;
    case 5:
        sky(0x9FB6CC, 0xDDE2E0);
        c.box(w * .36f, h * .16f, w * .28f, h, 0xFFB9A98C);
        c.shape({w * .36f, h * .16f, w * .5f, h * -.10f, w * .64f, h * .16f}, 0xFF7D8A80);
        c.box(w * .45f, h * .32f, w * .10f, h * .24f, 0xFF4A4438, 20);
        for (int i = 0; i < 6; ++i) {
            c.line(w * (.30f + .08f * float(i)), h * .10f, w * (.30f + .08f * float(i)), h, 0xFF55595C, 3);
            c.line(w * .30f, h * (.14f + .15f * float(i)), w * .70f, h * (.14f + .15f * float(i)), 0xFF8A6A40, 5);
        }
        break;
    case 6: {
        sky(0xB9C2CC, 0xDCE2E8);
        c.box(0, h * .70f, w, h, 0xFFF2F5F8);
        c.line(w * .10f, h * .34f, w * .92f, h * .30f, 0xFF55524C, 2);
        static const uint32_t wash[] = {0xFFC04A3A, 0xFFE8E4DA, 0xFF3F6B94, 0xFFD9B23A, 0xFFE8E4DA};
        for (int i = 0; i < 5; ++i)
            c.box(w * (.18f + .145f * float(i)), h * (.335f - .008f * float(i)), 46,
                62 + float(mix(r + uint32_t(i)) % 24), wash[i], 3);
        for (int i = 0; i < 150; ++i) {
            const uint32_t q = mix(r + uint32_t(i) * 3u);
            c.disc(float(q % 1024) / 1024.f * w, float(q >> 10 & 511) / 511.f * h, 1.4f + float(q >> 20 & 3),
                1.4f + float(q >> 20 & 3), 0xE8FFFFFF);
        }
        break;
    }
    case 7:
        sky(0xBFD0DA, 0xEAE6DA);
        c.box(0, h * .74f, w, h, 0xFF6C6A66);
        for (int b = 0; b < 2; ++b) {
            const float x = w * (.08f + .46f * float(b));
            c.box(x, h * .24f, w * .40f, h * .50f, 0xFF1F5A44, 10);
            c.box(x, h * .47f, w * .40f, 10, CREAM);
            for (int i = 0; i < 5; ++i) {
                c.box(x + 10 + 38.f * float(i), h * .28f, 32, 40, 0xFFC7D7DC, 4);
                c.box(x + 10 + 38.f * float(i), h * .53f, 32, 34, 0xFFC7D7DC, 4);
            }
            c.disc(x + 44, h * .75f, 19, 19, 0xFF1A1A1A);
            c.disc(x + w * .40f - 44, h * .75f, 19, 19, 0xFF1A1A1A);
            c.text(L"9", SANS, 22, CREAM, x + 4, h * .415f, 40, Canvas::CENTRE, true);
        }
        break;
    case 8:
        sky(0x5C6E86, 0xB2B8BC);
        c.line(w * .5f, h * .30f, w * .5f, h, 0xFF2C2A24, 8);
        c.line(w * .22f, h * .66f, w * .78f, h * .66f, 0xFF2C2A24, 6);
        c.shape({w * .34f, h * .30f, w * .30f, h * .12f, w * .44f, h * .22f, w * .58f, h * .20f, w * .70f, h * .04f,
                    w * .76f, h * .24f, w * .62f, h * .40f, w * .44f, h * .42f},
            0xFFC79A34);
        c.shape({w * .34f, h * .30f, w * .26f, h * .28f, w * .335f, h * .24f}, 0xFFC79A34);
        c.text(L"N", SERIF, 34, 0xFF2C2A24, w * .5f - 20, h * .74f, 40, Canvas::CENTRE, true);
        break;
    case 9:
        sky(0xB8BBB8, 0xC6C8C4);
        c.box(w * .62f, h * .20f, 8, h * .55f, 0x60505654);
        c.disc(w * .628f, h * .18f, 34, 30, 0x70FFE2A0);
        c.disc(w * .628f, h * .18f, 12, 12, 0xA0FFF0C8);
        c.box(w * .24f, h * .44f, 24, 70, 0x3050565A, 9);
        c.disc(w * .27f, h * .41f, 10, 12, 0x3050565A);
        break;
    case 10:
        sky(0xE9D8B8, 0xF0E8D6);
        c.box(0, h * .78f, w, h, 0xFF9A9284);
        for (int i = 0; i < 11; ++i) {
            const float x = w * (.05f + .075f * float(i)), t = 46 + float(mix(r + uint32_t(i)) % 34);
            static const uint32_t coat[] = {0xFF394A66, 0xFF8A2E2A, 0xFF5B6B3A, 0xFF6A5A7A, 0xFFB08A3A};
            c.box(x, h * .78f - t, 24, t, coat[i % 5], 7);
            c.disc(x + 12, h * .78f - t - 9, 9, 10, 0xFFC09478);
        }
        c.disc(w * .92f, h * .60f, 14, 18, 0xFFE05A8A);
        c.box(w * .92f - 6, h * .575f, 12, 9, 0xFFBFD2B8);
        break;
    case 11:
        sky(0x9CB4B6, 0xD7DACB);
        water(h * .66f, 0xFF5F7F86, 0x50FFFFFF);
        c.lines({w * .52f, h * .86f, w * .52f, h * .60f}, 0xFF6A6048, 4);
        c.disc(w * .50f, h * .52f, 52, 22, 0xFF8C98A2);
        c.lines({w * .60f, h * .48f, w * .66f, h * .34f, w * .62f, h * .22f, w * .66f, h * .16f}, 0xFFB9C2C8, 13);
        c.shape({w * .66f, h * .13f, w * .82f, h * .20f, w * .66f, h * .19f}, 0xFFD6A03A);
        c.line(w * .60f, h * .13f, w * .67f, h * .145f, 0xFF20262A, 5);
        break;
    case 12:
        sky(0xF0B070, 0xF6DFB0);
        c.box(0, h * .62f, w, h, 0xFFE3CE9A);
        c.box(0, h * .58f, w, h * .06f, 0xFF5B8A9A);
        c.lines({w * .34f, h * .84f, w * .60f, h * .44f}, 0xFF6B4A2A, 7);
        c.lines({w * .62f, h * .84f, w * .40f, h * .60f}, 0xFF6B4A2A, 7);
        c.shape({w * .58f, h * .45f, w * .63f, h * .47f, w * .45f, h * .74f, w * .385f, h * .70f}, 0xFFB23A2E);
        c.shape({w * .59f, h * .46f, w * .605f, h * .466f, w * .425f, h * .73f, w * .405f, h * .715f}, 0xFFF1E6CC);
        break;
    default:
        sky(0x3A4A58, 0x8FA0A2);
        water(h * .44f, 0xFF4F6B74, 0x60FFFFFF);
        for (int i = 1; i <= 4; ++i)
            c.ring(w * .52f, h * .72f, 34.f * float(i), 0x90F0F6F6, 3, 195 + 4.f * float(i), 150 - 8.f * float(i));
        c.disc(w * .52f, h * .73f, 26, 6, 0x50101820);
    }
    c.box(0, h - 40, w, 40, 0xD8101A16);
    c.text(kCardName[k > 0 && k <= exchange::kPictures ? k : 0], SERIF, 20, CREAM, 14, h - 34, w - 150, Canvas::LEFT,
        false, true);
    c.text(k == exchange::kPictures ? L"No. 13 of 12" : L"No. " + std::to_wstring(k) + L" of 12", SANS, 14, CREAM,
        w - 128, h - 29, 114, Canvas::RIGHT);
    ripple(c, w - 34, 26, 38, 0xE0F0E8CF);
    c.speckle(r, .05f);
}
void card_back(Canvas& c, int units, int of) {
    c.box(0, 0, float(c.w), float(c.h), 0xFFE6E2D6);
    c.box(0, 26, float(c.w), 46, 0xFF2A2C2C);
    for (int i = 0; i < of / 5; ++i)
        c.box(20 + float(i % 20) * 23, 100 + float(i / 20) * 26, 17, 18, i * 5 < units ? 0xFFB9C4BA : 0xFF4A3A2E);
    c.text(L"Kingsmere Telephones. A unit is 5p. Keep flat, dry, and to yourself.", SANS, 15, BLACK, 20,
        float(c.h) - 34, float(c.w) - 30);
}
void advert(Canvas& c, int k) {
    const float w = float(c.w), h = float(c.h);
    static const uint32_t ground[] = {0xFFF2D43A, 0xFFF4F0E4, 0xFFE9A8B8, 0xFFBFE0C8, 0xFFF4F0E4, 0xFF9FC4E8};
    c.box(0, 0, w, h, ground[k % 6]);
    switch (k % 6) {
    case 0:
        c.box(0, 0, w, 60, BLACK);
        c.text(L"REGAL CARS", L"Impact", 46, 0xFFF2D43A, 0, 2, w, Canvas::CENTRE);
        c.text(L"FIVE MINUTES", SANS, 32, BLACK, 0, 74, w, Canvas::CENTRE, true);
        c.text(L"960158", SANS, 74, RED, 0, 112, w, Canvas::CENTRE, true);
        c.text(L"Station Parade. Day and night.", SANS, 20, BLACK, 0, h - 44, w, Canvas::CENTRE);
        break;
    case 1:
        c.text(L"PIANO", L"Comic Sans MS", 46, BLACK, 0, 10, w, Canvas::CENTRE, true);
        c.text(L"upright (it was not always).\nYou collect. Third floor.\nBring friends you don't\nmind losing.",
            L"Comic Sans MS", 23, BLACK, 24, 74, w - 40, Canvas::LEFT, false, false, true);
        c.text(L"960181 after 6", HAND, 25, BLUE, 20, h - 60, w - 30);
        break;
    case 2:
        c.text(L"Dr Quill", SERIF, 40, BLACK, 0, 16, w, Canvas::CENTRE, true);
        c.text(L"looks at the sky so that\nyou needn't", SERIF, 23, BLACK, 0, 70, w, Canvas::CENTRE, false, true, true);
        c.text(L"960175", SANS, 58, BLUE, 0, 132, w, Canvas::CENTRE, true);
        c.text(L"after dark, not before", SERIF, 20, BLACK, 0, h - 42, w, Canvas::CENTRE);
        break;
    case 3:
        c.text(L"LOST", SANS, 62, RED, 0, 6, w, Canvas::CENTRE, true);
        c.text(L"one tortoise.\nAnswers to nothing.\nLast seen leaving.", L"Comic Sans MS", 25, BLACK, 0, 82, w,
            Canvas::CENTRE, false, false, true);
        c.text(L"Mr Finch  960188", HAND, 26, BLACK, 0, h - 62, w, Canvas::CENTRE);
        break;
    case 4:
        c.box(0, 0, w, 54, GREEN);
        c.text(L"Toll House Museum", SERIF, 30, CREAM, 0, 9, w, Canvas::CENTRE);
        c.text(L"HAVE YOU A TUESDAY?", SANS, 28, BLACK, 0, 74, w, Canvas::CENTRE, true);
        c.text(L"We have enough coronations.\nBring us something ordinary.\nThu to Sun, 10 till 4.\nEmbankment.", SERIF,
            21, BLACK, 0, 112, w, Canvas::CENTRE, false, false, true);
        break;
    default:
        c.text(L"IT'S FRIDAY", L"Impact", 42, BLACK, 0, 10, w, Canvas::CENTRE);
        c.text(L"at the Neptune\nit always is", SERIF, 26, BLACK, 0, 66, w, Canvas::CENTRE, false, true, true);
        c.text(L"960420", SANS, 58, RED, 0, 136, w, Canvas::CENTRE, true);
        c.text(L"Wharf Road. Not the pie.", SANS, 20, BLACK, 0, h - 42, w, Canvas::CENTRE);
    }
    c.speckle(uint32_t(k) + 40, .06f);
}
void cover(Canvas& c) {
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, 0xFF1B5A42);
    c.box(0, h * .30f, w, h * .40f, CREAM);
    ripple(c, w * .5f, h * .40f, h * .20f, 0xFF1B5A42);
    c.text(L"The Telephone Book", SERIF, 47, CREAM, 0, 40, w, Canvas::CENTRE, true);
    c.text(L"KINGSMERE", SANS, 60, 0xFF1B5A42, 0, h * .53f, w, Canvas::CENTRE, true);
    c.text(L"and the parts of it that answer", SERIF, 22, 0xFF1B5A42, 0, h * .53f + 68, w, Canvas::CENTRE, false, true);
    c.text(L"1997", SANS, 68, CREAM, 0, h * .76f, w, Canvas::CENTRE, true);
    c.text(L"area code 01632", SANS, 24, CREAM, 0, h * .76f + 82, w, Canvas::CENTRE);
    c.text(L"Please do not take this book. Everybody is in it.", SANS, 18, CREAM, 0, h - 44, w, Canvas::CENTRE);
    c.line(w * .87f, h, w, h * .93f, 0x40000000, 3);
    c.speckle(3, .10f);
}
namespace {
struct Entry { std::wstring name, address; int number; bool bold; };
const std::vector<Entry>& entries() {
    static const std::vector<Entry> all = [] {
        std::vector<Entry> e;
        for (int i = 0; i < exchange::people(); ++i) {
            const auto& p = exchange::person(i);
            if (p.name[0] != L'(')
                e.push_back({p.name, widen(p.street) + L" " + std::to_wstring(p.door), p.number,
                    p.kind != exchange::Kind::Home});
        }
        e.push_back({L"Croft, Miss L.", L"Bankside 31", 960113, false});
        e.push_back({L"Harbour Office, sailings", L"Old Bridge steps", 960101, true});
        e.push_back({L"Hallett, Cdr R., weather", L"Coastguard Road 9", 960104, true});
        e.push_back({L"Regent, The, programme", L"Victoria Street", 960433, true});
        e.push_back({L"Paging Bureau", L"Exchange Square 2", 960900, true});
        static const wchar_t* const sur[] = {L"Abel", L"Ackroyd", L"Bastable", L"Beadle", L"Bream", L"Brindle",
            L"Carter", L"Chard", L"Clewer", L"Cobb", L"Crale", L"Dabney", L"Daunt", L"Dray", L"Eames", L"Ede",
            L"Fairlamb", L"Fenn", L"Frayne", L"Gant", L"Garland", L"Goodge", L"Hake", L"Hallam", L"Hext", L"Hobday",
            L"Ince", L"Jago", L"Jessop", L"Keel", L"Kemble", L"Lark", L"Lavery", L"Lusk", L"Mallow", L"Marl", L"Mossop",
            L"Nance", L"Nott", L"Okafor", L"Orme", L"Osei", L"Pargeter", L"Patel", L"Pike", L"Quennell", L"Rudge",
            L"Sallow", L"Scully", L"Shah", L"Sprake", L"Tansley", L"Thripp", L"Tregear", L"Tull", L"Ullman", L"Varley",
            L"Voss", L"Wade", L"Whitlow", L"Wren", L"Yapp", L"Yeo", L"Zell"};
        const int n = int(sizeof sur / sizeof *sur);
        for (int i = 0; i < 260; ++i) {
            const uint32_t r = mix(uint32_t(i) * 2654435761u + 5u);
            std::wstring s = sur[size_t(i) % size_t(n)];
            s += L", ";
            s += wchar_t(L'A' + r % 23);
            s += L".";
            if (r >> 8 & 1) { s += wchar_t(L'A' + (r >> 9) % 23); s += L"."; }
            const auto& st = city::kStreet[(r >> 14) % city::kStreets];
            if (st.bare) continue;
            e.push_back({s, widen(st.name) + L" " + std::to_wstring(1 + (r >> 21) % 90), 960500 + i, false});
        }
        std::sort(e.begin(), e.end(),
            [](const Entry& a, const Entry& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
        return e;
    }();
    return all;
}
constexpr int kRowsAPage = 34;
}
int directory_pages(const Exchange&) { return 4 + (int(entries().size()) + kRowsAPage - 1) / kRowsAPage; }
void directory(Canvas& c, const Exchange& x, int page) {
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, 0xFFF1EBD8);
    const auto foot = [&](const std::wstring& t) {
        c.line(40, h - 54, w - 40, h - 54, BLACK, 1.5f);
        c.text(t, SANS, 19, BLACK, 40, h - 46, w - 80, page % 2 ? Canvas::RIGHT : Canvas::LEFT);
        c.text(std::to_wstring(page + 1), SANS, 19, BLACK, 0, h - 46, w, Canvas::CENTRE);
    };
    if (page == 0) {
        c.text(L"How to use this book", SERIF, 46, GREEN, 50, 60, w - 90, Canvas::LEFT, true);
        const wchar_t* const t[] = {L"People are listed by surname, so think of that first.",
            L"Numbers are six figures. Press all of them.",
            L"If nobody answers, they are out. Kingsmere is quite small; try the Cormorants.",
            L"A machine may answer. It is still them, only earlier.",
            L"From your own telephone you may leave out 01632. From a box you may too.",
            L"Dial 141 first and they will not know who you are. They will ask."};
        float y = 140;
        for (const auto* q : t) {
            c.disc(60, y + 15, 5, 5, GREEN);
            y += c.text(q, SERIF, 26, BLACK, 82, y, w - 140, Canvas::LEFT, false, false, true) + 14;
        }
        c.box(50, y + 20, w - 100, 250, 0xFFE2EADB);
        c.text(L"What it costs", SERIF, 30, GREEN, 74, y + 36, w, Canvas::LEFT, true);
        c.text(L"From a box: 10p at least, then a penny at a time.\nThe display counts for you. When it runs out you "
               L"will\nboth hear a fast pip. That is ten seconds, more or less.\nMost of the important things have "
               L"been said in it.",
            SERIF, 23, BLACK, 74, y + 82, w - 130, Canvas::LEFT, false, false, true);
        foot(L"How to use this book");
    } else if (page == 1) {
        c.text(L"Numbers worth having", SERIF, 46, GREEN, 50, 60, w - 90, Canvas::LEFT, true);
        const struct {
            const wchar_t *a, *b;
        } q[] = {{L"100", L"Operator. Free. Can ask them to pay."}, {L"123", L"The time, by the Minster"},
            {L"151", L"Faults"}, {L"192", L"Enquiries (she has this book)"}, {L"1471", L"Who rang last"},
            {L"999", L"Fire, police, ambulance, coastguard"}, {L"960101", L"Sailings of the Lady Constance"},
            {L"960104", L"Weather, spoken by Cdr Hallett"}, {L"960433", L"The Regent: what is on"},
            {L"960170", L"Lost Property"}, {L"960310", L"Radio Kingsmere, requests"}, {L"960900", L"Paging Bureau"},
            {L"960158", L"Regal Cars, five minutes"}};
        float y = 140;
        for (const auto& p : q) {
            c.text(p.a, SANS, 27, RED, 54, y, 130, Canvas::LEFT, true);
            c.text(p.b, SERIF, 25, BLACK, 186, y, w - 220);
            c.line(54, y + 40, w - 54, y + 40, 0x40000000, 1);
            y += 56;
        }
        c.text(L"Television: Meretext, page 100.", SERIF, 25, GREEN, 54, y + 16, w - 80, Canvas::LEFT, false, true);
        foot(L"Numbers worth having");
    } else if (page == 2 || page == 3) {                               // the street plan over both pages
        c.box(0, 0, w, h, 0xFFF1EBD8);
        Canvas m(c.w - 60, c.h - 170);
        const float span = 262;
        plan(m, page == 2 ? 122.f : 122.f + span * .985f, 262, span, false);
        const auto& px = m.rgba();
        Bitmap b(m.w, m.h, PixelFormat32bppARGB);
        BitmapData d;
        Rect all(0, 0, m.w, m.h);
        if (b.LockBits(&all, ImageLockModeWrite, PixelFormat32bppARGB, &d) == Ok) {
            for (int j = 0; j < m.h; ++j) {
                auto* o = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.Scan0) + ptrdiff_t(j) * d.Stride);
                for (int i = 0; i < m.w; ++i) {
                    const uint32_t v = px[size_t(j) * m.w + i];
                    o[i] = (v & 0xFF00FF00u) | (v & 255) << 16 | (v >> 16 & 255);
                }
            }
            b.UnlockBits(&d);
        }
        c.text(page == 2 ? L"Street plan" : L"north is up; the sea is not shown", SERIF, page == 2 ? 34.f : 24.f, GREEN,
            34, page == 2 ? 22.f : 32.f, w - 68, page == 2 ? Canvas::LEFT : Canvas::RIGHT, page == 2, page != 2);
        c.picture(&b, 30, 74);
        foot(page == 2 ? L"Street plan, west" : L"Street plan, east");
    } else {
        const auto& e = entries();
        const size_t from = size_t(page - 4) * kRowsAPage;
        if (from >= e.size()) { foot(L""); return; }
        const size_t to = (std::min)(e.size(), from + kRowsAPage);
        c.text(e[from].name.substr(0, e[from].name.find(L',')), SANS, 30, BLACK, 40, 28, w - 80, Canvas::LEFT, true);
        c.text(
            e[to - 1].name.substr(0, e[to - 1].name.find(L',')), SANS, 30, BLACK, 40, 28, w - 80, Canvas::RIGHT, true);
        c.line(40, 68, w - 40, 68, BLACK, 3);
        float y = 80;
        const float step = (h - 80 - 70) / kRowsAPage;
        for (size_t i = from; i < to; ++i) {
            const Entry& q = e[i];
            c.text(q.name, q.bold ? SANS : SERIF, q.bold ? 21.f : 22.f, BLACK, 42, y, w * .46f, Canvas::LEFT, q.bold);
            c.text(q.address, SERIF, 19, 0xFF44443E, w * .46f, y + 2, w * .34f, Canvas::LEFT);
            c.text(std::to_wstring(q.number), SANS, 21, BLACK, 0, y, w - 42, Canvas::RIGHT, q.bold);
            y += step;
        }
        // Somebody has been here with a biro.
        if (page == 5) {
            c.ring(w - 82, 80 + step * 9.5f, 52, 0xB01C3F9A, 3, 10, 340);
            c.text(L"NOT AFTER 9", HAND, 20, 0xB01C3F9A, w * .52f, 80 + step * 10.7f, 200);
        }
        foot(L"Kingsmere 1997");
    }
    (void)x;
    c.speckle(uint32_t(page) * 7u + 1u, .06f);
}
void Canvas::picture(void* bitmap, float x, float y) {
    if (g_)
        static_cast<Graphics*>(g_)->DrawImage(static_cast<Bitmap*>(bitmap), x, y,
            float(static_cast<Bitmap*>(bitmap)->GetWidth()), float(static_cast<Bitmap*>(bitmap)->GetHeight()));
}
void cassette(Canvas& c, const std::wstring& t, int which, int side) {
    const float w = float(c.w), h = float(c.h);
    static const uint32_t band[] = {0xFF9C5A2E, 0xFF2E5E8C, 0xFFB23A2E, 0xFF3E7A4A, 0xFF6A4A8A, 0xFF444A50};
    c.box(0, 0, w, h, 0xFFEFE8D4);
    c.box(0, h * .42f, w, h * .10f, band[which % 6]); c.box(0, h * .56f, w, h * .05f, band[(which + 3) % 6]);
    c.text(side ? L"B" : L"A", SANS, h * .36f, band[which % 6], w * .025f, h * .03f, w * .1f, Canvas::LEFT, true);
    c.line(w * .14f, h * .20f, w * .96f, h * .20f, 0x60808080, 1.5f);
    c.line(w * .14f, h * .37f, w * .96f, h * .37f, 0x60808080, 1.5f);
    if (!t.empty()) {
        float px = h * .23f;
        while (px > 12 && c.width(t, HAND, px) > w * .80f) px -= 1;
        c.text(t, HAND, px, 0xFF1C2F6A, w * .15f, h * .03f + (h * .23f - px) * .4f, w * .82f);
    }
    c.text(L"C 10", SANS, h * .13f, BLACK, 0, h * .82f, w * .97f, Canvas::RIGHT, true);
    c.speckle(uint32_t(which) + 60, .07f);
}
void pager(Canvas& c, const Exchange& x, const std::wstring& line, float scroll, bool lamp, int number, int waiting) {
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, lamp ? 0xFF9CC98A : 0xFF8C9A80);
    const uint32_t dark = lamp ? 0xF0101C10 : 0xE0202620;
    wchar_t t[40];
    swprintf_s(t, L"%02d:%02d", x.now.hour(), x.now.minute());
    c.text(t, TYPE, h * .30f, dark, w * .03f, h * .04f, w * .4f, Canvas::LEFT, true);
    if (number) {
        swprintf_s(t, L"No.%03d", number);
        c.text(t, TYPE, h * .30f, dark, 0, h * .04f, w * .97f, Canvas::RIGHT, true);
    }
    if (waiting && !number) {
        c.frame(w * .80f, h * .09f, w * .14f, h * .22f, dark, 3);
        c.lines({w * .80f, h * .10f, w * .87f, h * .22f, w * .94f, h * .10f}, dark, 3);
    }
    c.text(line, TYPE, h * .46f, dark, w * .03f - scroll, h * .44f, 9000, Canvas::LEFT, true);
    for (float a = 0; a < w; a += 5) c.line(a, 0, a, h, 0x10000000, 1);
}
void wallpaper(Canvas& c) {                                             // sprigs on stripes, from 1974 and staying
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, 0xFFE4D9BE);
    for (int i = 0; i < 4; ++i) c.box(w / 4 * float(i), 0, w / 8, h, 0xFFDDCFAE);
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) {
        const float x = w / 4 * (float(i) + (j % 2 ? .5f : 0.f)) + w / 16, y = h / 4 * float(j) + h / 8;
        c.lines({x, y + 26, x + 3, y + 8, x, y - 8}, 0xFF8C9468, 2.4f);
        c.disc(x - 9, y + 10, 8, 4, 0xFF9CA474); c.disc(x + 11, y + 2, 8, 4, 0xFF9CA474);
        for (int k = 0; k < 5; ++k) {
            const float a = 1.2566f * float(k) - 1.57f;
            c.disc(x + std::cos(a) * 7, y - 13 + std::sin(a) * 7, 5.5f, 5.5f, i + j & 1 ? 0xFFC08A6A : 0xFFB9A05A);
        }
        c.disc(x, y - 13, 3.4f, 3.4f, 0xFF7A5A34);
    }
    c.speckle(8, .05f);
}
void plate(Canvas& c, const char* street) {
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, 0xFFF4F2EA);
    c.frame(3, 3, w - 6, h - 6, BLACK, 4);
    std::wstring s = widen(street);
    for (auto& q : s) q = wchar_t(towupper(q));
    float px = h * .56f;
    while (px > 12 && c.width(s, SANS, px, true) > w * .90f) px -= 1;
    c.text(s, SANS, px, BLACK, 0, (h - px * 1.16f) * .5f, w, Canvas::CENTRE, true);
    c.speckle(uint32_t(strlen(street)) * 3u, .07f);
}
void fascia(Canvas& c, const std::wstring& name, uint32_t ground, uint32_t col) {
    c.box(0, 0, float(c.w), float(c.h), ground);
    float px = c.h * .60f;
    while (px > 12 && c.width(name, SERIF, px, true) > c.w * .94f) px -= 1;
    c.text(name, SERIF, px, 0x60000000, 3, (c.h - px * 1.18f) * .5f + 3, float(c.w), Canvas::CENTRE, true);
    c.text(name, SERIF, px, col, 0, (c.h - px * 1.18f) * .5f, float(c.w), Canvas::CENTRE, true);
}
void sheet(Canvas& c, const std::wstring& title, const std::vector<std::wstring>& rows, bool hand) {
    const float w = float(c.w), h = float(c.h);
    c.box(0, 0, w, h, hand ? 0xFFF7F1D8 : 0xFFF6F3EA);
    if (hand) for (float y = h * .22f; y < h; y += h * .115f) c.line(0, y, w, y, 0x402A6AA0, 1.5f);
    c.text(title, hand ? HAND : SANS, h * .105f, hand ? 0xFF1C2F6A : BLACK, w * .06f, h * .055f, w * .9f, Canvas::LEFT,
        true);
    float y = h * .215f;
    for (const auto& r : rows) {
        c.text(
            r, hand ? HAND : SANS, h * .078f, hand ? 0xFF1C2F6A : BLACK, w * .06f, y - (hand ? h * .02f : 0), w * .92f);
        y += h * .115f;
    }
    c.speckle(uint32_t(rows.size()) + 11, .05f);
}
}  }  // namespace trmod::paint
