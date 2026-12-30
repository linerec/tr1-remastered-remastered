// What is behind the doors of Kingsmere: rooms.trr, written by laras_home/city/rooms.py. Metres of a room: x along its
// front as seen from the street, y up from its floor, z out of the front; the street is at z > 0. The section ROOM of the
// city file says which house each room is in. No game, no renderer.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "city_rooms_pack.h"

namespace trmod { namespace rooms {
constexpr float kMetre = 434.f;
constexpr uint32_t kMostRooms = 96;     // rooms.py reads it here and refuses to write a file with more
enum Bits : uint16_t { PICTURE = 0x100, TILE = 0x200, SHINY = 0x400, DYED = 0x800, LIT = 0x4000, ALWAYS = 0x8000 };
enum What : uint32_t { FRONT, ROOM, GLASS, LEAF, PANE };
enum Role : uint32_t { Serve, Bar, Table, Bench, Queue, Browse, Work, Stand };
enum Kind : uint32_t { Pub, Cafe, Shop, Home, Church, Library, Works, Arcade };

struct Vertex { int16_t p[3]; uint16_t m; int8_t n[3]; uint8_t ao; uint8_t c[4]; uint16_t uv[2], lm[2]; };
struct Draw { int32_t room; uint32_t what; int32_t leaf; uint32_t first, count, base, deep, pad; };      // deep: its corners are in deep.trr
struct Model { char name[16]; uint32_t first, count, clear, nclear, base; float r; uint32_t near_, clear_base; };        // near_: 1 seen only from near by, 2 its corners are in deep.trr
struct Copy { float p[3], scale, q[4]; uint32_t tint, seed, model, room; };
struct Plan {
    char name[16];
    float lo[3], hi[3], eye[3];         // the air whose light was measured; where the round picture was taken
    uint32_t dims[3], air, light, copies[2], lamps[2], windows[2], seats[2], leaves[2], uses[2], nav, nx, nz;
    float w, d, h;
    uint32_t kind;
    float level[2];                     // how high the next floor lies, 0 none: its grid follows the first
    uint32_t deep;                      // 1: under the town; its corners, its pictures and its light are in deep.trr (deep_split.py)
};
struct Lamp { float p[3], r, c[3]; uint32_t name; };
struct Window { float o[3]; int32_t door; float u[3], clear, v[3], pad; };
struct Seat { float p[3], yaw, way[3], high; uint32_t role, act; int32_t table; uint32_t pad; };
struct Cup { float p[3], there; };        // beside every Seat: where that guest's glass stands
struct Leaf { char name[16]; float pivot[3], swing, axis[3]; uint32_t slide; };
struct Use { char name[16]; float p[3], reach; };
struct House {                          // ROOM in the city file
    char name[16];
    float o[3], along[2], w, d, h;      // the room's origin in city units; the way of its x
    uint32_t front, cell, cells;
    int32_t place;                      // in WPLC
    float door;
    uint32_t kind, cell2, cells2;       // and of the floor above
    int32_t thing;                      // of THNG: gives way to the room, or -1
};
static_assert(sizeof(Vertex) == 24 && sizeof(Draw) == 32 && sizeof(Model) == 48 && sizeof(Copy) == 48 && sizeof(Plan) == 160 && sizeof(Lamp) == 32 &&
                  sizeof(Window) == 48 && sizeof(Seat) == 48 && sizeof(Leaf) == 48 && sizeof(Use) == 32 && sizeof(House) == 84, "rooms.py");
constexpr float kCell = .2f;            // of the grid feet go by

struct File {
    std::vector<uint8_t> raw;           // unpacked: the header, the table, the sections
    uint32_t count = 0, side = 0, sheets = 0, tiles = 0, rooms = 0, cube = 0;
    template <class T> const T* get(const char* tag, size_t& n) const {
        n = 0;
        for (uint32_t i = 0; i < count; ++i) {
            struct { char tag[4]; uint32_t stride; uint64_t at, size; } s;
            memcpy(&s, raw.data() + 32 + 24 * size_t(i), sizeof s);
            if (memcmp(s.tag, tag, 4) || s.stride % sizeof(T) || s.at > raw.size() || s.size > raw.size() - s.at) continue;
            n = size_t(s.size / sizeof(T));
            return reinterpret_cast<const T*>(raw.data() + s.at);
        }
        return nullptr;
    }
    bool load(const wchar_t* path, std::string& why) {
        FILE* f = nullptr;
        raw.clear();
        if (_wfopen_s(&f, path, L"rb") || !f) { why = "no file"; return false; }
        _fseeki64(f, 0, SEEK_END);
        const long long n = _ftelli64(f);
        _fseeki64(f, 0, SEEK_SET);
        constexpr long long limit = 1ll << 29; // JOY net
        if (n <= 32 || n >= limit) {
            fclose(f);
            raw.clear();
            why = "size " + std::to_string(n) + " bytes, limit " + std::to_string(limit) + " bytes";
            return false;
        }
        raw.resize(size_t(n));
        const bool ok = fread(raw.data(), 1, raw.size(), f) == raw.size();
        fclose(f);
        const bool packed = ok && !memcmp(raw.data(), "TRROOMS2", 8);
        if (!packed && (!ok || memcmp(raw.data(), "TRROOMS1", 8))) { why = "not a file of rooms"; raw.clear(); return false; }
        if (packed && !unpack()) { why = "damaged"; raw.clear(); return false; }
        uint32_t h[6];
        memcpy(h, raw.data() + 8, sizeof h);
        count = h[0]; side = h[1]; sheets = h[2]; tiles = h[3]; rooms = h[4]; cube = h[5];
        const bool many = count <= 64 && rooms > kMostRooms;
        if (many) why = std::to_string(rooms) + " rooms, this version takes " + std::to_string(kMostRooms);
        if (many || count > 64 || 32 + 24ull * count > raw.size() || !check()) { if (!many) why = "damaged"; raw.clear(); return false; }
        return true;
    }
private:
    // On the disk: a row of 32 bytes a section: tag, stride, where, how long unpacked, how it is laid; there the sizes of its
    // blocks and the blocks. After this the same as if nobody had packed it: rows of 24 bytes.
    bool unpack() {
        struct Row { char tag[4]; uint32_t stride; uint64_t at, size; uint32_t how, blocks; };
        static_assert(sizeof(Row) == 32, "rooms.py");
        uint32_t n;
        memcpy(&n, raw.data() + 8, 4);
        if (n > 64 || 32 + 32ull * n > raw.size()) return false;
        std::vector<Row> row(n);
        if (n) memcpy(row.data(), raw.data() + 32, 32 * size_t(n));
        std::vector<std::vector<uint8_t>> part(n);
        std::vector<Packed> job;
        uint64_t all = 0;
        for (uint32_t i = 0; i < n; ++i) {
            const Row& r = row[i];
            all += r.size;
            if (all > 1ull << 29 || r.how > Steps || r.blocks != (r.size + kBlock - 1) / kBlock || r.at > raw.size() || 4ull * r.blocks > raw.size() - r.at) return false;
            part[i].resize(size_t(r.size));
            uint64_t from = r.at + 4ull * r.blocks;
            for (uint32_t k = 0; k < r.blocks; ++k) {
                uint32_t size;
                memcpy(&size, raw.data() + r.at + 4ull * k, 4);
                if (size > raw.size() - from) return false;
                job.push_back({raw.data() + from, size, part[i].data() + k * kBlock, (std::min)(kBlock, size_t(r.size) - k * kBlock)});
                from += size;
            }
        }
        if (!open_all(job)) return false;
        std::vector<uint8_t> flat(raw.begin(), raw.begin() + 32);
        size_t at = 32 + 24 * size_t(n);
        flat.resize(at);
        for (uint32_t i = 0; i < n; ++i) {
            put_back(part[i], row[i].stride, row[i].how);
            at = (at + 15) & ~size_t(15);
            const uint64_t where = at, size = part[i].size();
            memcpy(flat.data() + 32 + 24 * size_t(i), row[i].tag, 8);
            memcpy(flat.data() + 40 + 24 * size_t(i), &where, 8);
            memcpy(flat.data() + 48 + 24 * size_t(i), &size, 8);
            flat.resize(at + part[i].size());
            if (size) memcpy(flat.data() + at, part[i].data(), part[i].size());
            at += part[i].size();
            std::vector<uint8_t>().swap(part[i]);
        }
        raw.swap(flat);
        return true;
    }
    template <class T> static bool span(const uint32_t* s, size_t n) { return s[0] <= n && s[1] <= n - s[0]; }
    bool check() const {
        size_t nv, ni, nd, nm, nc, np, nl, nw, ns, nf, nu, ng, na;
        get<Vertex>("VERT", nv);
        const auto* ix = get<uint32_t>("INDX", ni);
        const auto* d = get<Draw>("DRAW", nd);
        const auto* m = get<Model>("MODL", nm);
        const auto* c = get<Copy>("COPY", nc);
        const auto* p = get<Plan>("PLAN", np);
        get<Lamp>("LAMP", nl); get<Window>("WIND", nw); get<Seat>("SEAT", ns); get<Leaf>("LEAF", nf); get<Use>("USES", nu); get<uint8_t>("NAVG", ng);
        get<float>("AIR0", na);
        if (!p && !d) return ix && nv;                       // deep.trr: the tables that speak of it are in rooms.trr
        size_t nb = 0;
        const auto* below = get<uint32_t>("DEEP", nb);       // its rooms, corners, triangles' corners
        const auto part = [&](uint32_t first, uint32_t n, uint32_t base, bool deep) {
            if (deep) return nb >= 3 && first <= below[2] && n <= below[2] - first && base <= below[1];
            if (first > ni || n > ni - first || base > nv) return false;
            for (uint32_t i = 0; i < n; ++i) if (ix[first + i] >= nv - base) return false;
            return true;
        };
        bool ok = ix && d && p && np == rooms;
        for (size_t i = 0; ok && i < nd; ++i) ok = part(d[i].first, d[i].count, d[i].base, d[i].deep != 0) && d[i].room >= 0 && uint32_t(d[i].room) < rooms && d[i].what <= PANE;
        for (size_t i = 0; ok && i < nm; ++i) ok = part(m[i].first, m[i].count, m[i].base, (m[i].near_ & 2) != 0) && part(m[i].clear, m[i].nclear, m[i].clear_base, (m[i].near_ & 2) != 0);
        for (size_t i = 0; ok && i < nc; ++i) ok = c[i].model < nm && c[i].room < rooms;
        for (size_t i = 0; ok && i < np; ++i) {
            const Plan& q = p[i];
            ok = span<Copy>(q.copies, nc) && span<Lamp>(q.lamps, nl) && span<Window>(q.windows, nw) && span<Seat>(q.seats, ns) && span<Leaf>(q.leaves, nf) &&
                 span<Use>(q.uses, nu) && uint64_t(q.nav) + uint64_t(q.nx) * q.nz * (q.level[0] > 0 ? 2 : 1) <= ng && q.dims[0] <= 24 && q.dims[1] <= 9 && q.dims[2] <= 32 &&
                 (uint64_t(q.air) + uint64_t(q.dims[0]) * q.dims[1] * q.dims[2]) * 12 <= na;
        }
        return ok;
    }
};
} }
