// The town and the countryside on top of the first Home build. Twin of laras_home/home_town.py, which writes the
// payload: corrections to vertices the first build made, places in its index buffer, tree poses and TRR's own geometry.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>
#include "home_tree.h"

namespace trmod::homebuild::town {
using Bytes = std::vector<unsigned char>;
constexpr unsigned magic = 0x314e5754;   // TWN1
constexpr size_t poseSize = 76;

inline void check(bool ok) {
    if (!ok) throw std::runtime_error("invalid Home town data");
}
struct Span {
    const unsigned char* at = nullptr;
    size_t size = 0;
    Span take(size_t n) {
        check(n <= size);
        const Span s{at, n};
        at += n;
        size -= n;
        return s;
    }
    template<class T>
    T get(size_t offset) const {
        check(offset <= size && sizeof(T) <= size - offset);
        T v;
        std::memcpy(&v, at + offset, sizeof v);
        return v;
    }
};
// Numbers in base 128, little end first, at most five bytes each.
struct Numbers {
    Span s;
    uint64_t next() {
        uint64_t v = 0;
        for (unsigned k = 0; k < 5; ++k) {
            check(s.size != 0);
            const unsigned char c = *s.at++;
            --s.size;
            v |= uint64_t(c & 127) << (7 * k);
            if (c < 128) return v;
        }
        check(false);
        return 0;
    }
};

// A file as copies out of the first build and stored bytes.
inline Bytes delta(Span d, Span base, size_t limit) {
    check(d.get<unsigned>(0) == magic + 1 && d.get<unsigned>(4) == base.size);
    const size_t size = d.get<unsigned>(8), count = d.get<unsigned>(12);
    check(size <= limit && count <= d.size / 8);
    d.take(16);
    const Span ops = d.take(count * 8);
    Bytes out;
    out.reserve(size);
    for (size_t k = 0; k < count; ++k) {
        const size_t n = ops.get<unsigned>(8 * k);
        const int from = ops.get<int>(8 * k + 4);
        check(n <= size - out.size());
        if (from < 0) {
            const Span own = d.take(n);
            out.insert(out.end(), own.at, own.at + n);
        } else {
            check(size_t(from) <= base.size && n <= base.size - from);
            out.insert(out.end(), base.at + from, base.at + from + n);
        }
    }
    check(out.size() == size && d.size == 0);
    return out;
}

struct Pose { unsigned part; double x, y, z, a, b, sy, tint[3]; };

inline Pose pose(const Span& posed, unsigned k) {
    Pose t;
    double v[9];
    t.part = posed.get<unsigned>(k * poseSize);
    for (unsigned j = 0; j < 9; ++j) {
        v[j] = posed.get<double>(k * poseSize + 4 + 8 * j);
        check(std::isfinite(v[j]) && std::abs(v[j]) <= 1e7);
    }
    t.x = v[0]; t.y = v[1]; t.z = v[2]; t.a = v[3]; t.b = v[4]; t.sy = v[5];
    std::copy(v + 6, v + 9, t.tint);
    check(t.part < 2 && (t.a != 0 || t.b != 0));
    return t;
}

inline void grow(unsigned char* out, const trees::Prototype& tree, const Pose& t) {
    const unsigned first = t.part ? trees::trunk : 0;
    const unsigned count = t.part ? trees::vertexCount - trees::trunk : trees::trunk;
    const double s = std::sqrt(t.a * t.a + t.b * t.b), ca = t.a / s, sa = t.b / s;
    const bool plain = t.tint[0] == 1 && t.tint[1] == 1 && t.tint[2] == 1;
    std::memcpy(out, &tree.vertices[first * 20], count * 20);
    for (unsigned j = 0; j < count; ++j) {
        unsigned char* p = out + 20 * j;
        int16_t old[3];
        std::memcpy(old, p, sizeof old);
        const double px = old[0] - 5632, py = old[1] - 2304, pz = old[2] - 1536;
        trees::position(p, px * t.a - pz * t.b + t.x);
        trees::position(p + 2, py * t.sy + t.y);
        trees::position(p + 4, px * t.b + pz * t.a + t.z);
        const double nx = p[8] - 127.0, nz = p[10] - 127.0;
        p[8] = trees::normal(nx * ca - nz * sa);
        p[10] = trees::normal(nx * sa + nz * ca);
        if (plain) continue;
        for (int attr : {12, 16}) for (int k = 0; k < 3; ++k)
            p[attr + k] = static_cast<unsigned char>(std::clamp(p[attr + k] * t.tint[k], 0.0, 255.0));
    }
}

inline Bytes build(const Bytes& payload, const Bytes& plants, const Bytes& assault, const Bytes& base, size_t limit) {
    Span in{payload.data(), payload.size()};
    unsigned h[16];
    for (unsigned& v : h) v = in.take(4).get<unsigned>(0);
    const auto [id, baseIndices, baseVertices, runs, indices, ownIndices, ownVertices, poses, fixes,
                headSize, placeSize, countSize, ownSize, stepSize, blob, spare] = h;
    check(id == magic && spare == 0);
    const Span old{base.data(), base.size()};
    check(old.get<unsigned>(blob) == baseIndices && old.get<unsigned>(size_t(blob) + 4) == baseVertices);
    check(base.size() == size_t(blob) + 8 + 4ull * baseIndices + 20ull * baseVertices);
    const Span oldIndices{base.data() + blob + 8, 4ull * baseIndices};
    Bytes out = delta(in.take(headSize), Span{base.data(), blob}, limit);
    const Span kinds = in.take(runs);
    Numbers place{in.take(placeSize)}, count{in.take(countSize)}, own{in.take(ownSize)};
    const Span xyz = in.take(6ull * ownVertices), rest = in.take(14ull * ownVertices);
    const Span posed = in.take(poses * poseSize);
    Numbers step{in.take(stepSize)};
    const Span fix = in.take(20ull * fixes);
    check(in.size == 0 && poses < (1u << 20));

    // The vertex pool: the first build, own geometry, trees. Then the corrections.
    trees::Prototype tree;
    if (poses) tree = trees::prototype(plants, assault);
    std::vector<Pose> stands(poses);
    std::vector<unsigned> foot(poses);
    size_t total = size_t(baseVertices) + ownVertices;
    for (unsigned k = 0; k < poses; ++k) {
        stands[k] = pose(posed, k);
        foot[k] = static_cast<unsigned>(total);
        total += stands[k].part ? trees::vertexCount - trees::trunk : trees::trunk;
    }
    check(total < 0x7fffffff && 20ull * total <= 1ull << 32);
    Bytes pool(total * 20);
    std::copy(base.end() - 20ull * baseVertices, base.end(), pool.begin());
    int16_t at[3] = {};
    for (unsigned k = 0; k < ownVertices; ++k) {
        unsigned char* p = &pool[20ull * (size_t(baseVertices) + k)];
        for (unsigned j = 0; j < 3; ++j) {
            at[j] = static_cast<int16_t>(at[j] + xyz.get<int16_t>(2 * (size_t(j) * ownVertices + k)));
            std::memcpy(p + 2 * j, &at[j], 2);
        }
        for (unsigned j = 0; j < 14; ++j) p[6 + j] = rest.at[size_t(j) * ownVertices + k];
    }
    for (unsigned k = 0; k < poses; ++k) grow(&pool[20ull * foot[k]], tree, stands[k]);
    uint64_t row = 0;
    for (unsigned k = 0; k < fixes; ++k) {
        row += step.next();
        check(row >= 1 && row <= total);
        unsigned char* p = &pool[20 * (row - 1)];
        for (unsigned j = 0; j < 20; ++j) p[j] = static_cast<unsigned char>(p[j] + fix.at[size_t(j) * fixes + k]);
    }

    std::vector<unsigned> list;
    list.reserve(indices);
    uint64_t made = 0, used = 0;
    int64_t last = 0;
    for (unsigned r = 0; r < runs; ++r) {
        const uint64_t spot = place.next(), n = 3 * count.next();
        check(n <= indices - list.size());
        if (kinds.at[r] == 0) {
            last += spot & 1 ? -int64_t((spot + 1) >> 1) : int64_t(spot >> 1);
            check(last >= 0 && uint64_t(last) + n <= baseIndices);
            const size_t start = list.size();
            list.resize(start + n);
            if (n) std::memcpy(&list[start], oldIndices.at + 4 * last, 4 * n);
            last += n;
        } else if (kinds.at[r] == 1) {
            used += n;
            for (uint64_t k = 0; k < n; ++k) {
                const uint64_t code = own.next(), v = code >> 1;
                if (code & 1) {
                    check(v < baseVertices);
                    list.push_back(static_cast<unsigned>(v));
                } else {
                    if (!v) check(++made <= ownVertices);
                    check(v <= made);
                    list.push_back(static_cast<unsigned>(baseVertices + made - (v ? v : 1)));
                }
            }
        } else {
            const uint64_t k = spot >> 12, first = 3 * (spot & 4095);
            check(kinds.at[r] == 2 && k < poses);
            const unsigned part = stands[k].part, from = part ? 3 * trees::trunkTriangles : 0;
            const unsigned size = part ? trees::indexCount - from : 3 * trees::trunkTriangles;
            check(first <= size && n <= size - first);
            for (uint64_t j = 0; j < n; ++j)
                list.push_back(foot[k] + tree.indices[from + first + j] - (part ? trees::trunk : 0));
        }
    }
    check(list.size() == indices && used == ownIndices && made == ownVertices &&
          !place.s.size && !count.s.size && !own.s.size && !step.s.size);

    for (unsigned v : list) check(v < total);
    const size_t head = out.size();
    const unsigned vertices = static_cast<unsigned>(total);
    check(head + 8 + 4ull * indices + pool.size() <= limit);
    out.resize(head + 8 + 4ull * indices);
    std::memcpy(&out[head], &indices, 4);
    std::memcpy(&out[head + 4], &vertices, 4);
    if (indices) std::memcpy(&out[head + 8], list.data(), 4ull * indices);
    out.insert(out.end(), pool.begin(), pool.end());
    return out;
}
} // namespace trmod::homebuild::town
