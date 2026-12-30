#pragma once
#include <atomic>
#include <cstdint>

namespace trmod {
namespace citymix { struct Scene; class Bank; }
namespace strip {
inline std::atomic<float> mist{0};
inline std::atomic<bool> outbound{false};
inline std::atomic<float> bank{0};     // how much of the sea of cloud lies there: it comes while she climbs, wherever the town begins
constexpr float lastLight=19.34f, deck=.546f;
// Use the town's own lamps, noise field and depth-tested fog right out over the water.
template<class View> inline void sea_bank(View& v,float share) {
    v.fret=1;
    v.vapour.top=33.f+360.f*(v.fog>.35f?v.fog-.35f:0.f);
    if(v.vapour.thick<.446f*share) v.vapour.thick=.446f*share;
    v.vapour.creep=.28f*share;
    v.haze[0]=.112f; v.haze[1]=.146f; v.haze[2]=.217f;
}
inline std::atomic<bool> hands{false}, flying{false}, skip{false};
inline bool evening() { return flying && outbound; }
inline uint32_t poll(uint32_t flags) {
    if(!flying) return flags;
    if(flags&(0x200000u|0x100u)) skip=true;
    return flags&~(0x200000u|0x100u);
}
struct Hooks {
    int (*floor)(int,int,int)=nullptr;
    bool (*tick)(uint8_t*,bool,bool,bool)=nullptr;
    void (*test)(const char*)=nullptr;
    void (*mix)(citymix::Scene&,const citymix::Bank&,const float*,const float*)=nullptr;
};
inline Hooks hooks;
} }
