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
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "stage_images.h"
#include "kept_file.h"
#include "trek.h"
#include "shortage.h"
#include "stages.h"
#include "test_guard.h"

namespace trmod {
void quest_note(const std::wstring&);
trek::Life& trek::current() { static Life life; return life; }
namespace stages {
namespace {

constexpr uint32_t RVA_BLOCK = 0x4F45C0, BLOCK = 0x6800, BLOCK_DATA = 0x6F0;   // (from there on: the stage's things)
constexpr uint32_t RVA_SNAPSHOT = 0x3C3C0;
constexpr uint32_t IFACE_WRITE_SLOT = 0xD8;          // int (int slot, const void* block)
constexpr uint32_t MAGIC = 0x31535254, VERSION = 3;  // "TRS1"
constexpr int LEVELS = 32, ENTRY = 64;               // a block under ENTRY + level: that stage as she came into it last
constexpr int TREK = 192;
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

std::vector<uint8_t> file_bytes(const Blocks& all, uint64_t of, const std::string& words = {}, const Run* saved = nullptr) {
    Head h{};
    const auto trips = trek::write(trek::current());
    h.words = static_cast<uint32_t>(words.size());
    h.stages = static_cast<uint32_t>(all.size()) + 1;
    h.of = of;
    h.run = saved ? *saved : run_now();
    std::vector<uint8_t> out(reinterpret_cast<uint8_t*>(&h), reinterpret_cast<uint8_t*>(&h) + sizeof h);
    for (const auto& [level, b] : all) {
        std::vector<uint8_t> p;
        pack(b.data(), b.size(), p);
        const StageHead s = {level, static_cast<uint32_t>(p.size()), sum_of(b.data(), b.size())};
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(&s), reinterpret_cast<const uint8_t*>(&s) + sizeof s);
        out.insert(out.end(), p.begin(), p.end());
    }
    const StageHead extra = {TREK, static_cast<uint32_t>(trips.size()), sum_of(trips.data(), trips.size())};
    out.insert(out.end(), reinterpret_cast<const uint8_t*>(&extra), reinterpret_cast<const uint8_t*>(&extra) + sizeof extra);
    out.insert(out.end(), trips.begin(), trips.end());
    out.insert(out.end(), words.begin(), words.end());
    const uint64_t check = sum_of(out.data(), out.size());
    out.insert(out.end(), reinterpret_cast<const uint8_t*>(&check), reinterpret_cast<const uint8_t*>(&check) + sizeof check);
    return out;
}
std::atomic<bool> g_warn{false};
void warn() { g_warn = true; }

// Parse into a fresh life. A failed candidate in the slot search must leave nothing behind.
bool decode(const std::vector<uint8_t>& in, Head& h, Blocks& blocks, trek::Life& life, std::string* words) {
    if (in.size() < sizeof h) return false;
    memcpy(&h, in.data(), sizeof h);
    if (h.magic != MAGIC || (h.version != 2 && h.version != VERSION)) return false;
    size_t end = in.size(), at = sizeof h;
    if (h.version == VERSION) {
        uint64_t check;
        end -= sizeof check;
        memcpy(&check, in.data() + end, sizeof check);
        if (end < at || sum_of(in.data(), end) != check) return false;
    } else life.legacy(h.run.finished, h.run.seen);
    bool got = false;
    for (uint32_t i = 0; i < h.stages; ++i) {
        StageHead s;
        if (at + sizeof s > end) return false;
        memcpy(&s, in.data() + at, sizeof s);
        at += sizeof s;
        if (s.packed > end - at) return false;
        const auto* p = in.data() + at;
        if (s.level == TREK && h.version == VERSION) {
            if (got || sum_of(p, s.packed) != s.sum || !trek::read(p, s.packed, life)) return false;
            got = true;
        } else {
            std::vector<uint8_t> b;
            if (s.level < 0 || s.level >= TWO + LEVELS || blocks.count(s.level) ||
                !unpack(p, s.packed, b) || sum_of(b.data(), b.size()) != s.sum) return false;
            blocks[s.level] = std::move(b);
        }
        at += s.packed;
    }
    if ((h.version == VERSION && !got) || h.words != end - at) return false;
    if (h.version == 2 && blocks.count(TWO + 1)) {
        const int row = regions::find("wall");
        auto& t = life.trips[row];
        t.begin(row, 1, {});
        t.films[0] = 1;
        t.back(std::move(blocks[TWO + 1]));
        blocks.erase(TWO + 1);
    }
    if (words) words->assign(reinterpret_cast<const char*>(in.data()) + at, h.words);
    return true;
}
bool read_file(const std::wstring& path, uint64_t want, Blocks& to, Run* run, std::string* words = nullptr, trek::Life* trips = nullptr) {
    std::vector<uint8_t> in;
    const int got = kept::bytes(path, in, 4 << 20);
    if (got <= 0) { if (got < 0) warn(); return false; }
    Head h;
    Blocks blocks;
    trek::Life life;
    if (in.size() >= sizeof h) {
        memcpy(&h, in.data(), sizeof h);
        if (h.of != want) { if (path.find(L"slot_") == std::wstring::npos) warn(); return false; }
    }
    if (!decode(in, h, blocks, life, words)) { warn(); return false; }
    to = std::move(blocks);
    if (trips) *trips = std::move(life);
    *run = h.run;
    return true;
}
bool writable(const std::wstring& path, std::vector<uint8_t>& in) {
    const int got = kept::bytes(path, in, 4 << 20);
    if (!got) return true;
    Head h;
    Blocks blocks;
    trek::Life life;
    if (got > 0 && decode(in, h, blocks, life, nullptr)) return true;
    log("stages: unreadable or newer file left alone: %ls", path.c_str());
    warn();
    return false;
}
bool write_file(const std::wstring& path, const std::vector<uint8_t>& out, const std::wstring& other = {}) {
    if (kept::second()) return false;
    std::vector<uint8_t> prior, backup;
    if (!writable(path, prior)) return false;
    if (!other.empty() && !prior.empty() && (!writable(other, backup) || !kept::write(other, prior.data(), prior.size()))) return false;
    return kept::write(path, out.data(), out.size());
}

constexpr uint64_t OF_HOME = 0x454D4F48;             // "HOME": belongs to no slot
std::mutex g_home_mx;
std::atomic<bool> g_home_known{false};   // what lies in it comes from this run of the game's life
struct Recall {                // a save of Home's journal that is being loaded
    bool asked = false, found = false;
    Blocks blocks;
    Run run;
    trek::Life trips;
} g_recall;
std::wstring beside_journal(const std::wstring& dir, unsigned long long id) {
    wchar_t n[32];
    swprintf_s(n, L"\\%016llX.stages", id);
    return dir + n;
}

// A complete companion is in place before the native write. A power cut after that write
// can leave only the .part, which the load path recognises by the same fingerprint.
int save_pair(int slot, const uint8_t* block, WriteSlot native) {
    const std::wstring dir = folder(true);
    if (dir.empty()) return false;
    Blocks all;
    collect(all);
    const std::wstring path = file_of(dir, slot);
    const size_t stages = all.size();
    if (!g_entry.empty() && g_entry_level == images::here()) all[ENTRY + g_entry_level] = g_entry;
    const std::vector<uint8_t> out = file_bytes(all, name_of(block), quest_home_state());
    const std::wstring part = path + L".part";
    std::vector<uint8_t> old;
    if (!writable(path, old) || !write_file(part, out)) { warn(); return false; }
    const int saved = native ? native(slot, block) : 1;
    if (!saved) { DeleteFileW(part.c_str()); return 0; }
    bool written = false;
    for (int i = 0; i < 10 && !written; ++i) {
        written = kept::write(path, out.data(), out.size());
        if (!written && kept::held()) Sleep(20);
    }
    if (!written) {
        log("stages: slot %d: complete companion retained as .part", slot);
        return saved;
    }
    DeleteFileW(part.c_str());
    log("stages: slot %d: %zu stages left behind saved beside it (%zu bytes)", slot, stages, out.size());
    return saved;
}
int __fastcall write_slot_hook(int slot, const void* block) {
    if (images::save_refused()) return 0;
    auto* const iface = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
    if ((*reinterpret_cast<int (**)()>(iface + tr1::IFACE_CB_GET_GAME))()) return g_write_slot(slot, block);
    int saved = 0;
    shortage::spare(shortage::Tick, [&] { saved = save_pair(slot, static_cast<const uint8_t*>(block), g_write_slot); });
    if (!saved) warn();
    return saved;
}
}
bool write_beside(int slot, const uint8_t* block) { return save_pair(slot, block, nullptr) != 0; }

bool read_beside(const uint8_t* block, Run* run) {
    forget_block(-1);  // the slot may belong to a different life
    quest_home_state(std::string());
    const std::wstring dir = folder(false);
    if (dir.empty()) return false;
    const uint64_t want = name_of(block);
    for (int slot = 0; slot < 100; ++slot) {
        std::string words;
        const std::wstring path = file_of(dir, slot);
        if (!read_file(path + L".part", want, g_blocks, run, &words, &trek::current()) && !read_file(path, want, g_blocks, run, &words, &trek::current())) continue;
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

void collect_before_visit(Blocks& all) { collect(all); }
namespace {
bool open_book(const std::wstring& path, regions::Book& book) {
    std::vector<uint8_t> data;
    const int got = kept::bytes(path, data, 4096);
    if (!got || (got == 1 && regions::read(data, &book))) return true;
    log("stages: unreadable or newer book left alone");
    warn();
    return false;
}
bool save_book(const std::wstring& path, const regions::Book& book) {
    const auto bytes = regions::write(book);
    regions::Book check;
    if (!kept::second() && regions::read(bytes, &check) && kept::write(path, bytes.data(), bytes.size())) return true;
    warn();
    log("stages: the book of regions was not written");
    return false;
}
// home.trs owns the intent. Its ordinal is enough to distinguish a retry from a new finish:
// only this writer advances a visiting region, and the stand never writes it.
bool receipts(const std::wstring& dir, bool prepare) {
    const auto path = dir + L"\\regions.trb";
    auto& life = trek::current();
    for (auto& t : life.trips) {
        if (t.state != trek::Home || !t.receipt) continue;
        const auto sum = regions::add(t.region, t.results);
        if (!sum.whole) { t.receipt = 0; continue; }
        regions::Book book;
        if (!open_book(path, book)) return false;
        const uint32_t times = book.best[t.region].times;
        if (!t.entry) {
            if (!prepare) continue;
            t.entry = times + 1;
        }
        if (prepare) continue;
        if (times < t.entry) {
            if (times + 1 != t.entry || times == 65535) {
                log("stages: book count full or inconsistent for %d", t.region);
                warn();
                return false;
            }
            regions::enter(book, t.region, sum);
            if (!save_book(path, book)) return false;
        }
        t.receipt = 0;
    }
    return true;
}
}
bool keep_visit(const Blocks& all) {
    const std::wstring dir = folder(true);
    if (dir.empty() || kept::second()) { warn(); return false; }
    const std::lock_guard<std::mutex> lock(g_home_mx);
    const bool ready = receipts(dir, true);
    const auto out = file_bytes(all, OF_HOME);
    if (write_file(dir + L"\\home.trs", out, g_home_known ? std::wstring() : dir + L"\\home.1.trs")) g_home_known = true;
    else { log("stages: Home not written"); warn(); return false; }
    return ready && receipts(dir, false);
}
void keep_home() {
    Blocks all;
    collect(all);
    if (all.empty() && !(run_now().seen & ~1u) && trek::current().empty()) return;
    keep_visit(all);
}
bool recall_home(Run* run) {
    forget_block(-1);
    if (g_recall.asked) {                            // a save of the journal: what lies beside it, or nothing, as when it was made
        const bool found = g_recall.found;
        g_blocks = std::move(g_recall.blocks);
        *run = g_recall.run;
        trek::current() = std::move(g_recall.trips);
        g_recall = Recall();
        g_home_known = false;
        log("stages: Home's save %s", found ? "has its stages beside it" : "knows of no stages: they begin anew");
        return found;
    }
    if (cfg_testing() && !cfg_int(L"test", L"stages_home", 0)) return false;   // (a test begins where nothing has been)
    const std::wstring dir = folder(false);
    const std::lock_guard<std::mutex> lock(g_home_mx);
    if (dir.empty() || !read_file(dir + L"\\home.trs", OF_HOME, g_blocks, run, nullptr, &trek::current())) return false;
    g_home_known = true;
    if (!kept::second()) {
        // The book itself might have been held when she came home. Give the pending
        // result an ordinal on disk before retrying it, using the run just read.
        bool needs = false;
        for (const auto& t : trek::current().trips) if (t.receipt && !t.entry) needs = true;
        if (!needs || (receipts(dir, true) && write_file(dir + L"\\home.trs", file_bytes(g_blocks, OF_HOME, {}, run))))
            receipts(dir, false);
        else warn();
    }
    log("stages: %zu stages as she left them, from her last time at home", g_blocks.size());
    return true;
}
void keep_beside(const std::wstring& dir, unsigned long long id) {
    Blocks all;
    if (!joined()) return;
    collect(all);
    if (!write_file(beside_journal(dir, id), file_bytes(all, id))) { warn(); log("stages: nothing kept beside Home's save"); }
}
void recall_from(const std::wstring& dir, unsigned long long id) {
    g_recall = Recall();
    g_recall.asked = true;
    g_recall.found = read_file(beside_journal(dir, id), id, g_recall.blocks, &g_recall.run, nullptr, &g_recall.trips);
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
const trek::Trip* paused(int level) {
    const int row = regions::of_level(200 + level);
    if (row < 0 || regions::k_regions[row].game != 2) return nullptr;
    const auto& t = trek::current().trips[row];
    return t.level == level && t.state == trek::Away ? &t : nullptr;
}
bool has_two(int level) { return paused(level) || g_blocks.count(TWO + level) != 0; }
std::vector<uint8_t> two_block(int level) {
    if (const auto* t = paused(level)) return t->block;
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
    trek::current() = {};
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
    static bool told = false;
    if (!told && g_warn.exchange(false)) {
        told = true;
        quest_note(quest_in_korean() ? L"\ud0d0\ud5d8 \uae30\ub85d\uc744 \uc77d\uac70\ub098 \uc800\uc7a5\ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4."
                                    : L"An expedition file could not be read or saved. Check your last save.");
    }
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

// The book of the regions lies beside home.trs and belongs to no life of hers: a new game goes on writing in it.
std::wstring region_done(const char* region, bool ko) {
    const bool stand = region && *region == '=';
    const int row = regions::find(stand ? region + 1 : region);
    const auto dir = folder(true);
    if (row < 0 || dir.empty()) return {};
    const auto path = dir + L"\\regions.trb";
    regions::Book book;
    if (!open_book(path, book)) return {};
    const auto& r = regions::k_regions[row];
    const auto before = book.best[row];
    if (stand) return regions::best_line(row, before, ko);
    if (r.game != 1) {
        const auto& t = trek::current().trips[row];
        if (!t.brought || t.state != trek::Home || !t.entry || before.times < t.entry) return {};
        return regions::line(row, regions::add(row, t.results), before, t.entry == 1 ? regions::First : 0, ko);
    }
    if (!g_base) return {};
    regions::Level levels[6];
    for (int i = 0; i < regions::levels_of(row); ++i)
        record_of(r.first + i, &levels[i].ticks, &levels[i].kills, &levels[i].secrets);
    const auto sum = regions::add(row, levels);
    if (!sum.whole) return {};
    const int news = regions::enter(book, row, sum);
    return save_book(path, book) ? regions::line(row, sum, before, news, ko) : std::wstring();
}

}  // namespace stages
}  // namespace trmod
