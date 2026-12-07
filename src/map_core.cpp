// The explored-area map: data, sight rays, file format, drawing. See map_core.h.
#define NOMINMAX   // (windows.h, through game_tr1.h, would turn std::min / std::max into macros)
#include "map_core.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "game_tr1.h"

namespace trmap {

namespace {

constexpr double kPi = 3.14159265358979323846;

template <class T> T rd(const uint8_t* p, size_t off) {
    T v;
    memcpy(&v, p + off, sizeof(T));
    return v;
}
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// The sector of room R at world (x, z), clamped into the grid the way GetFloor clamps it: the edge rows (walls and
// openings) only from their inner side.
int engine_index(const Room& R, int x, int z) {
    int zi = (z - R.z) >> 10, xi = (x - R.x) >> 10;
    const int inner_hi = R.nx - 2 >= 1 ? R.nx - 2 : 1;
    if (zi <= 0) {
        zi = 0;
        xi = clampi(xi, 1, inner_hi);
    } else if (zi >= R.nz - 1) {
        zi = R.nz - 1;
        xi = clampi(xi, 1, inner_hi);
    } else {
        xi = clampi(xi, 0, R.nx - 1);
    }
    return clampi(zi, 0, R.nz - 1) + clampi(xi, 0, R.nx - 1) * R.nz;
}

// The sector of room R at world (x, z), just kept inside the grid (going up or down through a floor or ceiling).
int plain_index(const Room& R, int x, int z) {
    return clampi((z - R.z) >> 10, 0, R.nz - 1) + clampi((x - R.x) >> 10, 0, R.nx - 1) * R.nz;
}

}  // namespace

bool read_rooms(const uint8_t* rooms, int count, const uint16_t* fd, Level* out) {
    if (!rooms || !fd || count <= 0 || count > tr1::MAX_ROOMS_SANITY) return false;
    std::vector<Room> next(static_cast<size_t>(count));
    std::vector<uint8_t> twin(static_cast<size_t>(count), 0);
    for (int i = 0; i < count; ++i) {
        const int16_t f = rd<int16_t>(rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE, tr1::ROOM_FLIPPED);
        if (f >= 0 && f < count) twin[f] = 1;
    }
    for (int i = 0; i < count; ++i) {
        const uint8_t* r = rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE;
        Room& R = next[i];
        R.x = rd<int32_t>(r, tr1::ROOM_X);
        R.z = rd<int32_t>(r, tr1::ROOM_Z);
        R.nz = rd<int16_t>(r, tr1::ROOM_NZ);
        R.nx = rd<int16_t>(r, tr1::ROOM_NX);
        if (R.nx < 1 || R.nz < 1 || R.nx > 256 || R.nz > 256) return false;
        R.water = (rd<uint16_t>(r, tr1::ROOM_FLAGS) & 1) != 0;
        R.twin = twin[i] != 0;
        const uint8_t* sec = rd<const uint8_t*>(r, tr1::ROOM_SECTORS);
        if (!sec) return false;
        const int n = R.sectors();
        R.floor.resize(n);
        R.ceil.resize(n);
        R.tilt_x.assign(n, 0);
        R.tilt_z.assign(n, 0);
        R.pit.resize(n);
        R.sky.resize(n);
        R.door.assign(n, -1);
        for (int k = 0; k < n; ++k) {
            const uint8_t* s = sec + static_cast<size_t>(k) * tr1::SECTOR_STRIDE;
            R.floor[k] = rd<int8_t>(s, tr1::SECTOR_FLOOR);
            R.ceil[k] = rd<int8_t>(s, tr1::SECTOR_CEILING);
            R.pit[k] = rd<uint8_t>(s, tr1::SECTOR_PIT);
            R.sky[k] = rd<uint8_t>(s, tr1::SECTOR_SKY);
            const uint16_t fdi = rd<uint16_t>(s, tr1::SECTOR_FD_INDEX);
            if (!fdi) continue;
            // The slope, as GetHeight finds it (it steps over openings and roof slopes).
            const uint16_t* q = fd + fdi;
            for (int guard = 0; guard < 8; ++guard) {
                const uint16_t e = q[0];
                const int type = e & 0xFF;
                if (type == 2) {
                    R.tilt_x[k] = static_cast<int8_t>(q[1] & 0xFF);
                    R.tilt_z[k] = static_cast<int8_t>(q[1] >> 8);
                }
                if ((type != 1 && type != 2 && type != 3) || (e & 0x8000)) break;
                q += 2;
            }
            // The opening, as GetFloor finds it: [floor slope] [roof slope] then the door entry.
            uint16_t t = fd[fdi];
            const uint16_t* p = fd + fdi + 1;
            if (t == 2) { t = p[1]; p += 2; }
            if (t == 3) { t = p[1]; p += 2; }
            if ((t & 0xFF) == 1 && p[0] != 0xFF && p[0] < count) R.door[k] = static_cast<int16_t>(p[0]);
        }
        const bool keep = static_cast<size_t>(i) < out->rooms.size() && out->rooms[i].nx == R.nx &&
                          out->rooms[i].nz == R.nz && out->rooms[i].seen.size() == static_cast<size_t>(n);
        if (keep) R.seen = out->rooms[i].seen;
        else R.seen.assign(n, 0);
    }
    out->rooms.swap(next);
    return true;
}

uint32_t level_hash(const Level& L) {
    uint32_t sum = 0;
    for (const Room& R : L.rooms) {
        uint32_t h = 2166136261u;
        for (int v : {R.x, R.z, R.nx, R.nz}) {
            for (int b = 0; b < 4; ++b) {
                h ^= static_cast<uint32_t>(v >> (8 * b)) & 0xFF;
                h *= 16777619u;
            }
        }
        sum += h;   // a sum: the same whichever index a flip-map pair's halves sit at
    }
    uint32_t h = sum ^ (static_cast<uint32_t>(L.rooms.size()) * 2654435761u);
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

uint32_t geometry_sig(const Level& L) {
    uint32_t h = 2166136261u;
    auto mix = [&](const void* p, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= 16777619u;
        }
    };
    for (const Room& R : L.rooms) {
        mix(R.floor.data(), R.floor.size());
        mix(R.ceil.data(), R.ceil.size());
        mix(R.pit.data(), R.pit.size());
        mix(R.sky.data(), R.sky.size());
        mix(R.door.data(), R.door.size() * sizeof(int16_t));
    }
    return h;
}

int floor_y(const Room& r, int idx, int fx, int fz) {
    int h = r.floor[idx] * kClick;
    const int tx = r.tilt_x[idx], tz = r.tilt_z[idx];
    fx &= 1023;
    fz &= 1023;
    // As GetHeight: each slope adds from 0 at its high edge.
    h += tz < 0 ? -((fz * tz) >> 2) : (((1023 - fz) * tz) >> 2);
    h += tx < 0 ? -((fx * tx) >> 2) : (((1023 - fx) * tx) >> 2);
    return h;
}

bool locate(const Level& L, int x, int y, int z, int* room, int* idx) {
    const int n = static_cast<int>(L.rooms.size());
    int r = *room;
    if (r < 0 || r >= n) return false;
    int k = 0;
    for (int hops = 0;; ++hops) {
        const Room& R = L.rooms[r];
        if (R.sectors() <= 0) return false;
        k = engine_index(R, x, z);
        const int d = R.door[k];
        if (d < 0 || d >= n || hops >= 64) break;
        r = d;
    }
    const Room* R = &L.rooms[r];
    if (y < R->floor[k] * kClick) {
        for (int g = 0; g < 64 && y < R->ceil[k] * kClick && R->sky[k] != kNoRoom && R->sky[k] < n; ++g) {
            r = R->sky[k];
            R = &L.rooms[r];
            k = plain_index(*R, x, z);
        }
    } else {
        for (int g = 0; g < 64 && R->pit[k] != kNoRoom && R->pit[k] < n; ++g) {
            r = R->pit[k];
            R = &L.rooms[r];
            k = plain_index(*R, x, z);
            if (y < R->floor[k] * kClick) break;
        }
    }
    *room = r;
    *idx = k;
    return true;
}

int reveal(Level& L, int x, int y, int z, int room, int radius, std::vector<int>* marked) {
    if (room < 0 || room >= static_cast<int>(L.rooms.size())) return 0;
    const int probe = y - kClick;   // just above her feet: the game's own floor lookups go from her body too
    int r0 = room, k0 = 0;
    if (!locate(L, x, probe, z, &r0, &k0)) return 0;
    // Her eyes (about 700 above her feet), but never above the ceiling over her: swimming through a low tunnel her
    // feet are mid-water and the tunnel ceiling is below where her eyes would be standing.
    int eye = y - 700;
    const int over = L.rooms[r0].ceil[k0] * kClick + 128;
    if (L.rooms[r0].floor[k0] != kWall && eye < over) eye = over < y ? over : y;
    int added = 0;
    for (int a = 0; a < 36; ++a) {
        const double th = a * (2.0 * kPi / 36.0);
        const double sx = std::sin(th), sz = std::cos(th);
        int r = room;
        for (int d = 0; d <= radius; d += kClick) {
            const int px = x + static_cast<int>(std::lround(sx * d));
            const int pz = z + static_cast<int>(std::lround(sz * d));
            int rr = r, k = 0;
            if (!locate(L, px, probe, pz, &rr, &k)) break;
            Room& R = L.rooms[rr];
            if (R.floor[k] == kWall) break;
            r = rr;
            if (!R.seen[k]) {
                R.seen[k] = 1;
                ++added;
                if (marked) marked->push_back(rr * 65536 + k);
            }
            if (floor_y(R, k, px - R.x, pz - R.z) < eye) break;   // a floor above her eyes: its edge, not past it
            if (R.ceil[k] * kClick > eye) break;                  // a ceiling below her eyes
        }
    }
    return added;
}

void clear_seen(Level& L) {
    for (Room& R : L.rooms) std::fill(R.seen.begin(), R.seen.end(), static_cast<uint8_t>(0));
}

int count_seen(const Level& L) {
    int n = 0;
    for (const Room& R : L.rooms)
        for (uint8_t s : R.seen) n += s ? 1 : 0;
    return n;
}

// File: "TRRM", version 1, level number, level hash, room count (each uint32), then for every room uint16 nx, uint16
// nz and its seen bits (index k at byte k / 8, bit k % 8).
namespace {
constexpr uint32_t kMagic = 0x4D525254;   // "TRRM"
constexpr uint32_t kVersion = 1;
void put32(std::vector<uint8_t>& v, uint32_t x) {
    for (int b = 0; b < 4; ++b) v.push_back(static_cast<uint8_t>(x >> (8 * b)));
}
}  // namespace

std::vector<uint8_t> save_seen(const Level& L) {
    std::vector<uint8_t> v;
    put32(v, kMagic);
    put32(v, kVersion);
    put32(v, static_cast<uint32_t>(L.number));
    put32(v, L.hash);
    put32(v, static_cast<uint32_t>(L.rooms.size()));
    for (const Room& R : L.rooms) {
        v.push_back(static_cast<uint8_t>(R.nx));
        v.push_back(static_cast<uint8_t>(R.nx >> 8));
        v.push_back(static_cast<uint8_t>(R.nz));
        v.push_back(static_cast<uint8_t>(R.nz >> 8));
        const size_t base = v.size();
        v.resize(base + (static_cast<size_t>(R.sectors()) + 7) / 8, 0);
        for (int k = 0; k < R.sectors(); ++k)
            if (R.seen[k]) v[base + k / 8] |= static_cast<uint8_t>(1u << (k % 8));
    }
    return v;
}

bool load_seen(Level& L, const uint8_t* data, size_t n) {
    auto get32 = [&](size_t off) {
        uint32_t x = 0;
        for (int b = 0; b < 4; ++b) x |= static_cast<uint32_t>(data[off + b]) << (8 * b);
        return x;
    };
    if (!data || n < 20 || get32(0) != kMagic || get32(4) != kVersion) return false;
    if (get32(8) != static_cast<uint32_t>(L.number) || get32(12) != L.hash || get32(16) != L.rooms.size()) return false;
    size_t off = 20;
    for (Room& R : L.rooms) {
        if (off + 4 > n) return false;
        const int nx = data[off] | (data[off + 1] << 8), nz = data[off + 2] | (data[off + 3] << 8);
        off += 4;
        const size_t bytes = (static_cast<size_t>(nx) * nz + 7) / 8;
        if (off + bytes > n) return false;
        if (nx == R.nx && nz == R.nz)
            for (int k = 0; k < R.sectors(); ++k) R.seen[k] = (data[off + k / 8] >> (k % 8)) & 1;
        off += bytes;
    }
    return true;
}

// ---- drawing ----

namespace {

struct Rgb { float r, g, b; };

uint32_t premul(float r, float g, float b, float a) {
    a = clampf(a, 0.f, 1.f);
    auto c = [&](float v) { return static_cast<uint32_t>(clampf(v, 0.f, 1.f) * a * 255.f + 0.5f); };
    return c(b) | (c(g) << 8) | (c(r) << 16) | (static_cast<uint32_t>(a * 255.f + 0.5f) << 24);
}

// Premultiplied src over dst.
inline void over(uint32_t& d, uint32_t s) {
    const uint32_t a = s >> 24;
    if (a == 0) return;
    if (a == 255) { d = s; return; }
    const uint32_t ia = 255 - a;
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        const uint32_t dc = (d >> sh) & 0xFF, sc = (s >> sh) & 0xFF;
        uint32_t v = sc + (dc * ia + 127) / 255;
        if (v > 255) v = 255;
        out |= v << sh;
    }
    d = out;
}

void fill_rect(uint32_t* pix, int w, int h, int x0, int y0, int x1, int y1, uint32_t c) {
    x0 = clampi(x0, 0, w);
    x1 = clampi(x1, 0, w);
    y0 = clampi(y0, 0, h);
    y1 = clampi(y1, 0, h);
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = pix + static_cast<size_t>(y) * w;
        for (int x = x0; x < x1; ++x) over(row[x], c);
    }
}

// How much of a sector `dist` units above or below her feet shows: her own level fully, other levels faded.
float layer_alpha(int dist) {
    if (dist <= 1280) return 1.f;
    return clampf(1.f - (dist - 1280) / 4096.f * 0.75f, 0.25f, 1.f);
}

// Brightness of a floor `up` units above her feet (negative: below): higher floors lighter, as seen from above.
float shade(int up) { return 1.f + clampf(up / 3072.f, -0.42f, 0.28f); }

const Rgb kSand = {0.78f, 0.69f, 0.52f};
const Rgb kWater = {0.33f, 0.56f, 0.70f};
const Rgb kHole = {0.12f, 0.11f, 0.10f};
const Rgb kWallCol = {0.98f, 0.93f, 0.80f};

// Point in the (possibly concave) polygon p[0..n-1], by crossings.
bool inside(const double (*p)[2], int n, double x, double y) {
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if ((p[i][1] > y) != (p[j][1] > y) &&
            x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0])
            in = !in;
    }
    return in;
}

void poly(uint32_t* pix, int w, int h, const double (*p)[2], int n, float r, float g, float b, float a) {
    double x0 = p[0][0], x1 = x0, y0 = p[0][1], y1 = y0;
    for (int i = 1; i < n; ++i) {
        x0 = std::min(x0, p[i][0]); x1 = std::max(x1, p[i][0]);
        y0 = std::min(y0, p[i][1]); y1 = std::max(y1, p[i][1]);
    }
    for (int y = std::max(0, static_cast<int>(y0) - 1); y <= std::min(h - 1, static_cast<int>(y1) + 1); ++y)
        for (int x = std::max(0, static_cast<int>(x0) - 1); x <= std::min(w - 1, static_cast<int>(x1) + 1); ++x) {
            int hit = 0;
            for (int sy = 0; sy < 4; ++sy)
                for (int sx = 0; sx < 4; ++sx) hit += inside(p, n, x + (sx + 0.5) / 4.0, y + (sy + 0.5) / 4.0);
            if (hit) over(pix[static_cast<size_t>(y) * w + x], premul(r, g, b, a * hit / 16.f));
        }
}

void glow(uint32_t* pix, int w, int h, double cx, double cy, double rad, float r, float g, float b, float a) {
    for (int y = std::max(0, static_cast<int>(cy - rad)); y <= std::min(h - 1, static_cast<int>(cy + rad)); ++y)
        for (int x = std::max(0, static_cast<int>(cx - rad)); x <= std::min(w - 1, static_cast<int>(cx + rad)); ++x) {
            const double d = std::hypot(x + 0.5 - cx, y + 0.5 - cy) / rad;
            if (d >= 1.0) continue;
            over(pix[static_cast<size_t>(y) * w + x], premul(r, g, b, static_cast<float>(a * (1.0 - d) * (1.0 - d))));
        }
}

}  // namespace

void arrow(uint32_t* pix, int w, int h, double cx, double cy, double yaw, double size, float r, float g, float b) {
    const double dx = std::sin(yaw), dy = -std::cos(yaw);   // forward, on screen
    const double px = -dy, py = dx;                          // to its right
    auto shape = [&](double s, double (*out)[2]) {
        const double pts[4][2] = {{0.60, 0.0}, {-0.42, 0.42}, {-0.16, 0.0}, {-0.42, -0.42}};
        for (int i = 0; i < 4; ++i) {
            out[i][0] = cx + (dx * pts[i][0] + px * pts[i][1]) * s;
            out[i][1] = cy + (dy * pts[i][0] + py * pts[i][1]) * s;
        }
    };
    double outline[4][2], body[4][2];
    shape(size * 1.28, outline);
    shape(size, body);
    poly(pix, w, h, outline, 4, 0.06f, 0.05f, 0.04f, 0.85f);
    poly(pix, w, h, body, 4, r, g, b, 1.f);
}

void paint(const Level& L, const View& v, uint32_t* pix) {
    const int w = v.w, h = v.h;
    if (w <= 0 || h <= 0) return;
    const uint32_t bg = premul(0.030f, 0.035f, 0.050f, v.bg_alpha);
    for (size_t i = 0, n = static_cast<size_t>(w) * h; i < n; ++i) pix[i] = bg;

    // Every explored floor, the farthest from her height first, so her own level ends up on top.
    struct Cell { int dist; int room; int idx; int fy; };
    std::vector<Cell> cells;
    const int ref = v.lara ? v.lara_y : 0;
    for (int r = 0; r < static_cast<int>(L.rooms.size()); ++r) {
        const Room& R = L.rooms[r];
        if (R.twin) continue;
        for (int k = 0; k < R.sectors(); ++k) {
            if (!R.seen[k] || R.floor[k] == kWall || R.door[k] >= 0) continue;
            const int fy = floor_y(R, k, 512, 512);
            cells.push_back({std::abs(fy - ref), r, k, fy});
        }
    }
    std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) {
        if (a.dist != b.dist) return a.dist > b.dist;
        return a.room != b.room ? a.room < b.room : a.idx < b.idx;
    });

    const double S = kSector * v.ppu;   // pixels a sector
    const int tw = std::max(2, static_cast<int>(std::lround(S * 0.10)));   // wall line
    const int tl = std::max(1, static_cast<int>(std::lround(S * 0.05)));   // ledge line
    const bool grid = S >= 12.0;
    for (const Cell& c : cells) {
        const Room& R = L.rooms[c.room];
        const int xi = c.idx / R.nz, zi = c.idx % R.nz;
        const double wx = R.x + static_cast<double>(xi) * kSector, wz = R.z + static_cast<double>(zi) * kSector;
        const double sx0 = (wx - v.cx) * v.ppu + w * 0.5, sy1 = h * 0.5 - (wz - v.cz) * v.ppu;
        const int X0 = static_cast<int>(std::floor(sx0 + 0.5)), X1 = static_cast<int>(std::floor(sx0 + S + 0.5));
        const int Y0 = static_cast<int>(std::floor(sy1 - S + 0.5)), Y1 = static_cast<int>(std::floor(sy1 + 0.5));
        if (X1 <= 0 || X0 >= w || Y1 <= 0 || Y0 >= h || X1 <= X0 || Y1 <= Y0) continue;
        const float la = layer_alpha(c.dist);
        const bool hole = R.pit[c.idx] != kNoRoom;
        const Rgb base = hole ? kHole : (R.water ? kWater : kSand);
        const float fa = la * (hole ? 0.55f : 0.96f);
        const bool sloped = (R.tilt_x[c.idx] || R.tilt_z[c.idx]) && S >= 6.0 && !hole;
        const int ys = std::max(0, Y0), ye = std::min(h, Y1), xs = std::max(0, X0), xe = std::min(w, X1);
        if (!sloped) {
            const float k = hole ? 1.f : shade(ref - c.fy);
            const uint32_t col = premul(base.r * k, base.g * k, base.b * k, fa);
            const uint32_t line = premul(base.r * k * 0.82f, base.g * k * 0.82f, base.b * k * 0.82f, fa);
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pix + static_cast<size_t>(y) * w;
                for (int x = xs; x < xe; ++x) over(row[x], grid && (x == X0 || y == Y0) ? line : col);
            }
        } else {
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pix + static_cast<size_t>(y) * w;
                const int fz = clampi(static_cast<int>((sy1 - (y + 0.5)) / S * kSector), 0, 1023);
                for (int x = xs; x < xe; ++x) {
                    const int fx = clampi(static_cast<int>((x + 0.5 - sx0) / S * kSector), 0, 1023);
                    float k = shade(ref - floor_y(R, c.idx, fx, fz));
                    if (grid && (x == X0 || y == Y0)) k *= 0.82f;
                    over(row[x], premul(base.r * k, base.g * k, base.b * k, fa));
                }
            }
        }
        // Edges: a wall (no opening through it) gets a bright line, a drop of two clicks or more a dark one on the
        // higher side.
        const uint32_t wall = premul(kWallCol.r, kWallCol.g, kWallCol.b, 0.95f * la);
        const uint32_t ledge = premul(0.08f, 0.07f, 0.05f, 0.55f * la);
        struct Side { int dx, dz; };
        const Side sides[4] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};   // west, east, north (up), south (down)
        for (int s = 0; s < 4; ++s) {
            const int nxi = xi + sides[s].dx, nzi = zi + sides[s].dz;
            int kind = 0;   // 0 nothing, 1 wall, 2 ledge
            int t = tw;
            if (nxi < 0 || nxi >= R.nx || nzi < 0 || nzi >= R.nz) {
                kind = 1;
            } else {
                const int nb = nzi + nxi * R.nz;
                if (R.door[nb] >= 0) kind = 0;
                else if (R.floor[nb] == kWall) kind = 1;
                else if (!hole && R.pit[nb] == kNoRoom && (R.floor[nb] - R.floor[c.idx]) * kClick >= 2 * kClick) {
                    kind = 2;
                    t = tl;
                }
            }
            if (!kind) continue;
            const uint32_t col = kind == 1 ? wall : ledge;
            if (s == 0) fill_rect(pix, w, h, X0, Y0, X0 + t, Y1, col);
            else if (s == 1) fill_rect(pix, w, h, X1 - t, Y0, X1, Y1, col);
            else if (s == 2) fill_rect(pix, w, h, X0, Y0, X1, Y0 + t, col);
            else fill_rect(pix, w, h, X0, Y1 - t, X1, Y1, col);
        }
    }

    if (v.lara && v.marker) {
        const double lx = (v.lara_x - v.cx) * v.ppu + w * 0.5, ly = h * 0.5 - (v.lara_z - v.cz) * v.ppu;
        const double size = std::min(26.0, std::max(11.0, S * 0.62));
        glow(pix, w, h, lx, ly, size * 1.25, 1.f, 0.62f, 0.18f, 0.35f);
        arrow(pix, w, h, lx, ly, v.lara_yaw * (2.0 * kPi / 65536.0), size, 1.f, 0.66f, 0.20f);
    }
}

void minimap_north(double rot, int size, double* dx, double* dy) {
    const double r = size * 0.5 - 3.0 - size * 0.075;
    *dx = r * std::sin(-rot);
    *dy = -r * std::cos(-rot);
}

void minimap(const uint32_t* src, int d, double rot, double yaw, int size, uint32_t* out) {
    const double c = size * 0.5, R = c - 3.0, inner = R - 2.5, sc = d * 0.5;
    const double cs = std::cos(rot), sn = std::sin(rot);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const double dx = x + 0.5 - c, dy = y + 0.5 - c;
            const double r = std::sqrt(dx * dx + dy * dy);
            uint32_t p = 0;
            const float cin = clampf(static_cast<float>(inner + 0.5 - r), 0.f, 1.f);
            if (cin > 0.f) {
                // Up on the minimap is the direction `rot`: back into the north-up picture (pixel centres at +0.5).
                const double bx = sc + dx * cs - dy * sn - 0.5, by = sc + dy * cs + dx * sn - 0.5;
                const int x0 = static_cast<int>(std::floor(bx)), y0 = static_cast<int>(std::floor(by));
                const double fx = bx - x0, fy = by - y0;
                double acc[4] = {0, 0, 0, 0};
                for (int j = 0; j < 2; ++j)
                    for (int i = 0; i < 2; ++i) {
                        const int sx = clampi(x0 + i, 0, d - 1), sy = clampi(y0 + j, 0, d - 1);
                        const double wgt = (i ? fx : 1.0 - fx) * (j ? fy : 1.0 - fy);
                        const uint32_t s = src[static_cast<size_t>(sy) * d + sx];
                        for (int ch = 0; ch < 4; ++ch) acc[ch] += wgt * ((s >> (8 * ch)) & 0xFF);
                    }
                for (int ch = 0; ch < 4; ++ch)
                    p |= static_cast<uint32_t>(std::min(255.0, acc[ch] * cin + 0.5)) << (8 * ch);
            }
            // A soft dark edge outside the rim, then the rim.
            const float shadow = clampf(static_cast<float>(c - 0.5 - r), 0.f, 1.f) * clampf(static_cast<float>(r - R + 0.5), 0.f, 1.f);
            if (shadow > 0.f) over(p, premul(0.f, 0.f, 0.f, 0.45f * shadow));
            const float ring = clampf(static_cast<float>(R + 0.5 - r), 0.f, 1.f) * clampf(static_cast<float>(r - inner + 0.5), 0.f, 1.f);
            if (ring > 0.f) over(p, premul(0.90f, 0.83f, 0.66f, 0.92f * ring));
            out[static_cast<size_t>(y) * size + x] = p;
        }
    double nx, ny;
    minimap_north(rot, size, &nx, &ny);
    glow(out, size, size, c + nx, c + ny, size * 0.085, 0.f, 0.f, 0.f, 0.85f);
    const double a = std::min(20.0, std::max(9.0, size * 0.075));
    glow(out, size, size, c, c, a * 1.3, 1.f, 0.62f, 0.18f, 0.35f);
    arrow(out, size, size, c, c, yaw - rot, a, 1.f, 0.66f, 0.20f);
}

}  // namespace trmap
