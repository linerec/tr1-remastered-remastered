// The level editor mode (editor.h). Threads:
//   * the game thread (LookAt, editor_camera): the keys, the free camera and its room, picking, the overlay's
//     geometry (read from the rooms in memory round the camera, rebuilt as it moves: only what is near is kept), the
//     HUD's text, the requests and their answers;
//   * the render thread (editor_gl.inl in rock.cpp): draws what the game thread made, writes the screenshots;
//   * the editor's UI thread: the low-level mouse hook while the mode is on (a pointer of its own and mouse look, the
//     game gets no mouse meanwhile), and the prompt window (a plain Win32 edit box, so the IME works).
// Requests go to <dll folder>\trr_editor\inbox\<id>.json (UTF-8) with a screenshot <id>.bmp; an answer is
// <dll folder>\trr_editor\outbox\<id>.txt (UTF-8), shown in the panel.
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "common.h"
#include "editor.h"
#include "game_tr1.h"
#include "home_furniture.h"
#include "map_core.h"
#include "testctl.h"
#include "weather.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace trmod {

void quest_barrier_cells(std::vector<const uint8_t*>* cells, std::vector<std::string>* ids);   // quest.cpp

namespace {

constexpr double kEdPi = 3.14159265358979323846;
constexpr int kLaraHeight = 762;   // the room she needs over the floor to stand
constexpr int kStepUp = 256;       // what she walks up without climbing

template <class T> T& mem(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

template <class T> T clampv(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }
int floordiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
int iround(double v) { return static_cast<int>(std::lround(v)); }

uint32_t rgba(int r, int g, int b, int a) {
    return static_cast<uint32_t>(r) | (static_cast<uint32_t>(g) << 8) | (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(a) << 24);
}

std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
std::string jstr(const std::string& s) {   // a JSON string literal
    std::string o = "\"";
    for (const char c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else if (u < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", u); o += b; }
        else o += c;
    }
    return o + "\"";
}
std::string fmt(const char* f, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, f);
    vsnprintf(b, sizeof b, f, ap);
    va_end(ap);
    return b;
}

// ------------------------------------------------------------------------------------------------ settings
struct Cfg {
    bool enabled = true;
    UINT key = VK_F8, film_key = VK_F10;
    bool backquote = true;   // ` switches it as well (the debug watcher's old key)
    double speed = 6144.0;   // units a second
    double sens = 0.12;      // degrees of turn a pixel of mouse
    int radius = 28;         // the overlay reaches this many sectors round the camera
} g_cfg;

std::wstring g_dir, g_inbox, g_outbox;

// ------------------------------------------------------------------------------------------------ shared state
std::atomic<bool> g_on{false};
std::atomic<ULONGLONG> g_tick_ms{0};           // the game thread's last frame in the mode
std::atomic<bool> g_prompt_open{false};
std::atomic<HWND> g_prompt_wnd{nullptr};
// mouse: UI thread -> game thread
std::atomic<int> g_look_dx{0}, g_look_dy{0}, g_wheel{0};
std::atomic<int> g_px{0}, g_py{0}, g_cw{0}, g_ch{0};
std::atomic<bool> g_rmb{false}, g_lmb{false};
std::atomic<int> g_drag_x{0}, g_drag_y{0};
struct Click { int x0, y0, x1, y1; bool shift; };
std::mutex g_click_mx;
std::vector<Click> g_clicks;
HANDLE g_ui_evt = nullptr;
HANDLE g_ui_thread = nullptr;
std::atomic<float> g_proj_sx{0.f}, g_proj_sy{0.f};
// prompt: game thread <-> UI thread
std::mutex g_prompt_mx;
bool g_prompt_want = false;
std::wstring g_prompt_summary;
bool g_prompt_result = false;
bool g_prompt_sent = false;
std::wstring g_prompt_text;
// game thread -> render thread
std::mutex g_frame_mx;
EdFrame g_frame;                               // tris / lines / version / overlay / xray / hl_lines
std::wstring g_hud_text;
unsigned g_hud_ver = 0;
int g_hud_dx = -1, g_hud_dy = -1;
// screenshots: game thread asks, render thread writes, then the request goes out
std::vector<std::wstring> g_shots;   // the pictures wanted (all of the next frame)
ULONGLONG g_shots_at = 0;
std::string g_pending_json;
std::wstring g_pending_path;
ULONGLONG g_pending_at = 0;

bool write_file_atomic(const std::wstring& path, const std::string& data) {
    const std::wstring tmp = path + L".tmp";
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) {
        log("editor: cannot write %ls", tmp.c_str());
        return false;
    }
    const bool complete = fwrite(data.data(), 1, data.size(), f) == data.size();
    if (fclose(f) || !complete || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        log("editor: cannot finish %ls", tmp.c_str());
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

// The request waiting for its screenshot goes out (any thread; under g_frame_mx).
void flush_pending_locked() {
    if (g_pending_json.empty()) return;
    write_file_atomic(g_pending_path, g_pending_json);
    log("editor: request %ls", g_pending_path.c_str());
    g_pending_json.clear();
    g_pending_path.clear();
}

// ------------------------------------------------------------------------------------------------ the level's statics (.PHD)
struct Box16 { int16_t lo[3], hi[3]; };   // x, y, z: min, max (relative to the mesh's position)
struct StaticInfo { uint16_t mesh = 0; Box16 vis{}, col{}; uint16_t flags = 0; };
struct StaticPlace { int room = 0, n = 0, x = 0, y = 0, z = 0; uint16_t rot = 0, id = 0; };
struct Phd {
    int level = -1000;
    bool ok = false;
    std::vector<StaticPlace> places;
    std::unordered_map<uint32_t, StaticInfo> info;
} g_phd;

struct Rd {
    const uint8_t* p;
    size_t n, o = 0;
    bool bad = false;
    template <class T> T get() {
        T v{};
        if (o + sizeof(T) > n) { bad = true; o = n; return v; }
        memcpy(&v, p + o, sizeof(T));
        o += sizeof(T);
        return v;
    }
    void skip(size_t k) {
        if (o + k > n) { bad = true; o = n; } else o += k;
    }
};

bool read_phd(const std::wstring& path, Phd* out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    fseek(f, 0, SEEK_END);
    const long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> b(len > 0 ? static_cast<size_t>(len) : 0);
    const bool got = !b.empty() && fread(b.data(), 1, b.size(), f) == b.size();
    fclose(f);
    if (!got) return false;
    Rd r{b.data(), b.size()};
    if (r.get<uint32_t>() != 0x20) return false;
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 65536);   // textiles
    r.get<uint32_t>();
    const int nrooms = r.get<uint16_t>();
    for (int ri = 0; ri < nrooms && !r.bad; ++ri) {
        r.skip(16);                                            // x, z, y bottom, y top
        r.skip(static_cast<size_t>(r.get<uint32_t>()) * 2);    // mesh data
        r.skip(static_cast<size_t>(r.get<uint16_t>()) * 32);   // portals
        const int nz = r.get<uint16_t>(), nx = r.get<uint16_t>();
        r.skip(static_cast<size_t>(nz) * nx * 8);              // sectors
        r.skip(2);                                             // ambient
        r.skip(static_cast<size_t>(r.get<uint16_t>()) * 18);   // lights
        const int ns = r.get<uint16_t>();
        for (int k = 0; k < ns && !r.bad; ++k) {
            StaticPlace s;
            s.room = ri;
            s.n = k;
            s.x = r.get<int32_t>();
            s.y = r.get<int32_t>();
            s.z = r.get<int32_t>();
            s.rot = r.get<uint16_t>();
            r.get<uint16_t>();   // intensity
            s.id = r.get<uint16_t>();
            out->places.push_back(s);
        }
        r.skip(4);   // alternate room, flags
    }
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 2);    // floor data
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 2);    // mesh data
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 4);    // mesh pointers
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 32);   // animations
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 6);    // state changes
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 8);    // anim dispatches
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 2);    // anim commands
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 4);    // mesh trees
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 2);    // frames
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 18);   // moveables
    const uint32_t ninfo = r.get<uint32_t>();
    for (uint32_t k = 0; k < ninfo && !r.bad; ++k) {
        const uint32_t id = r.get<uint32_t>();
        StaticInfo s;
        s.mesh = r.get<uint16_t>();
        for (int j = 0; j < 3; ++j) { s.vis.lo[j] = r.get<int16_t>(); s.vis.hi[j] = r.get<int16_t>(); }
        for (int j = 0; j < 3; ++j) { s.col.lo[j] = r.get<int16_t>(); s.col.hi[j] = r.get<int16_t>(); }
        s.flags = r.get<uint16_t>();
        out->info[id] = s;
    }
    return !r.bad;
}

// The exe's table of level files ("DATA\\GYM.PHD", ...), by level number. Empty when it does not look right.
bool level_file_raw(int level, char* out, size_t cap) {
    __try {
        const char* const* table = reinterpret_cast<const char* const*>(g_base + 0xC7620);
        const char* s = table[level];
        if (!s) return false;
        size_t i = 0;
        for (; i + 1 < cap && s[i]; ++i) out[i] = s[i];
        out[i] = 0;
        return i > 9 && _strnicmp(out, "DATA\\", 5) == 0 && _stricmp(out + i - 4, ".PHD") == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void load_phd(int level) {
    if (g_phd.level == level) return;
    g_phd = Phd();
    g_phd.level = level;
    char rel[128];
    if (level < 0 || level > 40 || !level_file_raw(level, rel, sizeof rel)) {
        log("editor: level %d: its file is not known; no static meshes", level);
        return;
    }
    const std::wstring path = std::wstring(module_dir()) + L"\\" + wide(rel);
    g_phd.ok = read_phd(path, &g_phd);
    log("editor: %ls: %s, %zu static meshes, %zu kinds", path.c_str(), g_phd.ok ? "read" : "NOT read",
        g_phd.places.size(), g_phd.info.size());
}

// ------------------------------------------------------------------------------------------------ placed scenery
// trr_editor\scenery.tsv (written with the scenery): per placement asset_id, room, x y z, the world box
// (x0 x1 y0 y1 z0 z1), yaw, scale, hd_only. Lara's Home only.
struct Scen {
    std::string asset, library_key, group;
    std::wstring label;
    int room = -1;
    double pos[3] = {}, box[6] = {}, yaw = 0, scale = 1;
    bool hd_only = true;
    int source = -1, offset = 0, vertices = 0;
};
std::vector<Scen> g_scen;
std::string g_recipe;
void load_draft();
bool g_scen_read = false;

void load_scenery() {
    if (g_scen_read) return;
    g_scen_read = true;
    g_scen.clear();
    g_recipe.clear();
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_dir + L"\\scenery.tsv").c_str(), L"rb") || !f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        char digest[65] = {};
        if (sscanf_s(line, "# TRR1 %64[0-9a-f]", digest, 65u) == 1 && strlen(digest) == 64) g_recipe = digest;
        if (line[0] == '#') continue;
        Scen s;
        char asset[256] = {};
        int hd = 1;
        if (sscanf_s(line, "%255s %d %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %d %d %d %d", asset,
                     static_cast<unsigned>(sizeof asset), &s.room, &s.pos[0], &s.pos[1], &s.pos[2], &s.box[0], &s.box[1],
                     &s.box[2], &s.box[3], &s.box[4], &s.box[5], &s.yaw, &s.scale, &hd,
                     &s.source, &s.offset, &s.vertices) < 14)
            continue;
        s.asset = asset;
        s.hd_only = hd != 0;
        g_scen.push_back(s);
    }
    fclose(f);
    log("editor: %zu placed scenery objects", g_scen.size());
}

// ------------------------------------------------------------------------------------------------ the UI thread
void clamp_ptr(int x, int y) {
    const int w = g_cw.load(), h = g_ch.load();
    if (w > 0) x = clampv(x, 0, w - 1);
    if (h > 0) y = clampv(y, 0, h - 1);
    g_px = x;
    g_py = y;
}

bool fresh() { return GetTickCount64() - g_tick_ms.load() < 600; }

HHOOK g_hook = nullptr;   // UI thread
LRESULT CALLBACK ui_mouse(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && g_on.load() && !g_prompt_open.load() && fresh() && game_focused()) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        switch (w) {
            case WM_MOUSEMOVE: {
                POINT cur;
                if (GetCursorPos(&cur)) {
                    const int dx = m->pt.x - cur.x, dy = m->pt.y - cur.y;
                    if (g_rmb.load()) {
                        g_look_dx += dx;
                        g_look_dy += dy;
                    } else {
                        clamp_ptr(g_px.load() + dx, g_py.load() + dy);
                    }
                }
                return 1;
            }
            case WM_LBUTTONDOWN:
                g_drag_x = g_px.load();
                g_drag_y = g_py.load();
                g_lmb = true;
                return 1;
            case WM_LBUTTONUP:
                if (g_lmb.exchange(false)) {
                    std::lock_guard<std::mutex> lk(g_click_mx);
                    g_clicks.push_back({g_drag_x.load(), g_drag_y.load(), g_px.load(), g_py.load(),
                                        (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0});
                }
                return 1;
            case WM_RBUTTONDOWN: g_rmb = true; return 1;
            case WM_RBUTTONUP: g_rmb = false; return 1;
            case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_XBUTTONDOWN: case WM_XBUTTONUP: return 1;
            case WM_MOUSEWHEEL:
                g_wheel += static_cast<short>(HIWORD(m->mouseData));
                return 1;
            default: break;
        }
    }
    return CallNextHookEx(g_hook, code, w, l);
}

// The prompt window
constexpr int kIdSummary = 101, kIdEdit = 102;
WNDPROC g_edit_proc = nullptr;
HFONT g_ui_font = nullptr;

void prompt_finish(HWND wnd, bool send) {
    std::wstring text;
    if (send) {
        HWND e = GetDlgItem(wnd, kIdEdit);
        const int n = GetWindowTextLengthW(e);
        text.resize(static_cast<size_t>(n) + 1);
        GetWindowTextW(e, &text[0], n + 1);
        text.resize(static_cast<size_t>(n));
    }
    {
        std::lock_guard<std::mutex> lk(g_prompt_mx);
        g_prompt_result = true;
        g_prompt_sent = send && !text.empty();
        g_prompt_text = text;
    }
    DestroyWindow(wnd);
}

LRESULT CALLBACK edit_sub(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        PostMessageW(GetParent(h), WM_COMMAND, IDOK, 0);
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) {
        PostMessageW(GetParent(h), WM_COMMAND, IDCANCEL, 0);
        return 0;
    }
    if (m == WM_CHAR && (w == 0x0A || w == 0x1B)) return 0;   // (Ctrl+Enter, Esc)
    if (m == WM_KEYDOWN && w == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(h, EM_SETSEL, 0, -1);
        return 0;
    }
    return CallWindowProcW(g_edit_proc, h, m, w, l);
}

LRESULT CALLBACK prompt_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_COMMAND:
            if (LOWORD(w) == IDOK) { prompt_finish(h, true); return 0; }
            if (LOWORD(w) == IDCANCEL) { prompt_finish(h, false); return 0; }
            break;
        case WM_CLOSE:
            prompt_finish(h, false);
            return 0;
        case WM_DESTROY: {
            g_prompt_wnd = nullptr;
            g_prompt_open = false;
            if (HWND gw = game_window()) SetForegroundWindow(gw);
            return 0;
        }
        default: break;
    }
    return DefWindowProcW(h, m, w, l);
}

void prompt_open(const std::wstring& summary) {
    static bool registered = false;
    const HINSTANCE inst = reinterpret_cast<HINSTANCE>(&__ImageBase);
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = prompt_proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"TrrEditorPrompt";
        registered = RegisterClassW(&wc) != 0;
        if (!registered) return;
    }
    if (!g_ui_font)
        g_ui_font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");
    const int W = 680, H = 330;
    RECT gr = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (HWND gw = game_window()) GetWindowRect(gw, &gr);
    const int x = (gr.left + gr.right - W) / 2, y = (gr.top + gr.bottom - H) / 2;
    HWND wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"TrrEditorPrompt", L"\uB9F5 \uC5D0\uB514\uD130: \uC9C8\uBB38",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, W, H, nullptr, nullptr, inst, nullptr);
    if (!wnd) return;
    RECT cr;
    GetClientRect(wnd, &cr);
    const int cw = cr.right, ch = cr.bottom;
    HWND s = CreateWindowExW(0, L"STATIC", summary.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 12, 10,
                             cw - 24, 64, wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdSummary)), inst, nullptr);
    HWND e = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 12, 80,
                             cw - 24, ch - 132, wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdEdit)), inst,
                             nullptr);
    HWND ok = CreateWindowExW(0, L"BUTTON", L"\uBCF4\uB0B4\uAE30 (Ctrl+Enter)", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                              cw - 352, ch - 42, 200, 32, wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), inst,
                              nullptr);
    HWND no = CreateWindowExW(0, L"BUTTON", L"\uCDE8\uC18C (Esc)", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, cw - 142, ch - 42, 130,
                              32, wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), inst, nullptr);
    for (HWND c : {s, e, ok, no})
        if (c && g_ui_font) SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g_ui_font), TRUE);
    g_edit_proc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(e, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(edit_sub)));
    g_prompt_wnd = wnd;
    g_prompt_open = true;
    ClipCursor(nullptr);
    ShowWindow(wnd, SW_SHOW);
    SetForegroundWindow(wnd);
    SetFocus(e);
    RECT er;
    GetWindowRect(e, &er);
    SetCursorPos((er.left + er.right) / 2, (er.top + er.bottom) / 2);
}

DWORD WINAPI ui_thread(LPVOID) {
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    for (;;) {
        MsgWaitForMultipleObjects(1, &g_ui_evt, FALSE, 40, QS_ALLINPUT);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        const bool want = !testctl::background_window() && g_on.load() && fresh();
        if (want && !g_hook) {
            g_hook = SetWindowsHookExW(WH_MOUSE_LL, ui_mouse, reinterpret_cast<HINSTANCE>(&__ImageBase), 0);
            if (!g_hook) log("editor: mouse hook failed (%lu)", GetLastError());
        } else if (!want && g_hook) {
            UnhookWindowsHookEx(g_hook);
            g_hook = nullptr;
            g_rmb = false;
            g_lmb = false;
        }
        std::wstring summary;
        bool open = false;
        {
            std::lock_guard<std::mutex> lk(g_prompt_mx);
            if (g_prompt_want) {
                g_prompt_want = false;
                open = true;
                summary.swap(g_prompt_summary);
            }
        }
        if (open && !testctl::background_window() && !g_prompt_wnd.load()) shortage::spare(shortage::Pages, [&] { prompt_open(summary); });
        HWND pw = g_prompt_wnd.load();
        if (pw && !g_on.load()) DestroyWindow(pw);
    }
}

// ------------------------------------------------------------------------------------------------ the game thread
struct Cam { double x = 0, y = 0, z = 0, yaw = 0, pitch = 0; int room = -1; bool inside = false; } g_cam;
double g_speed = 6144.0;
bool g_toggle_prev = false;
std::atomic<int> g_fake_press{0};   // the test channel: 1 F8, 2 `, 3 Esc, as if pressed in the game
bool g_kprev[256] = {};
LARGE_INTEGER g_qpc_last{}, g_qpc_freq{};
int16_t g_saved_room = 0;
int g_saved_mode = weather::kAuto;
float g_saved_hour = -1.f;
bool g_hour_touched = false, g_mode_touched = false;
bool g_lara_moved = false;
bool g_overlay = true, g_xray = false, g_help = true;
std::atomic<bool> g_clean_view{false}; // test channel: inspect a saved viewpoint without editing its basket

trmap::Level g_L;
int g_level = -1000;
ULONGLONG g_L_at = 0;
bool g_geo_dirty = true;
double g_geo_cx = 1e30, g_geo_cz = 1e30;
ULONGLONG g_geo_at = 0;
unsigned g_geo_ver = 0;
struct Stats { int walls = 0, steps = 0, low = 0, steep = 0, barrier = 0, statics = 0, scen = 0; } g_stats;

enum Kind { kNone = 0, kSector, kStatic, kItem, kScenery, kArea };
struct Pick {
    int kind = kNone;
    int room = -1, xi = 0, zi = 0, face = 0;   // sector: face 0 floor, 1 ceiling, 2 wall
    int index = -1, object = -1;               // static: place index; item: item number; scenery: index
    double hit[3] = {0, 0, 0};
    double t = 1e30;
    double a[4] = {0, 0, 0, 0};                // area: x0 z0 x1 z1
    double ay = 0;
};
// The list: what was picked, kept while the editor is off (and on disk, basket\list.txt) until it is sent.
struct Entry {
    Pick pick;
    int level = 0;
    std::wstring id, desc, shot;   // its name (when it was added), what it was, its picture
    std::string json;              // the pick, the camera and Lara then (one line)
};
std::vector<Entry> g_basket;
std::wstring g_basket_dir;
unsigned g_seq = 0;
Pick g_hover;
// Reload in place (Ctrl+R): where to come back to once the level has loaded again (also trr_editor\return.txt).
struct Back {
    bool pending = false;
    int level = -1;
    double x = 0, y = 0, z = 0, yaw = 0, pitch = 0, speed = 6144;
    int lx = 0, ly = 0, lz = 0, lroom = -1, lrot = 0;
    bool overlay = true, xray = false, help = true;
    int mode = -1;                    // the weather the editor had set (-1: untouched)
    float hour = -2.f;                // the hour it had set (-2: untouched)
    unsigned long long written = 0;   // FILETIME
} g_back;
int g_runner_level = -1000;   // the level the runner wrapper (home_flow.inl / proxy.cpp) started last (game thread)
bool g_reload_want = false;
int g_restore_frames = -1;
bool g_esc_prev = false;
constexpr uint32_t kRvaLevelComplete = 0x126284;   // int32: 1 ends the level (as the tutorial's last line does, 0xB000)
std::wstring g_status;      // a line of news (sent, answered...)
ULONGLONG g_status_at = 0;

struct Pending { std::wstring id; ULONGLONG at = 0; };
std::vector<Pending> g_wait;
std::wstring g_reply;
std::wstring g_reply_id;
ULONGLONG g_reply_poll = 0;

// The test channel's held keys (hold wasd... ms): as if held down in the game until then.
std::atomic<uint32_t> g_fake_held{0};
std::atomic<ULONGLONG> g_fake_until{0};
int fake_bit(int vk) {
    static const int kKeys[] = {'W', 'A', 'S', 'D', 'Q', 'E', VK_SHIFT, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN};
    for (int i = 0; i < static_cast<int>(sizeof kKeys / sizeof kKeys[0]); ++i)
        if (kKeys[i] == vk) return i;
    return -1;
}
bool key(int vk, bool live) {
    const int b = fake_bit(vk);
    if (b >= 0 && ((g_fake_held.load() >> b) & 1u) && GetTickCount64() < g_fake_until.load()) return true;
    return live && (GetAsyncKeyState(vk) & 0x8000) != 0;
}
bool pressed(int vk, bool live) {
    const bool d = key(vk, live);
    const bool p = d && !g_kprev[vk & 255];
    g_kprev[vk & 255] = d;
    return p;
}

void set_status(const std::wstring& s) {
    g_status = s;
    g_status_at = GetTickCount64();
}

// The rooms as they are now (doors, barriers): read again now and then.
void read_level(bool force) {
    const ULONGLONG now = GetTickCount64();
    const int level = *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    if (!force && level == g_level && now - g_L_at < 1500) return;
    uint8_t* rooms = tr1::rooms();
    const int count = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    const uint16_t* fd = *reinterpret_cast<uint16_t* const*>(g_base + tr1::RVA_FLOOR_DATA);
    trmap::Level L;
    L.number = level;
    if (!rooms || !fd || count <= 0 || count > tr1::MAX_ROOMS_SANITY || !trmap::read_rooms(rooms, count, fd, &L)) return;
    g_L = std::move(L);
    g_L_at = now;
    if (level != g_level) {
        g_level = level;
        load_phd(level);
        if (level == 0) { load_scenery(); load_draft(); }
    }
}

const trmap::Room* room_at(int r) {
    return r >= 0 && r < static_cast<int>(g_L.rooms.size()) ? &g_L.rooms[static_cast<size_t>(r)] : nullptr;
}
// The sector of world (x, z) in room r (-1: outside its grid).
int sector_of(const trmap::Room& R, int x, int z, int* xi = nullptr, int* zi = nullptr) {
    const int a = floordiv(x - R.x, 1024), b = floordiv(z - R.z, 1024);
    if (a < 0 || b < 0 || a >= R.nx || b >= R.nz) return -1;
    if (xi) *xi = a;
    if (zi) *zi = b;
    return b + a * R.nz;
}
int fy_at(const trmap::Room& R, int k, int x, int z) {
    return trmap::floor_y(R, k, (x - R.x) & 1023, (z - R.z) & 1023);
}
// (x, y, z) is in room r's air: inside its grid, over a sector that is not a wall, between its floor and ceiling.
bool inside(int r, int x, int y, int z) {
    const trmap::Room* R = room_at(r);
    if (!R || R->twin) return false;
    const int k = sector_of(*R, x, z);
    if (k < 0 || R->floor[static_cast<size_t>(k)] == trmap::kWall) return false;
    return y <= fy_at(*R, k, x, z) && y >= R->ceil[static_cast<size_t>(k)] * trmap::kClick;
}
int find_room(int x, int y, int z, int from) {
    if (inside(from, x, y, z)) return from;
    int r = from, k = 0;
    if (from >= 0 && trmap::locate(g_L, x, y, z, &r, &k) && inside(r, x, y, z)) return r;
    for (int i = 0; i < static_cast<int>(g_L.rooms.size()); ++i)
        if (inside(i, x, y, z)) return i;
    return -1;
}

// Above an outdoor ceiling there is no gameplay sector. Seed the portal
// walk at the ground under the free camera, rather than the last street
// visited (which can be hundreds of blocks away). Do not turn void into
// a pickable sector or move the camera itself.
int aerial_room(int x,int y,int z,int previous) {
    if (g_level!=0 || g_L.rooms.size()<253) return previous;
    if (y>=-12000) {   // inside a house or a hedge: the room it was entered from, until that is well behind
        const trmap::Room* r=room_at(previous);
        if (r && x>r->x-2048 && x<r->x+(r->nx+2)*1024 && z>r->z-2048 && z<r->z+(r->nz+2)*1024) return previous;
    }
    double best=1.e30;
    int result=previous;
    for (int i=0;i<int(g_L.rooms.size());++i) {
        const auto& r=g_L.rooms[i];
        if (r.twin || r.water || r.nx<3 || r.nz<3) continue;
        const int u=(std::max)(r.x+1024,(std::min)(x,r.x+(r.nx-1)*1024-1));
        const int v=(std::max)(r.z+1024,(std::min)(z,r.z+(r.nz-1)*1024-1));
        const int k=sector_of(r,u,v);
        if (k<0 || r.floor[k]==trmap::kWall || r.ceil[k]>-40) continue;
        const double dx=double(x)-u, dz=double(z)-v, distance=dx*dx+dz*dz;
        if (distance<best) { best=distance; result=i; }
    }
    return result;
}

// ---- the ray from the pointer
void basis(double f[3], double rt[3], double dn[3]) {
    const double sy = std::sin(g_cam.yaw), cy = std::cos(g_cam.yaw), sp = std::sin(g_cam.pitch), cp = std::cos(g_cam.pitch);
    f[0] = sy * cp; f[1] = -sp; f[2] = cy * cp;
    rt[0] = cy; rt[1] = 0; rt[2] = -sy;
    dn[0] = sp * sy; dn[1] = cp; dn[2] = sp * cy;
}
void pointer_ray(int px, int py, double o[3], double d[3]) {
    const int w = std::max(1, g_cw.load()), h = std::max(1, g_ch.load());
    double tv = g_proj_sy.load() > 0.f ? 1.0 / g_proj_sy.load() : 0.0;
    if (!(tv > 0)) tv = *reinterpret_cast<const float*>(g_base + tr1::RVA_FOV_TAN);
    if (!(tv > 0.05 && tv < 5)) tv = 0.629;
    double th = g_proj_sx.load() > 0.f ? 1.0 / g_proj_sx.load() : tv * w / h;
    const double nx = 2.0 * (px + 0.5) / w - 1.0, ny = 2.0 * (py + 0.5) / h - 1.0;
    double f[3], rt[3], dn[3];
    basis(f, rt, dn);
    double len = 0;
    for (int i = 0; i < 3; ++i) {
        d[i] = f[i] + rt[i] * nx * th + dn[i] * ny * tv;
        len += d[i] * d[i];
    }
    len = std::sqrt(len);
    for (int i = 0; i < 3; ++i) d[i] /= len;
    o[0] = g_cam.x; o[1] = g_cam.y; o[2] = g_cam.z;
}

// The ray through the rooms (floors, ceilings, walls), from the camera's room.
bool ray_level(const double o[3], const double d[3], double tmax, Pick* out) {
    int room = g_cam.room >= 0 ? g_cam.room : find_room(iround(o[0]), iround(o[1]), iround(o[2]), -1);
    if (room < 0) {   // (outside every room: start where the ray first enters one)
        for (double t = 0; t < tmax && room < 0; t += 256)
            room = find_room(iround(o[0] + d[0] * t), iround(o[1] + d[1] * t), iround(o[2] + d[2] * t), -1);
        if (room < 0) return false;
    }
    const double step = 16.0;
    for (double t = 0; t < tmax; t += step) {
        const int x = iround(o[0] + d[0] * t), y = iround(o[1] + d[1] * t), z = iround(o[2] + d[2] * t);
        int r = room, k = 0;
        if (!trmap::locate(g_L, x, y, z, &r, &k)) return false;
        const trmap::Room& R = g_L.rooms[static_cast<size_t>(r)];
        int xi = 0, zi = 0;
        if (sector_of(R, x, z, &xi, &zi) != k) {   // (clamped into the grid: out of the room)
            const int nr = find_room(x, y, z, -1);
            if (nr >= 0) { room = nr; continue; }
            if (t > 2048) return false;
            continue;
        }
        room = r;
        int face = -1;
        if (R.floor[static_cast<size_t>(k)] == trmap::kWall) face = 2;
        else if (y >= fy_at(R, k, x, z) && R.pit[static_cast<size_t>(k)] == trmap::kNoRoom) face = 0;
        else if (y <= R.ceil[static_cast<size_t>(k)] * trmap::kClick && R.sky[static_cast<size_t>(k)] == trmap::kNoRoom) face = 1;
        if (face < 0) continue;
        out->kind = kSector;
        out->room = r;
        out->xi = xi;
        out->zi = zi;
        out->face = face;
        out->t = t;
        out->hit[0] = x; out->hit[1] = y; out->hit[2] = z;
        if (face == 0) out->hit[1] = fy_at(R, k, x, z);
        return true;
    }
    return false;
}

bool ray_box(const double o[3], const double d[3], const double lo[3], const double hi[3], double* t) {
    double t0 = 0, t1 = 1e30;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-12) {
            if (o[i] < lo[i] || o[i] > hi[i]) return false;
            continue;
        }
        double a = (lo[i] - o[i]) / d[i], b = (hi[i] - o[i]) / d[i];
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
        if (t0 > t1) return false;
    }
    *t = t0;
    return true;
}
// A static's box, in its own axes (yaw: 65536 = a turn; local +z faces +z at 0, +x at 0x4000).
void to_local(double yaw, const double p[3], const double v[3], double out[3], bool point) {
    const double a = yaw * 2.0 * kEdPi / 65536.0, c = std::cos(a), s = std::sin(a);
    const double x = point ? v[0] - p[0] : v[0], y = point ? v[1] - p[1] : v[1], z = point ? v[2] - p[2] : v[2];
    out[0] = x * c - z * s;
    out[1] = y;
    out[2] = x * s + z * c;
}
void from_local(double yaw, const double p[3], const double l[3], double out[3]) {
    const double a = yaw * 2.0 * kEdPi / 65536.0, c = std::cos(a), s = std::sin(a);
    out[0] = p[0] + l[0] * c + l[2] * s;
    out[1] = p[1] + l[1];
    out[2] = p[2] - l[0] * s + l[2] * c;
}

double ray_static(const double o[3], const double d[3], const StaticPlace& s, const StaticInfo& in) {
    const double p[3] = {double(s.x), double(s.y), double(s.z)};
    double lo_[3], ld[3];
    to_local(s.rot, p, o, lo_, true);
    to_local(s.rot, p, d, ld, false);
    const double lo[3] = {double(in.vis.lo[0]), double(in.vis.lo[1]), double(in.vis.lo[2])};
    const double hi[3] = {double(in.vis.hi[0]), double(in.vis.hi[1]), double(in.vis.hi[2])};
    double t = 0;
    return ray_box(lo_, ld, lo, hi, &t) ? t : 1e30;
}

// Items: the rooms' item lists.
template <class F> void each_item(F fn) {
    uint8_t* rooms = tr1::rooms();
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int n = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!rooms || !items) return;
    for (int r = 0; r < n && r < tr1::MAX_ROOMS_SANITY; ++r) {
        int16_t i = mem<int16_t>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE, tr1::ROOM_ITEM_LIST);
        for (int guard = 0; i >= 0 && guard < 1024; ++guard) {
            uint8_t* it = items + static_cast<size_t>(i) * tr1::ITEM_STRIDE;
            if ((mem<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_STATUS_MASK) != tr1::ITEM_STATUS_MASK) fn(i, it, r);
            i = mem<int16_t>(it, tr1::ITEM_NEXT_ITEM);
        }
    }
}

Pick pick_at(int px, int py) {
    double o[3], d[3];
    pointer_ray(px, py, o, d);
    Pick best;
    Pick geo;
    const double tmax = 96 * 1024.0;
    const bool got_geo = ray_level(o, d, tmax, &geo);
    const double limit = got_geo ? geo.t + 48 : tmax;
    double tb = limit;
    for (size_t i = 0; i < g_phd.places.size(); ++i) {
        const StaticPlace& s = g_phd.places[i];
        const auto it = g_phd.info.find(s.id);
        if (it == g_phd.info.end()) continue;
        const double t = ray_static(o, d, s, it->second);
        if (t < tb) {
            tb = t;
            best = Pick();
            best.kind = kStatic;
            best.index = static_cast<int>(i);
            best.object = s.id;
            best.room = s.room;
            best.t = t;
        }
    }
    each_item([&](int i, uint8_t* it, int r) {
        const double c[3] = {double(mem<int32_t>(it, tr1::ITEM_POS_X)), double(mem<int32_t>(it, tr1::ITEM_POS_Y)) - 400,
                             double(mem<int32_t>(it, tr1::ITEM_POS_Z))};
        double oc[3], b = 0, cc = 0;
        for (int k = 0; k < 3; ++k) { oc[k] = o[k] - c[k]; b += oc[k] * d[k]; cc += oc[k] * oc[k]; }
        const double disc = b * b - (cc - 420.0 * 420.0);
        if (disc < 0) return;
        const double t = -b - std::sqrt(disc);
        if (t > 0 && t < tb) {
            tb = t;
            best = Pick();
            best.kind = kItem;
            best.index = i;
            best.object = mem<int16_t>(it, tr1::ITEM_OBJECT);
            best.room = r;
            best.t = t;
        }
    });
    if (g_level == 0)
        for (size_t i = 0; i < g_scen.size(); ++i) {
            const Scen& s = g_scen[i];
            const double lo[3] = {s.box[0], s.box[2], s.box[4]}, hi[3] = {s.box[1], s.box[3], s.box[5]};
            double t = 0;
            if (ray_box(o, d, lo, hi, &t) && t < tb && t > 0) {
                tb = t;
                best = Pick();
                best.kind = kScenery;
                best.index = static_cast<int>(i);
                best.room = s.room;
                best.t = t;
            }
        }
    if (best.kind == kNone) return got_geo ? geo : Pick();
    for (int k = 0; k < 3; ++k) best.hit[k] = o[k] + d[k] * best.t;
    return best;
}

// Where the pointer meets the ground (for an area's corners): the level, or else the plane at height y.
bool ground_at(int px, int py, double y_plane, double out[3]) {
    double o[3], d[3];
    pointer_ray(px, py, o, d);
    Pick p;
    if (ray_level(o, d, 96 * 1024.0, &p) && p.face == 0) {
        for (int k = 0; k < 3; ++k) out[k] = p.hit[k];
        return true;
    }
    if (std::fabs(d[1]) < 1e-6) return false;
    const double t = (y_plane - o[1]) / d[1];
    if (t <= 0) return false;
    for (int k = 0; k < 3; ++k) out[k] = o[k] + d[k] * t;
    return true;
}

bool same(const Pick& a, const Pick& b) {
    if (a.kind != b.kind) return false;
    if (a.kind == kSector) return a.room == b.room && a.xi == b.xi && a.zi == b.zi;
    if (a.kind == kArea) return false;
    return a.index == b.index;
}

// ---- describing
const wchar_t* face_name(int f) { return f == 0 ? L"\uBC14\uB2E5" : f == 1 ? L"\uCC9C\uC7A5" : L"\uBCBD"; }

std::wstring describe(const Pick& p) {
    wchar_t b[256];
    switch (p.kind) {
        case kSector: {
            const trmap::Room* R = room_at(p.room);
            if (!R) return L"?";
            const int k = p.zi + p.xi * R->nz;
            const int wx = R->x + p.xi * 1024, wz = R->z + p.zi * 1024;
            if (R->floor[static_cast<size_t>(k)] == trmap::kWall)
                swprintf_s(b, L"\uBC29 %d \uCE78 (%d,%d) [\uC140 %d %d] \uBCBD", p.room, p.xi, p.zi, wx >> 10, wz >> 10);
            else
                swprintf_s(b, L"\uBC29 %d \uCE78 (%d,%d) [\uC140 %d %d] %ls \u00B7 \uBC14\uB2E5 %d \u00B7 \uCC9C\uC7A5 %d", p.room, p.xi, p.zi, wx >> 10,
                           wz >> 10, face_name(p.face), fy_at(*R, k, wx + 512, wz + 512),
                           R->ceil[static_cast<size_t>(k)] * trmap::kClick);
            return b;
        }
        case kStatic: {
            const StaticPlace& s = g_phd.places[static_cast<size_t>(p.index)];
            const auto it = g_phd.info.find(s.id);
            const bool col = it != g_phd.info.end() && !(it->second.flags & 1);
            swprintf_s(b, L"\uC815\uC801 \uBB3C\uCCB4 \uBC29 %d #%d (\uC885\uB958 %d)%ls", s.room, s.n, s.id, col ? L" \u00B7 \uBD80\uB52A\uD798" : L" \u00B7 \uD1B5\uACFC\uB428");
            return b;
        }
        case kItem:
            swprintf_s(b, L"%ls %d (\uC624\uBE0C\uC81D\uD2B8 %d) \uBC29 %d", p.object == 0 ? L"\uB77C\uB77C \u00B7 \uC544\uC774\uD15C" : L"\uC544\uC774\uD15C", p.index, p.object,
                       p.room);
            return b;
        case kScenery: {
            const Scen& s = g_scen[static_cast<size_t>(p.index)];
            swprintf_s(b, L"\uBC30\uCE58 #%d %hs%ls", p.index, s.asset.c_str(), s.hd_only ? L" \u00B7 \uBCF4\uC774\uAE30\uB9CC \uD568" : L"");
            return b;
        }
        case kArea:
            swprintf_s(b, L"\uAD6C\uC5ED %d x %d \uCE78 (\uC140 %d %d - %d %d)", iround(std::fabs(p.a[2] - p.a[0]) / 1024) + 1,
                       iround(std::fabs(p.a[3] - p.a[1]) / 1024) + 1, iround(std::min(p.a[0], p.a[2])) >> 10,
                       iround(std::min(p.a[1], p.a[3])) >> 10, iround(std::max(p.a[0], p.a[2])) >> 10,
                       iround(std::max(p.a[1], p.a[3])) >> 10);
            return b;
        default: return L"\uC5C6\uC74C";
    }
}

// ---- the overlay
struct Geo {
    std::vector<EdVtx> tris, lines;
    void tri(const double a[3], const double b[3], const double c[3], uint32_t col) {
        tris.push_back({float(a[0]), float(a[1]), float(a[2]), col});
        tris.push_back({float(b[0]), float(b[1]), float(b[2]), col});
        tris.push_back({float(c[0]), float(c[1]), float(c[2]), col});
    }
    void quad(const double a[3], const double b[3], const double c[3], const double d[3], uint32_t col) {
        tri(a, b, c, col);
        tri(a, c, d, col);
    }
    void line(const double a[3], const double b[3], uint32_t col) {
        lines.push_back({float(a[0]), float(a[1]), float(a[2]), col});
        lines.push_back({float(b[0]), float(b[1]), float(b[2]), col});
    }
};

void box_lines(std::vector<EdVtx>& out, const double c[8][3], uint32_t col) {
    static const int e[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7}, {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& k : e) {
        out.push_back({float(c[k[0]][0]), float(c[k[0]][1]), float(c[k[0]][2]), col});
        out.push_back({float(c[k[1]][0]), float(c[k[1]][1]), float(c[k[1]][2]), col});
    }
}
void box_faces(Geo& g, const double c[8][3], uint32_t col) {
    static const int f[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    for (const auto& q : f) g.quad(c[q[0]], c[q[1]], c[q[2]], c[q[3]], col);
}
// corner i: bit 0 x hi, bit 1 y hi, bit 2 z hi
void static_corners(const StaticPlace& s, const Box16& b, double yaw, double out[8][3]) {
    const double p[3] = {double(s.x), double(s.y), double(s.z)};
    for (int i = 0; i < 8; ++i) {
        const double l[3] = {double((i & 1) ? b.hi[0] : b.lo[0]), double((i & 2) ? b.hi[1] : b.lo[1]),
                             double((i & 4) ? b.hi[2] : b.lo[2])};
        from_local(yaw, p, l, out[i]);
    }
}
void aabb_corners(const double lo[3], const double hi[3], double out[8][3]) {
    for (int i = 0; i < 8; ++i) {
        out[i][0] = (i & 1) ? hi[0] : lo[0];
        out[i][1] = (i & 2) ? hi[1] : lo[1];
        out[i][2] = (i & 4) ? hi[2] : lo[2];
    }
}

const uint32_t kColFloor = rgba(60, 220, 110, 44), kColGrid = rgba(90, 240, 140, 70), kColSteep = rgba(255, 150, 40, 80),
               kColLow = rgba(190, 80, 255, 96), kColWall = rgba(255, 46, 36, 112), kColWallTop = rgba(255, 110, 90, 220),
               kColStep = rgba(255, 196, 40, 118), kColBarrier = rgba(40, 220, 255, 130),
               kColBarrierTop = rgba(140, 240, 255, 230), kColStatic = rgba(255, 230, 60, 210),
               kColStaticFace = rgba(255, 230, 60, 34), kColScen = rgba(110, 160, 255, 170),
               kColHover = rgba(255, 255, 255, 235), kColSel = rgba(255, 214, 0, 255);

void build_overlay() {
    Geo g;
    Stats st;
    const double cx = g_cam.x, cz = g_cam.z, reach = g_cfg.radius * 1024.0;
    // the cells closed barriers hold
    std::unordered_map<int64_t, int> barrier;
    {
        std::vector<const uint8_t*> cells;
        std::vector<std::string> ids;
        quest_barrier_cells(&cells, &ids);
        uint8_t* rooms = tr1::rooms();
        for (size_t i = 0; i < cells.size(); ++i)
            for (int r = 0; r < static_cast<int>(g_L.rooms.size()); ++r) {
                const uint8_t* base = mem<uint8_t*>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE, tr1::ROOM_SECTORS);
                const size_t n = static_cast<size_t>(g_L.rooms[static_cast<size_t>(r)].sectors());
                if (cells[i] >= base && cells[i] < base + n * tr1::SECTOR_STRIDE) {
                    barrier[(int64_t(r) << 32) | int64_t((cells[i] - base) / tr1::SECTOR_STRIDE)] = static_cast<int>(i);
                    break;
                }
            }
    }
    static const int kDir[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int r = 0; r < static_cast<int>(g_L.rooms.size()); ++r) {
        const trmap::Room& R = g_L.rooms[static_cast<size_t>(r)];
        if (R.twin || R.sectors() <= 0) continue;
        if (R.x > cx + reach || R.z > cz + reach || R.x + R.nx * 1024 < cx - reach || R.z + R.nz * 1024 < cz - reach) continue;
        for (int xi = 0; xi < R.nx; ++xi)
            for (int zi = 0; zi < R.nz; ++zi) {
                const int k = zi + xi * R.nz;
                const size_t ks = static_cast<size_t>(k);
                const int x0 = R.x + xi * 1024, z0 = R.z + zi * 1024;
                if (std::fabs(x0 + 512 - cx) > reach || std::fabs(z0 + 512 - cz) > reach) continue;
                if (R.floor[ks] == trmap::kWall) continue;   // (walls are drawn from the open side)
                const bool hole = R.pit[ks] != trmap::kNoRoom, open_up = R.sky[ks] != trmap::kNoRoom;
                const int cy = R.ceil[ks] * trmap::kClick;
                // the floor's corners: (fx, fz) 0 / 1023
                auto fyc = [&](int fx, int fz) { return trmap::floor_y(R, k, fx, fz); };
                const int mid = fyc(512, 512);
                if (!hole) {
                    const bool low = !open_up && mid - cy < kLaraHeight;
                    const bool steep = std::abs(R.tilt_x[ks]) > 2 || std::abs(R.tilt_z[ks]) > 2;
                    const uint32_t col = low ? kColLow : steep ? kColSteep : kColFloor;
                    if (low) ++st.low;
                    if (steep) ++st.steep;
                    const double lift = -6;
                    const double a[3] = {double(x0), fyc(0, 0) + lift, double(z0)};
                    const double b[3] = {double(x0 + 1024), fyc(1023, 0) + lift, double(z0)};
                    const double c[3] = {double(x0 + 1024), fyc(1023, 1023) + lift, double(z0 + 1024)};
                    const double d[3] = {double(x0), fyc(0, 1023) + lift, double(z0 + 1024)};
                    g.quad(a, b, c, d, col);
                    g.line(a, b, kColGrid);
                    g.line(a, d, kColGrid);
                }
                for (const auto& dv : kDir) {
                    // the shared edge: my corners (e0, e1) and the neighbour's same points
                    int f0x, f0z, f1x, f1z, n0x, n0z, n1x, n1z;
                    double p0[2], p1[2], in[2];
                    if (dv[0] != 0) {
                        const int fx = dv[0] > 0 ? 1023 : 0, nfx = dv[0] > 0 ? 0 : 1023;
                        f0x = fx; f0z = 0; f1x = fx; f1z = 1023; n0x = nfx; n0z = 0; n1x = nfx; n1z = 1023;
                        const double ex = dv[0] > 0 ? x0 + 1024 : x0;
                        p0[0] = ex; p0[1] = z0; p1[0] = ex; p1[1] = z0 + 1024;
                        in[0] = -dv[0] * 6.0; in[1] = 0;
                    } else {
                        const int fz = dv[1] > 0 ? 1023 : 0, nfz = dv[1] > 0 ? 0 : 1023;
                        f0x = 0; f0z = fz; f1x = 1023; f1z = fz; n0x = 0; n0z = nfz; n1x = 1023; n1z = nfz;
                        const double ez = dv[1] > 0 ? z0 + 1024 : z0;
                        p0[0] = x0; p0[1] = ez; p1[0] = x0 + 1024; p1[1] = ez;
                        in[0] = 0; in[1] = -dv[1] * 6.0;
                    }
                    const int wx = x0 + 512 + dv[0] * 1024, wz = z0 + 512 + dv[1] * 1024;
                    // the neighbour: in this room, through a doorway into the room behind it
                    const trmap::Room* N = &R;
                    int nr = r;
                    int nk = sector_of(R, wx, wz);
                    bool blocked = nk < 0;
                    int bar = -1;
                    if (!blocked && N->floor[static_cast<size_t>(nk)] == trmap::kWall) {
                        const auto bi = barrier.find((int64_t(nr) << 32) | int64_t(nk));
                        if (bi != barrier.end()) bar = bi->second;
                        const int door = N->door[static_cast<size_t>(nk)];
                        if (bar < 0 && door >= 0 && room_at(door)) {
                            nr = door;
                            N = room_at(door);
                            nk = sector_of(*N, wx, wz);
                            blocked = nk < 0 || N->floor[static_cast<size_t>(nk)] == trmap::kWall;
                            if (nk >= 0 && blocked) {
                                const auto bj = barrier.find((int64_t(nr) << 32) | int64_t(nk));
                                if (bj != barrier.end()) bar = bj->second;
                            }
                        } else {
                            blocked = true;
                        }
                    }
                    const int y0 = fyc(f0x, f0z), y1 = fyc(f1x, f1z);
                    if (blocked) {
                        if (hole) continue;
                        const int top0 = open_up ? y0 - 1536 : std::max(cy, y0 - 1536);
                        const int top1 = open_up ? y1 - 1536 : std::max(cy, y1 - 1536);
                        const double a[3] = {p0[0] + in[0], double(y0), p0[1] + in[1]};
                        const double b[3] = {p1[0] + in[0], double(y1), p1[1] + in[1]};
                        const double c[3] = {p1[0] + in[0], double(top1), p1[1] + in[1]};
                        const double d[3] = {p0[0] + in[0], double(top0), p0[1] + in[1]};
                        g.quad(a, b, c, d, bar >= 0 ? kColBarrier : kColWall);
                        g.line(c, d, bar >= 0 ? kColBarrierTop : kColWallTop);
                        g.line(a, b, bar >= 0 ? kColBarrierTop : kColWallTop);
                        if (bar >= 0) ++st.barrier; else ++st.walls;
                        continue;
                    }
                    if (hole || N->pit[static_cast<size_t>(nk)] != trmap::kNoRoom) continue;   // (a drop: she can go down)
                    const int ny0 = trmap::floor_y(*N, nk, n0x, n0z), ny1 = trmap::floor_y(*N, nk, n1x, n1z);
                    if (y0 - ny0 > kStepUp + 8 || y1 - ny1 > kStepUp + 8) {   // the neighbour is higher: a ledge
                        const double a[3] = {p0[0] + in[0], double(y0), p0[1] + in[1]};
                        const double b[3] = {p1[0] + in[0], double(y1), p1[1] + in[1]};
                        const double c[3] = {p1[0] + in[0], double(std::min(ny1, y1)), p1[1] + in[1]};
                        const double d[3] = {p0[0] + in[0], double(std::min(ny0, y0)), p0[1] + in[1]};
                        g.quad(a, b, c, d, kColStep);
                        g.line(c, d, kColStep | 0xFF000000u);
                        ++st.steps;
                    }
                }
            }
    }
    // the static meshes she bumps into: their collision boxes (the game turns them in quarter turns)
    for (const StaticPlace& s : g_phd.places) {
        if (std::fabs(s.x - cx) > reach || std::fabs(s.z - cz) > reach) continue;
        const auto it = g_phd.info.find(s.id);
        if (it == g_phd.info.end() || (it->second.flags & 1)) continue;
        double c[8][3];
        static_corners(s, it->second.col, double(((s.rot + 0x2000) & 0xC000)), c);
        box_faces(g, c, kColStaticFace);
        box_lines(g.lines, c, kColStatic);
        ++st.statics;
    }
    // The same solids used for augmented Home furniture on the game thread.
    if (g_level == 0) {
        const unsigned mask = furniture::shown().load();
        for (const auto& b : furniture::kBoxes) {
            if (!(mask & b.part) || b.x0 > cx+reach || b.x1 < cx-reach || b.z0 > cz+reach || b.z1 < cz-reach) continue;
            const double lo[3] = {double(b.x0), double(b.top), double(b.z0)};
            const double hi[3] = {double(b.x1), double(b.floor), double(b.z1)};
            double c[8][3];
            aabb_corners(lo, hi, c);
            box_faces(g, c, kColStaticFace);
            box_lines(g.lines, c, kColStatic);
            ++st.statics;
        }
    }
    // what is only drawn (no collision of its own)
    if (g_level == 0)
        for (const Scen& s : g_scen) {
            if (!s.hd_only || std::fabs(s.pos[0] - cx) > reach || std::fabs(s.pos[2] - cz) > reach) continue;
            const double lo[3] = {s.box[0], s.box[2], s.box[4]}, hi[3] = {s.box[1], s.box[3], s.box[5]};
            double c[8][3];
            aabb_corners(lo, hi, c);
            box_lines(g.lines, c, kColScen);
            ++st.scen;
        }
    g_stats = st;
    std::lock_guard<std::mutex> lk(g_frame_mx);
    g_frame.tris.swap(g.tris);
    g_frame.lines.swap(g.lines);
    g_frame.version = ++g_geo_ver;
}

void outline(std::vector<EdVtx>& out, const Pick& p, uint32_t col) {
    double c[8][3];
    switch (p.kind) {
        case kSector: {
            const trmap::Room* R = room_at(p.room);
            if (!R) return;
            const int k = p.zi + p.xi * R->nz;
            const int x0 = R->x + p.xi * 1024, z0 = R->z + p.zi * 1024;
            double y = p.hit[1];
            if (R->floor[static_cast<size_t>(k)] != trmap::kWall) y = fy_at(*R, k, x0 + 512, z0 + 512);
            const double lo[3] = {double(x0) + 4, y - 12, double(z0) + 4}, hi[3] = {double(x0) + 1020, y - 4, double(z0) + 1020};
            aabb_corners(lo, hi, c);
            break;
        }
        case kStatic: {
            const StaticPlace& s = g_phd.places[static_cast<size_t>(p.index)];
            const auto it = g_phd.info.find(s.id);
            if (it == g_phd.info.end()) return;
            static_corners(s, it->second.vis, s.rot, c);
            break;
        }
        case kItem: {
            uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
            if (!items) return;
            uint8_t* it = items + static_cast<size_t>(p.index) * tr1::ITEM_STRIDE;
            const double x = mem<int32_t>(it, tr1::ITEM_POS_X), y = mem<int32_t>(it, tr1::ITEM_POS_Y),
                         z = mem<int32_t>(it, tr1::ITEM_POS_Z);
            const double lo[3] = {x - 300, y - 800, z - 300}, hi[3] = {x + 300, y, z + 300};
            aabb_corners(lo, hi, c);
            break;
        }
        case kScenery: {
            const Scen& s = g_scen[static_cast<size_t>(p.index)];
            const double lo[3] = {s.box[0], s.box[2], s.box[4]}, hi[3] = {s.box[1], s.box[3], s.box[5]};
            aabb_corners(lo, hi, c);
            break;
        }
        case kArea: {
            const double lo[3] = {std::min(p.a[0], p.a[2]), p.ay - 1024, std::min(p.a[1], p.a[3])};
            const double hi[3] = {std::max(p.a[0], p.a[2]), p.ay - 8, std::max(p.a[1], p.a[3])};
            aabb_corners(lo, hi, c);
            break;
        }
        default: return;
    }
    box_lines(out, c, col);
}

// ---- the request
#include "editor_placement.inl"

std::string pick_json(const Pick& p) {
    switch (p.kind) {
        case kSector: {
            const trmap::Room* R = room_at(p.room);
            if (!R) return "{}";
            const size_t k = static_cast<size_t>(p.zi + p.xi * R->nz);
            const int x0 = R->x + p.xi * 1024, z0 = R->z + p.zi * 1024;
            const bool wall = R->floor[k] == trmap::kWall;
            return fmt("{\"kind\":\"sector\",\"room\":%d,\"xi\":%d,\"zi\":%d,\"cell\":[%d,%d],\"face\":\"%s\",\"wall\":%s,"
                       "\"floor_y\":%d,\"ceiling_y\":%d,\"tilt\":[%d,%d],\"door\":%d,\"pit\":%d,\"sky\":%d,"
                       "\"world\":[%d,%d,%d,%d],\"hit\":[%d,%d,%d]}",
                       p.room, p.xi, p.zi, x0 >> 10, z0 >> 10, p.face == 0 ? "floor" : p.face == 1 ? "ceiling" : "wall",
                       wall ? "true" : "false", wall ? 0 : fy_at(*R, static_cast<int>(k), x0 + 512, z0 + 512),
                       R->ceil[k] * trmap::kClick, R->tilt_x[k], R->tilt_z[k], R->door[k],
                       R->pit[k] == trmap::kNoRoom ? -1 : R->pit[k], R->sky[k] == trmap::kNoRoom ? -1 : R->sky[k], x0, z0,
                       x0 + 1024, z0 + 1024, iround(p.hit[0]), iround(p.hit[1]), iround(p.hit[2]));
        }
        case kStatic: {
            const StaticPlace& s = g_phd.places[static_cast<size_t>(p.index)];
            const auto it = g_phd.info.find(s.id);
            std::string box = "null", col = "null";
            bool hits = false;
            if (it != g_phd.info.end()) {
                const StaticInfo& in = it->second;
                box = fmt("[%d,%d,%d,%d,%d,%d]", in.vis.lo[0], in.vis.hi[0], in.vis.lo[1], in.vis.hi[1], in.vis.lo[2], in.vis.hi[2]);
                col = fmt("[%d,%d,%d,%d,%d,%d]", in.col.lo[0], in.col.hi[0], in.col.lo[1], in.col.hi[1], in.col.lo[2], in.col.hi[2]);
                hits = !(in.flags & 1);
            }
            return fmt("{\"kind\":\"static\",\"room\":%d,\"index_in_room\":%d,\"static_id\":%d,\"pos\":[%d,%d,%d],"
                       "\"yaw\":%d,\"yaw_deg\":%.1f,\"collides\":%s,\"vis_box\":%s,\"coll_box\":%s}",
                       s.room, s.n, s.id, s.x, s.y, s.z, s.rot, s.rot * 360.0 / 65536.0, hits ? "true" : "false",
                       box.c_str(), col.c_str());
        }
        case kItem: {
            uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
            uint8_t* it = items + static_cast<size_t>(p.index) * tr1::ITEM_STRIDE;
            return fmt("{\"kind\":\"item\",\"item\":%d,\"object\":%d,\"room\":%d,\"pos\":[%d,%d,%d],\"yaw\":%d,\"lara\":%s}",
                       p.index, mem<int16_t>(it, tr1::ITEM_OBJECT), mem<int16_t>(it, tr1::ITEM_ROOM),
                       mem<int32_t>(it, tr1::ITEM_POS_X), mem<int32_t>(it, tr1::ITEM_POS_Y),
                       mem<int32_t>(it, tr1::ITEM_POS_Z), mem<uint16_t>(it, tr1::ITEM_ROT_Y),
                       it == tr1::lara_item() ? "true" : "false");
        }
        case kScenery: {
            const Scen& s = g_scen[static_cast<size_t>(p.index)];
            return fmt("{\"kind\":\"scenery\",\"placement\":%d,\"source\":%d,\"base\":%s,\"asset_id\":%s,\"room\":%d,\"pos\":[%.0f,%.0f,%.0f],"
                       "\"world_bbox\":[%.0f,%.0f,%.0f,%.0f,%.0f,%.0f],\"yaw_deg\":%.1f,\"scale\":%.3f,\"hd_only\":%s}",
                       p.index, s.source, jstr(g_recipe).c_str(), jstr(s.asset).c_str(), s.room, s.pos[0], s.pos[1], s.pos[2], s.box[0], s.box[1], s.box[2],
                       s.box[3], s.box[4], s.box[5], s.yaw, s.scale, s.hd_only ? "true" : "false");
        }
        case kArea: {
            const double x0 = std::min(p.a[0], p.a[2]), x1 = std::max(p.a[0], p.a[2]);
            const double z0 = std::min(p.a[1], p.a[3]), z1 = std::max(p.a[1], p.a[3]);
            std::string o = fmt("{\"kind\":\"area\",\"world\":[%.0f,%.0f,%.0f,%.0f],\"cells\":[%d,%d,%d,%d],\"y\":%.0f",
                                x0, z0, x1, z1, iround(x0) >> 10, iround(z0) >> 10, iround(x1) >> 10, iround(z1) >> 10,
                                p.ay);
            std::string rooms, statics, items, scen;
            for (int r = 0; r < static_cast<int>(g_L.rooms.size()); ++r) {
                const trmap::Room& R = g_L.rooms[static_cast<size_t>(r)];
                if (R.twin || R.x > x1 || R.z > z1 || R.x + R.nx * 1024 < x0 || R.z + R.nz * 1024 < z0) continue;
                rooms += (rooms.empty() ? "" : ",") + std::to_string(r);
            }
            for (size_t i = 0; i < g_phd.places.size(); ++i) {
                const StaticPlace& s = g_phd.places[i];
                if (s.x >= x0 && s.x <= x1 && s.z >= z0 && s.z <= z1)
                    statics += fmt("%s{\"room\":%d,\"index_in_room\":%d,\"static_id\":%d,\"pos\":[%d,%d,%d]}",
                                   statics.empty() ? "" : ",", s.room, s.n, s.id, s.x, s.y, s.z);
            }
            each_item([&](int i, uint8_t* it, int r) {
                const int x = mem<int32_t>(it, tr1::ITEM_POS_X), z = mem<int32_t>(it, tr1::ITEM_POS_Z);
                if (x >= x0 && x <= x1 && z >= z0 && z <= z1)
                    items += fmt("%s{\"item\":%d,\"object\":%d,\"room\":%d,\"pos\":[%d,%d,%d]}", items.empty() ? "" : ",",
                                 i, mem<int16_t>(it, tr1::ITEM_OBJECT), r, x, mem<int32_t>(it, tr1::ITEM_POS_Y), z);
            });
            if (g_level == 0)
                for (size_t i = 0; i < g_scen.size(); ++i) {
                    const Scen& s = g_scen[i];
                    if (s.pos[0] >= x0 && s.pos[0] <= x1 && s.pos[2] >= z0 && s.pos[2] <= z1)
                        scen += fmt("%s{\"placement\":%zu,\"asset_id\":%s}", scen.empty() ? "" : ",", i, jstr(s.asset).c_str());
                }
            return o + ",\"rooms\":[" + rooms + "],\"statics\":[" + statics + "],\"items\":[" + items + "],\"scenery\":[" +
                   scen + "]}";
        }
        default: return "{}";
    }
}

std::wstring new_id() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t b[64];
    swprintf_s(b, L"%04d%02d%02d-%02d%02d%02d-%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
               t.wMilliseconds);
    return b;
}

std::string camera_json() {
    return fmt("\"camera\":{\"x\":%d,\"y\":%d,\"z\":%d,\"yaw_deg\":%.1f,\"pitch_deg\":%.1f,\"room\":%d}", iround(g_cam.x),
               iround(g_cam.y), iround(g_cam.z), g_cam.yaw * 180.0 / kEdPi, g_cam.pitch * 180.0 / kEdPi, g_cam.room);
}
std::string lara_json() {
    uint8_t* lara = tr1::lara_item();
    if (!lara) return "\"lara\":null";
    return fmt("\"lara\":{\"x\":%d,\"y\":%d,\"z\":%d,\"room\":%d}", mem<int32_t>(lara, tr1::ITEM_POS_X),
               mem<int32_t>(lara, tr1::ITEM_POS_Y), mem<int32_t>(lara, tr1::ITEM_POS_Z), mem<int16_t>(lara, tr1::ITEM_ROOM));
}
void queue_shot(const std::wstring& path) {
    std::lock_guard<std::mutex> lk(g_frame_mx);
    if (g_shots.empty()) g_shots_at = GetTickCount64();
    g_shots.push_back(path);
}
// Still names something in the level as it is now (a list read back, or kept over a reload, may not).
bool pick_valid(const Pick& p) {
    switch (p.kind) {
        case kSector: {
            const trmap::Room* R = room_at(p.room);
            return R && p.xi >= 0 && p.zi >= 0 && p.xi < R->nx && p.zi < R->nz;
        }
        case kStatic: return p.index >= 0 && static_cast<size_t>(p.index) < g_phd.places.size();
        case kItem: return p.index >= 0 && p.index < 1024 && *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        case kScenery: return p.index >= 0 && static_cast<size_t>(p.index) < g_scen.size();
        case kArea: return true;
        default: return false;
    }
}

// ---- the list
std::string pick_line(const Pick& p) {
    return fmt("%d %d %d %d %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f", p.kind, p.room, p.xi, p.zi, p.face, p.index,
               p.object, p.hit[0], p.hit[1], p.hit[2], p.a[0], p.a[1], p.a[2], p.a[3], p.ay);
}
bool parse_pick(const std::string& s, Pick* p) {
    return sscanf_s(s.c_str(), "%d %d %d %d %d %d %d %lf %lf %lf %lf %lf %lf %lf %lf", &p->kind, &p->room, &p->xi, &p->zi,
                    &p->face, &p->index, &p->object, &p->hit[0], &p->hit[1], &p->hit[2], &p->a[0], &p->a[1], &p->a[2],
                    &p->a[3], &p->ay) == 15 &&
           p->kind > kNone && p->kind <= kArea;
}
void basket_save() {
    CreateDirectoryW(g_dir.c_str(), nullptr);
    CreateDirectoryW(g_basket_dir.c_str(), nullptr);
    std::string out = "# TRR editor list, one a line: pick, level, id, description, picture, json (tab-separated)\n";
    for (const Entry& e : g_basket)
        out += pick_line(e.pick) + "\t" + std::to_string(e.level) + "\t" + utf8(e.id) + "\t" + utf8(e.desc) + "\t" +
               utf8(e.shot) + "\t" + e.json + "\n";
    write_file_atomic(g_basket_dir + L"\\list.txt", out);
}
void basket_load() {
    g_basket.clear();
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_basket_dir + L"\\list.txt").c_str(), L"rb") || !f) return;
    std::string s;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0 && s.size() < (8u << 20)) s.append(b, n);
    fclose(f);
    size_t at = 0;
    while (at < s.size()) {
        size_t e = s.find('\n', at);
        if (e == std::string::npos) e = s.size();
        const std::string line = s.substr(at, e - at);
        at = e + 1;
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> col;
        size_t c = 0;
        for (int k = 0; k < 5; ++k) {
            const size_t t = line.find('\t', c);
            if (t == std::string::npos) break;
            col.push_back(line.substr(c, t - c));
            c = t + 1;
        }
        if (col.size() != 5) continue;
        col.push_back(line.substr(c));
        Entry en;
        if (!parse_pick(col[0], &en.pick)) continue;
        en.level = atoi(col[1].c_str());
        en.id = wide(col[2]);
        en.desc = wide(col[3]);
        en.shot = wide(col[4]);
        en.json = col[5];
        g_basket.push_back(en);
    }
    if (!g_basket.empty()) log("editor: %zu objects in the list from before", g_basket.size());
}
void basket_toggle(const Pick& p) {
    if (p.kind == kNone) return;
    wchar_t b[96];
    if (p.kind != kArea) {
        const auto it = std::find_if(g_basket.begin(), g_basket.end(),
                                     [&](const Entry& e) { return e.level == g_level && same(e.pick, p); });
        if (it != g_basket.end()) {
            DeleteFileW(it->shot.c_str());
            g_basket.erase(it);
            basket_save();
            swprintf_s(b, L"\uBAA9\uB85D\uC5D0\uC11C \uBE90\uC2B5\uB2C8\uB2E4 (%zu\uAC1C)", g_basket.size());
            set_status(b);
            return;
        }
    }
    Entry e;
    e.pick = p;
    e.level = g_level;
    e.id = new_id() + L"-" + std::to_wstring(++g_seq);
    e.desc = describe(p);
    e.shot = g_basket_dir + L"\\" + e.id + L".bmp";
    e.json = "{\"added\":" + jstr(utf8(e.id)) + ",\"level\":" + std::to_string(g_level) + "," + camera_json() + "," +
             lara_json() + ",\"pick\":" + pick_json(p) + "}";
    g_basket.push_back(e);
    basket_save();
    queue_shot(e.shot);
    swprintf_s(b, L"\uBAA9\uB85D\uC5D0 \uB123\uC5C8\uC2B5\uB2C8\uB2E4 (%zu\uAC1C)", g_basket.size());
    set_status(b);
}
void basket_pop(bool all) {
    if (g_basket.empty()) return;
    const size_t keep = all ? 0 : g_basket.size() - 1;
    for (size_t i = keep; i < g_basket.size(); ++i) DeleteFileW(g_basket[i].shot.c_str());
    g_basket.resize(keep);
    basket_save();
    wchar_t b[96];
    if (all) wcscpy_s(b, L"\uBAA9\uB85D\uC744 \uBE44\uC6E0\uC2B5\uB2C8\uB2E4");
    else swprintf_s(b, L"\uB9C8\uC9C0\uB9C9 \uAC83\uC744 \uBE90\uC2B5\uB2C8\uB2E4 (%zu\uAC1C)", g_basket.size());
    set_status(b);
}

void send_request(const std::wstring& prompt) {
    CreateDirectoryW(g_dir.c_str(), nullptr);
    CreateDirectoryW(g_inbox.c_str(), nullptr);
    CreateDirectoryW(g_outbox.c_str(), nullptr);
    const std::wstring id = new_id();
    const std::wstring shot = g_inbox + L"\\" + id + L".bmp";
    std::string j = "{\n";
    j += "  \"id\": " + jstr(utf8(id)) + ",\n";
    j += "  \"level\": " + std::to_string(g_level) + ",\n";
    j += "  \"prompt\": " + jstr(utf8(prompt)) + ",\n";
    j += "  " + camera_json() + ",\n";
    j += "  " + lara_json() + ",\n";
    static const char* const kMode[weather::kModes] = {"clear", "rain", "snow", "auto", "fog"};
    j += fmt("  \"weather\": {\"mode\":\"%s\",\"hour\":%.2f},\n", kMode[clampv(weather::mode(), 0, weather::kModes - 1)],
             double(weather::test_hour().load()));
    j += fmt("  \"pointer\": [%d,%d], \"window\": [%d,%d],\n", g_px.load(), g_py.load(), g_cw.load(), g_ch.load());
    j += "  \"shot\": " + jstr(utf8(shot)) + ",\n";
    j += "  \"items\": [";
    size_t n = 0;
    if (g_basket.empty() && g_hover.kind != kNone) {   // nothing listed: what the pointer is on (in the picture above)
        j += "\n    {\"n\":1,\"desc\":" + jstr(utf8(describe(g_hover))) + ",\"shot\":" + jstr(utf8(shot)) +
             ",\"entry\":{\"level\":" + std::to_string(g_level) + ",\"pick\":" + pick_json(g_hover) + "}}";
        n = 1;
    }
    for (const Entry& e : g_basket) {   // each with the picture taken when it was listed, moved next to the request
        ++n;
        std::wstring pic = g_inbox + L"\\" + id + L"_" + std::to_wstring(n) + L".bmp";
        if (!MoveFileExW(e.shot.c_str(), pic.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) pic = e.shot;
        j += std::string(n > 1 ? ",\n    " : "\n    ") + "{\"n\":" + std::to_string(n) + ",\"desc\":" + jstr(utf8(e.desc)) +
             ",\"shot\":" + jstr(utf8(pic)) + ",\"entry\":" + e.json + "}";
    }
    j += "\n  ]\n}\n";
    {
        std::lock_guard<std::mutex> lk(g_frame_mx);
        flush_pending_locked();
        g_pending_json = j;
        g_pending_path = g_inbox + L"\\" + id + L".json";
        if (g_shots.empty()) g_shots_at = GetTickCount64();
        g_shots.push_back(shot);
        g_pending_at = GetTickCount64();
    }
    g_basket.clear();
    basket_save();
    g_wait.push_back({id, GetTickCount64()});
    wchar_t b[160];
    swprintf_s(b, L"\uBCF4\uB0C4: %ls \u00B7 %zu\uAC1C (\uBAA9\uB85D\uC740 \uBE44\uC6E0\uC2B5\uB2C8\uB2E4) \u00B7 \uB2F5\uC744 \uAE30\uB2E4\uB9AC\uB294 \uC911", id.c_str(), n);
    set_status(b);
}

void poll_replies() {
    const ULONGLONG now = GetTickCount64();
    {
        std::lock_guard<std::mutex> lk(g_frame_mx);
        if (!g_pending_json.empty() && now - g_pending_at > 2000) flush_pending_locked();   // (no picture came)
        if (!g_shots.empty() && now - g_shots_at > 2000) g_shots.clear();
    }
    if (g_wait.empty() || now - g_reply_poll < 500) return;
    g_reply_poll = now;
    for (size_t i = 0; i < g_wait.size(); ++i) {
        const std::wstring path = g_outbox + L"\\" + g_wait[i].id + L".txt";
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"rb") || !f) continue;
        std::string s;
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0 && s.size() < 65536) s.append(b, n);
        fclose(f);
        if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF) s.erase(0, 3);
        std::wstring w = wide(s);
        w.erase(std::remove(w.begin(), w.end(), L'\r'), w.end());
        g_reply = w;
        g_reply_id = g_wait[i].id;
        g_wait.erase(g_wait.begin() + static_cast<long long>(i));
        set_status(L"\uB2F5\uC774 \uC654\uC2B5\uB2C8\uB2E4: " + g_reply_id);
        return;
    }
}

// ---- Lara to the floor under the pointer
using GetFloorFn = void*(__fastcall*)(int, int, int, int16_t*);
using GetHeightFn = int(__fastcall*)(void*, int, int, int);
using NewRoomFn = void(__fastcall*)(int16_t, int16_t);
bool move_lara(const Pick& p) {
    uint8_t* lara = tr1::lara_item();
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    if (!lara || !items || p.kind != kSector || p.face != 0) return false;
    const int x = iround(p.hit[0]), z = iround(p.hit[2]);
    int16_t room = static_cast<int16_t>(p.room);
    int32_t& type = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_HEIGHT_TYPE);
    uint16_t*& trig = *reinterpret_cast<uint16_t**>(g_base + tr1::RVA_TRIGGER_INDEX);
    const int32_t keep_type = type;
    uint16_t* const keep_trig = trig;
    void* f = reinterpret_cast<GetFloorFn>(g_base + tr1::RVA_GET_FLOOR)(x, iround(p.hit[1]) - 256, z, &room);
    const int h = f ? reinterpret_cast<GetHeightFn>(g_base + tr1::RVA_GET_HEIGHT)(f, x, iround(p.hit[1]) - 256, z) : tr1::NO_HEIGHT;
    type = keep_type;
    trig = keep_trig;
    if (h == tr1::NO_HEIGHT) return false;
    mem<int32_t>(lara, tr1::ITEM_POS_X) = x;
    mem<int32_t>(lara, tr1::ITEM_POS_Y) = h;
    mem<int32_t>(lara, tr1::ITEM_POS_Z) = z;
    if (room != mem<int16_t>(lara, tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
            static_cast<int16_t>((lara - items) / tr1::ITEM_STRIDE), room);
    g_lara_moved = true;
    log("editor: Lara moved to %d %d %d, room %d", x, h, z, room);
    return true;
}

// ---- on and off
std::atomic<ULONGLONG> g_switch_ms{0};   // when the editor was last switched on or off
std::atomic<bool> g_left_note{false};    // "back in the game" for a moment after it was switched off

void enter(int x, int y, int z, int tx, int ty, int tz) {
    g_cam.x = x; g_cam.y = y; g_cam.z = z;
    const double dx = tx - x, dy = ty - y, dz = tz - z;
    g_cam.yaw = std::atan2(dx, dz);
    g_cam.pitch = std::atan2(-dy, std::max(1.0, std::hypot(dx, dz)));
    g_saved_room = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_CAMERA_ROOM);
    g_saved_mode = weather::mode();
    g_saved_hour = weather::test_hour().load();
    g_hour_touched = g_mode_touched = false;
    g_lara_moved = false;
    read_level(true);
    g_cam.room = find_room(x, y, z, g_saved_room);
    if (g_cam.room < 0) g_cam.room = g_saved_room;
    g_geo_dirty = true;
    g_hover = Pick();
    {
        std::lock_guard<std::mutex> lk(g_prompt_mx);
        g_prompt_result = false;
        g_prompt_want = false;
    }
    g_px = g_cw.load() / 2;
    g_py = g_ch.load() / 2;
    g_look_dx = 0; g_look_dy = 0; g_wheel = 0;
    {
        std::lock_guard<std::mutex> lk(g_click_mx);
        g_clicks.clear();
    }
    memset(g_kprev, 1, sizeof g_kprev);   // (keys held now count from their release)
    QueryPerformanceFrequency(&g_qpc_freq);
    QueryPerformanceCounter(&g_qpc_last);
    g_tick_ms = GetTickCount64();
    g_on = true;
    g_switch_ms = GetTickCount64();
    input_gate_set(GATE_EDITOR, true);
    if (g_ui_evt) SetEvent(g_ui_evt);
    set_status(L"\uC5D0\uB514\uD130\uB97C \uCF30\uC2B5\uB2C8\uB2E4");
    log("editor: on (level %d, camera room %d)", g_level, g_cam.room);
}


void leave(const char* why) {
    g_clean_view = false;
    placement::cancel();
    g_on = false;
    g_switch_ms = GetTickCount64();
    g_left_note = true;
    input_gate_set(GATE_EDITOR, false);   // (keys held now wait for their release, gate.cpp)
    if (g_ui_evt) SetEvent(g_ui_evt);
    if (HWND pw = g_prompt_wnd.load()) PostMessageW(pw, WM_CLOSE, 0, 0);
    if (g_mode_touched) weather::set_mode(g_saved_mode);
    if (g_hour_touched) weather::test_hour().store(g_saved_hour);
    __try {
        if (uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR)) {
            *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_HOTKEY) = -1;              // no weapon hotkey left over (1-4)
            *reinterpret_cast<uint32_t*>(ifc + tr1::IFACE_HELD_MASK) = 0xFFFFFFFFu;  // keys held now wait for release
        }
        uint8_t* lara = tr1::lara_item();
        if (g_lara_moved && lara) {   // the game's camera starts again from her
            int32_t* pos = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
            int32_t* tgt = reinterpret_cast<int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
            const int32_t lx = mem<int32_t>(lara, tr1::ITEM_POS_X), ly = mem<int32_t>(lara, tr1::ITEM_POS_Y) - 768,
                          lz = mem<int32_t>(lara, tr1::ITEM_POS_Z);
            pos[0] = lx; pos[1] = ly; pos[2] = lz;
            tgt[0] = lx; tgt[1] = ly; tgt[2] = lz;
            *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = mem<int16_t>(lara, tr1::ITEM_ROOM);
        } else {
            *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = g_saved_room;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    log("editor: off (%s)", why);
}

// ---- reload in place
void back_save() {
    CreateDirectoryW(g_dir.c_str(), nullptr);
    const Back& k = g_back;
    write_file_atomic(g_dir + L"\\return.txt",
                      fmt("%d %d %.1f %.1f %.1f %.6f %.6f %.1f %d %d %d %d %d %d %d %d %d %.4f %llu\n", k.pending ? 1 : 0,
                          k.level, k.x, k.y, k.z, k.yaw, k.pitch, k.speed, k.lx, k.ly, k.lz, k.lroom, k.lrot,
                          k.overlay ? 1 : 0, k.xray ? 1 : 0, k.help ? 1 : 0, k.mode, double(k.hour), k.written));
}
unsigned long long filetime_now() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}
void back_load() {   // (a reload that a game restart cut short still comes back, within ten minutes)
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_dir + L"\\return.txt").c_str(), L"rb") || !f) return;
    char b[512] = {};
    const size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    Back k;
    int pending = 0, ov = 1, xr = 0, hp = 1;
    double hour = -2;
    if (sscanf_s(b, "%d %d %lf %lf %lf %lf %lf %lf %d %d %d %d %d %d %d %d %d %lf %llu", &pending, &k.level, &k.x, &k.y, &k.z,
                 &k.yaw, &k.pitch, &k.speed, &k.lx, &k.ly, &k.lz, &k.lroom, &k.lrot, &ov, &xr, &hp, &k.mode, &hour,
                 &k.written) != 19)
        return;
    k.pending = pending != 0 && filetime_now() - k.written < 6000000000ull;
    k.overlay = ov != 0; k.xray = xr != 0; k.help = hp != 0;
    k.hour = static_cast<float>(hour);
    g_back = k;
    if (k.pending) log("editor: a reload in place is still to finish (level %d)", k.level);
}
bool reload_in_place() {
    uint8_t* lara = tr1::lara_item();
    if (!lara || g_runner_level != g_level) return false;   // (a level not started through the wrapper: no way back)
    Back k;
    k.pending = true;
    k.level = g_level;
    k.x = g_cam.x; k.y = g_cam.y; k.z = g_cam.z; k.yaw = g_cam.yaw; k.pitch = g_cam.pitch; k.speed = g_speed;
    k.lx = mem<int32_t>(lara, tr1::ITEM_POS_X);
    k.ly = mem<int32_t>(lara, tr1::ITEM_POS_Y);
    k.lz = mem<int32_t>(lara, tr1::ITEM_POS_Z);
    k.lroom = mem<int16_t>(lara, tr1::ITEM_ROOM);
    k.lrot = mem<int16_t>(lara, tr1::ITEM_ROT_Y);
    k.overlay = g_overlay; k.xray = g_xray; k.help = g_help;
    k.mode = g_mode_touched ? weather::mode() : -1;
    k.hour = g_hour_touched ? weather::test_hour().load() : -2.f;
    k.written = filetime_now();
    g_back = k;
    back_save();
    g_reload_want = true;
    leave("reload in place");
    g_left_note = false;
    *reinterpret_cast<int32_t*>(g_base + kRvaLevelComplete) = 1;
    log("editor: reloading level %d in place", g_level);
    return true;
}
// Some frames into the level loaded again: Lara, the camera, the editor as they were.
void restore_back() {
    g_restore_frames = -1;
    Back& k = g_back;
    if (!k.pending) return;
    k.pending = false;
    back_save();
    if (*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) != k.level) return;
    uint8_t* lara = tr1::lara_item();
    uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    if (lara && items && k.lroom >= 0) {
        mem<int32_t>(lara, tr1::ITEM_POS_X) = k.lx;
        mem<int32_t>(lara, tr1::ITEM_POS_Y) = k.ly;
        mem<int32_t>(lara, tr1::ITEM_POS_Z) = k.lz;
        mem<int16_t>(lara, tr1::ITEM_ROT_Y) = static_cast<int16_t>(k.lrot);
        if (k.lroom != mem<int16_t>(lara, tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(
                static_cast<int16_t>((lara - items) / tr1::ITEM_STRIDE), static_cast<int16_t>(k.lroom));
    }
    const double cp = std::cos(k.pitch);
    enter(iround(k.x), iround(k.y), iround(k.z), iround(k.x + std::sin(k.yaw) * cp * 1024),
          iround(k.y - std::sin(k.pitch) * 1024), iround(k.z + std::cos(k.yaw) * cp * 1024));
    g_cam.x = k.x; g_cam.y = k.y; g_cam.z = k.z; g_cam.yaw = k.yaw; g_cam.pitch = k.pitch;
    g_speed = k.speed;
    g_overlay = k.overlay; g_xray = k.xray; g_help = k.help;
    if (k.mode >= 0) { weather::set_mode(k.mode); g_mode_touched = true; }
    if (k.hour > -1.5f) { weather::test_hour().store(k.hour); g_hour_touched = true; }
    g_lara_moved = true;
    set_status(L"\uB2E4\uC2DC \uBD88\uB7EC\uC654\uC2B5\uB2C8\uB2E4 (\uAC19\uC740 \uC790\uB9AC, \uACE0\uCE5C \uD30C\uC77C \uADF8\uB300\uB85C)");
    log("editor: level %d reloaded in place", k.level);
}

// ---- the HUD's text
std::wstring hud_text() {
    wchar_t b[512];
    std::wstring t;
    if (placement::active()) {
        t = placement::hud().substr(1);
        if (!g_status.empty() && GetTickCount64() - g_status_at < 4000) t += L"\n\x03" + g_status;
        return t;
    }
    static const wchar_t* const kMode[weather::kModes] = {L"\uB9D1\uC74C", L"\uBE44", L"\uB208", L"\uC790\uB3D9", L"\uC548\uAC1C"};
    const float hour = weather::test_hour().load();
    wchar_t hs[32];
    if (hour >= 0) swprintf_s(hs, L"%02d:%02d", static_cast<int>(hour), static_cast<int>((hour - std::floor(hour)) * 60));
    else wcscpy_s(hs, L"\uAC8C\uC784 \uC2DC\uACC4");
    swprintf_s(b, L"\x01\uB9F5 \uC5D0\uB514\uD130 \u00B7 ` \uB610\uB294 %ls \uCF1C\uAE30/\uB044\uAE30 \u00B7 Esc \uB044\uAE30 \u00B7 H \uB3C4\uC6C0\uB9D0%ls", g_cfg.key == VK_F8 ? L"F8" : L"\uD0A4", g_help ? L" \uC228\uAE30\uAE30" : L"");
    t += b;
    swprintf_s(b, L"\n\uBC29 %d%ls \u00B7 x %d y %d z %d \u00B7 \uC140 %d %d \u00B7 \uC18D\uB3C4 %d/\uCD08", g_cam.room, g_cam.inside ? L"" : L" (\uBC29 \uBC16)",
               iround(g_cam.x), iround(g_cam.y), iround(g_cam.z), iround(g_cam.x) >> 10, iround(g_cam.z) >> 10,
               iround(g_speed));
    t += b;
    swprintf_s(b, L"\n\uBCBD \uBCF4\uAE30 %ls (G) \u00B7 \uD22C\uC2DC %ls (X) \u00B7 \uB0A0\uC528 %ls (1-4) \u00B7 \uC2DC\uAC04 %ls ([ ] \\)", g_overlay ? L"\uCF2C" : L"\uB054",
               g_xray ? L"\uCF2C" : L"\uB054", kMode[clampv(weather::mode(), 0, weather::kModes - 1)], hs);
    t += b;
    if (g_overlay) {
        swprintf_s(b, L"\n\x02\uBCF4\uC774\uB294 \uBC94\uC704: \uBCBD %d \u00B7 \uD131 %d \u00B7 \uCC9C\uC7A5 \uB0AE\uC74C %d \u00B7 \uBBF8\uB044\uB7EC\uC9D0 %d \u00B7 \uD018\uC2A4\uD2B8 \uB9C9\uD798 %d \u00B7 \uBD80\uB52A\uD788\uB294 \uBB3C\uCCB4 %d \u00B7 \uBCF4\uC774\uAE30\uB9CC %d",
                   g_stats.walls, g_stats.steps, g_stats.low, g_stats.steep, g_stats.barrier, g_stats.statics, g_stats.scen);
        t += b;
    }
    t += L"\n\uAC00\uB9AC\uD0B4: " + describe(g_hover);
    t += placement::hud();
    if (!g_basket.empty()) {
        swprintf_s(b, L"\n\x01\uBAA9\uB85D %zu\uAC1C \u00B7 Enter \uD55C\uAEBC\uBC88\uC5D0 \uBCF4\uB0B4\uAE30 (\uAED0\uB2E4 \uCF1C\uB3C4 \uB0A8\uC544 \uC788\uC74C)", g_basket.size());
        t += b;
        const size_t from = g_basket.size() > 8 ? g_basket.size() - 8 : 0;
        if (from) {
            swprintf_s(b, L"\n  ... \uC55E\uC758 %zu\uAC1C", from);
            t += b;
        }
        for (size_t i = from; i < g_basket.size(); ++i) {
            swprintf_s(b, L"\n  %zu. ", i + 1);
            t += b + g_basket[i].desc;
        }
    }
    if (g_help) {
        t += L"\n\x02WASD \uC774\uB3D9 \u00B7 Q/E \uC544\uB798/\uC704 \u00B7 Shift \uBE60\uB974\uAC8C \u00B7 Ctrl \uCC9C\uCC9C\uD788 \u00B7 \uD720 \uC18D\uB3C4";
        t += L"\n\x02\uC624\uB978\uCABD \uBC84\uD2BC\uC744 \uB204\uB978 \uCC44 \uB9C8\uC6B0\uC2A4: \uB458\uB7EC\uBCF4\uAE30 (\uD654\uC0B4\uD45C \uD0A4\uB3C4 \uB428)";
        t += L"\n\x02\uC67C\uCABD \uD074\uB9AD \uBAA9\uB85D\uC5D0 \uB123\uAE30/\uBE7C\uAE30 \u00B7 \uB04C\uAE30 \uAD6C\uC5ED \uB123\uAE30 \u00B7 Backspace \uB9C8\uC9C0\uB9C9 \uBE7C\uAE30 \u00B7 Shift+Backspace \uBAA9\uB85D \uBE44\uC6B0\uAE30";
        t += L"\n\x02" L"Enter \uBAA9\uB85D\uC744 \uD55C\uAEBC\uBC88\uC5D0 \uC9C8\uBB38\uC73C\uB85C \uBCF4\uB0B4\uAE30 (\uBCF4\uB0B8 \uB4A4 \uBAA9\uB85D\uC740 \uBE44\uC6CC\uC9D0) \u00B7 T \uB77C\uB77C\uB97C \uAC00\uB9AC\uD0A8 \uBC14\uB2E5\uC73C\uB85C";
        t += L"\n\x02" L"Ctrl+R \uC774 \uC790\uB9AC \uADF8\uB300\uB85C \uB808\uBCA8 \uB2E4\uC2DC \uBD88\uB7EC\uC624\uAE30 (\uACE0\uCE5C \uB4A4 \uD655\uC778\uC6A9)";
        if (g_overlay)
            t += L"\n\x02\uCD08\uB85D \uC124 \uC218 \uC788\uB294 \uBC14\uB2E5 \u00B7 \uBE68\uAC15 \uBCBD \u00B7 \uC8FC\uD669 \uD131 \u00B7 \uBCF4\uB77C \uCC9C\uC7A5 \uB0AE\uC74C \u00B7 \uD558\uB298 \uD018\uC2A4\uD2B8 \uB9C9\uD798 \u00B7 \uB178\uB791 \uC0C1\uC790 \uBD80\uB52A\uD788\uB294 \uBB3C\uCCB4 \u00B7 \uD30C\uB791 \uC120 \uBCF4\uC774\uAE30\uB9CC \uD558\uB294 \uBB3C\uCCB4";
    }
    if (!g_wait.empty()) {
        swprintf_s(b, L"\n\x03\uB2F5\uC744 \uAE30\uB2E4\uB9AC\uB294 \uC911 (%zu\uAC1C, %llu\uCD08)", g_wait.size(),
                   (GetTickCount64() - g_wait.front().at) / 1000);
        t += b;
    } else if (!g_status.empty() && GetTickCount64() - g_status_at < 6000) {
        t += L"\n\x03" + g_status;
    }
    if (!g_reply.empty()) {
        t += L"\n\x01\uB2F5 (" + g_reply_id + L") \u00B7 Delete \uC9C0\uC6B0\uAE30";
        size_t s = 0;
        int lines = 0;
        while (s <= g_reply.size() && lines < 18) {
            size_t e = g_reply.find(L'\n', s);
            if (e == std::wstring::npos) e = g_reply.size();
            t += L"\n\x03" + g_reply.substr(s, e - s);
            s = e + 1;
            ++lines;
        }
    }
    return t;
}

// ---- once a frame
bool tick(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    uint8_t* lara = tr1::lara_item();
    const bool in_level = lara && !demo_running();
    if (HWND gw = game_window()) {
        RECT rc;
        if (GetClientRect(gw, &rc) && rc.right > 0 && rc.bottom > 0) {
            g_cw = rc.right;
            g_ch = rc.bottom;
        }
    }
    const bool focus = game_focused();
    // On and off: F8 ([editor] key) or ` switch, Esc switches off. A press is the key going down while the game itself
    // is in front (keys typed in other windows are theirs); a press that does nothing is logged with why it did not,
    // and makes a low beep.
    static bool recording_key=false;
    // F10 films ([editor] film_key). It was F7, which the talk in the town has too.
    const bool film=focus && !g_prompt_open.load() && !(GetAsyncKeyState(VK_MENU)&0x8000) && (GetAsyncKeyState(int(g_cfg.film_key))&0x8000)!=0;
    if (in_level && film && !recording_key && g_cfg.key!=g_cfg.film_key) editor_record_requested()=true;
    recording_key=film;
    const int fake = g_fake_press.exchange(0);
    const bool f8 = fake == 1 || (GetAsyncKeyState(static_cast<int>(g_cfg.key)) & 0x8000) != 0;
    const bool bq = fake == 2 || (g_cfg.backquote && (GetAsyncKeyState(VK_OEM_3) & 0x8000) != 0);
    const bool esc_down = fake == 3 || (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
    const bool kd = f8 || bq;
    const bool toggle = kd && !g_toggle_prev;
    const bool esc = esc_down && !g_esc_prev && g_on;
    g_toggle_prev = kd;
    g_esc_prev = esc_down;
    if (g_on && !in_level) leave("the level is no longer played");
    HWND fg = GetForegroundWindow();
    const bool prompt_front = g_prompt_open.load() && fg && editor_owns_window(fg);
    if (prompt_front && toggle && f8 && g_on) {   // (F8 leaves from the question window too; ` and Esc are its own there)
        leave("F8 in the question window");
    } else if ((toggle || esc) && (focus || fake) && !g_prompt_open.load()) {   // (keys pressed in other windows are theirs)
        const char* key_name = esc ? "Esc" : f8 ? "F8" : "`";
        const char* why = nullptr;
        if (esc && placement::active()) placement::cancel();
        else if (GetTickCount64() - g_switch_ms < 250) why = "pressed again too soon";
        else if (g_on) leave(key_name);
        else if (esc) why = nullptr;   // (Esc with the editor off is the game's)
        else if (!in_level) why = "no level is being played";
        else if (map_is_open()) why = "the map is open";
        else if (menu_is_open()) why = "a TRR menu is open";
        else if (wheel_is_open()) why = "the weapon wheel is open";
        else enter(*x, *y, *z, *tx, *ty, *tz);
        if (why) {
            log("editor: %s pressed, nothing done: %s", key_name, why);
            if (!esc) beep_async(220);
        }
    }
    if (!g_on && in_level && g_restore_frames >= 0 && ++g_restore_frames >= 8) restore_back();
    if (!g_on) return false;
    if (uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR))   // (1-4 are the editor's here)
        *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_HOTKEY) = -1;
    testctl::poll(0, nullptr);   // the test channel, while the game's own poll is held
    if (!g_on) return false;
    g_tick_ms = GetTickCount64();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double dt = g_qpc_freq.QuadPart ? double(now.QuadPart - g_qpc_last.QuadPart) / double(g_qpc_freq.QuadPart) : 0.016;
    g_qpc_last = now;
    dt = clampv(dt, 0.0, 0.1);
    const bool live = focus && !g_prompt_open.load();

    // toggles and actions
    placement::keys(live);
    if (pressed('G', live)) { g_overlay = !g_overlay; g_geo_dirty = true; }
    if (pressed('X', live)) g_xray = !g_xray;
    if (pressed('H', live)) g_help = !g_help;
    for (int i = 0; i < 4; ++i)
        if (pressed('1' + i, live)) {
            static const int kMap[4] = {weather::Clear, weather::Rain, weather::Snow, weather::kAuto};
            weather::set_mode(kMap[i]);
            g_mode_touched = true;
        }
    const bool hb = key(VK_OEM_4, live), hf = key(VK_OEM_6, live);
    if (hb || hf) {
        float h = weather::test_hour().load();
        if (h < 0) {
            const float shown = weather::state().shown.load();
            h = shown >= 0 ? shown : 12.f;
        }
        h += static_cast<float>((hf ? 2.0 : -2.0) * dt);
        while (h < 0) h += 24.f;
        while (h >= 24.f) h -= 24.f;
        weather::test_hour().store(h);
        g_hour_touched = true;
    }
    if (pressed(VK_OEM_5, live)) { weather::test_hour().store(-1.f); g_hour_touched = true; }
    if (pressed(VK_BACK, live)) basket_pop(key(VK_SHIFT, live));
    if (pressed(VK_DELETE, live)) { g_reply.clear(); g_reply_id.clear(); }
    if (pressed('T', live)) {
        const Pick p = pick_at(g_px.load(), g_py.load());
        set_status(move_lara(p) ? L"\uB77C\uB77C\uB97C \uC62E\uACBC\uC2B5\uB2C8\uB2E4 (\uC5D0\uB514\uD130\uB97C \uB098\uAC00\uBA74 \uAC70\uAE30\uC11C \uC2DC\uC791)" : L"\uBC14\uB2E5\uC744 \uAC00\uB9AC\uCF1C\uC57C \uB77C\uB77C\uB97C \uC62E\uAE38 \uC218 \uC788\uC2B5\uB2C8\uB2E4");
    }
    if (pressed('R', live) && key(VK_CONTROL, live)) {
        if (!reload_in_place()) set_status(L"\uC5EC\uAE30\uC11C\uB294 \uB2E4\uC2DC \uBD88\uB7EC\uC62C \uC218 \uC5C6\uC2B5\uB2C8\uB2E4 (\uB808\uBCA8\uC744 \uCC98\uC74C\uBD80\uD130 \uC2DC\uC791\uD574\uC57C \uD569\uB2C8\uB2E4)");
        if (!g_on) return false;
    }
    if (pressed(VK_RETURN, live) && !placement::active()) {
        std::wstring s;
        if (g_basket.empty()) {
            s = L"\uBAA9\uB85D\uC774 \uBE44\uC5B4 \uC788\uC5B4 \uAC00\uB9AC\uD0A8 \uAC83\uC744 \uBCF4\uB0C5\uB2C8\uB2E4: " + describe(g_hover);
        } else {
            wchar_t nb[64];
            swprintf_s(nb, L"\uBAA9\uB85D %zu\uAC1C\uB97C \uD55C\uAEBC\uBC88\uC5D0 \uBCF4\uB0C5\uB2C8\uB2E4: ", g_basket.size());
            s = nb;
            for (size_t i = 0; i < g_basket.size() && i < 4; ++i) s += (i ? L" / " : L"") + g_basket[i].desc;
            if (g_basket.size() > 4) s += L" ...";
        }
        std::lock_guard<std::mutex> lk(g_prompt_mx);
        g_prompt_want = true;
        g_prompt_summary = s;
        if (g_ui_evt) SetEvent(g_ui_evt);
    }
    {
        std::wstring text;
        bool got = false, sent = false;
        {
            std::lock_guard<std::mutex> lk(g_prompt_mx);
            if (g_prompt_result) {
                got = true;
                sent = g_prompt_sent;
                text = g_prompt_text;
                g_prompt_result = false;
            }
        }
        if (got && sent) send_request(text);
        else if (got) set_status(L"\uC9C8\uBB38\uC744 \uCDE8\uC18C\uD588\uC2B5\uB2C8\uB2E4");
    }

    // looking and moving
    const double rad = g_cfg.sens * kEdPi / 180.0;
    g_cam.yaw += g_look_dx.exchange(0) * rad;
    g_cam.pitch -= g_look_dy.exchange(0) * rad;
    const double turn = 1.6 * dt;
    if (key(VK_LEFT, live)) g_cam.yaw -= turn;
    if (key(VK_RIGHT, live)) g_cam.yaw += turn;
    if (key(VK_UP, live)) g_cam.pitch += turn;
    if (key(VK_DOWN, live)) g_cam.pitch -= turn;
    g_cam.pitch = clampv(g_cam.pitch, -1.55, 1.55);
    if (g_cam.yaw > kEdPi) g_cam.yaw -= 2 * kEdPi;
    if (g_cam.yaw < -kEdPi) g_cam.yaw += 2 * kEdPi;
    const int wh = g_wheel.exchange(0);
    if (wh && placement::active()) placement::turn(iround(wh / 120.0 * (key(VK_CONTROL, live) ? 1 : 15)));
    else if (wh) g_speed = clampv(g_speed * std::pow(1.25, wh / 120.0), 256.0, 131072.0);
    double f[3], rt[3], dn[3];
    basis(f, rt, dn);
    double mv[3] = {0, 0, 0};
    const double fw = (key('W', live) ? 1 : 0) - (key('S', live) ? 1 : 0);
    const double sd = (key('D', live) ? 1 : 0) - (key('A', live) ? 1 : 0);
    const double up = (key('E', live) ? 1 : 0) - (key('Q', live) ? 1 : 0);
    for (int i = 0; i < 3; ++i) mv[i] = f[i] * fw + rt[i] * sd;
    mv[1] -= up;
    const double sp = g_speed * (key(VK_SHIFT, live) ? 4.0 : 1.0) * (key(VK_CONTROL, live) ? 0.2 : 1.0) * dt;
    g_cam.x += mv[0] * sp;
    g_cam.y += mv[1] * sp;
    g_cam.z += mv[2] * sp;

    read_level(false);
    const int ex = iround(g_cam.x), ey = iround(g_cam.y), ez = iround(g_cam.z);
    const int room = find_room(ex, ey, ez, g_cam.room);
    g_cam.inside = room >= 0;
    g_cam.room = room >= 0 ? room : aerial_room(ex,ey,ez,g_cam.room);
    if (g_cam.room >= 0) *reinterpret_cast<int16_t*>(g_base + tr1::RVA_CAMERA_ROOM) = static_cast<int16_t>(g_cam.room);

    // clicks: a pick, or an area when dragged
    std::vector<Click> clicks;
    {
        std::lock_guard<std::mutex> lk(g_click_mx);
        clicks.swap(g_clicks);
    }
    for (const Click& c : clicks) {
        if (placement::active()) {
            placement::confirm(c.x1, c.y1);
            break;
        }
        if (std::abs(c.x1 - c.x0) + std::abs(c.y1 - c.y0) < 8) {
            basket_toggle(pick_at(c.x1, c.y1));
        } else {
            double a[3], b[3];
            const double yp = lara ? mem<int32_t>(lara, tr1::ITEM_POS_Y) : g_cam.y + 1024;
            if (ground_at(c.x0, c.y0, yp, a) && ground_at(c.x1, c.y1, a[1], b)) {
                Pick p;
                p.kind = kArea;
                p.a[0] = a[0]; p.a[1] = a[2]; p.a[2] = b[0]; p.a[3] = b[2];
                p.ay = std::max(a[1], b[1]);
                for (int k = 0; k < 3; ++k) p.hit[k] = (a[k] + b[k]) / 2;
                basket_toggle(p);
            }
        }
    }
    placement::target(g_px.load(), g_py.load());
    g_hover = (g_lmb.load() || placement::active()) ? Pick() : pick_at(g_px.load(), g_py.load());

    // the overlay, round the camera
    const ULONGLONG ms = GetTickCount64();
    if (g_overlay && (g_geo_dirty || std::hypot(g_cam.x - g_geo_cx, g_cam.z - g_geo_cz) > 4096 || ms - g_geo_at > 3000)) {
        build_overlay();
        g_geo_dirty = false;
        g_geo_cx = g_cam.x;
        g_geo_cz = g_cam.z;
        g_geo_at = ms;
    }
    std::vector<EdVtx> hl;
    std::vector<EdVtx> ghost;
    placement::draw(hl, ghost);
    for (const Entry& e : g_basket)
        if (e.level == g_level && pick_valid(e.pick)) outline(hl, e.pick, kColSel);
    if (g_hover.kind != kNone && !std::any_of(g_basket.begin(), g_basket.end(), [](const Entry& e) {
            return e.level == g_level && same(e.pick, g_hover);
        }))
        outline(hl, g_hover, kColHover);
    if (g_lmb.load() && !placement::active()) {   // the area being dragged
        double a[3], b[3];
        const double yp = lara ? mem<int32_t>(lara, tr1::ITEM_POS_Y) : g_cam.y + 1024;
        if (ground_at(g_drag_x.load(), g_drag_y.load(), yp, a) && ground_at(g_px.load(), g_py.load(), a[1], b)) {
            Pick p;
            p.kind = kArea;
            p.a[0] = a[0]; p.a[1] = a[2]; p.a[2] = b[0]; p.a[3] = b[2];
            p.ay = std::max(a[1], b[1]);
            outline(hl, p, kColHover);
        }
    }
    poll_replies();
    const std::wstring text = hud_text();
    {
        std::lock_guard<std::mutex> lk(g_frame_mx);
        g_frame.hl_lines.swap(hl);
        g_frame.ghost.swap(ghost);
        g_frame.overlay = g_overlay;
        g_frame.xray = g_xray;
        if (text != g_hud_text) {
            g_hud_text = text;
            ++g_hud_ver;
        }
        g_hud_dx = g_lmb.load() ? g_drag_x.load() : -1;
        g_hud_dy = g_lmb.load() ? g_drag_y.load() : -1;
    }

    // the view
    *x = ex; *y = ey; *z = ez;
    *tx = iround(g_cam.x + f[0] * 1024);
    *ty = iround(g_cam.y + f[1] * 1024);
    *tz = iround(g_cam.z + f[2] * 1024);
    return true;
}

bool tick_safe(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    __try {
        return tick(x, y, z, tx, ty, tz);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_on = false;
        log("editor: access violation; the editor is off");
        return false;
    }
}

}  // namespace

void editor_init() {
    g_cfg.enabled = cfg_int(L"editor", L"enabled", 1) != 0;
    g_cfg.key = cfg_vk(L"editor", L"key", L"F8");
    g_cfg.film_key = cfg_vk(L"editor", L"film_key", L"F10");
    if (!g_cfg.film_key) g_cfg.film_key = VK_F10;
    g_cfg.speed = clampv(cfg_int(L"editor", L"speed", 6144), 256, 131072);
    g_cfg.sens = clampv(cfg_int(L"editor", L"mouse", 12), 1, 100) / 100.0;
    g_cfg.radius = clampv(cfg_int(L"editor", L"radius", 28), 4, 96);
    g_speed = g_cfg.speed;
    g_dir = std::wstring(module_dir()) + L"\\trr_editor";
    g_inbox = g_dir + L"\\inbox";
    g_outbox = g_dir + L"\\outbox";
    g_basket_dir = g_dir + L"\\basket";
    if (!g_cfg.enabled) {
        log("editor: off ([editor] enabled=0)");
        return;
    }
    if (!g_cfg.key) g_cfg.key = VK_F8;
    g_cfg.backquote = cfg_int(L"editor", L"backquote", 1) != 0;
    CreateDirectoryW(g_dir.c_str(), nullptr);   // (its being there tells the debug watcher that ` is the editor's)
    basket_load();
    back_load();
    if (!pause_hooks_install()) log("editor: the game cannot be stopped while editing (control phase hook missing)");
    g_ui_evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_ui_thread = CreateThread(nullptr, 0, ui_thread, nullptr, 0, nullptr);
    log("editor: ready (keys 0x%X%s, Esc off; requests in %ls)", g_cfg.key, g_cfg.backquote ? " and `" : "", g_inbox.c_str());
}

bool editor_test(const char* line) {
    char op[32] = {};
    int n = 0;
    if (sscanf_s(line, "%31s%n", op, static_cast<unsigned>(sizeof op), &n) < 1) return false;
    const char* rest = line + n;
    while (*rest == ' ') ++rest;
    double a[6] = {};
    const int k = sscanf_s(rest, "%lf %lf %lf %lf %lf %lf", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]);
    if (!strcmp(op, "record")) { editor_record_requested()=true; return true; }
    if (!strcmp(op, "on")) {
        if (g_on.load() || !tr1::lara_item()) return g_on.load();
        const int32_t* p = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
        const int32_t* t = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
        enter(p[0], p[1], p[2], t[0], t[1], t[2]);
        return true;
    }
    if (!strcmp(op, "key")) {   // key f8 | bq | esc: a press, as the game in front would see it
        g_fake_press = !strcmp(rest, "esc") ? 3 : !strcmp(rest, "bq") ? 2 : 1;
        return true;
    }
    // Setup and the individual test can both request an inactive editor.
    if (!strcmp(op, "off")) { if (g_on.load()) leave("test channel"); return true; }
    if (!g_on.load()) return false;
    if (!strcmp(op, "place")) return placement::command(rest);
    if (!strcmp(op, "hold")) {   // hold <keys> <ms>: w a s d q e, + Shift, < > ^ v the arrows
        char ks[24] = {};
        int ms = 0;
        if (sscanf_s(rest, "%23s %d", ks, static_cast<unsigned>(sizeof ks), &ms) < 2 || ms <= 0) return false;
        static const char kCh[] = "wasdqe+<>^v";
        uint32_t m = 0;
        for (const char* c = ks; *c; ++c)
            if (const char* f = strchr(kCh, *c)) m |= 1u << static_cast<int>(f - kCh);
        g_fake_held = m;
        g_fake_until = GetTickCount64() + static_cast<ULONGLONG>(ms);
        log("editor: test keys %s held for %d ms from x %d y %d z %d", ks, ms, iround(g_cam.x), iround(g_cam.y),
            iround(g_cam.z));
        return true;
    }
    if (!strcmp(op, "where")) {
        log("editor: camera at x %d y %d z %d, yaw %.1f pitch %.1f, room %d", iround(g_cam.x), iround(g_cam.y),
            iround(g_cam.z), g_cam.yaw * 180.0 / kEdPi, g_cam.pitch * 180.0 / kEdPi, g_cam.room);
        return true;
    }
    if (!strcmp(op, "cam") && k >= 3) {
        g_cam.x = a[0]; g_cam.y = a[1]; g_cam.z = a[2];
        if (k >= 4) g_cam.yaw = a[3] * kEdPi / 180.0;
        if (k >= 5) g_cam.pitch = a[4] * kEdPi / 180.0;
        g_geo_dirty = true;
        return true;
    }
    if (!strcmp(op, "ptr") && k >= 2) { clamp_ptr(iround(a[0]), iround(a[1])); return true; }
    if (!strcmp(op, "click") && k >= 2) {
        std::lock_guard<std::mutex> lk(g_click_mx);
        g_clicks.push_back({iround(a[0]), iround(a[1]), iround(a[0]), iround(a[1]), strstr(rest, "add") != nullptr});
        clamp_ptr(iround(a[0]), iround(a[1]));
        return true;
    }
    if (!strcmp(op, "drag") && k >= 4) {
        std::lock_guard<std::mutex> lk(g_click_mx);
        g_clicks.push_back({iround(a[0]), iround(a[1]), iround(a[2]), iround(a[3]), false});
        clamp_ptr(iround(a[2]), iround(a[3]));
        return true;
    }
    if (!strcmp(op, "clean") && k >= 1) { g_clean_view = a[0] != 0; return true; }
    if (!strcmp(op, "overlay") && k >= 1) { g_overlay = a[0] != 0; g_geo_dirty = true; return true; }
    if (!strcmp(op, "xray") && k >= 1) { g_xray = a[0] != 0; return true; }
    if (!strcmp(op, "help") && k >= 1) { g_help = a[0] != 0; return true; }
    if (!strcmp(op, "weather") && k >= 1) { weather::set_mode(iround(a[0])); g_mode_touched = true; return true; }
    if (!strcmp(op, "hour") && k >= 1) { weather::test_hour().store(static_cast<float>(a[0])); g_hour_touched = true; return true; }
    if (!strcmp(op, "lara")) { set_status(move_lara(pick_at(g_px.load(), g_py.load())) ? L"moved" : L"no floor"); return true; }
    if (!strcmp(op, "ask")) { send_request(wide(rest)); return true; }
    if (!strcmp(op, "reload")) return reload_in_place();
    if (!strcmp(op, "pop")) { basket_pop(strstr(rest, "all") != nullptr); return true; }
    return false;
}

bool editor_active() { return g_on.load(); }
// (Only while it still ticks: should its frames stop coming, the game is not kept standing, nor its view taken.)
bool editor_holds_game() { return g_on.load() && fresh(); }
bool editor_owns_window(HWND w) { return w && w == g_prompt_wnd.load(); }

// Every drawn frame, before the draw phase (wheel.cpp draw_hook): the game's own camera only runs in the control
// phase, which the editor holds; so the editor ticks here and sets the view itself (LookAt, through camera.cpp's hook,
// which asks editor_camera).
int g_view[6] = {};
void editor_frame_tick() {
    if (!g_cfg.enabled || !g_ui_thread || !g_base) return;
    const int32_t* p = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_POS_X);
    const int32_t* t = reinterpret_cast<const int32_t*>(g_base + tr1::RVA_CAMERA_TARGET_X);
    int v[6] = {p[0], p[1], p[2], t[0], t[1], t[2]};
    if (!tick_safe(&v[0], &v[1], &v[2], &v[3], &v[4], &v[5])) return;
    memcpy(g_view, v, sizeof v);
    using LookAtFn = void(__fastcall*)(int, int, int, int, int, int, int);
    __try {
        reinterpret_cast<LookAtFn>(g_base + tr1::RVA_LOOKAT)(v[0], v[1], v[2], v[3], v[4], v[5], 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_on = false;
        log("editor: the view could not be set; the editor is off");
    }
}

bool editor_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (!g_on.load() || !fresh()) return false;
    *x = g_view[0]; *y = g_view[1]; *z = g_view[2];
    *tx = g_view[3]; *ty = g_view[4]; *tz = g_view[5];
    return true;
}

bool editor_frame(EdFrame* out, unsigned have_version) {
    if (!g_on.load() || g_clean_view.load()) return false;
    std::lock_guard<std::mutex> lk(g_frame_mx);
    if (have_version != g_frame.version) {
        out->tris = g_frame.tris;
        out->lines = g_frame.lines;
        out->version = g_frame.version;
    }
    out->hl_lines = g_frame.hl_lines;
    out->ghost = g_frame.ghost;
    out->overlay = g_frame.overlay;
    out->xray = g_frame.xray;
    return true;
}

void editor_set_proj(float sx, float sy) {
    g_proj_sx = std::fabs(sx);
    g_proj_sy = std::fabs(sy);
}

bool editor_hud(std::wstring* text, unsigned* version, int* px, int* py, int* dx, int* dy) {
    if (g_clean_view.load()) return false;
    if (!g_on.load()) {   // just switched off: a line that says so, for 2 s
        if (!g_left_note.load() || GetTickCount64() - g_switch_ms.load() > 2000) return false;
        constexpr unsigned kNoteVer = 0xFFFFFF01u;
        if (*version != kNoteVer)
            *text = L"\x01\uC5D0\uB514\uD130\uB97C \uAED0\uC2B5\uB2C8\uB2E4 \u00B7 \uAC8C\uC784\uC73C\uB85C \uB3CC\uC544\uC654\uC2B5\uB2C8\uB2E4\n\x03" L"F8 \uB610\uB294 ` \uD0A4\uB85C \uB2E4\uC2DC \uCF2D\uB2C8\uB2E4";
        *version = kNoteVer;
        *px = *py = *dx = *dy = -1;
        return true;
    }
    std::lock_guard<std::mutex> lk(g_frame_mx);
    if (*version != g_hud_ver) *text = g_hud_text;
    *version = g_hud_ver;
    *px = g_px.load();
    *py = g_py.load();
    *dx = g_hud_dx;
    *dy = g_hud_dy;
    return true;
}

bool editor_shot_wanted(std::wstring* path) {
    std::lock_guard<std::mutex> lk(g_frame_mx);
    if (g_shots.empty()) return false;
    *path = g_shots.front();
    return true;
}

void editor_shot_done(bool ok) {
    std::lock_guard<std::mutex> lk(g_frame_mx);
    if (!ok) log("editor: the screenshot was not written");
    else
        for (size_t i = 1; i < g_shots.size(); ++i) CopyFileW(g_shots[0].c_str(), g_shots[i].c_str(), FALSE);
    g_shots.clear();
    flush_pending_locked();
}

void editor_level_starting(int level) {
    g_scen_read = false;
    g_runner_level = level;
    g_level = -1000;   // (the level's files are read again: they may have been changed)
    if (g_back.pending && g_back.level == level) g_restore_frames = 0;
}

bool g_skip_film = false;
bool editor_reload_wanted() { return g_reload_want; }
bool editor_reload_take(int level) {
    if (!g_reload_want) return false;
    g_reload_want = false;
    g_skip_film = g_back.pending && g_back.level == level;
    return g_skip_film;
}

bool editor_skip_film() {
    const bool skip = g_skip_film;
    g_skip_film = false;
    return skip;
}

}  // namespace trmod
