// Tomb Raider II's engine under the mod (engine.h): when tomb2.dll is loaded, the hooks the modules asked for are put into it,
// and each tick of its Lara runs the modules that serve both games. Also what a tick of either game keeps: the input as the
// game made it, and the extra steps of dash, fast weapons and the like.
#include "engine.h"

#include <cstring>

#include "sha256.h"
#include "trg_size.h"

namespace trmod {
void menu_suppress_game_input();

namespace {
namespace tr1 = both;

// --- one tick, in either game ---
using LaraControlFn = eng::LaraControlFn;
struct Input { uint32_t flags; int16_t axes[2]; };
struct Tick {
    LaraControlFn control;
    uintptr_t arg;
    bool snap_valid;
    Input raw, snap;                     // before any Mod::pre(); as LaraControl saw it first
};
Tick& tick() {                           // of each game its own: the second one can run in the middle of a tick of the first
    static Tick t[2] = {};
    return t[eng::two() ? 1 : 0];
}

bool read_input(Input* i) {
    __try {
        i->flags = *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
        memcpy(i->axes, g_base + tr1::RVA_INPUT_AXES, sizeof i->axes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void restore_input() {
    __try {
        *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS) = tick().snap.flags;
        memcpy(g_base + tr1::RVA_INPUT_AXES, tick().snap.axes, sizeof tick().snap.axes);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        tick().snap_valid = false;
    }
}

// --- the second game's tick ---
Mod* const* g_mods = nullptr;
int g_count = 0;
eng::Orig<LaraControlFn> g_orig_control;

bool runs(const Mod* m, bool riding) {
    return m->available && m->games != ONE_GAME && !(riding && m->games == BOTH_ON_FOOT);
}
bool riding_now() {
    __try {
        return tr1::in_vehicle();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void __fastcall lara_control_two(uintptr_t arg) {
    menu_suppress_game_input();
    eng::tick_begins();
    const bool riding = riding_now();    // the same for every pre and post
    // (what one of them throws ends its own tick, as in the first game: it must not run through the game's frames)
    for (int i = 0; i < g_count; ++i)
        if (runs(g_mods[i], riding) && g_mods[i]->pre) shortage::spare(shortage::Tick, [i] { g_mods[i]->pre(); });
    eng::tick_control(g_orig_control.two_, arg);
    for (int i = g_count - 1; i >= 0; --i)
        if (runs(g_mods[i], riding) && g_mods[i]->post) shortage::spare(shortage::Tick, [i] { g_mods[i]->post(); });
    eng::tick_ends();
}

int steal_of(uint32_t rva) {
    for (const ::tr2::Entry& e : ::tr2::k_entries)
        if (e.rva == rva) return e.steal;
    return 0;
}

// --- tomb2.dll comes ---
struct UnicodeString { USHORT bytes, room; const wchar_t* text; };
struct LoadedData { ULONG flags; const UnicodeString* full; const UnicodeString* base; void* dll; ULONG size; };
using NotifyFn = void(CALLBACK*)(ULONG why, const LoadedData* d, void* context);
using RegisterFn = LONG(NTAPI*)(ULONG flags, NotifyFn fn, void* context, void** cookie);
const volatile int32_t* g_exe_game = nullptr;

void take(uint8_t* base, const wchar_t* path) {
    static bool taken = false;
    if (taken) return;
    taken = true;
    uint8_t sum[32];
    if (!sha256_file(path, sum) || memcmp(sum, ::tr2::EXPECTED_DLL_SHA256, sizeof sum)) {
        log("tr2: tomb2.dll is not the build TRR knows; the mod stays out of Tomb Raider II");
        return;
    }
    eng::hook_two(base, g_exe_game);      // (its thread is the one that loads the DLLs; no game runs yet)
}
// The loader tells of a new DLL before any of its code runs.
void CALLBACK loaded(ULONG why, const LoadedData* d, void*) {
    static const wchar_t name[] = L"tomb2.dll";
    if (why != 1 || !d->base || d->base->bytes != (sizeof name - sizeof(wchar_t)) || _wcsnicmp(d->base->text, name, wcslen(name))) return;
    wchar_t path[MAX_PATH] = L"";
    if (d->full && d->full->bytes / sizeof(wchar_t) < MAX_PATH) wcsncpy_s(path, d->full->text, d->full->bytes / sizeof(wchar_t));
    take(static_cast<uint8_t*>(d->dll), path);
}

}  // namespace

namespace eng {

void tick_begins() {
    Input i;
    if (read_input(&i)) tick().raw = i;
}
void tick_control(LaraControlFn control, uintptr_t arg) {
    Tick& t = tick();
    t.control = control;
    t.arg = arg;
    t.snap_valid = read_input(&t.snap);
    control(arg);
}
void tick_ends() { tick().snap_valid = false; }

bool put_hook(uint8_t* base, uint32_t rva, void* hook, void** orig, const char* name) {
    const int steal = steal_of(rva);
    uint8_t* const fn = base + rva;
    if (!steal || fn[0] == 0xE9) {
        log("tr2: %s +0x%X cannot be hooked", name, rva);
        return false;
    }
    uint8_t as_it_is[16];                     // (the file's checksum was right: this only answers the hook's own check)
    memcpy(as_it_is, fn, sizeof as_it_is);
    return install_entry_hook(fn, as_it_is, sizeof as_it_is, static_cast<size_t>(steal), hook, orig);
}

bool hook_two(uint8_t* base, const volatile int32_t* game) {
    // First the tick: without it no other hook goes in (each of them asks two() for its original).
    if (!put_hook(base, ::tr2::RVA_LARA_CONTROL, reinterpret_cast<void*>(&lara_control_two), reinterpret_cast<void**>(&g_orig_control.two_), "LaraControl")) {
        log("tr2: the mod stays out of Tomb Raider II");
        return false;
    }
    Wants& w = wants();
    int done = 1;
    for (int i = 0; i < w.n; ++i) {
        Want& h = w.w[i];
        h.done = put_hook(base, h.rva, h.hook, h.orig, h.name);
        done += h.done;
    }
    state().base = base;
    state().game = game;
    if (on_two()) on_two()();
    log("tr2: tomb2.dll at %p: %d of %d hooks in place; the mod serves Tomb Raider II too", static_cast<void*>(base), done, w.n + 1);
    return true;
}

bool start(Mod* const* mods, int count) {
    g_mods = mods;
    g_count = count;
    gate_opens() = &open_two;
    return wanted() && open_two();
}

bool open_two() {
    if (state().base) return true;
    if (!g_mods) return false;
    auto* const exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(exe + reinterpret_cast<const IMAGE_DOS_HEADER*>(exe)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != trg::EXE_TIMESTAMP || nt->OptionalHeader.SizeOfImage != trg::EXE_IMAGE_SIZE) {
        log("tr2: the game's exe is not the supported build; the mod stays out of Tomb Raider II");
        return false;
    }
    return await_two(reinterpret_cast<const volatile int32_t*>(exe + EXE_GAME));
}

bool await_two(const volatile int32_t* game) {
    g_exe_game = game;
    if (HMODULE m = GetModuleHandleW(L"tomb2.dll")) {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(m, path, MAX_PATH);
        take(reinterpret_cast<uint8_t*>(m), path);
        return true;
    }
    void* cookie = nullptr;
    const auto reg = reinterpret_cast<RegisterFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"));
    if (!reg || reg(0, &loaded, nullptr, &cookie) != 0) {
        log("tr2: no word of tomb2.dll's loading to be had; the mod stays out of Tomb Raider II");
        return false;
    }
    log("tr2: waiting for tomb2.dll");
    return true;
}

}  // namespace eng

uint32_t raw_input_flags() { return tick().raw.flags; }
int16_t raw_input_axis(int i) { return tick().raw.axes[i & 1]; }

void lara_extra_steps(int n) {
    const Tick& t = tick();
    if (n <= 0 || !t.control || !t.snap_valid) return;
    if (n > 3) n = 3;
    for (int i = 0; i < n; ++i) {
        bool alive = false;
        __try {
            uint8_t* item = tr1::lara_item();
            alive = item && *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) > 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        if (!alive) return;  // never fast-forward a dead Lara or a level transition
        restore_input();
        t.control(t.arg);
    }
}

}  // namespace trmod
