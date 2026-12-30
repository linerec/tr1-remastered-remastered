// The stages' files (stage_saves.cpp) when the disk or somebody else is in the way, and when their bytes are not ours.
#define NOMINMAX
#include <windows.h>

#include <cstdarg>
#include <thread>

#include "../src/stage_saves.cpp"

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
void quest_note(const std::wstring&) {}
bool quest_in_korean() { return false; }
bool cfg_testing() { return true; }
int cfg_int(const wchar_t*, const wchar_t* key, int d) { return wcscmp(key, L"stages_home") ? d : 1; }
std::string g_words;
std::string quest_home_state() { return g_words; }
void quest_home_state(const std::string& s) { g_words = s; }
namespace images {
int here() { return 0; }
bool resident(int) { return false; }
bool peek(int) { return false; }
bool save_refused() { return false; }
void unpeek() {}
}
namespace stages {
Run g_test_run;
Run run_now() { return g_test_run; }
bool been_in(int level) { return (g_test_run.seen >> level & 1) != 0; }
bool joined() { return true; }
}
}
using namespace trmod;
using namespace trmod::stages;
namespace {
int bad = 0;
void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
std::vector<uint8_t> block(int seed) { std::vector<uint8_t> b(BLOCK, 0); for (size_t i = 0; i < b.size(); i += 1 + i % 90) b[i] = uint8_t(i * 7 + size_t(seed)); return b; }
// Somebody else (a scanner, a backup) has the file open for so long.
std::thread held(const std::wstring& path, DWORD share, DWORD ms) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
    check(f != INVALID_HANDLE_VALUE, "(the file is held)");
    return std::thread([f, ms] { Sleep(ms); CloseHandle(f); });
}
void nothing_known() { forget_block(-1); g_home_known = false; g_recall = Recall(); }
}
int main() {
    wchar_t root[MAX_PATH] = {}, name[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, root) || !GetTempFileNameW(root, L"trs", 0, name)) return 1;
    DeleteFileW(name);
    CreateDirectoryW(name, nullptr);
    SetEnvironmentVariableW(L"TMP", name);                 // folder(): GetTempPath
    const std::wstring dir = folder(true), home = dir + L"\\home.trs";
    Run r;

    // ---- she comes home with one stage done; the game is started again and she comes home with two, and the disk is full
    g_test_run.seen = 0x3;
    g_blocks[1] = block(1);
    keep_home();
    nothing_known();
    check(recall_home(&r) && g_blocks.count(1) == 1, "what she did in a stage is there again");
    nothing_known();
    g_blocks[1] = block(2); g_blocks[2] = block(3);
    CreateDirectoryW((home + L".tmp").c_str(), nullptr);  // nothing can be written
    keep_home();
    RemoveDirectoryW((home + L".tmp").c_str());
    nothing_known();
    check(recall_home(&r) && g_blocks.count(1) == 1, "a file that cannot be written costs nothing of the one before");
    nothing_known();
    g_blocks[1] = block(2); g_blocks[2] = block(3);
    keep_home();
    nothing_known();
    check(recall_home(&r) && g_blocks.size() == 2 && GetFileAttributesW((dir + L"\\home.1.trs").c_str()) != INVALID_FILE_ATTRIBUTES, "and the next one is written, the other life's is kept");

    // ---- at home, then a new game in the same session, and home again: the life before is kept, as after a new start of the program
    nothing_known();
    recall_home(&r);
    const size_t before = g_blocks.size();
    DeleteFileW((dir + L"\\home.1.trs").c_str());
    forget_block(-1);                                       // (stages.cpp, a new game)
    g_blocks[1] = block(8);
    keep_home();
    { Blocks b; check(read_file(dir + L"\\home.1.trs", OF_HOME, b, &r) && b.size() == before, "a new game in the same session does not cost the life before"); }
    keep_home();
    { Blocks b; check(read_file(dir + L"\\home.1.trs", OF_HOME, b, &r) && b.size() == before, "nor does its second homecoming"); }
    MoveFileExW((dir + L"\\home.1.trs").c_str(), home.c_str(), MOVEFILE_REPLACE_EXISTING);

    // ---- somebody else has the file open
    {
        const DWORD all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        nothing_known();
        std::thread a = held(home, all, 300);
        check(recall_home(&r) && g_blocks.size() == 2, "a scanner looks at the file: her stages are there");
        a.join();
        nothing_known();
        a = held(home, 0, 120);
        check(recall_home(&r) && g_blocks.size() == 2, "somebody has it to himself for a moment: her stages are there");
        a.join();

        std::vector<uint8_t> save(BLOCK, 7);
        write_beside(3, save.data());
        const std::wstring slot = dir + L"\\slot_03.trs";
        save[BLOCK_DATA + 5] = 9;                               // she saves again in the same slot
        g_blocks[5] = block(5);
        for (const DWORD share : {all, DWORD(FILE_SHARE_READ)}) {
            save[BLOCK_DATA + 6] = uint8_t(share);
            a = held(slot, share, 120);
            const bool wrote = write_beside(3, save.data());
            a.join();
            check(wrote && read_beside(save.data(), &r) && g_blocks.size() == 3, "the slot's file is looked at while she saves: what is written is this save's");
        }
        save[BLOCK_DATA + 7] = 1;
        a = held(slot, FILE_SHARE_READ, 1500);
        write_beside(3, save.data());
        check(read_beside(save.data(), &r) && g_blocks.size() == 3, "it is held for long: her save finds its stages all the same");
        a.join();
        save[BLOCK_DATA + 7] = 2;
        g_blocks.erase(5);
        check(write_beside(3, save.data()) && read_beside(save.data(), &r) && g_blocks.size() == 2, "and the next save in that slot has its own");
        DeleteFileW(slot.c_str());

        // Home for the second time in one session, and the file cannot be had at all: what lies there is not lost with the next writing.
        nothing_known();
        recall_home(&r);
        const size_t had = g_blocks.size();
        DeleteFileW((dir + L"\\home.1.trs").c_str());
        a = held(home, 0, 2500);
        check(!recall_home(&r), "(it cannot be read)");
        a.join();
        forget_block(-1);
        g_blocks[1] = block(9);                                 // she begins anew, and comes home
        keep_home();
        Blocks b;
        check(read_file(dir + L"\\home.1.trs", OF_HOME, b, &r) && b.size() == had, "the file that could not be read is put aside, not written over");
    }

    // No resident levels. A journal, the current Home and a slot belong to different lives.
    nothing_known();
    g_test_run = {};
    const int venice = regions::find("venice");
    auto& life = trek::current();
    life.trips[venice].begin(venice, 2, {});
    life.trips[venice].finish({123, 2, 3});
    life.trips[venice].back(block(18));
    keep_beside(dir, 101);
    keep_home();
    nothing_known();
    std::vector<uint8_t> slot = block(23);
    life.remember(17, {789, 2, 0});
    check(write_beside(8, slot.data()), "slot alone written");
    const auto slot8 = file_of(dir, 8);
    check(MoveFileW(slot8.c_str(), (slot8 + L".part").c_str()) && read_beside(slot.data(), &r) &&
          life.finished(17), "native write followed by power cut finds its prepared companion");
    check(recall_home(&r) && !life.finished(17) && life.trips[venice].block == block(18), "restart into Venice");
    check(read_beside(slot.data(), &r) && life.finished(17) && !life.trips[venice].waiting(), "another life from slot");
    recall_from(dir, 101);
    check(recall_home(&r) && !life.finished(17) && life.trips[venice].results[0].ticks == 123, "journal only has its own trip");
    recall_from(dir, 999);
    check(!recall_home(&r) && life.empty(), "journal without file starts fresh");
    // Cut the power at each handoff: Home not replaced, book not replaced, both replaced.
    const auto book = dir + L"\\regions.trb";
    auto finish = [&] {
        auto& t = life.trips[venice];
        t.begin(venice, 2, {});
        while (t.waiting()) t.finish({300, 1, 7});
        return t.bring(100);
    };
    check(finish(), "finished a whole region");
    CreateDirectoryW((home + L".tmp").c_str(), nullptr);
    check(!keep_visit({}) && region_done("=venice", false).empty(), "no entry before Home is safe");
    RemoveDirectoryW((home + L".tmp").c_str());
    CreateDirectoryW((book + L".tmp").c_str(), nullptr);
    check(!keep_visit({}) && region_done("venice", false).empty(), "no false success after interrupted book write");
    RemoveDirectoryW((book + L".tmp").c_str());
    check(recall_home(&r) && region_done("=venice", false).find(L"once there") != std::wstring::npos, "startup repairs book");
    check(recall_home(&r) && !region_done("venice", false).empty() && !region_done("venice", true).empty() &&
          region_done("=venice", false).find(L"once there") != std::wstring::npos, "replay and stand never count twice");
    check(finish() && keep_visit({}) && recall_home(&r) &&
          region_done("=venice", false).find(L"2 times") != std::wstring::npos, "a second whole expedition counts");
    check(finish(), "third finish while the book is held");
    auto hold = held(book, 0, 480);
    check(!keep_visit({}), "unreadable book is left alone");
    hold.join();
    check(recall_home(&r) && recall_home(&r) && region_done("=venice", false).find(L"3 times") != std::wstring::npos,
          "startup assigns a missing ordinal before repair");
    Head old{};
    old.version = 2; old.of = OF_HOME; old.run.finished = 1u << 24;
    check(kept::write(home, &old, sizeof old) && recall_home(&r) && life.finished(1), "old Wall done bit imported");
    old.stages = 1;
    old.run.finished = 0;
    const auto wall = block(1);
    std::vector<uint8_t> packed;
    pack(wall.data(), wall.size(), packed);
    const StageHead h2{TWO + 1, uint32_t(packed.size()), sum_of(wall.data(), wall.size())};
    std::vector<uint8_t> prior(sizeof old + sizeof h2);
    memcpy(prior.data(), &old, sizeof old);
    memcpy(prior.data() + sizeof old, &h2, sizeof h2);
    prior.insert(prior.end(), packed.begin(), packed.end());
    check(kept::write(home, prior.data(), prior.size()) && recall_home(&r) && two_block(1) == wall &&
          life.trips[regions::find("wall")].waiting(), "v2 paused Wall snapshot migrated");
    old.version = VERSION + 1;
    kept::write(home, &old, sizeof old);
    g_test_run.seen = 3;
    keep_home();
    std::vector<uint8_t> intact;
    check(!recall_home(&r) && kept::bytes(home, intact, 4096) == 1 && intact.size() == sizeof old &&
          !memcmp(&old, intact.data(), sizeof old), "newer file left alone");
    // ---- bytes that are not ours: cut short, flipped, counts made large. It is read or refused, and what is read are whole blocks
    std::vector<uint8_t> good;
    for (int level : {1, 2, 5, 60, 130}) g_blocks[level] = block(level);
    g_words = "w1\nfcalled\nsnatla_call\n";
    good = file_bytes(g_blocks, OF_HOME, g_words);
    uint32_t dice = 1;
    const auto roll = [&](size_t n) { dice = dice * 1664525u + 1013904223u; return size_t(dice >> 8) % (n ? n : 1); };
    int in = 0;
    bool whole = true;
    for (int i = 0; i < 1500; ++i) {
        std::vector<uint8_t> v = good;
        for (size_t k = 0; k <= roll(4); ++k) {
            const size_t at = roll(2) ? roll(sizeof(Head) + 40) : roll(v.size());
            const uint32_t big[] = {0xFFFFFFFFu, 0x7FFFFFFFu, 0x10000u, 0u, uint32_t(v.size())};
            if (roll(2)) v[at] ^= uint8_t(1u << roll(8)); else if (at + 4 <= v.size()) memcpy(&v[at], &big[roll(5)], 4);
        }
        if (!roll(3)) v.resize(roll(v.size()));
        FILE* f = nullptr;
        if (_wfopen_s(&f, home.c_str(), L"wb") || !f) return 1;
        fwrite(v.data(), 1, v.size(), f);
        fclose(f);
        Blocks b;
        std::string words;
        in += read_file(home, OF_HOME, b, &r, &words);
        for (const auto& q : b) whole = whole && q.second.size() == BLOCK && q.first >= 0 && q.first < TWO + LEVELS;
        whole = whole && words.size() <= v.size();
    }
    printf("%d of 1500 spoiled files were read in part\n", in);
    check(whole && in < 100, "a spoiled file gives whole blocks or none");

    for (const wchar_t* f : {L"\\home.trs", L"\\home.1.trs"}) DeleteFileW((dir + f).c_str());
    RemoveDirectoryW(dir.c_str()); RemoveDirectoryW(name);
    printf("RESULT: %s\n", bad ? "FAILED" : "ALL PASS");
    return bad != 0;
}

namespace trmod::stages {
void record_of(int, uint32_t* ticks, uint32_t* kills, uint32_t* secrets) { *ticks = *kills = *secrets = 0; }
void record_of_two(int level, uint32_t* ticks, uint32_t* kills, uint32_t* secrets) { record_of(level, ticks, kills, secrets); }
}
