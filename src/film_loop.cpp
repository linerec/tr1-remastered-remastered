// The shell of a film (film_loop.h). Addresses: the game's own loop 0x73A60 and the end of a picture 0x64230 in tomb1_orig.dll.
#include "film_loop.h"

#include <cstring>

#include "common.h"
#include "film_hook.h"
#include "game_tr1.h"

namespace trmod {
#ifdef STAGE_BOX               // (test/stage_box.h: the engine without the exe and without a card)
uint8_t* stage_exe();
#endif
namespace film {
namespace {
constexpr uint32_t RVA_POLL_BLOCK = 0x420CC0, RVA_POLL_FLAGS = 0x41D17C, RVA_INPUT = 0x420A74, RVA_TRACK = 0x41D778;
constexpr uint32_t RVA_PLAY_TRACK = 0x55230;         // void (int track, int loop)
constexpr uint32_t RVA_READ_KEYS = 0x53B50;          // void (): one poll, the keys still held left out
// the program's table
constexpr uint32_t T_POLL = 0x60, T_WIDTH = 0x88, T_HEIGHT = 0x90, T_CLOSES = 0x98, T_CLOCK_ANEW = 0xB0, T_RATE = 0xF8, T_PRESENT = 0x118, T_LIMIT = 0x120;
constexpr uint32_t T_VIEWPORT = 0x150, T_SCISSOR = 0x158, T_TARGET = 0x160, T_STOP_SAMPLES = 0x268, T_STOP_MUSIC = 0x2A8, T_VOLUME = 0x2B0, T_REST = 0x2E0, T_TICK = 0x2F0;
constexpr uint32_t T_NO_FADE = 0x6BC, T_KEYS_HELD = 0x6E4, T_7E0 = 0x7E0, T_VOLUME_SET = 0x85E;   // int32, uint32, int32, int16
// tomb123.exe
constexpr uint32_t X_DEVICE = 0xC6AB880, X_MINIMISED = 0x41F1C8, X_SWAP_INTERVAL = 0xF0B70;       // HDC, int32, int32
constexpr uint32_t SKIP = 0x300000;                  // the old films end by these: enter and escape, on a pad its two

template <class T> T& at(void* p, uint32_t off = 0) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
uint8_t* table() { return g_base ? global<uint8_t*>(tr1::RVA_IFACE_PTR) : nullptr; }
template <class... A> void call(uint32_t slot, A... a) {
    if (void* const f = at<void*>(table(), slot)) reinterpret_cast<void(__fastcall*)(A...)>(f)(a...);
}
int number(uint32_t slot) { return at<int(__fastcall*)()>(table(), slot)(); }
#ifdef STAGE_BOX
uint8_t* exe() { return stage_exe(); }
bool context() { return true; }
#else
uint8_t* exe() { return reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)); }
// (the DLL is not linked with OpenGL: the program has it loaded)
template <class F> F gl(const char* name) {
    static const HMODULE lib = GetModuleHandleW(L"opengl32.dll");
    return lib ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(lib, name))) : nullptr;
}
bool context() {
    static const auto now = gl<HGLRC(WINAPI*)()>("wglGetCurrentContext");
    static const auto device = gl<HDC(WINAPI*)()>("wglGetCurrentDC");
    return now && device && now() && device() == at<HDC>(exe(), X_DEVICE);
}
#endif
void player_volume() {
    const int v = at<int16_t>(table(), T_VOLUME_SET);
    call(T_VOLUME, v ? v * 25 + 5 : 0);
}
// Who draws for himself may have changed it; the program only sets it when its own wish changes.
void sync_as_it_was() {
#ifndef STAGE_BOX
    const auto find = gl<PROC(WINAPI*)(const char*)>("wglGetProcAddress");
    if (!find) return;
    const auto get = reinterpret_cast<int(WINAPI*)()>(reinterpret_cast<void*>(find("wglGetSwapIntervalEXT")));
    const auto set = reinterpret_cast<BOOL(WINAPI*)(int)>(reinterpret_cast<void*>(find("wglSwapIntervalEXT")));
    const int want = at<int32_t>(exe(), X_SWAP_INTERVAL);
    if (get && set && want >= 0 && get() != want) set(want);
#endif
}
}  // namespace

Loop::Loop(bool live) : live_(live) {}

void Loop::size(int& width, int& height) const { width = number(T_WIDTH), height = number(T_HEIGHT); }

bool Loop::begin(int& width, int& height) {
    if (on_ || !table() || !context()) return false;
    size(width, height);
    if (width < 8 || height < 8) return false;
    on_ = true;
    player_volume();
    call(T_REST, 1);
    if (live_) {                                     // Home's own track and noises; the mod's are the film's to silence
        track_ = global<int32_t>(RVA_TRACK);
        call(T_STOP_MUSIC);
        call(T_STOP_SAMPLES, -1);
    }
    at<int32_t>(table(), T_NO_FADE) = 1;
    at<int32_t>(table(), T_7E0) = 0;
    call(T_CLOCK_ANEW);
    at<uint32_t>(table(), T_KEYS_HELD) = ~0u;
    block_ = ~0u, now_ = was_ = 0;
    return true;
}

bool Loop::picture() {
    if (!on_ || number(T_CLOSES)) return false;
    call(T_TICK);
    // The window's messages. The program's own way (+0xA8) does not come back while the window is minimised.
    MSG m;
    while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    const uint32_t keys = at<uint32_t(__fastcall*)(void*, uint32_t)>(table(), T_POLL)(g_base + RVA_POLL_BLOCK, global<uint32_t>(RVA_POLL_FLAGS)) & SKIP;
    block_ &= keys;                                  // (let go: from now on it counts)
    was_ = now_;
    now_ = keys & ~block_;
    return !number(T_CLOSES);
}

bool Loop::paused() const { return on_ && at<int32_t>(exe(), X_MINIMISED) != 0; }

void Loop::show() {
    if (!on_) return;
    call(T_PRESENT);
    call(T_LIMIT);
    call(T_RATE);
}

Loop::~Loop() {
    if (!on_) return;
    on_ = false;
    int width = 0, height = 0;
    size(width, height);
    call(T_TARGET, 0, 0, 0, 0);
    call(T_VIEWPORT, 0, 0, width, height);
    call(T_SCISSOR, 0, 0, width, height);
    sync_as_it_was();
    call(T_REST, 1);
    player_volume();
    if (live_ && track_ > 0) reinterpret_cast<void (*)(int, int)>(g_base + RVA_PLAY_TRACK)(track_, 1);
    at<int32_t>(table(), T_NO_FADE) = 0;
    at<uint32_t>(table(), T_KEYS_HELD) = ~0u;
    global<uint32_t>(RVA_INPUT) = 0;
    reinterpret_cast<void (*)()>(g_base + RVA_READ_KEYS)();
    call(T_CLOCK_ANEW);                              // (or the next picture would make up for all these minutes)
}

namespace {
const Place* g_watch = nullptr;
}
bool watch(const char* name) {
    g_watch = nullptr;
    char full[40];
    strcpy_s(full, "");
    if (name && strlen(name) < 32) sprintf_s(full, "%s%s", name, strchr(name, '.') ? "" : ".FMV");
    for (const Place& p : k_places)
        if (!g_watch && name && *name && (!_stricmp(p.place, name) || !_stricmp(p.old, full))) g_watch = &p;
    if (!g_watch) log("films: nothing is called \"%s\"", name ? name : "");
    else if (!player().load()) log("films: %s: there is no player of ours", g_watch->place);
    return g_watch != nullptr;
}
bool watching() { return g_watch != nullptr; }
void watch_now() {
    const Place* const p = g_watch;
    g_watch = nullptr;
    if (!p) return;
    const bool shown = ours({p->place, p->old, true, false, true, false});
    log("films: watched %s %s: %s", p->place, p->old, shown ? "shown" : "nothing of ours was shown");
}
}}  // namespace trmod::film
