// 30 Hz British four-aspect signals. One clock drives every lens and driver.
#pragma once
#include <atomic>
#include <cmath>
namespace trmod { namespace junctions {
constexpr int red=1, amber=2, green=4, half=390;
inline int aspect(int tick) {
    tick%=2*half;
    if (tick<0) tick+=2*half;
    if (tick<240) return green;
    if (tick<330) return amber;
    if (tick<2*half-45) return red;
    return red|amber;
}
inline int mask(int tick) {
    return aspect(tick) | (aspect(tick+half)<<3);
}
struct Crossing {int x,z;};
// Matches the paired stop lines and corner posts in high_street.py.
constexpr Crossing lights[]={{34,104},{56,104},{78,104},
    {34,176},{78,176},{122,176},{56,200},{100,200},{144,200},{34,224},{122,224}};
inline int offset(int x,int z) { return (x*17+z*11)%(2*half); }
// Bind only to a level that actually submitted the new HD lens batch.
inline std::atomic<const void*>& installed() {
    static std::atomic<const void*> rooms{nullptr};
    return rooms;
}
inline int gap(float x,float z,float yaw,float front,int speed,int tick) {
    const float dx=std::sin(yaw), dz=std::cos(yaw);
    const bool ns=std::fabs(dz)>.985f;
    if (!ns && std::fabs(dx)<.985f) return -1;
    for (auto c:lights) {
        const float u=c.x*1024.f-x,v=c.z*1024.f-z;
        // Approaching on the left, never stop a vehicle clearing the box.
        const float side=u*dz-v*dx;
        if (side<100 || side>2050) continue;
        const float remaining=u*dx+v*dz-3400-front;
        if (remaining<0 || remaining>4600) continue;
        const int phase=aspect(tick+offset(c.x,c.z)+(ns?0:half));
        if (phase==green) continue;
        // If already committed on amber, clear the junction.
        if (phase==amber && speed>0 && remaining<speed*speed/16.f+speed) continue;
        return int(remaining)+240; // RoadMotion leaves a 320-unit gap
    }
    return -1;
}
}}
