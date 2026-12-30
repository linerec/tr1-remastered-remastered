// Shared by the traffic controller, market picture and street play.
#pragma once
#include <atomic>
#include <cstdint>

namespace trmod { namespace prom {
enum Kind : uint32_t { Hut, Plate, Tide, Scope, Floral, Ices, Signal, Beacon, Tea, Phone, Post, WC, Ring };
struct Fixture {
    float x, y, z, angle;
    uint32_t kind, number, mesh, other;
};
static_assert(sizeof(Fixture) == 32, "PRMD");
// Only the controller writes the aspect. The render thread never touches
// a walker's or a driver's live state. One standalone pelican on the coast.
constexpr uint16_t crossing = 0x506d;
inline std::atomic<unsigned> lamps{2u};       // green to drivers
inline std::atomic<bool> button{false};
} }
