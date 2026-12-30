// Pictures out of a level of the first game: its table of sprites, read as its own loader reads it. No game, no GL (test/flat_test.cpp).
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod::flat {
struct Art {
    int w = 0, h = 0;                                      // dots
    int left = 0, top = 0, right = 0, bottom = 0;          // level units about its place, down is positive
    std::vector<uint32_t> dots;                            // R G B A, a byte each; A 0: nothing there
};
class Pictures {
public:
    bool read(const std::vector<uint8_t>& file) {
        d_ = &file; at_ = 0; good_ = true; sprites_ = names_ = 0;
        if (number<uint32_t>() != 0x20) return false;
        const uint32_t sheets = number<uint32_t>();
        sheets_ = at_; many_ = sheets; skip(sheets, 65536);
        number<uint32_t>();
        const int rooms = number<uint16_t>();
        for (int r = 0; r < rooms && good_; ++r) {
            skip(16, 1); skip(number<uint32_t>(), 2);
            skip(number<uint16_t>(), 32);                  // the ways out
            const uint32_t deep = number<uint16_t>(), wide = number<uint16_t>(); skip(deep * wide, 8);
            skip(2, 1); skip(number<uint16_t>(), 18); skip(number<uint16_t>(), 18); skip(4, 1);
        }
        for (const int size : {2, 2, 4, 32, 6, 8, 2, 4, 2, 18, 32, 20}) skip(number<uint32_t>(), size);
        sprites_ = number<uint32_t>(); sprite_at_ = at_; skip(sprites_, 16);
        names_ = number<uint32_t>(); name_at_ = at_; skip(names_, 8);
        skip(number<uint32_t>(), 16); skip(number<uint32_t>(), 16);
        const uint32_t boxes = number<uint32_t>(); skip(boxes, 20); skip(number<uint32_t>(), 2); skip(boxes, 12);
        skip(number<uint32_t>(), 2); skip(number<uint32_t>(), 22); skip(32, 256);
        colours_ = at_; skip(256, 3);
        return good_;
    }
    bool get(int name, Art& to) const {
        for (uint32_t i = 0; good_ && i < names_; ++i) {
            const size_t q = name_at_ + size_t(i) * 8;
            if (peek<int32_t>(q) != name) continue;
            const int first = peek<int16_t>(q + 6);
            if (first < 0 || uint32_t(first) >= sprites_) return false;
            const size_t s = sprite_at_ + size_t(first) * 16;
            const unsigned sheet = peek<uint16_t>(s), x = peek<uint8_t>(s + 2), y = peek<uint8_t>(s + 3);
            to.w = (peek<uint16_t>(s + 4) >> 8) + 1; to.h = (peek<uint16_t>(s + 6) >> 8) + 1;
            to.left = peek<int16_t>(s + 8); to.top = peek<int16_t>(s + 10); to.right = peek<int16_t>(s + 12); to.bottom = peek<int16_t>(s + 14);
            if (sheet >= many_ || x + to.w > 256 || y + to.h > 256 || to.right <= to.left || to.bottom <= to.top) return false;
            to.dots.assign(size_t(to.w) * to.h, 0);
            for (int v = 0; v < to.h; ++v) for (int u = 0; u < to.w; ++u) {
                const uint8_t c = peek<uint8_t>(sheets_ + size_t(sheet) * 65536 + (y + v) * 256 + x + u);
                if (c) to.dots[size_t(v) * to.w + u] = 0xFF000000u | part(c, 0) | part(c, 1) << 8 | part(c, 2) << 16;
            }
            return true;
        }
        return false;
    }
private:
    const std::vector<uint8_t>* d_ = nullptr;
    size_t at_ = 0, sheets_ = 0, sprite_at_ = 0, name_at_ = 0, colours_ = 0;
    uint32_t many_ = 0, sprites_ = 0, names_ = 0;
    bool good_ = false;
    template <class T> T peek(size_t q) const { T v{}; if (q + sizeof v <= d_->size()) std::memcpy(&v, d_->data() + q, sizeof v); return v; }
    template <class T> T number() { const T v = peek<T>(at_); skip(sizeof(T), 1); return v; }
    void skip(uint64_t n, uint64_t size) { if (!good_ || n * size > d_->size() - at_) good_ = false; else at_ += size_t(n * size); }
    uint32_t part(int c, int k) const { const uint32_t v = peek<uint8_t>(colours_ + size_t(c) * 3 + k) & 63; return v << 2 | v >> 4; }     // six bits each
};
}
