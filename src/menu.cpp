// Toggle menu: a click-through, always-on-top, non-activating overlay window placed over the
// game window, plus keyboard handling. Runs on its own thread so it works even while the game
// is paused. While the menu is open the game thread zeroes Lara's movement input (see
// menu_suppress_game_input) so the arrow keys navigate the menu instead of moving her.
//
// Keys (game window focused): <menu key> open/close, Up/Down select, Enter/Space/Left/Right toggle.
//
// The same thread draws the aim-mode crosshair: a second click-through window, colour-keyed so only the crosshair
// shows, kept at the centre of the game window while aim_crosshair_wanted() ([aimmode] crosshair, crosshair_size).
#include <cwchar>

#include "common.h"
#include "game_tr1.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace trmod {
namespace {

constexpr wchar_t kClass[] = L"TrModOverlay";

Mod* g_items[24];
int g_n = 0;
int g_sel = 0;
volatile bool g_open = false;

UINT g_menu_vk = VK_HOME;
wchar_t g_key_name[32] = L"Home";
bool g_beep = true;

bool g_prev[256];
HFONT g_font = nullptr;
int g_font_h = 0;
bool g_shown = false;
uint32_t g_last_sig = 0;

// crosshair
constexpr COLORREF kCrossKey = RGB(255, 0, 255);   // transparent colour of the crosshair window
HWND g_cross = nullptr;
volatile bool g_cross_cfg = true;   // [aimmode] crosshair; the weapon wheel's Crosshair button switches it
int g_cross_size = 24;     // pixels at a 1080-pixel-high game window
bool g_cross_shown = false;
RECT g_cross_rect = {};
int g_cross_px = 25;       // size of the cross itself; the window is bigger to leave room for the hit marker
int g_marker_drawn = 0;    // hit marker in the last paint (0 none, 1 hit, 2 kill)
HWND g_game_cache = nullptr;
ULONGLONG g_game_cache_ms = 0;
volatile double g_aspect = 16.0 / 9.0;   // width / height of the game window's client area (game_aspect())

bool edge(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool e = down && !g_prev[vk & 0xFF];
    g_prev[vk & 0xFF] = down;
    return e;
}

void toggle(Mod* m) {
    m->on = !m->on;
    log("mod '%s' %s", m->name, m->on ? "ON" : "OFF");
    if (m->on_toggle) m->on_toggle(m->on);
    if (g_beep) beep_async(m->on ? 1100 : 700);
}

struct FindCtx { DWORD pid; HWND best; long long best_area; };

BOOL CALLBACK enum_cb(HWND h, LPARAM lp) {
    auto* c = reinterpret_cast<FindCtx*>(lp);
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;  // also skips our overlay
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid) return TRUE;
    RECT r;
    GetClientRect(h, &r);
    long long area = static_cast<long long>(r.right - r.left) * (r.bottom - r.top);
    if (area > c->best_area) { c->best = h; c->best_area = area; }
    return TRUE;
}

HWND find_game_window() {
    FindCtx c{GetCurrentProcessId(), nullptr, 0};
    EnumWindows(enum_cb, reinterpret_cast<LPARAM>(&c));
    return c.best;
}

HWND game_window_cached() {
    const ULONGLONG now = GetTickCount64();
    if (!g_game_cache || !IsWindow(g_game_cache) || now - g_game_cache_ms > 1000) {
        g_game_cache = find_game_window();
        g_game_cache_ms = now;
    }
    return g_game_cache;
}

void fill(HDC dc, int x0, int y0, int x1, int y1, HBRUSH b) {
    RECT r{x0, y0, x1, y1};
    FillRect(dc, &r, b);
}

// Hit marker (hitfx): four short diagonal strokes around the cross, told apart by colour only (no ring: a ring
// with the strokes through it read as a "not allowed" sign). A hit: pale grey. A kill: white and longer. A shot
// on the head (aim exactly right): a strong amber, longer and thicker. [hitfx] marker_hit / marker_kill /
// marker_head set the colours (RRGGBB). Every stroke has a dark outline, so it reads on any background.
COLORREF g_col_hit = RGB(200, 200, 200), g_col_kill = RGB(255, 255, 255), g_col_head = RGB(255, 190, 0);

COLORREF parse_color(const wchar_t* s, COLORREF def) {
    while (*s == L' ' || *s == L'#') ++s;
    wchar_t* end = nullptr;
    const unsigned long v = wcstoul(s, &end, 16);
    if (end != s + 6 || (*end != 0 && *end != L' ')) return def;
    return RGB((v >> 16) & 255, (v >> 8) & 255, v & 255);
}

void marker_paint(HDC dc, int c, int n, int kind) {
    const bool head = kind >= 3;
    const double r0 = n * (kind >= 2 ? 0.42 : 0.40), r1 = n * (kind >= 2 ? 0.95 : 0.78);
    const int w = (n >= 40 ? 3 : 2) + (head ? 1 : 0);
    const COLORREF col = head ? g_col_head : (kind == 2 ? g_col_kill : g_col_hit);
    for (int pass = 0; pass < 2; ++pass) {
        HPEN pen = CreatePen(PS_SOLID, pass == 0 ? w + 2 : w, pass == 0 ? RGB(0, 0, 0) : col);
        HGDIOBJ old = SelectObject(dc, pen);
        for (int q = 0; q < 4; ++q) {
            const int sx = (q & 1) ? 1 : -1, sy = (q & 2) ? 1 : -1;
            const int a = static_cast<int>(r0 * 0.7071 + 0.5), b = static_cast<int>(r1 * 0.7071 + 0.5);
            MoveToEx(dc, c + sx * a, c + sy * a, nullptr);
            LineTo(dc, c + sx * b, c + sy * b);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
}

// Four short bars around a centre dot, white with a black outline so it reads on any background.
void cross_paint(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HBRUSH key = CreateSolidBrush(kCrossKey);
    FillRect(dc, &rc, key);
    DeleteObject(key);
    const int n = g_cross_px < rc.right ? g_cross_px : rc.right;
    const int c = rc.right / 2;
    g_marker_drawn = hit_marker();
    if (g_marker_drawn) marker_paint(dc, c, n, g_marker_drawn);
    const int t = n >= 36 ? 2 : 1;            // bar thickness
    const int gap = n / 6 > 2 ? n / 6 : 2;    // empty space around the centre
    const int len = n / 2 - gap - 1;          // bar length
    HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
    HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
    for (int pass = 0; pass < 2; ++pass) {
        HBRUSH b = pass == 0 ? black : white;
        const int o = pass == 0 ? 1 : 0;      // outline: one pixel bigger all round
        const int lo = c - t / 2, hi = lo + t;
        fill(dc, c - gap - len - o, lo - o, c - gap + o, hi + o, b);           // left
        fill(dc, c + gap + 1 - o, lo - o, c + gap + 1 + len + o, hi + o, b);   // right
        fill(dc, lo - o, c - gap - len - o, hi + o, c - gap + o, b);           // top
        fill(dc, lo - o, c + gap + 1 - o, hi + o, c + gap + 1 + len + o, b);   // bottom
        fill(dc, lo - o, lo - o, hi + o, hi + o, b);                           // dot
    }
    DeleteObject(black);
    DeleteObject(white);
    EndPaint(h, &ps);
}

// Keep g_aspect up to date (the aiming camera frames Lara with it).
void aspect_tick() {
    HWND game = game_window_cached();
    if (!game) return;
    RECT cr;
    if (!GetClientRect(game, &cr)) return;
    const int w = cr.right - cr.left, hgt = cr.bottom - cr.top;
    if (w > 0 && hgt > 0) g_aspect = static_cast<double>(w) / hgt;
}

void cross_tick() {
    if (!g_cross) return;
    bool want = g_cross_cfg && aim_crosshair_wanted() && game_focused() && !wheel_is_open() && !map_is_open();
    RECT r{};
    if (want) {
        HWND game = game_window_cached();
        if (!game) {
            want = false;
        } else {
            RECT cr;
            GetClientRect(game, &cr);
            POINT o{0, 0};
            ClientToScreen(game, &o);
            int sz = static_cast<int>((cr.bottom - cr.top) * static_cast<long long>(g_cross_size) / 1080);
            sz = sz < 11 ? 11 : (sz > 121 ? 121 : sz);
            sz |= 1;   // odd, so there is a centre pixel
            g_cross_px = sz;
            const int win = sz * 2 + 1;   // room for the hit marker around the cross
            const int cx = o.x + (cr.right - cr.left) / 2, cy = o.y + (cr.bottom - cr.top) / 2;
            r = RECT{cx - win / 2, cy - win / 2, cx - win / 2 + win, cy - win / 2 + win};
        }
    }
    if (!want) {
        if (g_cross_shown) { ShowWindow(g_cross, SW_HIDE); g_cross_shown = false; }
        return;
    }
    if (!g_cross_shown || !EqualRect(&r, &g_cross_rect)) {
        g_cross_rect = r;
        SetWindowPos(g_cross, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_cross, nullptr, FALSE);
        g_cross_shown = true;
    } else if (hit_marker() != g_marker_drawn) {
        InvalidateRect(g_cross, nullptr, FALSE);   // hit marker appears / goes
    }
}

void ensure_font(int fh) {
    if (g_font && g_font_h == fh) return;
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-fh, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    g_font_h = fh;
}

// One code path for measuring (draw=false) and painting (draw=true).
void render(HDC dc, bool draw, int width, int* out_w, int* out_h) {
    const int pad = g_font_h / 2;
    const int lh = g_font_h * 14 / 10;
    int y = pad, maxw = 0;
    auto tw = [&](const wchar_t* s) {
        SIZE sz;
        GetTextExtentPoint32W(dc, s, static_cast<int>(wcslen(s)), &sz);
        return static_cast<int>(sz.cx);
    };
    auto out = [&](int x, const wchar_t* s, COLORREF col) {
        SetTextColor(dc, col);
        TextOutW(dc, x, y, s, static_cast<int>(wcslen(s)));
    };

    const wchar_t* title = L"TRR  v" TRMOD_VERSION_W;
    if (draw) out(pad, title, RGB(255, 215, 120));
    maxw = pad * 2 + tw(title);
    y += lh + pad / 2;

    for (int i = 0; i < g_n; ++i) {
        const Mod* m = g_items[i];
        const bool sel = (i == g_sel);
        // Numeric code point on purpose: avoids depending on the source file's encoding.
        static const wchar_t kArrow[] = {0x25B6, L' ', 0};
        const wchar_t* prefix = sel ? kArrow : L"";
        const wchar_t* tag = m->on ? L"[ON]  " : L"[OFF] ";
        wchar_t label[96];
        MultiByteToWideChar(CP_UTF8, 0, m->label, -1, label, 96);
        const int w_prefix = tw(kArrow), w_tag = tw(L"[OFF] ");  // fixed widths keep the columns aligned
        maxw = max(maxw, pad * 2 + w_prefix + w_tag + tw(label));
        if (draw) {
            if (sel) {
                RECT row{pad / 2, y - pad / 6, width - pad / 2, y + lh - pad / 6};
                HBRUSH hb = CreateSolidBrush(RGB(54, 58, 90));
                FillRect(dc, &row, hb);
                DeleteObject(hb);
            }
            out(pad, prefix, RGB(255, 255, 255));
            out(pad + w_prefix, tag, m->on ? RGB(120, 235, 130) : RGB(150, 150, 150));
            out(pad + w_prefix + w_tag, label, RGB(240, 240, 240));
        }
        y += lh;
    }

    wchar_t foot[96];
    swprintf_s(foot, L"8/2 select  4/6 toggle  %s close", g_key_name);
    y += pad / 3;
    if (draw) out(pad, foot, RGB(150, 150, 165));
    maxw = max(maxw, pad * 2 + tw(foot));
    y += lh;

    if (out_w) *out_w = maxw;
    if (out_h) *out_h = y + pad / 2;
}

void paint(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HBRUSH bg = CreateSolidBrush(RGB(18, 18, 24));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    HBRUSH border = CreateSolidBrush(RGB(200, 160, 60));
    FrameRect(dc, &rc, border);
    DeleteObject(border);
    HGDIOBJ old = SelectObject(dc, g_font);
    SetBkMode(dc, TRANSPARENT);
    render(dc, true, rc.right, nullptr, nullptr);
    SelectObject(dc, old);
    EndPaint(h, &ps);
}

void tick(HWND h) {
    // Navigation: 8/2 = up/down, 4/6 = toggle (numpad or top-row digits; Enter/Space also toggle).
    // '|' not '||' so every key's edge state is updated each tick.
    const bool k_menu = edge(g_menu_vk);
    const bool up = edge(VK_NUMPAD8) | edge('8');
    const bool down = edge(VK_NUMPAD2) | edge('2');
    const bool left = edge(VK_NUMPAD4) | edge('4');
    const bool right = edge(VK_NUMPAD6) | edge('6');
    const bool enter = edge(VK_RETURN);
    const bool space = edge(VK_SPACE);
    const bool focused = game_focused();

    if (focused) {
        if (k_menu) {
            g_open = !g_open;
            log("menu %s", g_open ? "opened" : "closed");
        }
        if (g_open && g_n > 0) {
            if (up) g_sel = (g_sel + g_n - 1) % g_n;
            if (down) g_sel = (g_sel + 1) % g_n;
            if (enter || space || left || right) toggle(g_items[g_sel]);
        }
    }

    if (g_open && focused) {
        HWND game = find_game_window();
        if (!game) return;
        RECT cr;
        GetClientRect(game, &cr);
        POINT origin{0, 0};
        ClientToScreen(game, &origin);
        int fh = (cr.bottom - cr.top) / 38;
        fh = fh < 16 ? 16 : (fh > 40 ? 40 : fh);
        ensure_font(fh);

        uint32_t sig = static_cast<uint32_t>(g_sel) * 2654435761u ^ static_cast<uint32_t>(origin.x * 31 + origin.y) ^
                       static_cast<uint32_t>(fh << 20);
        for (int i = 0; i < g_n; ++i) sig = sig * 31u + (g_items[i]->on ? 7u : 3u);
        if (g_shown && sig == g_last_sig) return;
        g_last_sig = sig;

        HDC dc = GetDC(h);
        HGDIOBJ old = SelectObject(dc, g_font);
        int w = 0, hh = 0;
        render(dc, false, 0, &w, &hh);
        SelectObject(dc, old);
        ReleaseDC(h, dc);
        SetWindowPos(h, HWND_TOPMOST, origin.x + fh, origin.y + fh, w, hh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(h, nullptr, FALSE);
        g_shown = true;
    } else if (g_shown) {
        ShowWindow(h, SW_HIDE);
        g_shown = false;
    }
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER: tick(h); cross_tick(); aspect_tick(); return 0;
        case WM_PAINT: if (h == g_cross) cross_paint(h); else paint(h); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI overlay_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = kClass;
    if (!RegisterClassW(&wc)) { log("menu: RegisterClass failed (%lu)", GetLastError()); return 1; }
    HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                             kClass, L"TrMod", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (!h) { log("menu: CreateWindow failed (%lu)", GetLastError()); return 1; }
    SetLayeredWindowAttributes(h, 0, 232, LWA_ALPHA);
    g_cross = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                              kClass, L"TrModCrosshair", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (g_cross) SetLayeredWindowAttributes(g_cross, kCrossKey, 0, LWA_COLORKEY);
    else log("menu: crosshair window failed (%lu)", GetLastError());
    SetTimer(h, 1, 15, nullptr);
    log("menu: overlay thread running");
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

}  // namespace

void menu_start(Mod* const* mods, int count) {
    g_n = 0;
    for (int i = 0; i < count && g_n < 24; ++i)
        if (mods[i]->available && mods[i]->label) g_items[g_n++] = mods[i];   // label nullptr: no menu entry
    if (g_n == 0) { log("menu: no mods available, not starting"); return; }
    cfg_str(L"menu", L"key", L"Home", g_key_name, 32);
    g_menu_vk = cfg_vk(L"menu", L"key", L"Home");
    g_beep = cfg_int(L"menu", L"beep", 1) != 0;
    g_cross_cfg = cfg_int(L"aimmode", L"crosshair", 1) != 0;
    g_cross_size = cfg_int(L"aimmode", L"crosshair_size", 24);
    if (g_cross_size < 8) g_cross_size = 8;
    if (g_cross_size > 120) g_cross_size = 120;
    wchar_t col[16];
    cfg_str(L"hitfx", L"marker_hit", L"C8C8C8", col, 16);
    g_col_hit = parse_color(col, g_col_hit);
    cfg_str(L"hitfx", L"marker_kill", L"FFFFFF", col, 16);
    g_col_kill = parse_color(col, g_col_kill);
    cfg_str(L"hitfx", L"marker_head", L"FFBE00", col, 16);
    g_col_head = parse_color(col, g_col_head);
    log("menu: %d item(s), key '%ls' (vk=0x%02X), beep=%d", g_n, g_key_name, g_menu_vk, (int)g_beep);
    HANDLE t = CreateThread(nullptr, 0, overlay_thread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

bool menu_is_open() { return g_open; }

HWND game_window() { return find_game_window(); }

bool crosshair_on() { return g_cross_cfg; }

void crosshair_set(bool on) {
    g_cross_cfg = on;
    log("crosshair %s", on ? "ON" : "OFF");
}

double game_aspect() { return g_aspect; }

void menu_suppress_game_input() {
    if (!g_open) return;
    __try {
        *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) = 0;
        auto* axes = reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES);
        axes[0] = 0;
        axes[1] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_open = false;
        log("menu: access violation while suppressing input; closing menu");
    }
}

}  // namespace trmod
