// Build the TRG prefix using local TR1/TR2 probes and light records.
// The bytecode and authored settings are in laras_home/home_sky_recipe.py.
#pragma once
#include "home_rooms.h"

namespace trmod {
namespace homebuild {
namespace lighting {
using rooms::Bytes;
using rooms::require;
using rooms::Stream;

inline void convert(Stream& s, const Bytes& src, uint32_t op) {
    if (op == 5) { // zero probes in lit interiors
        size_t count = s.next(4);
        require(count <= (s.length-s.out.size())/24);
        s.out.resize(s.out.size()+24*count);
        return;
    }
    size_t pos = s.next(4);
    size_t count = s.next(4);
    require(pos <= src.size());
    if (op == 4) { // WALL turns through 180 degrees, reversing sector order
        require(count <= (src.size()-pos)/24);
        while (count) {
            size_t at = pos+24*--count;
            for (int face : {1,0,2,3,5,4}) s.copy(src, at+4*face, 4);
        }
    } else if (op == 6 || op == 7) {
        Bytes probe(24);
        size_t repeats = count;
        if (op == 6) { // average populated sectors in the library
            require(count <= (src.size()-pos)/24 && count <= 65536);
            repeats = s.next(4);
            uint32_t sum[24]{};
            uint32_t n = 0;
            for (size_t i = 0; i < count; ++i, pos += 24) {
                if (src[pos+3] == 0) continue;
                for (int j = 0; j < 24; ++j) sum[j] += src[pos+j];
                ++n;
            }
            require(n != 0);
            for (int j = 0; j < 24; ++j)
                probe[j] = static_cast<unsigned char>((sum[j]+n/2)/n);
        } else { // forecourt probe, with a falloff towards the tunnel
            require(24 <= src.size()-pos && 8 <= s.recipe.size()-s.cursor);
            double f;
            std::memcpy(&f, s.recipe.data()+s.cursor, 8);
            s.cursor += 8;
            require(f >= 0.0 && f <= 1.0);
            for (int j = 0; j < 24; ++j) {
                double value = src[pos+j]*(j%4 == 3 ? 1.0 : f);
                auto k = static_cast<unsigned>(value);
                // numpy.round uses ties to even, regardless of the host FPU.
                if (value > k+0.5 || (value == k+0.5 && (k&1))) ++k;
                probe[j] = static_cast<unsigned char>(k);
            }
        }
        require(repeats <= (s.length-s.out.size())/24);
        for (size_t i = 0; i < repeats; ++i) s.copy(probe, 0, 24);
    } else if (op == 8) { // light points follow the turned WALL rooms
        require(count <= (src.size()-pos)/28);
        int32_t shift[3]{};
        for (auto& v : shift) v = static_cast<int32_t>(s.next(4));
        for (size_t i = 0; i < count; ++i, pos += 28) {
            for (int j = 0; j < 3; ++j) {
                float v;
                std::memcpy(&v, src.data()+pos+4*j, 4);
                v = static_cast<float>(shift[j]) + (j == 1 ? v : -v);
                uint32_t bits;
                std::memcpy(&bits, &v, 4);
                s.put(bits, 4);
            }
            s.copy(src, pos+12, 16);
        }
    } else {
        throw std::runtime_error("Home: unknown ambient operation");
    }
}

inline Bytes make(const Bytes& gym, const Bytes& assault, const Bytes& wall, const Bytes& recipe) {
    return Stream(recipe, 0x3154494cu).run(gym, assault, wall, convert); // LIT1
}
} // lighting
} // homebuild
} // trmod
