// A data file is read whole. What went to the card with the opening is let go again: the sections named here are taken out of
// the file's bytes and out of its table; the others move up. Pointers into it have to be asked for anew.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>
namespace trmod {
// table: where the list of `count` sections (tag, stride, at, size: 24 bytes) stands in raw.
inline void shed(std::vector<uint8_t>& raw, size_t table, uint32_t count, std::initializer_list<const char*> tags) {
    struct Row { char tag[4]; uint32_t stride; uint64_t at, size; };
    static_assert(sizeof(Row) == 24, "the table of pack.py");
    const size_t head = table + sizeof(Row) * size_t(count);
    if (head > raw.size()) return;
    std::vector<Row> rows(count);
    memcpy(rows.data(), raw.data() + table, rows.size() * sizeof(Row));
    size_t room = (head + 63) & ~size_t(63);
    for (Row& r : rows) {
        if (r.at > raw.size() || r.size > raw.size() - r.at) return;
        for (const char* t : tags) if (!memcmp(r.tag, t, 4)) r.size = 0;
        room += (size_t(r.size) + 63) & ~size_t(63);
    }
    std::vector<uint8_t> kept(room);
    memcpy(kept.data(), raw.data(), head);
    size_t to = (head + 63) & ~size_t(63);
    for (Row& r : rows) {
        if (r.size) memcpy(kept.data() + to, raw.data() + r.at, size_t(r.size));
        r.at = to;
        to += (size_t(r.size) + 63) & ~size_t(63);
    }
    memcpy(kept.data() + table, rows.data(), rows.size() * sizeof(Row));
    raw.swap(kept);
}
}
