#include "home_decks.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace trmod {
namespace {
struct Level {
    std::wstring path;
    std::vector<uint8_t> raw;
    size_t mesh = 0, words = 0, pointer = 0, pointers = 0, tree = 0, branches = 0, frames = 0, model = 0, models = 0;
    bool tried = false, good = false;
    std::map<int, Deck> deck;
} level;

// Counted blocks one behind the other: nothing is believed beyond the end of the file.
struct Reader {
    const std::vector<uint8_t>& b;
    size_t p = 0;
    bool ok = true;
    template<class T> T get() {
        T v{};
        if (p + sizeof v > b.size()) ok = false; else { std::memcpy(&v, b.data() + p, sizeof v); p += sizeof v; }
        return v;
    }
    void skip(size_t n, size_t each) { if (n > b.size() / each || p + n * each > b.size()) ok = false; else p += n * each; }
    size_t block(size_t each) { const size_t n = get<uint32_t>(); skip(n, each); return n; }
};

bool open(const wchar_t* path) {
    Level& l = level;
    if (l.tried && l.path == path) return l.good;
    l = {};
    l.tried = true;
    l.path = path;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) return false;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n > 1024 && n < 1 << 28) l.raw.resize(size_t(n));
    const bool all = !l.raw.empty() && std::fread(l.raw.data(), 1, l.raw.size(), f) == l.raw.size();
    std::fclose(f);
    Reader r{l.raw};
    if (!all || r.get<uint32_t>() != 32) return false;
    r.block(65536);                                        // pictures
    r.get<uint32_t>();
    for (int rooms = r.get<uint16_t>(); rooms > 0 && r.ok; --rooms) {
        r.skip(1, 16);
        r.block(2);
        r.skip(r.get<uint16_t>(), 32);                     // portals
        const size_t nz = r.get<uint16_t>(), nx = r.get<uint16_t>();
        r.skip(nz * nx, 8);
        r.get<uint16_t>();
        r.skip(r.get<uint16_t>(), 18);                     // lamps, statics
        r.skip(r.get<uint16_t>(), 18);
        r.skip(1, 4);
    }
    r.block(2);                                            // floor
    l.words = r.get<uint32_t>(); l.mesh = r.p; r.skip(l.words, 2);
    l.pointers = r.get<uint32_t>(); l.pointer = r.p; r.skip(l.pointers, 4);
    r.block(32); r.block(6); r.block(8); r.block(2);       // animations, changes, ranges, commands
    l.branches = r.get<uint32_t>(); l.tree = r.p; r.skip(l.branches, 4);
    l.frames = r.p + 4; r.block(2);
    l.models = r.get<uint32_t>(); l.model = r.p; r.skip(l.models, 18);
    return l.good = r.ok;
}
template<class T> T at(size_t p) {
    T v{};
    if (p + sizeof v <= level.raw.size()) std::memcpy(&v, level.raw.data() + p, sizeof v);
    return v;
}
// Every face of a mesh, moved by o: rectangles and triangles, textured and plain.
template<class F> void faces(int number, const int* o, F&& f) {
    if (number < 0 || size_t(number) >= level.pointers) return;
    size_t p = level.mesh + at<uint32_t>(level.pointer + size_t(number) * 4);
    const size_t end = level.mesh + level.words * 2;
    p += 10;
    const int nv = at<int16_t>(p); p += 2;
    const size_t v = p;
    if (nv <= 0 || v + size_t(nv) * 6 > end) return;
    p += size_t(nv) * 6;
    const int nn = at<int16_t>(p); p += 2;
    p += nn > 0 ? size_t(nn) * 6 : size_t(-nn) * 2;
    const auto corner = [&](int i, float* c) { for (int k = 0; k < 3; ++k) c[k] = float(at<int16_t>(v + size_t(i) * 6 + size_t(k) * 2) + o[k]); c[0] = -c[0]; c[1] = -c[1]; };
    for (int kind = 0; kind < 4; ++kind) {
        const int corners = kind & 1 ? 3 : 4, n = at<int16_t>(p);
        p += 2;
        for (int i = 0; i < n && p + size_t(corners) * 2 + 2 <= end; ++i, p += size_t(corners) * 2 + 2) {
            float c[4][3];
            bool good = true;
            for (int k = 0; k < corners; ++k) { const int q = at<int16_t>(p + size_t(k) * 2); good &= q >= 0 && q < nv; if (good) corner(q, c[k]); }
            if (!good) continue;
            f(c[0], c[1], c[2]);
            if (corners == 4) f(c[0], c[2], c[3]);
        }
    }
}
}

void home_decks_forget() { level = {}; }

const Deck* home_deck(const wchar_t* phd, int object) {
    if (!open(phd)) return nullptr;
    const auto had = level.deck.find(object);
    if (had != level.deck.end()) return had->second.empty() ? nullptr : &had->second;
    Deck& d = level.deck[object];
    for (size_t i = 0; i < level.models; ++i) {
        const size_t m = level.model + i * 18;
        if (int(at<uint32_t>(m)) != object) continue;
        const int meshes = at<uint16_t>(m + 4), first = at<uint16_t>(m + 6);
        const size_t tree = level.tree + size_t(at<uint32_t>(m + 8)) * 4, frame = level.frames + at<uint32_t>(m + 12);
        // Doors shut and wheels straight, as it stands: the joints' places add up and nothing turns.
        std::vector<std::array<int, 3>> place, stack;
        std::array<int, 3> now = {at<int16_t>(frame + 12), at<int16_t>(frame + 14), at<int16_t>(frame + 16)};
        place.push_back(now);
        for (int k = 1; k < meshes; ++k) {
            const size_t b = tree + size_t(k - 1) * 16;
            const uint32_t how = at<uint32_t>(b);
            if (how & 1) { if (stack.empty()) return nullptr; now = stack.back(); stack.pop_back(); }
            if (how & 2) stack.push_back(now);
            for (int c = 0; c < 3; ++c) now[size_t(c)] += at<int32_t>(b + 4 + size_t(c) * 4);
            place.push_back(now);
        }
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        const auto each = [&](auto&& f) { for (int k = 0; k < meshes; ++k) faces(first + k, place[size_t(k)].data(), f); };
        each([&](const float* a, const float* b, const float* c) {
            for (const float* p : {a, b, c}) { x0 = (std::min)(x0, p[0]); x1 = (std::max)(x1, p[0]); z0 = (std::min)(z0, p[2]); z1 = (std::max)(z1, p[2]); }
        });
        if (x1 < x0 || !d.begin(x0, x1, z0, z1)) return nullptr;
        each([&](const float* a, const float* b, const float* c) { d.add(a, b, c); });
        d.done();
        return &d;
    }
    return nullptr;
}
}
