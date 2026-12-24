// What each step of loading costs of the PC's memory and of the card's, in trr.log. Only with a trr_test.ini.
#pragma once
#include <windows.h>
#include <psapi.h>
#include <dxgi1_4.h>
namespace trmod {
void log(const char* fmt, ...);
bool cfg_testing();
// What this program has on the card, OpenGL's textures too (Windows keeps the books by program), and what Windows lets it have: MB, -1 unknown.
// The card is the one with the most memory of its own.
inline void card_memory(double& used, double& budget) {
    static IDXGIAdapter3* const card = []() -> IDXGIAdapter3* {
        IDXGIAdapter3* best = nullptr;
        const HMODULE dll = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto make = dll ? reinterpret_cast<HRESULT(WINAPI*)(REFIID, void**)>(GetProcAddress(dll, "CreateDXGIFactory1")) : nullptr;
        IDXGIFactory1* all = nullptr;
        if (!make || make(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&all)) < 0) return nullptr;
        SIZE_T most = 0;
        IDXGIAdapter1* one = nullptr;
        for (UINT i = 0; all->EnumAdapters1(i, &one) >= 0; ++i) {
            DXGI_ADAPTER_DESC1 d = {};
            IDXGIAdapter3* a = nullptr;
            if (one->GetDesc1(&d) >= 0 && d.DedicatedVideoMemory > most && one->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&a)) >= 0) {
                if (best) best->Release();
                best = a;
                most = d.DedicatedVideoMemory;
            }
            one->Release();
        }
        all->Release();
        return best;
    }();
    DXGI_QUERY_VIDEO_MEMORY_INFO v = {};
    used = budget = -1;
    if (!card || card->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v) < 0) return;
    used = double(v.CurrentUsage) / (1 << 20);
    budget = double(v.Budget) / (1 << 20);
}
inline void mem_note(const char* after) {
    if (!cfg_testing()) return;
    PROCESS_MEMORY_COUNTERS_EX m = {};
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m)) return;
    static volatile LONG64 was = 0;
    const LONG64 now = LONG64(m.PrivateUsage), before = InterlockedExchange64(&was, now);
    double used, budget;
    card_memory(used, budget);
    log("memory: %.2f GB committed, %.2f there; %+.0f MB: %s; on the card %.0f MB of %.0f", double(now) / (1 << 30), double(m.WorkingSetSize) / (1 << 30),
        double(now - before) / (1 << 20), after, used, budget);
}
}
