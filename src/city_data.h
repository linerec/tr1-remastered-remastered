// The city file (laras_home/city/pack.py writes it). Plain arrays, read whole and handed to the graphics card as they
// are. Positions are city units: x east, y up from the pavement, z north, 1024 to a block.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace trmod { namespace city {

struct Facade {                 // one front: a grid of cells
    float o[3], along[2], cell[2];
    uint16_t cols, rows;
    uint32_t grid;              // its first cell
    uint8_t mats[4];            // wall, trim, frame
    uint32_t wall, trim, paint, frame, seed, chunk;
};
struct Thing {
    float p[3];
    uint16_t yaw, scale;        // 65536 a turn; 4096 is 1
    uint16_t mesh, flags;
    uint32_t tint, seed;
    float reach;
};
struct Mesh {
    float c[3], r, scale;
    uint32_t base, first[3], count[3];
    float edge[3];              // where the finer mesh ends, where the coarser one does
    uint32_t flags;
};
struct Chunk {
    float c[3], r;
    uint32_t mesh, things[2], cells[2];
    float low, high;
    uint32_t pad;
};
struct Lamp { float x, y, z, reach, r, g, b, power; };
struct Vertex { int16_t p[3]; uint16_t mat; int8_t n[3]; uint8_t ao; uint16_t uv[2]; };
static_assert(sizeof(Facade) == 64 && sizeof(Thing) == 32 && sizeof(Mesh) == 64 && sizeof(Chunk) == 48 &&
              sizeof(Lamp) == 32 && sizeof(Vertex) == 16, "pack.py");

// For city::shape() on another thread (city_gl.h): where the corners lie on the disk, and the meshes of the props by number.
struct ShapeFile { std::wstring path; uint64_t length = 0, from[2] = {}; std::vector<Mesh> prop; };
struct File {
    std::vector<uint8_t> raw;
    struct Section { char tag[4]; uint32_t stride; uint64_t at, size; };
    uint32_t size = 0, chunk = 0, first_prop = 0, first_chunk = 0, middle = 0, count = 0;

    template<class T>
    const T* get(const char* tag, size_t& n) const {
        n = 0;
        for (uint32_t i = 0; i < count; ++i) {
            Section s;
            memcpy(&s, raw.data() + 32 + 24 * size_t(i), sizeof s);
            if (memcmp(s.tag, tag, 4) || s.stride % sizeof(T) || s.at > raw.size() || s.size > raw.size() - s.at) continue;
            n = size_t(s.size / sizeof(T));
            return reinterpret_cast<const T*>(raw.data() + s.at);
        }
        return nullptr;
    }
    bool load(const wchar_t* path, std::string& why) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, path, L"rb") || !f) { why = "no file"; return false; }
        _fseeki64(f, 0, SEEK_END);
        const long long n = _ftelli64(f);
        _fseeki64(f, 0, SEEK_SET);
        constexpr long long limit = 1ll << 31; // JOY net
        if (n <= 32 || n >= limit) {
            fclose(f);
            raw.clear();
            why = "size " + std::to_string(n) + " bytes, limit " + std::to_string(limit) + " bytes";
            return false;
        }
        raw.resize(size_t(n));
        const bool ok = fread(raw.data(), 1, raw.size(), f) == raw.size();
        fclose(f);
        if (!ok || memcmp(raw.data(), "TRCITY01", 8)) { why = "not a city"; raw.clear(); return false; }
        uint32_t h[6];
        memcpy(h, raw.data() + 8, sizeof h);
        count = h[0]; size = h[1]; chunk = h[2]; first_prop = h[3]; first_chunk = h[4]; middle = h[5];
        if (count > 120 || 32 + 24ull * count > raw.size() || !chunk || size % chunk) { why = "bad head"; raw.clear(); return false; }
        for (uint32_t i = 0; i < count; ++i) {      // (get() passes over a section that is not in the file: cut short, it is damaged all the same)
            Section s;
            memcpy(&s, raw.data() + 32 + 24 * size_t(i), sizeof s);
            if (s.at % 16 || s.at > raw.size() || s.size > raw.size() - s.at || !s.stride || s.size % s.stride) { why = "damaged"; raw.clear(); return false; }
        }
        return check(why);
    }
private:
    // The shaders index these arrays without looking: every number is checked here, once.
    bool check(std::string& why) {
        size_t nv, ni, nm, nf, ng, nc, nt, nk, no;
        const auto* v = get<Vertex>("VERT", nv);
        const auto* ix = get<uint32_t>("INDX", ni);
        const auto* m = get<Mesh>("MESH", nm);
        const auto* f = get<Facade>("FACD", nf);
        const auto* g = get<uint16_t>("GRID", ng);
        const auto* o = get<uint32_t>("CELL", no);
        const auto* t = get<Thing>("THNG", nt);
        const auto* c = get<Chunk>("CHNK", nc);
        get<uint8_t>("MATS", nk);
        const uint32_t side = size / chunk;
        bool ok = v && ix && m && f && g && o && t && c && no == ng && nc == size_t(side) * side &&
                  first_prop <= first_chunk && first_chunk + nc == nm;
        for (size_t i = 0; ok && i < nm; ++i)
            for (int k = 0; k < 3 && ok; ++k) {
                ok = m[i].first[k] <= ni && m[i].count[k] <= ni - m[i].first[k] && m[i].base <= nv;
                for (uint32_t j = 0; ok && j < m[i].count[k]; ++j) ok = ix[m[i].first[k] + j] < nv - m[i].base;
            }
        for (size_t i = 0; ok && i < nf; ++i) ok = f[i].grid <= ng && size_t(f[i].cols) * f[i].rows <= ng - f[i].grid && f[i].chunk < nc;
        for (size_t i = 0; ok && i < ng; ++i) ok = (g[i] == 0xFFFF || g[i] < first_prop) && o[i] < nf;
        for (size_t i = 0; ok && i < nt; ++i) ok = t[i].mesh >= first_prop && t[i].mesh < first_chunk;
        for (size_t i = 0; ok && i < nc; ++i)
            ok = c[i].mesh < nm && c[i].things[0] <= nt && c[i].things[1] <= nt - c[i].things[0] && c[i].cells[0] <= ng &&
                 c[i].cells[1] <= ng - c[i].cells[0];
        if (!ok) { why = "damaged"; raw.clear(); }
        return ok;
    }
};
} }
