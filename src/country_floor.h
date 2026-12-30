// The country between Lara's gate and Kingsmere as one height field: DATA\GYM.LND, written with the level by
// laras_home/shire/build.py. The rooms' sectors carry the same ground in steps of 256; this file has its exact height,
// two samples a block, what lies there, and behind that what lives there (country_life.h). Without the file, or with one
// made for another GYM.PHD, everything here says no and the engine keeps to the sectors.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "home_footing.h" // JOY home

namespace trmod { namespace country {
constexpr int16_t OWN = -32768;                     // a house, a wall, a trunk: the block keeps its sector's floor
constexpr int STREET = 2560;                        // y of height 0
// What lies at a sample (build.py KIND).
enum Kind : uint8_t { Grass, Asphalt, Track, Path, Water, Sand, Rock, Wood, Hedge, Plough, Barley, Hay, House, Nothing = 255 };

struct Field {
    int32_t x0 = 0, z0 = 0, nx = 0, nz = 0, sub = 0;   // the first sample's block, samples, samples a block
    uint8_t rooms[32] = {};
    std::vector<int16_t> h;                            // units over STREET, x-major
    std::vector<uint8_t> kind;
    std::vector<uint8_t> diagonal;                    // JOY home: one bit per sample for unsubmerged ground quads
    Footing footing;
    struct Part { char tag[5]; std::vector<uint8_t> data; };
    std::vector<Part> more;                            // MESH, GAIT, BODY, PLCE, LINE, SEAS
    bool has(int room) const { return room >= 0 && room < 256 && (rooms[room >> 3] >> (room & 7) & 1) != 0; }
};

// Reads the file's bytes. phd: the length of the GYM.PHD beside it. Returns nullptr when the field is good, else why not.
inline const char* parse(const uint8_t* data, size_t size, uint32_t phd, Field& out) {
    struct Head { char tag[4]; int32_t x0, z0, nx, nz, sub; uint32_t phd; uint8_t rooms[32]; } head;
    static_assert(sizeof head == 60, "GYM.LND's head");
    out = {};
    if (!data || size < sizeof head) return "too short";
    memcpy(&head, data, sizeof head);
    if (memcmp(head.tag, "LND1", 4) != 0) return "not a height field";
    if (head.sub != 2 || head.nx < 2 || head.nz < 2 || head.nx > 4096 || head.nz > 4096) return "a size nobody expects";
    if (head.phd != phd) return "made for another GYM.PHD";
    const size_t n = size_t(head.nx) * size_t(head.nz);
    size_t at = sizeof head + 3 * n;
    if (size < at) return "cut short";
    while (at < size) {                                // parts of their own, each with its name and length
        Field::Part p = {};
        uint32_t bytes = 0;
        if (size - at < 8) break;
        memcpy(p.tag, data + at, 4);
        memcpy(&bytes, data + at + 4, 4);
        if (size - at - 8 < bytes) break;
        p.data.assign(data + at + 8, data + at + 8 + bytes);
        if (!std::strcmp(p.tag, "DIAG")) {
            if (bytes != (n+7)/8 || !out.diagonal.empty()) { out = {}; return "bad ground diagonals"; }
            out.diagonal = std::move(p.data);
        } else if (!std::strcmp(p.tag, "TURF")) {
            if (!out.footing.load(p.data.data(),bytes)) { out = {}; return "bad walking planes"; }
        } else out.more.push_back(std::move(p));
        at += 8 + size_t(bytes);
    }
    if (at != size) { out = {}; return "cut short"; }
    out.h.resize(n);
    memcpy(out.h.data(), data + sizeof head, 2 * n);
    out.kind.assign(data + sizeof head + 2 * n, data + sizeof head + 3 * n);
    out.x0 = head.x0; out.z0 = head.z0; out.nx = head.nx; out.nz = head.nz; out.sub = head.sub;
    memcpy(out.rooms, head.rooms, sizeof out.rooms);
    return nullptr;
}

void life_close();                                  // country_life.cpp: everything it holds of the level and the card

// The year's list, SEAS: from that day of the year on picture N looks like file N. By picture, then day (country_season.inl).
struct Season { uint16_t picture, day, file, spare; };
static_assert(sizeof(Season) == 8, "SEAS");
inline std::vector<Season> seasons(const Field& f) {
    for (const Field::Part& part : f.more) {
        uint32_t n = 0;
        if (strcmp(part.tag, "SEAS") != 0 || part.data.size() < 4) continue;
        memcpy(&n, part.data.data(), 4);
        if (part.data.size() != 4 + sizeof(Season) * size_t(n) || !n) return {};
        std::vector<Season> v(n);
        memcpy(v.data(), part.data.data() + 4, sizeof(Season) * n);
        return v;
    }
    return {};
}
// Which file a picture wears on a day of the year, 0 none.
inline int season_file(const std::vector<Season>& s, int picture, int day) {
    int file = 0, last = 0;
    for (const Season& q : s) if (q.picture == picture) { last = q.file; if (q.day <= day) file = q.file; }
    return file ? file : last;                         // before the first of them the year's last one still holds
}

// The ground's height over the street at a place in level units. False outside the field and where the block keeps its own floor.
inline bool height(const Field& f, float x, float z, float& up) {
    if (f.h.empty()) return false;
    const float u = (x / 1024.f - f.x0) * f.sub, v = (z / 1024.f - f.z0) * f.sub;
    if (!(u >= 0.f && v >= 0.f && u < float(f.nx - 1) && v < float(f.nz - 1))) return false;
    const int i = int(u), j = int(v);
    const float a = u - i, b = v - j;
    const int16_t* const p = &f.h[size_t(i) * f.nz + j];
    const int16_t h00 = p[0], h01 = p[1], h10 = p[f.nz], h11 = p[f.nz + 1];
    if (h00 == OWN || h01 == OWN || h10 == OWN || h11 == OWN) return false;
    // JOY home: build.py alternates the two cuts. Keep old fields and the road bed bilinear.
    const size_t k = size_t(i)*f.nz+j;
    if (!f.diagonal.empty() && (f.diagonal[k/8] & (1u << (k%8)))) {
        const float w = (i+j)&1 ? (a+b > 1 ? a+b-1 : 0) : (a < b ? a : b);
        up = h00+a*(h10-h00)+b*(h01-h00)+w*(h11+h00-h10-h01);
        return true;
    }
    up = (h00 * (1.f - a) + h10 * a) * (1.f - b) + (h01 * (1.f - a) + h11 * a) * b;
    return true;
}

// The same for the drawn horizon, whose posts stand a block apart: the lowest of the ground around one, so that it never
// comes through a bank, a brook's bed or the foot of a cliff.
inline bool ground(const Field& f, int block_x, int block_z, float& up) {
    const int i = (block_x - f.x0) * f.sub, j = (block_z - f.z0) * f.sub;
    if (f.h.empty() || i < 0 || j < 0 || i >= f.nx || j >= f.nz) return false;
    int low = 32767;
    for (int a = i - f.sub; a <= i + f.sub; a += f.sub)
        for (int b = j - f.sub; b <= j + f.sub; b += f.sub) {
            if (a < 0 || b < 0 || a >= f.nx || b >= f.nz) continue;
            const int16_t h = f.h[size_t(a) * f.nz + b];   // whole blocks: never a block's middle, so never OWN
            if (h != OWN && h < low) low = h;
        }
    up = float(low);
    return low != 32767;
}

// country_floor.cpp: the installed level's field (empty when there is none), and the engine's answer made exact.
const Field& field();
unsigned field_serial();                             // counts up with every level that is read
int floor_at(const void* sector, int x, int z, int sector_floor);
} }  // namespace trmod::country
