// Visual check of fxdraw.cpp without the game: a dark window stands in for the game window, fake super weapon states
// and a fixed view are fed in, fx_overlay_tick() draws, and the screen under the window is saved as BMP files.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) { (void)fmt; }
bool game_focused() { return true; }
bool menu_is_open() { return false; }
static FxState g_state;
bool superweapon_state(FxState* out) { *out = g_state; return out->nproj > 0 || out->nblast > 0 || out->hud || out->model; }
static FxImpact g_imp[4];
static int g_nimp = 0;
int hitfx_impacts(FxImpact* out, int max) {
    int n = 0;
    for (int i = 0; i < g_nimp && n < max; ++i) out[n++] = g_imp[i];
    return n;
}
bool last_view(double eye[3], double at[3]) {   // camera 1000 up, 3000 behind the origin, looking along +z
    eye[0] = 0; eye[1] = -1000; eye[2] = -3000;
    at[0] = 0; at[1] = -1000; at[2] = 0;
    return true;
}
}  // namespace trmod

using namespace trmod;

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ERASEBKGND) {
        RECT r;
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(RGB(40, 38, 34));
        FillRect(reinterpret_cast<HDC>(w), &r, b);
        DeleteObject(b);
        // a "floor" horizon and a few posts to judge depth
        HBRUSH f = CreateSolidBrush(RGB(70, 60, 45));
        RECT fl{0, r.bottom / 2, r.right, r.bottom};
        FillRect(reinterpret_cast<HDC>(w), &fl, f);
        DeleteObject(f);
        return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

static void pump(DWORD ms) {
    const DWORD end = GetTickCount() + ms;
    MSG m;
    while (GetTickCount() < end) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        fx_overlay_tick();
        Sleep(15);
    }
}

static void save(const char* path, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    POINT o{0, 0};
    ClientToScreen(h, &o);
    HDC scr = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateCompatibleBitmap(scr, r.right, r.bottom);
    SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, r.right, r.bottom, scr, o.x, o.y, SRCCOPY);
    BITMAPINFOHEADER bi = {sizeof(bi), r.right, r.bottom, 1, 24, BI_RGB};
    const int stride = (r.right * 3 + 3) & ~3;
    char* px = new char[static_cast<size_t>(stride) * r.bottom];
    GetDIBits(mem, bmp, 0, r.bottom, px, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);
    BITMAPFILEHEADER fh = {0x4D42, static_cast<DWORD>(sizeof(fh) + sizeof(bi) + stride * r.bottom), 0, 0,
                           static_cast<DWORD>(sizeof(fh) + sizeof(bi))};
    FILE* f = nullptr;
    fopen_s(&f, path, "wb");
    if (f) { fwrite(&fh, sizeof(fh), 1, f); fwrite(&bi, sizeof(bi), 1, f); fwrite(px, stride, r.bottom, f); fclose(f); }
    delete[] px;
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, scr);
    printf("saved %s\n", path);
}

int main() {
    SetProcessDPIAware();
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const float fov = 0.629f;
    memcpy(g_base + tr1::RVA_FOV_TAN, &fov, 4);
    HINSTANCE hi = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = hi;
    wc.lpszClassName = L"FakeGame";
    RegisterClassW(&wc);
    RECT wr{0, 0, 960, 600};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    HWND h = CreateWindowExW(0, L"FakeGame", L"fake game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60,
                             wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, hi, nullptr);
    SetForegroundWindow(h);
    fx_overlay_init(hi);
    pump(200);

    const ULONGLONG now = GetTickCount64();
    // A: plasma ball in flight + panel
    g_state = FxState{};
    g_state.nproj = 1;
    FxProj& p = g_state.proj[0];
    p.kind = 1; p.visible = true; p.tick_ms = now;
    const double cur[3] = {400, -900, 2500}, prev[3] = {400, -900, 2390};
    memcpy(p.cur, cur, sizeof(cur)); memcpy(p.prev, prev, sizeof(prev));
    p.ntrail = 6;
    for (int k = 0; k < 6; ++k) { p.trail[k][0] = 400; p.trail[k][1] = -900; p.trail[k][2] = 2390 - 110.0 * k; }
    g_state.sel = 1; g_state.ammo = 9; g_state.hud = true;
    p.tick_ms = GetTickCount64();
    pump(30);
    save("fx_plasma_ball.bmp", h);

    // M: the guns in her hands (right hand 600 in front of the camera and a little right, aiming ahead-right)
    for (int sel = 1; sel <= 2; ++sel) {
        g_state = FxState{};
        g_state.model = true;
        g_state.sel = sel; g_state.ammo = 3; g_state.hud = true;
        const double hr[3] = {260, -880, -2350}, hl[3] = {300, -900, -2150};
        memcpy(g_state.hand_r, hr, sizeof(hr)); memcpy(g_state.hand_l, hl, sizeof(hl));
        g_state.fwd[0] = 0.34; g_state.fwd[1] = -0.05; g_state.fwd[2] = 0.94;
        g_state.fire_ms = GetTickCount64() - 5000;
        pump(30);
        save(sel == 1 ? "fx_model_plasma.bmp" : "fx_model_nuke.bmp", h);
    }
    // and seen from the side
    for (int sel = 1; sel <= 2; ++sel) {
        g_state = FxState{};
        g_state.model = true;
        g_state.sel = sel; g_state.ammo = 3;
        const double hr[3] = {-350, -950, -2300}, hl[3] = {-150, -950, -2300};
        memcpy(g_state.hand_r, hr, sizeof(hr)); memcpy(g_state.hand_l, hl, sizeof(hl));
        g_state.fwd[0] = 0.8; g_state.fwd[1] = -0.1; g_state.fwd[2] = -0.55;
        g_state.fire_ms = GetTickCount64() - 5000;
        pump(30);
        save(sel == 1 ? "fx_model_plasma_side.bmp" : "fx_model_nuke_side.bmp", h);
    }

    // H: hit flashes on a man-sized "enemy" 2500 ahead (8 spheres stacked like a body), at a few ages
    {
        struct Shot { int kind; int part; ULONGLONG age; const char* name; };
        const Shot shots[] = {{1, 4, 25, "fx_hit_025.bmp"}, {1, 4, 90, "fx_hit_090.bmp"}, {2, 4, 60, "fx_kill_060.bmp"},
                              {3, 7, 40, "fx_head_040.bmp"}, {4, 7, 70, "fx_headkill_070.bmp"}, {4, 7, 320, "fx_headkill_320.bmp"}};
        for (const Shot& sh : shots) {
            g_state = FxState{};
            g_nimp = 1;
            FxImpact& im = g_imp[0];
            im = FxImpact{};
            im.kind = sh.kind;
            im.seed = 12345u + sh.kind;
            im.nsph = 8;
            for (int i = 0; i < 8; ++i) {
                im.sph[i][0] = 0.0f; im.sph[i][1] = -100.0f * i - 60.0f; im.sph[i][2] = 0.0f; im.sph[i][3] = i == 7 ? 70.0f : 95.0f;
            }
            im.p[0] = 0; im.p[1] = im.sph[sh.part][1]; im.p[2] = -im.sph[sh.part][3] * 0.6;
            im.r = im.sph[sh.part][3];
            im.t0 = GetTickCount64() - sh.age + 15;
            pump(15);
            save(sh.name, h);
        }
        g_nimp = 0;
        // timing: three impacts at once (a shotgun blast), young
        for (int i = 0; i < 3; ++i) { g_imp[i] = g_imp[0]; g_imp[i].kind = 2; g_imp[i].t0 = GetTickCount64() - 40; }
        g_nimp = 3;
        LARGE_INTEGER q0, q1, q2;
        QueryPerformanceFrequency(&q0);
        QueryPerformanceCounter(&q1);
        for (int i = 0; i < 10; ++i) fx_overlay_tick();
        QueryPerformanceCounter(&q2);
        printf("3 kill flashes: %.1f ms per frame (960x600)\n", (q2.QuadPart - q1.QuadPart) * 1000.0 / q0.QuadPart / 10.0);
        g_nimp = 0;
    }

    // B: plasma burst with two tracers, 150 ms in
    g_state = FxState{};
    g_state.nblast = 1;
    FxBlast& b = g_state.blast[0];
    b.kind = 1; b.p[0] = 0; b.p[1] = -500; b.p[2] = 5000; b.from[0] = 0; b.from[1] = -650; b.from[2] = -300;
    b.ntracer = 2; b.tracer[0][0] = 1500; b.tracer[0][1] = -400; b.tracer[0][2] = 6000;
    b.tracer[1][0] = -1200; b.tracer[1][1] = -400; b.tracer[1][2] = 4000;
    g_state.sel = 1; g_state.ammo = 8; g_state.hud = true;
    b.t0 = GetTickCount64() - 150;
    pump(20);
    save("fx_plasma_burst.bmp", h);

    // C: nuke, far away, at 0.05 s, 0.9 s, 2.8 s
    const ULONGLONG ages[3] = {50, 900, 2800};
    const char* names[3] = {"fx_nuke_0050.bmp", "fx_nuke_0900.bmp", "fx_nuke_2800.bmp"};
    for (int i = 0; i < 3; ++i) {
        g_state = FxState{};
        g_state.nblast = 1;
        FxBlast& n = g_state.blast[0];
        n.kind = 2; n.p[0] = 0; n.p[1] = 0; n.p[2] = 20000;
        g_state.sel = 2; g_state.ammo = 2; g_state.hud = true;
        n.t0 = GetTickCount64() - ages[i];
        pump(20);
        save(names[i], h);
    }
    // timing of one heavy frame (nuke at 0.9 s)
    g_state.blast[0].t0 = GetTickCount64() - 900;
    LARGE_INTEGER f0, t0, t1;
    QueryPerformanceFrequency(&f0);
    QueryPerformanceCounter(&t0);
    for (int i = 0; i < 10; ++i) fx_overlay_tick();
    QueryPerformanceCounter(&t1);
    printf("nuke frame: %.1f ms (960x600)\n", (t1.QuadPart - t0.QuadPart) * 1000.0 / f0.QuadPart / 10.0);
    g_state = FxState{};
    pump(50);
    DestroyWindow(h);
    return 0;
}
