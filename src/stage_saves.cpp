// A save slot of the game holds one stage: the one she is in. The others she has been in lie in a file of our own
// beside it (docs/STAGES.md, "Saving"): %LOCALAPPDATA%\TRR\Stages\slot_NN.trs, written when the game writes slot NN,
// and found again by the contents of the block that is loaded, so a slot saved without the mod simply has none.
//
// Lara's Home has no slot: what she did in the stages lies in home.trs, written whenever she comes home, and beside
// each save of Home's own journal (home_resume.inl). Home started anew reads it, however the last visit ended.
#include <io.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "stage_images.h"
#include "kept_file.h"
#include "shortage.h"
#include "stages.h"
#include "test_guard.h"

namespace trmod {
namespace stages {
namespace {

constexpr uint32_t RVA_BLOCK = 0x4F45C0, BLOCK = 0x6800, BLOCK_DATA = 0x6F0;   // (from there on: the stage's things)
constexpr uint32_t RVA_SNAPSHOT = 0x3C3C0;
constexpr uint32_t IFACE_WRITE_SLOT = 0xD8;          // int (int slot, const void* block)
constexpr uint32_t MAGIC = 0x31535254, VERSION = 2;  // "TRS1"
constexpr int LEVELS = 32, ENTRY = 64;               // a block under ENTRY + level: that stage as she came into it last
constexpr int TWO = 128;                             // under TWO + level: that stage of Tomb Raider II, its own save block

struct Head {
    uint32_t magic = MAGIC, version = VERSION, stages = 0;
    uint64_t of = 0;           // the block this file belongs to
    Run run;
    uint32_t words = 0;        // behind the stages: so many bytes of what Home's story knew when she went (quest.cpp)
};
struct StageHead { int32_t level; uint32_t packed; uint64_t sum; };

uint64_t sum_of(const uint8_t* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
uint64_t name_of(const uint8_t* block) {              // the save's number and the stage's things, not the running clock
    return sum_of(block + BLOCK_DATA, BLOCK - BLOCK_DATA) ^ static_cast<uint64_t>(*reinterpret_cast<const uint32_t*>(block + 8)) << 32;
}

std::wstring folder(bool make) {
    wchar_t root[MAX_PATH] = {};
    std::wstring dir;
    if (cfg_testing()) {       // a test keeps its own
        const DWORD n = GetTempPathW(MAX_PATH, root);
        if (!n || n >= MAX_PATH) return {};
        dir = std::wstring(root) + L"trr_stages_test";
    } else {
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
        if (!n || n > MAX_PATH - 50) return {};
        dir = std::wstring(root) + L"\\TRR";
        if (make) CreateDirectoryW(dir.c_str(), nullptr);
        dir += L"\\Stages";
    }
    if (make && !CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    return dir;
}
std::wstring file_of(const std::wstring& dir, int slot) {
    wchar_t n[32];
    swprintf_s(n, L"\\slot_%02d.trs", slot);
    return dir + n;
}

// Runs of zeros: {bytes as they are, zeros} pairs of 16 bits.
void pack(const uint8_t* p, size_t n, std::vector<uint8_t>& out) {
    for (size_t i = 0; i < n;) {
        size_t a = i;
        while (a < n && a - i < 65000 && !(a + 4 <= n && !p[a] && !p[a + 1] && !p[a + 2] && !p[a + 3])) ++a;
        size_t z = a;
        while (z < n && z - a < 65000 && !p[z]) ++z;
        const uint16_t two[2] = {static_cast<uint16_t>(a - i), static_cast<uint16_t>(z - a)};
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(two), reinterpret_cast<const uint8_t*>(two) + 4);
        out.insert(out.end(), p + i, p + a);
        i = z;
    }
}
bool unpack(const uint8_t* p, size_t n, std::vector<uint8_t>& out) {
    out.clear();
    for (size_t i = 0; i + 4 <= n;) {
        uint16_t two[2];
        memcpy(two, p + i, 4);
        i += 4;
        if (i + two[0] > n || out.size() + two[0] + two[1] > BLOCK) return false;
        out.insert(out.end(), p + i, p + i + two[0]);
        out.insert(out.end(), two[1], 0);
        i += two[0];
    }
    return out.size() == BLOCK;
}

Blocks g_blocks;               // by level: stages she has been in that are not in memory
std::vector<uint8_t> g_entry;  // the live stage as she came into it on foot
int g_entry_level = -1;

using WriteSlot = int(__fastcall*)(int, const void*);
WriteSlot g_write_slot = nullptr;

// The live stage by the game's own routine. The save block is as before afterwards.
void snapshot(std::vector<uint8_t>& to) {
    uint8_t* const live = g_base + RVA_BLOCK;
    static uint8_t keep[BLOCK];                       // (game thread) Nothing may be asked for once the block is another's:
    to.resize(BLOCK);                                 // if there is no memory, that has to show before.
    memcpy(keep, live, BLOCK);
    reinterpret_cast<void (*)(int)>(g_base + RVA_SNAPSHOT)(0);
    memcpy(to.data(), live, BLOCK);
    memcpy(live, keep, BLOCK);
}
// The snapshots of the stages laid aside.
void collect(Blocks& to) {
    for (int level = 1; level < LEVELS; ++level) {    // (Home keeps a journal of its own)
        if (level == images::here() || !images::resident(level) || !been_in(level)) continue;
        std::vector<uint8_t> block(BLOCK);            // (before the peek: what is thrown while she looks would leave her there)
        std::vector<uint8_t>& its = to[level];
        if (!images::peek(level)) { to.erase(level); continue; }
        its.swap(block);
        snapshot(its);
        images::unpeek();
    }
    for (const auto& [level, block] : g_blocks)
        if (!to.count(level) && level != images::here()) to[level] = block;
}

int __fastcall write_slot_hook(int slot, const void* block) {
    if (images::save_refused()) return 0;                                   // (0: the game's list of saves stays as it is)
    const int r = g_write_slot(slot, block);
    // (the hook stays when the player changes to another of the three games: its slots have the same numbers)
    if (r && !(*reinterpret_cast<int (**)()>(*reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR) + tr1::IFACE_CB_GET_GAME))())
        shortage::spare(shortage::Tick, [&] { write_beside(slot, static_cast<const uint8_t*>(block)); });
    return r;
}

}  // namespace

namespace {

std::vector<uint8_t> file_bytes(const Blocks& all, uint64_t of, const std::string& words = {}) {
    Head h;
    h.words = static_cast<uint32_t>(words.size());
    h.stages = static_cast<uint32_t>(all.size());
    h.of = of;
    h.run = run_now();
    std::vector<uint8_t> out(reinterpret_cast<uint8_t*>(&h), reinterpret_cast<uint8_t*>(&h) + sizeof h);
    for (const auto& [level, b] : all) {
        std::vector<uint8_t> p;
        pack(b.data(), b.size(), p);
        const StageHead s = {level, static_cast<uint32_t>(p.size()), sum_of(b.data(), b.size())};
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(&s), reinterpret_cast<const uint8_t*>(&s) + sizeof s);
        out.insert(out.end(), p.begin(), p.end());
    }
    out.insert(out.end(), words.begin(), words.end());
    return out;
}
// Somebody else (a scanner, a backup) may have the file open just now: a fifth of a second is waited for him.
bool move_file(const std::wstring& from, const std::wstring& to, DWORD how) {
    for (int i = 0; i < 10; ++i) {
        if (MoveFileExW(from.c_str(), to.c_str(), how)) return true;
        if (!kept::held()) break;
        Sleep(20);
    }
    return false;
}
// What lies there goes to `other`, if that is named, once the new one is whole on the disk: not before. A new one that is whole and
// cannot take its place stays beside it as *.part (read_beside() looks there too).
bool write_file(const std::wstring& path, const std::vector<uint8_t>& out, const std::wstring& other = {}) {
    const std::wstring part = path + L".part";
    FILE* f = nullptr;
    for (int i = 0; i < 10 && _wfopen_s(&f, part.c_str(), L"wb") == EACCES; ++i) Sleep(20);
    if (!f) return false;
    const bool ok = fwrite(out.data(), 1, out.size(), f) == out.size() && !fflush(f) && !_commit(_fileno(f));
    const bool whole = !fclose(f) && ok;
    const bool there = !other.empty() && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    const bool aside = whole && there && move_file(path, other, MOVEFILE_REPLACE_EXISTING);
    if (whole && aside == there && move_file(part, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    if (aside) move_file(other, path, 0);
    if (!whole) DeleteFileW(part.c_str());
    return false;
}
// False: no such file, or not the one that belongs to `want`. A stage that is damaged is left out.
bool read_file(const std::wstring& path, uint64_t want, Blocks& to, Run* run, std::string* words = nullptr) {
    std::vector<uint8_t> in;
    int got = -1;
    for (int i = 0; i < 4 && got < 0; ++i) got = kept::bytes(path, in, 4 << 20);
    if (got < 0) log("stages: a file of hers is there and cannot be read now (%ls)", path.c_str() + path.find_last_of(L'\\') + 1);
    Head h;
    if (got <= 0 || in.size() < sizeof h) return false;
    memcpy(&h, in.data(), sizeof h);
    if (h.magic != MAGIC || h.version != VERSION || h.of != want) return false;
    size_t at = sizeof h;
    for (uint32_t i = 0; i < h.stages; ++i) {
        StageHead s;
        if (at + sizeof s > in.size()) break;
        memcpy(&s, in.data() + at, sizeof s);
        at += sizeof s;
        std::vector<uint8_t> b;
        if (s.packed > in.size() - at) break;
        if (s.level >= 0 && s.level < TWO + LEVELS && unpack(in.data() + at, s.packed, b) && sum_of(b.data(), b.size()) == s.sum)
            to[s.level] = std::move(b);
        at += s.packed;
    }
    if (words && h.words <= in.size() - at) words->assign(reinterpret_cast<const char*>(in.data()) + at, h.words);
    *run = h.run;
    return true;
}

constexpr uint64_t OF_HOME = 0x454D4F48;             // "HOME": belongs to no slot
std::mutex g_home_mx;          // home.trs is written on a thread
std::atomic<bool> g_home_known{false};   // what lies in it comes from this run of the game's life
struct Recall {                // a save of Home's journal that is being loaded
    bool asked = false, found = false;
    Blocks blocks;
    Run run;
} g_recall;
std::wstring beside_journal(const std::wstring& dir, unsigned long long id) {
    wchar_t n[32];
    swprintf_s(n, L"\\%016llX.stages", id);
    return dir + n;
}

}  // namespace

bool write_beside(int slot, const uint8_t* block) {
    const std::wstring dir = folder(true);
    if (dir.empty()) return false;
    Blocks all;
    collect(all);
    const std::wstring path = file_of(dir, slot);
    if (all.empty() && !(run_now().seen & ~(1u << images::here()))) {
        DeleteFileW(path.c_str());
        DeleteFileW((path + L".part").c_str());
        return true;
    }
    const size_t stages = all.size();
    if (!g_entry.empty() && g_entry_level == images::here()) all[ENTRY + g_entry_level] = g_entry;
    const std::vector<uint8_t> out = file_bytes(all, name_of(block), quest_home_state());
    if (!write_file(path, out)) {
        log("stages: slot %d: the stages left behind could not be written", slot);
        return false;
    }
    log("stages: slot %d: %zu stages left behind saved beside it (%zu bytes)", slot, stages, out.size());
    return true;
}

bool read_beside(const uint8_t* block, Run* run) {
    const bool known = g_home_known;
    forget_block(-1);
    g_home_known = known;                            // (a save that is loaded is most often one of this life)
    quest_home_state(std::string());
    const std::wstring dir = folder(false);
    if (dir.empty()) return false;
    const uint64_t want = name_of(block);
    for (int slot = 0; slot < 100; ++slot) {
        std::string words;
        const std::wstring path = file_of(dir, slot);
        if (!read_file(path, want, g_blocks, run, &words) && !read_file(path + L".part", want, g_blocks, run, &words)) continue;
        quest_home_state(words);
        for (auto it = g_blocks.begin(); it != g_blocks.end();) {
            if (it->first < ENTRY || it->first >= TWO) { ++it; continue; }
            g_entry_level = it->first - ENTRY;
            g_entry = std::move(it->second);
            it = g_blocks.erase(it);
        }
        log("stages: this save has %zu more stages beside it (slot %d)", g_blocks.size(), slot);
        return true;
    }
    return false;
}

void keep_home() {
    const std::wstring dir = folder(true);
    if (dir.empty() || kept::second()) return;
    Blocks all;
    collect(all);
    if (all.empty() && !(run_now().seen & ~1u)) return;   // (she has been nowhere: what lies there stays)
    shortage::spare(shortage::Tick, [&] { std::thread([dir, out = file_bytes(all, OF_HOME), known = g_home_known.load(), n = all.size()] {
        const std::lock_guard<std::mutex> lock(g_home_mx);
        bool ok = false;
        shortage::spare(shortage::Tick, [&] {
            for (int i = 0; i < 5 && !ok; ++i)
                ok = write_file(dir + L"\\home.trs", out, known || g_home_known ? std::wstring() : dir + L"\\home.1.trs");   // (another life's)
        });
        if (ok) g_home_known = true;
        log("stages: %zu stages kept for Home (%zu bytes)%s", n, out.size(), ok ? "" : ": NOT written");
    }).detach(); });
}
bool recall_home(Run* run) {
    forget_block(-1);
    if (g_recall.asked) {                            // a save of the journal: what lies beside it, or nothing, as when it was made
        const bool found = g_recall.found;
        g_blocks = std::move(g_recall.blocks);
        *run = g_recall.run;
        g_recall = Recall();
        g_home_known = false;
        log("stages: Home's save %s", found ? "has its stages beside it" : "knows of no stages: they begin anew");
        return found;
    }
    if (cfg_testing() && !cfg_int(L"test", L"stages_home", 0)) return false;   // (a test begins where nothing has been)
    const std::wstring dir = folder(false);
    const std::lock_guard<std::mutex> lock(g_home_mx);
    if (dir.empty() || !read_file(dir + L"\\home.trs", OF_HOME, g_blocks, run)) return false;
    g_home_known = true;
    log("stages: %zu stages as she left them, from her last time at home", g_blocks.size());
    return true;
}
void keep_beside(const std::wstring& dir, unsigned long long id) {
    Blocks all;
    if (!joined()) return;
    collect(all);
    if (!all.empty() && !write_file(beside_journal(dir, id), file_bytes(all, id))) log("stages: nothing kept beside Home's save");
}
void recall_from(const std::wstring& dir, unsigned long long id) {
    g_recall = Recall();
    g_recall.asked = true;
    g_recall.found = read_file(beside_journal(dir, id), id, g_recall.blocks, &g_recall.run);
}
bool recalling() { return g_recall.asked; }

void lay_by() {                // every stage she has been in, the live one too: they are about to leave memory
    Blocks all;
    collect(all);
    const int live = images::here();
    if (live > 0 && been_in(live)) snapshot(all[live]);
    g_blocks = std::move(all);
}
void note_entry() {
    g_entry_level = images::here();
    snapshot(g_entry);
}
bool has_two(int level) { return g_blocks.count(TWO + level) != 0; }
std::vector<uint8_t> two_block(int level) {
    const auto it = g_blocks.find(TWO + level);
    return it == g_blocks.end() ? std::vector<uint8_t>() : it->second;
}
void keep_two(int level, const std::vector<uint8_t>& block) {               // empty: she begins it anew
    if (block.size() == BLOCK) g_blocks[TWO + level] = block;
    else g_blocks.erase(TWO + level);
}
bool entry_known(int level) { return level > 0 && g_entry_level == level && !g_entry.empty(); }

// The runner's level 0x19 is about to load the save block: one of ours goes into it. What belongs to the run is put back
// by run_part_back() when the level has been loaded.
namespace {
constexpr struct { uint32_t lo, hi; } k_run_part[] = {{0x4F45C0, 0x4F4BCC}, {0x4F4BEA, 0x4F4BEB}, {0x4F4BF8, 0x4F4C23}, {0x4F4C26, 0x4F4CB0}};
std::vector<uint8_t> g_run_part;
void start_block(const std::vector<uint8_t>& b) {
    g_run_part.assign(g_base + RVA_BLOCK, g_base + RVA_BLOCK + BLOCK);
    memcpy(g_base + RVA_BLOCK, b.data(), BLOCK);
}
}  // namespace
// Of the run's counters those that belong to this level (its secrets found, its tricks begun) go back to what they were when
// she came in: what she finds there again would count twice. The game puts them to their first values as a level begins, by a
// list of its own (0x487A0); which bits those are, it shows itself.
void own_counters_as_entered(int level) {
    constexpr uint32_t LO = 0x4F4BF8, HI = 0x4F4C74, RESET = 0x487A0;
    uint8_t* const live = g_base + LO;
    int32_t& number = *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    const int32_t number_was = number;
    uint8_t was[HI - LO], from_ones[HI - LO];
    memcpy(was, live, sizeof was);
    number = level;
    memset(live, 0xFF, sizeof was);
    reinterpret_cast<void (*)()>(g_base + RESET)();
    memcpy(from_ones, live, sizeof was);
    memset(live, 0, sizeof was);
    reinterpret_cast<void (*)()>(g_base + RESET)();
    for (uint32_t i = 0; i < sizeof was; ++i) {
        const uint8_t its = static_cast<uint8_t>(~from_ones[i] | live[i]);   // (put to 0, or put to 1)
        uint8_t& run = g_run_part[LO - RVA_BLOCK + i];
        run = static_cast<uint8_t>((g_entry[LO - RVA_BLOCK + i] & its) | (run & ~its));
    }
    memcpy(live, was, sizeof was);
    number = number_was;
}
bool start_as_entered(int level) {
    if (!entry_known(level)) return false;
    start_block(g_entry);
    own_counters_as_entered(level);
    return true;
}
bool start_as_left(int level) {
    const auto it = g_blocks.find(level);
    if (it == g_blocks.end()) return false;
    start_block(it->second);
    g_blocks.erase(it);
    return true;
}
void run_part_back() {
    if (g_run_part.empty()) return;
    for (const auto& s : k_run_part) memcpy(g_base + s.lo, g_run_part.data() + (s.lo - RVA_BLOCK), s.hi - s.lo);
    g_run_part.clear();
}

const uint8_t* block_of(int level) {
    const auto it = g_blocks.find(level);
    return it == g_blocks.end() ? nullptr : it->second.data();
}
void forget_block(int level) {
    if (level >= 0) {
        g_blocks.erase(level);
        return;
    }
    g_blocks.clear();
    g_entry.clear();
    g_entry_level = -1;
    g_home_known = false;                            // another life begins: Home's file is the one before's
}

bool slot_test(int slot, const uint8_t* block) {
    uint8_t* const ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (!ifc || !g_write_slot) return false;
    const WriteSlot was = g_write_slot;
    g_write_slot = [](int, const void*) -> int { return 1; };              // (the player's file stays as it is)
    const int r = (*reinterpret_cast<WriteSlot*>(ifc + IFACE_WRITE_SLOT))(slot, block);
    g_write_slot = was;
    return r != 0;
}

void saves_tick() {            // the interface is there only once the game runs
    static bool done = false;
    uint8_t* const ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if (done || !ifc) return;
    void** const slot = reinterpret_cast<void**>(ifc + IFACE_WRITE_SLOT);
#ifndef STAGE_BOX                  // (the box has slots of its own)
    if (cfg_testing()) {       // the copy for tests shares %APPDATA%\\TRX with the player's own game: nothing is written there
        *slot = reinterpret_cast<void*>(static_cast<int(__fastcall*)(int, const void*)>([](int, const void*) -> int { return 1; }));
        guard::player(ifc);
        log("stages: a test: slots and options of the player are not written");
    }
#endif
    g_write_slot = reinterpret_cast<WriteSlot>(*slot);
    *slot = reinterpret_cast<void*>(&write_slot_hook);
    done = true;
}

}  // namespace stages
}  // namespace trmod
