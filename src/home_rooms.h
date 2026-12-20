// PHD room construction, paired with laras_home/home_rooms.py. Offsets are
// relative to the three hash-pinned input levels, never to process memory.
#pragma once
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <vector>

namespace trmod {
namespace homebuild {
namespace rooms {
using Bytes = std::vector<unsigned char>;

// PHD and TRG plans share the framing, bounded streams and first three
// operations. The format signature selects a separate set of conversions.
inline void require(bool ok) {
    if (!ok) throw std::runtime_error("Home: invalid room recipe");
}

struct Stream {
    const Bytes& recipe;
    size_t cursor = 0;
    size_t length;
    Bytes out;

    explicit Stream(const Bytes& data, uint32_t magic) : recipe(data) {
        require(next(4) == magic);
        length = next(4);
        require(length > 0 && length <= 32*1024*1024);
        out.reserve(length);
    }
    static uint32_t read(const Bytes& file, size_t pos, size_t n) {
        require(n <= 4 && pos <= file.size() && n <= file.size()-pos);
        uint32_t value = 0;
        std::memcpy(&value, file.data()+pos, n);
        return value;
    }
    uint32_t next(size_t n) {
        uint32_t value = read(recipe, cursor, n);
        cursor += n;
        return value;
    }
    void copy(const Bytes& file, size_t pos, size_t n) {
        require(pos <= file.size() && n <= file.size()-pos && n <= length-out.size());
        if (n) out.insert(out.end(), file.data()+pos, file.data()+pos+n);
    }
    void put(uint32_t value, size_t n) {
        require(n <= 4 && n <= length-out.size());
        auto p = reinterpret_cast<const unsigned char*>(&value);
        out.insert(out.end(), p, p+n);
    }

    template<class Convert>
    Bytes run(const Bytes& gym, const Bytes& assault, const Bytes& wall, Convert convert) {
        const Bytes* levels[] = {&gym, &assault, &wall};
        const Bytes* source = &gym;
        for (;;) {
            auto op = next(1);
            if (op == 0) {
                require(cursor == recipe.size() && out.size() == length);
                return std::move(out);
            } else if (op == 1) {
                size_t n = next(4);
                copy(recipe, cursor, n);
                cursor += n;
            } else if (op == 2) {
                auto id = next(1);
                require(id < 3);
                source = levels[id];
            } else if (op == 3) {
                size_t pos = next(4);
                size_t n = next(4);
                copy(*source, pos, n);
            } else {
                convert(*this, *source, op);
            }
        }
    }

    void phd(const Bytes& src, uint32_t op) {
        switch (op) {
        case 4: { // translation and optional axis reversal in the field width
            size_t pos = next(4);
            auto width = next(1);
            auto reverse = next(1);
            require((width == 1 || width == 2 || width == 4) && reverse <= 1);
            auto base = next(4);
            auto value = read(src, pos, width);
            put(reverse ? base-value : base+value, width);
            break;
        }
        case 5: {
            auto flags = read(src, next(4), 2);
            put((flags & 1) | ((flags & 0x28) ? 0x100u : 0), 2);
            break;
        }
        case 6: { // only retained floor instructions contribute to the end bit
            auto word = read(src, next(4), 2);
            auto turn = next(1);
            auto last = next(1);
            require(turn <= 1 && last <= 1);
            put((word & (turn ? 31u : 0x7fffu)) | (last << 15), 2);
            break;
        }
        case 7: { // TR2 vertices: discard secondary light/attributes, turn WALL
            size_t pos = next(4);
            auto count = next(2);
            auto width = next(4);
            auto dy = next(4);
            auto depth = next(4);
            require(pos <= src.size() && count <= (src.size()-pos)/12);
            for (uint32_t k = 0; k < count; ++k, pos += 12) {
                if (width) {
                    put(width-read(src, pos, 2), 2);
                    put(dy+read(src, pos+2, 2), 2);
                    put(depth-read(src, pos+4, 2), 2);
                    copy(src, pos+6, 2);
                } else {
                    copy(src, pos, 8);
                }
            }
            break;
        }
        default:
            throw std::runtime_error("Home: unknown PHD room operation");
        }
    }
};

inline Bytes make(const Bytes& gym, const Bytes& assault, const Bytes& wall, const Bytes& recipe) {
    return Stream(recipe, 0x31534d52u).run(gym, assault, wall, // RMS1
        [](Stream& s, const Bytes& src, uint32_t op) { s.phd(src, op); });
}
} // rooms
} // homebuild
} // trmod
