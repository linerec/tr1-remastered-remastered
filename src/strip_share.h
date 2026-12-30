// Between two ticks: the engine draws whatever moves on the way from the last to this one. For what reads the strip and the aeroplane.
#pragma once
#include "engine.h"
#include "strip.h"
namespace trmod { namespace strip {
inline float share() {
    if(!g_base || *reinterpret_cast<const int32_t*>(g_base+tr1::RVA_LEVEL_TIMER)-written>1) return 1;      // nothing new this tick: it stands
    return std::clamp(float(*reinterpret_cast<const int32_t*>(g_base+tr1::RVA_FRAME_FRAC))/256.f,0.f,1.f);
}
} }
