// See year_places.h.
#define NOMINMAX
#include "year_places.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "city_address.h"
#include "city_data.h"
#include "city_gl.h"

namespace trmod { namespace yearplace {
namespace {
struct State {
    bool on = false;
    std::vector<Cell> door, window, shop;
    std::vector<Post> post;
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
    size_t nf = 0, ng = 0, nt = 0, nh = 0, ns = 0;
    const auto* f = static_cast<const city::Facade*>(city::section("FACD", nf));
    const auto* g = static_cast<const uint16_t*>(city::section("GRID", ng));
    const auto* t = static_cast<const city::Thing*>(city::section("THNG", nt));
    st.high = static_cast<const int16_t*>(city::section("HGHT", nh));
    st.face = static_cast<const uint8_t*>(city::section("SURF", ns));
    const city::File* const file = city::file();
    if (!f || !g || !t || !st.high || !st.face || !file) return false;
    st.size = int(file->size);
    const size_t s1 = size_t(st.size) * 2 + 1, s2 = size_t(st.size) * 4;
    if (nh != s1 * s1 * 2 || ns != s2 * s2) { close(); return false; }
    nf /= sizeof(city::Facade); ng /= 2; nt /= sizeof(city::Thing);
    for (size_t i = 0; i < nf; ++i) {
        const auto& w = f[i];
        if (!w.cols || !w.rows || size_t(w.grid) + size_t(w.cols) * w.rows > ng) continue;
        int street = -1;
        float run = 0;
        const float ox = w.along[1], oz = -w.along[0], yaw = std::atan2(ox, -oz);
        for (int r = 0; r < w.rows; ++r) for (int c = 0; c < w.cols; ++c) {
            const int m = g[w.grid + uint32_t(r) * w.cols + uint32_t(c)];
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
            (door ? st.door : shop ? st.shop : st.window).push_back(q);
        }
    }
    const int butter = city::prop("cross");
    st.cross_there = false;
    for (size_t i = 0; i < nt; ++i) if (butter >= 0 && int(t[i].mesh) - int(file->first_prop) == butter) { st.cross = {t[i].p[0], t[i].p[1], t[i].p[2]}; st.cross_there = true; }
    const int lamp[4] = {city::prop("lamp_tall"), city::prop("lamp_double"), city::prop("lamp_old"), city::prop("lamp_quay")}, first = int(file->first_prop);
    for (size_t i = 0; i < nt; ++i) for (int k = 0; k < 4; ++k) if (lamp[k] >= 0 && int(t[i].mesh) - first == lamp[k]) {
        int a, b;
        city::streets_at(t[i].p[0] / 1024, t[i].p[2] / 1024, a, b);
        st.post.push_back({t[i].p[0], t[i].p[1], t[i].p[2], float(t[i].yaw) * (6.2831853f / 65536.f), k, a});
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
    const float y = (at(i, j) * (1 - f) + at(i + 1, j) * f) * (1 - g) + (at(i, j + 1) * (1 - f) + at(i + 1, j + 1) * f) * g - (k >= 0 && (k & 8) ? 48.f : 0.f);
    // The beach, the piers, the stairs and the bridges are slabs over the sea; a bridge over a street is not its floor.
    double o[3];
    city::origin(o);
    city::Ground q;
    const bool sea = k < 0 || (k & 7) == 6;
    if (city::ground(float(x + o[0]), float(o[1] - (sea ? 1500.f : y + 450)), float(z + o[2]), q) && !q.water && q.height > (sea ? -1e6f : y)) return q.height;
    return y;
}
bool built(float x, float z) { const int k = kind(x, z); return k < 0 || (k & 16); }
bool water(float x, float z) { const int k = kind(x, z); return k >= 0 && (k & 7) == 6 && floor(x, z) < city::kWater; }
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
    for (float s = every * .5f; s < l; s += every) {
        float u, v, du, dv;
        if (!along(street, s, u, v, du, dv)) break;
        float d[2] = {-1, -1};
        for (int k = 0; k < 2; ++k) {
            const float nx = k ? dv : -dv, nz = k ? -du : du;
            for (float r = .5f; r < wide * .7f; r += .125f) if (built((u + nx * r) * 1024, (v + nz * r) * 1024)) { d[k] = r - .06f; break; }
        }
        if (d[0] < 0 || d[1] < 0 || d[0] + d[1] > wide) continue;
        const float y = floor(u * 1024, v * 1024) + high;
        out.push_back({{(u - dv * d[0]) * 1024, y, (v + du * d[0]) * 1024}, {(u + dv * d[1]) * 1024, y, (v - du * d[1]) * 1024}});
    }
    return out;
}
} }
