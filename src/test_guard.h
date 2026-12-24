// A game under test takes nothing from the player and gives him nothing. The copy for tests shares his file of saves
// (%APPDATA%\TRX) and is signed in to his own Steam account, and an achievement cannot be taken back. All three games
// reach both through the one table the program hands them, and in no other way:
//   +0xD8  a save into a slot                              (stage_saves.cpp has a hook of its own there)
//   +0xE8  the options and the book of finished levels, if they have changed
//   +0x2F8 an achievement (number, count). The counts are Steam's statistics too: the program sends them on from the store
//          this call fills, so there is no other way to them.
//   +0x300 forget ALL achievements. No game calls it.
// The program has no call that writes to a cloud; Steam copies the file of saves by itself, and that one does not change.
//
// The table is the second net. It is there only once a game runs, and the program writes by itself too: at its start, when a
// DLL has mended an old save, and when the window changes. All of it ends in ONE function (0x10E0), which writes the whole
// file, every slot of the three games as they were when this process began: a single call that gets through would undo what
// the player has saved since. So that function and the two for achievements are closed in the program itself (program()),
// before the first game is loaded.
#pragma once
#include "common.h"

#include <atomic>
#include <cstring>

namespace trmod { namespace guard {              // (C++14: menu_test and scene_skip_test build gate.cpp so)
enum : uint32_t { WRITE_OPTIONS = 0xE8, AWARD = 0x2F8, FORGET_AWARDS = 0x300 };
inline std::atomic<int>& kept() {                // achievements asked for and not passed on
    static std::atomic<int> n{0};
    return n;
}

inline void __fastcall no_options() {}
inline void __fastcall no_award(int number, int count) {
    static std::atomic<int> last[512];           // (some are asked for on every tick: a line for each new count)
    ++kept();
    if (number >= 0 && number < 512 && last[number].exchange(count + 1) == count + 1) return;
    log("test: achievement %d not passed on (count %d)", number, count);
}
inline void __fastcall no_forgetting(int) { log("test: forgetting all achievements not passed on"); }
inline bool __fastcall no_file() {               // (true: written)
    log("test: the player's file of saves and options is not written");
    return true;
}

// tomb123.exe in memory (or mapped from the file, in a test of this). True: the three functions lead here. False: they are not
// the ones known, and nothing was touched.
inline bool program(uint8_t* exe) {
    const struct { uint32_t at; uint8_t was[10]; void* mine; } all[] = {
        {0x10E0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0xAC, 0x24}, reinterpret_cast<void*>(&no_file)},
        {0x1010, {0x48, 0x8B, 0x05, 0xC9, 0xC3, 0x11, 0x00, 0x44, 0x8B, 0xC2}, reinterpret_cast<void*>(&no_award)},
        {0x1050, {0x48, 0x8B, 0x05, 0x91, 0xC3, 0x11, 0x00, 0x84, 0xC9, 0x48}, reinterpret_cast<void*>(&no_forgetting)}};
    MEMORY_BASIC_INFORMATION m{};
    if (!exe || !VirtualQuery(exe + 0x1000, &m, sizeof m) || m.State != MEM_COMMIT || m.RegionSize < 0x1000) return false;
    for (const auto& a : all)
        if (memcmp(exe + a.at, a.was, sizeof a.was) != 0) return false;
    DWORD old = 0;
    if (!VirtualProtect(exe + 0x1000, 0x1000, PAGE_EXECUTE_READWRITE, &old)) return false;
    for (const auto& a : all) {
        uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};   // mov rax, mine; jmp rax
        memcpy(jump + 2, &a.mine, 8);
        memcpy(exe + a.at, jump, sizeof jump);
    }
    VirtualProtect(exe + 0x1000, 0x1000, old, &old);
    FlushInstructionCache(GetCurrentProcess(), exe + 0x1000, 0x1000);
    log("test: the program itself writes no file of saves and passes no achievement on");
    return true;
}

// Again and again: the program may fill its table in anew when the account signs in. True: something had to be put right.
inline bool player(uint8_t* table) {
    const struct { uint32_t slot; void* mine; } all[] = {{WRITE_OPTIONS, reinterpret_cast<void*>(&no_options)},
                                                         {AWARD, reinterpret_cast<void*>(&no_award)},
                                                         {FORGET_AWARDS, reinterpret_cast<void*>(&no_forgetting)}};
    bool changed = false;
    for (const auto& a : all) {
        void* volatile* const at = reinterpret_cast<void* volatile*>(table + a.slot);
        if (!*at || *at == a.mine) continue;
        InterlockedExchangePointer(at, a.mine);
        changed = true;
    }
    if (changed) log("test: saves, options, achievements and statistics of the player are left alone");
    return changed;
}

// Only asked, nothing changed: what his account has earned in the last so many days, with the time (UTC). Without the guard an
// old test left no trace in the log; this list is the trace.
inline void earned(int days) {
    const HMODULE lib = GetModuleHandleW(L"steam_api64.dll");
    const auto f = [&](const char* name) { return lib ? reinterpret_cast<void*>(GetProcAddress(lib, name)) : nullptr; };
    const auto stats = reinterpret_cast<void* (*)()>(f("SteamAPI_SteamUserStats_v013"));
    const auto number = reinterpret_cast<uint32_t (*)(void*)>(f("SteamAPI_ISteamUserStats_GetNumAchievements"));
    const auto name_of = reinterpret_cast<const char* (*)(void*, uint32_t)>(f("SteamAPI_ISteamUserStats_GetAchievementName"));
    const auto when = reinterpret_cast<bool (*)(void*, const char*, bool*, uint32_t*)>(f("SteamAPI_ISteamUserStats_GetAchievementAndUnlockTime"));
    void* const me = stats && number && name_of && when ? stats() : nullptr;
    if (!me) { log("test: achievements: Steam does not answer"); return; }
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    const uint64_t epoch = 116444736000000000ull, ticks = static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime;
    const int64_t from = static_cast<int64_t>((ticks - epoch) / 10000000ull) - static_cast<int64_t>(days) * 86400;
    const uint32_t n = number(me);
    int has = 0, lately = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const char* const name = name_of(me, i);
        bool got = false;
        uint32_t at = 0;
        if (!name || !when(me, name, &got, &at) || !got) continue;
        ++has;
        if (at < from) continue;
        ++lately;
        const uint64_t t = static_cast<uint64_t>(at) * 10000000ull + epoch;
        const FILETIME ft{static_cast<DWORD>(t), static_cast<DWORD>(t >> 32)};
        SYSTEMTIME s{};
        FileTimeToSystemTime(&ft, &s);
        log("test: achievement %s earned on %04d-%02d-%02d %02d:%02d UTC", name, s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute);
    }
    log("test: achievements: %d of %u earned, %d of them in the last %d days", has, n, lately, days);
}
}}  // namespace trmod::guard
