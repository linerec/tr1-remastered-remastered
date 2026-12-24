// Offline test for what stands over the picture (hud.cpp, look.cpp, quest_ui.cpp): the one line of keys, long words in
// pieces, and on every scene of tools/uiview_scenes.inl, in both languages and at several sizes, that no plate stands on
// another or on the minimap, that none leaves the picture's margins, and that a window drawn only as large as it needs
// to be shows what the whole picture would.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/hud.h"
#include "../src/keys.h"
#include "../src/look.h"
#include "../src/quest.h"

namespace trmod {
uint8_t* g_base = nullptr;
static bool g_korean = false;
bool game_focused() { return false; }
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
#include "../tools/uiview_scenes.inl"

using RectF_ = Gdiplus::RectF;
static int g_bad = 0;
static void check(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_bad;
}
static uint8_t dll[tr1::RVA_IFACE_PTR + 16], iface[0x1000];
static void device(int d) {
    static const int32_t modern[14][3] = {{1, 0x2B, 0x6A}, {2, 0x27, 0x6B}, {4, 0x15, 0x68}, {8, 0x18, 0x69}, {0x80, 0x0A, 0x5E}, {0x10, 0x04, 0x5C}, {0x40, 0x19, 0x5F},
        {0x20, 0x6D, 0x66}, {0x200, 0x6E, 0x65}, {0x1000, 0x09, 0x5D}, {0x80000, 0x1A, 0x75}, {0x20000000, 0x17, 0x60}, {0x40000000, 0x08, 0x64}, {0x2000000, 0x6C, 0x67}};
    memcpy(iface + tr1::IFACE_BINDINGS, modern, sizeof modern);
    memcpy(iface + tr1::IFACE_BINDINGS + sizeof modern, modern, sizeof modern);
    iface[tr1::IFACE_FLAGS] = 2;
    iface[tr1::IFACE_PAD_SCHEME] = uint8_t(d);
    *reinterpret_cast<uint8_t**>(dll + tr1::RVA_IFACE_PTR) = iface;
    g_base = dll;
    keys::tick();
}

static void lines() {
    check(hud::token(L"E") == L"{use}" && hud::token(L"Esc") == L"{back}" && hud::token(L"0-9") == L"{0-9}" && hud::token(L"{map}") == L"{map}", "a hint's key, old and new");
    const hud::Hints box = {{L"0-9", L"Press the keys"}, {L"C", L"Coin"}, {L"Esc", L"Step out"}};
    device(5);
    check(hud::line_of(box, false, false) == L"{0-9} Press the keys      {C} Coin      {back} Step out", "the keys of a telephone box");
    device(0);
    check(hud::line_of(box, true, false) == L"{around} Choose      {use} Press      {back} Step out", "on a pad: no letters, but how to get at them");
    check(hud::line_of({{L"E", L"Answer it"}}, true, false) == L"{use} Answer it", "one that a pad has stays as it is");
    device(5);
    const std::vector<std::wstring> rows = {L"one two", L"three", L"four five six", L"seven", L"eight"};
    check(hud::piece(rows, 0, 2) == L"one two\nthree" && hud::piece(rows, .55f, 2) == L"four five six\nseven" && hud::piece(rows, 1, 2) == L"eight", "long words by pieces of two lines, as they are spoken");
    hud::say(hud::Room, {L"", L"The room", -1, 0});
    hud::say(hud::Machine, {L"", L"The telephone", 0, 0});
    check(hud::seen(hud::clock_ms()).said.words == L"The telephone", "one speaker at a time: the telephone before the room");
    hud::say(hud::Machine, {});
    check(hud::seen(hud::clock_ms()).said.words == L"The room", "and the room when it has done");
    check(!hud::seen(hud::clock_ms() + 400).speaks, "what is not said again goes away");
    hud::say(hud::Room, {});
    hud::tell(L"Not enough memory");
    hud::note(L"", 9);                                           // the machines say every tick that they have none
    const uint64_t t = hud::clock_ms();
    check(hud::seen(t + 4000).note == L"Not enough memory" && hud::seen(t + 9000).note.empty(), "what the mod tells the player stays by itself, and goes by itself");
    hud::tell(L"");
    hud::tell(L"Told while she reads");
    hud::reading(0);
    const uint64_t t2 = hud::clock_ms();
    check(hud::seen(t2).reads && !hud::seen(t2 + 400).reads, "something to read is said again or gone");
    hud::reading(0);
    (void)hud::seen(t2 + 100);
    check(hud::seen(t2 + 7000).note == L"Told while she reads", "what the mod has to tell waits until she has read");
    check(hud::is_away(t2 + 100) && !hud::is_away(t2 + 400), "and the minimap is away meanwhile");
    hud::tell(L"");
    hud::reading(-1);
}

static void look_at(int W, int H) {
    using Gdiplus::RectF;
    std::string worst;
    int over = 0, out = 0, mini = 0, empty = 0, lost = 0, read = 0, count = 0;
    double sum = 0, most = 0;
    std::string slow;
    bool seen = false;                                           // the first of each brings the fonts
    for (int ko = 0; ko < 2; ++ko) for (int d : {5, 0}) {
        g_korean = ko != 0;
        device(d);
        for (const Scene& s : scenes(ko != 0)) {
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
            const hud::Place paper = s.sheet_w > 0 ? hud::sheet(W, H, s.sheet_w, s.sheet_h) : hud::Place{};
            std::vector<uint32_t> px(size_t(W) * H);
            std::vector<RectF> plates;
            look::plates_seen = &plates;
            if (!quest_ui_render_test(s.u, 4600, px.data(), W, H)) { check(false, "drawn"); return; }
            look::plates_seen = nullptr;
            const float k = (std::min)(W / 1920.f, H / 1080.f), left = (W - 1920 * k) / 2, top = (H - 1080 * k) / 2;
            const float r = H * .11f, mx = H * .025f + r, my = H - H * .025f - r;                 // the minimap: a disc
            {   // each window as it is shown: as large as it needs, and nothing of the picture outside it
                std::vector<uint32_t> both(px.size()), part;
                for (bool bottom : {true, false}) {
                    RECT at{};
                    LARGE_INTEGER t0, t1, hz;
                    QueryPerformanceFrequency(&hz);
                    QueryPerformanceCounter(&t0);
                    quest_ui_window_test(s.u, 4600, W, H, bottom, &at, &part);
                    QueryPerformanceCounter(&t1);
                    const double ms = double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart);
                    if (seen) { sum += ms; ++count; if (ms > most) { most = ms; slow = s.name; } }
                    const int pw = at.right - at.left;
                    for (int y = at.top; y < at.bottom; ++y) for (int x = at.left; x < at.right; ++x) if (part[size_t(y - at.top) * pw + (x - at.left)] >> 24) both[size_t(y) * W + x] = 1;
                }
                for (size_t i = 0; i < px.size(); ++i) if (((px[i] >> 24) > 3) != (both[i] != 0) && (px[i] >> 24) > 3) { ++lost; worst = s.name; break; }
            }
            if (plates.empty()) { ++empty; worst = s.name; }
            if (s.sheet_w > 0) {                                 // nothing on what she reads, and all of it in the picture
                if (paper.x < 0 || paper.y < 0 || paper.x + paper.w > W || paper.y + paper.h > top + hud::kReadFoot * k + 1 || std::fabs(paper.w / paper.h - s.sheet_w / s.sheet_h) > .01f) { ++read; worst = s.name; }
                for (const RectF& a : plates) if (a.IntersectsWith(RectF(paper.x, paper.y, paper.w, paper.h))) { ++read; worst = s.name + (ko ? " ko" : " en"); }
            }
            if (s.near_) for (const RectF& a : plates) if (a.Y < top + hud::kReadFoot * k) { ++read; worst = s.name + (ko ? " ko" : " en"); }
            const int was_ = over + mini + out + read;
            for (size_t i = 0; i < plates.size(); ++i) {
                const RectF& a = plates[i];
                if (a.X < left + 20 * k || a.Y < top + 18 * k || a.GetRight() > left + 1900 * k || a.GetBottom() > top + 1062 * k) { ++out; worst = s.name; }
                const float nx = (std::max)(a.X, (std::min)(mx, a.GetRight())) - mx, ny = (std::max)(a.Y, (std::min)(my, a.GetBottom())) - my;
                if (s.minimap && nx * nx + ny * ny < r * r) { ++mini; worst = s.name + (ko ? " ko" : " en"); }
                for (size_t j = i + 1; j < plates.size(); ++j) if (a.IntersectsWith(plates[j])) { ++over; worst = s.name + (ko ? " ko" : " en"); }
            }
            if (over + mini + out + read != was_) printf("      %s %s: %d on another, %d on the minimap, %d out\n", s.name.c_str(), ko ? "ko" : "en", over, mini, out);
        }
        seen = d == 5;
    }
    char what[260];
    sprintf_s(what, "%d x %d: %d plates on another, %d on the minimap, %d out of the margins, %d scenes with none, %d windows that lose something, %d on what she reads %s", W, H, over, mini, out, empty, lost, read, worst.c_str());
    check(!over && !mini && !out && !empty && !lost && !read, what);
    printf("      a window: %.1f ms, at most %.1f (%s)\n", sum / count, most, slow.c_str());
}

// The mouse on a list: each row is where it is drawn, and only there.
static void rows() {
    for (const Scene& s : scenes(false)) {
        const int want = s.has_panel ? int(s.panel.rows.size()) : s.u.town.mode == 2 ? 5 : s.u.town.mode == 4 ? s.u.town.choices : 0;
        if (!want) continue;
        hud::panel(s.has_panel ? &s.panel : nullptr);
        hud::corner_from(1080);
        std::vector<RectF_> plates;
        std::vector<uint32_t> px;
        RECT at{};
        look::plates_seen = &plates;
        quest_ui_window_test(s.u, 4600, 3840, 2160, true, &at, &px);
        look::plates_seen = nullptr;
        int seen = 0, wrong = 0;
        float x = 0, top = 0;
        for (const auto& p : plates) if (p.X + float(at.left) > 2200) { x = p.X + float(at.left) + 60; top = p.Y + float(at.top) + 12; }      // the list's plate stands at the right
        for (int y = 0, last = -1; y < 2160; ++y) {
            const int row = quest_ui_row_at(x, float(y));
            if (row >= 0 && row != last) { wrong += row != seen; ++seen; last = row; }
        }
        // The gold bar at the left of the chosen row, as it is drawn: the mouse finds that row under it, above and below.
        const int chosen = s.has_panel ? s.panel.at : s.u.town.selected, wide = at.right - at.left, bar = int(x) - 60 + 28;
        int first = -1, last = -1;
        for (int y = at.top; y < at.bottom; ++y) {
            const uint32_t q = px[size_t(y - at.top) * wide + size_t(bar - at.left)];
            if ((q >> 24) == 255 && (q >> 16 & 255) > 225 && (q & 255) < 130) { if (y < int(top)) continue; if (first < 0) first = y; last = y; }
        }
        const bool on_it = first > 0 && last > first + 40 && quest_ui_row_at(x, float(first + 2)) == chosen && quest_ui_row_at(x, float(last - 2)) == chosen;
        char what[120];
        sprintf_s(what, "the mouse on '%s': %d rows, from the top down, the chosen one where it is drawn", s.name.c_str(), seen);
        check(seen == want && !wrong && on_it && quest_ui_row_at(300, 1000) < 0, what);
        if (!on_it) printf("      bar from %d to %d, rows there %d and %d, chosen %d\n", first, last, quest_ui_row_at(x, float(first + 2)), quest_ui_row_at(x, float(last - 2)), chosen);
    }
    hud::panel(nullptr);
    hud::Hand h;
    h.row = 2; h.moved = true; h.clicks = 1;
    hud::hand_on(h);
    h.moved = false;
    hud::hand_on(h);
    const hud::Hand a = hud::hand(), b = hud::hand();
    check(a.row == 2 && a.moved && a.clicks == 2 && b.row == 2 && !b.moved && !b.clicks, "what the mouse did is told once");
}

int main() {
    hud::still(1000);
    lines();
    rows();
    look_at(960, 540);
    look_at(1280, 720);
    look_at(1024, 768);
    look_at(1920, 1080);
    look_at(1920, 1200);
    look_at(3440, 1440);
    look_at(3840, 2160);
    printf(g_bad ? "%d FAILED\n" : "ALL PASS\n", g_bad);
    return g_bad != 0;
}
