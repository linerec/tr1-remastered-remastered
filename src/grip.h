#pragma once
// Vehicle contact publishes one scalar. Draw code never reads the live rig.
#include <atomic>

namespace trmod { namespace grip {
inline std::atomic<float>& channel() {
    static std::atomic<float> value{0.f};
    return value;
}
inline void set(float contact) {
    channel().store(contact>0 && contact<=1 ? contact : 0.f,std::memory_order_relaxed);
}
inline float read() {return channel().load(std::memory_order_relaxed);}
inline bool handMesh(int count) {return count==8436 || count==11016;}

// The small fingers start wrapping first. The thumb closes last and
// releases first. Angles in radians, thumb travel in hand bind units.
struct Curl {float index,little,thumb;};
inline Curl curl(float u) {
    const float late=u*u;
    return {.70f*u,.83f*(2*u-late),3.f*late};
}
}}
