// Sure Footing also runs without a city. Only the city supplies extra tilts.
#pragma once
#include <cstdint>

namespace trmod { namespace city { namespace wild {
using Tilt = bool (*)(uint8_t*,int8_t&,int8_t&);
inline Tilt& chute() {
    static Tilt test=nullptr;
    return test;
}
} } }
