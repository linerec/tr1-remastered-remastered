// The hall looks the same from both stages (docs/STAGES.md, "One hall").
//
// Each stage has the hall and its own side of it; what lies behind the other end is only in the other stage. So while
// the hall is in the picture both stages are drawn, one after the other with the same view, the hall itself from the
// earlier one only. Then it makes no difference to the picture which of the two is live, and she can change over
// anywhere in it.
//
//  * prepare(), once both stages are in memory: the triangles of the hall that the other stage draws, and those that
//    wall up the other's way on, are taken out of the index buffers on the card.
//  * the hook on the game's DrawRooms (0xDAA0): when the live stage's hall is seen, the other stage is taken up for a
//    moment (images::peek), given the same view in its own frame, drawn from its hall room on, and laid back.
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <vector>

#include "common.h"
#include "game_tr1.h"
#include "stage_images.h"
#include "stages.h"

namespace trmod {
namespace stages {
namespace {

constexpr uint32_t RVA_DRAW_ROOMS = 0xDAA0;          // void (int16 room): everything seen from a room
constexpr uint32_t RVA_SEE_ROOMS = 0xE030;           // void (int room): the portals walked, the draw list filled
constexpr uint32_t RVA_BEGIN_VIEW = 0x63CC0;         // void (int): viewport, projection, view, fog, then cleared
constexpr uint32_t RVA_VIEW_WAS = 0x2CB860, RVA_VIEW = 0x2CB880;   // x y z, three angles: last tick's and this one's
constexpr uint32_t RVA_FLUSH = 0x5DB80;              // void (): the sprites and lines gathered so far to the card
constexpr uint32_t RVA_MESH = 0x333B60;              // the rooms' mesh: {vertex array, index buffer, vertex buffer, kind, index size}
constexpr uint32_t RVA_SKY = 0x2FFEA8;               // the sky's room
constexpr uint32_t RVA_UNDER_WATER = 0x420C78;
constexpr uint32_t IFACE_CLEAR = 0x138;              // void (int): 1 the colours, 2 the depths
constexpr uint32_t ROOM_PARTS = 0x78, ROOM_PART_PTR = 0x80, PART_STRIDE = 0x2C, PART_FIRST = 0x14;   // 3 x {first index, count}
constexpr int VERTEX_BYTES = 20;                     // int16 x y z relative to the room ...

template <class T> T& at(void* p, uint32_t off = 0) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + off); }
template <class T> T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
uint8_t* iface() { return global<uint8_t*>(tr1::RVA_IFACE_PTR); }

// A variable of a stage, live or not.
template <class T> T& var(int level, uint32_t rva) {
    uint8_t* const d = level == images::here() ? g_base + images::DATA_LO : images::data_mut(level);
    return at<T>(d, rva - images::DATA_LO);
}
uint8_t* room_of(int level, int room) { return var<uint8_t*>(level, tr1::RVA_ROOMS_PTR) + room * tr1::ROOM_SIZE; }

// ---- the card ----
using Bind = void(WINAPI*)(unsigned, unsigned);
using Get = void(WINAPI*)(unsigned, ptrdiff_t, ptrdiff_t, void*);
using Sub = void(WINAPI*)(unsigned, ptrdiff_t, ptrdiff_t, const void*);
Bind g_bind = nullptr;
Get g_get = nullptr;
Sub g_sub = nullptr;
constexpr unsigned COPY_READ = 0x8F36;               // (a target the game does not use)
#ifdef STAGE_BOX               // (test/stage_box.h: buffers in memory)
}  // namespace
void box_bind(unsigned, unsigned);
void box_get(unsigned, ptrdiff_t, ptrdiff_t, void*);
void box_sub(unsigned, ptrdiff_t, ptrdiff_t, const void*);
namespace {
bool gl() {
    g_bind = [](unsigned t, unsigned b) { box_bind(t, b); };
    g_get = [](unsigned t, ptrdiff_t o, ptrdiff_t n, void* p) { box_get(t, o, n, p); };
    g_sub = [](unsigned t, ptrdiff_t o, ptrdiff_t n, const void* p) { box_sub(t, o, n, p); };
    return true;
}
#else
bool gl() {
    if (g_bind) return g_get && g_sub;
    HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    using W = PROC(WINAPI*)(LPCSTR);
    const W wgl = ogl ? reinterpret_cast<W>(GetProcAddress(ogl, "wglGetProcAddress")) : nullptr;
    if (!wgl) return false;
    g_bind = reinterpret_cast<Bind>(wgl("glBindBuffer"));
    g_get = reinterpret_cast<Get>(wgl("glGetBufferSubData"));
    g_sub = reinterpret_cast<Sub>(wgl("glBufferSubData"));
    return g_bind && g_get && g_sub;
}
#endif

struct P { int x, y, z, picture = 0; };               // the picture: the layer its corner names
// Is this face the wall in a mouth of the hall (sectors `m`, in the world of the room at rx, rz)?
bool closes(const P* p, int n, const Rect& m, int rx, int rz) {
    for (int cx = m.x0; cx <= m.x1; ++cx)
        for (int cz = m.z0; cz <= m.z1; ++cz) {
            const int x = cx * 1024 - rx, z = cz * 1024 - rz;
            int sx = 0, sz = 0;
            for (int i = 0; i < n; ++i) sx += p[i].x, sz += p[i].z;
            for (int far_side = 0; far_side < 2; ++far_side) {
                bool on_x = true, on_z = true;
                for (int i = 0; i < n; ++i) {
                    on_x = on_x && std::abs(p[i].x - (x + far_side * 1024)) <= 24;
                    on_z = on_z && std::abs(p[i].z - (z + far_side * 1024)) <= 24;
                }
                if (on_x && sz / n >= z - 8 && sz / n <= z + 1032) return true;
                if (on_z && sx / n >= x - 8 && sx / n <= x + 1032) return true;
            }
        }
    return false;
}

// Every triangle of a room of `level`: `f(corners relative to the room, their vertex numbers)`. Where it returns true
// the triangle leaves the index buffer (all three corners become one). Returns how many did.
template <class F> int walk_triangles(int level, int room, F f) {
    int32_t* const mesh = var<int32_t*>(level, RVA_MESH);
    uint8_t* const rm = room_of(level, room);
    if (!mesh || !gl()) return 0;
    const int size = mesh[4];
    int n = 0;
    for (int i = 0; i < at<int32_t>(rm, ROOM_PARTS); ++i) {
        const int32_t* const part = reinterpret_cast<int32_t*>(at<uint8_t*>(rm, ROOM_PART_PTR) + i * PART_STRIDE + PART_FIRST);
        for (int k = 0; k < 3; ++k) {
            const int first = part[k * 2], count = part[k * 2 + 1];
            if (count < 3) continue;
            std::vector<uint8_t> raw(static_cast<size_t>(count) * size);
            g_bind(COPY_READ, static_cast<unsigned>(mesh[1]));
            g_get(COPY_READ, static_cast<ptrdiff_t>(first) * size, static_cast<ptrdiff_t>(raw.size()), raw.data());
            auto index = [&](int q) -> uint32_t {
                return size == 4 ? reinterpret_cast<uint32_t*>(raw.data())[q] : reinterpret_cast<uint16_t*>(raw.data())[q];
            };
            uint32_t lo = UINT32_MAX, hi = 0;
            for (int q = 0; q < count; ++q) lo = (std::min)(lo, index(q)), hi = (std::max)(hi, index(q));
            std::vector<uint8_t> v(static_cast<size_t>(hi - lo + 1) * VERTEX_BYTES);
            g_bind(COPY_READ, static_cast<unsigned>(mesh[2]));
            g_get(COPY_READ, static_cast<ptrdiff_t>(lo) * VERTEX_BYTES, static_cast<ptrdiff_t>(v.size()), v.data());
            int here = 0;
            for (int q = 0; q + 2 < count; q += 3) {
                P p[3];
                uint32_t number[3];
                for (int c = 0; c < 3; ++c) {
                    number[c] = index(q + c);
                    const int16_t* const s = reinterpret_cast<int16_t*>(&v[static_cast<size_t>(number[c] - lo) * VERTEX_BYTES]);
                    const int far_layers = s[3] < 0 ? (-1 - s[3]) >> 12 : 0;            // (wide_tex.h: more than 255 pictures)
                    p[c] = {s[0], s[1], s[2], far_layers << 8 | reinterpret_cast<const uint8_t*>(s)[11]};
                }
                if (number[0] == number[1] || !f(p, number)) continue;     // (one that has left already)
                for (int c = 1; c < 3; ++c)
                    if (size == 4) reinterpret_cast<uint32_t*>(raw.data())[q + c] = number[0];
                    else reinterpret_cast<uint16_t*>(raw.data())[q + c] = static_cast<uint16_t>(number[0]);
                ++here;
            }
            if (here) {
                g_bind(COPY_READ, static_cast<unsigned>(mesh[1]));
                g_sub(COPY_READ, static_cast<ptrdiff_t>(first) * size, static_cast<ptrdiff_t>(raw.size()), raw.data());
            }
            n += here;
        }
    }
    g_bind(COPY_READ, 0);
    return n;
}
template <class F> int drop_triangles(int level, int room, F drop) {
    return walk_triangles(level, room, [&](const P* p, const uint32_t*) { return drop(p); });
}
template <class F> void each_triangle(int level, int room, F f) {
    walk_triangles(level, room, [&](const P* p, const uint32_t* v) { f(p, v); return false; });
}

// Where the cave's own rock meets the plane of its mouth: pieces of its outline there, in the tunnel's frame.
struct Outline {
    struct Piece { float z0, y0, z1, y1; };
    std::vector<Piece> pieces;
    // the lowest and the highest rock within half a sector of `z`; false: none
    bool at(float z, float* low, float* high) const {
        *low = -1e9f, *high = 1e9f;                                        // (y grows downward)
        for (int i = -8; i <= 8; ++i) {
            const float q = z + i * 64.0f;
            float lo = -1e9f, hi = 1e9f;
            for (const Piece& s : pieces) {
                if (q < (std::min)(s.z0, s.z1) || q > (std::max)(s.z0, s.z1)) continue;
                const float k = fabsf(s.z1 - s.z0) < 1e-3f ? 0.0f : (q - s.z0) / (s.z1 - s.z0), y = s.y0 + k * (s.y1 - s.y0);
                lo = (std::max)(lo, y), hi = (std::min)(hi, y);
            }
            if (lo < -1e8f) continue;
            *low = *low < -1e8f ? lo : (std::min)(*low, lo);               // (so that a straight edge leaves no gap)
            *high = *high > 1e8f ? hi : (std::max)(*high, hi);
        }
        return *low > -1e8f;
    }
};
Outline outline(const Join& j, int end) {      // `end`: the plane in the cave room's own z
    Outline o;
    uint8_t* const h = room_of(j.to, j.room_to);
    const int hx = at<int32_t>(h, tr1::ROOM_X), hz = at<int32_t>(h, tr1::ROOM_Z);
    const Way back = Way::back(j);
    const float plane = static_cast<float>(end + 12);
    each_triangle(j.to, j.room_to, [&](const P* p, const uint32_t*) {
        float q[2][2];
        int n = 0;
        for (int c = 0; c < 3 && n < 2; ++c) {
            const P &u = p[c], &v = p[(c + 1) % 3];
            if ((u.z < plane) == (v.z < plane)) continue;
            const float k = (plane - u.z) / (v.z - u.z);
            int32_t w[3] = {static_cast<int32_t>(u.x + k * (v.x - u.x)) + hx, static_cast<int32_t>(u.y + k * (v.y - u.y)), end + hz};
            back.point(w);
            q[n][0] = static_cast<float>(w[2]), q[n][1] = static_cast<float>(w[1]);
            ++n;
        }
        if (n == 2) o.pieces.push_back({q[0][0], q[0][1], q[1][0], q[1][1]});
    });
    return o;
}

// The wall that closes the mountain's tunnel becomes the rock round the cave's mouth. Its quads stand in columns of a
// sector; the lowest of each goes under the edge of the cave's floor, the others are drawn together between the
// tunnel's roof and the cave's. `room` is the tunnel, `m` the sectors behind the wall, `o` the cave's outline there.
int fit_wall(const Join& j, int room, const Rect& m, const Outline& o) {
    uint8_t* const t = room_of(j.from, room);
    const int rx = at<int32_t>(t, tr1::ROOM_X), rz = at<int32_t>(t, tr1::ROOM_Z), wall = (m.x1 + 1) * 1024 - rx;
    int32_t* const mesh = var<int32_t*>(j.from, RVA_MESH);
    if (!mesh || !gl() || o.pieces.empty()) return 0;
    struct Corner { uint32_t v; int16_t y, z; bool low; };
    std::vector<Corner> corners;
    // Caves can start again while Home stays: then the rock is as it was put here before, and stays.
    static std::vector<Corner> done;
    static int32_t done_in = -1;
    if (done_in == mesh[2] && !done.empty()) {
        g_bind(COPY_READ, static_cast<unsigned>(mesh[2]));
        bool same = true;
        for (const Corner& c : done) {
            int16_t y = 0;
            g_get(COPY_READ, static_cast<ptrdiff_t>(c.v) * VERTEX_BYTES + 2, 2, &y);
            same = same && y == c.y;
        }
        g_bind(COPY_READ, 0);
        if (same) return static_cast<int>(done.size()) / 3;
    }
    int top = INT32_MAX, bottom = INT32_MIN;
    const auto on_wall = [&](const P* p) {
        for (int c = 0; c < 3; ++c) if (std::abs(p[c].x - wall) > 24) return false;
        const int column = ((p[0].z + p[1].z + p[2].z) / 3 + rz) >> 10;
        return column >= m.z0 && column <= m.z1;
    };
    each_triangle(j.from, room, [&](const P* p, const uint32_t*) {
        if (!on_wall(p)) return;
        for (int c = 0; c < 3; ++c) top = (std::min)(top, p[c].y), bottom = (std::max)(bottom, p[c].y);
    });
    if (top >= bottom) return 0;
    int split = top, n = 0;    // the upper edge of the lowest quads (the rows are not all of one height)
    each_triangle(j.from, room, [&](const P* p, const uint32_t*) {
        if (!on_wall(p) || (std::max)(p[0].y, (std::max)(p[1].y, p[2].y)) < bottom) return;
        split = (std::max)(split, static_cast<int>((std::min)(p[0].y, (std::min)(p[1].y, p[2].y))));
    });
    if (split <= top) return 0;
    each_triangle(j.from, room, [&](const P* p, const uint32_t* v) {
        if (!on_wall(p)) return;
        const bool low = p[0].y + p[1].y + p[2].y > 3 * split;
        for (int c = 0; c < 3; ++c) corners.push_back({v[c], static_cast<int16_t>(p[c].y), static_cast<int16_t>(p[c].z), low});
        ++n;
    });
    for (Corner& c : corners) {
        float low, high;
        if (!o.at(static_cast<float>((std::min)((std::max)(c.z + rz, m.z0 * 1024 + 16), (m.z1 + 1) * 1024 - 16)), &low, &high)) continue;
        const float sill = (std::min)(low - 12.0f, static_cast<float>(bottom)), lintel = (std::max)(high + 40.0f, static_cast<float>(top));
        if (c.low) c.y = static_cast<int16_t>(bottom - (bottom - c.y) / static_cast<float>(bottom - split) * (bottom - sill));
        else c.y = static_cast<int16_t>(top + (c.y - top) / static_cast<float>(split - top) * (lintel - top));
    }
    g_bind(COPY_READ, static_cast<unsigned>(mesh[2]));
    for (const Corner& c : corners) g_sub(COPY_READ, static_cast<ptrdiff_t>(c.v) * VERTEX_BYTES + 2, 2, &c.y);
    // (corners that share a vertex: what lies on the card now is what counts)
    for (Corner& c : corners) g_get(COPY_READ, static_cast<ptrdiff_t>(c.v) * VERTEX_BYTES + 2, 2, &c.y);
    g_bind(COPY_READ, 0);
    done = std::move(corners);
    done_in = mesh[2];
    return n;
}

bool floor_at(int level, int room, int cx, int cz) {
    uint8_t* const rm = room_of(level, room);
    const int xi = cx - (at<int32_t>(rm, tr1::ROOM_X) >> 10), zi = cz - (at<int32_t>(rm, tr1::ROOM_Z) >> 10);
    if (xi < 0 || zi < 0 || xi >= at<int16_t>(rm, tr1::ROOM_NX) || zi >= at<int16_t>(rm, tr1::ROOM_NZ)) return false;
    return at<int8_t>(at<uint8_t*>(rm, tr1::ROOM_SECTORS) + (zi + xi * at<int16_t>(rm, tr1::ROOM_NZ)) * tr1::SECTOR_STRIDE,
                      tr1::SECTOR_FLOOR) != tr1::SECTOR_WALL;
}

// She is lit by the lights of her room and of the rooms next to it, and by the light that lies on each sector (six
// colours, one a direction). In the hall both stages get the same: the earlier one's own light, and the lights of the
// rooms on either side.
constexpr uint32_t ROOM_AMBIENT = 0x40, ROOM_CUBES = 0x88, ROOM_PORTALS = 0x08;
// The classic list (x y z as int32, 36 bytes) and the remaster's (x y z as floats, colour, flags; 28 bytes).
struct Lights { uint32_t ptr, count; int stride; bool classic; };
constexpr Lights k_lights[2] = {{0x18, 0x46, 36, true}, {0x70, 0x68, 28, false}};
// A list that has been made here: so many of it are the room's own. (When one of the two stages starts again the other is
// still as this file left it.)
std::map<const uint8_t*, int> g_own_lights;
int light_count(uint8_t* rm, const Lights& k) { return k.classic ? at<int16_t>(rm, k.count) : at<int32_t>(rm, k.count); }
void add_lights(std::vector<uint8_t>& to, const Lights& k, int level, int room, const Way* w, bool own) {
    uint8_t* const rm = room_of(level, room);
    const uint8_t* const p = at<uint8_t*>(rm, k.ptr);
    const auto made = g_own_lights.find(p);
    for (int i = 0; p && i < (made == g_own_lights.end() ? light_count(rm, k) : made->second); ++i) {
        std::vector<uint8_t> l(p + i * k.stride, p + (i + 1) * k.stride);
        if (!own && !k.classic && (at<uint32_t>(l.data(), 24) & 2)) continue;   // (for its own room only)
        if (w && k.classic) {
            w->point(&at<int32_t>(l.data()));
        } else if (w) {
            float* const f = &at<float>(l.data());
            int32_t whole[3] = {static_cast<int32_t>(std::floor(f[0])), static_cast<int32_t>(std::floor(f[1])),
                                static_cast<int32_t>(std::floor(f[2]))};
            w->point(whole);
            for (int c = 0; c < 3; ++c) f[c] = static_cast<float>(whole[c]);
        }
        to.insert(to.end(), l.begin(), l.end());
    }
}
void add_neighbours(std::vector<uint8_t>& to, const Lights& k, int level, int room, const Way* w) {
    const int16_t* const p = at<int16_t*>(room_of(level, room), ROOM_PORTALS);
    for (int i = 0; p && i < p[0]; ++i) add_lights(to, k, level, p[1 + i * 16], w, false);
}
void set_lights(const Lights& k, int level, int room, const std::vector<uint8_t>& l, size_t own) {
    uint8_t* const mine = static_cast<uint8_t*>(malloc(l.size() + 1));     // (kept: a few hundred bytes a join)
    if (!mine) return;
    if (!l.empty()) memcpy(mine, l.data(), l.size());
    uint8_t* const rm = room_of(level, room);
    const int n = static_cast<int>(l.size()) / k.stride;
    g_own_lights[mine] = static_cast<int>(own) / k.stride;
    at<uint8_t*>(rm, k.ptr) = mine;
    if (k.classic) at<int16_t>(rm, k.count) = static_cast<int16_t>(n);
    else at<int32_t>(rm, k.count) = n;
}
// The hall is room `ra` of level `a`, whose light counts, and `rb` of level `b`; `on` leads from a to b.
void one_light(int a, int ra, int b, int rb, const Way& on, const Way& back) {
    for (const Lights& k : k_lights) {
        std::vector<uint8_t> la, lb;
        add_lights(la, k, a, ra, nullptr, true);
        const size_t own = la.size();
        add_neighbours(la, k, b, rb, &back);
        add_lights(lb, k, a, ra, &on, true);
        add_neighbours(lb, k, a, ra, &on);
        set_lights(k, a, ra, la, own);
        set_lights(k, b, rb, lb, own);
    }
    uint8_t* const ha = room_of(a, ra);
    uint8_t* const hb = room_of(b, rb);
    at<int16_t>(hb, ROOM_AMBIENT) = at<int16_t>(ha, ROOM_AMBIENT);
    const uint32_t* const from = at<uint32_t*>(ha, ROOM_CUBES);
    uint32_t* const to = at<uint32_t*>(hb, ROOM_CUBES);
    const int nz = at<int16_t>(ha, tr1::ROOM_NZ), mz = at<int16_t>(hb, tr1::ROOM_NZ), mx = at<int16_t>(hb, tr1::ROOM_NX);
    for (int i = 0; from && to && i < at<int16_t>(ha, tr1::ROOM_NX) * nz; ++i) {
        int32_t p[3] = {at<int32_t>(ha, tr1::ROOM_X) + i / nz * 1024 + 512, 0, at<int32_t>(ha, tr1::ROOM_Z) + i % nz * 1024 + 512};
        on.point(p);
        const int x = (p[0] - at<int32_t>(hb, tr1::ROOM_X)) >> 10, z = (p[2] - at<int32_t>(hb, tr1::ROOM_Z)) >> 10;
        if (x < 0 || z < 0 || x >= mx || z >= mz) continue;
        uint32_t c[6];                                                     // +x -x +y -y +z -z
        memcpy(c, from + i * 6, sizeof c);
        for (int k = 0; k < on.k; ++k) {
            const uint32_t was[6] = {c[0], c[1], c[2], c[3], c[4], c[5]};
            c[0] = was[4], c[1] = was[5], c[4] = was[1], c[5] = was[0];
        }
        memcpy(to + (z + x * mz) * 6, c, sizeof c);
    }
}

using DrawRooms = void(__fastcall*)(int16_t);
DrawRooms g_draw_rooms = nullptr;
uint32_t g_open = 0;       // by place in k_joins: both stages are there and their halls prepared
int g_drawn = 0;           // other stages drawn since the last report
int g_mode = 1;            // testctl: 0 the other stage is not drawn

void __fastcall no_clear(int) {}
void begin_view() {
    void* const clear = at<void*>(iface(), IFACE_CLEAR);
    at<void*>(iface(), IFACE_CLEAR) = reinterpret_cast<void*>(&no_clear);
    reinterpret_cast<void (*)(int)>(g_base + RVA_BEGIN_VIEW)(0);
    at<void*>(iface(), IFACE_CLEAR) = clear;
}

// The other stage of `j`, seen from the live one through the hall they share.
bool draw_other(const Join& j, bool live_is_from) {
    const int other = live_is_from ? j.to : j.from;
    const Way w = live_is_from ? Way::on(j) : Way::back(j);
    uint8_t views[0x34];
    reinterpret_cast<void (*)()>(g_base + RVA_FLUSH)();                    // (with the pictures of the stage they belong to)
    memcpy(views, g_base + RVA_VIEW_WAS, sizeof views);
    if (!images::peek(other)) return false;
    memcpy(g_base + RVA_VIEW_WAS, views, sizeof views);
    for (uint32_t off : {0u, RVA_VIEW - RVA_VIEW_WAS}) {
        uint8_t* const v = g_base + RVA_VIEW_WAS + off;
        w.point(&at<int32_t>(v));
        at<int16_t>(v, 0x0E) = w.heading(at<int16_t>(v, 0x0E));
    }
    global<int32_t>(RVA_UNDER_WATER) = 0;
    global<void*>(RVA_SKY) = nullptr;                                      // (one sky is enough: the live stage's)

    uint8_t* const her = tr1::lara_item();                                 // (her item lies in the pool: put back below)
    const uint16_t code = her ? at<uint16_t>(her, tr1::ITEM_CODE_FLAGS) : uint16_t(0);
    if (her) at<uint16_t>(her, tr1::ITEM_CODE_FLAGS) = code | 0x100;       // she is not here
    shortage::spare(shortage::Stage, [&] { rock_stage_look(other, true); });   // (from here on nothing may leave early: this is another stage)
    begin_view();
    g_draw_rooms(static_cast<int16_t>(live_is_from ? j.room_to : j.room_from));
    reinterpret_cast<void (*)()>(g_base + RVA_FLUSH)();
    if (her) at<uint16_t>(her, tr1::ITEM_CODE_FLAGS) = code;
    images::unpeek();
    shortage::spare(shortage::Stage, [&] { rock_stage_look(other, false); });
    begin_view();
    ++g_drawn;
    return true;
}

bool drawn(int room) {         // by the DrawRooms that has just returned
    const int16_t* const list = &global<int16_t>(0x420AA0);
    for (int i = global<int32_t>(0x420C34) - 1; i >= 0; --i)
        if (list[i] == room) return true;
    return false;
}

void __fastcall draw_rooms_hook(int16_t room) {
    g_draw_rooms(room);        // hers first: the Graphics take the frame's fog, light and camera from the first rooms drawn
    const int level = images::here();
    if (g_open && g_mode && !images::peeking() && level == global<int32_t>(tr1::RVA_LEVEL_NUMBER)) {
        for (int i = 0; i < k_join_count; ++i) {
            const Join& j = k_joins[i];
            if (!(g_open >> i & 1) || (j.from != level && j.to != level)) continue;
            bool ready = false;
            if (drawn(j.from == level ? j.room_from : j.room_to))
                shortage::spare(shortage::Stage, [&] { ready = rock_stage_ready(j.from == level ? j.to : j.from); });
            if (ready)
                draw_other(j, j.from == level);
        }
    }
}

}  // namespace

int twin(int level, int room) { return at<int16_t>(room_of(level, room), 0x64); }

// The ruins on the hill before the gate and in the churchyard (scenery_recipe.json, 04_ruins_landmarks) are halls of the old
// games, made to be seen from inside. From the lane a row of merlons hung in the air over a wall that shows its other side
// only; and three times a garden hall stood there without its walls: a black lid with the plants hanging from it, a slab or
// two of hedge under it, a shaft that ran up into the sky without an end. Two more lie on the lawn beside the lane. All of that
// goes, the ground and the pillars stay.
struct Loose { int room, x, z, x0, x1, z0, z1, over, first, last; };       // (box from the room's corner; the hall's own pictures)
constexpr Loose k_loose[] = {
    {89, 151552, 66560, 8396, 11008, 1945, 2970, -6225, 0, 0xFFFF},
    {89, 151552, 66560, 16900, 22300, 1900, 5100, -3890, 334, 349},             // (the paving of the ruin has the same pictures)
    {89, 151552, 66560, 16900, 22300, 1900, 5100, 0, 342, 342},
    {86, 107520, 76800, 18900, 22860, 10270, 17370, 0, 334, 349},
    {83, 105472, 3072, 17040, 22900, 2670, 5930, 0, 334, 349},
    {83, 105472, 3072, 17430, 22505, 16130, 18705, 0, 231, 407},          // half a stone hall with a torn roof, on the lawn
    {83, 105472, 3072, 12208, 16054, 2070, 5507, 0, 230, 413},            // the inside of a cave, a black slab from behind
};
int clear_ruins() {
    int n = 0;
    for (const Loose& w : k_loose) {
        uint8_t* const rm = room_of(0, w.room);
        if (!rm || at<int32_t>(rm, tr1::ROOM_X) != w.x || at<int32_t>(rm, tr1::ROOM_Z) != w.z) continue;   // (another Home)
        n += drop_triangles(0, w.room, [&](const P* p) {
            int higher = 0;
            for (int i = 0; i < 3; ++i) {
                if (p[i].x < w.x0 || p[i].x > w.x1 || p[i].z < w.z0 || p[i].z > w.z1 || p[i].picture < w.first ||
                    p[i].picture > w.last) return false;
                higher += p[i].y < w.over;
            }
            return higher >= (w.first ? 1 : 3);                            // (what lies on the ground stays; all of a merlon goes)
        });
    }
    return n;
}

// Lara's gallery (laras_home/museum.py): the tables with the games' weapons and seven of the old paintings leave room 97 to the stands,
// cases and paintings of museum.h. The two portraits on the north wall stay. -1: another Home, or no card to ask.
int clear_gallery() {
    if (!images::ready() || *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT) <= 97) return -1;
    uint8_t* const rm = room_of(images::here(), 97);
    if (images::here() != 0 || at<int32_t>(rm, tr1::ROOM_X) != 34 * 1024 || at<int32_t>(rm, tr1::ROOM_Z) != 36 * 1024) return -1;
    return drop_triangles(0, 97, [](const P* p) {
        int lo[3] = {INT_MAX, INT_MAX, INT_MAX}, hi[3] = {INT_MIN, INT_MIN, INT_MIN};
        for (int i = 0; i < 3; ++i) {
            const int v[3] = {p[i].x, p[i].y, p[i].z};
            for (int c = 0; c < 3; ++c) lo[c] = (std::min)(lo[c], v[c]), hi[c] = (std::max)(hi[c], v[c]);
        }
        const auto within = [&](int c, int a, int b) { return lo[c] > a && hi[c] < b; };
        if (within(0, 1331, 9933) && within(2, 1331, 9933) && lo[1] > -3300) return p[0].picture != 18;      // (18: the marble)
        if (lo[1] < -3910 || hi[1] > -2250 || hi[1] - lo[1] < 1000) return false;      // (the mouldings wear the frames' wood too)
        const int n = p[0].picture;
        const bool canvas = n == 20 || n == 110 || (n >= 7 && n <= 11) || n == 34 || n == 36 || n == 113;
        return canvas && (within(0, 934, 1114) || within(0, 10150, 10330) || within(2, 934, 1114));
    });
}

// Both stages of `j` are in memory: their halls become one.
bool open_view(const Join& j) {
    int i = 0;                 // (its place; the table is a copy in every source that includes it)
    while (i < k_join_count && k_joins[i].from != j.from) ++i;
    if (!g_draw_rooms || j.cut || g_open >> i & 1) return false;
    const Way on = Way::on(j);
    if (j.by_to) {             // the later stage draws the hall: only the walls in the mouths have to go
        if (!build_gate(j)) return false;
        uint8_t* const h = room_of(j.to, j.room_to);
        const int hx = at<int32_t>(h, tr1::ROOM_X), hz = at<int32_t>(h, tr1::ROOM_Z);
        int32_t c0[3] = {j.mouth_in.x0 * 1024 + 512, 0, j.mouth_in.z0 * 1024 + 512};
        int32_t c1[3] = {j.mouth_in.x1 * 1024 + 512, 0, j.mouth_in.z1 * 1024 + 512};
        on.point(c0);
        on.point(c1);
        const Rect in_b = {(std::min)(c0[0], c1[0]) >> 10, (std::min)(c0[2], c1[2]) >> 10, (std::max)(c0[0], c1[0]) >> 10,
                           (std::max)(c0[2], c1[2]) >> 10};
        // (the cave's end wall is rough rock, not a plane: what stands there and faces along the cave)
        const int end = (in_b.z1 + 1) * 1024 - hz;
        // In that wall stands the door she came in by, three thousand triangles of wood. Those that face to the side would stay as
        // thin posts in the middle of the tunnel: so whatever wears a picture that is only seen there goes as a whole.
        std::set<int> elsewhere;
        each_triangle(j.to, j.room_to, [&](const P* p, const uint32_t*) {
            if ((std::max)({p[0].z, p[1].z, p[2].z}) >= end + 230) elsewhere.insert(p[0].picture);
        });
        const int b = drop_triangles(j.to, j.room_to, [&](const P* p) {
            const double ux = p[1].x - p[0].x, uy = p[1].y - p[0].y, uz = p[1].z - p[0].z;
            const double vx = p[2].x - p[0].x, vy = p[2].y - p[0].y, vz = p[2].z - p[0].z;
            const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            const int z = (p[0].z + p[1].z + p[2].z) / 3;
            return closes(p, 3, in_b, hx, hz) || !elsewhere.count(p[0].picture) ||
                   (z < end + 230 && std::fabs(nz) > 0.45 * std::sqrt(nx * nx + ny * ny + nz * nz));
        });
        const int a = fit_wall(j, GATE_TUNNEL, j.mouth_on, outline(j, end));
        one_light(j.to, j.room_to, j.from, j.room_from, Way::back(j), on);
        g_open |= 1u << i;
        if (j.from == 0) log("stages: the ruins on the hill: %d loose pieces gone", clear_ruins());
        log("stages: the gate between levels %d and %d is open: %d triangles of the tunnel's wall over it, %d of the cave's end wall gone", j.from, j.to, a, b);
        return true;
    }
    // the earlier stage's hall: the wall in the way on
    uint8_t* const ra = room_of(j.from, j.room_from);
    const int ax = at<int32_t>(ra, tr1::ROOM_X), az = at<int32_t>(ra, tr1::ROOM_Z);
    // (a hall may have a second look, for after a flip: the same is done to it)
    int a = 0, b = 0;
    for (const int r : {j.room_from, twin(j.from, j.room_from)})
        if (r >= 0) a += drop_triangles(j.from, r, [&](const P* p) { return closes(p, 3, j.mouth_on, ax, az); });
    // the later one's: what stands on the common floor, and the wall in the way back
    uint8_t* const rb = room_of(j.to, j.room_to);
    const int bx = at<int32_t>(rb, tr1::ROOM_X), bz = at<int32_t>(rb, tr1::ROOM_Z);
    std::vector<P> common;     // corners of the common sectors, relative to the later stage's room
    for (int cx = ax >> 10; cx < (ax >> 10) + at<int16_t>(ra, tr1::ROOM_NX); ++cx)
        for (int cz = az >> 10; cz < (az >> 10) + at<int16_t>(ra, tr1::ROOM_NZ); ++cz) {
            int32_t m[3] = {cx * 1024 + 512, 0, cz * 1024 + 512};
            on.point(m);
            if (floor_at(j.from, j.room_from, cx, cz) && floor_at(j.to, j.room_to, m[0] >> 10, m[2] >> 10))
                common.push_back({(m[0] >> 10) * 1024 - bx, 0, (m[2] >> 10) * 1024 - bz});
        }
    int32_t c0[3] = {j.mouth_in.x0 * 1024 + 512, 0, j.mouth_in.z0 * 1024 + 512};
    int32_t c1[3] = {j.mouth_in.x1 * 1024 + 512, 0, j.mouth_in.z1 * 1024 + 512};
    on.point(c0);
    on.point(c1);
    int32_t o0[3] = {j.mouth_on.x0 * 1024 + 512, 0, j.mouth_on.z0 * 1024 + 512};
    int32_t o1[3] = {j.mouth_on.x1 * 1024 + 512, 0, j.mouth_on.z1 * 1024 + 512};
    on.point(o0);
    on.point(o1);
    const Rect on_b = {(std::min)(o0[0], o1[0]) >> 10, (std::min)(o0[2], o1[2]) >> 10, (std::max)(o0[0], o1[0]) >> 10,
                       (std::max)(o0[2], o1[2]) >> 10};
    const Rect in_b = {(std::min)(c0[0], c1[0]) >> 10, (std::min)(c0[2], c1[2]) >> 10, (std::max)(c0[0], c1[0]) >> 10,
                       (std::max)(c0[2], c1[2]) >> 10};
    const auto doubled = [&](const P* p) {
        if (closes(p, 3, in_b, bx, bz)) return true;
        if (closes(p, 3, on_b, bx, bz)) return false;                      // (over its own doors)
        const int x = (p[0].x + p[1].x + p[2].x) / 3, z = (p[0].z + p[1].z + p[2].z) / 3;
        for (const P& c : common)
            if (x >= c.x - 2 && x <= c.x + 1026 && z >= c.z - 2 && z <= c.z + 1026) return true;
        return false;
    };
    for (const int r : {j.room_to, twin(j.to, j.room_to)})
        if (r >= 0) b += drop_triangles(j.to, r, doubled);
    one_light(j.from, j.room_from, j.to, j.room_to, on, Way::back(j));
    g_open |= 1u << i;
    log("stages: one hall for levels %d and %d: %zu sectors, %d and %d triangles left out", j.from, j.to, common.size(), a, b);
    return true;
}
void close_views() { g_open = 0; }

// Drawn once where nobody sees it (the picture is cleared before the next one is shown): the driver brings a stage's
// meshes and pictures to the card when they are first used, 80 ms and more, and that shall not be when she comes near.
void warm_view(int level) {
    if (!g_draw_rooms) return;
    for (const Join& j : k_joins) {
        if (j.from != level && j.to != level) continue;
        if (!images::peek(level)) return;
        begin_view();
        g_draw_rooms(static_cast<int16_t>(j.from == level ? j.room_from : j.room_to));
        reinterpret_cast<void (*)()>(g_base + RVA_FLUSH)();
        images::unpeek();
        begin_view();
        return;
    }
}

bool view_test(const char* cmd) {
    if (!strcmp(cmd, "view 0")) g_mode = 0;
    else if (!strcmp(cmd, "view 1")) g_mode = 1;
    else return false;
    log("stages: the other stage is %s; drawn %d times so far", g_mode ? "drawn" : "not drawn", g_drawn);
    return true;
}

bool view_install() {
    static const uint8_t expect[] = {0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0xBF, 0xC9};   // push r15; sub rsp, 50h; movsx ecx, cx
    void* orig = nullptr;
    if (!install_entry_hook(g_base + RVA_DRAW_ROOMS, expect, sizeof expect, 6, reinterpret_cast<void*>(&draw_rooms_hook), &orig)) {
        log("stages: DrawRooms not hooked: only one stage is drawn");
        return false;
    }
    g_draw_rooms = reinterpret_cast<DrawRooms>(orig);
    return true;
}

}  // namespace stages
}  // namespace trmod
