// Offline test for wheel.cpp (weapon wheel) against a fake game: the control phase and the hotkey handler are captured
// through install_entry_hook, the exe's input poll is a fake in the interface table, Inv_RequestItem is a stub at its RVA.
// The fake control phase does what the game does every tick: poll, hotkeys (through the wheel's hook), LaraControl
// (the wheel's pre()). The mouse hook is not installed here ([wheel] overlay=0); wheel_mouse_move does what it does.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
static const wchar_t* g_slowmo_cfg = L"0.25";
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
int cfg_int(const wchar_t*, const wchar_t* key, int def) { return wcscmp(key, L"overlay") == 0 ? 0 : def; }
void cfg_str(const wchar_t*, const wchar_t* key, const wchar_t* def, wchar_t* out, int n) {
    wcscpy_s(out, n, wcscmp(key, L"slowmo") == 0 ? g_slowmo_cfg : def);
}
UINT cfg_vk(const wchar_t*, const wchar_t*, const wchar_t*) { return VK_MBUTTON; }
bool game_focused() { return true; }
bool menu_is_open() { return false; }
HWND game_window() { return nullptr; }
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

using ControlFn = int64_t(__fastcall*)(int, int);
using HotkeysFn = void(__fastcall*)();
static ControlFn g_control = nullptr;   // the wheel's hooks
static HotkeysFn g_hotkeys = nullptr;
static int64_t __fastcall fake_control(int ticks, int demo);
static void __fastcall fake_hotkeys();
bool install_entry_hook(uint8_t* fn, const uint8_t* expect, size_t, size_t stolen, void* hook, void** orig_out) {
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
int wheel_target(double px, double py);
double wheel_button_deg(int b);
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
static void frame(int ticks = 1) { g_control(ticks, 0); }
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

    printf("1. Start-up\n");
    check(wheel_mod.init(), "init: both hooks in place");
    check(g_control && g_hotkeys, "control phase and hotkeys hooked");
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
    check(ptr_x() == 0.0 && ptr_y() == 0.0, "the pointer is in the middle");

    printf("4. Open: a quarter of the speed, the mouse moves the pointer\n");
    g_ticks_run = g_control_calls = g_polls = 0;
    wheel_key(true, true);
    check(wheel_is_open(), "the key opens it");
    wheel_mouse_move(30, 0);
    check(std::fabs(ptr_x() - 0.2) < 1e-9 && ptr_y() == 0.0, "30 pixels to the right: a fifth of the way to the rim (150)");
    wheel_mouse_move(0, -30);
    check(std::fabs(ptr_y() + 0.2) < 1e-9, "30 pixels up: the pointer goes up");
    g_poll_flags = 0x1 | tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;
    frame();
    check(g_ticks_run == 0 && g_control_calls == 0, "a frame with 1 tick at 0.25 speed: no tick");
    frame();
    frame();
    check(g_ticks_run == 0, "two more frames: still no tick");
    frame();
    check(g_ticks_run == 1 && g_control_calls == 1, "the fourth frame runs one tick");
    check(g_flags_in_pre == 0x1, "during that tick fire / action are held back, movement passes");
    for (int i = 0; i < 10; ++i) wheel_mouse_move(60, 0);
    check(std::fabs(std::sqrt(ptr_x() * ptr_x() + ptr_y() * ptr_y()) - 1.6) < 1e-9 && ptr_x() > 1.5,
          "a lot more to the right: it stops 1.6 out (room for the outer buttons)");
    const int run_before = g_ticks_run;
    frame(10);
    check(g_ticks_run == run_before + 2 || g_ticks_run == run_before + 3,
          "10 ticks at once: 2 or 3 of them run (the remainder carries over)");
    g_poll_flags = 0;
    frame(2);
    const int demo_before = g_ticks_run;
    g_control(1, 1);
    check(g_ticks_run == demo_before + 1, "the title demo is never slowed (passes straight through)");

    printf("5. Letting go chooses; the game's hotkey handler gets it\n");
    wheel_key(false, true);
    check(!wheel_is_open(), "released: closed");
    const int before = g_ticks_run;
    frame();
    check(g_ticks_run == before + 1, "closed again: full speed");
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
    flare_mod.on = true;
    choose(4, 7);
    frame();
    check(g_flares == 1 && g_seen_hotkey == -1, "Flare mod on: the flare key action, no game hotkey");
    flare_mod.on = false;
    choose(4, 7);
    frame();
    check(g_flares == 1, "Flare mod off: nothing");

    printf("8. What the slots show\n");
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

    printf("9. Outer buttons: give weapons, give items, fast swap, crosshair\n");
    check(std::fabs(wheel_button_deg(0) - 334.2857) < 1e-3 && std::fabs(wheel_button_deg(1) - 25.7143) < 1e-3 &&
              std::fabs(wheel_button_deg(2) - 128.5714) < 1e-3 && std::fabs(wheel_button_deg(3) - 231.4286) < 1e-3,
          "7 slots: the buttons sit in the gaps nearest the four corners");
    auto at = [](double deg, double r, double* x, double* y) {
        *x = std::sin(deg * 3.14159265358979323846 / 180.0) * r;
        *y = -std::cos(deg * 3.14159265358979323846 / 180.0) * r;
    };
    double bx, by;
    at(334.0, 1.5, &bx, &by);
    check(wheel_target(bx, by) == 100, "past the ring toward the top-left gap: give weapons");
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
    press(334.3);
    check(g_give_weapons == 1 && g_give_items == 0, "give weapons: one request for the weapons");
    press(25.7);
    check(g_give_weapons == 1 && g_give_items == 1, "give items: one request for the items");
    check(g_seen_hotkey == -1, "no game hotkey for them");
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
    giveall_mod.available = false;
    press(334.3);
    check(g_give_weapons == 1, "Give Everything switched off in trr.ini: the button does nothing");
    giveall_mod.available = true;

    printf("10. slowmo=0 stops the game while it is open\n");
    g_slowmo_cfg = L"0";
    check(wheel_mod.init(), "init again (hooks kept)");
    g_ticks_run = 0;
    wheel_key(true, true);
    for (int i = 0; i < 5; ++i) frame(2);
    check(g_ticks_run == 0, "5 frames: no tick");
    wheel_key(false, true);
    frame();
    check(g_ticks_run == 1, "closed: ticks again");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
