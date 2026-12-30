#pragma once
// Loose bodies and street play run on the same control thread. Keep the
// largest of several entries on one tick (the rest may just be litter).
namespace trmod { namespace city {
struct Splash {
    float x = 0, z = 0, power = 0;
    void offer(float u,float v,float strength) {
        if (strength>power) { x=u; z=v; power=strength; }
    }
};
inline Splash& water_entry() { static Splash event; return event; }
} }
