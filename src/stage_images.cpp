// Several stages in memory at once: see stage_images.h.
#include "stage_images.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "wide_tex.h"

namespace trmod {
#ifdef STAGE_BOX
uint8_t* stage_exe();
#endif
namespace images {

uint8_t* g_pool = nullptr;
uint8_t* g_pool_at = nullptr;

namespace {

template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> T& at(void* p, uint32_t off) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
uint8_t* iface() { return global<uint8_t*>(tr1::RVA_IFACE_PTR); }
#ifdef STAGE_BOX               // (test/stage_box.h: the engine without the exe)
uint8_t* exe() { return stage_exe(); }
#else
uint8_t* exe() { return reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)); }
#endif

struct Span { uint32_t lo, hi; };
// Not a stage's: these stay as they are when stages change (sorted).
constexpr Span k_run[] = {
    {0x105000, 0x105A70},      // the C library
    {0x105E10, 0x11B000},      // the menus' rings and texts, the two random numbers, the matrix stack
    {0x11FB88, 0x120D28},      // the C library; the texts of the ammunition counter
    {0x126288, 0x1262B8},      // clocks of water and blinking things
    {0x1262C0, 0x1262C8},      // how long the health bar still shows
    {0x12664C, 0x126650},      // texts on the screen: how many
    {0x12CB30, 0x12CD30},      // the sounds that play (stages.cpp: their numbers are a stage's)
    {0x12D1C0, 0x12E7C0},      // texts on the screen
    {0x2C58B8, 0x2CB010},      // the language's texts, the list of saves, loading fade
    {0x2CB8D8, 0x2CB960},      // time between two ticks, the renderer's clock, its view
    {0x314304, 0x314340},      // field of view, the view the picture was drawn with
    {0x314B48, 0x314B60},
    {0x41D178, 0x41D180},      // record and replay
    {0x41D778, 0x41D77C},      // the track that plays
    {0x420380, 0x420384},      // input
    {0x420A74, 0x420A78},
    {0x420CC0, 0x420CF8},      // the input block with the angles the mouse turns
    {0x4F45C0, 0x4F4BCC},      // the save block: start records; what lies between is the counters of the stage
    {0x4F4BEA, 0x4F4BEB},      // New Game+
    {0x4F4BF8, 0x4F4C23},      // the counters of the run
    {0x4F4C26, 0x4FADC0},
};

// The pool: the first part for a level started the game's own way (Lara's Home with its city is the largest), then
// one piece for each stage laid beside it.
constexpr uint32_t FIRST_PIECE = 0x10000000, PIECE = 0x2000000;   // 256 MiB, then 8 of 32
constexpr int PIECES = static_cast<int>((POOL_SIZE - FIRST_PIECE) / PIECE);

constexpr int CLASSES = 4;     // the exe's texture classes 1..3 belong to a level
struct Stage {
    int level = -1;
    bool set = false;          // laid aside
    uint8_t* data = nullptr;
    uint32_t tex[CLASSES] = {};
    int32_t slices = 0;
    uint16_t* list = nullptr;
    int32_t iface_level = 0, iface_game[3] = {};
    uint8_t iface_wear[10] = {};   // her outfit (int32) and what the holsters hold
};
constexpr int MAX_STAGES = PIECES + 1;
Stage g_stages[MAX_STAGES];
int g_live = -1;               // index into g_stages
uint8_t* g_look = nullptr;     // peek(): the live .data meanwhile
uint8_t* piece(int slot) {     // slot 0 has the large first part of the pool
    return slot == 0 ? g_pool : g_pool + FIRST_PIECE + static_cast<uint32_t>(slot - 1) * PIECE;
}

}
// Windows counts all of it as used, whoever touches it: 512 MiB of which Home takes 40 and a stage beside it 6 to 22.
bool pool_grant(int slot) {
    if (!g_pool || slot < 0 || slot >= MAX_STAGES) return false;
    constexpr uint32_t HOME = 0x8000000;       // 128 MiB: a level file of fifty would fit
    if (VirtualAlloc(piece(slot), slot ? PIECE : HOME, MEM_COMMIT, PAGE_READWRITE)) return true;
    log("images: no memory for piece %d of the level memory (%lu)", slot, GetLastError());
    return false;
}
namespace {
constexpr uint32_t DATA_SIZE = DATA_HI - DATA_LO;
constexpr uint32_t IFACE_LEVEL_GAME = 0xAEC;       // int32[3]: game, challenge bit, outfit of the level that is loaded

template <class F>
void each_span(F f) {          // f(offset into .data, bytes) for all that is a stage's
    uint32_t a = DATA_LO;
    for (const Span& s : k_run) {
        if (s.lo > a) f(a - DATA_LO, s.lo - a);
        a = s.hi;
    }
    if (a < DATA_HI) f(a - DATA_LO, DATA_HI - a);
}
constexpr Span k_crt[] = {{0x105000, 0x105A70}, {0x11FB88, 0x120D00}};   // never touched
void all_out(uint8_t* to) {
    memcpy(to + (k_crt[0].hi - DATA_LO), g_base + k_crt[0].hi, k_crt[1].lo - k_crt[0].hi);
    memcpy(to + (k_crt[1].hi - DATA_LO), g_base + k_crt[1].hi, DATA_HI - k_crt[1].hi);
}
void all_in(const uint8_t* from) {
    memcpy(g_base + k_crt[0].hi, from + (k_crt[0].hi - DATA_LO), k_crt[1].lo - k_crt[0].hi);
    memcpy(g_base + k_crt[1].hi, from + (k_crt[1].hi - DATA_LO), DATA_HI - k_crt[1].hi);
}
void copy_out(uint8_t* to) {
    each_span([&](uint32_t off, uint32_t n) { memcpy(to + off, g_base + DATA_LO + off, n); });
}
void copy_in(const uint8_t* from) {
    each_span([&](uint32_t off, uint32_t n) { memcpy(g_base + DATA_LO + off, from + off, n); });
}

uint32_t* names() { return reinterpret_cast<uint32_t*>(exe() + wide::X_TEX_NAMES); }
int32_t& slices() { return reinterpret_cast<int32_t*>(exe() + wide::X_CLASSES + wide::CLASS * 0x1C)[2]; }
void rebind() {
    int32_t* const bound = reinterpret_cast<int32_t*>(exe() + wide::X_BOUND);
    for (int i = 0; i < 4; ++i) bound[i] = -1;
}

bool memory(Stage& s) {
    if (!s.data) s.data = static_cast<uint8_t*>(VirtualAlloc(nullptr, DATA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!s.list) s.list = static_cast<uint16_t*>(VirtualAlloc(nullptr, wide::LIST_CAP * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    return s.data && s.list;
}
void outside_out(Stage& s) {   // what of the live stage lies outside the .data
    for (int i = 1; i < CLASSES; ++i) s.tex[i] = names()[i];
    s.slices = slices();
    memcpy(s.list, wide::list(), wide::MAX_IDS * 2);
    s.iface_level = at<int32_t>(iface(), tr1::IFACE_LEVEL);
    memcpy(s.iface_game, iface() + IFACE_LEVEL_GAME, 12);
    memcpy(s.iface_wear, iface() + tr1::IFACE_OUTFIT, sizeof s.iface_wear);
}
void outside_in(const Stage& s) {
    for (int i = 1; i < CLASSES; ++i) names()[i] = s.tex[i];
    slices() = s.slices;
    memcpy(wide::list(), s.list, wide::MAX_IDS * 2);
    at<int32_t>(iface(), tr1::IFACE_LEVEL) = s.iface_level;
    memcpy(iface() + IFACE_LEVEL_GAME, s.iface_game, 12);
    memcpy(iface() + tr1::IFACE_OUTFIT, s.iface_wear, sizeof s.iface_wear);
    rebind();
}
int find(int level) {
    for (int i = 0; i < MAX_STAGES; ++i)
        if (g_stages[i].set && g_stages[i].level == level) return i;
    return -1;
}

// ---- the interface while a stage is loaded beside the live one: nothing is heard, shown, counted or freed ----

int __fastcall no_clock(void*) { return 0; }
void __fastcall nothing() {}
void __fastcall nothing_int(int) {}
void __fastcall nothing_ptr(void*) {}
void __fastcall no_track(const char*, int, int, int) {}
struct Quiet {
    struct Slot { uint32_t off; void* with; void* was; };
    Slot s[8] = {{0x80, reinterpret_cast<void*>(&no_clock), nullptr},
                 {0xB0, reinterpret_cast<void*>(&nothing), nullptr},     {0x188, reinterpret_cast<void*>(&nothing_ptr), nullptr},
                 {0x268, reinterpret_cast<void*>(&nothing_int), nullptr}, {0x298, reinterpret_cast<void*>(&nothing_int), nullptr},
                 {0x2A0, reinterpret_cast<void*>(&no_track), nullptr},   {0x2A8, reinterpret_cast<void*>(&nothing), nullptr},
                 {0x2B0, reinterpret_cast<void*>(&nothing_int), nullptr}};
    // the variables of the interface a level start writes (the keys between them go on being the player's)
    static constexpr Span k_vars[8] = {{0x340, 0x378}, {0x6BC, 0x6C0}, {0x6E4, 0x6E8}, {0x7E0, 0x7FC},
                                       {0x824, 0x828}, {0x840, 0x850}, {0xA8E, 0xA94}, {0xAE4, 0xAF8}};
    uint8_t vars[8][0x38];
    Quiet() {
        input_gate_mute(true);                 // (not the slot of the poll: another thread watches it, gate.cpp)
        for (int i = 0; i < 8; ++i) memcpy(vars[i], iface() + k_vars[i].lo, k_vars[i].hi - k_vars[i].lo);
        for (Slot& q : s) {
            q.was = at<void*>(iface(), q.off);
            at<void*>(iface(), q.off) = q.with;
        }
        at<int32_t>(iface(), 0x6BC) = 1;       // film mode: no picture, no fade, no wait
    }
    ~Quiet() {
        for (int i = 0; i < 8; ++i) memcpy(iface() + k_vars[i].lo, vars[i], k_vars[i].hi - k_vars[i].lo);
        for (Slot& q : s) at<void*>(iface(), q.off) = q.was;
        input_gate_mute(false);
    }
};

}  // namespace

bool ready() { return g_pool != nullptr && g_live >= 0 && wide::list() != nullptr; }
int here() { return g_live >= 0 ? g_stages[g_live].level : -1; }
bool resident(int level) { return find(level) >= 0; }
int wears(int level) {
    const int i = find(level);
    int32_t o = 0;
    if (i >= 0) memcpy(&o, g_stages[i].iface_wear, sizeof o);
    return o;
}
const uint8_t* data(int level) { return data_mut(level); }
uint8_t* data_mut(int level) {
    const int i = find(level);
    return i < 0 ? nullptr : g_stages[i].data;
}

void drop(int level) {
    const int i = find(level);
    if (i < 0) return;
    Stage& s = g_stages[i];
    // its meshes: the game's own routine, with this stage's handles in place for a moment
    if (peek(level)) {
        reinterpret_cast<void (*)()>(g_base + 0x95050)();
        unpeek();
    }
    s.set = false;
    uint32_t gone[CLASSES - 1];
    for (int k = 1; k < CLASSES; ++k) gone[k - 1] = s.tex[k];
    wide::delete_textures(CLASSES - 1, gone);
    log("images: level %d let go", level);
}
void drop_all() {
    for (const Stage& s : g_stages)
        if (s.set) drop(s.level);
}

void starting(int level, bool keep) {
    if (!g_pool) return;
    if (!keep) drop_all();
    // (what the live stage has on the card is replaced by the game)
    if (level == 0) {
        if (g_stages[0].set) drop(0);
        g_live = 0;
    } else if (g_live <= 0) {
        g_live = 1;
        while (g_live < MAX_STAGES - 1 && g_stages[g_live].set) ++g_live;
        if (g_stages[g_live].set) drop(g_stages[g_live].level);
    }
    if (!pool_grant(g_live)) g_live = 0;                    // (the first part is always there)
    g_stages[g_live].level = level;
    g_pool_at = piece(g_live);
}

bool load(int level, const uint8_t* block, void (*finish)(int level)) {
    if (!ready() || g_look || level == here()) return false;
    if (resident(level)) drop(level);
    int slot = -1;
    for (int i = MAX_STAGES - 1; i > 0 && slot < 0; --i)    // (the first part is Home's)
        if (i != g_live && !g_stages[i].set) slot = i;
    if (level == 0) slot = g_live == 0 || g_stages[0].set ? -1 : 0;
    if (slot < 0) return false;
    Stage& now = g_stages[g_live];
    Stage& s = g_stages[slot];
    if (!memory(now) || !memory(s) || !pool_grant(slot)) return false;
    all_out(now.data);
    outside_out(now);
    bool ok = false;
    {
        Quiet quiet;
        g_pool_at = piece(slot);
        for (int i = 1; i < CLASSES; ++i) names()[i] = 0;
        slices() = 32;                               // (its list decides: wide::slices_for)
        wide::g_beside = true;
        for (int i = 1; i < CLASSES; ++i) reinterpret_cast<void (*)(int)>(exe() + wide::X_CREATE_CLASS)(i);
        rebind();
        if (block) memcpy(g_base + 0x4F45C0, block, 0x6800);
        else memset(g_base + 0x4F4BCC, 0, 0x1C);       // time, shots, kills, secrets, pickups
        lara_hd_tidy(true);
        ok = reinterpret_cast<int (*)(int, int)>(g_base + 0x40F70)(block ? 0x19 : level, 1) != 0;
        if (ok && finish) finish(level);
        wide::g_beside = false;
        s.level = level;
        all_out(s.data);
        outside_out(s);
        s.set = ok;
    }
    all_in(now.data);
    outside_in(now);
    g_pool_at = piece(g_live);
    return ok;
}

bool take(int level) {
    const int i = find(level);
    if (!ready() || g_look || i < 0) return false;
    Stage& now = g_stages[g_live];
    if (!memory(now)) return false;
    copy_out(now.data);
    outside_out(now);
    now.set = true;
    copy_in(g_stages[i].data);
    outside_in(g_stages[i]);
    g_stages[i].set = false;
    g_live = i;
    return true;
}

bool peek(int level) {
    const int i = find(level);
    if (!ready() || g_look || i < 0) return false;
    static uint8_t* const mem = static_cast<uint8_t*>(VirtualAlloc(nullptr, DATA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!mem || !memory(g_stages[g_live])) return false;
    copy_out(mem);
    outside_out(g_stages[g_live]);
    copy_in(g_stages[i].data);
    outside_in(g_stages[i]);
    g_look = mem;
    return true;
}
bool peeking() { return g_look != nullptr; }
void unpeek() {
    if (!g_look) return;
    copy_in(g_look);
    outside_in(g_stages[g_live]);
    g_look = nullptr;
}

#include "stage_two.inl"

}  // namespace images
}  // namespace trmod
