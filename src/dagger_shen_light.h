// In daylight the street lamps are out. The lamp on the stage uses the town's
// portable light slot for the duration of the last act, if the slot is free.
#pragma once
#include "lamp.h"

namespace trmod { namespace shen_light {
inline std::atomic<uint64_t> until{0};
inline std::mutex lock;
inline lamp::Light wick;
inline void play(const lamp::Light& light, uint64_t now) {
    std::lock_guard<std::mutex> hold(lock);
    wick = light;
    until.store(now+180,std::memory_order_relaxed);
}
inline void draw(lamp::Light& light, uint64_t now) {
    if (light.at[3] > 0 || now >= until.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> hold(lock);
    light = wick;
}
} }
