#pragma once
#include <cstdint>

namespace trmod { namespace veh {

enum class VehEventKind : uint8_t {
    TheftStarted, TheftComplete, AlarmPulse, HornHonk,
    CrashImpact, Explosion, BailOut, TrialComplete, CourierComplete, TaxiFareComplete
};

struct VehEvent {
    VehEventKind kind = VehEventKind::HornHonk;
    int vehicle_instance = -1, npc_item = -1;
    float x = 0, y = 0, z = 0, intensity = 0;
};

struct EventQueue {
    static constexpr int kCap = 32;
    VehEvent items[kCap]{};
    int count = 0;
    void clear() { count = 0; }
    void push(const VehEvent& e) { if (count < kCap) items[count++] = e; }
};

}} // namespace trmod::veh
