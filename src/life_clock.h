// Where the town's own tick goes: only for measuring offline (LIFE_CLOCK), else it is nothing at all.
#pragma once
#ifdef LIFE_CLOCK
#include <chrono>
#include <cstdio>
#include <cstring>
namespace trmod { namespace lifeclock {
struct Clock {
    const char* name[64] = {}; double sum[64] = {}, most[64] = {}; int n = 0, ticks = 0;
    std::chrono::steady_clock::time_point last;
    void start() { last = std::chrono::steady_clock::now(); }
    void lap(const char* what) {
        const auto now = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - last).count();
        last = now;
        int i = 0;
        while (i < n && std::strcmp(name[i], what)) ++i;
        if (i == n) { if (n == 64) return; name[n++] = what; }
        sum[i] += ms; if (ms > most[i]) most[i] = ms;
    }
    void done() {
        if (++ticks < 300) return;
        double all = 0;
        for (int i = 0; i < n; ++i) all += sum[i];
        std::printf("life clock: %.3f ms a tick\n", all / ticks);
        for (int i = 0; i < n; ++i) { std::printf("  %-22s %.3f  most %.2f\n", name[i], sum[i] / ticks, most[i]); sum[i] = most[i] = 0; }
        std::fflush(stdout);
        ticks = 0;
    }
};
inline Clock clock;
}}
#define LIFE_START() ::trmod::lifeclock::clock.start()
#define LIFE_LAP(what) ::trmod::lifeclock::clock.lap(what)
#define LIFE_DONE() ::trmod::lifeclock::clock.done()
#else
#define LIFE_START() ((void)0)
#define LIFE_LAP(what) ((void)0)
#define LIFE_DONE() ((void)0)
#endif
