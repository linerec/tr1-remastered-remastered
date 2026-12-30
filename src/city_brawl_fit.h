#pragma once
#include <cstdint>
#include <cstring>
namespace trmod {
namespace brawl { constexpr int mark=0x200000; }
namespace fight {
// First take with a straight line to the target. The second baton comes down in front.
enum Swing { Jab, Cross, Hook, PushOff, OpenHand, Stick, Other };
inline Swing swing_of(const char* name) {
    const char* names[]={"jab","cross","swing","shove","slap","baton"};
    for (int i=0;i<Other;++i) if (!std::strcmp(names[i],name)) return Swing(i);
    return Other;
}
constexpr int touch_tick[]={12,13,11,18,13,14};
bool crook(uint32_t who,float* at);
bool meets(uint32_t who);
} }
