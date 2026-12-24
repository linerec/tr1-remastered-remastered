// The small files in %LOCALAPPDATA%\TRR that hold what the player has done in the town. What befalls one of them must
// not cost more than itself (test/kept_test.cpp):
// - cannot be opened just now (a scanner, a second game): that is not "no file", and nothing new may be written over it;
// - a write that fails is tried again by the owner a little later, it is not the last of the evening;
// - broken (the power went before it was on the disk): the one before it lies beside it as *.old, and is good.
// - two games at once: the first one that runs has them; the second reads them and writes none (second()).
// Control thread. The waits are for a file somebody holds, at most a fifth of a second.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace trmod { namespace kept {
// Another game of ours runs already: this one's evening is not written over that one's. Set once, at the start.
inline std::atomic<bool>& second() { static std::atomic<bool> s{false}; return s; }
// name: of a place in memory where the first one leaves its number for as long as it runs. False: another one is there, and alive.
inline bool claim(const wchar_t* name) {
    const HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4, name);       // ours until the process ends
    auto* const who = m ? static_cast<volatile LONG*>(MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 4)) : nullptr;
    if (!who) return true;
    const LONG me = LONG(GetCurrentProcessId());
    for (;;) {
        const LONG was = InterlockedCompareExchange(who, me, 0);
        if (!was || was == me) return true;
        const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, DWORD(was));
        const bool alive = p ? WaitForSingleObject(p, 0) == WAIT_TIMEOUT : GetLastError() == ERROR_ACCESS_DENIED;
        if (p) CloseHandle(p);
        if (alive) return false;
        if (InterlockedCompareExchange(who, me, was) == was) return true;
    }
}
enum Found { None, Good, NotOurs };          // NotOurs: held by somebody, or of a later version: leave it alone for this run
enum Looks { Whole, Broken, Later };         // what its owner says of the bytes

inline bool held() { const DWORD e = GetLastError(); return e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED; }
// 1 read, 0 there is none, -1 there is one and it cannot be read (held by somebody, or no memory for it).
inline int bytes(const std::wstring& path, std::vector<uint8_t>& out, size_t most) {
    HANDLE f = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 10; ++i) {
        f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE || !held()) break;
        Sleep(20);
    }
    if (f == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? 0 : -1;
    LARGE_INTEGER n = {};
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &n) != 0;
    if (ok && n.QuadPart >= 0 && size_t(n.QuadPart) > most) ok = false;                  // of a later version: ours are never so large
    try { out.resize(ok && n.QuadPart >= 0 && size_t(n.QuadPart) <= most ? size_t(n.QuadPart) : 0); } catch (const std::bad_alloc&) { ok = false; }
    ok = ok && (out.empty() || (ReadFile(f, out.data(), DWORD(out.size()), &got, nullptr) && got == out.size()));
    CloseHandle(f);
    return ok ? 1 : -1;
}
// `looks`: Looks(const std::vector<uint8_t>&). `was`: 1 the file was broken and `out` is the one before it, 2 broken and none before it.
template <class F> Found read(const std::wstring& path, std::vector<uint8_t>& out, size_t most, F looks, int* was = nullptr) {
    if (was) *was = 0;
    const int r = bytes(path, out, most);
    if (r <= 0) return r ? NotOurs : None;
    const Looks l = looks(out);
    if (l != Broken) return l == Whole ? Good : NotOurs;
    try {
        const std::wstring aside = path + L".broken", before = path + L".old";
        const int o = bytes(before, out, most);
        if (o < 0) return NotOurs;           // the good one is there and cannot be had: nothing may be written over either
        const bool old = o == 1 && looks(out) == Whole;
        if (!second()) MoveFileExW(path.c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (was) *was = old ? 1 : 2;
        return old ? Good : None;
    } catch (const std::bad_alloc&) {
        return NotOurs;
    }
}
// The whole of it or nothing; what was there becomes *.old. `keep_old` false: for a file that is written once (beside a save).
// In a second game it says yes and writes nothing.
inline bool write(const std::wstring& path, const void* a, size_t na, const void* b = nullptr, size_t nb = 0, bool keep_old = true) {
    if (keep_old && second()) return true;
    std::wstring temp, before;
    try { temp = path + L".tmp"; before = path + L".old"; } catch (const std::bad_alloc&) { return false; }
    const HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(f, a, DWORD(na), &n, nullptr) && n == na && (!nb || (WriteFile(f, b, DWORD(nb), &n, nullptr) && n == nb));
    CloseHandle(f);
    ok = ok && ((keep_old && ReplaceFileW(path.c_str(), temp.c_str(), before.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) ||
                MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING));
    if (!ok) DeleteFileW(temp.c_str());
    return ok;
}
} }
