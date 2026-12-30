#include "trek_gate.h"
#include <utility>

namespace trmod::trek {
const wchar_t* offer(Access access, bool ko, bool paused) {
    switch (access) {
    case Missing: return ko ? L"\ub450 \ubc88\uc9f8 \uac8c\uc784\uc758 \ud30c\uc77c\uc774 \uc5c6\uc2b5\ub2c8\ub2e4." : L"Cannot leave. The second game's files are missing.";
    case Different: return ko ? L"\ub450 \ubc88\uc9f8 \uac8c\uc784\uc758 \ubc84\uc804\uc774 \ub2e4\ub985\ub2c8\ub2e4." : L"Cannot leave. This version of the second game is unsupported.";
    case Off: return ko ? L"\uc774 \ubaa8\ub4dc\uc5d0\uc11c\ub294 \ud0d0\ud5d8\uc744 \ub5a0\ub0a0 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4." : L"Expeditions are off in this mode.";
    case Locked: return ko ? L"\ud0d0\ud5d8\uc774 \uaebc\uc838 \uc788\uc2b5\ub2c8\ub2e4. \uccab \uac8c\uc784\uc744 \ub05d\ub0b4\uc57c \ud569\ub2c8\ub2e4." : L"Expeditions are off. Finish the first game to travel one way.";
    case Busy: return ko ? L"\uc9c0\uae08\uc740 \ub5a0\ub0a0 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4." : L"Another journey is under way.";
    case Standalone: return ko ? L"\ub9cc\ub9ac\uc7a5\uc131\uc73c\ub85c \ucd9c\ubc1c (\uc9d1\uc73c\ub85c \ub3cc\uc544\uc62c \uc218 \uc5c6\uc74c)" : L"Start the Great Wall. This route is one way.";
    default:
        if (paused) return ko ? L"\ub9cc\ub9ac\uc7a5\uc131 \uacc4\uc18d. \uc2dc\uc791 \uc9c0\uc810\uc5d0\uc11c \uc7a0\uc2dc \uadc0\ud658 \uac00\ub2a5" : L"Resume the Great Wall. Return home at the start of the ravine.";
        return ko ? L"\ub9cc\ub9ac\uc7a5\uc131\uc73c\ub85c. \ud611\uace1 \uccab \ucc29\uc9c0\uc810\uc5d0\uc11c \uc7a0\uc2dc \uadc0\ud658 \uac00\ub2a5" : L"Great Wall. Come home for a while where you land in the ravine.";
    }
}

namespace {
bool contains(int row, int level) {
    if (row < 0 || row >= regions::kRegions) return false;
    const auto& r = regions::k_regions[row];
    return r.game > 1 && level >= r.first && level <= r.last;
}
}
bool Trip::begin(int row, int start, Door from) {
    if (!contains(row, start) || state == Finished) return false;
    if (waiting()) {
        if (row != region || start != level) return false;
        if (door.room < 0) door = from; // a visit from a save before the door was recorded
        return true;
    }
    Page fresh;
    fresh.region = static_cast<int16_t>(row);
    fresh.level = static_cast<int16_t>(start);
    fresh.door = from;
    fresh.state = Begun;
    if (row == region) {
        fresh.brought = brought;
        memcpy(fresh.films, films, sizeof films);
    }
    static_cast<Page&>(*this) = fresh;
    block.clear();
    return true;
}
bool Trip::back(std::vector<uint8_t> snapshot) {
    if (!waiting() || snapshot.size() != BlockSize) return false;
    block = std::move(snapshot);
    state = Away;
    return true;
}
bool Trip::finish(regions::Level result) {
    if (!waiting()) return false;
    results[index()] = result;
    done[index()] = films[index()] = 1;
    block.clear();
    if (level < regions::k_regions[region].last) {
        ++level;
        state = Begun;
    } else state = Finished;
    return true;
}
bool Trip::bring(uint64_t id) {
    if (state != Finished || !id) return false;
    for (int i = 0; i < regions::levels_of(region); ++i) if (!done[i]) return false;
    receipt = id;
    brought = 1;
    state = Home;
    return true;
}
bool Life::empty() const {
    for (const auto& t : trips) if (t.state != None) return false;
    for (auto d : done) if (d) return false;
    return true;
}
bool Life::finished(int level) const { return level >= 1 && level < TwoResults && done[level]; }
bool Life::seen(int row, int level) const {
    return contains(row, level) && trips[row].films[level - regions::k_regions[row].first];
}
void Life::remember(int level, regions::Level result) {
    if (level < 1 || level >= TwoResults) return;
    last[level] = result;
    done[level] = 1;
}
void Life::legacy(uint32_t finishedBits, uint32_t seenBits) {
    for (int i = 1; i <= 8; ++i) if ((finishedBits >> (23 + i)) & 1) remember(i, {});
    const int row = regions::find("wall");
    if (row >= 0 && (done[1] || (seenBits & (1u << 30)))) {
        Trip& t = trips[row];
        t.begin(row, 1, {});
        t.films[0] = 1;
        if (done[1]) { t.finish({}); t.state = Home; t.brought = 1; }
    }
}

// Versioned inside the checked stage file. No pointers or vectors on disk.
std::vector<uint8_t> write(const Life& life) {
    std::vector<uint8_t> bytes;
    auto put = [&](const void* data, size_t n) {
        const auto* p = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), p, p + n);
    };
    const uint32_t version = 1;
    put(&version, sizeof version);
    put(life.last, sizeof life.last);
    put(life.done, sizeof life.done);
    for (const Trip& t : life.trips) {
        put(static_cast<const Page*>(&t), sizeof(Page));
        if (t.state == Away) put(t.block.data(), t.block.size());
    }
    return bytes;
}
bool read(const uint8_t* p, size_t n, Life& life) {
    Life next;
    auto get = [&](void* data, size_t size) {
        if (n < size) return false;
        memcpy(data, p, size);
        p += size;
        n -= size;
        return true;
    };
    uint32_t version;
    if (!get(&version, 4) || version != 1 || !get(next.last, sizeof next.last) || !get(next.done, sizeof next.done)) return false;
    for (int row = 0; row < regions::kInTheBook; ++row) {
        Trip& t = next.trips[row];
        if (!get(static_cast<Page*>(&t), sizeof(Page)) || t.state > Home || t.brought > 1 || t.packed > 1) return false;
        if (t.state == None) { if (t.region != -1) return false; continue; }
        if (t.region != row || !contains(row, t.level)) return false;
        if ((t.state == Home || t.state == Finished) && t.level != regions::k_regions[row].last) return false;
        if (t.state == Away) {
            t.block.resize(BlockSize);
            if (!get(t.block.data(), BlockSize)) return false;
        }
    }
    if (n) return false;
    life = std::move(next);
    return true;
}
}
