// The dialogue overlay: what quest.cpp publishes (QuestUi), drawn with GDI+ into two layered windows over the game's
// client area, in the TRR menus' look (dark glass, gold hairlines, Palatino Linotype names, Segoe UI text):
//   * the bottom window: the letterbox's lower bar, the dialogue box (the speaker's name, the line typed out, then a
//     key hint), or, outside a talk, the prompt for something in reach ("E  Talk to Winston");
//   * the top window: the letterbox's upper bar and quest notes ("do = note ...": a few seconds, then gone);
//   * the fade window: black over the whole client area, as dark as a talk's `fade` has it (under the other two).
// Laid out on a 1920 x 1080 design scaled to the window (centred); the bars span the whole width. A window is drawn
// again only when its picture changes (a new line, a letter typed, a fade), and hidden when it shows nothing, when the
// game is not in front, or while a TRR menu, the map or the weapon wheel is open.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cmath>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <string>
#include <vector>

#include "common.h"
#include "quest.h"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace trmod {

namespace {

using namespace Gdiplus;

SRWLOCK g_lock = SRWLOCK_INIT;
QuestUi g_shared;

// ------------------------------------------------------------------------------------------------- drawing

constexpr float kBar = 92.0f;            // letterbox bar height (design)
constexpr float kBoxW = 1200.0f;
constexpr float kPadX = 58.0f;
constexpr float kTextSize = 29.0f, kLineH = 44.0f;
constexpr float kNameSize = 27.0f;

Color C(int r, int g, int b, int a = 255) {
    return Color(static_cast<BYTE>(a < 0 ? 0 : a > 255 ? 255 : a), static_cast<BYTE>(r), static_cast<BYTE>(g),
                 static_cast<BYTE>(b));
}
Color fade(const Color& c, float k) { return C(c.GetR(), c.GetG(), c.GetB(), static_cast<int>(c.GetA() * k + 0.5f)); }

const Color kGold = C(201, 163, 94), kGoldHi = C(236, 210, 154), kGoldDim = C(125, 103, 64);
const Color kInk = C(240, 233, 219), kMuted = C(170, 159, 140);

bool g_gdip = false, g_gdip_tried = false;
FontFamily* g_disp = nullptr;
FontFamily* g_body = nullptr;
FontFamily* g_lang_family = nullptr;
std::wstring g_lang_font;

FontFamily* pick_family(const wchar_t* const* names, int n) {
    for (int i = 0; i < n; ++i) {
        auto* f = new FontFamily(names[i]);
        if (f->IsAvailable()) return f;
        delete f;
    }
    return FontFamily::GenericSansSerif()->Clone();
}

bool gdip() {
    if (!g_gdip_tried) {
        g_gdip_tried = true;
        GdiplusStartupInput in;
        ULONG_PTR token = 0;
        g_gdip = GdiplusStartup(&token, &in, nullptr) == Ok;
        if (g_gdip) {
            static const wchar_t* const disp[] = {L"Palatino Linotype", L"Book Antiqua", L"Georgia", L"Times New Roman"};
            static const wchar_t* const body[] = {L"Segoe UI", L"Tahoma", L"Arial"};
            g_disp = pick_family(disp, 4);
            g_body = pick_family(body, 3);
        }
    }
    return g_gdip;
}

// The families for this text: a language file's font, if it names one that is there, for both.
void families(const wchar_t* font, FontFamily** name, FontFamily** text) {
    *name = g_disp;
    *text = g_body;
    if (!font || !*font) return;
    if (g_lang_font != font) {
        delete g_lang_family;
        g_lang_family = nullptr;
        g_lang_font = font;
        auto* f = new FontFamily(font);
        if (f->IsAvailable()) g_lang_family = f;
        else delete f;
    }
    if (g_lang_family) *name = *text = g_lang_family;
}

struct Ctx {
    Graphics* g;
    float s, ox, oy;     // design -> pixels: x * s + ox, y * s + oy
    float w, h;          // the buffer
    float X(float x) const { return ox + x * s; }
    float Y(float y) const { return oy + y * s; }
};

// How far each animation is in (0..1), worked out by the overlay thread from the clock.
struct Anim {
    float bars = 0, box = 0, prompt = 0, note = 0;
};

float ease(float t) { return t * t * (3 - 2 * t); }

void hline_gold(const Ctx& c, float x, float y, float w, float a) {
    LinearGradientBrush br(PointF(c.X(x), 0), PointF(c.X(x + w), 0), fade(kGold, 0), fade(kGold, 0));
    const Color cols[3] = {fade(kGold, 0), fade(kGoldHi, a), fade(kGold, 0)};
    const REAL pos[3] = {0.0f, 0.5f, 1.0f};
    br.SetInterpolationColors(cols, pos, 3);
    c.g->FillRectangle(&br, c.X(x), c.Y(y), w * c.s, 1.6f * c.s > 1 ? 1.6f * c.s : 1.0f);
}

void corners(const Ctx& c, float x, float y, float w, float h, float len, const Color& col) {
    Pen p(col, 1.6f * c.s);
    const float L = len;
    c.g->DrawLine(&p, c.X(x), c.Y(y), c.X(x + L), c.Y(y));
    c.g->DrawLine(&p, c.X(x), c.Y(y), c.X(x), c.Y(y + L));
    c.g->DrawLine(&p, c.X(x + w), c.Y(y), c.X(x + w - L), c.Y(y));
    c.g->DrawLine(&p, c.X(x + w), c.Y(y), c.X(x + w), c.Y(y + L));
    c.g->DrawLine(&p, c.X(x), c.Y(y + h), c.X(x + L), c.Y(y + h));
    c.g->DrawLine(&p, c.X(x), c.Y(y + h), c.X(x), c.Y(y + h - L));
    c.g->DrawLine(&p, c.X(x + w), c.Y(y + h), c.X(x + w - L), c.Y(y + h));
    c.g->DrawLine(&p, c.X(x + w), c.Y(y + h), c.X(x + w), c.Y(y + h - L));
}

void diamond(const Ctx& c, float cx, float cy, float r, const Color& col) {
    const PointF p[4] = {PointF(c.X(cx), c.Y(cy - r)), PointF(c.X(cx + r), c.Y(cy)), PointF(c.X(cx), c.Y(cy + r)),
                         PointF(c.X(cx - r), c.Y(cy))};
    SolidBrush b(col);
    c.g->FillPolygon(&b, p, 4);
}

// A soft dark shadow around a rectangle (design units).
void shadow(const Ctx& c, float x, float y, float w, float h, float a) {
    for (int i = 6; i >= 1; --i) {
        SolidBrush b(C(0, 0, 0, static_cast<int>(16 * a)));
        const float g = i * 5.0f;
        c.g->FillRectangle(&b, c.X(x - g), c.Y(y - g), (w + 2 * g) * c.s, (h + 2 * g) * c.s);
    }
}

float text_w(const Ctx& c, const Font& f, const wchar_t* s, int n) {
    if (n <= 0) return 0;
    RectF r;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces);
    c.g->MeasureString(s, n, &f, PointF(0, 0), &fmt, &r);
    return r.Width;
}

void text_at(const Ctx& c, const Font& f, const wchar_t* s, int n, float px, float py, const Color& col) {
    if (n <= 0) return;
    SolidBrush b(col);
    StringFormat fmt(StringFormat::GenericTypographic());
    c.g->DrawString(s, n, &f, PointF(px, py), &fmt, &b);
}

// A key cap with a letter, then a word: "[E] Next". Returns its width in pixels. right: x is its right end.
float keyhint(const Ctx& c, const FontFamily* fam, const wchar_t* key, const wchar_t* word, float x, float y, float size,
              float a, bool right) {
    Font fk(fam, size * 0.82f * c.s, FontStyleBold, UnitPixel);
    Font fw(fam, size * c.s, FontStyleRegular, UnitPixel);
    const float kw = text_w(c, fk, key, static_cast<int>(wcslen(key)));
    const float ww = text_w(c, fw, word, static_cast<int>(wcslen(word)));
    const float cap = std::fmax(kw + 14 * c.s, size * 1.25f * c.s), gap = 10 * c.s;
    const float total = cap + gap + ww;
    const float left = right ? c.X(x) - total : c.X(x);
    const float top = c.Y(y);
    const float ch = size * 1.25f * c.s;
    Pen p(fade(kGold, 0.9f * a), 1.4f * c.s);
    SolidBrush bg(C(20, 18, 15, static_cast<int>(200 * a)));
    c.g->FillRectangle(&bg, left, top, cap, ch);
    c.g->DrawRectangle(&p, left, top, cap, ch);
    text_at(c, fk, key, static_cast<int>(wcslen(key)), left + (cap - kw) / 2, top + (ch - fk.GetHeight(c.g)) / 2, fade(kGoldHi, a));
    text_at(c, fw, word, static_cast<int>(wcslen(word)), left + cap + gap, top + (ch - fw.GetHeight(c.g)) / 2, fade(kMuted, a));
    return total;
}

struct Span {
    int start, len;
};

// Word wrap at max_w pixels: lines as spans of `t` (the spaces where a line breaks belong to no line). "\n" breaks.
std::vector<Span> wrap(const Ctx& c, const Font& f, const wchar_t* t, float max_w) {
    std::vector<Span> out;
    const int n = static_cast<int>(wcslen(t));
    int ls = 0;   // line start
    while (ls <= n) {
        int le = ls;   // the line ends before le
        int i = ls;
        while (true) {
            int we = i;   // the next word's end
            while (we < n && t[we] != L' ' && t[we] != L'\n') ++we;
            if (text_w(c, f, t + ls, we - ls) > max_w && le > ls) break;   // the word goes to the next line
            if (text_w(c, f, t + ls, we - ls) > max_w) {   // one word wider than the line: break inside it
                int k = ls + 1;
                while (k < we && text_w(c, f, t + ls, k + 1 - ls) <= max_w) ++k;
                le = k;
                break;
            }
            le = we;
            if (we >= n || t[we] == L'\n') break;
            i = we + 1;
        }
        out.push_back(Span{ls, le - ls});
        if (le >= n) break;
        ls = (t[le] == L' ' || t[le] == L'\n') ? le + 1 : le;
        if (ls >= n && t[n - 1] != L'\n') break;
    }
    return out;
}

// The bottom bar of the letterbox (the whole width), the dialogue box or the prompt. win_y: the window's top in the
// client area (pixels), so the same design places both windows.
void draw_bottom(const Ctx& c, const QuestUi& u, const Anim& a, ULONGLONG now) {
    if (a.bars > 0) {
        const float hpx = kBar * c.s * ease(a.bars);
        SolidBrush b(C(0, 0, 0, 236));
        c.g->FillRectangle(&b, 0.0f, c.h - hpx, c.w, hpx + 1);
    }
    FontFamily *name_fam, *text_fam;
    families(u.font, &name_fam, &text_fam);
    if (a.box > 0 && u.text[0]) {
        const float k = ease(a.box);
        Font ft(text_fam, kTextSize * c.s, FontStyleRegular, UnitPixel);
        const float text_x = (1920.0f - kBoxW) / 2 + kPadX;
        const std::vector<Span> lines = wrap(c, ft, u.text, (kBoxW - 2 * kPadX) * c.s);
        const int nl = static_cast<int>(lines.size()) < 2 ? 2 : static_cast<int>(lines.size());
        const bool named = u.speaker[0] != 0;
        const float top_pad = named ? 70.0f : 40.0f;
        const float bh = top_pad + nl * kLineH + 46.0f;
        const float bx = (1920.0f - kBoxW) / 2, by = 1080.0f - 40.0f - bh + 16.0f * (1 - k);
        shadow(c, bx, by, kBoxW, bh, k);
        {
            LinearGradientBrush bg(PointF(0, c.Y(by)), PointF(0, c.Y(by + bh)), C(18, 16, 14, static_cast<int>(226 * k)),
                                   C(8, 8, 8, static_cast<int>(238 * k)));
            c.g->FillRectangle(&bg, c.X(bx), c.Y(by), kBoxW * c.s, bh * c.s);
        }
        Pen frame(fade(kGold, 0.22f * k), 1.0f);
        c.g->DrawRectangle(&frame, c.X(bx), c.Y(by), kBoxW * c.s, bh * c.s);
        hline_gold(c, bx, by, kBoxW, 0.85f * k);
        corners(c, bx, by, kBoxW, bh, 16, fade(kGold, 0.75f * k));
        if (named) {
            Font fn(name_fam, kNameSize * c.s, FontStyleBold, UnitPixel);
            diamond(c, text_x - 2, by + 39, 5, fade(kGold, k));
            text_at(c, fn, u.speaker, static_cast<int>(wcslen(u.speaker)), c.X(text_x + 14), c.Y(by + 22), fade(kGoldHi, k));
        }
        const int shown = quest_ui_shown(u, now);
        for (size_t i = 0; i < lines.size(); ++i) {
            const int vis = shown - lines[i].start;
            if (vis <= 0) break;
            text_at(c, ft, u.text + lines[i].start, vis < lines[i].len ? vis : lines[i].len, c.X(text_x),
                    c.Y(by + top_pad + i * kLineH), fade(kInk, k));
        }
        if (shown >= static_cast<int>(wcslen(u.text)) && now >= u.line_ms)
            keyhint(c, text_fam, L"E", u.more ? u.next : u.close, bx + kBoxW - kPadX + 10, by + bh - 44, 19, k, true);
    }
    if (a.prompt > 0 && u.prompt[0]) {
        const float k = ease(a.prompt);
        Font fp(text_fam, 25 * c.s, FontStyleRegular, UnitPixel);
        const float tw = text_w(c, fp, u.prompt, static_cast<int>(wcslen(u.prompt))) / c.s;
        const float w = 44 + 12 + tw + 40, x = (1920 - w) / 2, y = 1080 - 168 + 10 * (1 - k);
        SolidBrush bg(C(10, 9, 8, static_cast<int>(196 * k)));
        c.g->FillRectangle(&bg, c.X(x), c.Y(y), w * c.s, 52 * c.s);
        hline_gold(c, x, y, w, 0.7f * k);
        hline_gold(c, x, y + 52, w, 0.35f * k);
        keyhint(c, text_fam, L"E", u.prompt, x + 20, y + 10, 25, k, false);
    }
}

void draw_top(const Ctx& c, const QuestUi& u, const Anim& a) {
    if (a.bars > 0) {
        const float hpx = kBar * c.s * ease(a.bars);
        SolidBrush b(C(0, 0, 0, 236));
        c.g->FillRectangle(&b, 0.0f, 0.0f, c.w, hpx);
    }
    if (a.note > 0 && u.note[0]) {
        const float k = a.note;
        FontFamily *name_fam, *text_fam;
        families(u.font, &name_fam, &text_fam);
        Font fl(name_fam, 19 * c.s, FontStyleBold, UnitPixel);
        Font fn(text_fam, 27 * c.s, FontStyleRegular, UnitPixel);
        const wchar_t* label = u.quest;
        const float lw = text_w(c, fl, label, static_cast<int>(wcslen(label))) / c.s;
        const float nw = text_w(c, fn, u.note, static_cast<int>(wcslen(u.note))) / c.s;
        const float y = 120.0f + (a.bars > 0 ? 0 : -30.0f);
        const float w = std::fmax(nw, lw) + 120;
        shadow(c, (1920 - w) / 2, y - 6, w, 92, 0.6f * k);
        SolidBrush bg(C(10, 9, 8, static_cast<int>(170 * k)));
        c.g->FillRectangle(&bg, c.X((1920 - w) / 2), c.Y(y - 6), w * c.s, 92 * c.s);
        hline_gold(c, (1920 - w) / 2, y - 6, w, 0.8f * k);
        hline_gold(c, (1920 - w) / 2, y + 86, w, 0.4f * k);
        text_at(c, fl, label, static_cast<int>(wcslen(label)), c.X((1920 - lw) / 2), c.Y(y + 4), fade(kGold, k));
        text_at(c, fn, u.note, static_cast<int>(wcslen(u.note)), c.X((1920 - nw) / 2), c.Y(y + 36), fade(kInk, k));
    }
}

void setup(Graphics& g) {
    g.SetCompositingMode(CompositingModeSourceOver);
    g.SetCompositingQuality(CompositingQualityHighSpeed);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHighSpeed);
}

// Draws one window's part. cw, ch: the client area; win_y: where this window's buffer starts in it.
bool paint(void* bits, int w, int h, int cw, int ch, int win_y, bool bottom, const QuestUi& u, const Anim& a, ULONGLONG now) {
    if (!gdip()) return false;
    memset(bits, 0, static_cast<size_t>(w) * h * 4);
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
    Graphics g(&bmp);
    setup(g);
    Ctx c;
    c.g = &g;
    const float sx = cw / 1920.0f, sy = ch / 1080.0f;
    c.s = sx < sy ? sx : sy;
    c.ox = (cw - 1920.0f * c.s) / 2;
    c.oy = (ch - 1080.0f * c.s) / 2 - win_y;
    c.w = static_cast<float>(w);
    c.h = static_cast<float>(h);
    if (bottom) draw_bottom(c, u, a, now);
    else draw_top(c, u, a);
    g.Flush(FlushIntentionSync);
    return true;
}

float note_alpha(const QuestUi& u, ULONGLONG now) {
    if (!u.note[0] || !u.note_ms || now < u.note_ms) return 0;
    const double t = static_cast<double>(now - u.note_ms);
    if (t < 350) return static_cast<float>(t / 350);
    if (t < 4600) return 1;
    if (t < 5300) return static_cast<float>(1 - (t - 4600) / 700);
    return 0;
}

// ------------------------------------------------------------------------------------------------- the windows

struct Win {
    HWND wnd = nullptr;
    HDC mem = nullptr;
    HBITMAP bmp = nullptr;
    void* bits = nullptr;
    int w = 0, h = 0;
    bool visible = false;
    RECT rect = {};
    uint64_t key = 0;     // what the last picture showed
};
Win g_top, g_bottom;
HWND g_fade = nullptr;
bool g_fade_shown = false;
RECT g_fade_rect = {};
int g_fade_alpha = -1;
Anim g_anim;
ULONGLONG g_last = 0;
HWND g_game = nullptr;
ULONGLONG g_game_ms = 0;
bool g_logged = false;

bool surface(Win& W, int w, int h) {
    if (W.bmp && W.w == w && W.h == h) return true;
    if (!W.mem) W.mem = CreateCompatibleDC(nullptr);
    if (W.bmp) DeleteObject(W.bmp);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    W.bits = nullptr;
    W.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &W.bits, nullptr, 0);
    if (!W.bmp || !W.bits) {
        W.bmp = nullptr;
        W.w = W.h = 0;
        return false;
    }
    SelectObject(W.mem, W.bmp);
    W.w = w;
    W.h = h;
    W.key = 0;
    return true;
}

void hide(Win& W) {
    if (!W.visible) return;
    ShowWindow(W.wnd, SW_HIDE);
    W.visible = false;
    W.key = 0;
}

void show(Win& W, const RECT& r, bool bottom, const QuestUi& u, uint64_t key, ULONGLONG now, int cw, int ch) {
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0 || !surface(W, w, h)) return;
    const bool moved = !EqualRect(&r, &W.rect);
    if (!moved && W.visible && key == W.key) return;
    W.rect = r;
    W.key = key;
    if (!paint(W.bits, w, h, cw, ch, bottom ? ch - h : 0, bottom, u, g_anim, now)) return;
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    POINT pos{r.left, r.top};
    SIZE sz{w, h};
    POINT src{0, 0};
    HDC scr = GetDC(nullptr);
    UpdateLayeredWindow(W.wnd, scr, &pos, &sz, W.mem, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(nullptr, scr);
    if (!W.visible) {
        SetWindowPos(W.wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        W.visible = true;
    }
}

float step(float v, bool up, double dt, double ms) {
    v += static_cast<float>((up ? dt : -dt) / ms);
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }

void tick() {
    QuestUi u;
    quest_ui_read(&u);
    const ULONGLONG now = GetTickCount64();
    const double dt = g_last ? static_cast<double>(now - g_last) : 0.0;
    g_last = now;
    g_anim.bars = step(g_anim.bars, u.scene, dt, 420);
    g_anim.box = step(g_anim.box, u.box && now + 150 >= u.line_ms, dt, 200);   // after the camera has come in
    g_anim.prompt = step(g_anim.prompt, u.prompt[0] && !u.box && !u.scene, dt, 180);
    g_anim.note = note_alpha(u, now);
    if (!g_game || now - g_game_ms > 1000) {
        g_game = game_window();
        g_game_ms = now;
    }
    const bool can = g_game && game_focused() && game_in_level() && !capture_mode() && !menu_is_open() && !map_is_open() &&
                     !wheel_is_open();
    RECT cr{};
    POINT o{0, 0};
    if (can && GetClientRect(g_game, &cr) && ClientToScreen(g_game, &o) && cr.right > 0 && cr.bottom > 0) {
        const int cw = cr.right, ch = cr.bottom;
        const float s = std::fmin(cw / 1920.0f, ch / 1080.0f);
        const int oy = static_cast<int>((ch - 1080.0f * s) / 2);
        const int bottom_h = static_cast<int>(oy + 400 * s), top_h = static_cast<int>(oy + 240 * s);
        const int shown = quest_ui_shown(u, now);
        // what the pictures show: redrawn when any of it changes
        uint64_t kb = mix(mix(mix(mix(u.serial, static_cast<uint64_t>(g_anim.bars * 1000)),
                                  static_cast<uint64_t>(g_anim.box * 1000)), static_cast<uint64_t>(g_anim.prompt * 1000)),
                          static_cast<uint64_t>(shown) + (now >= u.line_ms ? 7777 : 0));
        uint64_t kt = mix(mix(u.serial, static_cast<uint64_t>(g_anim.bars * 1000)), static_cast<uint64_t>(g_anim.note * 1000));
        const bool want_bottom = g_anim.bars > 0 || (g_anim.box > 0 && u.text[0]) || (g_anim.prompt > 0 && u.prompt[0]);
        const bool want_top = g_anim.bars > 0 || g_anim.note > 0;
        if (want_bottom) show(g_bottom, RECT{o.x, o.y + ch - bottom_h, o.x + cw, o.y + ch}, true, u, kb | 1, now, cw, ch);
        else hide(g_bottom);
        if (want_top) show(g_top, RECT{o.x, o.y, o.x + cw, o.y + top_h}, false, u, kt | 1, now, cw, ch);
        else hide(g_top);
        if (!g_logged && (want_bottom || want_top)) {
            g_logged = true;
            log("quest: overlay shown over a %dx%d client area", cw, ch);
        }
    } else {
        hide(g_bottom);
        hide(g_top);
    }
    // the fade: black over the client area, under the dialogue windows
    const float fa = quest_ui_fade(u, now);
    if (can && fa > 0.002f && cr.right > 0 && cr.bottom > 0) {
        const RECT r{o.x, o.y, o.x + cr.right, o.y + cr.bottom};
        const int alpha = static_cast<int>(fa * 255.0f + 0.5f);
        if (alpha != g_fade_alpha) {
            SetLayeredWindowAttributes(g_fade, 0, static_cast<BYTE>(alpha > 255 ? 255 : alpha), LWA_ALPHA);
            g_fade_alpha = alpha;
        }
        if (!g_fade_shown || !EqualRect(&r, &g_fade_rect)) {
            SetWindowPos(g_fade, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
            g_fade_rect = r;
            g_fade_shown = true;
            for (Win* w : {&g_bottom, &g_top})   // the dialogue stays on top of the black
                if (w->visible) SetWindowPos(w->wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    } else if (g_fade_shown) {
        ShowWindow(g_fade, SW_HIDE);
        g_fade_shown = false;
    }
}

LRESULT CALLBACK fade_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_ERASEBKGND: {
            RECT r;
            GetClientRect(h, &r);
            FillRect(reinterpret_cast<HDC>(w), &r, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            FillRect(dc, &ps.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER: tick(); return 0;
        case WM_PAINT: ValidateRect(h, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI ui_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrrQuest";
    if (!RegisterClassW(&wc)) {
        log("quest: RegisterClass failed (%lu)", GetLastError());
        return 1;
    }
    const DWORD ex = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    g_top.wnd = CreateWindowExW(ex, L"TrrQuest", L"TRR dialogue", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    g_bottom.wnd = CreateWindowExW(ex, L"TrrQuest", L"TRR dialogue", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    WNDCLASSW fc{};
    fc.lpfnWndProc = fade_proc;
    fc.hInstance = hi;
    fc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    fc.lpszClassName = L"TrrQuestFade";
    RegisterClassW(&fc);
    g_fade = CreateWindowExW(ex, L"TrrQuestFade", L"TRR fade", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (g_fade) SetLayeredWindowAttributes(g_fade, 0, 0, LWA_ALPHA);
    if (!g_top.wnd || !g_bottom.wnd || !g_fade) {
        log("quest: overlay windows failed (%lu)", GetLastError());
        return 1;
    }
    SetTimer(g_bottom.wnd, 1, 15, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

}  // namespace

void quest_ui_publish(const QuestUi& u) {
    AcquireSRWLockExclusive(&g_lock);
    g_shared = u;
    ReleaseSRWLockExclusive(&g_lock);
}

void quest_ui_read(QuestUi* u) {
    AcquireSRWLockShared(&g_lock);
    *u = g_shared;
    ReleaseSRWLockShared(&g_lock);
}

float quest_ui_fade(const QuestUi& u, ULONGLONG now) {
    if (u.fade_len <= 0 || now >= u.fade_ms + static_cast<ULONGLONG>(u.fade_len)) return u.fade_to;
    if (now <= u.fade_ms) return u.fade_from;
    const float t = static_cast<float>(now - u.fade_ms) / static_cast<float>(u.fade_len);
    return u.fade_from + (u.fade_to - u.fade_from) * t;
}

// The typewriter: a character a step, a little pause after a full stop or a comma.
int quest_ui_shown(const QuestUi& u, ULONGLONG now) {
    const int n = static_cast<int>(wcslen(u.text));
    if (u.complete || u.cps <= 0) return n;
    if (now < u.line_ms) return 0;
    double budget = static_cast<double>(now - u.line_ms) * u.cps / 1000.0;
    for (int i = 0; i < n; ++i) {
        const wchar_t ch = u.text[i];
        double cost = 1.0;
        if (i + 1 < n && (u.text[i + 1] == L' ' || u.text[i + 1] == L'\n')) {
            if (ch == L'.' || ch == L'!' || ch == L'?') cost = 7.0;
            else if (ch == L',' || ch == L';' || ch == L':' || ch == 0x2014) cost = 3.5;
        }
        if (budget < cost) return i;
        budget -= cost;
    }
    return n;
}

void quest_ui_start() {
    static bool started = false;
    if (started) return;
    started = true;
    HANDLE t = CreateThread(nullptr, 0, ui_thread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

bool quest_ui_render_test(const QuestUi& u, ULONGLONG now, void* bits, int w, int h) {
    Anim a;
    a.bars = u.scene ? 1.0f : 0.0f;
    a.box = u.box ? 1.0f : 0.0f;
    a.prompt = u.prompt[0] && !u.box && !u.scene ? 1.0f : 0.0f;
    a.note = note_alpha(u, now);
    g_anim = a;
    std::vector<uint32_t> part(static_cast<size_t>(w) * h);
    if (!paint(bits, w, h, w, h, 0, true, u, a, now)) return false;
    if (!paint(part.data(), w, h, w, h, 0, false, u, a, now)) return false;
    uint32_t* out = static_cast<uint32_t*>(bits);
    for (size_t i = 0; i < part.size(); ++i) {   // the top part over the bottom one (premultiplied "over")
        const uint32_t s = part[i];
        const uint32_t sa = s >> 24;
        if (!sa) continue;
        const uint32_t d = out[i];
        uint32_t r = 0;
        for (int sh = 0; sh < 32; sh += 8) {
            const uint32_t sc = (s >> sh) & 0xFF, dc = (d >> sh) & 0xFF;
            r |= ((sc + dc * (255 - sa) / 255) & 0xFF) << sh;
        }
        out[i] = r;
    }
    return true;
}

}  // namespace trmod
