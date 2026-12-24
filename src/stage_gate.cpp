// The cave in Lara's mountain leads into Caves (docs/STAGES.md, "The gate"). The two have no hall in common, so Home
// gets one: when both are in memory an empty sky room of Home becomes the floor of Caves' first cave, turned a quarter
// and laid against the west end of the mountain's tunnel. It has sectors and doors only; what one sees in it is drawn
// by Caves (stage_view.cpp). Nothing is written to a file.
#include <cstdlib>
#include <cstring>

#include "common.h"
#include "game_tr1.h"
#include "stage_images.h"
#include "stages.h"

namespace trmod {
namespace stages {
namespace {

template <class T> T& at(void* p, uint32_t off = 0) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
template <class T> T& var(int level, uint32_t rva) {
    uint8_t* const d = level == images::here() ? g_base + images::DATA_LO : images::data_mut(level);
    return at<T>(d, rva - images::DATA_LO);
}
uint8_t* room_of(int level, int room) { return var<uint8_t*>(level, tr1::RVA_ROOMS_PTR) + room * tr1::ROOM_SIZE; }

constexpr uint32_t ROOM_MESH = 0x00, ROOM_PORTALS = 0x08, ROOM_STATICS = 0x20, ROOM_Y = 0x2C, ROOM_BOTTOM = 0x34, ROOM_TOP = 0x38;
constexpr uint32_t ROOM_LIGHT_COUNT = 0x46, ROOM_STATIC_COUNT = 0x48, ROOM_HD_LIGHTS = 0x68, ROOM_PARTS = 0x78, ROOM_CUBES = 0x88;
constexpr int PORTAL_WORDS = 16;                     // int16: room, normal, 4 x {x y z} from the room's corner
constexpr int FD_WORDS = 65536;                      // a sector's index into the floor data has 16 bits

int8_t slope(int v) { return static_cast<int8_t>(static_cast<uint8_t>(v)); }
// A floor's or a roof's slope word, turned a quarter `k` times. (The engine reads a roof's x with the other sign.)
uint16_t turn_slope(uint16_t w, int k, bool roof) {
    int x = slope(w & 255), z = slope(w >> 8);
    for (int i = 0; i < k; ++i) {
        const int was = x;
        x = roof ? -z : z;
        z = roof ? was : -was;
    }
    return static_cast<uint16_t>((z & 255) << 8 | (x & 255));
}

void drop_portals(int level, int to) {
    for (int r = 0; r < var<int16_t>(level, tr1::RVA_ROOM_COUNT); ++r) {
        int16_t* const p = at<int16_t*>(room_of(level, r), ROOM_PORTALS);
        if (!p) continue;
        int n = 0;
        for (int i = 0; i < p[0]; ++i) {
            if (p[1 + i * PORTAL_WORDS] == to) continue;
            if (n != i) memcpy(p + 1 + n * PORTAL_WORDS, p + 1 + i * PORTAL_WORDS, PORTAL_WORDS * 2);
            ++n;
        }
        p[0] = static_cast<int16_t>(n);
    }
}
// One more portal in a room: the upright rectangle at world x = `x`, z0..z1, y top..bottom, seen from the side `normal_x`.
bool add_portal(int level, int room, int to, int normal_x, int x, int z0, int z1, int top, int bottom) {
    uint8_t* const rm = room_of(level, room);
    const int16_t* const old = at<int16_t*>(rm, ROOM_PORTALS);
    const int n = old ? old[0] : 0;
    int16_t* const p = static_cast<int16_t*>(malloc((1 + (n + 1) * PORTAL_WORDS) * 2));   // (kept while the level is)
    if (!p) return false;
    if (n) memcpy(p, old, (1 + n * PORTAL_WORDS) * 2);
    p[0] = static_cast<int16_t>(n + 1);
    const int16_t rx = static_cast<int16_t>(x - at<int32_t>(rm, tr1::ROOM_X)), a = static_cast<int16_t>(z0 - at<int32_t>(rm, tr1::ROOM_Z)),
                  b = static_cast<int16_t>(z1 - at<int32_t>(rm, tr1::ROOM_Z)), t = static_cast<int16_t>(top), f = static_cast<int16_t>(bottom);
    // the corners run so that the normal comes out of them as in the level's own portals
    const int16_t w[PORTAL_WORDS] = {static_cast<int16_t>(to), static_cast<int16_t>(normal_x), 0, 0,
                                     rx, t, normal_x < 0 ? a : b, rx, f, normal_x < 0 ? a : b,
                                     rx, f, normal_x < 0 ? b : a, rx, t, normal_x < 0 ? b : a};
    memcpy(p + 1 + n * PORTAL_WORDS, w, sizeof w);
    at<int16_t*>(rm, ROOM_PORTALS) = p;
    return true;
}

}  // namespace

// Home (level 0, `j.from`) and Caves (`j.to`) are both in memory. False: this Home is not built as expected.
bool build_gate(const Join& j) {
    const int home = j.from, caves = j.to, gate = j.room_from, tunnel = GATE_TUNNEL;
    if (var<int16_t>(home, tr1::RVA_ROOM_COUNT) <= gate) return false;
    uint8_t* const g = room_of(home, gate);
    uint8_t* const t = room_of(home, tunnel);
    uint8_t* const c = room_of(caves, j.room_to);
    const Way on = Way::on(j);
    if (at<int32_t>(g, tr1::ROOM_X) == (j.mouth_on.x0 - 18) * 1024) return true;                 // (done before)
    // the room is empty: no floor, nothing to draw, nobody in it
    const uint8_t* const old = at<uint8_t*>(g, tr1::ROOM_SECTORS);
    bool empty = at<int16_t>(g, tr1::ROOM_ITEM_LIST) < 0;
    for (int i = 0; i < at<int16_t>(g, tr1::ROOM_NX) * at<int16_t>(g, tr1::ROOM_NZ); ++i)
        empty = empty && static_cast<int8_t>(old[i * tr1::SECTOR_STRIDE + tr1::SECTOR_FLOOR]) == tr1::SECTOR_WALL;
    // and the tunnel ends where it should: floor on the last sectors, the wall behind them
    const int tx = at<int32_t>(t, tr1::ROOM_X) >> 10, tz = at<int32_t>(t, tr1::ROOM_Z) >> 10, tn = at<int16_t>(t, tr1::ROOM_NZ);
    uint8_t* const ts = at<uint8_t*>(t, tr1::ROOM_SECTORS);
    auto tunnel_sector = [&](int x, int z) { return ts + ((x - tx) * tn + z - tz) * tr1::SECTOR_STRIDE; };
    const Rect& m = j.mouth_on;
    int bottom = -30000, top = 30000;
    for (int z = m.z0; z <= m.z1; ++z) {
        empty = empty && m.x0 == tx && at<int8_t>(tunnel_sector(m.x0, z), tr1::SECTOR_FLOOR) == tr1::SECTOR_WALL &&
                at<int8_t>(tunnel_sector(m.x0 + 1, z), tr1::SECTOR_FLOOR) != tr1::SECTOR_WALL;
        if (!empty) break;
        bottom = (std::max)(bottom, at<int8_t>(tunnel_sector(m.x0 + 1, z), tr1::SECTOR_FLOOR) * 256);
        top = (std::min)(top, at<int8_t>(tunnel_sector(m.x0 + 1, z), tr1::SECTOR_CEILING) * 256);
    }
    if (!empty) {
        log("stages: this Lara's Home has another tunnel, or no empty room %d: Caves is reached as before", gate);
        return false;
    }

    // the floor data with room for the new slopes and doors at its end
    uint16_t* const fd = static_cast<uint16_t*>(malloc(FD_WORDS * 2));
    const int cx = at<int32_t>(c, tr1::ROOM_X) >> 10, cz = at<int32_t>(c, tr1::ROOM_Z) >> 10;
    const int cnx = at<int16_t>(c, tr1::ROOM_NX), cnz = at<int16_t>(c, tr1::ROOM_NZ);
    // the cave's rooms runs north from its south wall; here it runs west from the tunnel's end
    const int nx = cnz, nz = cnx, x0 = m.x0 + 2 - nx, z0 = m.z0 - 1;
    uint8_t* const sectors = static_cast<uint8_t*>(calloc(static_cast<size_t>(nx) * nz, tr1::SECTOR_STRIDE));
    uint32_t* const cubes = static_cast<uint32_t*>(calloc(static_cast<size_t>(nx) * nz, 24));
    static int16_t nothing[8] = {};                  // a mesh without vertices, faces and sprites
    if (!fd || !sectors || !cubes) return false;
    memcpy(fd, var<uint16_t*>(home, tr1::RVA_FLOOR_DATA), FD_WORDS * 2);   // (what lies behind it in the pool is copied too)
    int next = FD_WORDS - 3 * nx * nz - 8;
    const uint16_t* const cfd = var<uint16_t*>(caves, tr1::RVA_FLOOR_DATA);
    const uint8_t* const cs = at<uint8_t*>(c, tr1::ROOM_SECTORS);
    const int back_k = (4 - on.k) & 3;
    for (int x = 0; x < nx; ++x)
        for (int z = 0; z < nz; ++z) {
            uint8_t* const s = sectors + (x * nz + z) * tr1::SECTOR_STRIDE;
            at<uint16_t>(s, 4) = 0x7FF;                                    // no box: no creature's way
            s[tr1::SECTOR_PIT] = s[tr1::SECTOR_SKY] = 0xFF;
            at<int8_t>(s, tr1::SECTOR_FLOOR) = at<int8_t>(s, tr1::SECTOR_CEILING) = tr1::SECTOR_WALL;
            int32_t p[3] = {(x0 + x) * 1024 + 512, 0, (z0 + z) * 1024 + 512};
            on.point(p);
            const int qx = (p[0] >> 10) - cx, qz = (p[2] >> 10) - cz;
            if (x == 0 || x == nx - 1 || qx < 1 || qz < 1 || qx >= cnx - 1 || qz >= cnz - 1) continue;
            const uint8_t* const o = cs + (qx * cnz + qz) * tr1::SECTOR_STRIDE;
            const int f = static_cast<int8_t>(o[tr1::SECTOR_FLOOR]), r = static_cast<int8_t>(o[tr1::SECTOR_CEILING]);
            if (f == tr1::SECTOR_WALL) continue;
            at<int8_t>(s, tr1::SECTOR_FLOOR) = static_cast<int8_t>(f - j.dy);
            at<int8_t>(s, tr1::SECTOR_CEILING) = static_cast<int8_t>(r - j.dy);
            uint16_t words[4];
            int n = 0;
            if (const int first = *reinterpret_cast<const uint16_t*>(o)) {
                const uint16_t* q = cfd + first;
                for (uint16_t w = 0; !(w & 0x8000);) {
                    w = *q++;
                    const int type = w & 0x1F;
                    if ((type == 2 || type == 3) && n < 4) {
                        words[n++] = static_cast<uint16_t>(type);
                        words[n++] = turn_slope(*q, back_k, type == 3);
                    }
                    if (type >= 1 && type <= 3) ++q;
                    else break;                                            // (triggers come last; none is taken along)
                }
            }
            if (n) {
                words[n - 2] |= 0x8000;
                at<uint16_t>(s, 0) = static_cast<uint16_t>(next);
                memcpy(fd + next, words, static_cast<size_t>(n) * 2);
                next += n;
            }
        }
    // the doors: its last column is the tunnel's, the tunnel's first is its own
    const uint16_t to_gate = static_cast<uint16_t>(next), to_tunnel = static_cast<uint16_t>(next + 2);
    fd[next] = 0x8001, fd[next + 1] = static_cast<uint16_t>(gate);
    fd[next + 2] = 0x8001, fd[next + 3] = static_cast<uint16_t>(tunnel);
    for (int z = m.z0; z <= m.z1; ++z) {
        at<uint16_t>(tunnel_sector(m.x0, z), 0) = to_gate;
        at<uint16_t>(sectors + ((nx - 1) * nz + z - z0) * tr1::SECTOR_STRIDE, 0) = to_tunnel;
    }
    var<uint16_t*>(home, tr1::RVA_FLOOR_DATA) = fd;

    drop_portals(home, gate);
    at<int32_t>(g, tr1::ROOM_X) = x0 * 1024;
    at<int32_t>(g, tr1::ROOM_Z) = z0 * 1024;
    at<int32_t>(g, ROOM_BOTTOM) = at<int32_t>(c, ROOM_BOTTOM) - j.dy * 256;
    at<int32_t>(g, ROOM_TOP) = at<int32_t>(c, ROOM_TOP) - j.dy * 256;
    at<int16_t>(g, tr1::ROOM_NX) = static_cast<int16_t>(nx);
    at<int16_t>(g, tr1::ROOM_NZ) = static_cast<int16_t>(nz);
    at<uint8_t*>(g, tr1::ROOM_SECTORS) = sectors;
    at<uint32_t*>(g, ROOM_CUBES) = cubes;
    // (0x4000: Home's sun, a light of the engine's own on whoever stands under the sky, does not reach in here)
    at<uint16_t>(g, tr1::ROOM_FLAGS) = static_cast<uint16_t>(at<uint16_t>(c, tr1::ROOM_FLAGS) | 0x4000);
    at<int16_t*>(g, ROOM_MESH) = nothing;
    at<int16_t*>(g, ROOM_PORTALS) = nullptr;
    at<int16_t>(g, ROOM_LIGHT_COUNT) = 0;
    at<int16_t>(g, ROOM_STATIC_COUNT) = 0;
    at<int32_t>(g, ROOM_HD_LIGHTS) = 0;
    at<int32_t>(g, ROOM_PARTS) = 0;
    const int wall = (m.x0 + 1) * 1024, za = m.z0 * 1024, zb = (m.z1 + 1) * 1024;
    if (!add_portal(home, tunnel, gate, 1, wall, za, zb, top, bottom) || !add_portal(home, gate, tunnel, -1, wall, za, zb, top, bottom))
        return false;
    log("stages: the gate: Home's room %d is Caves' first cave now, x %d..%d z %d..%d, floor data up to word %d", gate, x0, x0 + nx - 1,
        z0, z0 + nz - 1, next + 4);
    return true;
}

}  // namespace stages
}  // namespace trmod
