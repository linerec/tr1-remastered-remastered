// A single atomic snapshot from the borough simulation to the render thread.
// The renderer never consults the journal, real time or anyone's save file.
#pragma once
#include <atomic>
#include "town_day.h"

namespace trmod { namespace daylight {
inline std::atomic<int>& clock_ticks() {
    static std::atomic<int> ticks{0};
    return ticks;
}
inline void publish(int ticks) { clock_ticks().store(ticks, std::memory_order_relaxed); }

struct Light {
    float night, amber, lamps, hour;
};
inline float ease(float x) {
    return x <= 0 ? 0.f : x >= 1 ? 1.f : x*x*(3.f - 2.f*x);
}
inline Light sample(int ticks) {
    // 90 simulation ticks per borough minute. Preserve the unmodified image
    // between 08:00 and 17:00, then pass through golden hour and blue hour.
    const float hour = (town::minutes(ticks) % 1440 + (ticks % 90) / 90.f) / 60.f;
    const float t = hour < 12 ? (8.f - hour) / 3.5f : (hour - 17.f) / 4.f;
    const float lamps = hour < 12 ? ease((t - .54f) / .22f) : ease((t - .42f) / .26f);
    return {ease(t), ease(t / .51f) * (1.f - ease((t - .51f) / .4f)), lamps, hour};
}
// Test sessions can jump forwards to a time of day. Never rewind memories.
inline int advance(int ticks, const char* hhmm) {
    if (!hhmm) return -1;
    for (int i = 0; i < 5; ++i)
        if (i == 2 ? hhmm[i] != ':' : (hhmm[i] < '0' || hhmm[i] > '9')) return -1;
    if (hhmm[5]) return -1;
    const int h = 10 * (hhmm[0] - '0') + (hhmm[1] - '0');
    const int m = 10 * (hhmm[3] - '0') + (hhmm[4] - '0');
    if (h > 23 || m > 59) return -1;
    return (h * 60 + m + 1440 - town::minutes(ticks) % 1440) % 1440;
}
} }
