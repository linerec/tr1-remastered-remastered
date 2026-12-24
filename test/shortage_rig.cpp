// What becomes of the game when there is no memory left: the DLL's own sources with every request for memory able to
// fail (TRR_SHORT), Kingsmere opened, walked through and shut again without a card (fake_gl.cpp) and without the game.
//   shortage_rig.exe count                 what is asked for and from where
//   shortage_rig.exe sweep [FROM [TO]]     each place that asks, refused once: its first request and its last
//   shortage_rig.exe from [STEPS]          from the nth request on nothing more is to be had, for STEPS values of n
//   shortage_rig.exe spoil N [SEED]        the town's files with bytes changed or cut short, a guard page behind every larger block
//   shortage_rig.exe trg FILE N [SEED]     the same with a .TRG
// After each of the first three: no fault, one line in the log, what is not left out is there, nothing big is tried again in the frames after,
// and when it is shut everything is given back. In a folder with tomb1_orig.dll, opengl32.dll (the fake) and trr_city.
#define NOMINMAX
#include "../src/common.h"

#include <dbghelp.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "../src/city_game.h"
#include "../src/city_gl.h"
#include "../src/city_life.h"
#include "../src/city_moves.h"
#include "../src/city_people.h"
#include "../src/city_physics.h"
#include "../src/city_rooms.h"
#include "../src/city_rooms_gl.h"
#include "../src/game_tr1.h"
#include "../src/made.h"
#include "../src/machine_show.h"
#include "../src/year_show.h"
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "psapi.lib")

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID);
namespace trmod {
void rig_home(bool there);                                 // rock.cpp
void rig_frame(float x, float y, float z, float yaw);
int rig_trg(const wchar_t* path, bool home);                       // how many pictures it names, -1 refused
}
using namespace trmod;

// ---------------------------------------------------------------------------------------------- the requests
namespace {
constexpr int kDeep = 14;
struct Place { std::atomic<uint64_t> hash; long n; size_t bytes, most; void* way[kDeep]; };
Place g_place[1 << 16];
uint64_t g_play = 0, g_play_size = 0;                      // play(): what calls it is not part of a place
SRWLOCK g_table = SRWLOCK_INIT;
std::atomic<int> g_count{0};                               // 0 nothing is counted, 1 every request is looked at
std::atomic<uint64_t> g_want{0};                           // the place that is refused
std::atomic<long> g_nth{0}, g_seen{0}, g_all{0}, g_after{-1}, g_refused{0}, g_big{0};
std::atomic<int64_t> g_live{0};
std::atomic<size_t> g_refused_bytes{0};

Place* place(uint64_t h, void* const* way, int n) {        // under the lock
    for (size_t i = h & 65535;; i = (i + 1) & 65535) {
        Place& p = g_place[i];
        if (p.hash == h) return &p;
        if (!p.hash) { p.hash = h; for (int k = 0; k < kDeep; ++k) p.way[k] = k < n ? way[k] : nullptr; return &p; }
    }
}
}
namespace trmod {
bool short_refuses(size_t bytes) {
    if (!g_count.load(std::memory_order_relaxed)) return false;
    void* way[kDeep];
    const int n = RtlCaptureStackBackTrace(2, kDeep, way, nullptr);
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < n && i < 9 && !(uint64_t(way[i]) - g_play < g_play_size); ++i) h = (h ^ reinterpret_cast<uint64_t>(way[i])) * 1099511628211ull;
    h |= 1;
    const long k = ++g_all;
    if (bytes > 4 << 20) ++g_big;
    const long after = g_after.load();
    if (after >= 0 && k > after) { ++g_refused; if (g_refused == 1) g_refused_bytes = bytes; return true; }
    if (const uint64_t w = g_want.load()) {
        if (w == h && ++g_seen == g_nth.load()) { ++g_refused; g_refused_bytes = bytes; return true; }
        return false;
    }
    if (after >= 0) return false;
    AcquireSRWLockExclusive(&g_table);
    Place& p = *place(h, way, n);
    ++p.n; p.bytes += bytes; p.most = (std::max)(p.most, bytes);
    ReleaseSRWLockExclusive(&g_table);
    return false;
}
}
// ---- who holds what: every block with the way it was asked for, while g_track is on
namespace {
struct Held { std::atomic<void*> p; size_t n; void* way[kDeep]; };
Held* g_held = nullptr;                                    // 1 << 20 of them
std::atomic<bool> g_track{false};
void hold(void* p, size_t n) {
    void* way[kDeep] = {};
    RtlCaptureStackBackTrace(2, kDeep, way, nullptr);
    for (size_t i = (reinterpret_cast<uint64_t>(p) >> 4) * 0x9E3779B97F4A7C15ull >> 44, k = 0; k < 1 << 20; ++k, i = (i + 1) & 0xFFFFF) {
        void* none = nullptr;
        if (!g_held[i].p.load(std::memory_order_relaxed) && g_held[i].p.compare_exchange_strong(none, p)) { g_held[i].n = n; memcpy(g_held[i].way, way, sizeof way); return; }
    }
}
void let_go(void* p) {                                     // the place is only emptied: whoever lies behind it is still found, as nothing is searched past 4096
    for (size_t i = (reinterpret_cast<uint64_t>(p) >> 4) * 0x9E3779B97F4A7C15ull >> 44, k = 0; k < 4096; ++k, i = (i + 1) & 0xFFFFF)
        if (g_held[i].p.load(std::memory_order_relaxed) == p) { g_held[i].p = nullptr; return; }
}
}
namespace {
// With g_guard on, a block of a page and more ends where memory ends (to 16 bytes): who reads past it falls there.
struct Fence { uint64_t a, b; size_t n; };
constexpr uint64_t kA = 0x7C3A91E45D20B86Full, kB = 0x1F9B63D7A8E4C052ull;
std::atomic<bool> g_guard{false};
void* fenced(size_t n) {
    const size_t body = (sizeof(Fence) + 16 + ((n + 15) & ~size_t(15)) + 4095) & ~size_t(4095);
    auto* const b = static_cast<uint8_t*>(VirtualAlloc(nullptr, body + 4096, MEM_RESERVE, PAGE_NOACCESS));
    if (!b || !VirtualAlloc(b, body, MEM_COMMIT, PAGE_READWRITE)) { if (b) VirtualFree(b, 0, MEM_RELEASE); return nullptr; }
    *reinterpret_cast<Fence*>(b) = {kA, kB, n};
    return b + body - ((n + 15) & ~size_t(15));
}
Fence* fence_of(void* p) {                                 // null: from malloc. Those of ours are page and more, and lie in a region of their own
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(p, &m, sizeof m) || !m.AllocationBase || m.AllocationBase == p) return nullptr;
    MEMORY_BASIC_INFORMATION first;
    if (!VirtualQuery(m.AllocationBase, &first, sizeof first) || first.State != MEM_COMMIT || first.Protect != PAGE_READWRITE) return nullptr;
    auto* const f = static_cast<Fence*>(m.AllocationBase);
    return f->a == kA && f->b == kB ? f : nullptr;
}
std::atomic<long> g_fenced{0};
std::atomic<bool> g_null{false};                           // this round's refusal was a null, which who asked makes do with (stable_sort): nobody has to say a word
void* ask(size_t n, bool may_throw) {
    if (trmod::short_refuses(n)) { if (may_throw) throw std::bad_alloc(); g_null = true; return nullptr; }
    if (g_guard && n >= 4096) if (void* const q = fenced(n)) { g_live += int64_t(n); ++g_fenced; return q; }
    void* const p = malloc(n ? n : 1);
    if (!p && may_throw) throw std::bad_alloc();
    if (p) { g_live += int64_t(_msize(p)); if (g_track) hold(p, n); }
    return p;
}
void* ask(size_t n, std::align_val_t a, bool may_throw) {
    if (trmod::short_refuses(n)) { if (may_throw) throw std::bad_alloc(); g_null = true; return nullptr; }
    void* const p = _aligned_malloc(n ? n : 1, size_t(a));
    if (!p && may_throw) throw std::bad_alloc();
    return p;
}
void back(void* p) {
    if (!p) return;
    if (g_fenced) if (Fence* const f = fence_of(p)) { g_live -= int64_t(f->n); --g_fenced; VirtualFree(f, 0, MEM_RELEASE); return; }
    if (g_track) let_go(p);
    g_live -= int64_t(_msize(p));
    free(p);
}
}
void* operator new(size_t n) { return ask(n, true); }
void* operator new[](size_t n) { return ask(n, true); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return ask(n, false); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return ask(n, false); }
void* operator new(size_t n, std::align_val_t a) { return ask(n, a, true); }
void* operator new[](size_t n, std::align_val_t a) { return ask(n, a, true); }
void operator delete(void* p) noexcept { back(p); }
void operator delete[](void* p) noexcept { back(p); }
void operator delete(void* p, size_t) noexcept { back(p); }
void operator delete[](void* p, size_t) noexcept { back(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { back(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { back(p); }
void operator delete(void* p, std::align_val_t) noexcept { _aligned_free(p); }
void operator delete[](void* p, std::align_val_t) noexcept { _aligned_free(p); }
void operator delete(void* p, size_t, std::align_val_t) noexcept { _aligned_free(p); }
void operator delete[](void* p, size_t, std::align_val_t) noexcept { _aligned_free(p); }

// ---------------------------------------------------------------------------------------------- the town, opened and shut
namespace {
long (*g_alive)(int);
long (*g_halves)();
int g_fail = 0;
uint64_t g_was = 0;                                        // the place of this round
int g_now = -1;                                            // which one of the sweep is on
char g_doing[300];                                         // for the line a fault prints
char g_lines[16][300];
std::atomic<int> g_said{0};
void hear(const char* s) { const int i = g_said++; if (i < 16) strncpy_s(g_lines[i], s, _TRUNCATE); }

void name_of(void* p, char* out, size_t n) {
    char room[sizeof(SYMBOL_INFO) + 500] = {};
    auto* const s = reinterpret_cast<SYMBOL_INFO*>(room);
    s->SizeOfStruct = sizeof(SYMBOL_INFO);
    s->MaxNameLen = 480;
    DWORD64 off = 0;
    DWORD col = 0;
    IMAGEHLP_LINE64 l = {sizeof l};
    const DWORD64 a = reinterpret_cast<DWORD64>(p) - 1;
    const bool sym = SymFromAddr(GetCurrentProcess(), a, &off, s) != 0, line = SymGetLineFromAddr64(GetCurrentProcess(), a, &col, &l) != 0;
    const char* const cut = line ? strrchr(l.FileName, '\\') : nullptr;
    const char* const file = cut ? cut + 1 : line ? l.FileName : "";
    sprintf_s(out, n, "%.70s %s:%lu", sym ? s->Name : "?", file, line ? l.LineNumber : 0ul);
}
bool ours(const char* s) {
    return !strstr(s, " xmemory:") && !strstr(s, " vector:") && !strstr(s, " xstring:") && !strstr(s, " xutility:") && !strstr(s, " new_") && !strstr(s, "shortage_rig.cpp") &&
           !strstr(s, " list:") && !strstr(s, " xhash:") && !strstr(s, " xtree:") && !strstr(s, " functional:") && !strstr(s, " memory:") && !strstr(s, " deque:") &&
           !strstr(s, " ?:") && !strstr(s, " map:") && !strstr(s, " unordered_map:");
}
bool names(const Place& p, const char* text) {               // one of the ways' lines holds the text
    char b[700];
    for (int i = 0; i < kDeep && p.way[i]; ++i) { name_of(p.way[i], b, sizeof b); if (strstr(b, text)) return true; }
    return false;
}
void tell(const Place& p) {
    int said = 0;
    for (int i = 0; i < kDeep && p.way[i] && said < 4; ++i) {
        char b[700];
        name_of(p.way[i], b, sizeof b);
        if (ours(b)) printf("%s%s", said++ ? " < " : "", b);
    }
    printf("\n");
}
const Place* by_hash(uint64_t h) { for (const Place& p : g_place) if (p.hash == h) return &p; return nullptr; }
LONG WINAPI crash(EXCEPTION_POINTERS* e) {
    const DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_STACK_OVERFLOW && c != 0xC0000409)
        return EXCEPTION_CONTINUE_SEARCH;
    static std::atomic<bool> once{false};
    if (once.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
    g_count = 0;
    if (g_doing[0]) printf("%s\n", g_doing);
    printf("FAULT %08lX in %d at ", c, g_now);
    void* way[24];
    const int n = RtlCaptureStackBackTrace(0, 24, way, nullptr);
    char b[700];
    name_of(static_cast<uint8_t*>(e->ExceptionRecord->ExceptionAddress) + 1, b, sizeof b);
    printf("%s\n", b);
    for (int i = 0; i < n; ++i) { name_of(way[i], b, sizeof b); printf("    %s\n", b); }
    if (g_want) if (const Place* p = by_hash(g_want)) { printf("  refused: "); tell(*p); }
    fflush(stdout);
    _exit(3);
}
void ended() {                                             // a throw nobody caught
    g_count = 0;
    printf("%s\nTERMINATE in %d\n", g_doing, g_now);
    void* way[24];
    const int n = RtlCaptureStackBackTrace(0, 24, way, nullptr);
    char b[700];
    for (int i = 0; i < n; ++i) { name_of(way[i], b, sizeof b); printf("    %s\n", b); }
    if (g_want) if (const Place* p = by_hash(g_want)) { printf("  refused: "); tell(*p); }
    fflush(stdout);
    _exit(4);
}

// A round that does not end is as bad as a fault: where it stands, twice, and out.
HANDLE g_main = nullptr;
DWORD WINAPI watchman(LPVOID) {
    int was = -99;
    ULONGLONG since = GetTickCount64();
    for (;; Sleep(500)) {
        const int now = *const_cast<volatile int*>(&g_now);
        if (now != was) { was = now; since = GetTickCount64(); }
        if (GetTickCount64() - since < 60000 || IsDebuggerPresent()) continue;
        void* way[2][32] = {};
        for (auto& w : way) {                              // (nothing that may want a lock while she is held)
            CONTEXT c = {};
            c.ContextFlags = CONTEXT_FULL;
            SuspendThread(g_main);
            if (GetThreadContext(g_main, &c)) for (int i = 0; i < 32 && c.Rip; ++i) {
                w[i] = reinterpret_cast<void*>(c.Rip);
                DWORD64 base = 0, frame = 0;
                void* data = nullptr;
                const auto f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
                if (!f) { c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp); c.Rsp += 8; continue; }
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
            }
            ResumeThread(g_main);
            Sleep(700);
        }
        g_count = 0;
        printf("%s\nHANGS in %d\n", g_doing, was);
        char b[700];
        for (auto& w : way) {
            for (int i = 0; i < 32 && w[i]; ++i) { name_of(w[i], b, sizeof b); printf("    %s\n", b); }
            printf("    --\n");
        }
        if (g_want) if (const Place* p = by_hash(g_want)) { printf("  refused: "); tell(*p); }
        fflush(stdout);
        _exit(5);
    }
}

struct Spot { float x, z, yaw; };                          // blocks of the level: the square, the river, the station, inside a street
Spot g_spot[4] = {};
void find_spots() {
    size_t bytes = 0;
    const auto* const t = static_cast<const city::Thing*>(city::section("THNG", bytes));
    const size_t n = bytes / sizeof(city::Thing);
    for (int i = 0; i < 4; ++i) if (n) {
        const auto& a = t[n * (2 * size_t(i) + 1) / 8];
        g_spot[i] = {a.p[0] + city::kX * 1024.f, a.p[2] + city::kZ * 1024.f, float(i) * 1.7f};
    }
}
// Lara for the town's step, with nothing of the engine behind her: gone again before anything is drawn.
struct Her {
    static inline uint8_t body[0x4000], table[0x2000];
    uint8_t** const at = reinterpret_cast<uint8_t**>(g_base + tr1::RVA_LARA_ITEM_PTR);
    Her(const float x, const float y, const float z) {
        const int32_t p[3] = {int32_t(x), int32_t(y), int32_t(z)};
        memcpy(body + tr1::ITEM_POS_X, p, sizeof p);
        *reinterpret_cast<int16_t*>(body + tr1::ITEM_HITPOINTS) = 1000;
        for (size_t i = 0; i < 0x340; i += 8) *reinterpret_cast<void**>(table + i) = reinterpret_cast<void*>(static_cast<int64_t (*)()>([]() -> int64_t { return 0; }));
        *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR) = table;
        *at = body;
    }
    ~Her() { *at = nullptr; }
};
void control(int ticks, const Spot& at) {
    for (int k = 0; k < ticks; ++k) {
        shortage::spare(shortage::Tick, [] { city::after_lara(); });
        if (!city::ready() || !cityphys::ready()) continue;
        city::Watch w;
        w.x = at.x + float(k) * 40.f * std::sin(at.yaw); w.z = at.z + float(k) * 40.f * std::cos(at.yaw); w.y = 2560.f;
        w.yaw = at.yaw; w.vx = 40.f * std::sin(at.yaw); w.vz = 40.f * std::cos(at.yaw);
        w.ex = w.x - 2000.f * std::sin(at.yaw); w.ez = w.z - 2000.f * std::cos(at.yaw); w.ey = 1000.f; w.lx = std::sin(at.yaw); w.lz = std::cos(at.yaw);
        const Her her(w.x, w.y, w.z);
        shortage::spare(shortage::Tick, [&] {
            city::life_step(w);
            const float focus[3] = {w.x - city::kX * 1024.f, 2560.f - w.y, w.z - city::kZ * 1024.f};
            cityphys::step(focus);
        });
    }
}
// The level begins, the town is opened, she is in four places of it.
__declspec(noinline) void play() {
    rig_home(true);
    if (city::ready() && !g_spot[0].x) { const int was = g_count.exchange(0); find_spots(); g_count = was; }
    for (const Spot& s : g_spot) {
        control(6, s);
        rig_frame(s.x, 1500.f, s.z, s.yaw);
    }
}
// The level is another, and the programs are forgotten: the next opening is like the first of a session.
void away() { rig_home(false); for (const auto& f : forgets()) f(); }
struct Is { bool city, folk, rooms, year, machines, physics; };
Is is() { return {city::ready(), city::people_ready(), roomgl::file() != nullptr, yearshow::ready(), trmod::show::ready(), cityphys::ready()}; }
struct Holds { int64_t bytes; long gl[7]; };
Holds holds() { Holds h = {g_live, {}}; for (int i = 0; i < 7; ++i) h.gl[i] = g_alive(i); return h; }

// What is still held of a round, the largest first.
void name_held() {
    std::vector<Held*> all;
    size_t sum = 0;
    for (size_t i = 0; i < 1 << 20; ++i) if (g_held[i].p.load()) { all.push_back(&g_held[i]); sum += g_held[i].n; }
    std::sort(all.begin(), all.end(), [](const Held* a, const Held* b) { return a->n > b->n; });
    printf("    held: %zu blocks, %zu bytes\n", all.size(), sum);
    for (size_t i = 0; i < all.size() && i < 8; ++i) {
        Place q = {};
        memcpy(q.way, all[i]->way, sizeof q.way);
        printf("    %9zu ", all[i]->n); tell(q);
    }
}
// One round. False: something is wrong.
bool round_(const Holds& base, bool print) {
    bool good = true;
    const auto bad = [&](const char* what) { good = false; ++g_fail; printf("  WRONG in %d: %s\n", g_now, what); };
    static const bool leaks = GetEnvironmentVariableW(L"RIG_LEAKS", nullptr, 0) != 0;
    if (leaks) {
        if (!g_held) g_held = static_cast<Held*>(VirtualAlloc(nullptr, sizeof(Held) << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        memset(static_cast<void*>(g_held), 0, sizeof(Held) << 20);
        g_track = true;
    }
    g_said = 0;
    g_seen = g_all = g_refused = 0;
    g_null = false;
    g_count = 1;
    play();
    const long refused = g_refused;
    // the shortage is over; nothing is tried again by itself
    g_was = g_want.exchange(0);
    g_after = LONG_MAX;                                    // (counts, refuses nothing)
    g_all = 0; g_big = 0;
    for (int i = 0; i < 6; ++i) { control(1, g_spot[3]); rig_frame(g_spot[3].x, 1500.f, g_spot[3].z, g_spot[3].yaw); }
    const long again = g_all, big = g_big;
    g_count = 0;
    g_after = -1;
    const Is a = is();
    // (A worker's thread gets a little further or less far in each round: its last request is not always reached.)
    if (!refused && !(g_was && g_nth > 1)) bad("nothing was refused: this round shows nothing");
    if (big) bad("something big is asked for again in the frames after");
    if (again > 20000) { char b[80]; sprintf_s(b, "%ld requests in the six frames after", again); bad(b); }
    using namespace shortage;
    if (refused) {
        const Place* const p = g_was ? by_hash(g_was) : nullptr;
        if (!g_said && !g_null && !(p && (names(*p, "::open_all ") || names(*p, "::read_early ")))) bad("no line in the log");        // (without helpers the one unpacks alone, the other reads when it is asked)
        if (a.city != !out(City)) bad("the town is neither there nor left out");
        if (a.city && a.folk != !out(Folk)) bad("the people are neither there nor left out");
        if (a.city && a.rooms != !out(Rooms)) bad("the rooms are neither there nor left out");
        if (a.city && a.year != !out(Year)) bad("the year is neither there nor left out");
        if (a.city && a.machines != !out(Machines)) bad("the machines are neither there nor left out");
        if (a.city && !a.physics) bad("a town without walls");
    }
    if (print) {
        printf("  %d: %ld refused (%zu bytes); town %d people %d rooms %d year %d machines %d walls %d; after: %ld requests; %d lines", g_now, refused, g_refused_bytes.load(), a.city, a.folk, a.rooms, a.year, a.machines, a.physics, again, g_said.load());
        for (int i = 0; i < g_said && i < 3; ++i) printf(" | %s", g_lines[i]);
        printf("\n");
    }
    // She comes back in the same session, and there is memory: all of it is there, and whole.
    static int turns = 0;
    const Place* const at = g_was ? by_hash(g_was) : nullptr;
    if (!at || names(*at, "made.h") || ++turns % 8 == 0) {
        rig_home(false);
        play();
        const Is c = is();
        if (!(c.city && c.folk && c.rooms && c.year && c.machines && c.physics)) bad("the second visit of the session does not find everything");
        static long halves = 0;
        if (g_halves() != halves) { bad("a program was linked with half its parts: it would draw nothing for the rest of the session"); halves = g_halves(); }
    }
    away();
    const Is b = is();
    if (b.city || b.folk || b.rooms || b.year || b.machines || b.physics) bad("something stays open when the level is another");
    const Holds h = holds();
    g_track = false;
    static Holds told = {};                                // what an earlier round did not give back is told once, not in each round after it
    int64_t bytes = h.bytes - base.bytes - told.bytes;
    if (bytes > 300000) {                                  // a worker of its own may still be at it (city_cars.cpp, read_early)
        const int64_t first = bytes;
        int ms = 0;
        for (; bytes > 300000 && ms < 3000; ms += 50) { Sleep(50); bytes = holds().bytes - base.bytes - told.bytes; }
        if (bytes <= 300000) printf("  %d: %lld bytes came back %d ms later\n", g_now, static_cast<long long>(first - bytes), ms);
    }
    if (bytes > 300000) { char t[100]; sprintf_s(t, "%lld bytes are not given back", static_cast<long long>(bytes)); bad(t); told.bytes += bytes; if (leaks) name_held(); }
    static const char* const kinds[] = {"pictures", "buffers", "programs", "shaders", "arrays", "frames", "queries"};
    for (int i = 0; i < 7; ++i) {
        const long n = h.gl[i] - base.gl[i] - told.gl[i];
        if (n > 0) { char t[100]; sprintf_s(t, "%ld %s are not given back", n, kinds[i]); bad(t); told.gl[i] += n; }
    }
    fflush(stdout);
    return good;
}
}

// ---------------------------------------------------------------------------------------------- spoiled files
namespace {
struct Dice {
    uint64_t s;
    uint32_t operator()() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return uint32_t(s >> 16); }
    uint32_t operator()(size_t n) { return n ? uint32_t(((uint64_t((*this)()) << 32) ^ (*this)()) % n) : 0; }
};
std::vector<uint8_t> slurp(const std::wstring& path) {
    std::vector<uint8_t> v;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return v;
    _fseeki64(f, 0, SEEK_END);
    v.resize(size_t(_ftelli64(f)));
    _fseeki64(f, 0, SEEK_SET);
    if (!v.empty() && fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
    fclose(f);
    return v;
}
// Never into a file that is there: it may be a link to somebody else's.
bool spit(const std::wstring& path, const std::vector<uint8_t>& v) {
    DeleteFileW(path.c_str());
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wbx") || !f) return false;
    const bool ok = v.empty() || fwrite(v.data(), 1, v.size(), f) == v.size();
    return !fclose(f) && ok;
}
std::string spoil(std::vector<uint8_t>& v, Dice& d, size_t head) {
    static const uint32_t words[] = {0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x10000, 0xFFFF, 0x7FFF, 0, 1, 255, 256, 4096, 0x7FC00000};
    std::string what;
    for (int i = 0, n = 1 + int(d(3)); i < n && !v.empty(); ++i) {
        const size_t at = d(2) ? d((std::min)(head, v.size())) : d(v.size()), a = at & ~size_t(3);
        uint32_t w = 0;
        switch (d(4)) {
            case 0: v[at] ^= uint8_t(1u << d(8)); break;
            case 1: v[at] = uint8_t(d()); break;
            case 2: w = words[d(12)]; if (a + 4 <= v.size()) memcpy(&v[a], &w, 4); break;
            default: if (a + 4 <= v.size()) { memcpy(&w, &v[a], 4); w += d(9) - 4; memcpy(&v[a], &w, 4); }
        }
        char t[40]; sprintf_s(t, " %zu", at); what += t;
    }
    if (!d(4)) { v.resize(d(v.size() + 1)); what += " cut to " + std::to_string(v.size()); }
    return what;
}
int spoiled(const std::wstring& dir, int rounds, uint64_t seed) {
    static const struct { const wchar_t* name; size_t head; } k[] = {{L"people.trp", 4096}, {L"city.trc", 4096}, {L"rooms.trr", 2048}, {L"citizens.dat", 256}, {L"minds.dat", 256}, {L"city.tex", 256}, {L"people.tex", 256}};
    int in = 0;
    g_guard = true;
    for (int r = 0; r < rounds; ++r) {
        const auto& f = k[size_t(r) % (sizeof k / sizeof *k)];
        const std::wstring path = dir + L"\\trr_city\\" + f.name, aside = path + L".good";
        Dice d{(seed * 1000003ull + uint64_t(r) + 1) * 0x9E3779B97F4A7C15ull | 1};
        if (!MoveFileExW(path.c_str(), aside.c_str(), 0)) { printf("no %ls\n", f.name); return 1; }
        std::string what;
        { auto v = slurp(aside); what = spoil(v, d, f.head); if (!spit(path, v)) { MoveFileExW(aside.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING); printf("cannot write\n"); return 1; } }
        sprintf_s(g_doing, "seed %llu round %d %ls:%.200s", seed, r, f.name, what.c_str());
        g_now = r;
        g_said = 0;
        play();
        const Is a = is();
        in += a.city && a.folk && a.rooms && a.year;
        away();
        DeleteFileW(path.c_str());
        MoveFileExW(aside.c_str(), path.c_str(), 0);
        printf("%d %ls:%s -> town %d people %d rooms %d year %d walls %d%s%s\n", r, f.name, what.c_str(), a.city, a.folk, a.rooms, a.year, a.physics, g_said ? " | " : "", g_said ? g_lines[0] : "");
        fflush(stdout);
    }
    g_guard = false;
    printf("spoil: %d rounds, %d with everything there\n", rounds, in);
    return 0;
}
// Where the tables lie that our own reader goes by (rock.cpp, trg_textures): the sectors before them it only skips.
bool trg_tables(FILE* f, int64_t& from, int64_t& to, uint32_t& indices) {
    uint32_t head[2];
    if (fread(head, 4, 2, f) != 2 || _fseeki64(f, int64_t(head[1]) * 24 + 24, SEEK_CUR)) return false;
    from = _ftelli64(f);
    struct { int16_t lights; int8_t a, b; } c;
    int32_t rooms = 0, n = 0;
    if (fread(&c, 4, 1, f) != 1 || _fseeki64(f, c.a * 40 + c.b * 28, SEEK_CUR) || fread(&rooms, 4, 1, f) != 1) return false;
    for (int i = 0; i < rooms; ++i) {
        if (fread(&n, 4, 1, f) != 1 || _fseeki64(f, int64_t(n) * 44 + 4, SEEK_CUR) || fread(&n, 4, 1, f) != 1 || _fseeki64(f, int64_t(n) * 28, SEEK_CUR)) return false;
    }
    uint16_t ids[2];
    if (fread(ids, 2, 2, f) != 2) return false;
    _fseeki64(f, 2 * (ids[0] + (ids[0] & 1)), SEEK_CUR);
    to = _ftelli64(f) + 8;
    return fread(&indices, 4, 1, f) == 1;
}
int trgs(const std::wstring& file, const std::wstring& dir, int rounds, uint64_t seed) {
    static const uint32_t words[] = {0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x10000, 0xFFFF, 0x7FFF, 0, 1, 255, 256, 4096, 0xFFFFFF00};
    const bool home = file.find(L"GYM") != std::wstring::npos;
    const std::wstring all = dir + L"\\spoiled.TRG", part = dir + L"\\cut.TRG";
    int64_t from = 0, to = 0;
    uint32_t indices = 0;
    DeleteFileW(all.c_str());
    FILE* f = nullptr;
    if (!CopyFileW(file.c_str(), all.c_str(), TRUE) || _wfopen_s(&f, all.c_str(), L"rb") || !f || !trg_tables(f, from, to, indices)) { printf("no such .TRG\n"); return 1; }
    fclose(f);
    SetFileAttributesW(all.c_str(), FILE_ATTRIBUTE_NORMAL);
    int in = 0, refused = 0;
    g_guard = true;
    for (int r = 0; r < rounds; ++r) {
        Dice d{(seed * 1000003ull + uint64_t(r) + 1) * 0x9E3779B97F4A7C15ull | 1};
        g_now = r;
        std::string what;
        int n;
        if (r % 5 == 4) {
            const size_t cut = d(4) ? size_t(from) + d(size_t(to - from) - 10) : d(size_t(to) - 10);         // (behind them come eight bytes of other things)
            sprintf_s(g_doing, "seed %llu round %d .TRG cut to %zu", seed, r, cut);
            std::vector<uint8_t> v(cut);
            if (_wfopen_s(&f, all.c_str(), L"rb") || !f) return 1;
            fread(v.data(), 1, v.size(), f);
            fclose(f);
            spit(part, v);
            n = rig_trg(part.c_str(), home);
            if (n >= 0) { printf("a file cut to %zu, within its tables, is taken for whole\n", cut); ++g_fail; }
        } else {
            struct Patch { int64_t at; uint32_t was; } p[5];
            int k = 0;
            if (_wfopen_s(&f, all.c_str(), L"r+b") || !f) return 1;
            for (const int many = r ? 1 + int(d(4)) : 0; k < many; ++k) {
                const int64_t at = (d(10) < 7 ? from + int64_t(d(size_t(to - from))) : d(8) ? to + int64_t(d(size_t(indices) * 4)) : int64_t(d(8))) & ~int64_t(3);
                uint32_t w = 0;
                _fseeki64(f, at, SEEK_SET); fread(&w, 4, 1, f);
                p[k] = {at, w};
                switch (d(4)) { case 0: w ^= 1u << d(32); break; case 1: w = words[d(12)]; break; case 2: w += d(9) - 4; break; default: w = d(); }
                _fseeki64(f, at, SEEK_SET); fwrite(&w, 4, 1, f);
                what += " " + std::to_string(at);
            }
            fclose(f);
            sprintf_s(g_doing, "seed %llu round %d .TRG:%.200s", seed, r, what.c_str());
            n = rig_trg(all.c_str(), home);
            if (_wfopen_s(&f, all.c_str(), L"r+b") || !f) return 1;
            while (k--) { _fseeki64(f, p[k].at, SEEK_SET); fwrite(&p[k].was, 4, 1, f); }
            fclose(f);
        }
        if (!r) { printf("whole: %d pictures, tables from %lld to %lld\n", n, from, to); if (n < 0) ++g_fail; }
        ++(n >= 0 ? in : refused);
        fflush(stdout);
    }
    DeleteFileW(all.c_str()); DeleteFileW(part.c_str());
    g_guard = false;
    printf("trg: %d rounds, %d taken in, %d refused\n", rounds, in, refused);
    return g_fail != 0;
}
}

int main(int argc, char** argv) {
    const ULONGLONG born = GetTickCount64();
    setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
    wchar_t dir[MAX_PATH];
    GetModuleFileNameW(nullptr, dir, MAX_PATH);
    *wcsrchr(dir, L'\\') = 0;
    SetCurrentDirectoryW(dir);
    SetEnvironmentVariableW(L"LOCALAPPDATA", dir);         // nothing of the player's
    SetEnvironmentVariableW(L"APPDATA", dir);
    SetEnvironmentVariableW(L"TEMP", dir);
    SetEnvironmentVariableW(L"TMP", dir);
    const HMODULE gl = LoadLibraryW((std::wstring(dir) + L"\\opengl32.dll").c_str());
    g_alive = gl ? reinterpret_cast<long (*)(int)>(reinterpret_cast<void*>(GetProcAddress(gl, "fake_alive"))) : nullptr;
    g_halves = gl ? reinterpret_cast<long (*)()>(reinterpret_cast<void*>(GetProcAddress(gl, "fake_halves"))) : nullptr;
    if (!g_alive || !g_halves) { printf("no fake opengl32.dll here\n"); return 2; }
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    {
        char room[sizeof(SYMBOL_INFO) + 300] = {};
        auto* const q = reinterpret_cast<SYMBOL_INFO*>(room);
        q->SizeOfStruct = sizeof(SYMBOL_INFO); q->MaxNameLen = 280;
        DWORD64 off = 0;
        const DWORD64 at = reinterpret_cast<DWORD64>(&play);
        if (!SymFromAddr(GetCurrentProcess(), at, &off, q) || !q->Size) { printf("no symbols: shortage_rig.pdb is missing\n"); return 2; }
        g_play = q->Address; g_play_size = q->Size;
    }
    AddVectoredExceptionHandler(1, &crash);
    std::set_terminate(&ended);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CloseHandle(CreateThread(nullptr, 0, &watchman, nullptr, 0, nullptr));
    DllMain(GetModuleHandleW(nullptr), DLL_PROCESS_ATTACH, nullptr);
    const auto to_log = shortage::state().log.load();
    static void (*log_)(const char*) = to_log;
    shortage::state().log = [](const char* s) { hear(s); if (log_) log_(s); };

    const std::string mode = argc > 1 ? argv[1] : "count";
    if (mode == "spoil" || mode == "trg") {
        const int at = mode == "trg" ? 3 : 2;
        const int n = argc > at ? atoi(argv[at]) : 50;
        const uint64_t seed = argc > at + 1 ? uint64_t(atoi(argv[at + 1])) : 1;
        const int bad = mode == "spoil" ? spoiled(dir, n, seed) : argc > 2 ? trgs(std::wstring(argv[2], argv[2] + strlen(argv[2])), dir, n, seed) : 1;
        printf("RESULT: %s\n", bad ? "FAIL" : "ALL PASS");
        fflush(stdout);
        _exit(bad);
    }
    // Twice without a refusal: what is made once for good is not a leak.
    for (int i = 0; i < 2; ++i) { play(); if (!i) { const Is a = is(); printf("town %d people %d rooms %d year %d machines %d walls %d\n", a.city, a.folk, a.rooms, a.year, a.machines, a.physics); } away(); }
    Holds base = holds();
    g_count = 1; play(); g_count = 0; away();
    const Holds then = holds();
    printf("shut: %.1f MB held, a round more %+lld bytes; %ld pictures %ld buffers %ld programs\n", base.bytes / 1048576.0, static_cast<long long>(then.bytes - base.bytes), base.gl[0], base.gl[1], base.gl[2]);
    base = then;
    std::vector<Place*> all;
    for (Place& p : g_place) if (p.hash) all.push_back(&p);
    std::sort(all.begin(), all.end(), [](const Place* a, const Place* b) { return a->most != b->most ? a->most > b->most : a->hash < b->hash; });
    long sum = 0;
    for (const Place* p : all) sum += p->n;
    printf("%zu places ask %ld times\n", all.size(), sum);
    fflush(stdout);
    const int from = argc > 2 ? atoi(argv[2]) : 0, to = argc > 3 ? atoi(argv[3]) : INT_MAX;
    const bool loud = argc > 4;
    if (mode == "count") {
        for (size_t i = 0; i < all.size() && i < 80; ++i) { printf("%5zu %7ld x, most %9zu: ", i, all[i]->n, all[i]->most); tell(*all[i]); }
    } else if (mode == "sweep") {
        int done = 0;
        char only[80] = "";                                // RIG_ONLY=made.h: only the places on whose way that stands
        GetEnvironmentVariableA("RIG_ONLY", only, sizeof only);
        for (int i = from; i < int(all.size()) && i < to; ++i) if (!only[0] || names(*all[size_t(i)], only)) for (int end = 0; end < (all[size_t(i)]->n > 1 ? 2 : 1); ++end) {
            g_now = i;
            g_nth = end ? all[size_t(i)]->n : 1;
            g_want = all[size_t(i)]->hash.load();
            if (!round_(base, loud)) { printf("    (%s of %ld) ", end ? "the last" : "the first", all[size_t(i)]->n); tell(*all[size_t(i)]); }
            ++done;
        }
        printf("sweep %d..%d: %d rounds, %d wrong\n", from, (std::min)(to, int(all.size())), done, g_fail);
    } else if (mode == "from") {
        const int steps = (std::max)(1, from);
        for (int i = 0; i < steps; ++i) {
            g_now = i;
            g_after = long(double(sum) * i / steps * (double(i) / steps));       // closer together at the beginning
            const long n = g_after;
            if (!round_(base, true)) printf("    (from request %ld on)\n", n);
        }
        printf("from: %d rounds, %d wrong\n", steps, g_fail);
    }
    g_want = 0; g_after = -1; g_now = -2;
    play();
    const Is a = is();
    if (!(a.city && a.folk && a.rooms && a.year && a.machines && a.physics)) { ++g_fail; printf("WRONG: afterwards the town does not open\n"); }
    away();
    PROCESS_MEMORY_COUNTERS m = {sizeof m};
    GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m);
    printf("%.0f s; at most %.0f MB committed\n", (GetTickCount64() - born) / 1000., m.PeakPagefileUsage / 1048576.);
    printf("RESULT: %s (%d)\n", g_fail ? "FAIL" : "ALL PASS", g_fail);
    fflush(stdout);
    _exit(g_fail ? 1 : 0);
}
