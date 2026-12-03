// Effects overlay for the super weapons: a click-through, per-pixel-alpha window over the game's client area, drawn in
// software into a 32-bit premultiplied DIB and shown with UpdateLayeredWindow. Runs on menu.cpp's overlay thread
// (fx_overlay_tick every 15 ms); only visible while there is something to draw and the game has focus.
// What it draws (positions from superweapon_state, projected with the view of the last drawn frame from
// last_view(), the game's FOV (RVA_FOV_TAN) and the window's aspect ratio):
//   * plasma ball: green glow with a white core and a fading trail; on impact a green flash, an expanding sphere and
//     tracers from her to each enemy it destroyed;
//   * mini-nuke: a small orange glow with a smoke trail; on impact a white flash fading to an orange tint, a growing
//     fireball, a rising mushroom cloud and a ground shock wave ring;
//   * the weapon panel (bottom right): which weapon the shotgun fires and its ammo;
//   * hit flashes (hitfx.cpp): where a shot hit an enemy a white-hot flash bursts with spikes, a ring and sparks,
//     and the whole enemy lights up for a moment (a glow over each of its mesh spheres); a kill is bigger and
//     orange, a headshot red with blood mist, droplets and "HEADSHOT" over the head.
// The game's own depth is not available: a projectile hidden by a wall is skipped (superweapon.cpp tests it), the
// blasts draw on top of everything.
#include <cmath>
#include <cstdio>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

HWND g_fx = nullptr;
HDC g_mem = nullptr;
HBITMAP g_dib = nullptr;
HGDIOBJ g_old = nullptr;
uint32_t* g_px = nullptr;
int g_w = 0, g_h = 0;
bool g_shown = false;
HFONT g_font = nullptr;
int g_font_h = 0;
HFONT g_big = nullptr;
int g_big_h = 0;
FxState g_st;
FxImpact g_imp[12];
int g_nimp = 0;

constexpr double kPi = 3.14159265358979323846;

LRESULT CALLBACK fx_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, m, w, l);
}

HWND g_game = nullptr;
ULONGLONG g_game_ms = 0;

HWND find_game() {
    struct Ctx { DWORD pid; HWND best; long long area; } c{GetCurrentProcessId(), nullptr, 0};
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        auto* x = reinterpret_cast<Ctx*>(lp);
        if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid != x->pid) return TRUE;
        RECT r;
        GetClientRect(h, &r);
        const long long a = static_cast<long long>(r.right) * r.bottom;
        if (a > x->area) { x->area = a; x->best = h; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&c));
    return c.best;
}

HWND game_window() {   // looked up again once a second
    const ULONGLONG now = GetTickCount64();
    if (!g_game || !IsWindow(g_game) || now - g_game_ms > 1000) { g_game = find_game(); g_game_ms = now; }
    return g_game;
}

bool ensure_dib(int w, int h) {
    if (g_px && w == g_w && h == g_h) return true;
    if (g_dib) { SelectObject(g_mem, g_old); DeleteObject(g_dib); g_dib = nullptr; g_px = nullptr; }
    if (!g_mem) g_mem = CreateCompatibleDC(nullptr);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    g_dib = CreateDIBSection(g_mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!g_dib) return false;
    g_old = SelectObject(g_mem, g_dib);
    g_px = static_cast<uint32_t*>(bits);
    g_w = w;
    g_h = h;
    return true;
}

// ---- premultiplied "over" blending: dst = src + dst * (1 - a); src colour already multiplied by a (all 0..255)
inline void over_i(uint32_t& d, int r, int g, int b, int a) {
    const int k = 255 - a;
    int nb = b + (static_cast<int>(d & 0xFF) * k + 127) / 255;
    int ng = g + (static_cast<int>((d >> 8) & 0xFF) * k + 127) / 255;
    int nr = r + (static_cast<int>((d >> 16) & 0xFF) * k + 127) / 255;
    int na = a + (static_cast<int>(d >> 24) * k + 127) / 255;
    nb = nb > 255 ? 255 : nb; ng = ng > 255 ? 255 : ng; nr = nr > 255 ? 255 : nr; na = na > 255 ? 255 : na;
    d = static_cast<uint32_t>(nb) | (static_cast<uint32_t>(ng) << 8) | (static_cast<uint32_t>(nr) << 16) |
        (static_cast<uint32_t>(na) << 24);
}

inline void over(int x, int y, double r, double g, double b, double a) {
    if (x < 0 || y < 0 || x >= g_w || y >= g_h || a <= 0.002) return;
    if (a > 1.0) a = 1.0;
    const int ai = static_cast<int>(a * 255.0 + 0.5);
    over_i(g_px[static_cast<size_t>(y) * g_w + x], static_cast<int>(r * ai), static_cast<int>(g * ai),
           static_cast<int>(b * ai), ai);
}

// Soft round glow: alpha a at the centre falling off as (1 - d/r)^p (table on (d/r)^2, no sqrt/pow per pixel).
void glow(double cx, double cy, double rad, double r, double g, double b, double a, double p = 2.0) {
    if (rad < 0.6) rad = 0.6;
    if (a > 1.0) a = 1.0;
    const int x0 = static_cast<int>(cx - rad) - 1, x1 = static_cast<int>(cx + rad) + 1;
    const int y0 = static_cast<int>(cy - rad) - 1, y1 = static_cast<int>(cy + rad) + 1;
    if (x1 < 0 || y1 < 0 || x0 >= g_w || y0 >= g_h || a <= 0.002) return;
    int tab[257];   // alpha 0..255 * 256 by (d/r)^2 in 1/256 steps
    for (int i = 0; i <= 256; ++i) tab[i] = static_cast<int>(a * 255.0 * std::pow(1.0 - std::sqrt(i / 256.0), p) * 256.0);
    const double inv2 = 256.0 / (rad * rad);
    const int R = static_cast<int>(r * 256.0), G = static_cast<int>(g * 256.0), B = static_cast<int>(b * 256.0);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < g_h; ++y) {
        const double dy = y + 0.5 - cy;
        const double dy2 = dy * dy * inv2;
        if (dy2 >= 256.0) continue;
        uint32_t* row = g_px + static_cast<size_t>(y) * g_w;
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < g_w; ++x) {
            const double dx = x + 0.5 - cx;
            const double t2 = dx * dx * inv2 + dy2;
            if (t2 >= 256.0) continue;
            const int ai = tab[static_cast<int>(t2)] >> 8;
            if (ai <= 0) continue;
            over_i(row[x], (R * ai) >> 8, (G * ai) >> 8, (B * ai) >> 8, ai);
        }
    }
}

void tint(double r, double g, double b, double a) {   // the whole window
    if (a <= 0.003) return;
    if (a > 1.0) a = 1.0;
    const int ai = static_cast<int>(a * 255.0 + 0.5);
    const int ri = static_cast<int>(r * ai), gi = static_cast<int>(g * ai), bi = static_cast<int>(b * ai);
    const size_t n = static_cast<size_t>(g_w) * g_h;
    for (size_t i = 0; i < n; ++i) over_i(g_px[i], ri, gi, bi, ai);
}

void glow_cb(double sx, double sy, double rad, double r, double g, double b, double a) { glow(sx, sy, rad, r, g, b, a, 2.0); }

void line_glow(double x0, double y0, double x1, double y1, double rad, double r, double g, double b, double a) {
    const double len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    const int steps = static_cast<int>(len / (rad * 0.7 + 0.5)) + 1;
    for (int i = 0; i <= steps && i < 600; ++i) {
        const double t = static_cast<double>(i) / steps;
        glow(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, rad, r, g, b, a, 1.5);
    }
}

// ---- projection
struct View { double eye[3], F[3], R[3], U[3], tan_w, tan_h; };

bool make_view(View& v) {
    double at[3];
    if (!last_view(v.eye, at)) return false;
    double f[3] = {at[0] - v.eye[0], at[1] - v.eye[1], at[2] - v.eye[2]};
    const double fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl < 1.0) return false;
    for (int i = 0; i < 3; ++i) v.F[i] = f[i] / fl;
    const double h = std::sqrt(v.F[0] * v.F[0] + v.F[2] * v.F[2]);
    if (h < 1e-4) return false;
    v.R[0] = v.F[2] / h; v.R[1] = 0.0; v.R[2] = -v.F[0] / h;   // horizontal right (TR yaw grows to the right)
    // up on screen = world up (-y) minus its part along F
    const double wu[3] = {0.0, -1.0, 0.0};
    const double k = wu[1] * v.F[1];
    double u[3] = {wu[0] - v.F[0] * k, wu[1] - v.F[1] * k, wu[2] - v.F[2] * k};
    const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    for (int i = 0; i < 3; ++i) v.U[i] = u[i] / ul;
    double t = *reinterpret_cast<const float*>(g_base + tr1::RVA_FOV_TAN);
    if (!(t > 0.3 && t < 1.5)) t = 0.629;
    v.tan_h = t;
    v.tan_w = t * static_cast<double>(g_w) / (g_h > 0 ? g_h : 1);
    return true;
}

// World point -> window pixel; depth along the view. False when behind the camera.
bool project(const View& v, const double p[3], double& sx, double& sy, double& depth) {
    const double d[3] = {p[0] - v.eye[0], p[1] - v.eye[1], p[2] - v.eye[2]};
    depth = d[0] * v.F[0] + d[1] * v.F[1] + d[2] * v.F[2];
    if (depth < 20.0) return false;
    const double x = (d[0] * v.R[0] + d[1] * v.R[1] + d[2] * v.R[2]) / depth / v.tan_w;
    const double y = (d[0] * v.U[0] + d[1] * v.U[1] + d[2] * v.U[2]) / depth / v.tan_h;
    sx = (0.5 + 0.5 * x) * g_w;
    sy = (0.5 - 0.5 * y) * g_h;
    return true;
}
double px_radius(const View& v, double world_r, double depth) { return world_r / depth / v.tan_h * g_h * 0.5; }

// ---- drawing
void draw_proj(const View& v, const FxProj& p) {
    if (!p.visible) return;
    double t = static_cast<double>(GetTickCount64() - p.tick_ms) / 33.3;   // between game ticks
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
    const double pos[3] = {p.cur[0] + (p.cur[0] - p.prev[0]) * t, p.cur[1] + (p.cur[1] - p.prev[1]) * t,
                           p.cur[2] + (p.cur[2] - p.prev[2]) * t};
    double sx, sy, dep;
    for (int k = p.ntrail - 1; k >= 0; --k) {   // trail
        if (!project(v, p.trail[k], sx, sy, dep)) continue;
        const double fade = 1.0 - static_cast<double>(k + 1) / (p.ntrail + 1);
        if (p.kind == 1) glow(sx, sy, px_radius(v, 220.0 * fade + 60.0, dep), 0.3, 1.0, 0.35, 0.5 * fade);
        else glow(sx, sy, px_radius(v, 90.0 + 25.0 * k, dep), 0.55, 0.55, 0.55, 0.35 * fade, 1.2);   // smoke
    }
    if (!project(v, pos, sx, sy, dep)) return;
    if (p.kind == 1) {   // plasma ball
        const double pulse = 1.0 + 0.12 * std::sin(GetTickCount64() * 0.03);
        glow(sx, sy, px_radius(v, 900.0 * pulse, dep), 0.2, 1.0, 0.3, 0.6, 2.2);
        glow(sx, sy, px_radius(v, 330.0, dep), 0.6, 1.0, 0.6, 0.95, 1.4);
        glow(sx, sy, px_radius(v, 130.0, dep), 1.0, 1.0, 1.0, 1.0, 1.0);
    } else {             // mini-nuke
        glow(sx, sy, px_radius(v, 220.0, dep), 1.0, 0.55, 0.15, 0.7, 2.0);
        glow(sx, sy, px_radius(v, 60.0, dep), 1.0, 0.95, 0.7, 1.0, 1.0);
    }
}

void draw_blast(const View& v, const FxBlast& b, bool have_view) {
    const double t = static_cast<double>(GetTickCount64() - b.t0) / 1000.0;
    double sx, sy, dep;
    if (b.kind == 1) {   // plasma burst
        tint(0.25, 1.0, 0.35, 0.5 * std::exp(-t / 0.14));
        if (!have_view) return;
        if (project(v, b.p, sx, sy, dep)) {
            const double grow = t < 0.35 ? t / 0.35 : 1.0;
            const double fade = t < 0.35 ? 1.0 : std::exp(-(t - 0.35) / 0.25);
            glow(sx, sy, px_radius(v, 4800.0 * grow, dep), 0.25, 1.0, 0.35, 0.6 * fade, 1.5);
            glow(sx, sy, px_radius(v, 1700.0 * grow, dep), 0.8, 1.0, 0.8, 0.9 * fade, 1.2);
            for (int k = 0; k < 64; ++k) {   // the burst's edge on the ground
                const double ang = k * 2.0 * kPi / 64.0, R = 3072.0 * grow;
                const double q[3] = {b.p[0] + std::sin(ang) * R, b.p[1], b.p[2] + std::cos(ang) * R};
                double qx, qy, qd;
                if (project(v, q, qx, qy, qd)) glow(qx, qy, px_radius(v, 220.0, qd), 0.4, 1.0, 0.45, 0.7 * fade, 1.5);
            }
        }
        if (t < 0.6) {   // tracers
            double fx, fy, fd;
            const double a = 0.9 * (1.0 - t / 0.6);
            for (int k = 0; k < b.ntracer; ++k) {
                if (!project(v, b.tracer[k], sx, sy, dep)) continue;
                if (project(v, b.from, fx, fy, fd)) line_glow(fx, fy, sx, sy, 4.0 + g_h / 300.0, 0.3, 1.0, 0.4, a);
                glow(sx, sy, px_radius(v, 900.0, dep), 0.4, 1.0, 0.4, a, 1.5);
            }
        }
        return;
    }
    // nuke: white flash -> orange tint
    if (t < 0.12) tint(1.0, 1.0, 1.0, 1.0);
    else if (t < 1.6) tint(1.0, 0.95 - 0.35 * (t - 0.12) / 1.48, 0.85 - 0.6 * (t - 0.12) / 1.48, 0.95 * std::exp(-(t - 0.12) / 0.45) + 0.2);
    else tint(1.0, 0.55, 0.2, 0.2 * (1.0 - (t - 1.6) / 5.4));
    if (!have_view) return;
    const double fade = t < 3.0 ? 1.0 : 1.0 - (t - 3.0) / 4.0;
    // ground shock wave: a horizontal ring
    if (t < 2.2) {
        const double R = 32000.0 * t / 2.2;
        const double a = 0.75 * (1.0 - t / 2.2);
        for (int k = 0; k < 96; ++k) {
            const double ang = k * 2.0 * kPi / 96.0;
            const double q[3] = {b.p[0] + std::sin(ang) * R, b.p[1], b.p[2] + std::cos(ang) * R};
            if (project(v, q, sx, sy, dep)) glow(sx, sy, px_radius(v, 600.0 + R * 0.03, dep), 1.0, 0.9, 0.75, a, 1.5);
        }
    }
    // mushroom: stem rising, then the cap
    const double rise = t < 3.5 ? t / 3.5 : 1.0;
    const double top = 18000.0 * rise;
    for (int k = 0; k < 12; ++k) {
        const double h = top * k / 12.0;
        const double q[3] = {b.p[0], b.p[1] - h, b.p[2]};
        if (!project(v, q, sx, sy, dep)) continue;
        const double heat = 1.0 - static_cast<double>(k) / 12.0 * 0.6;
        glow(sx, sy, px_radius(v, 2400.0 + 1400.0 * rise, dep), 1.0, 0.45 * heat + 0.2, 0.12, 0.6 * fade, 1.3);
    }
    const double cap[3] = {b.p[0], b.p[1] - top, b.p[2]};
    if (project(v, cap, sx, sy, dep)) {
        glow(sx, sy, px_radius(v, 10000.0 * (0.3 + 0.7 * rise), dep), 1.0, 0.45, 0.12, 0.8 * fade, 1.4);
        glow(sx, sy, px_radius(v, 5200.0 * (0.3 + 0.7 * rise), dep), 1.0, 0.85, 0.5, 0.75 * fade, 1.2);
    }
    // fireball at the ground
    if (project(v, b.p, sx, sy, dep)) {
        const double R = 9000.0 * (1.0 - std::exp(-t / 0.45));
        glow(sx, sy, px_radius(v, R, dep), 1.0, 0.6, 0.2, 0.85 * fade, 1.4);
        glow(sx, sy, px_radius(v, R * 0.5, dep), 1.0, 0.95, 0.75, 0.9 * fade, 1.1);
    }
}

void draw_hud(const FxState& s) {
    static const wchar_t* const kNames[3] = {L"SHOTGUN", L"PLASMA CANNON", L"NUKE LAUNCHER"};
    const int fh = g_h / 30 > 12 ? g_h / 30 : 12;
    if (!g_font || g_font_h != fh) {
        if (g_font) DeleteObject(g_font);
        g_font = CreateFontW(-fh, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_font_h = fh;
    }
    wchar_t line1[64], line2[64];
    swprintf_s(line1, L"%s", kNames[s.sel < 0 || s.sel > 2 ? 0 : s.sel]);
    if (s.sel == 0) swprintf_s(line2, L"[B] plasma / nuke");
    else swprintf_s(line2, L"ammo %d   [B] switch", s.ammo);
    const int bw = fh * 11, bh = fh * 3, x0 = g_w - bw - fh, y0 = g_h - bh - fh * 3;
    // panel
    const double pr = s.sel == 1 ? 0.1 : (s.sel == 2 ? 0.35 : 0.2), pg = s.sel == 1 ? 0.3 : (s.sel == 2 ? 0.15 : 0.2), pb = 0.05;
    for (int y = y0; y < y0 + bh; ++y) for (int x = x0; x < x0 + bw; ++x) over(x, y, pr, pg, pb, 0.6);
    // text with GDI (it clears alpha on the pixels it writes; those get made opaque below)
    HGDIOBJ of = SelectObject(g_mem, g_font);
    SetBkMode(g_mem, TRANSPARENT);
    SetTextColor(g_mem, s.sel == 1 ? RGB(140, 255, 150) : (s.sel == 2 ? RGB(255, 190, 90) : RGB(235, 235, 235)));
    TextOutW(g_mem, x0 + fh / 2, y0 + fh / 4, line1, static_cast<int>(wcslen(line1)));
    SetTextColor(g_mem, RGB(220, 220, 220));
    TextOutW(g_mem, x0 + fh / 2, y0 + fh * 3 / 2, line2, static_cast<int>(wcslen(line2)));
    SelectObject(g_mem, of);
    GdiFlush();
    for (int y = y0; y < y0 + bh && y < g_h; ++y)
        for (int x = x0 < 0 ? 0 : x0; x < x0 + bw && x < g_w; ++x) {
            uint32_t& d = g_px[static_cast<size_t>(y) * g_w + x];
            if ((d >> 24) == 0 && (d & 0xFFFFFF) != 0) d |= 0xFF000000u;   // a text pixel
        }
}

// ---- hit flashes (hitfx.cpp impacts)
double frand(unsigned& s) {   // 0..1
    s = s * 1664525u + 1013904223u;
    return ((s >> 8) & 0xFFFF) / 65535.0;
}

void draw_impact(const View& v, const FxImpact& im, ULONGLONG now) {
    const double t = static_cast<double>(now - im.t0);   // ms
    double sx, sy, dep;
    if (!project(v, im.p, sx, sy, dep)) return;
    const bool kill = im.kind == 2 || im.kind == 4, head = im.kind >= 3;
    double R = px_radius(v, im.r * (head ? 2.4 : kill ? 2.4 : 1.7), dep);
    const double rmin = g_h * (kill || head ? 0.034 : 0.026);   // far away it still pops
    if (R < rmin) R = rmin;
    if (R > 170.0) R = 170.0;
    unsigned s = im.seed;
    // the enemy lights up: a soft glow over each of its spheres, fading in ~0.12 s
    const double body_ms = kill ? 160.0 : 110.0;
    if (t < body_ms) {
        const double a = std::pow(1.0 - t / body_ms, 1.4) * (kill ? 0.8 : 0.6);
        for (int i = 0; i < im.nsph; ++i) {
            const double c[3] = {im.sph[i][0], im.sph[i][1], im.sph[i][2]};
            double bx, by, bd;
            if (!project(v, c, bx, by, bd)) continue;
            double br = px_radius(v, im.sph[i][3], bd) * 1.25;
            if (br > 260.0) br = 260.0;
            if (head) glow(bx, by, br, 1.0, 0.55, 0.45, a, 1.4);
            else glow(bx, by, br, 1.0, 0.95, 0.82, a, 1.4);
        }
    }
    // core flash: white-hot, growing, with a warm halo
    if (t < 110.0) {
        const double k = t / 110.0;
        const double a = std::pow(1.0 - k, 1.2);
        glow(sx, sy, R * 2.6 * (0.6 + 0.6 * k), 1.0, head ? 0.45 : 0.72, head ? 0.3 : 0.3, a * 0.65, 1.2);
        glow(sx, sy, R * (0.8 + 0.9 * k), 1.0, 1.0, head ? 0.85 : 0.92, a, 1.7);
    }
    // spikes
    if (t < 150.0) {
        const int n = kill ? 10 : 8;
        const double grow = t < 45.0 ? 0.35 + 0.65 * t / 45.0 : 1.0;
        const double a = 1.0 - t / 150.0;
        const double base = frand(s) * 2.0 * kPi;
        for (int i = 0; i < n; ++i) {
            const double ang = base + i * 2.0 * kPi / n + (frand(s) - 0.5) * 0.5;
            const double len = R * (1.6 + 1.5 * frand(s)) * grow;
            const double w = R * 0.09 > 2.0 ? R * 0.09 : 2.0;
            line_glow(sx, sy, sx + std::cos(ang) * len, sy + std::sin(ang) * len, w, 1.0, head ? 0.6 : 0.92,
                      head ? 0.45 : 0.62, a * 0.85);
        }
    }
    // ring
    const double ring_ms = kill ? 300.0 : 230.0;
    if (t < ring_ms) {
        const double k = t / ring_ms;
        const double rr = R * (0.6 + (kill ? 2.8 : 2.1) * std::pow(k, 0.6));
        const double a = (1.0 - k) * (kill ? 0.7 : 0.55);
        const double w = R * 0.09 > 2.0 ? R * 0.09 : 2.0;
        const int n = 22;
        for (int i = 0; i < n; ++i) {
            const double ang = i * 2.0 * kPi / n;
            glow(sx + std::cos(ang) * rr, sy + std::sin(ang) * rr, w, 1.0, head ? 0.35 : 0.82, head ? 0.25 : 0.5, a, 1.5);
        }
    }
    // sparks (and for a headshot, blood droplets) flying out under gravity
    const double spark_ms = 380.0;
    if (t < spark_ms) {
        const int n = head ? 16 : kill ? 14 : 10;
        const double ts = t / 1000.0;
        const double g = R * 22.0;
        for (int i = 0; i < n; ++i) {
            const double ang = frand(s) * 2.0 * kPi;
            const double sp = R * (4.0 + 6.0 * frand(s));
            const double life = spark_ms * (0.55 + 0.45 * frand(s));
            if (t >= life) continue;
            const double x = sx + std::cos(ang) * sp * ts;
            const double y = sy + std::sin(ang) * sp * ts - R * 2.0 * ts + 0.5 * g * ts * ts;
            const double a = 1.0 - t / life;
            const double sz = 1.6 + R * 0.035;
            if (head && (i & 1)) glow(x, y, sz * 1.5, 0.75, 0.03, 0.02, a * 0.95, 1.2);
            else glow(x, y, sz, 1.0, 0.85, 0.45, a, 1.3);
        }
    }
    // headshot: a puff of blood mist
    if (head && t < 600.0) {
        const double k = t / 600.0;
        for (int i = 0; i < 7; ++i) {
            const double ang = frand(s) * 2.0 * kPi;
            const double d = R * (0.4 + 1.1 * frand(s)) * std::sqrt(k);
            glow(sx + std::cos(ang) * d, sy + std::sin(ang) * d - R * 0.5 * k, R * (0.5 + 1.3 * k), 0.5, 0.02, 0.02,
                 0.55 * std::pow(1.0 - k, 1.5), 1.2);
        }
    }
}

// "HEADSHOT" over the head for 0.9 s (GDI text, made opaque afterwards like the panel's).
void draw_headshot_text(const View& v, const FxImpact& im, ULONGLONG now) {
    const ULONGLONG t = now - im.t0;
    if (t > 900) return;
    double sx, sy, dep;
    if (!project(v, im.p, sx, sy, dep)) return;
    const int fh = g_h / 17 > 16 ? g_h / 17 : 16;
    if (!g_big || g_big_h != fh) {
        if (g_big) DeleteObject(g_big);
        g_big = CreateFontW(-fh, 0, 0, 0, FW_HEAVY, TRUE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_big_h = fh;
    }
    const wchar_t* text = im.kind == 4 ? L"HEADSHOT!" : L"HEADSHOT";
    HGDIOBJ of = SelectObject(g_mem, g_big);
    SIZE ext{};
    GetTextExtentPoint32W(g_mem, text, static_cast<int>(wcslen(text)), &ext);
    double rise = static_cast<double>(t) / 900.0;
    int x = static_cast<int>(sx) - ext.cx / 2;
    int y = static_cast<int>(sy - px_radius(v, im.r, dep) * 2.5 - fh * (0.8 + 0.6 * rise)) - ext.cy;
    if (x < 4) x = 4;
    if (x + ext.cx > g_w - 4) x = g_w - 4 - ext.cx;
    if (y < 4) y = 4;
    SetBkMode(g_mem, TRANSPARENT);
    SetTextColor(g_mem, RGB(50, 0, 0));   // outline (not black: a zero colour would not be recognised as text)
    const int o = fh / 14 > 1 ? fh / 14 : 1;
    for (int dy = -o; dy <= o; dy += o)
        for (int dx = -o; dx <= o; dx += o)
            if (dx || dy) TextOutW(g_mem, x + dx, y + dy, text, static_cast<int>(wcslen(text)));
    SetTextColor(g_mem, t < 90 ? RGB(255, 255, 255) : RGB(255, 48, 36));
    TextOutW(g_mem, x, y, text, static_cast<int>(wcslen(text)));
    SelectObject(g_mem, of);
    GdiFlush();
    for (int yy = y - o; yy < y + ext.cy + o && yy < g_h; ++yy) {
        if (yy < 0) continue;
        for (int xx = x - o < 0 ? 0 : x - o; xx < x + ext.cx + o && xx < g_w; ++xx) {
            uint32_t& d = g_px[static_cast<size_t>(yy) * g_w + xx];
            if ((d >> 24) == 0 && (d & 0xFFFFFF) != 0) d |= 0xFF000000u;
        }
    }
}

}  // namespace

void fx_overlay_init(HINSTANCE hi) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = fx_proc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrModFx";
    RegisterClassW(&wc);
    g_fx = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                           L"TrModFx", L"TrModFx", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, hi, nullptr);
    if (!g_fx) log("fxdraw: window failed (%lu)", GetLastError());
}

void fx_overlay_tick() {
    if (!g_fx) return;
    __try {
        const bool sw = superweapon_state(&g_st);
        if (!sw) g_st = FxState{};
        g_nimp = hitfx_impacts(g_imp, 12);
        bool want = (sw || g_nimp > 0) && game_focused() && !menu_is_open();
        HWND game = want ? game_window() : nullptr;
        RECT cr{};
        POINT o{0, 0};
        if (game) {
            GetClientRect(game, &cr);
            ClientToScreen(game, &o);
        }
        if (!game || cr.right < 16 || cr.bottom < 16 || !ensure_dib(cr.right, cr.bottom)) want = false;
        if (!want) {
            if (g_shown) { ShowWindow(g_fx, SW_HIDE); g_shown = false; }
            return;
        }
        memset(g_px, 0, static_cast<size_t>(g_w) * g_h * 4);
        View v;
        const bool have_view = make_view(v);
        for (int i = 0; i < g_st.nblast; ++i) draw_blast(v, g_st.blast[i], have_view);
        if (have_view) wmodel_draw(g_px, g_w, g_h, v.eye, v.F, v.R, v.U, v.tan_w, v.tan_h, g_st, glow_cb);
        if (have_view) for (int i = 0; i < g_st.nproj; ++i) draw_proj(v, g_st.proj[i]);
        if (have_view && g_nimp > 0) {
            const ULONGLONG now = GetTickCount64();
            for (int i = 0; i < g_nimp; ++i) draw_impact(v, g_imp[i], now);
            for (int i = 0; i < g_nimp; ++i) if (g_imp[i].kind >= 3) draw_headshot_text(v, g_imp[i], now);
        }
        if (g_st.hud) draw_hud(g_st);
        HDC screen = GetDC(nullptr);
        SIZE sz{g_w, g_h};
        POINT src{0, 0};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(g_fx, screen, &o, &sz, g_mem, &src, 0, &bf, ULW_ALPHA);
        ReleaseDC(nullptr, screen);
        if (!g_shown) {
            SetWindowPos(g_fx, HWND_TOPMOST, o.x, o.y, g_w, g_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            g_shown = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("fxdraw: exception while drawing; effects off");
        g_fx = nullptr;
    }
}

}  // namespace trmod
