#pragma once
// Vehicle contact publishes one scalar. Draw code never reads the live rig.
#include <atomic>
#include "hand_contact.h"

namespace trmod { namespace grip {
inline std::atomic<int>& tool() {
    static std::atomic<int> value{0};
    return value;
}
inline std::atomic<float>& channel() {
    static std::atomic<float> value{0.f};
    return value;
}
inline void set(float contact) {
    channel().store(contact>0 && contact<=1 ? contact : 0.f,std::memory_order_relaxed);
}
inline float read() {return channel().load(std::memory_order_relaxed);}
// A film: her right hand makes a pistol of itself, two fingers out, the others folded in. 0 not at all, 1 quite.
inline std::atomic<float>& pointing() {
    static std::atomic<float> value{0.f};
    return value;
}
// Only a staged left-hand book_edge cue drives this channel.
inline std::atomic<float>& bookEdge() {
    static std::atomic<float> value{0.f};
    return value;
}
inline bool handMesh(int count) {return count==8436 || count==11016;}

// The small fingers start wrapping first. The thumb closes last and
// releases first. Angles in radians, thumb travel in hand bind units.
struct Curl {float index,little,thumb;};
inline Curl curl(float u) {
    const float late=u*u;
    return {.70f*u,.83f*(2*u-late),3.f*late};
}
}}
