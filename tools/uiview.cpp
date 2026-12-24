// What the mod writes over the game, as pictures: every scene of uiview_scenes.inl over game pictures, for looking at a
// change without starting the game. Built by hand:
//   cl /std:c++17 /O2 /MT /EHsc /W4 tools\uiview.cpp src\quest_ui.cpp src\look.cpp src\hud.cpp src\keys.cpp /link user32.lib
//   uiview WIDTH HEIGHT ko|en keys|xbox|ps|switch OUT_FOLDER PICTURE... [only=NAME]
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/hud.h"
#include "../src/keys.h"
#include "../src/quest.h"
#include "uiio.inl"

namespace trmod {
uint8_t* g_base = nullptr;
static bool g_korean = false;
bool game_focused() { return true; }
void log(const char*, ...) {}
HWND game_window() { return nullptr; }
bool game_in_level() { return true; }
bool capture_mode() { return false; }
bool menu_is_open() { return false; }
bool map_is_open() { return false; }
void pointer_lend() {}
bool pointer_take(float*, float*, int*, int*, int*) { return false; }
bool wheel_is_open() { return false; }
bool quest_in_korean() { return g_korean; }
}
using namespace trmod;
#include "uiview_scenes.inl"

int wmain(int n, wchar_t** a) {
    if (n < 7) return 2;
    uiio::start();
    const int W = _wtoi(a[1]), H = _wtoi(a[2]);
    const bool ko = g_korean = a[3][0] == L'k';
    // The game's own table of keys, as it is when nothing has been changed (Modern).
    static uint8_t dll[tr1::RVA_IFACE_PTR + 16], iface[0x1000];
    static const int32_t modern[14][3] = {{1, 0x2B, 0x6A}, {2, 0x27, 0x6B}, {4, 0x15, 0x68}, {8, 0x18, 0x69}, {0x80, 0x0A, 0x5E}, {0x10, 0x04, 0x5C}, {0x40, 0x19, 0x5F},
        {0x20, 0x6D, 0x66}, {0x200, 0x6E, 0x65}, {0x1000, 0x09, 0x5D}, {0x80000, 0x1A, 0x75}, {0x20000000, 0x17, 0x60}, {0x40000000, 0x08, 0x64}, {0x2000000, 0x6C, 0x67}};
    memcpy(iface + tr1::IFACE_BINDINGS, modern, sizeof modern);
    memcpy(iface + tr1::IFACE_BINDINGS + sizeof modern, modern, sizeof modern);
    iface[tr1::IFACE_FLAGS] = 2;
    iface[tr1::IFACE_PAD_SCHEME] = uint8_t(a[4][0] == L'k' ? 5 : a[4][0] == L'x' ? 0 : a[4][0] == L'p' ? 1 : 3);
    *reinterpret_cast<uint8_t**>(dll + tr1::RVA_IFACE_PTR) = iface;
    g_base = dll;
    keys::tick();
    const std::wstring out = a[5];
    std::wstring only;
    std::vector<std::wstring> ground;
    for (int i = 6; i < n; ++i) if (!wcsncmp(a[i], L"only=", 5)) only = a[i] + 5; else ground.push_back(a[i]);
    double worst = 0;
    for (const Scene& s : scenes(ko)) {
        if (!only.empty() && uiio::wide(s.name) != only) continue;
        hud::say(hud::Machine, s.machine);
        hud::say(hud::Room, s.room);
        hud::keys_for(hud::Machine, s.machine_keys);
        hud::keys_for(hud::Room, s.room_keys);
        hud::note(s.note, 2);
        hud::clock(s.clock, s.medal);
        hud::panel(s.has_panel ? &s.panel : nullptr);
        hud::corner_from(s.minimap ? 1080 * .755f : 1080.f);
        hud::reading(-1);
        hud::lasting(!s.clock.empty() || s.u.watch[0]);
        if (s.near_) hud::reading(0);
        const hud::Place sheet = s.sheet_w > 0 ? hud::sheet(W, H, s.sheet_w, s.sheet_h) : hud::Place{};
        std::vector<uint32_t> px(size_t(W) * H);
        LARGE_INTEGER t0, t1, hz;
        QueryPerformanceFrequency(&hz);
        QueryPerformanceCounter(&t0);
        quest_ui_render_test(s.u, 4600, px.data(), W, H);
        QueryPerformanceCounter(&t1);
        worst = (std::max)(worst, double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart));
        uiio::Picture p(W, H, ground.empty() ? L"" : ground[size_t(s.ground) % ground.size()]);
        if (s.minimap) uiio::minimap(*p.g, W, H);
        if (sheet.w > 0) { Gdiplus::SolidBrush paper(Gdiplus::Color(255, 243, 236, 216)); p.g->FillRectangle(&paper, sheet.x, sheet.y, sheet.w, sheet.h); }
        p.over(px.data());
        p.save(out + L"\\" + uiio::wide(s.name) + L"_" + std::to_wstring(H) + (ko ? L"_ko" : L"_en") + (a[4][0] == L'k' ? L"" : std::wstring(L"_") + a[4]) + L".jpg");
    }
    printf("%.1f ms at worst\n", worst);
    return 0;
}
