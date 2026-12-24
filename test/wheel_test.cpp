// Offline test for wheel.cpp (weapon wheel) against a fake game: the draw phase, the control phase and the hotkey
// handler are captured through install_entry_hook, the exe's input poll is a fake in the interface table,
// Inv_RequestItem is a stub at its RVA. A frame is what the game loop does: the draw phase (the fake writes the blend
// between the last two ticks and returns the ticks), then the control phase with those ticks, which does every tick:
// poll, hotkeys (through the wheel's hook), LaraControl (the wheel's pre()). The mouse hook is not installed here
// ([wheel] overlay=0); wheel_mouse_move does what it does.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <vector>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
static char g_last_log[2048];
static int g_log_after = 0, g_log_watch = 0;   // "1.5 s after it closed" / "watch: the game reads movement" lines
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vsnprintf(g_last_log, sizeof g_last_log, fmt, a);
    va_end(a);
    printf("    log: %s\n", g_last_log);
    if (strncmp(g_last_log, "wheel: 1.5 s after it closed", 28) == 0) ++g_log_after;
    if (strncmp(g_last_log, "watch: the game reads movement", 30) == 0) ++g_log_watch;
}
int cfg_int(const wchar_t*, const wchar_t* key, int def) { return wcscmp(key, L"overlay") == 0 ? 0 : def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
static uint32_t g_raw = 0;   // the input before the mods (the watch)
uint32_t raw_input_flags() { return g_raw; }
int16_t raw_input_axis(int) { return 0; }
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_MBUTTON; }
bool game_focused() { return true; }
bool menu_is_open() { return false; }
HWND game_window() { return nullptr; }
static bool g_korean = false;
bool quest_in_korean() { return g_korean; }
Mod flare_mod = {"flare", "flare", nullptr, nullptr, nullptr, nullptr, false, true};
static int g_flares = 0;
void flare_press_key() { ++g_flares; }
Mod giveall_mod = {"giveall", nullptr, nullptr, nullptr, nullptr, nullptr, false, true};
Mod weapon_mod = {"weapon", nullptr, nullptr, nullptr, nullptr, nullptr, true, true};
static int g_give_weapons = 0, g_give_items = 0;
void giveall_request(bool weapons, bool items) { g_give_weapons += weapons; g_give_items += items; }
void beep_async(int) {}
static bool g_crosshair = true;
bool crosshair_on() { return g_crosshair; }
void crosshair_set(bool on) { g_crosshair = on; }
static int g_flare_pct = 100;
int flare_brightness() { return g_flare_pct; }
void flare_set_brightness(int p) { g_flare_pct = p; }
const wchar_t* module_dir() { return L"."; }
bool map_is_open() { return false; }
static bool g_map_holds = false;   // the map (map.cpp) wants the game held (section 13)
bool map_holds_game() { return g_map_holds; }
bool menu_holds_game() { return false; }
bool editor_holds_game() { return false; }
void editor_frame_tick() {}

using ControlFn = int64_t(__fastcall*)(int, int);
using HotkeysFn = void(__fastcall*)();
using DrawFn = int(__fastcall*)();
static ControlFn g_control = nullptr;   // the wheel's hooks
static HotkeysFn g_hotkeys = nullptr;
static DrawFn g_draw = nullptr;
static int64_t __fastcall fake_control(int ticks, int demo);
static void __fastcall fake_hotkeys();
static int g_draw_ticks = 0;
constexpr int32_t kGameBlend = 77;   // what the fake exe writes as the blend between the last two ticks
static int __fastcall fake_draw() {
    memcpy(g_base + tr1::RVA_FRAME_FRAC, &kGameBlend, 4);
    return g_draw_ticks;
}
bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t, size_t stolen, void* hook, void** orig_out) {
    if (fn == g_base + tr1::RVA_DRAW_PHASE && stolen == 9 && expect[0] == 0x40 && expect[4] == 0xEC) {
        g_draw = reinterpret_cast<DrawFn>(hook);
        *orig_out = reinterpret_cast<void*>(&fake_draw);
        return true;
    }
    if (stolen != 5) return false;
    if (fn == g_base + tr1::RVA_CONTROL_PHASE && expect[0] == 0x48 && expect[4] == 0x08) {
        g_control = reinterpret_cast<ControlFn>(hook);
        *orig_out = reinterpret_cast<void*>(&fake_control);
        return true;
    }
    if (fn == g_base + tr1::RVA_HOTKEYS && expect[0] == 0x48 && expect[4] == 0x10) {
        g_hotkeys = reinterpret_cast<HotkeysFn>(hook);
        *orig_out = reinterpret_cast<void*>(&fake_hotkeys);
        return true;
    }
    return false;
}
int wheel_pick(double px, double py, int n, double dead);
void wheel_key(bool down, bool can);
bool wheel_slot(int i, int* kind, bool* have, int* count, bool* active);
void wheel_pointer(double* x, double* y);
void wheel_mouse_move(int dx, int dy);
bool wheel_test_paint(int cw, int ch, std::vector<uint32_t>* px, int* w, int* h);
int wheel_target(double px, double py);
double wheel_button_deg(int b);
int wheel_visible(int* slots);
}  // namespace trmod

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}
template <class T> static void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }
template <class T> static T get(const uint8_t* p, size_t off) { T v; memcpy(&v, p + off, sizeof(T)); return v; }

static uint8_t* g_iface = nullptr;
static int g_carried[256];
static int g_polls = 0, g_ticks_run = 0, g_control_calls = 0;
static uint32_t g_poll_flags = 0;
static int g_seen_hotkey = -1;
static uint32_t g_flags_in_pre = 0;   // the input LaraControl got (after the wheel's pre)

static int __fastcall fake_request(int obj) { return obj >= 0 && obj < 256 ? g_carried[obj] : 0; }
static uint32_t fake_poll() { ++g_polls; return g_poll_flags; }
namespace trmod {
static void __fastcall fake_hotkeys() {
    g_seen_hotkey = get<int32_t>(g_iface, tr1::IFACE_HOTKEY);
    put<int32_t>(g_iface, tr1::IFACE_HOTKEY, -1);
}
static int64_t __fastcall fake_control(int ticks, int) {
    ++g_control_calls;
    for (int i = 0; i < ticks; ++i) {
        ++g_ticks_run;
        put<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS, fake_poll());
        g_hotkeys();
        wheel_mod.pre();
        g_flags_in_pre = get<uint32_t>(g_base, tr1::RVA_INPUT_FLAGS);
    }
    return 0;
}
}  // namespace trmod

static void stub(uint32_t rva, void* fn) {
    uint8_t* p = g_base + rva;
    p[0] = 0x48; p[1] = 0xB8;
    memcpy(p + 2, &fn, 8);
    p[10] = 0xFF; p[11] = 0xE0;
}
// One pass of the game loop: draw, then the ticks the draw phase returned.
static void frame(int ticks = 1) {
    g_draw_ticks = ticks;
    const int t = g_draw();
    if (t != 0) g_control(t, 0);
}
static int32_t blend() { return get<int32_t>(g_base, tr1::RVA_FRAME_FRAC); }
static double ptr_x() { double x, y; wheel_pointer(&x, &y); return x; }
static double ptr_y() { double x, y; wheel_pointer(&x, &y); return y; }
// Point the wheel at slot k of n with the mouse and let go.
static void choose(int k, int n) {
    wheel_key(true, true);
    const double a = 2.0 * 3.14159265358979323846 * k / n;
    wheel_mouse_move(static_cast<int>(std::lround(std::sin(a) * 400)), static_cast<int>(std::lround(-std::cos(a) * 400)));
    frame();
    wheel_key(false, true);
}

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    g_iface = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_IFACE_PTR, g_iface);
    put<int32_t>(g_iface, tr1::IFACE_HOTKEY, -1);
    uint8_t* lara = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    put<uint8_t*>(g_base, tr1::RVA_LARA_ITEM_PTR, lara);
    put<int16_t>(lara, tr1::ITEM_HITPOINTS, 500);
    stub(tr1::RVA_INV_REQUEST, reinterpret_cast<void*>(&fake_request));
    // She carries everything and the Flare mod is on, so all 7 slots are on the wheel (sections 4 - 7).
    const int all_items[6] = {tr1::O_PISTOL_OPTION, tr1::O_SHOTGUN_OPTION, tr1::O_MAGNUM_OPTION, tr1::O_UZI_OPTION,
                              tr1::O_MEDI_OPTION, tr1::O_BIGMEDI_OPTION};
    for (int o : all_items) g_carried[o] = 1;
    flare_mod.on = true;

    printf("1. Start-up\n");
    check(wheel_mod.init(), "init: the hooks in place");
    check(g_control && g_hotkeys && g_draw, "draw phase, control phase and hotkeys hooked");
    check(strcmp(wheel_mod.label, "Weapon Wheel (hold MButton)") == 0, "menu label names the key");
    check(wheel_mod.on, "on by default");

    printf("2. Picking a slot from the pointer\n");
    check(wheel_pick(0, -1, 4, 0.35) == 0 && wheel_pick(1, 0, 4, 0.35) == 1 && wheel_pick(0, 1, 4, 0.35) == 2 &&
              wheel_pick(-1, 0, 4, 0.35) == 3, "4 slots: up, right, down, left (clockwise from the top)");
    check(wheel_pick(0.1, -0.2, 4, 0.35) == -1, "inside the dead zone: nothing");
    const double d29 = 29.0 * 3.14159265358979323846 / 180.0, d31 = 31.0 * 3.14159265358979323846 / 180.0;
    check(wheel_pick(std::sin(d29), -std::cos(d29), 6, 0.35) == 0 && wheel_pick(std::sin(d31), -std::cos(d31), 6, 0.35) == 1,
          "6 slots: the border between the first two is at 30 degrees");
    check(wheel_pick(-0.01, -1, 7, 0.35) == 0, "just left of the top is still the top slot");

    printf("3. Closed: the game runs as usual\n");
    frame(3);
    check(g_ticks_run == 3 && g_control_calls == 1, "all 3 ticks run");
    check(blend() == kGameBlend, "the picture is blended between ticks as the game does it");
    check(ptr_x() == 0.0 && ptr_y() == 0.0, "the pointer is in the middle");
    int vis[8];
    wheel_key(true, true);
    check(wheel_visible(vis) == 7, "she carries all of it and the Flare mod is on: all 7 slots on the wheel");
    wheel_key(false, true);

    printf("4. Open: the game stands still, the mouse moves the pointer\n");
    g_ticks_run = g_control_calls = g_polls = 0;
    wheel_key(true, true);
    check(wheel_is_open(), "the key opens it");
    wheel_mouse_move(30, 0);
    check(std::fabs(ptr_x() - 0.2) < 1e-9 && ptr_y() == 0.0, "30 pixels to the right: a fifth of the way to the rim (150)");
    wheel_mouse_move(0, -30);
    check(std::fabs(ptr_y() + 0.2) < 1e-9, "30 pixels up: the pointer goes up");
    g_poll_flags = 0x1 | tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;
    frame();
    check(g_ticks_run == 0 && g_control_calls == 0, "a frame: no tick");
    frame(0);
    check(blend() == tr1::FRAME_FRAC_LATEST,
          "from the next frame on the picture is held on the latest tick (blend 256), not blended back and forth");
    frame(0);
    check(blend() == tr1::FRAME_FRAC_LATEST, "and stays held");
    frame();
    frame();
    check(g_ticks_run == 0 && g_control_calls == 0, "two more frames: still no tick");
    for (int i = 0; i < 10; ++i) wheel_mouse_move(60, 0);
    check(std::fabs(std::sqrt(ptr_x() * ptr_x() + ptr_y() * ptr_y()) - 1.6) < 1e-9 && ptr_x() > 1.5,
          "a lot more to the right: it stops 1.6 out (room for the outer buttons)");
    frame(10);
    check(g_ticks_run == 0, "10 ticks at once: none of them runs, and none is kept for later");
    g_poll_flags = 0;
    g_control(1, 1);
    check(g_ticks_run == 1, "the title demo is never stopped (passes straight through)");
    frame();   // a frame of the level again: held

    printf("5. Letting go chooses; the game's hotkey handler gets it\n");
    wheel_key(false, true);
    check(!wheel_is_open(), "released: closed");
    const int before = g_ticks_run;
    frame();
    check(g_ticks_run == before + 1, "closed again: the game runs");
    check(blend() == tr1::FRAME_FRAC_LATEST, "the frame drawn before that first tick is still held");
    frame(0);
    check(blend() == kGameBlend, "after it: the game's own blend again");
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_MAGNUMS, "pointer to the right (slot 2 of 7) = magnums: hotkey 2 the next tick");
    frame();
    check(g_seen_hotkey == -1, "only once");
    choose(0, 7);
    frame();                                                      // the pistols are queued for the next tick...
    put<int32_t>(g_iface, tr1::IFACE_HOTKEY, tr1::HOTKEY_UZIS);   // ...but the player pressed the uzis key meanwhile
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_UZIS, "a hotkey of the player's own that same tick is not overwritten");
    frame();
    check(g_seen_hotkey == -1, "and the wheel's choice is dropped, not handed in later");
    choose(6, 7);
    frame();
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_SMALL_MEDI, "top-left (slot 6) = small medipack");
    choose(5, 7);
    frame();
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_LARGE_MEDI, "slot 5 = large medipack");

    printf("6. Cancelling\n");
    wheel_key(true, true);
    check(ptr_x() == 0.0 && ptr_y() == 0.0, "the pointer starts in the middle every time");
    wheel_mouse_move(20, 10);
    frame();
    wheel_key(false, true);
    frame();
    frame();
    check(g_seen_hotkey == -1, "let go near the middle: nothing");
    wheel_key(true, true);
    wheel_mouse_move(400, 0);
    frame();
    wheel_key(true, false);
    check(!wheel_is_open(), "the game loses focus / pauses: closed");
    frame();
    frame();
    check(g_seen_hotkey == -1, "and nothing chosen");
    wheel_key(false, true);
    wheel_key(true, false);
    check(!wheel_is_open(), "it does not open while it may not be used");
    wheel_key(false, true);
    wheel_key(true, true);
    check(wheel_is_open(), "a fresh press opens it again");
    wheel_key(true, true);
    wheel_key(false, true);

    printf("7. Flare slot\n");
    choose(4, 7);
    frame();
    check(g_flares == 1 && g_seen_hotkey == -1, "Flare mod on: the flare key action, no game hotkey");
    flare_mod.on = false;
    frame();
    wheel_key(true, true);
    const int nv = wheel_visible(vis);
    wheel_key(false, true);
    check(nv == 6 && vis[4] == 5 && vis[5] == 6, "Flare mod off: the flare slot is not on the wheel (6 slots)");
    choose(4, 6);
    frame();
    frame();
    check(g_flares == 1 && g_seen_hotkey == tr1::HOTKEY_LARGE_MEDI, "the slot after the uzis is now the large medipack");

    printf("8. What the slots show\n");
    g_carried[tr1::O_MAGNUM_OPTION] = g_carried[tr1::O_UZI_OPTION] = g_carried[tr1::O_BIGMEDI_OPTION] = 0;
    g_carried[tr1::O_PISTOL_OPTION] = 1;
    g_carried[tr1::O_SHOTGUN_OPTION] = 1;
    g_carried[tr1::O_MEDI_OPTION] = 3;
    put<int32_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_SHOTGUN_AMMO, 24);
    put<int16_t>(g_base, tr1::RVA_LARA_INFO + tr1::INFO_REQUEST_GUN, 4);
    frame();
    int kind, count;
    bool have, active;
    wheel_slot(1, &kind, &have, &count, &active);
    check(kind == 1 && have && count == 4 && active, "shotgun: carried, 24 ammo shown as 4 (as the inventory does), selected");
    wheel_slot(3, &kind, &have, &count, &active);
    check(!have, "uzis: not found yet");
    wheel_slot(6, &kind, &have, &count, &active);
    check(have && count == 3, "small medipacks: 3");
    wheel_slot(0, &kind, &have, &count, &active);
    check(have && !active, "pistols: carried, not the selected gun");
    g_carried[tr1::O_MAGNUM_OPTION] = g_carried[tr1::O_UZI_OPTION] = g_carried[tr1::O_BIGMEDI_OPTION] = 0;
    frame();
    wheel_key(true, true);
    const int n3 = wheel_visible(vis);
    check(n3 == 3 && vis[0] == 0 && vis[1] == 1 && vis[2] == 6,
          "not carried = not on the wheel: pistols, shotgun, small medipack (3 slots, a third of the ring each)");
    wheel_mouse_move(130, 75);   // 120 degrees: the second of 3
    frame();
    wheel_key(false, true);
    frame();
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_SHOTGUN, "pointing at the second of 3 slots takes the shotgun");
    choose(2, 3);
    frame();
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_SMALL_MEDI, "the third of 3 is the small medipack");
    g_carried[tr1::O_PISTOL_OPTION] = 1;
    g_carried[tr1::O_SHOTGUN_OPTION] = 0;
    g_carried[tr1::O_MEDI_OPTION] = 0;
    frame();
    wheel_key(true, true);
    check(wheel_visible(vis) == 1 && vis[0] == 0, "only the pistols: one slot, the whole ring");
    wheel_mouse_move(-80, 80);   // down-left
    frame();
    wheel_key(false, true);
    frame();
    frame();
    check(g_seen_hotkey == tr1::HOTKEY_PISTOLS, "anywhere on the ring takes them");
    g_carried[tr1::O_PISTOL_OPTION] = 0;
    frame();
    wheel_key(true, true);
    check(wheel_is_open() && wheel_visible(vis) == 0, "nothing carried: it still opens (for the outer buttons), empty");
    wheel_mouse_move(150, 0);
    frame();
    wheel_key(false, true);
    frame();
    frame();
    check(g_seen_hotkey == -1, "and the ring chooses nothing");
    wheel_key(true, true);
    check(std::fabs(wheel_button_deg(0) - 135.0) < 1e-6 && std::fabs(wheel_button_deg(1) - 225.0) < 1e-6,
          "with fewer than 2 slots the buttons sit at the bottom corners themselves");
    const bool fast0 = weapon_mod.on;
    wheel_mouse_move(170, 170);   // bottom right, 1.6 out
    frame();
    wheel_key(false, true);
    frame();
    check(weapon_mod.on == !fast0, "and work: bottom right = fast swap");
    weapon_mod.on = fast0;
    for (int o : all_items) g_carried[o] = 1;
    flare_mod.on = true;
    frame();

    printf("9. Outer buttons: fast swap, crosshair (Give Weapons / Give Items are in the cheat menu now)\n");
    wheel_key(true, true);
    check(std::fabs(wheel_button_deg(0) - 128.5714) < 1e-3 && std::fabs(wheel_button_deg(1) - 231.4286) < 1e-3,
          "7 slots: the buttons sit in the gaps nearest the two bottom corners");
    wheel_key(false, true);
    auto at = [](double deg, double r, double* x, double* y) {
        *x = std::sin(deg * 3.14159265358979323846 / 180.0) * r;
        *y = -std::cos(deg * 3.14159265358979323846 / 180.0) * r;
    };
    double bx, by;
    at(334.0, 1.5, &bx, &by);
    check(wheel_target(bx, by) == 6, "past the ring toward the top left: no button there any more, the ring slot");
    at(334.0, 1.1, &bx, &by);
    check(wheel_target(bx, by) == 6, "the same direction but not that far: the ring slot (small medipack)");
    at(51.4, 1.6, &bx, &by);
    check(wheel_target(bx, by) == 1, "all the way out toward the shotgun: still the shotgun (the button is in the gap)");
    at(44.0, 1.6, &bx, &by);
    check(wheel_target(bx, by) == 1, "17+ degrees away from a button: not the button");
    auto press = [](double deg) {
        wheel_key(true, true);
        const double a = deg * 3.14159265358979323846 / 180.0;
        wheel_mouse_move(static_cast<int>(std::lround(std::sin(a) * 400)), static_cast<int>(std::lround(-std::cos(a) * 400)));
        frame();
        wheel_key(false, true);
        frame();
    };
    const bool fast_before = weapon_mod.on;
    press(128.6);
    check(weapon_mod.on == !fast_before, "fast swap (bottom right): switched");
    press(128.6);
    check(weapon_mod.on == fast_before, "and back");
    press(231.4);
    check(!g_crosshair && weapon_mod.on == fast_before, "crosshair (bottom left): off");
    press(231.4);
    check(g_crosshair, "and on again");
    at(180.0, 1.6, &bx, &by);
    check(wheel_target(bx, by) == 3 || wheel_target(bx, by) == 4, "straight down past the ring: no button there, a slot");
    check(g_give_weapons == 0 && g_give_items == 0, "nothing on the wheel gives weapons or items away");

    printf("10. A wheel that stops answering never keeps the game stopped\n");
    check(wheel_mod.init(), "init again (hooks kept)");
    g_ticks_run = 0;
    wheel_key(true, true);
    for (int i = 0; i < 5; ++i) frame(2);
    check(g_ticks_run == 0, "open: 5 frames, no tick");
    Sleep(1100);   // no overlay tick (wheel_key) for over a second
    frame();
    check(!wheel_is_open() && g_ticks_run == 1, "no overlay tick for over a second: closed, and the game runs on");
    wheel_key(true, true);
    check(!wheel_is_open(), "the key still held does not open it again");
    wheel_key(false, true);
    wheel_key(true, true);
    check(wheel_is_open(), "a fresh press does");
    wheel_key(false, true);
    frame();

    printf("11. trr.log: the state after every use, and the watch for her not moving\n");
    for (int i = 0; i < 50; ++i) frame();
    g_log_after = 0;
    wheel_key(true, true);
    frame();
    wheel_key(false, true);   // let go in the middle: nothing chosen, still logged
    for (int i = 0; i < 44; ++i) frame();
    check(g_log_after == 0, "44 ticks after it closed: no line yet");
    frame();
    check(g_log_after == 1 && strstr(g_last_log, "guns status") && strstr(g_last_log, "held mask") &&
              strstr(g_last_log, "after the wheel closed"),
          "the 45th: one line with the keys, the game's input, Lara and her guns");
    for (int i = 0; i < 60; ++i) frame();
    check(g_log_after == 1, "and only one");
    g_log_watch = 0;
    put<int32_t>(lara, tr1::ITEM_POS_X, 1000);
    g_raw = 0x1;   // forward
    for (int i = 0; i < 44; ++i) frame();
    check(g_log_watch == 0, "told to move for 44 ticks, on the spot: no line yet");
    frame();
    check(g_log_watch == 1 && strstr(g_last_log, "Lara state"), "the 45th: a watch line with the state");
    for (int i = 0; i < 100; ++i) frame();
    check(g_log_watch == 1, "still held: no more lines");
    g_raw = 0;
    frame();
    g_raw = 0x1;
    for (int i = 0; i < 60; ++i) {
        put<int32_t>(lara, tr1::ITEM_POS_X, 1000 + i * 20);
        frame();
    }
    check(g_log_watch == 1, "let go and told again, and she runs: no line");
    g_raw = 0;
    frame();
    g_raw = 0x4;   // left: tank controls turn her on the spot
    for (int i = 0; i < 60; ++i) frame();
    check(g_log_watch == 1, "tank controls, left on the spot (turning): no line");
    put<uint8_t>(g_iface, tr1::IFACE_FLAGS, 2);   // Modern Controls: left moves her
    g_raw = 0;
    frame();
    g_raw = 0x4;
    for (int i = 0; i < 45; ++i) frame();
    check(g_log_watch == 2, "Modern Controls, left on the spot: a line");
    g_raw = 0;
    put<uint8_t>(g_iface, tr1::IFACE_FLAGS, 0);
    frame();

    printf("12. The game's Look is held back around the wheel (with Modern Controls it is a toggle)\n");
    g_poll_flags = tr1::IN_LOOK;
    frame();
    check((g_flags_in_pre & tr1::IN_LOOK) != 0, "wheel not used: Look reaches the game");
    wheel_key(true, true);
    frame();
    wheel_key(false, true);
    frame();
    check((g_flags_in_pre & tr1::IN_LOOK) == 0, "the first tick after the wheel closed: no Look (the wheel key's press)");
    bool blocked = true;
    for (int i = 0; i < 9; ++i) {
        frame();
        blocked = blocked && (g_flags_in_pre & tr1::IN_LOOK) == 0;
    }
    check(blocked, "nor for the next 9 ticks (a third of a second)");
    frame();
    check((g_flags_in_pre & tr1::IN_LOOK) != 0, "then Look works again");
    g_poll_flags = 0;
    frame();

    printf("13. The map (map.cpp) holds the game through the same hooks\n");
    g_ticks_run = 0;
    g_map_holds = true;
    frame();
    frame(2);
    check(g_ticks_run == 0, "map open: no tick runs");
    check(blend() == tr1::FRAME_FRAC_LATEST, "and the picture is held on the latest tick");
    check(game_in_level(), "a level still counts as running (the map's own 'can')");
    g_map_holds = false;
    frame();
    frame();
    check(g_ticks_run == 2 && blend() == kGameBlend, "map closed: the game runs again");
    g_control(1, 1);
    check(demo_running(), "the title demo is seen");
    frame();
    check(!demo_running(), "and its end");
    check(pause_hooks_install(), "installing the hooks again (the map's init) is harmless");

    printf("What is drawn\n");
    {   // the words of the middle inside it, whatever is chosen, in both languages; as pictures with TRR_WHEEL_BMP=<folder>
        char dir[MAX_PATH] = "";
        const bool save = GetEnvironmentVariableA("TRR_WHEEL_BMP", dir, MAX_PATH) > 0;
        g_map_holds = false;
        for (int ko = 0; ko < 2; ++ko) {
            g_korean = ko != 0;
            wheel_key(false, true);
            wheel_key(true, true);
            bool drawn = true;
            double ms = 0;
            for (int k = 0; k < 5; ++k) {
                static const int way[5][2] = {{0, 0}, {0, -120}, {120, 60}, {-120, 30}, {150, 150}};
                wheel_mouse_move(-1000, -1000);
                wheel_mouse_move(1000, 1000);
                double x, y;
                wheel_pointer(&x, &y);
                wheel_mouse_move(int(-x * 150), int(-y * 150));
                wheel_mouse_move(way[k][0], way[k][1]);
                std::vector<uint32_t> px;
                int w = 0, h = 0;
                LARGE_INTEGER t0, t1, hz;
                QueryPerformanceFrequency(&hz);
                QueryPerformanceCounter(&t0);
                drawn = drawn && wheel_test_paint(3840, 2160, &px, &w, &h) && w > 1000;
                QueryPerformanceCounter(&t1);
                ms += double(t1.QuadPart - t0.QuadPart) * 1000 / double(hz.QuadPart);
                if (!save) continue;
                char path[MAX_PATH];
                sprintf_s(path, "%s\\wheel_%s%d.bmp", dir, ko ? "ko" : "en", k);
                BITMAPFILEHEADER f = {0x4D42, DWORD(54 + px.size() * 4), 0, 0, 54};
                BITMAPINFOHEADER b = {40, w, -h, 1, 32};
                for (auto& p : px) { const uint32_t a = 255 - (p >> 24); p += (70 * a / 255) * 0x010101; }
                FILE* out = nullptr;
                if (!fopen_s(&out, path, "wb") && out) { fwrite(&f, 14, 1, out); fwrite(&b, 40, 1, out); fwrite(px.data(), 4, px.size(), out); fclose(out); }
            }
            wheel_key(false, true);
            check(drawn, ko ? "the wheel in Korean, 4K" : "the wheel in English, 4K");
            printf("    %.1f ms a picture\n", ms / 5);
        }
    }
    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
