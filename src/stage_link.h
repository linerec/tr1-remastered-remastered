// The wheel is on another thread and may stay up while control ticks stop.
#pragma once
#include "stage.h"
#include <atomic>
#include <cwchar>
#include <mutex>
#include <string>

namespace trmod::city::stage {
struct Ring {
    std::mutex lock;
    std::wstring name[kThings][2],line[kThings][2];
    std::atomic<unsigned> held{0};
    std::atomic<bool> korean{false};
    std::atomic<int> cursor{0};
    const wchar_t* label() const { return korean?L"\ucc3e\uc740 \ubb3c\uac74":L"Things found"; }
    void turn(int steps) {
        const unsigned bits=held;
        if (!bits) return;
        int i=cursor;
        const int way=steps<0?-1:1;
        if (!(bits&(1u<<i))) steps=way;
        for (;steps;steps-=way) {
            do { i=(i+kThings+way)%kThings; } while (!(bits&(1u<<i)));
        }
        cursor=i;
    }
    void show(wchar_t* title,wchar_t* sub,wchar_t* hint,size_t n) {
        const std::lock_guard<std::mutex> hold(lock);
        turn(0);
        const int i=cursor,k=korean?1:0;
        wcsncpy_s(title,n,name[i][k].c_str(),_TRUNCATE);
        wcsncpy_s(sub,n,line[i][k].c_str(),_TRUNCATE);
        wcsncpy_s(hint,n,k?L"\ud720\uc744 \ub3cc\ub824 \ubcf4\uae30":L"Scroll to turn",_TRUNCATE);
    }
};
inline Ring& ring() { static Ring r; return r; }
// A standalone build without the encounter controller still counts native shots.
inline auto& fired() { static void (*count)(int)=nullptr; return count; }
inline auto& channel() { static bool (*handler)(const char*)=nullptr; return handler; }
}
