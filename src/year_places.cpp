// See year_places.h.
#define NOMINMAX
#include "tide_bay.h" // JOY tide
#include "year_places.h"
#include "hill.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "city_address.h"
#include "city_data.h"
#include "city_gl.h"
#include "city_rooms_data.h"

namespace trmod { namespace yearplace {
namespace {
struct WallSeg { float x0, z0, x1, z1, y0, y1; };
struct State {
    bool on = false;
    std::vector<Cell> door, window, shop;
    std::vector<Post> post;
    std::vector<WallSeg> wall;
    std::vector<std::pair<float, float>> trees;
    Hill hill; // JOY grid
    const int16_t* high = nullptr;
    const uint8_t* face = nullptr;
    int size = 0;
    kit::V3 cross{};
    bool cross_there = false;
} st;
int kind(float x, float z) {
    const int side = st.size * 4, i = int(std::floor(x / 256)), j = int(std::floor(z / 256));
    return !st.face || i < 0 || j < 0 || i >= side || j >= side ? -1 : st.face[size_t(i) * side + j];
}
}
namespace {
bool on_street(const Cell& c, float far_) {                // a road before it, nothing between
    const float ox = std::sin(c.yaw), oz = -std::cos(c.yaw);
    for (float r = 1; r < far_; r += .5f) { if (built(c.x + ox * r * 1024, c.z + oz * r * 1024)) return false; if (road(c.x + ox * r * 1024, c.z + oz * r * 1024)) return true; }
    return false;
}
}
bool open() {
    close();
    size_t nf = 0, ng = 0, nt = 0, nh = 0, ns = 0, nr = 0;
    const auto* f = static_cast<const city::Facade*>(city::section("FACD", nf));
    const auto* g = static_cast<const uint16_t*>(city::section("GRID", ng));
    const auto* t = static_cast<const city::Thing*>(city::section("THNG", nt));
    const auto* rm = static_cast<const rooms::House*>(city::section("ROOM", nr));
    st.high = static_cast<const int16_t*>(city::section("HGHT", nh));
    st.face = static_cast<const uint8_t*>(city::section("SURF", ns));
    const city::File* const file = city::file();
    if (!f || !g || !t || !st.high || !st.face || !file) return false;
    st.size = int(file->size);
    st.hill.load(*file);
    const size_t s1 = size_t(st.size) * 2 + 1, s2 = size_t(st.size) * 4;
    if (nh != s1 * s1 * 2 || ns != s2 * s2) { close(); return false; }
    nf /= sizeof(city::Facade); ng /= 2; nt /= sizeof(city::Thing); nr = rm ? nr / sizeof(rooms::House) : 0;
    std::vector<uint8_t> room_cell(ng, 0);
    for (size_t i = 0; i < nr; ++i) {
        for (uint32_t k = 0; k < rm[i].cells && rm[i].cell + k < ng; ++k) room_cell[rm[i].cell + k] = 1;
        for (uint32_t k = 0; k < rm[i].cells2 && rm[i].cell2 + k < ng; ++k) room_cell[rm[i].cell2 + k] = 1;
    }
    for (size_t i = 0; i < nf; ++i) {
        const auto& w = f[i];
        if (!w.cols || !w.rows || size_t(w.grid) + size_t(w.cols) * w.rows > ng) continue;
        const float flen = float(w.cols) * w.cell[0], fh = float(w.rows) * w.cell[1];
        st.wall.push_back({w.o[0], w.o[2], w.o[0] + w.along[0] * flen, w.o[2] + w.along[1] * flen, w.o[1], w.o[1] + fh});
        int street = -1;
        float run = 0;
        const float ox = w.along[1], oz = -w.along[0], yaw = std::atan2(ox, -oz);
        for (int r = 0; r < w.rows; ++r) for (int c = 0; c < w.cols; ++c) {
            const uint32_t gidx = w.grid + uint32_t(r) * w.cols + uint32_t(c);
            const int m = g[gidx];
            const bool door = m == 13, window = (m >= 6 && m <= 9) || (m >= 14 && m <= 20), shop = m >= 37 && m <= 42;
            if (!door && !window && !shop) continue;
            Cell q;
            const float at = (float(c) + .5f) * w.cell[0];
            q.x = w.o[0] + w.along[0] * at; q.y = w.o[1] + float(r) * w.cell[1]; q.z = w.o[2] + w.along[1] * at;
            if (street < 0 || w.cols > 6) {                    // the street in front of it
                int other;
                city::streets_at((q.x + ox * 1500) / 1024, (q.z + oz * 1500) / 1024, street, other);
            }
            if (street >= 0) city::street_distance(street, q.x / 1024, q.z / 1024, nullptr, nullptr, &run);
            q.yaw = yaw; q.module = m; q.seed = w.seed ^ (uint32_t(r) * w.cols + uint32_t(c)) * 2654435u; q.wide = w.cell[0]; q.high = w.cell[1]; q.street = street; q.along = run;
            q.custom = room_cell[gidx] != 0;
            (door ? st.door : shop ? st.shop : st.window).push_back(q);
        }
    }
    const int butter = city::prop("cross");
    st.cross_there = false;
    for (size_t i = 0; i < nt; ++i) if (butter >= 0 && int(t[i].mesh) - int(file->first_prop) == butter) { st.cross = {t[i].p[0], t[i].p[1], t[i].p[2]}; st.cross_there = true; }
    const int lamp[4] = {city::prop("lamp_tall"), city::prop("lamp_double"), city::prop("lamp_old"), city::prop("lamp_quay")}, first = int(file->first_prop);
    const int tree_p[4] = {city::prop("tree_a"), city::prop("tree_b"), city::prop("tree_c"), city::prop("tree_d")};
    for (size_t i = 0; i < nt; ++i) {
        const int mi = int(t[i].mesh) - first;
        for (int k = 0; k < 4; ++k) if (lamp[k] >= 0 && mi == lamp[k]) {
            int a, b;
            city::streets_at(t[i].p[0] / 1024, t[i].p[2] / 1024, a, b);
            st.post.push_back({t[i].p[0], t[i].p[1], t[i].p[2], float(t[i].yaw) * (6.2831853f / 65536.f), k, a});
        }
        for (int k = 0; k < 4; ++k) if (tree_p[k] >= 0 && mi == tree_p[k]) st.trees.push_back({t[i].p[0], t[i].p[2]});
    }
    std::stable_sort(st.shop.begin(), st.shop.end(), [](const Cell& a, const Cell& b) { return a.street != b.street ? a.street < b.street : a.along < b.along; });
    st.door.erase(std::remove_if(st.door.begin(), st.door.end(), [](const Cell& c) { return !on_street(c, 7); }), st.door.end());        // the back doors are nobody's business
    return st.on = true;
}
void close() { st = State(); }
const std::vector<Cell>& doors() { return st.door; }
const std::vector<Cell>& windows() { return st.window; }
const std::vector<Cell>& shops() { return st.shop; }
const std::vector<Post>& posts() { return st.post; }
bool cross(kit::V3& at) { at = st.cross; return st.cross_there; }
int sign_of(const Cell& shop) {
    const auto hash = [](uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; };        // as city_shaders.h
    return int(hash(shop.seed) % 64);
}
const Cell* named(Sign sign, float u, float v) {
    const Cell* best = nullptr;
    float d = 1e9f;
    for (const Cell& c : st.shop) if (is(c, sign)) { const float q = std::hypot(c.x / 1024 - u, c.z / 1024 - v); if (q < d) { d = q; best = &c; } }
    return best;
}
const Cell* shop_on(const char* street, int n) {
    const int s = city::street_by_name(street);
    int from = -1, k = 0;
    for (size_t i = 0; i < st.shop.size(); ++i) if (st.shop[i].street == s) { if (from < 0) from = int(i); ++k; }
    return k ? &st.shop[size_t(from + n % k)] : nullptr;
}
const Cell* near_door(float u, float v) {
    const Cell* best = nullptr;
    float d = 1e9f;
    for (const Cell& c : st.door) if (const float q = std::hypot(c.x / 1024 - u, c.z / 1024 - v); q < d) { d = q; best = &c; }
    return best;
}
const Cell* near_sill(float u, float v) {
    const Cell* best = nullptr;
    float d = 1e9f;
    for (const Cell& c : st.window) if (c.module == 14 || c.module == 15) if (const float q = std::hypot(c.x / 1024 - u, c.z / 1024 - v); q < d && on_street(c, 5.5f)) { d = q; best = &c; }
    return best;
}
float floor(float x, float z) {
    if (!st.high) return 0;
    const int side = st.size * 2 + 1;
    const float u = (std::min)((std::max)(x / 512, 0.f), float(side) - 1.001f), v = (std::min)((std::max)(z / 512, 0.f), float(side) - 1.001f);
    const int i = int(u), j = int(v);
    const float f = u - float(i), g = v - float(j);
    const auto at = [&](int a, int b) { return float(st.high[size_t(a) * side + b]); };
    const int k = kind(x, z);
    const float y = (st.hill.inside(x/512,z/512) ? st.hill.at(x,z) : (at(i, j) * (1 - f) + at(i + 1, j) * f) * (1 - g) + (at(i, j + 1) * (1 - f) + at(i + 1, j + 1) * f) * g) - (k >= 0 && (k & 8) ? 48.f : 0.f);
    // The beach, the piers, the stairs and the bridges are slabs over the sea; a bridge over a street is not its floor.
    double o[3];
    city::origin(o);
    city::Ground q;
    const bool sea = k < 0 || (k & 7) == 6;
    if (city::ground(float(x + o[0]), float(o[1] - (sea ? 1500.f : y + 450)), float(z + o[2]), q) && !q.water && q.height > (sea ? -1e6f : y)) return q.height;
    return y;
}
bool built(float x, float z) { const int k = kind(x, z); return k < 0 || (k & 16); }
bool water(float x, float z) { const int k = kind(x, z); return k >= 0 && (k & 7) == 6 && floor(x, z) < tide::sea(x,z); }
bool road(float x, float z) { const int k = kind(x, z); return k >= 0 && (k & 8); }
kit::Mat face(float yaw) {
    kit::Mat m;
    const float s = std::sin(yaw), c = std::cos(yaw);
    m.m[0][0] = c; m.m[0][1] = 0; m.m[0][2] = s;
    m.m[2][0] = s; m.m[2][1] = 0; m.m[2][2] = -c;
    return m;
}
bool along(const char* street, float s, float& u, float& v, float& du, float& dv) {
    const int i = city::street_by_name(street);
    if (i < 0) return false;
    const auto& r = city::kStreet[i];
    for (int k = 0; k + 1 < r.count; ++k) {
        const short *p = city::kStreetPoint[r.first + k], *q = city::kStreetPoint[r.first + k + 1];
        const float x = p[0] / 16.f, z = p[1] / 16.f, dx = q[0] / 16.f - x, dz = q[1] / 16.f - z, l = std::hypot(dx, dz);
        if (s <= l && l > 0) { u = x + dx * s / l; v = z + dz * s / l; du = dx / l; dv = dz / l; return true; }
        s -= l;
    }
    return false;
}
float length(const char* street) {
    const int i = city::street_by_name(street);
    float l = 0;
    if (i >= 0) for (int k = 0; k + 1 < city::kStreet[i].count; ++k) {
        const short *p = city::kStreetPoint[city::kStreet[i].first + k], *q = city::kStreetPoint[city::kStreet[i].first + k + 1];
        l += std::hypot(float(q[0] - p[0]), float(q[1] - p[1])) / 16.f;
    }
    return l;
}
std::vector<Rope> across(const char* street, float every, float high, float wide) {
    std::vector<Rope> out;
    const float l = length(street);
    const float max_r = wide * .65f * 1024.f;
    for (float s = every * .5f; s < l; s += every) {
        float u, v, du, dv;
        if (!along(street, s, u, v, du, dv)) break;
        if (u < 2.f || u > float(st.size) - 2.f || v < 2.f || v > float(st.size) - 2.f) continue;
        const float ox = u * 1024.f, oz = v * 1024.f;
        const float y = floor(ox, oz) + high;
        // Ray-intersect perpendiculars against real FACD masonry walls tall enough to anchor at height y.
        float hit[2] = {1e9f, 1e9f};
        for (int k = 0; k < 2; ++k) {
            const float rx = k ? dv : -dv, rz = k ? -du : du;
            for (const WallSeg& w : st.wall) {
                if (y < w.y0 - 60.f || y > w.y1 - 160.f) continue;
                const float sx = w.x1 - w.x0, sz = w.z1 - w.z0;
                const float det = rx * sz - rz * sx;
                if (std::fabs(det) < 1e-3f) continue;
                const float qx = w.x0 - ox, qz = w.z0 - oz;
                const float t = (qx * sz - qz * sx) / det;
                const float f = (qx * rz - qz * rx) / det;
                if (t > 1200.f && t < max_r && t < hit[k] && f >= -.02f && f <= 1.02f) hit[k] = t;
            }
        }
        if (hit[0] > max_r || hit[1] > max_r || hit[0] + hit[1] > wide * 1024.f) continue;
        const float ax = ox - dv * (hit[0] - 25.f), az = oz + du * (hit[0] - 25.f);
        const float bx = ox + dv * (hit[1] - 25.f), bz = oz - du * (hit[1] - 25.f);
        // Skip crossings where a street tree crown sits right on the banner/rope span.
        bool hits_tree = false;
        const float abx = bx - ax, abz = bz - az, ab2 = abx * abx + abz * abz;
        if (ab2 > 1.f) for (const auto& tr : st.trees) {
            const float f = (std::min)(1.f, (std::max)(0.f, ((tr.first - ax) * abx + (tr.second - az) * abz) / ab2));
            const float dx = ax + abx * f - tr.first, dz = az + abz * f - tr.second;
            if (dx * dx + dz * dz < 880.f * 880.f) { hits_tree = true; break; }
        }
        if (hits_tree) continue;
        out.push_back({{ax, y, az}, {bx, y, bz}});
    }
    return out;
}
} }
