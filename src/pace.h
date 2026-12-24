// How fast the vehicles are: one factor for all of them, in one place.
//
// The definitions (laras_home/vehicles_def, kingsmere.vehicle, whatever somebody has written himself), the hurts, the damage
// and the thresholds in the code were all written when a saloon did 220 units a tick, 55 km/h. quicken() lifts what is read
// from a file to today's speeds; old() brings a speed of today back into the measure those numbers were written in, so that
// an ordinary mistake at today's ordinary speed does the harm it always did. vehicle_speed in trr.ini (percent) goes on top.
#pragma once
#include <algorithm>
#include <atomic>

#include "bike_sim.h"
#include "vehicle_def.h"

namespace trmod { namespace speeds {
constexpr float kNow = 1.73f;                               // a saloon: 220 has become 380, 95 km/h

inline std::atomic<float>& chosen() { static std::atomic<float> share{1.f}; return share; }        // vehicle_speed / 100
inline void choose(float percent) { chosen() = (std::max)(.5f, (std::min)(1.5f, percent / 100)); }
inline float share() { return kNow * chosen().load(std::memory_order_relaxed); }
inline float old(float speed) { return speed / (std::max)(1.f, share()); }

// What the top speed of that kind of vehicle has grown by.
inline float of(veh::Archetype a, veh::DriveType drive, float top) {
    switch (a) {
    case veh::Archetype::Pedal: return 1.25f;
    case veh::Archetype::Heavy: return 1.64f;
    case veh::Archetype::TwoWheel: return 1.96f;
    default: break;
    }
    if (drive == veh::DriveType::AWD) return 1.635f;
    return (std::min)(kNow + .0009f * (std::max)(0.f, top - 220), 530 / (std::max)(top, 1.f));       // 285 has become 510; nothing is made faster than 530
}
inline void quicken(veh::VehicleDef& d) {
    auto& h = d.handling;
    h.top_speed *= (std::max)(1.f, of(d.archetype, h.drive, h.top_speed)) * chosen().load();
}
// Home's motorbike 210: 460; Kingsmere's big one 250: 480; a moped 118: 190, 47 km/h; a bicycle 86: 110.
inline void quicken(bike::Tuning& t) {
    const float top = t.top;
    t.top = (top <= 100 ? top * 1.28f : top <= 160 ? top * 1.61f : (std::max)(top, (std::min)(530.f, 460 + (top - 210) * .5f))) * chosen().load();
}
} }  // namespace trmod::speeds
