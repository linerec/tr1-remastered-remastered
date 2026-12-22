// The TRR menus' look, drawn with GDI+ (anti-aliased text, gradients, per-pixel alpha) into a buffer the overlay window
// shows with UpdateLayeredWindow. Laid out on a 1920 x 1080 design (scaled to the game window, centred), in the game
// title screen's colours: dark glass, gold hairlines, Palatino Linotype headings, Segoe UI text (both ship with
// Windows). The cheat panel is crimson on purpose. Arrows and other symbols are written as \u escapes.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "menu_ui.h"

#pragma comment(lib, "gdiplus.lib")

namespace trmod {
namespace ui {
namespace {

using namespace Gdiplus;

bool g_started = false, g_ok = false;
FontFamily* g_disp = nullptr;
FontFamily* g_body = nullptr;

FontFamily* pick_family(const wchar_t* const* names, int n) {
    for (int i = 0; i < n; ++i) {
        auto* f = new FontFamily(names[i]);
        if (f->IsAvailable()) return f;
        delete f;
    }
    return FontFamily::GenericSansSerif()->Clone();
}

bool startup() {
    if (!g_started) {
        g_started = true;
        GdiplusStartupInput in;
        ULONG_PTR token = 0;
        g_ok = GdiplusStartup(&token, &in, nullptr) == Ok;
        if (g_ok) {
            static const wchar_t* const disp[] = {L"Palatino Linotype", L"Book Antiqua", L"Georgia", L"Times New Roman"};
            static const wchar_t* const body[] = {L"Segoe UI", L"Tahoma", L"Arial"};
            g_disp = pick_family(disp, 4);
            g_body = pick_family(body, 3);
        }
    }
    return g_ok;
}

Color C(int r, int g, int b, int a = 255) { return Color(static_cast<BYTE>(a), static_cast<BYTE>(r), static_cast<BYTE>(g), static_cast<BYTE>(b)); }
Color with_alpha(const Color& c, int a) { return C(c.GetR(), c.GetG(), c.GetB(), a); }

const Color kGold = C(201, 163, 94), kGoldHi = C(236, 210, 154), kGoldDim = C(125, 103, 64);
const Color kInk = C(239, 230, 214), kMuted = C(163, 152, 134), kFaint = C(111, 103, 91);
const Color kCrimson = C(192, 80, 74), kCrimsonDim = C(110, 46, 42);
const Color kMoss = C(169, 196, 98), kMossHi = C(206, 226, 150), kMossDim = C(84, 102, 50);   // the Rough Rock panel

// The places the mouse can use, as the screen is painted: the cached layer's (the panel, the keys line) and the
// rows' (painted every time). Later ones lie over earlier ones.
struct HitBox {
    float x0, y0, x1, y1;
    Hit h;
};
std::vector<HitBox> g_fg_hits;
std::vector<HitBox>* g_sink = nullptr;
void add_hit(float x0, float y0, float x1, float y1, int what, int index = -1, int part = PART_ROW, float bx0 = 0,
             float bx1 = 0) {
    if (!g_sink) return;
    HitBox b{x0, y0, x1, y1, Hit{}};
    b.h.what = what;
    b.h.index = index;
    b.h.part = part;
    b.h.x0 = bx0;
    b.h.x1 = bx1;
    g_sink->push_back(b);
}

struct Ctx {
    Graphics* g;
    float s, ox, oy;
    int w, h;
    float X(float x) const { return ox + x * s; }
    float Y(float y) const { return oy + y * s; }
    float L(float v) const { return v * s; }
};

const StringFormat* fmt() {
    static StringFormat* f = nullptr;
    if (!f) {
        f = StringFormat::GenericTypographic()->Clone();
        f->SetFormatFlags(f->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    }
    return f;
}

float text_w(const Ctx& c, const wchar_t* s, const Font& f) {
    RectF r;
    c.g->MeasureString(s, -1, &f, PointF(0, 0), fmt(), &r);
    return r.Width;
}

// align: 0 left, 1 centre, 2 right of x. y is the top of the line.
float text(const Ctx& c, const wchar_t* s, const Font& f, const Color& col, float x, float y, int align = 0) {
    const float w = text_w(c, s, f);
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    SolidBrush b(col);
    c.g->DrawString(s, -1, &f, PointF(x, y), fmt(), &b);
    return x + w;
}

// Letter-spaced capitals (the eyebrows and group headers): `em` of the font size between letters.
float spaced_w(const Ctx& c, const wchar_t* s, const Font& f, float gap) {
    float w = 0;
    const size_t n = wcslen(s);
    for (size_t i = 0; i < n; ++i) {
        const wchar_t ch[2] = {s[i], 0};
        w += text_w(c, ch, f) + (i + 1 < n ? gap : 0);
    }
    return w;
}

float spaced(const Ctx& c, const wchar_t* s, const Font& f, const Color& col, float x, float y, float gap, int align = 0) {
    const float w = spaced_w(c, s, f, gap);
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    SolidBrush b(col);
    const size_t n = wcslen(s);
    for (size_t i = 0; i < n; ++i) {
        const wchar_t ch[2] = {s[i], 0};
        c.g->DrawString(ch, 1, &f, PointF(x, y), fmt(), &b);
        x += text_w(c, ch, f) + gap;
    }
    return x;
}

// Word-wrapped paragraph; returns the y below its last line.
float wrap(const Ctx& c, const wchar_t* s, const Font& f, const Color& col, float x, float y, float maxw, float lineh) {
    std::wstring line, word;
    auto flush = [&](bool force) {
        if (line.empty() && !force) return;
        text(c, line.c_str(), f, col, x, y);
        y += lineh;
        line.clear();
    };
    for (const wchar_t* p = s;; ++p) {
        if (*p == L' ' || *p == 0) {
            if (!word.empty()) {
                const std::wstring cand = line.empty() ? word : line + L" " + word;
                if (!line.empty() && text_w(c, cand.c_str(), f) > maxw) {
                    flush(false);
                    line = word;
                } else {
                    line = cand;
                }
                word.clear();
            }
            if (*p == 0) break;
        } else {
            word += *p;
        }
    }
    flush(false);
    return y;
}

void fill(const Ctx& c, const RectF& r, const Color& col) {
    SolidBrush b(col);
    c.g->FillRectangle(&b, r);
}

void vgrad(const Ctx& c, const RectF& r, const Color& top, const Color& bottom) {
    LinearGradientBrush b(PointF(r.X, r.Y - 1), PointF(r.X, r.Y + r.Height + 1), top, bottom);
    c.g->FillRectangle(&b, r);
}

// A horizontal hairline that fades out at both ends.
void hrule(const Ctx& c, float x, float y, float w, const Color& mid, const Color& side) {
    const float t = c.L(1) < 1 ? 1 : c.L(1);
    LinearGradientBrush b(PointF(x - 1, y), PointF(x + w + 1, y), C(0, 0, 0, 0), C(0, 0, 0, 0));
    const Color cols[5] = {with_alpha(side, 0), side, mid, side, with_alpha(side, 0)};
    const REAL pos[5] = {0.0f, 0.2f, 0.5f, 0.8f, 1.0f};
    b.SetInterpolationColors(cols, pos, 5);
    c.g->FillRectangle(&b, RectF(x, y, w, t));
}

void frame(const Ctx& c, const RectF& r, const Color& col, float th = 1) {
    Pen p(col, th);
    c.g->DrawRectangle(&p, r);
}

// Short L-shaped accents on the four corners.
void corners(const Ctx& c, const RectF& r, const Color& col, float len, float th) {
    SolidBrush b(col);
    const float x0 = r.X - th / 2, y0 = r.Y - th / 2, x1 = r.X + r.Width - th / 2, y1 = r.Y + r.Height - th / 2;
    c.g->FillRectangle(&b, RectF(x0, y0, len, th));
    c.g->FillRectangle(&b, RectF(x0, y0, th, len));
    c.g->FillRectangle(&b, RectF(x1 - len + th, y0, len, th));
    c.g->FillRectangle(&b, RectF(x1, y0, th, len));
    c.g->FillRectangle(&b, RectF(x0, y1, len, th));
    c.g->FillRectangle(&b, RectF(x0, y1 - len + th, th, len));
    c.g->FillRectangle(&b, RectF(x1 - len + th, y1, len, th));
    c.g->FillRectangle(&b, RectF(x1, y1 - len + th, th, len));
}

void glow(const Ctx& c, const RectF& r, const Color& col, int alpha, int steps, float step) {
    for (int i = 1; i <= steps; ++i) {
        RectF g = r;
        g.Inflate(i * step, i * step);
        Pen p(with_alpha(col, alpha * (steps - i + 1) / steps), step);
        c.g->DrawRectangle(&p, g);
    }
}

void shadow(const Ctx& c, const RectF& r, int alpha, int steps, float step) {
    for (int i = steps; i >= 1; --i) {
        RectF s = r;
        s.Inflate(i * step, i * step);
        s.Y += i * step * 0.6f;
        fill(c, s, C(0, 0, 0, alpha / steps));
    }
}

void pill_path(GraphicsPath* p, float x, float y, float w, float h) {
    p->AddArc(x, y, h, h, 90, 180);
    p->AddArc(x + w - h, y, h, h, 270, 180);
    p->CloseFigure();
}

// A switch, 54 x 26 at the design size. `red` = the cheat panel's colours; `dim` = drawn faded.
void switch_(const Ctx& c, float x, float y, bool on, bool red, bool dim) {
    const float w = c.L(54), h = c.L(26), k = c.L(18);
    const int a = dim ? 110 : 255;
    GraphicsPath p;
    pill_path(&p, x, y, w, h);
    if (on) {
        const Color top = red ? C(208, 104, 95, a) : C(216, 180, 108, a);
        const Color bot = red ? C(156, 58, 51, a) : C(168, 132, 63, a);
        LinearGradientBrush b(PointF(x, y - 1), PointF(x, y + h + 1), top, bot);
        c.g->FillPath(&b, &p);
        Pen pen(red ? C(240, 149, 140, a) : C(232, 201, 138, a), c.L(1));
        c.g->DrawPath(&pen, &p);
        SolidBrush knob(C(255, 247, 230, a));
        c.g->FillEllipse(&knob, x + w - k - c.L(4), y + (h - k) / 2, k, k);
    } else {
        SolidBrush b(C(43, 39, 34, a));
        c.g->FillPath(&b, &p);
        Pen pen(C(74, 67, 57, a), c.L(1));
        c.g->DrawPath(&pen, &p);
        SolidBrush knob(C(122, 112, 100, a));
        c.g->FillEllipse(&knob, x + c.L(4), y + (h - k) / 2, k, k);
    }
}

void diamond(const Ctx& c, float cx, float cy, float r, const Color& col) {
    const PointF pts[4] = {PointF(cx, cy - r), PointF(cx + r, cy), PointF(cx, cy + r), PointF(cx - r, cy)};
    SolidBrush b(col);
    c.g->FillPolygon(&b, pts, 4);
}

void dot(const Ctx& c, float cx, float cy, float r, const Color& col) {
    SolidBrush b(col);
    c.g->FillEllipse(&b, cx - r, cy - r, 2 * r, 2 * r);
}

bool has_symbol(const wchar_t* s) {
    for (; *s; ++s)
        if (*s >= 0x2000) return true;
    return false;
}

// "key - action" in the game's own hint style (the title screen's "Enter - Select"); align 2 = right of x.
void hint(const Ctx& c, const wchar_t* key, const wchar_t* rest, float x, float y, int align) {
    Font disp(g_disp, c.L(30), FontStyleRegular, UnitPixel);
    Font sym(g_body, c.L(28), FontStyleRegular, UnitPixel);
    const Font& kf = has_symbol(key) ? sym : disp;
    const float kw = text_w(c, key, kf), rw = text_w(c, rest, disp);
    if (align == 2) x -= kw + rw;
    const float ky = has_symbol(key) ? y + c.L(2) : y;
    for (int pass = 0; pass < 2; ++pass) {
        const float o = pass == 0 ? c.L(2) : 0;
        text(c, key, kf, pass == 0 ? C(0, 0, 0, 190) : C(241, 217, 163), x + o * 0.5f, ky + o);
        text(c, rest, disp, pass == 0 ? C(0, 0, 0, 190) : C(216, 183, 122), x + kw + o * 0.5f, y + o);
    }
}

// Several runs on one line: odd parts are keys (coloured `key`), even parts plain; align 2 = right of x.
// ids: for each key and its words, the KeyId a click on them presses (null or KEY_NONE: none).
void keyline(const Ctx& c, const wchar_t* const* parts, int n, float x, float y, int align, const Color& key,
             const Color& plain, float size, const int* ids = nullptr) {
    Font body(g_body, c.L(size), FontStyleRegular, UnitPixel);
    Font disp(g_disp, c.L(size), FontStyleRegular, UnitPixel);
    auto font_of = [&](int i) -> const Font& { return (i % 2 == 0 && !has_symbol(parts[i])) ? disp : body; };
    float total = 0;
    for (int i = 0; i < n; ++i) total += text_w(c, parts[i], font_of(i));
    if (align == 2) x -= total;
    for (int i = 0; i < n; ++i) {
        const float x0 = x;
        x = text(c, parts[i], font_of(i), i % 2 == 0 ? key : plain, x, y);
        if (ids && i % 2 == 1 && ids[i / 2] != KEY_NONE) {
            const float start = x0 - text_w(c, parts[i - 1], font_of(i - 1));
            add_hit(start - c.L(6), y - c.L(6), x + c.L(2), y + c.L(size * 1.5f), HIT_KEY, ids[i / 2]);
        }
    }
}

// s cut to fit maxw: from the front (an address, a path: its end matters) or from the back, with an ellipsis.
std::wstring fit(const Ctx& c, const wchar_t* s, const Font& f, float maxw, bool keep_end) {
    std::wstring t = s;
    if (text_w(c, t.c_str(), f) <= maxw) return t;
    while (t.size() > 1) {
        if (keep_end) t.erase(0, 1);
        else t.pop_back();
        const std::wstring shown = keep_end ? L"\u2026" + t : t + L"\u2026";
        if (text_w(c, shown.c_str(), f) <= maxw) return shown;
    }
    return t;
}

// ---------------------------------------------------------------- the veils behind (straight into the pixels: a
// full-window GDI+ gradient costs tens of milliseconds)

float piecewise(const float* pos, const float* val, int n, float t) {
    if (t <= pos[0]) return val[0];
    for (int i = 1; i < n; ++i)
        if (t <= pos[i]) return val[i - 1] + (val[i] - val[i - 1]) * (t - pos[i - 1]) / (pos[i] - pos[i - 1]);
    return val[n - 1];
}

// The start screen: clear at the top (the game's logo), dark from the middle down, darker at the sides.
void veil_start(uint32_t* px, int w, int h) {
    static const float vp[5] = {0.0f, 0.30f, 0.44f, 0.80f, 1.0f}, va[5] = {13, 51, 222, 246, 252};
    static const float hp[4] = {0.0f, 0.24f, 0.76f, 1.0f}, ha[4] = {150, 0, 0, 150};
    std::vector<float> side(static_cast<size_t>(w));
    for (int x = 0; x < w; ++x) side[x] = piecewise(hp, ha, 4, w > 1 ? x / (w - 1.0f) : 0) / 255.0f;
    for (int y = 0; y < h; ++y) {
        const float av = piecewise(vp, va, 5, h > 1 ? y / (h - 1.0f) : 0) / 255.0f;
        uint32_t* row = px + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const float a = 1 - (1 - av) * (1 - side[x]);
            row[x] = static_cast<uint32_t>(a * 255 + 0.5f) << 24;
        }
    }
}

// Darker toward the edges, around a point a little above the middle.
void veil_radial(uint32_t* px, int w, int h, int centre_a, int edge_a) {
    const float cx = w * 0.5f, cy = h * 0.46f, rx = w * 0.8f, ry = h * 0.8f;
    for (int y = 0; y < h; ++y) {
        const float dy = (y - cy) / ry;
        uint32_t* row = px + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const float dx = (x - cx) / rx;
            float t = std::sqrt(dx * dx + dy * dy);
            if (t > 1) t = 1;
            row[x] = static_cast<uint32_t>(centre_a + (edge_a - centre_a) * t + 0.5f) << 24;
        }
    }
}

// ---------------------------------------------------------------- start screen

void card(const Ctx& c, const View& v, int i, float x0, float y0, float strength) {
    const bool sel = strength > 0.99f;
    const bool lit = strength > 0;
    const RectF r(c.X(x0), c.Y(y0), c.L(540), c.L(384));
    if (sel) {
        shadow(c, r, 150, 6, c.L(6));
        glow(c, r, kGold, 24, 12, c.L(2.5f));
        vgrad(c, r, C(58, 45, 26, 242), C(16, 13, 9, 242));
        frame(c, r, kGold, c.L(1.2f));
        RectF in = r;
        in.Inflate(-c.L(4), -c.L(4));
        frame(c, in, C(236, 210, 154, 40), c.L(1));
        corners(c, r, kGoldHi, c.L(22), c.L(2));
    } else {
        shadow(c, r, 90, 4, c.L(5));
        vgrad(c, r, lit ? C(40, 33, 24, 238) : C(30, 26, 21, 235), C(10, 9, 7, 240));
        frame(c, r, lit ? C(201, 163, 94, 140) : C(201, 163, 94, 71), c.L(1));
    }
    Font tag(g_disp, c.L(19), FontStyleRegular, UnitPixel);
    Font title(g_disp, c.L(50), FontStyleRegular, UnitPixel);
    Font para(g_body, c.L(22), FontStyleRegular, UnitPixel);
    Font foot(g_body, c.L(19), FontStyleRegular, UnitPixel);
    const wchar_t* tags[2] = {L"THE ORIGINAL", L"REMASTERED REMASTERED"};
    const wchar_t* titles[2] = {L"Classic", L"TRR"};
    const wchar_t* paras[2] = {
        L"Tomb Raider as it was in 1996, with the Remastered graphics. Nothing added, nothing changed.",
        L"A map that fills in as you explore, a weapon wheel, modern over-the-shoulder aiming and fairer fights."};
    spaced(c, tags[i], tag, sel ? kGold : kMuted, c.X(x0 + 46), c.Y(y0 + 46), c.L(19 * 0.36f));
    spaced(c, titles[i], title, sel ? kGoldHi : C(207, 196, 178), c.X(x0 + 46), c.Y(y0 + 88), c.L(3));
    wrap(c, paras[i], para, sel ? C(217, 207, 191) : kMuted, c.X(x0 + 46), c.Y(y0 + 172), c.L(450), c.L(33));
    hrule(c, c.X(x0 + 46), c.Y(y0 + 306), c.L(448), sel ? C(201, 163, 94, 110) : C(201, 163, 94, 50),
          sel ? C(201, 163, 94, 80) : C(201, 163, 94, 40));
    wchar_t line[64];
    if (i == 0) wcscpy_s(line, L"No TRR features");
    else swprintf_s(line, L"%d of %d features on", v.features_on, v.features_total);
    text(c, line, foot, sel ? C(191, 174, 140) : kFaint, c.X(x0 + 46), c.Y(y0 + 324));
    if (i == 1)
        for (int d = 0; d < 3; ++d) diamond(c, c.X(x0 + 448 + d * 20), c.Y(y0 + 336), c.L(5.5f), sel ? kGold : kGoldDim);
}

void start_bg(const Ctx& c, const View&) {
    Font eyebrow(g_disp, c.L(22), FontStyleRegular, UnitPixel);
    spaced(c, L"CHOOSE HOW TO PLAY", eyebrow, kGold, c.X(960), c.Y(420), c.L(22 * 0.42f), 1);
    hrule(c, c.X(700), c.Y(466), c.L(520), kGold, kGoldDim);
}

void start_fg(const Ctx& c, const View& v) {
    const int mode_card = v.master ? 1 : 0;
    for (int i = 0; i < 2; ++i) {
        const float strength = v.start_sel == i ? 1.0f : (v.start_sel == 2 && i == mode_card ? 0.5f : 0.0f);
        const float x0 = 398.0f + i * 584.0f, y0 = strength > 0.99f ? 494.0f : 500.0f;
        card(c, v, i, x0, y0, strength);
        add_hit(c.X(x0), c.Y(y0), c.X(x0 + 540), c.Y(y0 + 384), HIT_CARD, i);
    }
    // Customize TRR features (and beside it Graphics, on G)
    const bool csel = v.start_sel == 2;
    Font link(g_body, c.L(22), FontStyleRegular, UnitPixel);
    Font arrow(g_body, c.L(16), FontStyleRegular, UnitPixel);
    const wchar_t* label = L"Customize TRR features";
    const wchar_t* glabel = L"Graphics";
    const float lw = text_w(c, label, link), box = c.L(26), gap = c.L(12);
    const float gw = v.graphics_key ? text_w(c, glabel, link) + gap + box : 0, apart = v.graphics_key ? c.L(72) : 0;
    float x = c.X(960) - (lw + gap + box + apart + gw) / 2;
    const float y = c.Y(916);
    if (v.graphics_key) {
        const float gx = x + lw + gap + box + apart;
        text(c, glabel, link, kMuted, gx, y);
        fill(c, RectF(gx, y + c.L(32), gw - gap - box, c.L(1)), C(201, 163, 94, 90));
        const RectF gb(gx + gw - box, y + c.L(2), box, box);
        add_hit(gx - c.L(10), y - c.L(10), gx + gw + c.L(10), y + c.L(40), HIT_GRAPHICS_LINK);
        frame(c, gb, kGoldDim, c.L(1));
        text(c, L"G", arrow, kGold, gb.X + box / 2, gb.Y + c.L(2), 1);
    }
    if (csel) {
        RectF hl(x - c.L(22), y - c.L(10), lw + gap + box + c.L(44), c.L(50));
        fill(c, hl, C(201, 163, 94, 34));
        frame(c, hl, C(201, 163, 94, 150), c.L(1));
        corners(c, hl, kGoldHi, c.L(12), c.L(2));
    }
    add_hit(x - c.L(22), y - c.L(10), x + lw + gap + box + c.L(22), y + c.L(40), HIT_CUSTOMIZE_LINK);
    text(c, label, link, csel ? kGoldHi : kMuted, x, y);
    fill(c, RectF(x, y + c.L(32), lw, c.L(1)), csel ? kGold : C(201, 163, 94, 90));
    const RectF kb(x + lw + gap, y + c.L(2), box, box);
    frame(c, kb, csel ? kGold : kGoldDim, c.L(1));
    text(c, L"\u2193", arrow, kGold, kb.X + box / 2, kb.Y + c.L(2), 1);
    if (csel) {
        hint(c, L"Enter", L" - Customize", c.X(400), c.Y(978), 0);
        hint(c, L"\u2191", L" - Back", c.X(1520), c.Y(978), 2);
    } else {
        hint(c, L"Enter", L" - Start", c.X(400), c.Y(978), 0);
        hint(c, L"\u2190 \u2192", L" - Choose", c.X(1520), c.Y(978), 2);
    }
}

// ---------------------------------------------------------------- customize

// Where each row and each group header goes (design units). Returns the row pitch (36 for up to 16 rows).
float customize_layout(const View& v, float* row_y, float* head_y) {
    // 36 a row and 36 a group heading (no gap before the first group), tightening inter-group space before pitch
    int groups = 0;
    const wchar_t* prev = nullptr;
    for (int i = 0; i < v.n; ++i)
        if (!prev || wcscmp(prev, v.f[i].group) != 0) {
            ++groups;
            prev = v.f[i].group;
        }
    const int gaps = groups > 0 ? groups - 1 : 0;
    float row_h = 36, gap = 12, head = 24;
    const float y0 = 245, room = 935 - y0;
    if (v.n > 0 && v.n * row_h + groups * head + gaps * gap > room) {
        gap = 10;
        head = 21;
        if (v.n * row_h + groups * head + gaps * gap > room) {
            gap = 6;
            head = 20;
            row_h = (room - groups * head - gaps * gap) / v.n;
        }
    }
    float y = y0;
    prev = nullptr;
    for (int i = 0; i < v.n; ++i) {
        head_y[i] = -1;
        if (!prev || wcscmp(prev, v.f[i].group) != 0) {
            if (prev) y += gap;
            head_y[i] = y;
            y += head;
            prev = v.f[i].group;
        }
        row_y[i] = y;
        y += row_h;
    }
    return row_h;
}

void customize_bg(const Ctx& c, const View& v) {
    const RectF panel(c.X(340), c.Y(64), c.L(1240), c.L(952));
    shadow(c, panel, 170, 8, c.L(7));
    fill(c, panel, C(13, 11, 9, 232));
    frame(c, panel, C(201, 163, 94, 115), c.L(1));
    corners(c, panel, kGoldHi, c.L(22), c.L(2));
    Font eyebrow(g_disp, c.L(21), FontStyleRegular, UnitPixel);
    Font h1(g_disp, c.L(46), FontStyleRegular, UnitPixel);
    Font group(g_disp, c.L(17), FontStyleRegular, UnitPixel);
    spaced(c, L"TRR  \u00B7  FEATURES", eyebrow, kGold, c.X(394), c.Y(104), c.L(21 * 0.42f));
    text(c, L"Customize", h1, kInk, c.X(394), c.Y(144));
    if (v.version && *v.version) {
        Font ver(g_body, c.L(15), FontStyleRegular, UnitPixel);
        text(c, v.version, ver, kFaint, c.X(1526), c.Y(108), 2);
    }
    hrule(c, c.X(394), c.Y(229), c.L(1132), kGold, kGoldDim);
    float row_y[kMaxFeatures], head_y[kMaxFeatures];
    customize_layout(v, row_y, head_y);
    for (int i = 0; i < v.n; ++i)
        if (head_y[i] >= 0) spaced(c, v.f[i].group, group, kGold, c.X(410), c.Y(head_y[i]), c.L(17 * 0.34f));
    fill(c, RectF(c.X(1080), c.Y(249), c.L(1), c.L(676)), C(201, 163, 94, 51));
    fill(c, RectF(c.X(394), c.Y(944), c.L(1132), c.L(1)), C(201, 163, 94, 51));
    add_hit(panel.X, panel.Y, panel.X + panel.Width, panel.Y + panel.Height, HIT_PANEL);
    const wchar_t* left[] = {L"\u2191\u2193", L"  Select    ", L"Enter", L"  Switch    ", L"R", L"  Recommended    ",
                             L"A", L"  AI    ", L"G", L"  Graphics    ", L"H", L"  Home"};
    static const int ids[] = {KEY_NONE, KEY_NONE, KEY_R, KEY_A, KEY_G, KEY_H};
    keyline(c, left, v.graphics_key ? 12 : 8, c.X(394), c.Y(962), 0, kGold, kMuted, 19, ids);
    const wchar_t* right[] = {L"Esc", L"  Done  \u00B7  saved"};
    static const int ids_esc[] = {KEY_ESC};
    keyline(c, right, 2, c.X(1526), c.Y(962), 2, kGold, kMuted, 19, ids_esc);
}

void customize_fg(const Ctx& c, const View& v) {
    Font master(g_disp, c.L(24), FontStyleRegular, UnitPixel);
    Font row(g_body, c.L(21), FontStyleRegular, UnitPixel);
    Font deyebrow(g_disp, c.L(16), FontStyleRegular, UnitPixel);
    Font dtitle(g_disp, c.L(40), FontStyleRegular, UnitPixel);
    Font dpara(g_body, c.L(21), FontStyleRegular, UnitPixel);
    Font meta(g_body, c.L(18), FontStyleRegular, UnitPixel);

    // the TRR switch, top right
    const float xr = c.X(1526), cy = c.Y(179);
    const wchar_t* state = v.master ? L"ON" : L"OFF";
    const float sw_w = spaced_w(c, state, master, c.L(24 * 0.18f));
    const float pill_x = xr - c.L(64) - c.L(18) - c.L(54);
    const float trr_w = spaced_w(c, L"TRR", master, c.L(24 * 0.18f));
    const float trr_x = pill_x - c.L(18) - trr_w;
    add_hit(trr_x - c.L(20), cy - c.L(28), xr + c.L(16), cy + c.L(28), HIT_MASTER);
    if (v.sel == -1) {
        RectF hl(trr_x - c.L(20), cy - c.L(28), xr + c.L(16) - (trr_x - c.L(20)), c.L(56));
        fill(c, hl, C(201, 163, 94, 40));
        frame(c, hl, C(201, 163, 94, 170), c.L(1));
        corners(c, hl, kGoldHi, c.L(12), c.L(2));
    }
    spaced(c, L"TRR", master, v.sel == -1 ? kGoldHi : kMuted, trr_x, cy - c.L(16), c.L(24 * 0.18f));
    switch_(c, pill_x, cy - c.L(13), v.master, false, false);
    spaced(c, state, master, v.master ? kGoldHi : kMuted, xr - c.L(64) + (c.L(64) - sw_w), cy - c.L(16), c.L(24 * 0.18f));
    if (v.master_changed) dot(c, xr + c.L(8), cy - c.L(14), c.L(3.5f), kGoldHi);

    // the rows
    float row_y[kMaxFeatures], head_y[kMaxFeatures];
    const float row_h = customize_layout(v, row_y, head_y);
    for (int i = 0; i < v.n; ++i) {
        const Feature& f = v.f[i];
        const float y = row_y[i];
        const RectF r(c.X(394), c.Y(y), c.L(640), c.L(row_h));
        add_hit(r.X, r.Y, r.X + r.Width, r.Y + r.Height, HIT_FEATURE, i);
        const bool sel = v.sel == i;
        if (sel) {
            LinearGradientBrush b(PointF(r.X - 1, r.Y), PointF(r.X + r.Width + 1, r.Y), C(201, 163, 94, 60), C(201, 163, 94, 8));
            c.g->FillRectangle(&b, r);
            fill(c, RectF(r.X, r.Y, c.L(3), r.Height), kGoldHi);
        }
        const bool active = v.master || f.independent;
        const Color name_col = sel ? C(255, 244, 220) : (active ? C(217, 207, 191) : C(150, 141, 127));
        const float end = text(c, f.name, row, name_col, c.X(410), c.Y(y + 4));
        if (f.changed) dot(c, end + c.L(12), c.Y(y + 19), c.L(3.5f), kGoldHi);
        switch_(c, c.X(394 + 640 - 16 - 54), c.Y(y + 5), f.on, false, !active);
    }

    // the description of what is selected
    const float dx = c.X(1126);
    if (v.sel < 0) {
        spaced(c, L"MODE", deyebrow, kGold, dx, c.Y(272), c.L(16 * 0.42f));
        text(c, v.master ? L"TRR" : L"Classic", dtitle, kGoldHi, dx, c.Y(300));
        wrap(c,
             v.master ? L"TRR is on: the features switched on below are used. Switch it off to play Classic, the "
                        L"original game with nothing added; your choices below are kept for when you switch it on again."
                      : L"Classic: the original game, with nothing added. Switch TRR on to use the features switched "
                        L"on below.",
             dpara, C(207, 197, 180), dx, c.Y(376), c.L(400), c.L(34));
    } else if (v.sel < v.n) {
        const Feature& f = v.f[v.sel];
        spaced(c, f.group, deyebrow, kGold, dx, c.Y(272), c.L(16 * 0.42f));
        text(c, f.name, dtitle, kGoldHi, dx, c.Y(300));
        float yy = wrap(c, f.desc, dpara, C(207, 197, 180), dx, c.Y(376), c.L(400), c.L(34));
        yy += c.L(24);
        for (int k = 0; k < 2; ++k) {
            if (!f.meta_key[k]) continue;
            text(c, f.meta_key[k], meta, kGold, dx, yy);
            const float next = wrap(c, f.meta_val[k], meta, kMuted, dx + c.L(110), yy, c.L(290), c.L(27));
            yy = next + c.L(7);
        }
    }
}

// ---------------------------------------------------------------- cheats

struct CheatLayout {
    float rows_y, foot_y, h;
    int switches, actions;
};

CheatLayout cheat_layout(const View& v) {
    CheatLayout l{};
    for (int i = 0; i < v.cheat_n; ++i) (v.c[i].action ? l.actions : l.switches)++;
    l.rows_y = 284;
    const float end = l.rows_y + l.switches * 42 + (l.actions ? 21 + l.actions * 42 : 0);
    l.foot_y = end + 18;
    l.h = l.foot_y + 24 + 28 - 96;
    return l;
}

void cheats_bg(const Ctx& c, const View& v) {
    const CheatLayout l = cheat_layout(v);
    const RectF panel(c.X(96), c.Y(96), c.L(620), c.L(l.h));
    shadow(c, panel, 150, 6, c.L(6));
    glow(c, panel, kCrimson, 20, 10, c.L(3));
    vgrad(c, panel, C(34, 14, 13, 242), C(12, 8, 8, 242));
    frame(c, panel, C(192, 80, 74, 160), c.L(1));
    Font eyebrow(g_disp, c.L(21), FontStyleRegular, UnitPixel);
    Font h1(g_disp, c.L(42), FontStyleRegular, UnitPixel);
    Font sub(g_body, c.L(18), FontStyleRegular, UnitPixel);
    spaced(c, L"SECRETS", eyebrow, kCrimson, c.X(136), c.Y(132), c.L(21 * 0.42f));
    text(c, v.roads ? L"Driving checkpoints" : L"Cheats", h1, kInk, c.X(136), c.Y(162));
    text(c, v.roads ? L"Keep your ride. On foot, start in a Wendover." : L"Not saved  \u00B7  everything here is off whenever the game starts", sub, C(168, 143, 138), c.X(136), c.Y(226));
    hrule(c, c.X(136), c.Y(266), c.L(540), kCrimson, kCrimsonDim);
    if (l.actions && l.switches)
        fill(c, RectF(c.X(136), c.Y(l.rows_y + l.switches * 42 + 10), c.L(540), c.L(1)), C(192, 80, 74, 64));
    add_hit(panel.X, panel.Y, panel.X + panel.Width, panel.Y + panel.Height, HIT_PANEL);
    const wchar_t* left[] = {L"\u2191\u2193", L"  Select     ", L"Enter", v.roads ? L"  Drive" : L"  Use"};
    keyline(c, left, 4, c.X(136), c.Y(l.foot_y), 0, kCrimson, C(156, 135, 131), 17);
    const wchar_t* right[] = {L"Esc", L"  Back     ", v.cheat_key, L"  Close"};   // (back to the TRR menu)
    static const int ids_close[] = {KEY_ESC, KEY_CHEATS};
    keyline(c, right, 4, c.X(676), c.Y(l.foot_y), 2, kCrimson, C(156, 135, 131), 17, ids_close);
}

void cheats_fg(const Ctx& c, const View& v) {
    const CheatLayout l = cheat_layout(v);
    Font row(g_body, c.L(21), FontStyleRegular, UnitPixel);
    Font give(g_disp, c.L(16), FontStyleRegular, UnitPixel);
    float y = l.rows_y;
    bool sep_done = false;
    for (int i = 0; i < v.cheat_n; ++i) {
        const Cheat& ch = v.c[i];
        if (ch.action && !sep_done) {
            y += 21;
            sep_done = true;
        }
        const RectF r(c.X(136), c.Y(y), c.L(540), c.L(42));
        add_hit(r.X, r.Y, r.X + r.Width, r.Y + r.Height, HIT_CHEAT, i);
        const bool sel = v.cheat_sel == i;
        if (sel) {
            LinearGradientBrush b(PointF(r.X - 1, r.Y), PointF(r.X + r.Width + 1, r.Y), C(192, 80, 74, 75), C(192, 80, 74, 8));
            c.g->FillRectangle(&b, r);
            fill(c, RectF(r.X, r.Y, c.L(3), r.Height), C(240, 138, 128));
        }
        text(c, ch.name, row, sel ? C(255, 236, 232) : C(230, 214, 210), c.X(152), c.Y(y + 7));
        if (ch.action) {
            const wchar_t* button = ch.button ? ch.button : L"GIVE";
            const float gw = spaced_w(c, button, give, c.L(16 * 0.24f));
            const RectF b(c.X(136 + 540 - 16) - gw - c.L(28), c.Y(y + 8), gw + c.L(28), c.L(26));
            if (sel) fill(c, b, C(192, 80, 74, 60));
            frame(c, b, C(192, 80, 74, sel ? 230 : 180), c.L(1));
            spaced(c, button, give, C(240, 179, 172), b.X + c.L(14), b.Y + c.L(4), c.L(16 * 0.24f));
        } else {
            switch_(c, c.X(136 + 540 - 16 - 54), c.Y(y + 8), ch.on, true, false);
        }
        y += 42;
    }
}

// ---------------------------------------------------------------- the TRR menu (F11)
// A panel in the middle, like the game's own menus: one large row a panel it opens, its name (and the key that opens
// it from here), a line of what is in it (or why it cannot open), how it stands on the right, an arrow. The left edge
// of each row has its panel's colour: gold Customize, moss the Graphics panels, crimson Cheats.

constexpr float kHubX = 520, kHubW = 880, kHubTop = 104;
constexpr float kHubRowsTop = kHubTop + 206, kHubRowH = 86, kHubGap = 16;

struct HubLayout {
    float row_y[kMaxHub];
    float end;   // below the last row
};

HubLayout hub_layout(const View& v) {
    HubLayout l{};
    float y = kHubRowsTop;
    for (int i = 0; i < v.hub_n && i < kMaxHub; ++i) {
        if (v.hub[i].gap && i > 0) y += kHubGap;
        l.row_y[i] = y;
        y += kHubRowH;
    }
    l.end = y;
    return l;
}

struct Accent {
    Color base, hi, dim;
};
Accent accent_of(int a) {
    if (a == 1) return Accent{kMoss, kMossHi, kMossDim};
    if (a == 2) return Accent{kCrimson, C(240, 138, 128), kCrimsonDim};
    return Accent{kGold, kGoldHi, kGoldDim};
}

void hub_bg(const Ctx& c, const View& v) {
    const HubLayout l = hub_layout(v);
    const RectF panel(c.X(kHubX), c.Y(kHubTop), c.L(kHubW), c.L(l.end + 84 - kHubTop));
    shadow(c, panel, 170, 8, c.L(7));
    vgrad(c, panel, C(22, 19, 15, 238), C(10, 9, 7, 240));
    frame(c, panel, C(201, 163, 94, 115), c.L(1));
    corners(c, panel, kGoldHi, c.L(22), c.L(2));
    add_hit(panel.X, panel.Y, panel.X + panel.Width, panel.Y + panel.Height, HIT_PANEL);
    Font eyebrow(g_disp, c.L(21), FontStyleRegular, UnitPixel);
    Font h1(g_disp, c.L(54), FontStyleRegular, UnitPixel);
    Font sub(g_body, c.L(19), FontStyleRegular, UnitPixel);
    const float x0 = kHubX + 56, x1 = kHubX + kHubW - 56;
    spaced(c, L"REMASTERED REMASTERED", eyebrow, kGold, c.X(x0), c.Y(kHubTop + 42), c.L(21 * 0.42f));
    spaced(c, L"TRR", h1, kInk, c.X(x0), c.Y(kHubTop + 72), c.L(6));
    if (v.version && *v.version) {
        Font ver(g_body, c.L(15), FontStyleRegular, UnitPixel);
        text(c, v.version, ver, kFaint, c.X(x1), c.Y(kHubTop + 46), 2);
    }
    text(c, L"Choose a panel  \u00B7  Esc there comes back here", sub, kMuted, c.X(x0), c.Y(kHubTop + 146));
    hrule(c, c.X(x0), c.Y(kHubTop + 188), c.L(x1 - x0), kGold, kGoldDim);
    for (int i = 1; i < v.hub_n && i < kMaxHub; ++i)   // a hairline between the groups
        if (v.hub[i].gap)
            fill(c, RectF(c.X(x0), c.Y(l.row_y[i] - kHubGap / 2 - 1), c.L(x1 - x0), c.L(1)), C(201, 163, 94, 45));
    fill(c, RectF(c.X(x0), c.Y(l.end + 12), c.L(x1 - x0), c.L(1)), C(201, 163, 94, 51));
    const wchar_t* left[] = {L"\u2191\u2193", L"  Select    ", L"Enter", L"  Open"};
    keyline(c, left, 4, c.X(x0), c.Y(l.end + 30), 0, kGold, kMuted, 19);
    const wchar_t* right[] = {L"Esc", L"  Close"};
    static const int ids_esc[] = {KEY_ESC};
    keyline(c, right, 2, c.X(x1), c.Y(l.end + 30), 2, kGold, kMuted, 19, ids_esc);
}

void hub_fg(const Ctx& c, const View& v) {
    const HubLayout l = hub_layout(v);
    Font name(g_disp, c.L(34), FontStyleRegular, UnitPixel);
    Font desc(g_body, c.L(19), FontStyleRegular, UnitPixel);
    Font badge(g_body, c.L(15), FontStyleRegular, UnitPixel);
    Font chevron(g_disp, c.L(40), FontStyleRegular, UnitPixel);
    const float x0 = kHubX + 40, x1 = kHubX + kHubW - 40;
    for (int i = 0; i < v.hub_n && i < kMaxHub; ++i) {
        const HubRow& r = v.hub[i];
        const Accent a = accent_of(r.accent);
        const float y = l.row_y[i];
        const RectF box(c.X(x0), c.Y(y + 3), c.L(x1 - x0), c.L(kHubRowH - 6));
        add_hit(box.X, box.Y, box.X + box.Width, box.Y + box.Height, HIT_HUB, i);
        const bool sel = r.enabled && v.hub_sel == i;
        if (sel) {
            LinearGradientBrush b(PointF(box.X - 1, box.Y), PointF(box.X + box.Width + 1, box.Y),
                                  with_alpha(a.base, 72), with_alpha(a.base, 6));
            c.g->FillRectangle(&b, box);
            frame(c, box, with_alpha(a.base, 130), c.L(1));
            corners(c, box, a.hi, c.L(14), c.L(2));
        }
        fill(c, RectF(box.X, box.Y, c.L(sel ? 4.0f : 3.0f), box.Height),
             sel ? a.hi : with_alpha(a.base, r.enabled ? 150 : 45));
        const float tx = c.X(x0 + 28);
        const float end = text(c, r.name, name, !r.enabled ? kFaint : sel ? C(255, 244, 220) : C(217, 207, 191), tx,
                               c.Y(y + 12));
        if (r.key && *r.key) {   // the key that opens it from here, in a small frame
            float kw = text_w(c, r.key, badge) + c.L(14);
            if (kw < c.L(24)) kw = c.L(24);
            const RectF kb(end + c.L(16), c.Y(y + 24), kw, c.L(24));
            frame(c, kb, sel ? a.base : with_alpha(a.base, 110), c.L(1));
            text(c, r.key, badge, sel ? a.hi : with_alpha(a.base, 210), kb.X + kw / 2, kb.Y + c.L(3), 1);
        }
        float right_room = 0;
        if (r.enabled) {
            text(c, L"\u203A", chevron, sel ? a.hi : kFaint, c.X(x1 - 22), c.Y(y + 14), 2);
            if (r.status[0]) text(c, r.status, desc, sel ? a.hi : kMuted, c.X(x1 - 58), c.Y(y + 22), 2);
            right_room = 70;
        }
        const std::wstring d = fit(c, r.desc, desc, c.L(x1 - x0 - 28 - right_room), false);
        text(c, d.c_str(), desc, !r.enabled ? kFaint : sel ? C(214, 204, 186) : kMuted, tx, c.Y(y + 54));
    }
}

// ---------------------------------------------------------------- rough rock
// A narrow panel on the left (moss green), so the game behind shows every change while a value is moved.

// It starts higher than the other panels and packs its rows closer. Rows that do not fit a 1080-line screen scroll:
// the list moves with the selection (in proportion), so the selected row is always in view.
constexpr float kRockTop = 40;
constexpr float kRockRow = 27;
constexpr float kRockRowsTop = kRockTop + 184;
constexpr float kRockRowsEnd = 916;   // the rows end here at the most; the description and keys fit below

// row_y / head_y: where each row and heading is (head_y -1: none); a row outside kRockRowsTop..end is not shown.
// Returns how far the list is scrolled.
float rock_layout(const View& v, float* row_y, float* head_y, float* end_y) {
    float y = kRockRowsTop;
    for (int i = 0; i < v.rock_n; ++i) {
        head_y[i] = -1;
        if (v.rock[i].group) {
            y += 6;
            head_y[i] = y;
            y += 22;
        }
        row_y[i] = y;
        y += kRockRow;
    }
    float scroll = 0;
    if (y > kRockRowsEnd && v.rock_n > 1) {
        const int sel = v.rock_anchor < 0 ? 0 : (v.rock_anchor >= v.rock_n ? v.rock_n - 1 : v.rock_anchor);
        scroll = static_cast<float>(static_cast<int>((y - kRockRowsEnd) * sel / (v.rock_n - 1)));
        for (int i = 0; i < v.rock_n; ++i) {
            row_y[i] -= scroll;
            if (head_y[i] >= 0) head_y[i] -= scroll;
        }
        y = kRockRowsEnd;
    }
    *end_y = y;
    return scroll;
}
bool rock_row_shown(float y, float end) { return y >= kRockRowsTop - 0.5f && y + kRockRow <= end + 0.5f; }

float rock_panel_h(const View& v) {
    float row_y[kMaxRockRows], head_y[kMaxRockRows], end;
    rock_layout(v, row_y, head_y, &end);
    return end + 16 + 84 + 44 - kRockTop;   // description, keys
}

void rock_bg(const Ctx& c, const View& v) {
    const RectF panel(c.X(96), c.Y(kRockTop), c.L(640), c.L(rock_panel_h(v)));
    shadow(c, panel, 150, 6, c.L(6));
    glow(c, panel, kMoss, 16, 10, c.L(3));
    vgrad(c, panel, C(22, 26, 18, 236), C(10, 12, 9, 236));
    frame(c, panel, C(169, 196, 98, 150), c.L(1));
    Font eyebrow(g_disp, c.L(21), FontStyleRegular, UnitPixel);
    Font h1(g_disp, c.L(42), FontStyleRegular, UnitPixel);
    Font sub(g_body, c.L(18), FontStyleRegular, UnitPixel);
    Font group(g_disp, c.L(16), FontStyleRegular, UnitPixel);
    add_hit(panel.X, panel.Y, panel.X + panel.Width, panel.Y + panel.Height, HIT_PANEL);
    const bool world = v.rock_panel == 1, home = v.rock_panel == 2, ai = v.rock_panel == 3, inner = world || home || ai;
    spaced(c, ai ? L"TRR  \u00B7  AI" : inner ? L"TRR  \u00B7  GRAPHICS" : L"TRR  \u00B7  LOOK", eyebrow, kMoss, c.X(136),
           c.Y(kRockTop + 34), c.L(21 * 0.42f));
    text(c, world ? L"World" : home ? L"Lara\u2019s Home" : ai ? L"AI companion" : L"Graphics", h1, kInk, c.X(136),
         c.Y(kRockTop + 62));
    text(c, home ? L"Weather, the hour, the snow  \u00B7  saved when you close"
         : ai    ? L"Who gives the townsfolk their words  \u00B7  saved when you close"
                 : L"Every change shows at once  \u00B7  saved when you close",
         sub, C(160, 168, 140), c.X(136), c.Y(kRockTop + 124));
    hrule(c, c.X(136), c.Y(kRockTop + 164), c.L(560), kMoss, kMossDim);
    float row_y[kMaxRockRows], head_y[kMaxRockRows], end;
    rock_layout(v, row_y, head_y, &end);
    for (int i = 0; i < v.rock_n; ++i)   // a heading shows with its row
        if (head_y[i] >= 0 && rock_row_shown(row_y[i], end))
            spaced(c, v.rock[i].group, group, kMoss, c.X(152), c.Y(head_y[i]), c.L(17 * 0.34f));
    fill(c, RectF(c.X(136), c.Y(end + 10), c.L(560), c.L(1)), C(169, 196, 98, 60));
    const float foot = end + 16 + 84;
    const wchar_t* left_inner[] = {L"\u2191\u2193", L"  Select    ", L"\u2190\u2192", L"  Change    ", L"Enter", L"  Switch"};
    const wchar_t* left_top[] = {L"\u2191\u2193", L"  Select    ", L"\u2190\u2192", L"  Change    ", L"W", L"  World    ",
                                 L"H", L"  Home"};
    static const int ids_top[] = {KEY_NONE, KEY_NONE, KEY_W, KEY_H};
    keyline(c, inner ? left_inner : left_top, inner ? 6 : 8, c.X(136), c.Y(foot), 0, kMoss, C(150, 156, 132), 17,
            inner ? nullptr : ids_top);
    const wchar_t* right[] = {L"Esc", inner || v.rock_back ? L"  Back" : L"  Done"};
    static const int ids_esc[] = {KEY_ESC};
    keyline(c, right, 2, c.X(696), c.Y(foot), 2, kMoss, C(150, 156, 132), 17, ids_esc);
}

void rock_fg(const Ctx& c, const View& v) {
    Font row(g_body, c.L(19), FontStyleRegular, UnitPixel);
    Font val(g_body, c.L(17), FontStyleRegular, UnitPixel);
    Font desc(g_body, c.L(17), FontStyleRegular, UnitPixel);
    float row_y[kMaxRockRows], head_y[kMaxRockRows], end;
    const float scroll = rock_layout(v, row_y, head_y, &end);
    const float right = 696 - 16;
    if (scroll > 0 || (v.rock_n > 0 && !rock_row_shown(row_y[v.rock_n - 1], end))) {   // more rows above / below
        Font arrow(g_body, c.L(15), FontStyleRegular, UnitPixel);
        if (scroll > 0) text(c, L"\u25B2", arrow, kFaint, c.X(right + 34), c.Y(kRockRowsTop + 4), 2);
        if (!rock_row_shown(row_y[v.rock_n - 1], end)) text(c, L"\u25BC", arrow, kFaint, c.X(right + 34), c.Y(end - 20), 2);
    }
    for (int i = 0; i < v.rock_n; ++i) {
        const RockRow& r = v.rock[i];
        const float y = row_y[i];
        if (!rock_row_shown(y, end)) continue;
        const RectF box(c.X(136), c.Y(y), c.L(560), c.L(kRockRow));
        const bool sel = v.rock_sel == i;
        if (sel) {
            LinearGradientBrush b(PointF(box.X - 1, box.Y), PointF(box.X + box.Width + 1, box.Y), C(169, 196, 98, 70),
                                  C(169, 196, 98, 8));
            c.g->FillRectangle(&b, box);
            fill(c, RectF(box.X, box.Y, c.L(3), box.Height), kMossHi);
        }
        text(c, r.name, row, sel ? C(246, 250, 232) : C(214, 218, 198), c.X(152), c.Y(y + 2));
        add_hit(box.X, box.Y, box.X + box.Width, box.Y + box.Height, HIT_ROCK, i);
        const Color faint_val = C(132, 140, 116);
        if (r.kind == 5) {   // a text field: what is set (or typed), its end in view
            const bool editing = v.edit_row == i;
            const RectF fb(c.X(392), c.Y(y + 1), c.X(right + 10) - c.X(392), c.L(kRockRow - 2));
            fill(c, fb, editing ? C(8, 10, 7, 230) : C(16, 19, 13, sel ? 220 : 160));
            frame(c, fb, editing ? kMossHi : sel ? C(169, 196, 98, 150) : C(169, 196, 98, 60), c.L(1));
            const float maxw = fb.Width - c.L(18);
            if (editing) {
                const std::wstring t = fit(c, v.edit_text, val, maxw - c.L(6), true);
                if (v.edit_all && !t.empty()) {
                    RectF tb;
                    c.g->MeasureString(t.c_str(), -1, &val, PointF(0, 0), &tb);
                    fill(c, RectF(fb.X + c.L(6), c.Y(y + 4), tb.Width, c.L(19)), C(169, 196, 98, 110));
                }
                const float tail = text(c, t.c_str(), val, C(240, 244, 228), fb.X + c.L(8), c.Y(y + 3));
                if (v.edit_caret) fill(c, RectF(tail + c.L(1), c.Y(y + 5), c.L(1.5f), c.L(17)), kMossHi);
            } else {
                const std::wstring t = fit(c, r.value, val, maxw, true);
                text(c, t.c_str(), val, r.dim ? faint_val : sel ? kMossHi : C(196, 206, 170), fb.X + c.L(8), c.Y(y + 3));
            }
            continue;
        }
        if (r.kind == 6) {   // a button
            const float bw = text_w(c, r.value, val) + c.L(30);
            const RectF bb(c.X(right + 10) - bw, c.Y(y + 1), bw, c.L(kRockRow - 2));
            fill(c, bb, sel ? C(169, 196, 98, 120) : C(169, 196, 98, 34));
            frame(c, bb, sel ? kMossHi : C(169, 196, 98, 120), c.L(1));
            text(c, r.value, val, sel ? C(250, 252, 240) : C(214, 222, 186), bb.X + bw / 2, c.Y(y + 3), 1);
            continue;
        }
        if (r.kind == 1) {
            const float vw = text_w(c, r.value, val);
            const float mid = c.X(right - 18) - vw / 2;
            add_hit(c.X(right - 26) - vw - c.L(16), box.Y, mid, box.Y + box.Height, HIT_ROCK, i, PART_LESS);
            add_hit(mid, box.Y, c.X(right + 16), box.Y + box.Height, HIT_ROCK, i, PART_MORE);
        }
        if (r.kind == 2) {
            const float bx = 420, bw = 190;
            add_hit(c.X(bx - 10), box.Y, c.X(bx + bw + 10), box.Y + box.Height, HIT_ROCK, i, PART_BAR, c.X(bx), c.X(bx + bw));
        }
        if (r.kind == 0) {
            switch_(c, c.X(right - 54), c.Y(y + 0.5f), r.on, false, false);
        } else if (r.kind == 1) {
            const Color vc = sel ? kMossHi : C(196, 206, 170);
            text(c, L"\u203A", val, sel ? kMossHi : kFaint, c.X(right), c.Y(y + 3), 2);
            const float vw = text_w(c, r.value, val);
            text(c, r.value, val, vc, c.X(right - 18) - vw, c.Y(y + 3));
            text(c, L"\u2039", val, sel ? kMossHi : kFaint, c.X(right - 26) - vw, c.Y(y + 3), 2);
        } else if (r.kind == 4) {   // a value only shown (cut to the room beside the name)
            const float room = c.X(right) - (c.X(152) + text_w(c, r.name, row) + c.L(24));
            const std::wstring t = fit(c, r.value, val, room, false);
            text(c, t.c_str(), val, r.dim ? faint_val : sel ? kMossHi : C(176, 184, 156), c.X(right), c.Y(y + 3), 2);
        } else if (r.kind == 3) {   // opens a panel: what is in it, and an arrow
            const float vw = text_w(c, r.value, val);
            text(c, r.value, val, sel ? kMossHi : kFaint, c.X(right - 18) - vw, c.Y(y + 3));
            text(c, L"\u203A", row, sel ? kMossHi : C(196, 206, 170), c.X(right), c.Y(y + 1), 2);
        } else {
            const float bx = 420, bw = 190, by = y + 12.5f;
            fill(c, RectF(c.X(bx), c.Y(by), c.L(bw), c.L(3)), C(70, 78, 58));
            const float f = r.frac < 0 ? 0 : (r.frac > 1 ? 1 : r.frac);
            fill(c, RectF(c.X(bx), c.Y(by), c.L(bw * f), c.L(3)), sel ? kMossHi : kMoss);
            dot(c, c.X(bx + bw * f), c.Y(by + 1.5f), c.L(sel ? 7.0f : 5.5f), sel ? kMossHi : C(196, 206, 170));
            text(c, r.value, val, sel ? kMossHi : C(196, 206, 170), c.X(right), c.Y(y + 3), 2);
        }
    }
    wrap(c, v.rock_desc ? v.rock_desc : L"", desc, C(190, 194, 176), c.X(136), c.Y(end + 22), c.L(560), c.L(25));
}

// ---------------------------------------------------------------- the cached layer

// The parts of a screen that do not change while it is open (the veil, the panel, headings, key hints), drawn once
// per screen and window size; every redraw copies it and draws only what changes on top.
struct Layer {
    int w = 0, h = 0, key = -1;
    std::vector<uint32_t> px;
    std::vector<HitBox> hits;   // its places for the mouse (the panel, the keys line)
};
Layer g_layer;

void setup_graphics(Graphics& g) {
    g.SetCompositingMode(CompositingModeSourceOver);
    g.SetCompositingQuality(CompositingQualityHighSpeed);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighSpeed);
}

Ctx make_ctx(Graphics* g, int w, int h) {
    Ctx c{g, 1, 0, 0, w, h};
    const float sx = static_cast<float>(w) / 1920.0f, sy = static_cast<float>(h) / 1080.0f;
    c.s = sx < sy ? sx : sy;
    c.ox = (w - 1920.0f * c.s) / 2;
    c.oy = (h - 1080.0f * c.s) / 2;
    return c;
}

int layer_key(const View& v) {
    if (v.screen == S_CUSTOMIZE) return 100 + (v.in_level ? 1 : 0) + v.n * 2;
    if (v.screen == S_CHEATS) return 300 + v.cheat_n + (v.roads ? 32 : 0);
    if (v.screen == S_ROCK)   // (headings scroll with the selection; each panel its own title)
        return 500 + v.rock_n + (v.rock_back ? 100 : 0) + 1000 * v.rock_anchor + 1000000 * v.rock_panel;
    if (v.screen == S_HUB) return 900000000 + (v.in_level ? 1 : 0) + v.hub_n * 2;
    return v.screen;
}

void build_layer(const View& v, int w, int h) {
    g_layer.w = w;
    g_layer.h = h;
    g_layer.key = layer_key(v);
    g_layer.px.assign(static_cast<size_t>(w) * h, 0);
    g_layer.hits.clear();
    g_sink = &g_layer.hits;
    if (v.screen == S_START) veil_start(g_layer.px.data(), w, h);
    else if (v.screen == S_CUSTOMIZE) veil_radial(g_layer.px.data(), w, h, v.in_level ? 90 : 120, v.in_level ? 190 : 240);
    else if (v.screen == S_HUB) veil_radial(g_layer.px.data(), w, h, v.in_level ? 80 : 120, v.in_level ? 185 : 240);
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(g_layer.px.data()));
    Graphics g(&bmp);
    setup_graphics(g);
    const Ctx c = make_ctx(&g, w, h);
    if (v.screen == S_START) start_bg(c, v);
    else if (v.screen == S_CUSTOMIZE) customize_bg(c, v);
    else if (v.screen == S_CHEATS) cheats_bg(c, v);
    else if (v.screen == S_ROCK) rock_bg(c, v);
    else if (v.screen == S_HUB) hub_bg(c, v);
    g.Flush(FlushIntentionSync);
    g_sink = nullptr;
}

bool png_encoder(CLSID* id) {
    UINT n = 0, size = 0;
    if (GetImageEncodersSize(&n, &size) != Ok || size == 0) return false;
    auto* info = static_cast<ImageCodecInfo*>(malloc(size));
    if (!info) return false;
    bool found = false;
    if (GetImageEncoders(n, size, info) == Ok)
        for (UINT i = 0; i < n && !found; ++i)
            if (wcscmp(info[i].MimeType, L"image/png") == 0) {
                *id = info[i].Clsid;
                found = true;
            }
    free(info);
    return found;
}

}  // namespace

// The shaders' progress, at the bottom of every screen while copies are compiled or loaded: what, how far, how long.
void shader_strip(const Ctx& c, const View& v) {
    if (v.shader_state < 0) return;
    const bool ready = v.shader_state == 2;
    const wchar_t* what = ready ? L"Shaders ready"
                          : v.shader_state == 1 ? L"Warming up shaders"
                          : v.shader_state == 3 ? L"Loading shaders"
                                                : L"Compiling shaders";
    wchar_t right[64];
    if (ready) wcscpy_s(right, L"100%");
    else if (v.shader_eta <= 1) swprintf_s(right, L"%d%%  \u00B7  almost done", v.shader_pct);
    else if (v.shader_eta >= 60)
        swprintf_s(right, L"%d%%  \u00B7  about %d min %d s left", v.shader_pct, v.shader_eta / 60, v.shader_eta % 60);
    else swprintf_s(right, L"%d%%  \u00B7  about %d s left", v.shader_pct, v.shader_eta);
    const float x0 = c.X(660), x1 = c.X(1260), y = c.Y(1018);
    fill(c, RectF(x0 - c.L(18), y - c.L(10), x1 - x0 + c.L(36), c.L(58)), C(10, 8, 6, 170));
    Font f(g_body, c.L(18), FontStyleRegular, UnitPixel);
    text(c, what, f, ready ? kMossHi : kGoldHi, x0, y);
    text(c, right, f, kInk, x1, y, 2);
    const float by = y + c.L(32), bh = c.L(4);
    fill(c, RectF(x0, by, x1 - x0, bh), C(201, 163, 94, 45));
    const float fw = (x1 - x0) * (v.shader_pct < 0 ? 0 : v.shader_pct > 100 ? 100 : v.shader_pct) / 100.0f;
    if (fw > 0) fill(c, RectF(x0, by, fw, bh), ready ? kMoss : kGold);
}

bool render(const View& v, void* bits, int w, int h) {
    if (!startup() || w <= 0 || h <= 0) return false;
    if (v.screen == S_NONE) {
        memset(bits, 0, static_cast<size_t>(w) * h * 4);
        g_fg_hits.clear();
        g_layer.hits.clear();
        g_layer.key = -1;
        return true;
    }
    if (g_layer.w != w || g_layer.h != h || g_layer.key != layer_key(v)) build_layer(v, w, h);
    memcpy(bits, g_layer.px.data(), static_cast<size_t>(w) * h * 4);
    g_fg_hits.clear();
    g_sink = &g_fg_hits;
    {
        Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
        Graphics g(&bmp);
        setup_graphics(g);
        const Ctx c = make_ctx(&g, w, h);
        switch (v.screen) {
            case S_START: start_fg(c, v); break;
            case S_CUSTOMIZE: customize_fg(c, v); break;
            case S_CHEATS: cheats_fg(c, v); break;
            case S_ROCK: rock_fg(c, v); break;
            case S_HUB: hub_fg(c, v); break;
            default: break;
        }
        shader_strip(c, v);
        g.Flush(FlushIntentionSync);
    }
    g_sink = nullptr;
    return true;
}

Hit hit_at(float x, float y) {
    for (auto it = g_fg_hits.rbegin(); it != g_fg_hits.rend(); ++it)
        if (x >= it->x0 && x < it->x1 && y >= it->y0 && y < it->y1) return it->h;
    for (auto it = g_layer.hits.rbegin(); it != g_layer.hits.rend(); ++it)
        if (x >= it->x0 && x < it->x1 && y >= it->y0 && y < it->y1) return it->h;
    return Hit{};
}

bool hit_find(int what, int index, int part, float* x, float* y) {
    for (const auto* list : {&g_fg_hits, &g_layer.hits})
        for (auto it = list->rbegin(); it != list->rend(); ++it)
            if (it->h.what == what && it->h.index == index && it->h.part == part) {
                *x = (it->x0 + it->x1) / 2;
                *y = (it->y0 + it->y1) / 2;
                return true;
            }
    return false;
}

bool render_pointer(void* bits, int size) {
    if (!startup() || size <= 0) return false;
    memset(bits, 0, static_cast<size_t>(size) * size * 4);
    Bitmap bmp(size, size, size * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    const float k = size / 26.0f;
    const PointF arrow[7] = {PointF(1.5f * k, 1.5f * k),  PointF(1.5f * k, 19.0f * k), PointF(6.0f * k, 15.0f * k),
                             PointF(9.2f * k, 22.0f * k), PointF(12.2f * k, 20.8f * k), PointF(9.0f * k, 14.0f * k),
                             PointF(14.5f * k, 14.0f * k)};
    PointF shade[7];
    for (int i = 0; i < 7; ++i) shade[i] = PointF(arrow[i].X + 1.2f * k, arrow[i].Y + 1.6f * k);
    SolidBrush dark(Color(90, 0, 0, 0));
    g.FillPolygon(&dark, shade, 7);
    SolidBrush body(Color(255, 246, 248, 236));
    g.FillPolygon(&body, arrow, 7);
    Pen edge(Color(255, 30, 34, 24), 1.3f * k);
    edge.SetLineJoin(LineJoinRound);
    g.DrawPolygon(&edge, arrow, 7);
    g.Flush(FlushIntentionSync);
    return true;
}

bool save_png_over(const void* bits, int w, int h, const wchar_t* background, const wchar_t* path) {
    if (!startup()) return false;
    CLSID png;
    if (!png_encoder(&png)) return false;
    Bitmap out(w, h, PixelFormat32bppARGB);
    {
        Graphics g(&out);
        g.Clear(Color(255, 0, 0, 0));
        if (background) {
            Bitmap bg(background);
            if (bg.GetLastStatus() == Ok) g.DrawImage(&bg, 0, 0, w, h);
        }
        Bitmap ov(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(const_cast<void*>(bits)));
        g.DrawImage(&ov, 0, 0, w, h);
    }
    return out.Save(path, &png) == Ok;
}

}  // namespace ui
}  // namespace trmod
