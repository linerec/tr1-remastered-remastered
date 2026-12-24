// Who holds the picture up? Only with a trr_test.ini. When none has come for 150 ms a thread looks every 20 ms where the game's two threads
// are (the one that draws, the one that plays) and writes the most frequent places into trr.log afterwards, as MODULE+address; the names stand
// in build\tomb1.map of the same build. It stops a thread for some microseconds to look.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace trmod {
void log(const char* fmt, ...);
bool cfg_testing();
namespace stall {
enum Who { Draws, Plays };
inline std::atomic<DWORD> id[2]{};
inline std::atomic<ULONGLONG> beat_at{0};
struct Look { void* at[24]; int n; };

// The way up from where the thread is, by functions (where each begins). Nothing here may ask for memory or a lock the stopped thread could hold: only the unwind tables.
inline void look(HANDLE t, Look& l) {
    l.n = 0;
    if (SuspendThread(t) == DWORD(-1)) return;
    alignas(16) CONTEXT c = {};
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (GetThreadContext(t, &c)) {
        __try {
            while (l.n < 24 && c.Rip) {
                DWORD64 base = 0, frame = 0;
                void* data = nullptr;
                const auto f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
                l.at[l.n++] = reinterpret_cast<void*>(f ? base + f->BeginAddress : c.Rip);
                if (f) RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
                else { c.Rip = *reinterpret_cast<DWORD64*>(c.Rsp); c.Rsp += 8; }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    ResumeThread(t);
}
inline std::string name(void* p) {
    HMODULE m = nullptr;
    char path[MAX_PATH] = "?";
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(p), &m)) return "?";
    GetModuleFileNameA(m, path, MAX_PATH);
    const char* s = strrchr(path, '\\');
    char out[96];
    sprintf_s(out, "%.40s+%llX", s ? s + 1 : path, static_cast<unsigned long long>(static_cast<char*>(p) - reinterpret_cast<char*>(m)));
    return out;
}
inline DWORD WINAPI watch(void*) {
    HMODULE us = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&watch), &us);
    std::vector<Look> seen[2];
    ULONGLONG began = 0;
    for (;;) {
        Sleep(20);
        const ULONGLONG at = beat_at.load(), now = GetTickCount64();
        if (at && now - at > 150 && seen[0].size() < 3000) {
            began = at;
            for (int w = 0; w < 2; ++w) {
                const DWORD who = id[w].load();
                if (!who || (w && who == id[0].load())) continue;
                const HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, who);
                if (!t) continue;
                Look l;
                look(t, l);
                CloseHandle(t);
                if (l.n) seen[w].push_back(l);
            }
            continue;
        }
        for (int w = 0; w < 2; ++w) {
            if (seen[w].size() < 5) { seen[w].clear(); continue; }
            std::map<std::string, int> ways;
            for (const Look& l : seen[w]) {
                // where it stands, and the first eight of our own on the way up
                std::string s = name(l.at[0]);
                int ours = 0;
                for (int i = 1; i < l.n && ours < 8; ++i) {
                    HMODULE m = nullptr;
                    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(l.at[i]), &m);
                    if (m == us) { s += " < " + name(l.at[i]); ++ours; }
                }
                ++ways[s];
            }
            std::vector<std::pair<int, std::string>> order;
            for (const auto& q : ways) order.push_back({q.second, q.first});
            std::sort(order.rbegin(), order.rend());
            log("stall: %.1f s without a picture, the thread that %s (%zu looks):", double(at - began) / 1000, w ? "plays" : "draws", seen[w].size());
            for (size_t i = 0; i < order.size() && i < 8; ++i) log("stall:   %3d %s", order[i].first, order[i].second.c_str());
            seen[w].clear();
        }
    }
}
// Every picture (Draws) and every step of the game (Plays), each from its own thread.
inline void beat(Who w) {
    static const bool on = cfg_testing();
    if (!on) return;
    const DWORD me = GetCurrentThreadId();
    if (id[w].load(std::memory_order_relaxed) != me) id[w] = me;
    if (w != Draws) return;
    beat_at = GetTickCount64();
    static const HANDLE t = CreateThread(nullptr, 0, &watch, nullptr, 0, nullptr);
    (void)t;
}
} }
