// How rooms.trr lies on the disk: blocks of a megabyte, each deflated by itself (laras_home/city/rooms.py, squeeze()), so that
// all of the processor's cores can open them at once. Vertices and indices come as differences, byte beside like byte.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include "shortage.h"

namespace trmod { namespace rooms {
// Raw deflate (RFC 1951). False unless exactly n bytes come out of it. Reads nothing beyond end, writes nothing beyond n.
class Inflate {
    struct Tree { uint16_t count[16], symbol[288]; uint16_t quick[512]; };     // quick: symbol | length << 12 .. 0: longer than nine
    const uint8_t *p_, *end_;
    uint64_t bits_ = 0;
    int have_ = 0;
    bool bad_ = false;
    void fill() {
        while (have_ <= 56 && p_ < end_) { bits_ |= uint64_t(*p_++) << have_; have_ += 8; }
    }
    uint32_t take(int n) {
        if (have_ < n) fill();
        if (have_ < n) { bad_ = true; return 0; }
        const uint32_t v = uint32_t(bits_ & ((1ull << n) - 1));
        bits_ >>= n; have_ -= n;
        return v;
    }
    static bool plant(Tree& t, const uint8_t* length, int n) {
        memset(t.count, 0, sizeof t.count);
        memset(t.quick, 0, sizeof t.quick);
        for (int i = 0; i < n; ++i) ++t.count[length[i]];
        t.count[0] = 0;
        int left = 1;
        for (int k = 1; k < 16; ++k) { left = (left << 1) - t.count[k]; if (left < 0) return false; }
        uint16_t at[16] = {}, code[16] = {};
        for (int k = 1; k < 15; ++k) at[k + 1] = uint16_t(at[k] + t.count[k]);
        for (int k = 1, c = 0; k < 16; ++k) { c = (c + (k > 1 ? t.count[k - 1] : 0)) << 1; code[k] = uint16_t(c); }
        for (int i = 0; i < n; ++i) {
            const int k = length[i];
            if (!k) continue;
            t.symbol[at[k]++] = uint16_t(i);
            const uint32_t c = code[k]++;
            if (k > 9) continue;
            uint32_t r = 0;
            for (int b = 0; b < k; ++b) r |= (c >> b & 1) << (k - 1 - b);
            for (; r < 512; r += 1u << k) t.quick[r] = uint16_t(i | k << 12);
        }
        return true;
    }
    int next(const Tree& t) {
        if (have_ < 15) fill();
        const uint16_t q = t.quick[bits_ & 511];
        if (q) {
            const int k = q >> 12;
            if (k > have_) { bad_ = true; return 0; }
            bits_ >>= k; have_ -= k;
            return q & 0xFFF;
        }
        int code = 0, first = 0, index = 0;
        for (int k = 1; k < 16; ++k) {
            code |= int(take(1));
            const int n = t.count[k];
            if (code - n < first) return t.symbol[index + code - first];
            index += n; first = (first + n) << 1; code <<= 1;
        }
        bad_ = true;
        return 0;
    }
public:
    bool run(const uint8_t* from, size_t size, uint8_t* out, size_t n) {
        static const uint16_t base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258},
                              more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0},
                              far_[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577},
                              far_more[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        p_ = from; end_ = from + size; bits_ = 0; have_ = 0; bad_ = false;
        size_t at = 0;
        Tree letters, distances;
        for (bool last = false; !last;) {
            last = take(1) != 0;
            const uint32_t kind = take(2);
            if (bad_ || kind == 3) return false;
            if (kind == 0) {
                take(have_ & 7);
                const uint32_t len = take(16), inverse = take(16);
                if (bad_ || (len ^ inverse) != 0xFFFF || len > n - at) return false;
                for (uint32_t i = 0; i < len; ++i) out[at++] = uint8_t(take(8));
                if (bad_) return false;
                continue;
            }
            uint8_t length[320] = {};
            int nl = 288, nd = 30;
            if (kind == 1) {
                for (int i = 0; i < 288; ++i) length[i] = uint8_t(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
                for (int i = 0; i < 30; ++i) length[288 + i] = 5;
            } else {
                nl = int(take(5)) + 257; nd = int(take(5)) + 1;
                const int nc = int(take(4)) + 4;
                if (bad_ || nl > 286 || nd > 30) return false;
                uint8_t c[19] = {};
                for (int i = 0; i < nc; ++i) c[order[i]] = uint8_t(take(3));
                if (!plant(letters, c, 19)) return false;
                for (int i = 0; i < nl + nd;) {
                    const int s = next(letters);
                    if (bad_ || s > 18) return false;
                    if (s < 16) { length[i++] = uint8_t(s); continue; }
                    if (s == 16 && !i) return false;
                    const uint8_t v = s == 16 ? length[i - 1] : uint8_t(0);
                    int k = s == 16 ? 3 + int(take(2)) : s == 17 ? 3 + int(take(3)) : 11 + int(take(7));
                    if (bad_ || i + k > nl + nd) return false;
                    while (k--) length[i++] = v;
                }
            }
            if (!plant(letters, length, nl) || !plant(distances, length + nl, nd)) return false;
            for (;;) {
                int s = next(letters);
                if (bad_) return false;
                if (s < 256) { if (at >= n) return false; out[at++] = uint8_t(s); continue; }
                if (s == 256) break;
                s -= 257;
                if (s >= 29) return false;
                const size_t len = base[s] + take(more[s]);
                const int d = next(distances);
                if (bad_ || d >= 30) return false;
                const size_t back = far_[d] + take(far_more[d]);
                if (bad_ || back > at || len > n - at) return false;
                const uint8_t* q = out + at - back;
                for (size_t i = 0; i < len; ++i) out[at + i] = q[i];
                at += len;
            }
        }
        return at == n;
    }
};

enum Laid : uint32_t { Plain, Planes, Steps };      // byte beside like byte of the next record; and the differences of numbers
// The other way round: from planes of differences to records.
inline void put_back(std::vector<uint8_t>& a, uint32_t stride, uint32_t how) {
    if (how == Plain || !stride) return;
    const size_t n = a.size() / stride;
    std::vector<uint8_t> b(a.size());
    for (uint32_t k = 0; k < stride; ++k) {
        const uint8_t* q = a.data() + n * k;
        uint8_t* o = b.data() + k;
        uint8_t sum = 0;
        for (size_t i = 0; i < n; ++i) o[i * stride] = how == Planes ? sum = uint8_t(sum + q[i]) : q[i];
    }
    if (how == Steps && stride == 4) {
        uint32_t sum = 0;
        for (size_t i = 0; i < n; ++i) {
            uint32_t v;
            memcpy(&v, b.data() + i * 4, 4);
            sum += v >> 1 ^ (0u - (v & 1));
            memcpy(b.data() + i * 4, &sum, 4);
        }
    }
    a.swap(b);
}
constexpr size_t kBlock = 1 << 20;
struct Packed { const uint8_t* from; size_t size; uint8_t* to; size_t n; };
inline bool open_all(const std::vector<Packed>& job) {
    std::atomic<size_t> next{0};
    std::atomic<bool> ok{true};
    const auto work = [&] {
        const bool all = shortage::spare(shortage::Rooms, [&] {
            Inflate z;
            for (size_t i; ok && (i = next.fetch_add(1)) < job.size();) if (!z.run(job[i].from, job[i].size, job[i].to, job[i].n)) ok = false;
        });
        if (!all) ok = false;
    };
    std::vector<std::thread> crew;
    const size_t hands = (std::min<size_t>)((std::max)(1u, std::thread::hardware_concurrency()), (std::min<size_t>)(8, job.size()));
    // Fewer hands will do; one that was hired has to be waited for, whatever is thrown.
    try { crew.reserve(hands); for (size_t i = 1; i < hands; ++i) crew.emplace_back(work); } catch (...) {}
    work();
    for (auto& t : crew) t.join();
    return ok;
}
} }
