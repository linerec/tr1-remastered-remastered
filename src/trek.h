// One life's expeditions. The number on a page is the permanent row in regions.h.
#pragma once
#include "region_book.h"
#include <atomic>

namespace trmod::trek {
constexpr int BlockSize = 0x6800;
constexpr int TwoResults = 19; // local numbers 1 through 18, including the epilogue
enum State : uint8_t { None, Begun, Away, Finished, Home };
struct Door { int32_t x = 0, y = 0, z = 0; int16_t room = -1, yaw = 0; };
struct Page {
    uint64_t receipt = 0;
    uint32_t entry = 0;            // ordinal due in the book, persisted before its write
    Door door;
    regions::Level results[6] = {};
    uint8_t done[6] = {}, films[6] = {};
    uint8_t bag[0x40] = {};       // native start record. Common supplies are replaced from the live kit on leaving Home
    uint16_t things[10] = {};     // puzzles, keys and finds
    int16_t region = -1, level = 0;
    State state = None;
    uint8_t brought = 0, packed = 0;
};
struct Trip : Page {
    std::vector<uint8_t> block;
    bool begin(int row, int start, Door from);
    bool back(std::vector<uint8_t> snapshot);
    bool finish(regions::Level result);
    bool bring(uint64_t id);
    bool waiting() const { return state == Away || state == Begun; }
    int index() const { return level - regions::k_regions[region].first; }
};
struct Life {
    Trip trips[regions::kInTheBook];
    regions::Level last[TwoResults] = {};     // individual visits, including the second game's epilogue
    uint8_t done[TwoResults] = {};
    bool empty() const;
    bool finished(int level) const;
    bool seen(int row, int level) const;
    void remember(int level, regions::Level result);
    void legacy(uint32_t finished, uint32_t seen);
};
std::vector<uint8_t> write(const Life& life);
bool read(const uint8_t* p, size_t n, Life& life);
// A single publication for readers off the game thread. Only a chapter with a trip in this life
// overrides the native ledger. A return to a previously completed region keeps its history.
inline std::atomic<uint64_t> chapters{0};
inline void publish(const Life& life) {
    uint32_t known = 0, brought = 0;
    for (int i = 0; i < regions::kRegions; ++i) {
        const auto& t = life.trips[i];
        if (t.state == None) continue;
        const uint32_t bit = 1u << regions::k_regions[i].chapter;
        known |= bit;
        if (t.brought) brought |= bit;
    }
    chapters = (uint64_t(known) << 32) | brought;
}
inline uint32_t resolve(uint32_t native) {
    const uint64_t bits = chapters.load();
    return (native & ~uint32_t(bits >> 32)) | uint32_t(bits);
}
// She has been there from the house and is home again. What the player did in the games by themselves is fame, and never a step of a story:
// whoever knows Venice from then has the parlour, the boat and the strip before them all the same.
inline bool brought(int chapter) { return (uint32_t(chapters.load()) >> chapter) & 1u; }
// "wall_done", "venice_done": the row of regions.h, or -1.
inline int done_flag(const char* flag) {
    const size_t n = strlen(flag);
    if (n < 6 || strcmp(flag + n - 5, "_done")) return -1;
    char name[24];
    if (n - 5 >= sizeof name) return -1;
    memcpy(name, flag, n - 5);
    name[n - 5] = 0;
    return regions::find(name);
}
Life& current();                     // owned and replaced by stage_saves.cpp
}
