// What a thread has read from the disk goes to the card a few megabytes a picture, so that no picture waits for it.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
namespace trmod {
struct Crate {
    enum Kind { Bytes, Layers, Round };      // a buffer; an array of pictures, level by level; round pictures one after another, six sides a level
    unsigned id = 0;
    Kind kind = Bytes;
    unsigned format = 0;
    int unit = 16, side = 0, layers = 0, mips = 1;       // unit: bytes to a block of 4 x 4
    const uint8_t* from = nullptr;
    size_t size = 0;
};
class Haul {
public:
    void clear() { *this = Haul(); }
    void add(const Crate& c) { if (c.id && c.from && c.size) crates_.push_back(c); }
    bool done() const { return now_ >= crates_.size(); }
    // About so many bytes more. true: that was the last of it.
    template <class G> bool step(G& gl, size_t most) {
        for (size_t spent = 0; !done() && spent < most;) {
            const Crate& c = crates_[now_];
            const size_t n = c.kind == Crate::Bytes ? bytes(gl, c, most - spent) : c.kind == Crate::Layers ? layers(gl, c, most - spent) : round(gl, c);
            spent += n;
            at_ += n;
            if (!n || at_ >= c.size) { ++now_; at_ = 0; mip_ = layer_ = 0; }
        }
        return done();
    }
private:
    std::vector<Crate> crates_;
    size_t now_ = 0, at_ = 0;
    int mip_ = 0, layer_ = 0;
    static size_t block(const Crate& c, int side) { const size_t b = size_t((std::max(side, 1) + 3) / 4); return b * b * size_t(c.unit); }
    template <class G> size_t bytes(G& gl, const Crate& c, size_t most) {
        const size_t n = (std::min)(most, c.size - at_);
        gl.NamedBufferSubData(c.id, ptrdiff_t(at_), ptrdiff_t(n), c.from + at_);
        return n;
    }
    template <class G> size_t layers(G& gl, const Crate& c, size_t most) {
        if (mip_ >= c.mips || c.layers < 1) return 0;
        const int side = (std::max)(1, c.side >> mip_);
        const size_t one = block(c, side);
        const int n = (std::min)(c.layers - layer_, int((std::max)(size_t(1), (std::min)(most / one, size_t(c.layers)))));
        if (at_ + one * size_t(n) > c.size) return 0;
        gl.CompressedTextureSubImage3D(c.id, mip_, 0, 0, layer_, side, side, n, c.format, int(one * size_t(n)), c.from + at_);
        if ((layer_ += n) == c.layers) { layer_ = 0; ++mip_; }
        return one * size_t(n);
    }
    template <class G> size_t round(G& gl, const Crate& c) {
        size_t n = 0;
        for (int m = 0; m < c.mips && layer_ < c.layers; ++m) {
            const int side = c.side >> m;
            const size_t k = block(c, side) * 6;
            if (at_ + n + k > c.size) return 0;
            gl.CompressedTextureSubImage3D(c.id, m, 0, 0, layer_ * 6, side, side, 6, c.format, int(k), c.from + at_ + n);
            n += k;
        }
        ++layer_;
        return n;
    }
};
}
