#pragma once
#include <atomic>
#include "own_things.h"

namespace trmod { namespace account {
// The seam in the middle of Dora's bench is level with the white post. Level axes, y down.
constexpr float benchX=18.95f*1024,benchZ=758.16f*1024,benchY=2434;
inline std::atomic<bool> longLine{};
inline std::atomic<float> drumAngle{};
inline bool available(const Thing& t,bool rope){
    return t.needs==None || (t.needs==LongRope && rope);
}
inline unsigned display(bool rope){
    unsigned mask=0;
    for(auto& t:stock)
        if(!*t.fitted && available(t,rope))mask|=1u<<unsigned(t.model);
    return mask;
}
} }
