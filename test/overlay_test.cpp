// Visual test of the menu overlay without the game: includes menu.cpp directly, shows a fake
// "game" window, opens the menu, and saves screenshots (BMP) of the region. No keyboard input is
// injected anywhere; state is driven through the internals.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <vector>

#include "../src/menu.cpp"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) { va_list ap; va_start(ap, fmt); printf("[log] "); vprintf(fmt, ap); printf("\n"); va_end(ap); }
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_INSERT; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
bool game_focused() { return true; }
void beep_async(int) {}
Mod fly_mod = {"fly", "Fly Mode (swim anywhere)", nullptr, nullptr, nullptr, nullptr, false, true};
Mod god_mod = {"god", "God Mode (infinite health)", nullptr, nullptr, nullptr, nullptr, true, true};
Mod air_mod = {"air", "Infinite Oxygen", nullptr, nullptr, nullptr, nullptr, false, true};
static bool g_test_cross = false;
bool aim_crosshair_wanted() { return g_test_cross; }
static int g_test_marker = 0;
int hit_marker() { return g_test_marker; }
void fx_overlay_init(HINSTANCE) {}
void fx_overlay_tick() {}
}  // namespace trmod

static void pump(DWORD ms) {
    DWORD end = GetTickCount() + ms;
    MSG m;
    while (GetTickCount() < end) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(5);
    }
}

static void save_bmp(const char* path, int x, int y, int w, int h) {
    HDC scr = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateCompatibleBitmap(scr, w, h);
    SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, h, scr, x, y, SRCCOPY | CAPTUREBLT);
    BITMAPINFOHEADER bi{sizeof(bi), w, -h, 1, 32, BI_RGB};
    std::vector<uint8_t> px((size_t)w * h * 4);
    GetDIBits(mem, bmp, 0, h, px.data(), reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);
    BITMAPFILEHEADER fh{0x4D42, (DWORD)(sizeof(fh) + sizeof(bi) + px.size()), 0, 0, sizeof(fh) + sizeof(bi)};
    FILE* f = fopen(path, "wb");
    fwrite(&fh, sizeof(fh), 1, f); fwrite(&bi, sizeof(bi), 1, f); fwrite(px.data(), px.size(), 1, f);
    fclose(f);
    DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, scr);
}

int wmain(int argc, wchar_t** argv) {
    SetProcessDPIAware();   // screenshots and window positions in the same (physical) pixels on scaled displays
    const char* outdir = argc > 1 ? "." : ".";
    (void)outdir;
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FakeGame";
    wc.hbrBackground = CreateSolidBrush(RGB(60, 90, 60));
    RegisterClassW(&wc);
    HWND game = CreateWindowExW(0, L"FakeGame", L"fake game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 760,
                                nullptr, nullptr, wc.hInstance, nullptr);
    pump(200);

    trmod::Mod* mods[] = {&trmod::fly_mod, &trmod::god_mod, &trmod::air_mod};
    trmod::menu_start(mods, 3);
    trmod::g_open = true;
    pump(600);

    RECT cr; GetClientRect(game, &cr);
    POINT o{0, 0}; ClientToScreen(game, &o);
    save_bmp(argc > 1 ? "overlay_a.bmp" : "overlay_a.bmp", o.x, o.y, 700, 300);
    printf("shot A saved (client origin %ld,%ld size %ldx%ld)\n", o.x, o.y, cr.right, cr.bottom);

    trmod::g_sel = 1;
    trmod::toggle(trmod::g_items[0]);  // fly ON
    trmod::toggle(trmod::g_items[1]);  // god OFF
    pump(600);
    save_bmp("overlay_b.bmp", o.x, o.y, 700, 300);
    printf("shot B saved\n");

    trmod::g_open = false;
    pump(300);
    printf("overlay visible after close: %d\n", trmod::g_shown ? 1 : 0);
    int fail = trmod::g_shown ? 1 : 0;

    // Crosshair: shown at the client centre while aim mode wants it, hidden again afterwards.
    trmod::g_test_cross = true;
    pump(300);
    const RECT xr = trmod::g_cross_rect;
    const long ccx = o.x + cr.right / 2, ccy = o.y + cr.bottom / 2;
    const bool centred = (xr.left + xr.right) / 2 == ccx && (xr.top + xr.bottom) / 2 == ccy;
    printf("crosshair shown: %d, rect %ld,%ld-%ld,%ld, client centre %ld,%ld, centred: %d\n", trmod::g_cross_shown ? 1 : 0,
           xr.left, xr.top, xr.right, xr.bottom, ccx, ccy, centred ? 1 : 0);
    save_bmp("overlay_cross.bmp", ccx - 40, ccy - 40, 80, 80);
    printf("shot C (crosshair, 80x80 around the centre) saved\n");
    if (!trmod::g_cross_shown || !centred) fail = 1;
    // Hit markers (hitfx): drawn around the cross while hit_marker() says so.
    trmod::g_test_marker = 1;
    pump(150);
    save_bmp("overlay_hit.bmp", ccx - 40, ccy - 40, 80, 80);
    const bool hit_drawn = trmod::g_marker_drawn == 1;
    trmod::g_test_marker = 2;
    pump(150);
    save_bmp("overlay_kill.bmp", ccx - 40, ccy - 40, 80, 80);
    const bool kill_drawn = trmod::g_marker_drawn == 2;
    trmod::g_test_marker = 0;
    pump(150);
    printf("hit marker drawn: %d, kill marker drawn: %d, cleared: %d (shots overlay_hit.bmp / overlay_kill.bmp)\n",
           hit_drawn ? 1 : 0, kill_drawn ? 1 : 0, trmod::g_marker_drawn == 0 ? 1 : 0);
    if (!hit_drawn || !kill_drawn || trmod::g_marker_drawn != 0) fail = 1;
    trmod::g_test_cross = false;
    pump(300);
    printf("crosshair visible after aim mode ends: %d\n", trmod::g_cross_shown ? 1 : 0);
    if (trmod::g_cross_shown) fail = 1;
    return fail;
}
