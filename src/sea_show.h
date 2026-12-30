// What the thing in the fog is doing just now, for whoever draws it, rains for it or lets it be heard. Written by the control
// thread (sea_play.inl), read by any. Without it nothing here says anything.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>

#include "sea_event.h"

namespace trmod { namespace seashow {
struct Shared {
    std::atomic<bool> on{false};                                     // it is there
    std::atomic<long long> born{0}, tick{0};                         // microseconds: its second 0; the last tick of the game
    std::atomic<float> x{0}, z{0}, out{100}, hush{0};                // the place (town, city units); how still the place itself is, 0..1
    std::atomic<float> eve{0};                                       // how far the town's air has gone over to it, 0..1: gathers before it comes, lets go long after it
    std::atomic<bool> been{false};                                   // this air is what it has left behind
    std::atomic<int> course{0};
};
inline Shared& shared() { static Shared s; return s; }
inline long long now() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// Its second; -1 there is nothing. It goes on evenly between two ticks, and while the game stands so does it.
inline float clock() {
    const Shared& s = shared();
    if (!s.on.load(std::memory_order_acquire)) return -1;
    const long long t = (std::min)(now(), s.tick.load(std::memory_order_relaxed) + 60000) - s.born.load(std::memory_order_relaxed);
    return (std::max)(0.f, float(double(t) * 1e-6));
}
inline bool frozen() { return now() - shared().tick.load(std::memory_order_relaxed) > 200000; }
inline seaevent::Place place() {
    const Shared& s = shared();
    return {s.x.load(std::memory_order_relaxed) / 434.f, s.z.load(std::memory_order_relaxed) / 434.f, s.out.load(std::memory_order_relaxed), s.course.load(std::memory_order_relaxed)};
}
struct Air { bool on = false; float fog = 0, rain = 0, wind = 0, cloud = 0, hush = 0, gloom = 0; };
// The weather it brings, over the day's own.
inline Air air() {
    const Shared& s = shared();
    Air a;
    const float e = seaevent::ramp(s.eve.load(std::memory_order_relaxed), 0, 1), t = clock();
    a.fog = .66f * e; a.cloud = (std::min)(1.f, 1.5f * e);
    a.hush = (std::max)(s.hush.load(std::memory_order_relaxed), .9f * e);
    a.gloom = e;                                                     // lamps, windows and what is left of the day
    a.rain = s.been.load(std::memory_order_relaxed) ? .30f * e * e : .10f * seaevent::ramp(e, .6f, 1);
    if (t >= 0) {
        const seaevent::Weather w = seaevent::weather(t, place());
        a.fog = (std::max)(w.fog, a.fog);
        a.rain = (std::max)(w.rain, a.rain); a.wind = w.wind; a.cloud = (std::max)(a.cloud, seaevent::ramp(t, 0, 10) * (1 - seaevent::ramp(t, 98, seaevent::kLength)));
        a.hush = (std::max)(a.hush, w.hush);
    }
    a.on = a.fog > .001f || a.rain > .001f || a.hush > .004f;
    return a;
}
} }
