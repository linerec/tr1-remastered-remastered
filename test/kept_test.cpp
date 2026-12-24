// What the player has done lies in small files of ours. Nothing that befalls one of them may cost more than itself:
// somebody else has it open just now, a write fails once, the power went before it was on the disk, a later version wrote it.
#define NOMINMAX
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/year.cpp"

namespace trmod {
std::string g_told;
void log(const char* fmt, ...) { char s[400]; va_list a; va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a); g_told += s; g_told += '\n'; }
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
bool cfg_testing() { return false; }
}
using namespace trmod;
namespace {
int bad = 0;
void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
std::wstring dir, file;
// The game is started again: nothing of the last run is in memory.
void start() { year::g_kept = year::Kept(); year::g_shift = 0; year::g_loaded = year::g_locked = false; year::g_dirty = false; year::g_path.clear(); year::load(); }
void play(int tag) { year::kept().tags[0] = unsigned(tag); year::keep(); year::g_save_at = 0; year::tick(0); }
HANDLE hold(DWORD access, DWORD share) { return CreateFileW(file.c_str(), access, share, nullptr, OPEN_EXISTING, 0, nullptr); }
void spoil(int how) {              // 1 all zeros, as after a power cut; 2 cut short; 3 one byte; 4 of a later version
    const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    year::Kept k; DWORD n = 0;
    ReadFile(h, &k, sizeof k, &n, nullptr);
    if (how == 1) memset(static_cast<void*>(&k), 0, sizeof k);
    if (how == 3) k.words[1] ^= 4;
    if (how == 4) { k.version = 9; k.tags[0] = 77; }
    SetFilePointer(h, 0, nullptr, FILE_BEGIN);
    WriteFile(h, &k, how == 2 ? 100 : sizeof k, &n, nullptr);
    SetEndOfFile(h);
    CloseHandle(h);
}
unsigned tag() { return year::kept().tags[0]; }
}
// Another run of this program: does it find the first one's mark?
int other(const wchar_t* mark) {
    wchar_t me[MAX_PATH], line[MAX_PATH + 80];
    GetModuleFileNameW(nullptr, me, MAX_PATH);
    swprintf_s(line, L"\"%s\" claim %s", me, mark);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(nullptr, line, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return -1;
    DWORD code = 9;
    WaitForSingleObject(pi.hProcess, 20000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return int(code);
}
int wmain(int argc, wchar_t** argv) {
    if (argc > 2) return kept::claim(argv[2]) ? 1 : 2;
    wchar_t root[MAX_PATH] = {}, name[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, root) || !GetTempFileNameW(root, L"\ud55c", 0, name)) return 1;     // a folder with a Korean letter
    DeleteFileW(name);
    CreateDirectoryW(name, nullptr);
    dir = name;
    SetEnvironmentVariableW(L"LOCALAPPDATA", name);
    file = dir + L"\\TRR\\Kingsmere-year.bin";

    start(); play(5); start();
    check(tag() == 5, "kept, and there again after a start");

    // ---- somebody has it open for writing as the game starts (a second game, a scanner): it is not "no file"
    HANDLE h = hold(GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE);
    start(); CloseHandle(h);
    play(tag() == 5 ? 6 : 1); start();
    check(tag() == 6, "read although somebody has it open");
    h = hold(GENERIC_READ | GENERIC_WRITE, 0);                                 // and nobody else may look
    start(); CloseHandle(h);
    play(1); start();
    check(tag() == 6, "if it cannot be read at all, what lies there is not written over");

    // ---- somebody looks at it at the moment of one write: the next one goes through
    h = hold(GENERIC_READ, FILE_SHARE_READ);
    play(7); CloseHandle(h);
    play(8); start();
    check(tag() == 8, "one write that fails is not the last of the evening");

    // ---- broken: what comes from now on is kept again
    for (int how = 1; how <= 3; ++how) {
        play(10 + how); play(20 + how);
        spoil(how);
        start();
        const unsigned was = tag();
        play(30 + how); start();
        check(tag() == unsigned(30 + how), how == 1 ? "all zeros: what comes now is kept" : how == 2 ? "cut short: what comes now is kept" : "a byte wrong: what comes now is kept");
        check(was == unsigned(10 + how), "and the state before the last write is there");
    }
    // ---- of a later version: not ours
    spoil(4);
    start(); play(40);
    { std::vector<uint8_t> v(sizeof(year::Kept)); DWORD n = 0; h = hold(GENERIC_READ, FILE_SHARE_READ); ReadFile(h, v.data(), DWORD(v.size()), &n, nullptr); CloseHandle(h); year::Kept k; memcpy(static_cast<void*>(&k), v.data(), sizeof k);
      check(k.version == 9 && k.tags[0] == 77, "a later version's file stays as it is"); }

    // ---- of the first version, which ended before the news: read, and written as the second
    DeleteFileW(file.c_str()); DeleteFileW((file + L".old").c_str());
    start(); play(50);
    {
        year::Kept k = year::kept();
        const DWORD whole = offsetof(year::Kept, news);
        DWORD n = 0;
        k.version = 1; k.bytes = whole + 4;
        const uint32_t sum = year::sum_of(k, whole);
        h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        WriteFile(h, &k, whole, &n, nullptr); WriteFile(h, &sum, 4, &n, nullptr); CloseHandle(h);
    }
    start();
    check(tag() == 50 && year::kept().news[0] == 0, "a file of the first version is read");
    play(51); start();
    check(tag() == 51 && year::kept().version == 2, "and goes on as one of the second");
    // ---- larger than ours can be: not broken, not ours
    {
        std::vector<uint8_t> big((1 << 16) + 1, 7);
        kept::write(file, big.data(), big.size());
        start(); play(60);
        const HANDLE b = hold(GENERIC_READ, FILE_SHARE_READ);
        LARGE_INTEGER n = {};
        GetFileSizeEx(b, &n); CloseHandle(b);
        check(n.QuadPart == LONGLONG(big.size()), "a file larger than ours can be is left where it is");
    }
    // ---- two games at once: the first has the files, the second reads them and writes none
    DeleteFileW(file.c_str());
    start(); play(50); start();
    wchar_t mark[60], none[60];
    swprintf_s(mark, L"Local\\TRR-kept-test-%lu", GetCurrentProcessId());
    swprintf_s(none, L"Local\\TRR-kept-test-%lu-none", GetCurrentProcessId());
    check(kept::claim(mark) && kept::claim(mark), "the first one has them, also when the DLL is loaded twice");
    check(other(mark) == 2, "a second game finds the first");
    check(other(none) == 1 && other(none) == 1, "a game that has ended is not in the way");
    kept::second() = true;
    start();
    check(tag() == 50, "the second one knows what the first has written");
    play(51);
    check(kept::write(dir + L"\\TRR\\beside.kgy", "x", 1, nullptr, 0, false), "what lies beside a save is written all the same");
    kept::second() = false;
    start();
    check(tag() == 50, "and nothing of its own is put over it");
    check(GetFileAttributesW((dir + L"\\TRR\\beside.kgy").c_str()) != INVALID_FILE_ATTRIBUTES, "beside the save it lies");

    WIN32_FIND_DATAW f;
    h = FindFirstFileW((dir + L"\\TRR\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do if (f.cFileName[0] != L'.') DeleteFileW((dir + L"\\TRR\\" + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); }
    RemoveDirectoryW((dir + L"\\TRR").c_str()); RemoveDirectoryW(dir.c_str());
    printf("RESULT: %s\n", bad ? "FAILED" : "ALL PASS");
    return bad != 0;
}
