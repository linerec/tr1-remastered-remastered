// The game's own engine in a box: tomb1_orig.dll in a test process, without the exe, a window, a card or sound, so that
// what the stages do (stages.cpp and its neighbours, the real sources) can be tried offline with the levels of an
// installed game. Nothing of the game is written; what it would save stays in memory.
//
// The engine runs on a fiber of its own through its level runner (0x17180), called as proxy.cpp does; its draw phase is
// replaced by a switch back to the test, which looks, sets the keys and lets it go on for a few ticks.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <mutex>
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <algorithm>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/stage_images.h"
#include "../src/stages.h"
#include "../src/wide_tex.h"

namespace trmod { uint8_t* g_base = nullptr; }

namespace box {

using namespace trmod;
template <class T> T& at(void* p, uint32_t off = 0) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class F> F fn(uint32_t rva) { return reinterpret_cast<F>(g_base + rva); }

inline int g_fail = 0, g_said = 0;
inline FILE* g_out = nullptr;
inline bool g_loud = false;
inline std::vector<std::string> g_log;              // what the mod wrote
inline void check(bool ok, const char* fmt, ...) {
    char b[400];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", b);
    fflush(stdout);
    ++g_said;
    if (!ok) ++g_fail;
}
inline void say(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    fflush(stdout);
}

// ---- the exe: an image of its own size, empty; the interface table and the calls through it ----
inline uint8_t* g_exe = nullptr;
inline uint8_t g_iface[0x2000];
inline uint32_t g_keys = 0;                         // the input of the next ticks
inline bool g_quit = false;
inline uint16_t* g_list = nullptr;
inline uint8_t *g_scratch = nullptr, *g_sounds = nullptr;
inline std::vector<std::string> g_tracks;           // the music asked for: "number/loop"
inline std::vector<uint8_t> g_slot;                 // the last save block written through the interface
inline int g_awards = 0;
inline std::string g_home_words;                    // what Home's story knows (quest.cpp)
inline bool g_home_anew = false;
inline std::vector<int> g_wanted;                   // the looks asked for when a level starts, and how many it waits for
inline int g_doors = 0;
inline bool g_look_ready = true;                    // rock.cpp has the other stage's light and air ready
inline int g_outfit = 1;                            // her HD outfit (lara_hd.cpp)
inline std::wstring g_prompt;                       // the prompt line in the other game
inline int g_home_first = 0;                        // [stages] home_first
inline int g_home_file = 0;                         // [test] stages_home: Home remembers from one start to the next
inline char g_game[MAX_PATH];                       // the game's folder, "1\" behind it

inline int64_t __fastcall i_nothing() { return 0; }
// Two variables, as in the exe: 0xF0438 which of the three games is on (it is asked for that), 0x41F1C4 the one last set:
// files are looked for in its folder, and when run() ends the exe goes on with it.
inline void __fastcall i_path(const char* name, char* out) {
    const int g = at<int32_t>(g_exe, 0x41F1C4);
    if (g) sprintf_s(out, 64, "..\\%d\\%s", g + 1, name);
    else sprintf_s(out, 64, "%s", name);
}
inline int __fastcall i_game() { return at<int32_t>(g_exe, 0xF0438); }
inline void __fastcall i_set_game(int n) { at<int32_t>(g_exe, 0x41F1C4) = n; }
inline int __fastcall i_wide() { return 640; }
inline int __fastcall i_high() { return 360; }
inline void* __fastcall i_scratch() { return g_scratch; }
inline void* __fastcall i_sounds() { return g_sounds; }
inline int g_page = 0;                              // the level whose statistics page is shown: "go on" is pressed there
inline void* __fastcall i_enemies(uint32_t) { static void* const p = VirtualAlloc(nullptr, 0x1100000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); return p; }
inline uint32_t __fastcall i_poll(void* block, int) {
    static int polls = 0;
    if (g_page) return ++polls & 8 ? 0x100000 : 0;
    memset(block, 0, 16);
    at<int32_t>(block, 0x18) = -1;                   // (no button of the mouse; a demo ends by one)
    return g_keys;
}
inline int __fastcall i_clock(int32_t* frac) { *frac = 256; return 1; }
inline int __fastcall i_quit() { return g_quit; }
// The card: the buffers of the meshes that are loaded (exe 0x10210: how many indices, how many vertices, the indices, the
// vertices of 20 bytes for a room's mesh), kept in memory when g_card is on.
inline bool g_card = false;
inline std::map<unsigned, std::vector<uint8_t>> g_buffers;
inline unsigned g_bound = 0;
inline void* __fastcall i_mesh(const int32_t* data, int kind, int index) {
    static unsigned name = 1;
    auto* const m = static_cast<int32_t*>(malloc(32));
    memset(m, 0, 32);
    m[3] = kind, m[4] = index;
    if (!data || !data[0] || !data[1]) return m;
    m[0] = static_cast<int32_t>(name), m[1] = static_cast<int32_t>(name + 1), m[2] = static_cast<int32_t>(name + 2);
    name += 3;
    if (!g_card || kind != 1) return m;
    const auto* const p = reinterpret_cast<const uint8_t*>(data + 2);
    const size_t n = static_cast<size_t>(data[0]) * index, v = static_cast<size_t>(data[1]) * 20;
    g_buffers[static_cast<unsigned>(m[1])].assign(p, p + n);
    const uint8_t* const q = p + ((n + 2) & ~size_t(3));
    g_buffers[static_cast<unsigned>(m[2])].assign(q, q + v);
    return m;
}
inline void __fastcall i_mesh_gone(int32_t* m) {
    if (m) g_buffers.erase(static_cast<unsigned>(m[1])), g_buffers.erase(static_cast<unsigned>(m[2]));
}
inline void __fastcall i_track(const char* name, int loop, int, int) {
    g_tracks.push_back(std::string(name) + "/" + std::to_string(loop));
}
inline int __fastcall i_write_slot(int, const void* block) {
    g_slot.assign(static_cast<const uint8_t*>(block), static_cast<const uint8_t*>(block) + 0x6800);
    return 1;
}
inline void* __fastcall i_slot(int) {                // a slot read: empty, or the one written last
    static int32_t none[4] = {};
    return g_slot.empty() ? static_cast<void*>(none) : g_slot.data();
}
inline std::vector<std::pair<int, int>> g_asked;     // the achievements asked for: number and count
inline void __fastcall i_award(int number, int count) { ++g_awards; g_asked.push_back({number, count}); }
inline void* __fastcall i_credits(int* lines) { *lines = 0; return nullptr; }   // (without it the number is what lies on the stack)
inline int g_film_ticks = 0;                            // so many ticks a film whose set is Home itself goes on (control, below)
inline int g_scene = 0;                                 // so many ticks a scene of the quests holds her
inline int g_blinks = 0, g_blink_age = 0;            // the black she changes behind
inline std::vector<std::string> g_noises;
inline std::vector<std::string> g_opened;            // the films the program was to open; none is there
inline int __fastcall i_film(const char* name) { if (name && *name) g_opened.push_back(name); return 0; }   // (the second game asks for none as it sets up)
inline int g_options = 0;                            // how often the options and the book of finished levels were to be written
inline void __fastcall i_options() { ++g_options; }

// From now on Home's HD geometry (hundreds of MiB) is loaded too, and the rooms' meshes are kept.
inline void with_card() {
    g_card = true;
    g_scratch = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x40000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    DWORD was;
    VirtualProtect(g_base + 0x93EB4, 7, PAGE_EXECUTE_READWRITE, &was);
    const uint32_t most = 0x40000000;
    memcpy(g_base + 0x93EB7, &most, 4);              // LoadTRG's own 64 MiB
}
inline void* near_memory(void* target, size_t size) {
    const uintptr_t t = reinterpret_cast<uintptr_t>(target);
    for (uintptr_t d = 0x10000; d < 0x70000000u; d += 0x10000)
        for (const uintptr_t a : {t + d, t - d})
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(a & ~uintptr_t(0xFFFF)), size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return p;
    return nullptr;
}
inline void jump_to(uint32_t rva, void* to) {        // the engine's function becomes ours
    uint8_t* const f = g_base + rva;
    DWORD was;
    VirtualProtect(f, 12, PAGE_EXECUTE_READWRITE, &was);
    f[0] = 0x48, f[1] = 0xB8;
    memcpy(f + 2, &to, 8);
    f[10] = 0xFF, f[11] = 0xE0;
}

// ---- two fibers: the test and the engine ----
inline void *g_test_fiber = nullptr, *g_engine_fiber = nullptr;
inline int g_ticks = 0;                              // control phases run
inline int g_wait = 0;                               // pictures to go on for before the test has the word again
inline int g_start = 0, g_result = 0;
inline bool g_running = false;
inline int __fastcall draw_phase() {                 // in place of 0xD900: no picture, one tick more
    if (--g_wait <= 0) SwitchToFiber(g_test_fiber);
    return 1;
}
inline std::vector<std::string> g_films;
inline bool g_ask_films = false;                    // a test's: the runner's calls ask for ours first, as in the game
inline int __fastcall no_film(const char* name) {   // proxy.cpp and home_flow.inl leave them out at a quiet start
    if (stages::quiet_start()) return 0;
    if (!g_ask_films) return g_films.push_back(name), 0;
    g_ask_films = false;
    stages::film(name);
    g_ask_films = true;
    return 0;
}
inline void (*g_look_on)(bool) = nullptr;            // a test's: round the place where the stages change
using Control = int64_t(__fastcall*)(int, int);
inline Control g_control = nullptr;
inline int64_t __fastcall control(int ticks, int demo) {     // wheel.cpp's control_hook
    const StageHooks& s = stage_hooks();
    if (g_film_ticks > 0) --g_film_ticks;
    if (g_look_on) g_look_on(true);
    if (s.before) s.before(demo);
    if (g_look_on) g_look_on(false);
    const int64_t r = g_control(ticks, demo);
    g_ticks += ticks;
    if (s.after) s.after(r, demo);
    return r;
}
constexpr int DEMO = 99, PAGE = 98;                  // a start: the title's next demo; the statistics page of g_page
inline void __stdcall engine(void*) {
    for (;;) {
        int number = g_start;
        for (;;) {                                   // proxy.cpp, editor_level_runner
            if (number == DEMO) { g_result = fn<int(__fastcall*)()>(0xBF90)(); break; }
            if (number == PAGE) { g_result = fn<int(__fastcall*)(int)>(0x17760)(g_page); break; }
            const int option = stages::starting(number);
            if (!option) number = 0;
            g_result = fn<int(__fastcall*)(int)>(0x17180)(option);
            if (const int on = stages::next_stage(g_result); on >= 0) { number = on; continue; }
            break;
        }
        g_running = false;
        SwitchToFiber(g_test_fiber);
    }
}
inline void run(int pictures = 1) {
    if (!g_running) return;
    g_wait = pictures;
    SwitchToFiber(g_engine_fiber);
}
// The passport, in place of 0x1D690: it answers at once.
enum class Menu { Restart, Load, NewGame, Title };
inline Menu g_menu = Menu::Restart;
inline int g_menus = 0, g_menu_arg = 0;
inline int __fastcall passport(int why) {
    ++g_menus;
    g_menu_arg = why;
    global<int32_t>(0x106B28) = 1;
    global<int32_t>(0x120D90) = g_menu == Menu::Load ? 0 : g_menu == Menu::Title ? 2 : 1;
    global<int32_t>(0x120D94) = 0;
    global<int32_t>(0x108908) = g_menu == Menu::Restart ? 5 : 0;
    return g_menu == Menu::Title ? 0x100 : 1;
}

inline void title() {                               // "exit to title" of the passport
    const Menu was = g_menu;
    g_menu = Menu::Title;
    g_keys = 0x100;
    run(3);
    g_keys = 0;
    g_menu = was;
    if (g_running) { g_quit = true; run(3); g_quit = false; }               // (she cannot open it: dying)
}
inline bool start(int level) {                      // as from the menu; the last level ends first
    if (g_running) title();
    g_start = level;
    g_running = true;
    run(2);
    return g_running;
}
inline std::string folder() {                       // where the stages keep their files in a test
    char t[MAX_PATH];
    GetTempPathA(MAX_PATH, t);
    return std::string(t) + "trr_stages_test\\";
}
inline void go_on() {                               // the runner has returned: what the front end does, with its result as the next level
    g_start = g_result & 0x3F;
    g_running = true;
    run(2);
}

// The level has ended the game's way: its statistics page, a cut scene left out, and the next level begins.
inline void page_on() {
    g_page = g_result & 0x3F;
    for (int most = 4; most-- && g_page;) {
        g_start = PAGE;
        g_running = true;
        SwitchToFiber(g_engine_fiber);
        if ((g_result & 0x1C0) != 0x40) break;
        g_page = g_result & 0x3F;                    // (the cut scene ends: 0x140 with its own number)
    }
    g_page = 0;
}

// Large areas are only set aside: a piece of 64 KiB becomes memory when it is first touched (crash, below).
struct Area { uint8_t* at; size_t size; DWORD access; };
inline Area g_areas[4];
inline uint8_t* set_aside(size_t size, DWORD access = PAGE_READWRITE) {
    auto* const p = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_RESERVE, access));
    for (Area& a : g_areas) if (!a.at) { a = {p, size, access}; break; }
    return p;
}
inline LONG WINAPI crash(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters > 1) {
        auto* const p = reinterpret_cast<uint8_t*>(e->ExceptionRecord->ExceptionInformation[1]);
        for (const Area& a : g_areas)
            if (a.at && p >= a.at && p < a.at + a.size) {
                uint8_t* const from = a.at + ((p - a.at) & ~size_t(0xFFFF));
                const size_t n = (std::min)(size_t(0x10000), size_t(a.at + a.size - from));
                if (VirtualAlloc(from, n, MEM_COMMIT, a.access)) return EXCEPTION_CONTINUE_EXECUTION;
            }
    }
    const DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_STACK_OVERFLOW)
        return EXCEPTION_CONTINUE_SEARCH;
    uint8_t* const ip = static_cast<uint8_t*>(e->ExceptionRecord->ExceptionAddress);
    printf("  [FAIL] exception %08lX at %p (engine +0x%llX, box +0x%llX), access %llX\n", c, ip, ip - g_base,
           ip - reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)), e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0ull);
    uint64_t* const sp = reinterpret_cast<uint64_t*>(e->ContextRecord->Rsp);
    int n = 0;
    for (int i = 0; i < 120 && n < 14; ++i) {
        const int64_t r = static_cast<int64_t>(sp[i]) - reinterpret_cast<int64_t>(g_base);
        if (r > 0x1000 && r < 0xBF000) printf("    %s+0x%llX", ++n ? "" : "", r);
    }
    printf("\n");
    for (size_t i = g_log.size() > 12 ? g_log.size() - 12 : 0; i < g_log.size(); ++i) printf("    log: %s\n", g_log[i].c_str());
    fflush(stdout);
    ExitProcess(3);
}

// `dll`: tomb1_orig.dll, `game`: the folder with "DATA". False: not there.
inline bool open(const wchar_t* dll, const wchar_t* game) {
    wchar_t temp[MAX_PATH];                          // what the stages write goes beside this program, not to the player
    GetModuleFileNameW(nullptr, temp, MAX_PATH);
    wcscpy_s(wcsrchr(temp, L'\\'), 16, L"\\stage_box_temp");
    CreateDirectoryW(temp, nullptr);
    // JOY trek: each box has its own lives, including runs with an older save format.
    wchar_t local[MAX_PATH];
    if (!GetTempFileNameW(temp, L"box", 0, local)) return false;
    DeleteFileW(local);
    if (!CreateDirectoryW(local, nullptr)) return false;
    SetEnvironmentVariableW(L"TMP", local);
    SetEnvironmentVariableW(L"TEMP", local);
    SetEnvironmentVariableW(L"LOCALAPPDATA", local);
    if (!SetCurrentDirectoryW(game)) return false;
    AddVectoredExceptionHandler(1, &crash);
    HMODULE m = LoadLibraryW(dll);
    if (!m) return false;
    g_base = reinterpret_cast<uint8_t*>(m);
    g_exe = set_aside(0xC973000, PAGE_EXECUTE_READWRITE);
    g_scratch = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x4000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    g_sounds = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x4000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_exe || !g_scratch || !g_sounds) return false;
    g_exe[wide::X_CREATE_CLASS] = 0xC3;
    for (uint32_t o = 0; o < 0x340; o += 8) at<void*>(g_iface, o) = reinterpret_cast<void*>(&i_nothing);
    const struct { uint32_t o; void* f; } slots[] = {
        {0x10, reinterpret_cast<void*>(&i_path)}, {0x18, reinterpret_cast<void*>(&i_game)}, {0x20, reinterpret_cast<void*>(&i_set_game)}, {0x30, reinterpret_cast<void*>(&i_scratch)},
        {0x38, reinterpret_cast<void*>(&i_sounds)}, {0x48, reinterpret_cast<void*>(&i_enemies)}, {0x60, reinterpret_cast<void*>(&i_poll)}, {0x80, reinterpret_cast<void*>(&i_clock)},
        {0x88, reinterpret_cast<void*>(&i_wide)}, {0x90, reinterpret_cast<void*>(&i_high)},
        {0x98, reinterpret_cast<void*>(&i_quit)}, {0x180, reinterpret_cast<void*>(&i_mesh)}, {0x188, reinterpret_cast<void*>(&i_mesh_gone)}, {0x2A0, reinterpret_cast<void*>(&i_track)},
        {0xD8, reinterpret_cast<void*>(&i_write_slot)}, {0xE0, reinterpret_cast<void*>(&i_slot)}, {0x2F8, reinterpret_cast<void*>(&i_award)},
        {0xE8, reinterpret_cast<void*>(&i_options)}, {0x100, reinterpret_cast<void*>(&i_credits)},
        {0x2B8, reinterpret_cast<void*>(&i_film)}};
    for (const auto& s : slots) at<void*>(g_iface, s.o) = s.f;
    at<int32_t>(g_iface, 0x344) = 1;
    at<int32_t>(g_iface, 0x358) = -1;
    global<uint8_t*>(tr1::RVA_IFACE_PTR) = g_iface;
    g_test_fiber = ConvertThreadToFiber(nullptr);
    g_engine_fiber = CreateFiber(4 << 20, &engine, nullptr);
    jump_to(0xD900, reinterpret_cast<void*>(&draw_phase));
    jump_to(0x73A60, reinterpret_cast<void*>(&no_film));
    jump_to(0x1D690, reinterpret_cast<void*>(&passport));
    jump_to(0x63CC0, reinterpret_cast<void*>(&i_nothing));     // begin a view, flush: no card
    jump_to(0x9FE70, reinterpret_cast<void*>(&i_nothing));     // New Game+ asks for a save behind the statistics page
    for (const uint32_t r : {0x71CA0, 0x71EA0, 0x17BD0, 0x89550, 0x8BA30, 0x64230}) jump_to(r, reinterpret_cast<void*>(&i_nothing));   // what that page draws
    jump_to(0x5DB80, reinterpret_cast<void*>(&i_nothing));
    // the pool: proxy.cpp, level_pool_patch
    images::g_pool = images::g_pool_at = set_aside(images::POOL_SIZE);
    for (size_t o = 0; o < images::POOL_SIZE; o += o ? 0x2000000 : 0x10000000)      // (what is read from a file must be there already)
        VirtualAlloc(images::g_pool + o, o ? 0x1000000 : 0x4000000, MEM_COMMIT, PAGE_READWRITE);
    auto* const stub = static_cast<uint8_t*>(near_memory(g_base, 64));
    if (!images::g_pool || !stub) return false;
    void* const where = &images::g_pool_at;
    const uint32_t big = images::POOL_SIZE;
    stub[0] = 0x48, stub[1] = 0xA1;
    memcpy(stub + 2, &where, 8);
    stub[10] = 0x33, stub[11] = 0xDB, stub[12] = 0xC3;
    for (const uint32_t r : {0x936A9, 0x939FD, 0x93C12}) {
        uint8_t* const p = g_base + r;
        DWORD was;
        VirtualProtect(p, 15, PAGE_EXECUTE_READWRITE, &was);
        const int32_t rel = static_cast<int32_t>(stub - (p + 5));
        p[0] = 0xE8;
        memcpy(p + 1, &rel, 4);
        memcpy(p + 11, &big, 4);
    }
    // Home's end leads to Caves: proxy.cpp, home_exit_patch
    const struct { uint32_t rva; uint8_t n, to[6]; } k_home[] = {{0x17338, 2, {0x75, 0x24}}, {0x17348, 6, {0x0F, 0x85, 0x10, 0, 0, 0}}, {0x1735E, 5, {0xB8, 1, 0, 0, 0}}};
    for (const auto& e : k_home) {
        DWORD was;
        VirtualProtect(g_base + e.rva, e.n, PAGE_EXECUTE_READWRITE, &was);
        memcpy(g_base + e.rva, e.to, e.n);
    }
    // the list of the HD pictures, moved as wide_tex.cpp does (the stages copy more of it than the game's own has room for)
    g_list = static_cast<uint16_t*>(near_memory(g_base, wide::LIST_CAP * 2));
    for (const uint32_t r : wide::k_list_leas) {
        DWORD was;
        VirtualProtect(g_base + r, 7, PAGE_EXECUTE_READWRITE, &was);
        if (!wide::retarget_lea(g_base + r, reinterpret_cast<uintptr_t>(g_base + wide::RVA_LIST), reinterpret_cast<uintptr_t>(g_list))) return false;
    }
    return true;
}

// After stages::install(), which hooks its entry: DrawRooms ends as soon as it begins (push r15; sub rsp, 50h so far).
inline bool install_stages() {
    if (!stages::install()) return false;
    static const uint8_t out[] = {0x48, 0x83, 0xC4, 0x50, 0x41, 0x5F, 0xC3};
    DWORD was;
    VirtualProtect(g_base + 0xDAA6, sizeof out, PAGE_EXECUTE_READWRITE, &was);
    memcpy(g_base + 0xDAA6, out, sizeof out);
    return true;
}

// ---- Lara and the items ----
inline uint8_t* her() { return tr1::lara_item(); }
inline int32_t* place() { return &at<int32_t>(her(), tr1::ITEM_POS_X); }
inline int level() { return global<int32_t>(tr1::RVA_LEVEL_NUMBER); }
inline int16_t& hp() { return at<int16_t>(her(), tr1::ITEM_HITPOINTS); }
inline int room() { return at<int16_t>(her(), tr1::ITEM_ROOM); }
inline uint8_t* item(int n) { return global<uint8_t*>(tr1::RVA_ITEMS_PTR) + n * tr1::ITEM_STRIDE; }
inline int items() { return global<int32_t>(0x3F06C8); }
inline int object(int n) { return at<int16_t>(item(n), tr1::ITEM_OBJECT); }
inline uint16_t& flags(int n) { return at<uint16_t>(item(n), tr1::ITEM_FLAGS); }
inline int carries(int object) { return fn<int (*)(int)>(tr1::RVA_INV_REQUEST)(object); }
inline int floor_under(int x, int y, int z, int r) {
    uint16_t room = static_cast<uint16_t>(r);
    void* const f = fn<void* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(x, y, z, &room);
    return fn<int (*)(void*, int, int, int)>(tr1::RVA_GET_HEIGHT)(f, x, y, z);
}
// She stands at a place of the live level: sector and room; `yaw` a quarter turn.
inline bool put(int sx, int sz, int r, int yaw, int y = INT32_MAX) {
    uint8_t* const it = her();
    uint8_t* const rm = tr1::rooms() + r * tr1::ROOM_SIZE;
    const int x = sx * 1024 + 512, z = sz * 1024 + 512;
    if (y == INT32_MAX) y = floor_under(x, at<int32_t>(rm, 0x34) - 128, z, r);
    if (y == tr1::NO_HEIGHT) return false;
    fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>((it - global<uint8_t*>(tr1::RVA_ITEMS_PTR)) / tr1::ITEM_STRIDE), static_cast<int16_t>(r));
    place()[0] = x, place()[1] = y, place()[2] = z;
    at<int16_t>(it, tr1::ITEM_ROT_X) = 0;
    at<int16_t>(it, tr1::ITEM_ROT_Y) = static_cast<int16_t>(yaw * 0x4000);
    memcpy(it + 0x6C, it + tr1::ITEM_POS_X, 0x12);
    at<int16_t>(it, tr1::ITEM_STATE) = at<int16_t>(it, tr1::ITEM_GOAL) = 2;
    at<int16_t>(it, tr1::ITEM_ANIM) = 11;            // stands
    at<int16_t>(it, tr1::ITEM_FRAME) = 185;
    at<int16_t>(it, tr1::ITEM_SPEED) = at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    at<uint16_t>(it, tr1::ITEM_FLAGS) &= static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    return true;
}
// What a trigger on the floor does to these items, now (a door opens, a creature wakes).
inline void trigger(std::initializer_list<int> what, int kind = 0) {
    static uint16_t w[40];
    int n = 0;
    w[n++] = static_cast<uint16_t>(0x8004 | kind << 8);
    w[n++] = 0x3E00;
    for (const int i : what) w[n++] = static_cast<uint16_t>(i);
    w[n - 1] |= 0x8000;
    fn<void (*)(uint16_t*, int)>(0xA100)(w, 0);
}
constexpr uint32_t AHEAD = 1, BACK = 2, LEFT = 4, RIGHT = 8, JUMP = 0x10, DRAW = 0x20, ACTION = 0x40, WALK = 0x80;
inline void hold(uint32_t keys, int ticks) {
    g_keys = keys;
    run(ticks);
    g_keys = 0;
}
// Runs in her heading until `f` or `most` ticks; true when f.
template <class F> bool until(uint32_t keys, int most, F f) {
    for (int i = 0; i < most && g_running; ++i) {
        if (f()) return true;
        hold(keys, 1);
    }
    return f();
}
// The way over the engine's floor as it is now (open doors, flips) from where she stands to the first sector that `goal`
// takes: sector centres. Steps of a click up, three down. Empty: none.
struct Spot { int x, y, z; uint16_t room; };
inline Spot spot() { return {place()[0], place()[1], place()[2], static_cast<uint16_t>(room())}; }
template <class F> std::vector<Spot> way_to(F goal, size_t most = 20000) {
    struct Node { Spot s; int from; };
    std::vector<Node> n;
    std::map<std::pair<int, int>, std::vector<int>> seen;
    Spot a = spot();
    a.x = (a.x & ~1023) + 512, a.z = (a.z & ~1023) + 512;
    n.push_back({a, -1});
    seen[{a.x, a.z}].push_back(a.y);
    for (size_t i = 0; i < n.size() && n.size() < most; ++i) {
        const Spot c = n[i].s;
        if (goal(c)) {
            std::vector<Spot> way;
            for (int k = static_cast<int>(i); k > 0; k = n[static_cast<size_t>(k)].from) way.insert(way.begin(), n[static_cast<size_t>(k)].s);
            if (way.empty()) way.push_back(c);
            return way;
        }
        for (int d = 0; d < 4; ++d) {
            Spot b = c;
            b.x += d == 0 ? 1024 : d == 1 ? -1024 : 0, b.z += d == 2 ? 1024 : d == 3 ? -1024 : 0;
            void* const f = fn<void* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(b.x, c.y - 384, b.z, &b.room);
            b.y = fn<int (*)(void*, int, int, int)>(tr1::RVA_GET_HEIGHT)(f, b.x, c.y - 384, b.z);
            if (b.y == tr1::NO_HEIGHT || b.y < c.y - 256 || b.y > c.y + 768) continue;
            bool had = false;
            for (const int y : seen[{b.x, b.z}]) had = had || std::abs(y - b.y) < 256;
            if (had) continue;
            seen[{b.x, b.z}].push_back(b.y);
            n.push_back({b, static_cast<int>(i)});
        }
    }
    return {};
}
// She runs along `way`, turned by hand at each corner; `each` before every tick, true from it ends the walk.
template <class F> bool follow(const std::vector<Spot>& way, F each) {
    for (size_t i = 0; i < way.size(); ++i)
        for (int t = 0; t < 120; ++t) {
            if (!g_running || each()) return true;
            const double dx = way[i].x - place()[0], dz = way[i].z - place()[2];
            if (dx * dx + dz * dz < 200.0 * 200.0) break;
            at<int16_t>(her(), tr1::ITEM_ROT_Y) = static_cast<int16_t>(static_cast<int>(atan2(dx, dz) * 32768.0 / 3.14159265358979));
            hold(AHEAD, 1);
        }
    return each();
}
inline std::string where() {
    char b[200];
    sprintf_s(b, "level %d room %d at %d %d %d (sector %d %d) yaw %d state %d hp %d", level(), room(), place()[0], place()[1], place()[2],
              place()[0] >> 10, place()[2] >> 10, at<uint16_t>(her(), tr1::ITEM_ROT_Y), at<int16_t>(her(), tr1::ITEM_STATE), hp());
    return b;
}

}  // namespace box

// ---- what the stages need of the rest of the mod ----
namespace trmod {
namespace stages {
void box_bind(unsigned, unsigned b) { box::g_bound = b; }
void box_get(unsigned, ptrdiff_t o, ptrdiff_t n, void* p) {
    const auto it = box::g_buffers.find(box::g_bound);
    if (it == box::g_buffers.end() || o < 0 || o + n > static_cast<ptrdiff_t>(it->second.size())) memset(p, 0, static_cast<size_t>(n));
    else memcpy(p, it->second.data() + o, static_cast<size_t>(n));
}
void box_sub(unsigned, ptrdiff_t o, ptrdiff_t n, const void* p) {
    const auto it = box::g_buffers.find(box::g_bound);
    if (it != box::g_buffers.end() && o >= 0 && o + n <= static_cast<ptrdiff_t>(it->second.size())) memcpy(it->second.data() + o, p, static_cast<size_t>(n));
}
}  // namespace stages
uint8_t* stage_exe() { return box::g_exe; }
void log(const char* fmt, ...) {
    char b[1000];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    static std::mutex one;      // what is kept of Home is written by a thread of its own, and it reports too
    const std::lock_guard<std::mutex> hold(one);
    box::g_log.push_back(b);
    if (box::g_loud) box::say("    %s\n", b);
}
bool cfg_testing() { return true; }
namespace testctl { void shot(const char* path, bool) { box::say("    a picture asked for: %s\n", path); } }
#ifndef BOX_WITH_MODS      // (two_mod_test.cpp brings the mod's own modules)
int cfg_int(const wchar_t*, const wchar_t* key, int def) {
    return !wcscmp(key, L"stages_home") ? box::g_home_file : !wcscmp(key, L"home_first") ? box::g_home_first : def;
}
#endif
bool install_entry_hook(uint8_t* f, const uint8_t* expect, size_t n, size_t stolen, void* hook, void** orig) {
    if (memcmp(f, expect, n)) return false;
    auto* const b = static_cast<uint8_t*>(box::near_memory(f, 64));
    memcpy(b, f, stolen);
    const uint8_t* const back = f + stolen;
    b[stolen] = 0x48, b[stolen + 1] = 0xB8;
    memcpy(b + stolen + 2, &back, 8);
    b[stolen + 10] = 0xFF, b[stolen + 11] = 0xE0;
    b[32] = 0x48, b[33] = 0xB8;
    memcpy(b + 34, &hook, 8);
    b[42] = 0xFF, b[43] = 0xE0;
    DWORD was;
    VirtualProtect(f, 16, PAGE_EXECUTE_READWRITE, &was);
    const int32_t rel = static_cast<int32_t>(b + 32 - (f + 5));
    f[0] = 0xE9;
    memcpy(f + 1, &rel, 4);
    *orig = b;
    return true;
}
#ifndef BOX_WITH_MODS
bool pause_hooks_install() {
    static const uint8_t expect[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10};
    void* orig = nullptr;
    if (!box::g_control && !install_entry_hook(g_base + tr1::RVA_CONTROL_PHASE, expect, sizeof expect, 5, reinterpret_cast<void*>(&box::control), &orig)) return false;
    if (orig) box::g_control = reinterpret_cast<box::Control>(orig);
    return true;
}
#endif
namespace wide {
bool g_beside = false;
uint16_t* list() { return box::g_list; }
void delete_textures(int, const uint32_t*) {}
}  // namespace wide
void lara_hd_tidy(bool) {}
bool lara_hd_wear(int outfit) { return outfit >= 1 && outfit <= 14 && (box::g_outfit = outfit) > 0; }
void quest_blink() { ++box::g_blinks, box::g_blink_age = 0; }
bool quest_scene_on() { return box::g_scene > 0 && box::g_scene--; }                    // (a call a tick)
bool input_gate_active() { return false; }
namespace filmplay { bool live() { return box::g_film_ticks > 0; } }
bool quest_is_dark() { return box::g_blinks && ++box::g_blink_age >= 3 && box::g_blink_age <= 6; }   // (a call a tick)
namespace sound { bool play(const char* id, float) { box::g_noises.push_back(id); return true; } }
int lara_hd_wears() { return box::g_outfit; }
void quest_leaves_home() { box::g_home_words = "w1\nfgate_open\nshello\n"; }
void quest_comes_home(bool anew) { box::g_home_anew = anew; }
std::string quest_home_state() { return box::g_home_words; }
void quest_home_state(const std::string& s) { box::g_home_words = s; }
inline bool& box_korean() { static bool ko = false; return ko; }
void quest_note(const std::wstring&) {}
bool quest_in_korean() { return box_korean(); }
std::set<std::string>& box_knows() { static std::set<std::string> s; return s; }   // what Home's story knows
bool quest_knows(const char* name) { return box_knows().count(name) != 0; }
void quest_prompt(const wchar_t* text) { box::g_prompt = text; }
void quest_leaves() {}
Mod sound_mod = {};
namespace city { double game_loudness() { return -120; } }
void rock_prepare_stage(int) {}
void rock_want_stages(const int* levels, int n) { box::g_wanted.assign(levels, levels + n); }
double rock_await_stages(const int*, int n, double) { box::g_doors = n; return 0; }
bool rock_stage_ready(int, bool) { return box::g_look_ready; }
void rock_stage_walk(int, int) {}
void rock_stage_look(int, bool) {}
bool bike_riding() { return false; }
bool editor_reload_wanted() { return false; }
#ifndef BOX_WITH_MODS
void giveall_request(bool, bool) {}
#endif
void input_gate_mute(bool) {}
}  // namespace trmod
