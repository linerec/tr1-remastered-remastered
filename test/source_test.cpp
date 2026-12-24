// The sources are pure ASCII. The compiler reads them as ANSI: Hangul that stands in L"..." as it is comes out as rubbish on
// the screen (the number 9's timetable did, 23 December), and nothing says so. \u escapes come out right.
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

static int look(const std::wstring& folder, const wchar_t* name, bool say) {
    HANDLE f = CreateFileW((folder + name).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return -1;
    std::vector<unsigned char> b(GetFileSize(f, nullptr));
    DWORD n = 0;
    ReadFile(f, b.data(), DWORD(b.size()), &n, nullptr);
    CloseHandle(f);
    int line = 1, lines = 0, last = 0;
    for (DWORD i = 0; i < n; ++i) {
        if (b[i] == '\n') ++line;
        if (b[i] < 128 || last == line) continue;
        last = line;
        if (say && ++lines <= 6) printf("  FAIL %ls:%d holds a byte over 127\n", name, line); else if (!say) ++lines;
    }
    return lines;
}
int main() {
    wchar_t me[MAX_PATH];
    GetModuleFileNameW(nullptr, me, MAX_PATH);              // build\source_test.exe
    std::wstring root = me;
    for (int k = 0; k < 2; ++k) root.erase(root.find_last_of(L'\\'));
    const std::wstring src = root + L"\\src\\";
    int files = 0, bad = 0;
    for (const wchar_t* kind : {L"*.cpp", L"*.h", L"*.inl"}) {
        WIN32_FIND_DATAW d;
        HANDLE h = FindFirstFileW((src + kind).c_str(), &d);
        if (h == INVALID_HANDLE_VALUE) continue;
        do { ++files; if (look(src, d.cFileName, true) != 0) ++bad; } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    // It would see one: a file with Hangul as it is.
    wchar_t temp[MAX_PATH], name[64];
    GetTempPathW(MAX_PATH, temp);
    swprintf_s(name, L"trr_source_test_%lu.txt", GetCurrentProcessId());
    FILE* f = nullptr;
    _wfopen_s(&f, (std::wstring(temp) + name).c_str(), L"wb");
    if (f) { fputs("a\nL\"\xec\x8b\x9c\xea\xb0\x84\xed\x91\x9c\"\nb\n", f); fclose(f); }
    const bool sees = look(temp, name, false) == 1;
    DeleteFileW((std::wstring(temp) + name).c_str());
    const bool ok = files > 300 && !bad && sees;
    printf("%d files of src, %d with letters over 127%s\nRESULT %s\n", files, bad, sees ? "" : "; it would not notice one", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
