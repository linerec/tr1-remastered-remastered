// Additional draws in town chunks. No existing thing, body or grip changes number.
#pragma once
#include "city_data.h"

namespace trmod { namespace city {
inline const uint32_t* bloom_spans(const File& f, size_t chunks, size_t things) {
    size_t n = 0;
    const auto* span = f.get<uint32_t>("BLOM", n);
    if (!span || n != 2*chunks) return nullptr;
    for (size_t i = 0; i < n; i += 2)
        if (span[i] > things || span[i+1] > things-span[i]) return nullptr;
    return span;
}

// The inclusive day range of a dated nod may run through New Year.
constexpr bool within_days(uint32_t seed, int day) {
    const int first = int(seed & 511u), last = int(seed >> 9 & 511u);
    return first <= last ? day >= first && day <= last : day >= first || day <= last;
}
} }
