// The level with the country, told as what it takes from the first Home build. Twin of laras_home/home_weave.py, which
// writes the payload: numbers of vertices the first build or a tree of ASSAULT has, places in their index buffers,
// corrections, and TRR's own geometry. The result is the tested file, byte for byte.
#pragma once

#include "home_town.h"

namespace trmod::homebuild::weave {
using town::Bytes;
using town::Numbers;
using town::Pose;
using town::Span;
using town::check;
constexpr unsigned magic = 0x31564557;   // WEV1

inline int64_t signedNumber(Numbers& n) {
    const uint64_t v = n.next();
    return v & 1 ? -int64_t((v + 1) >> 1) : int64_t(v >> 1);
}

inline Bytes build(const Bytes& payload, const Bytes& plants, const Bytes& assault, const Bytes& base, size_t limit) {
    Span in{payload.data(), payload.size()};
    unsigned h[24];
    for (unsigned& v : h) v = in.take(4).get<unsigned>(0);
    const auto [id, baseIndices, baseVertices, blob, indices, vertices, starts, runs, ownVertices, fixes, parts, triRuns,
                poses, headSize, countSize, stepSize, fixSize, partSize, lengthSize, placeSize, codeSize, x0, x1, x2] = h;
    check(id == magic && !x0 && !x1 && !x2 && starts < 2);
    const Span old{base.data(), base.size()};
    check(old.get<unsigned>(blob) == baseIndices && old.get<unsigned>(size_t(blob) + 4) == baseVertices);
    check(base.size() == size_t(blob) + 8 + 4ull * baseIndices + 20ull * baseVertices);
    check(baseIndices % 3 == 0 && indices % 3 == 0 && ownVertices <= vertices && poses < (1u << 20));
    const unsigned char* oldIndices = base.data() + blob + 8;
    const unsigned char* oldRows = oldIndices + 4ull * baseIndices;
    Bytes out = town::delta(in.take(headSize), Span{base.data(), blob}, limit);
    Numbers count{in.take(countSize)}, step{in.take(stepSize)};
    const Span xyz = in.take(6ull * ownVertices), rest = in.take(14ull * ownVertices);
    Numbers fixStep{in.take(fixSize)};
    const Span fix = in.take(20ull * fixes);
    Numbers part{in.take(partSize)};
    const Span kinds = in.take(triRuns);
    Numbers length{in.take(lengthSize)}, place{in.take(placeSize)}, code{in.take(codeSize)};
    const Span posed = in.take(poses * town::poseSize);
    check(in.size == 0);
    const size_t head = out.size();
    check(limit >= head + 8 && 4ull * indices + 20ull * vertices == limit - head - 8);

    // The trees, grown behind the first build's vertices and triangles.
    trees::Prototype tree;
    if (poses) tree = trees::prototype(plants, assault);
    std::vector<Pose> stands(poses);
    std::vector<uint64_t> foot(poses + 1ull), first(poses + 1ull);
    foot[0] = baseVertices;
    first[0] = baseIndices / 3;
    for (unsigned k = 0; k < poses; ++k) {
        stands[k] = town::pose(posed, k);
        const bool crown = stands[k].part != 0;
        foot[k + 1] = foot[k] + (crown ? trees::vertexCount - trees::trunk : trees::trunk);
        first[k + 1] = first[k] + (crown ? trees::indexCount / 3 - trees::trunkTriangles : trees::trunkTriangles);
    }
    const uint64_t pool = foot[poses], triangles = first[poses];
    check(pool < 0x7fffffff);
    Bytes grown(20 * (pool - baseVertices));
    for (unsigned k = 0; k < poses; ++k) town::grow(&grown[20 * (foot[k] - baseVertices)], tree, stands[k]);

    out.resize(limit);
    std::memcpy(&out[head], &indices, 4);
    std::memcpy(&out[head + 4], &vertices, 4);
    unsigned char* const rows = out.data() + head + 8 + 4ull * indices;
    unsigned char* corner = out.data() + head + 8;

    // Vertices: runs of numbers and of own rows by turns.
    constexpr unsigned none = 0xffffffff;
    std::vector<unsigned> ref(vertices, none);
    int64_t number = -1;
    unsigned at = 0, made = 0;
    int16_t p[3] = {};
    for (unsigned r = 0; r < runs; ++r) {
        const uint64_t n = count.next();
        check(n <= vertices - at);
        const bool own = ((r + 1 - starts) & 1) != 0;
        check(!own || n <= ownVertices - made);
        for (uint64_t k = 0; k < n; ++k, ++at) {
            unsigned char* row = rows + 20ull * at;
            if (own) {
                for (unsigned j = 0; j < 3; ++j) {
                    p[j] = static_cast<int16_t>(p[j] + xyz.get<int16_t>(2 * (size_t(j) * ownVertices + made)));
                    std::memcpy(row + 2 * j, &p[j], 2);
                }
                for (unsigned j = 0; j < 14; ++j) row[6 + j] = rest.at[size_t(j) * ownVertices + made];
                ++made;
                continue;
            }
            number += 1 + signedNumber(step);
            check(number >= 0 && uint64_t(number) < pool);
            ref[at] = static_cast<unsigned>(number);
            std::memcpy(row, uint64_t(number) < baseVertices ? oldRows + 20 * number : &grown[20 * (number - baseVertices)], 20);
        }
    }
    check(at == vertices && made == ownVertices && !count.s.size && !step.s.size);
    uint64_t next = 0;
    for (unsigned k = 0; k < fixes; ++k) {
        next += fixStep.next();
        check(next >= 1 && next <= vertices);
        unsigned char* row = rows + 20 * (next - 1);
        for (unsigned j = 0; j < 20; ++j) row[j] = static_cast<unsigned char>(row[j] + fix.at[size_t(j) * fixes + k]);
    }
    check(!fixStep.s.size);

    // Triangles, part by part: within a part a number stands for one vertex.
    std::vector<unsigned> where(pool, none);
    unsigned run = 0, tree0 = 0;
    uint64_t row0 = 0, done = 0;
    int64_t last = 0;
    for (unsigned q = 0; q < parts; ++q) {
        const uint64_t size = part.next(), rowCount = part.next();
        check(size % 3 == 0 && size <= indices - done && rowCount <= vertices - row0);
        for (uint64_t v = row0; v < row0 + rowCount; ++v) if (ref[v] != none) where[ref[v]] = static_cast<unsigned>(v);
        int64_t high = int64_t(row0) - 1;
        const uint64_t end = done + size, rowEnd = row0 + rowCount;
        auto put = [&](uint64_t v) {
            check(v >= row0 && v < rowEnd);
            const unsigned w = static_cast<unsigned>(v);
            std::memcpy(corner, &w, 4);
            corner += 4;
        };
        while (done < end) {
            check(run < triRuns);
            const uint64_t n = length.next();
            check(n && 3 * n <= end - done);
            if (kinds.at[run] == 0) {
                last += signedNumber(place);
                check(last >= 0 && uint64_t(last) + n <= triangles);
                for (uint64_t t = uint64_t(last); t < last + n; ++t) {
                    if (t < first[0]) {
                        unsigned v[3];
                        std::memcpy(v, oldIndices + 12 * t, 12);
                        for (unsigned k : v) { check(k < baseVertices); put(where[k]); }
                        continue;
                    }
                    if (t < first[tree0] || t >= first[tree0 + 1])
                        tree0 = static_cast<unsigned>(std::upper_bound(first.begin(), first.end(), t) - first.begin()) - 1;
                    const unsigned crown = stands[tree0].part;
                    const size_t from = 3 * (size_t(t - first[tree0]) + (crown ? trees::trunkTriangles : 0));
                    for (unsigned j = 0; j < 3; ++j) put(where[foot[tree0] + tree.indices[from + j] - (crown ? trees::trunk : 0)]);
                }
                last += n;
            } else {
                check(kinds.at[run] == 1);
                for (uint64_t k = 0; k < 3 * n; ++k) {
                    const int64_t v = high + 1 - signedNumber(code);
                    check(v >= 0);
                    put(uint64_t(v));
                    high = std::max(high, v);
                }
            }
            done += 3 * n;
            ++run;
        }
        row0 = rowEnd;
    }
    check(done == indices && row0 == vertices && run == triRuns && !part.s.size && !length.s.size && !place.s.size && !code.s.size);
    return out;
}
} // namespace trmod::homebuild::weave
