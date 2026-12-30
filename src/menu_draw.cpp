// The TRR menus' look, drawn with GDI+ (anti-aliased text, gradients, per-pixel alpha) into a buffer the overlay window
// shows with UpdateLayeredWindow. Laid out on a 1920 x 1080 design (scaled to the game window, centred), in the game
// title screen's colours on the start screen (dark glass, gold hairlines, Palatino Linotype); in play one page for all of
// them, in the mod's own look (look.h). What they say comes in English and is looked up in menu_words.h.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "common.h"
#include "keys.h"
#include "look.h"
#include "menu_ui.h"
#include "menu_words.h"

#pragma comment(lib, "gdiplus.lib")

namespace trmod {
namespace ui {
namespace {

using namespace Gdiplus;

bool g_started = false, g_ok = false;
FontFamily* g_disp = nullptr;        // of the screen being drawn
FontFamily* g_body = nullptr;
bool g_korean = false;

FontFamily* pick_family(const wchar_t* const* names, int n) {
    for (int i = 0; i < n; ++i) {
        auto* f = new FontFamily(names[i]);
        if (f->IsAvailable()) return f;
        delete f;
    }
    return FontFamily::GenericSansSerif()->Clone();
}

FontFamily* g_of[2][2] = {};
bool startup() {
    if (!g_started) {
        g_started = true;
        GdiplusStartupInput in;
        ULONG_PTR token = 0;
        g_ok = GdiplusStartup(&token, &in, nullptr) == Ok;
        if (g_ok) {
            static const wchar_t* const disp[] = {L"Palatino Linotype", L"Book Antiqua", L"Georgia", L"Times New Roman"};
            static const wchar_t* const body[] = {L"Segoe UI", L"Tahoma", L"Arial"};
            static const wchar_t* const hangul[] = {L"Malgun Gothic", L"Gulim", L"Segoe UI"};
            g_of[0][0] = pick_family(disp, 4);
            g_of[0][1] = pick_family(body, 3);
            g_of[1][0] = g_of[1][1] = pick_family(hangul, 3);
        }
    }
    g_korean = quest_in_korean();
    g_disp = g_of[g_korean][0];
    g_body = g_of[g_korean][1];
    return g_ok;
}

Color C(int r, int g, int b, int a = 255) { return Color(static_cast<BYTE>(a), static_cast<BYTE>(r), static_cast<BYTE>(g), static_cast<BYTE>(b)); }
Color with_alpha(const Color& c, int a) { return C(c.GetR(), c.GetG(), c.GetB(), a); }

const Color kGold = C(201, 163, 94), kGoldHi = C(236, 210, 154), kGoldDim = C(125, 103, 64);
const Color kInk = C(239, 230, 214), kMuted = C(163, 152, 134), kFaint = C(111, 103, 91);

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
    s = menu_word(s, g_korean);
    RectF r;
    c.g->MeasureString(s, -1, &f, PointF(0, 0), fmt(), &r);
    return r.Width;
}

// align: 0 left, 1 centre, 2 right of x. y is the top of the line.
float text(const Ctx& c, const wchar_t* s, const Font& f, const Color& col, float x, float y, int align = 0) {
    s = menu_word(s, g_korean);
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
    s = menu_word(s, g_korean);
    if (g_korean) gap *= .15f;                    // syllables stand apart by themselves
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
    s = menu_word(s, g_korean);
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

void diamond(const Ctx& c, float cx, float cy, float r, const Color& col) {
    const PointF pts[4] = {PointF(cx, cy - r), PointF(cx + r, cy), PointF(cx, cy + r), PointF(cx - r, cy)};
    SolidBrush b(col);
    c.g->FillPolygon(&b, pts, 4);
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

// ---------------------------------------------------------------- the pages in play
//
// The TRR menu, Features, the panels and Cheats are one page: a plate at the left in the mod's one look (look.h), its rows,
// what the chosen one is, and its keys. The game stands beside it, so that every change is seen as it is made. A list
// longer than the page moves with the chosen row.

using look::Page;

struct Row {
    std::wstring name, group, value;
    int kind = 3;                 // as RockRow
    bool on = false, off = false, changed = false, dim = false;
    float frac = 0;
    int what = HIT_NONE, index = 0;
};
struct Sheet {
    std::wstring title, under, about;
    std::vector<Row> rows;
    int at = 0, anchor = 0;       // the chosen row; the one that is kept in view
    int about_lines = 3;          // (no description of the table is longer)
    uint32_t accent = look::Gold;
    struct Act { const wchar_t* key; const wchar_t* word; int id; };
    std::vector<Act> keys;
};

constexpr float kX = 54, kTop = 32, kWide = 880, kIn = 34, kRowsTop = kTop + 112;
constexpr float kFoot = 1048;     // no page goes lower

const wchar_t* W(const wchar_t* s) { return menu_word(s, g_korean); }

Sheet sheet_of(const View& v) {
    Sheet s;
    const wchar_t* const saved = W(L"saved when you close");
    const auto act = [&](const wchar_t* key, const wchar_t* word, int id = KEY_NONE) { s.keys.push_back({key, W(word), id}); };
    if (v.screen == S_HUB) {
        s.title = L"TRR";
        const wchar_t* const number = v.version ? wcschr(v.version, L'v') : nullptr;       // "TRR  v3.0.0"
        s.under = number ? number : L"";
        s.about_lines = 2;
        s.at = s.anchor = v.hub_sel;
        for (int i = 0; i < v.hub_n && i < kMaxHub; ++i) {
            const HubRow& h = v.hub[i];
            if (h.hidden) continue;
            if (i == v.hub_sel) s.at = s.anchor = int(s.rows.size());
            Row r;
            r.name = W(h.name);
            r.value = h.enabled ? W(h.status) : L"";
            r.off = !h.enabled;
            r.what = HIT_HUB;
            r.index = i;
            if (h.gap) r.group = L" ";
            s.rows.push_back(r);
            if (i == v.hub_sel) s.about = W(h.desc);
        }
        act(L"{updown}", L"Choose");
        if (v.hub_sel < 0 || v.hub_sel >= v.hub_n || v.hub[v.hub_sel].enabled) act(L"{enter}", L"Open");
        act(L"{back}", L"Close", KEY_ESC);
    } else if (v.screen == S_CUSTOMIZE) {
        s.title = W(L"Features");
        s.under = saved;
        s.about_lines = 5;
        s.at = s.anchor = v.sel + 1;
        Row m;
        m.name = L"TRR";
        m.kind = 0; m.on = v.master; m.changed = v.master_changed; m.what = HIT_MASTER; m.index = -1;
        s.rows.push_back(m);
        const wchar_t* group = nullptr;
        for (int i = 0; i < v.n; ++i) {
            const Feature& f = v.f[i];
            Row r;
            r.name = W(f.name);
            if (!group || wcscmp(group, f.group)) r.group = W(group = f.group);
            r.kind = 0; r.on = f.on; r.changed = f.changed; r.dim = !(v.master || f.independent); r.what = HIT_FEATURE; r.index = i;
            s.rows.push_back(r);
        }
        if (v.sel < 0) s.about = W(v.master ? L"TRR is on: the features switched on below are used. Switch it off to play Classic, the "
                                              L"original game with nothing added; your choices below are kept for when you switch it on again."
                                            : L"Classic: the original game, with nothing added. Switch TRR on to use the features switched on below.");
        else if (v.sel < v.n) {
            const Feature& f = v.f[v.sel];
            s.about = W(f.desc);
            for (int k = 0; k < 2; ++k) if (f.meta_key[k]) s.about += std::wstring(L"\n") + W(f.meta_key[k]) + L":  " + W(f.meta_val[k]);
        }
        act(L"{updown}", L"Choose"); act(L"{enter}", L"Switch"); act(L"{reset}", L"Recommended", KEY_R); act(L"{back}", L"Done", KEY_ESC);
    } else if (v.screen == S_CHEATS) {
        s.title = W(v.cheat_page == 2 ? L"Driving checkpoints" : v.cheat_page == 1 ? L"Places in Kingsmere" : L"Cheats");
        s.under = W(v.cheat_page == 2 ? L"Keep your ride. On foot, start in a Wendover." : v.cheat_page == 1 ? L"On foot. The gates behind you open as well." : L"never saved");
        s.about_lines = 0;
        s.accent = look::Red;
        s.at = s.anchor = v.cheat_sel;
        bool parted = v.cheat_page == 1;
        for (int i = 0; i < v.cheat_n; ++i) {
            const Cheat& h = v.c[i];
            Row r;
            r.name = W(h.name);
            r.kind = h.action ? 6 : 0;
            r.on = h.on;
            r.value = h.action ? W(h.button ? h.button : L"GIVE") : L"";
            if (h.group) r.group = W(h.group);
            else if (h.action && !parted && i) { r.group = L" "; parted = true; }
            r.what = HIT_CHEAT;
            r.index = i;
            s.rows.push_back(r);
        }
        act(L"{updown}", L"Choose"); act(L"{enter}", v.cheat_page == 2 ? L"Drive" : v.cheat_page == 1 ? L"Go" : L"Do it"); act(L"{back}", L"Back", KEY_ESC); act(L"{menu}", L"Close", KEY_CHEATS);
    } else {
        static const wchar_t* const name[] = {L"Graphics", L"World", L"Weather and time", L"AI companion", L"Kingsmere", L"Films"};
        s.title = W(name[v.rock_panel >= 0 && v.rock_panel < 6 ? v.rock_panel : 0]);
        s.under = saved;
        s.at = v.rock_sel;
        s.anchor = v.rock_anchor;
        s.about = W(v.rock_desc);
        for (int i = 0; i < v.rock_n; ++i) {
            const RockRow& k = v.rock[i];
            Row r;
            r.name = W(k.name);
            if (k.group) r.group = W(k.group);
            r.kind = k.kind; r.on = k.on; r.frac = k.frac; r.dim = k.dim;
            r.value = k.kind == 5 ? k.value : W(k.value);
            r.what = HIT_ROCK;
            r.index = i;
            s.rows.push_back(r);
        }
        const int kind = v.rock_sel >= 0 && v.rock_sel < v.rock_n ? v.rock[v.rock_sel].kind : 0;      // what the chosen row does
        act(L"{updown}", L"Choose");
        if (kind < 3) act(L"{leftright}", L"Change");
        if (kind != 4) act(L"{enter}", kind == 6 ? L"Do it" : kind == 3 ? L"Open" : L"Switch");
        act(L"{back}", v.rock_back || v.rock_panel ? L"Back" : L"Done", KEY_ESC);
    }
    return s;
}

void switch_look(const Page& p, float right, float cy, bool on, bool dim, uint32_t accent) {
    const float w = 56, h = 28, x = right - w, y = cy - h / 2, a = dim ? .45f : 1.f;
    if (on) {
        look::box(p, x, y, w, h, accent, .92f * a, h / 2);
        look::box(p, x + w - h + 4, y + 4, h - 8, h - 8, look::Ground, a, (h - 8) / 2);
    } else {
        look::box(p, x, y, w, h, 0x05090C, .6f * a, h / 2);
        look::frame(p, x + 1, y + 1, w - 2, h - 2, look::Soft, .7f * a, h / 2 - 1, 2);
        look::box(p, x + 5, y + 5, h - 10, h - 10, look::Soft, .85f * a, (h - 10) / 2);
    }
}

void draw_sheet(const Ctx& c, const View& v) {
    const Sheet s = sheet_of(v);
    const Page p = look::page(*c.g, c.w, c.h, 0, g_korean);
    const auto hit = [&](float x0, float y0, float x1, float y1, int what, int index, int part = PART_ROW, float b0 = 0, float b1 = 0) {
        add_hit(p.X(x0), p.Y(y0), p.X(x1), p.Y(y1), what, index, part, b0, b1);
    };
    // ---- where each row stands: closer together when that brings all of them on the page, else the list moves
    const int n = int(s.rows.size());
    const float x0 = kX + kIn, x1 = kX + kWide - kIn;
    const float about = s.about_lines ? 20 + 33 * float(s.about_lines) : 0, most = kFoot - 58 - about - 12;
    float kRow = 42, kGroup = 42, y = 0;
    std::vector<float> top(size_t(n) + 1, 0.f);
    const auto lay = [&] {
        y = kRowsTop;
        for (int i = 0; i < n; ++i) {
            if (!s.rows[size_t(i)].group.empty()) y += s.rows[size_t(i)].group == L" " ? 14 : i ? kGroup + 6 : kGroup;
            top[size_t(i)] = y;
            y += kRow;
        }
    };
    lay();
    if (y > most) {
        kGroup = 34;
        kRow = 35.6f;
        lay();
        if (y > most + .5f) { kRow = 40; kGroup = 40; lay(); }
    }
    const bool longer = y > most + .5f && n > 1;
    const float end = longer ? most : y;
    const int anchor = (std::max)(0, (std::min)(n - 1, s.anchor));
    float gone = longer ? (y - end) * float(anchor) / float(n - 1) : 0;
    // The name of the group one is in stays at the top when its own line has gone: else nobody knows whose rows these are.
    const auto named = [&](int i) { const std::wstring& g = s.rows[size_t(i)].group; return !g.empty() && g != L" "; };
    float roof = kRowsTop;
    int over = -1;
    if (longer && named(0)) {
        gone = (std::max)(0.f, (std::min)(gone, top[size_t(anchor)] - kRowsTop - kGroup));      // and never over the chosen row
        if (gone > .5f) roof += kGroup;
        int f = 0;
        while (f < n - 1 && top[size_t(f)] - gone < roof - .5f) ++f;
        if (roof > kRowsTop && !(named(f) && top[size_t(f)] - gone - kGroup >= kRowsTop - .5f)) for (over = f; over > 0 && !named(over);) --over;
    }
    const float foot = end + 12 + about + 28;
    look::plate(p, kX, kTop, kWide, foot + 30 - kTop, 236, true);
    hit(kX, kTop, kX + kWide, foot + 30, HIT_PANEL, -1);
    const float t = look::line(p, s.title, x0, kTop + 44, 40, s.accent, 1, look::Strong);
    if (v.screen != S_HUB) look::right(p, L"TRR", x1, kTop + 44, look::Small, look::Faint, 1, look::Strong);
    (void)t;
    look::fitted(p, s.under, x0, kTop + 84, x1 - x0, look::Small, look::Soft);
    // ---- the rows
    const float right = x1 - 12, edge = 560;                       // where a bar begins
    for (int i = 0; i < n; ++i) {
        const Row& r = s.rows[size_t(i)];
        const float at = top[size_t(i)] - gone, cy = at + kRow / 2;
        if (i == over) look::line(p, r.group, x0, kRowsTop + kGroup / 2 + 3, look::Small, s.accent, 1, look::Strong);
        if (at < roof - .5f || at + kRow > end + .5f) continue;
        if (!r.group.empty() && r.group != L" " && at - kGroup >= kRowsTop - .5f) look::line(p, r.group, x0, at - kGroup / 2 + 3, look::Small, s.accent, 1, look::Strong);
        if (r.group == L" " && i) look::box(p, x0, at - 8, x1 - x0, 1.5f, look::Paper, .16f);
        const bool sel = i == s.at;
        if (sel) {
            look::box(p, x0 - 14, at, x1 - x0 + 28, kRow, s.accent, .17f, 6);
            look::box(p, x0 - 14, at + 7, 4, kRow - 14, s.accent, 1, 2);
        }
        hit(x0 - 14, at, x1 + 14, at + kRow, r.what, r.index);
        const uint32_t ink = r.off ? look::Faint : sel ? look::Gold : r.dim && r.kind == 0 ? look::Soft : look::Paper;
        const uint32_t val = r.off || r.dim ? look::Faint : sel ? look::Gold : look::Soft;
        const float vw = r.kind == 5 ? 420 : (std::min)(430.f, look::width(p, r.value, look::Small));
        const float room = r.kind == 0 ? 80.f : r.kind == 2 ? right - edge + 24 : r.kind == 5 ? 440.f : vw + (r.kind == 1 ? 76.f : r.kind == 6 ? 60.f : 50.f);
        const float nw = look::fitted(p, r.name, x0, cy, right - x0 - room, 27, ink);
        if (r.changed) look::box(p, x0 + nw + 12, cy - 4, 8, 8, look::Mint, 1, 4);
        switch (r.kind) {
            case 0: switch_look(p, right, cy, r.on, r.dim, s.accent); break;
            case 1:
                look::right(p, L"\u203A", right, cy, look::Body, sel ? look::Gold : look::Faint);
                look::fitted(p, r.value, right - 28 - vw, cy, vw + 1, look::Small, val);
                look::right(p, L"\u2039", right - 28 - vw - 18, cy, look::Body, sel ? look::Gold : look::Faint);
                hit(right - 28 - vw - 44, at, right - 28 - vw / 2, at + kRow, r.what, r.index, PART_LESS);
                hit(right - 28 - vw / 2, at, x1 + 14, at + kRow, r.what, r.index, PART_MORE);
                break;
            case 2: {
                const float bw = 190, f = (std::max)(0.f, (std::min)(1.f, r.frac));
                look::box(p, edge, cy - 2, bw, 4, look::Paper, .26f, 2);
                look::box(p, edge, cy - 2, bw * f, 4, sel ? look::Gold : look::Soft, 1, 2);
                look::box(p, edge + bw * f - (sel ? 9 : 7), cy - (sel ? 9 : 7), sel ? 18.f : 14.f, sel ? 18.f : 14.f, sel ? look::Gold : look::Soft, 1, 9);
                look::fitted(p, r.value, edge + bw + 18, cy, right - edge - bw - 18, look::Small, val, 1, look::Text, 1);
                hit(edge - 12, at, edge + bw + 12, at + kRow, r.what, r.index, PART_BAR, p.X(edge), p.X(edge + bw));
                break;
            }
            case 4: look::right(p, r.value, right, cy, look::Small, val); break;
            case 5: {                                                     // what is set, or what is being typed, its end in view
                const bool typing = v.edit_row == r.index && v.screen == S_ROCK;
                const float fx = right - 420, fw = 432;
                look::box(p, fx, at + 3, fw, kRow - 6, 0x05090C, typing ? .8f : .45f, 6);
                if (typing || sel) look::frame(p, fx, at + 3, fw, kRow - 6, look::Gold, typing ? 1.f : .5f, 6, 1.5f);
                std::wstring text = typing ? v.edit_text : r.value;
                const std::wstring all = text;
                while (text.size() > 1 && look::width(p, text, look::Small) > fw - 34) text.erase(0, text[0] == L'\u2026' ? 2 : 1).insert(0, L"\u2026");
                if (typing && v.edit_all && !all.empty()) look::box(p, fx + 10, cy - 15, look::width(p, text, look::Small) + 6, 30, look::Gold, .35f, 3);
                const float tw = look::line(p, text, fx + 13, cy, look::Small, typing ? look::Paper : val);
                if (typing && v.edit_caret) look::box(p, fx + 14 + tw, cy - 14, 2, 28, look::Gold, 1);
                break;
            }
            case 6: {
                const float bx = right - vw - 36;
                look::box(p, bx, at + 4, vw + 48, kRow - 8, s.accent, sel ? .45f : .18f, 6);
                look::line(p, r.value, bx + 24, cy, look::Small, sel ? look::Paper : look::Soft);
                break;
            }
            default:
                look::right(p, L"\u203A", right, cy, look::Body, sel ? look::Gold : look::Faint);
                look::right(p, r.value, right - 28, cy, look::Small, val);
                break;
        }
    }
    if (longer) {                                                  // how far down the list one is
        const float h = end - kRowsTop, part = (std::max)(50.f, h * h / (y - kRowsTop)), at = kRowsTop + (h - part) * gone / (y - end);
        look::box(p, kX + kWide - 12, kRowsTop, 4, h, look::Paper, .12f, 2);
        look::box(p, kX + kWide - 12, at, 4, part, look::Soft, .8f, 2);
    }
    // ---- about the chosen row, and the keys
    if (s.about_lines) {
        look::box(p, x0, end + 12, x1 - x0, 1.5f, look::Paper, .16f);
        float line = end + 12 + 22;
        for (const auto& r : look::wrap(p, s.about, look::Small, x1 - x0, s.about_lines)) { look::line(p, r, x0, line, look::Small, look::Soft); line += 33; }
    }
    float x = x0;
    for (const auto& k : s.keys) {
        const std::wstring text = std::wstring(k.key) + L" " + k.word;
        const float w = look::width(p, text, look::Small);
        if (!keys::cap(k.key + 1, int(wcslen(k.key)) - 2).there) continue;
        look::line(p, text, x, foot, look::Small, look::Soft);
        if (k.id != KEY_NONE) hit(x - 8, foot - 22, x + w + 8, foot + 22, HIT_KEY, k.id);
        x += w + 30;
    }
}

// ---------------------------------------------------------------- the cached layer

// What does not change while a screen is open, drawn once per screen and window size; every redraw copies it.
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

// The veil behind: the start screen's with its headings; a darker title screen behind a page; nothing in play.
int layer_key(const View& v) {
    if (v.screen == S_START) return 1 + (g_korean ? 4 : 0);
    return !v.in_level && (v.screen == S_CUSTOMIZE || v.screen == S_HUB) ? 2 : 3;
}

void build_layer(const View& v, int w, int h) {
    g_layer.w = w;
    g_layer.h = h;
    g_layer.key = layer_key(v);
    g_layer.px.assign(static_cast<size_t>(w) * h, 0);
    g_layer.hits.clear();
    if (g_layer.key == 2) veil_radial(g_layer.px.data(), w, h, 90, 200);
    if (v.screen != S_START) return;
    veil_start(g_layer.px.data(), w, h);
    g_sink = &g_layer.hits;
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(g_layer.px.data()));
    Graphics g(&bmp);
    setup_graphics(g);
    start_bg(make_ctx(&g, w, h), v);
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
                          : v.shader_state == 4 ? L"Preparing Kingsmere"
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
    text(c, what, f, ready ? kGoldHi : kGold, x0, y);
    text(c, right, f, kInk, x1, y, 2);
    const float by = y + c.L(32), bh = c.L(4);
    fill(c, RectF(x0, by, x1 - x0, bh), C(201, 163, 94, 45));
    const float fw = (x1 - x0) * (v.shader_pct < 0 ? 0 : v.shader_pct > 100 ? 100 : v.shader_pct) / 100.0f;
    if (fw > 0) fill(c, RectF(x0, by, fw, bh), ready ? kGoldHi : kGold);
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
        if (v.screen == S_START) start_fg(c, v);
        else draw_sheet(c, v);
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
