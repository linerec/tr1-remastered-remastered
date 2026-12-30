// Input gate: the game's input poll (the exe's IFACE_POLL in the interface table, game_tr1.h) is wrapped. Every loop of
// the game that reads the keyboard and the pad calls it: the levels (the control phase 0x8CF0), the title screen and
// the ring inventory (0x189E0, 0x1B7B0), the statistics screens (0x1A230), the demos (0x5FB0). While a TRR screen that
// takes the keyboard is open (the menus, the map) the game reads no input at all: the poll still runs (it keeps the
// game's own state), but its flags are dropped, the movement axes and this poll's mouse movement are zeroed, the camera
// fields the mouse turns inside the poll are put back, and a game hotkey (1-4, medipacks) is forgotten. When the last
// screen closes, every input still held at the first poll after it is ignored until let go, so the keys pressed in a
// TRR menu never reach the game (Enter there no longer also chooses on the title ring, Esc no longer opens the
// inventory), even when the menu closes before the game polls again.
#include <intrin.h>

#include <cstring>

#include "common.h"
#include "engine.h"
#include "gaze.h"
#include "keys.h"
#include "test_guard.h"
#include "dagger_play.h" // DAGGER play
#include "parlour.h" // VENICE parlour
#include "chamber.h" // JOY chamber
#include "testctl.h"
#include "strip_link.h" // JOY strip
#include "home_stability.h"
#include "dagger_door.h" // DAGGER door

namespace trmod {
namespace tr1 = both;

namespace {

using PollFn = uint32_t(__fastcall*)(void* block, int demo);
PollFn volatile g_orig = nullptr;
volatile LONG g_sources = 0;   // GATE_* bits of what is open
volatile LONG g_let = 0;       // input that may go on through the opening gate: she walks out of a talk
volatile LONG g_pass = 0, g_look = 0;   // input_gate_pass()
volatile LONG g_rearm = 0;     // the last screen closed: hold back what the next poll still sees
uint32_t g_held = 0;           // game thread: input held back until it is let go
volatile LONG g_shut = 0;      // what the game read while shut, since input_gate_take_shut()
volatile LONG g_shut_x = 0, g_shut_y = 0;   // the mouse of the same polls, input_gate_mouse()
volatile ULONGLONG g_last_poll_ms = 0;
volatile uint32_t g_last_caller = 0;   // the return address of the last poll, as an offset in the game DLL
bool g_logged = false;
ULONGLONG g_camera_until = 0;

// The poll's block (RVA_INPUT_AXES, game_tr1.h): axes int16 x2 at +0, the camera fields the mouse turns at +4..+0x11,
// this poll's mouse movement int32 at +0x24 / +0x28.
constexpr size_t kCamFrom = 4, kCamTo = 0x12, kMouseX = 0x24, kMouseY = 0x28;

volatile LONG g_mute = 0;      // a stage is being loaded beside the live one: its poll is not the player's

uint32_t __fastcall poll_hook(void* block, int demo) {
    if (eng::three() && !eng::active_three()) return g_orig ? g_orig(block, demo) : 0;
    if (g_mute) return 0;
    g_last_poll_ms = GetTickCount64();
    g_last_caller = eng::offset_of(reinterpret_cast<uintptr_t>(_ReturnAddress()));
    const PollFn orig = g_orig;
    const bool shut = g_sources != 0;
    const bool camera = g_last_poll_ms < g_camera_until;
    uint8_t* b = static_cast<uint8_t*>(block);
    uint8_t cam[kCamTo - kCamFrom];
    if ((shut || camera) && b) memcpy(cam, b + kCamFrom, sizeof cam);
    // Observe only the game's graphics bit, on both sides of its input
    // callback. The test channel runs afterwards; no desktop key sampling.
    const bool home=g_base && !eng::two() && !eng::three() && *reinterpret_cast<const int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)==0;
    auto hd=[]() {
        const auto* p=*reinterpret_cast<const uint8_t* const*>(g_base+tr1::RVA_IFACE_PTR);
        return p ? int(p[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) : -1;
    };
    const int before=home ? hd() : -1;
    int16_t look[2] = {}; if (b) { memcpy(look, b + 4, 2); memcpy(look + 1, b + 12, 2); }
    uint32_t f = orig ? orig(block, demo) : 0;
    if (b && !shut && !camera) gaze::poll(block, look[0], look[1]); else gaze::rest();
    if (testctl::background_window()) {
        // A test in a window nobody plays in. The game asks the keyboard itself, not its window: what somebody types elsewhere on
        // this PC walked Lara about and ended the level (22 December, 23:37). Only the test channel moves her.
        f = 0;
        if (b) {
            memset(b, 0, 4);
            *reinterpret_cast<int32_t*>(b + kMouseX) = 0;
            *reinterpret_cast<int32_t*>(b + kMouseY) = 0;
        }
        if (g_base)
            if (uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR)) *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_HOTKEY) = -1;
    }
    if (home) {
        stable::home_hd().before.store(before,std::memory_order_relaxed);
        stable::home_hd().after.store(hd(),std::memory_order_relaxed);
    }
    if (camera && b) {
        memcpy(b + kCamFrom, cam, sizeof cam);
        *reinterpret_cast<int32_t*>(b + kMouseX) = 0;
        *reinterpret_cast<int32_t*>(b + kMouseY) = 0;
    }
    if (shut) {
        const uint32_t pass = g_sources == GATE_TOWN ? static_cast<uint32_t>(g_pass) : 0u;
        const bool look = pass && g_look;
        g_held = (g_held | f) & ~pass;
        InterlockedOr(&g_shut, static_cast<LONG>(f));
        if (b && g_sources == door::gate) memset(b, 0, 4); // DAGGER door: keep mouse orbit over the glass
        else if (b && !look) {
            memcpy(b + kCamFrom, cam, sizeof cam);
            int16_t* axes = reinterpret_cast<int16_t*>(b);
            if (!pass) {
                axes[0] = 0;
                axes[1] = 0;
            }
            InterlockedExchangeAdd(&g_shut_x, *reinterpret_cast<int32_t*>(b + kMouseX));
            InterlockedExchangeAdd(&g_shut_y, *reinterpret_cast<int32_t*>(b + kMouseY));
            *reinterpret_cast<int32_t*>(b + kMouseX) = 0;
            *reinterpret_cast<int32_t*>(b + kMouseY) = 0;
        }
        if (g_base) {
            uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
            if (ifc) *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_HOTKEY) = -1;
        }
        const uint32_t injected = testctl::poll(0, block);
        if (injected && (g_sources & (GATE_DIALOGUE | GATE_MACHINE | GATE_TOWN | GATE_LAW))) {
            // Let a background test advance the same line as Action on a controller.
            InterlockedOr(&g_shut, static_cast<LONG>(injected));
            return (f | injected) & pass;
        }
        return injected | (f & pass);
    }
    if (g_rearm && InterlockedExchange(&g_rearm, 0)) g_held = (g_held | f) & ~static_cast<uint32_t>(InterlockedExchange(&g_let, 0));
    if (g_held) {
        g_held &= f;
        f &= ~g_held;
    }
    if (home && chamber::playing) return chamber::poll(testctl::poll(f,block),block); // JOY chamber
    return home ? strip::poll(parlour::poll(silk::poll(testctl::poll(f, block),block),block)) : testctl::poll(f, block);       // (the test channel: only with trr_test.ini)
}

}  // namespace

void input_gate_set(int source, bool on) {
    if (on) {
        InterlockedOr(&g_sources, source);
    } else {
        if (source == GATE_TOWN) {
            if (const LONG walks = InterlockedExchange(&g_pass, 0)) InterlockedExchange(&g_let, walks);
        }
        const LONG before = InterlockedAnd(&g_sources, ~source);
        if ((before & source) && (before & ~source) == 0) InterlockedExchange(&g_rearm, 1);
    }
}

void input_gate_let(uint32_t flags) { InterlockedExchange(&g_let, static_cast<LONG>(flags)); }
void input_gate_pass(uint32_t flags, bool look) {
    InterlockedExchange(&g_look, look ? 1 : 0);
    InterlockedExchange(&g_pass, static_cast<LONG>(flags));
}
bool input_gate_active() { return g_sources != 0; }
void input_gate_mute(bool on) { InterlockedExchange(&g_mute, on ? 1 : 0); }
void input_camera_hold(bool on) { g_camera_until = on ? GetTickCount64() + 250 : 0; }

bool game_polling(ULONGLONG within_ms) {
    const ULONGLONG t = g_last_poll_ms;
    return t && GetTickCount64() - t < within_ms;
}

uint32_t game_poll_caller() { return g_last_caller; }

void input_gate_mouse(int* dx, int* dy) { *dx = InterlockedExchange(&g_shut_x, 0); *dy = InterlockedExchange(&g_shut_y, 0); }
uint32_t input_gate_take_shut() { return static_cast<uint32_t>(InterlockedExchange(&g_shut, 0)); }

void input_gate_tick() {
    if (eng::three()) return;
    __try {
        uint8_t* ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        if (!ifc) return;
        keys::tick();
        if (testctl::background_window()) guard::player(ifc);
        void* volatile* slot = reinterpret_cast<void* volatile*>(ifc + tr1::IFACE_POLL);
        void* cur = *slot;
        if (!cur || cur == reinterpret_cast<void*>(&poll_hook)) return;
        g_orig = reinterpret_cast<PollFn>(cur);
        InterlockedExchangePointer(slot, reinterpret_cast<void*>(&poll_hook));
        if (!g_logged) log("gate: the game's input poll goes through TRR (no game input while a TRR menu or the map is open)");
        g_logged = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!g_logged) log("gate: the game's interface table could not be read; game input is not blocked under TRR menus");
        g_logged = true;
    }
}

}  // namespace trmod
