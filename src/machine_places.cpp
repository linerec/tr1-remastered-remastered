// See machine_places.h.
#define NOMINMAX
#include "machine_places.h"

#include <algorithm>
#include <cmath>

#include "city_address.h"
#include "city_data.h"
#include "city_gl.h"

namespace trmod { namespace places {
namespace {
// Facing (dx, dz): local +z looks there.
float facing(float dx, float dz) { return std::atan2(dx, -dz); }
struct Wall { float x, y, z, ox, oz, length; const city::Facade* f; };
Wall middle(const city::Facade& f, float at) {
    return {
        f.o[0] + f.along[0] * at, f.o[1], f.o[2] + f.along[1] * at, f.along[1], -f.along[0], f.cols * f.cell[0], &f};
}
}
Found find() {
    Found out;
    size_t n = 0, bytes = 0;
    const auto* t = static_cast<const city::Thing*>(city::section("THNG", bytes));
    n = bytes / sizeof(city::Thing);
    const int kind = city::prop("phone_box");
    for (size_t i = 0; t && kind >= 0 && i < n; ++i) {
        city::Moving m;
        if (!city::thing(unsigned(i), m) || int(m.mesh) != kind) continue;
        out.box.push_back({t[i].p[0], t[i].p[1], t[i].p[2], float(t[i].yaw) * (6.2831853f / 65536.f)});
        out.row.push_back(unsigned(i));
    }
    // Numbered from the south-west, street by street: by squares, so that a small change elsewhere moves nobody's
    // number.
    std::vector<size_t> order(out.box.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const auto &p = out.box[a], &q = out.box[b];
        return p.x != q.x ? p.x < q.x : p.z < q.z;
    });
    Found s = out;
    for (size_t i = 0; i < order.size(); ++i) { s.box[i] = out.box[order[i]]; s.row[i] = out.row[order[i]]; }
    out = s;

    // The shop: the ground floor on Cheap Street nearest to where number 14 ought to be. The lodging: a house on
    // Bankside whose door and window stand side by side.
    size_t nf = 0, ng = 0, nk = 0;
    const auto* f = static_cast<const city::Facade*>(city::section("FACD", nf));
    const auto* g = static_cast<const uint16_t*>(city::section("GRID", ng));
    const auto* key = static_cast<const float*>(city::section("KEYS", nk));
    nf /= sizeof(city::Facade); ng /= 2; nk /= 4;
    const int cheap = city::street_by_name("Cheap Street"), bank = city::street_by_name("Bankside");
    const int first_shop = key && nk > 5 ? int(key[5]) : 0;
    float best_shop = 1e9f, best_room = 1e9f;
    for (size_t i = 0; f && g && i < nf; ++i) {
        const auto& w = f[i];
        if (!w.cols || !w.rows || size_t(w.grid) + w.cols > ng || w.cell[1] < 1300) continue;
        const float length = w.cols * w.cell[0];
        const Wall m = middle(w, length * .5f);
        const float x = m.x / 1024, z = m.z / 1024;
        if (length > 1800 && cheap >= 0) {
            bool shop = first_shop > 0;
            for (int c = 0; c < w.cols; ++c)
                shop = shop && g[w.grid + uint32_t(c)] != 0xFFFF && g[w.grid + uint32_t(c)] >= 37 &&
                       g[w.grid + uint32_t(c)] < 49;
            const float d = city::street_distance(cheap, x, z),
                        on = city::street_distance(cheap, x + m.ox * 2, z + m.oz * 2);
            const float want = std::hypot(x - 228.5f, z - 296.6f);
            if (shop && d < 5 && on < d && want < best_shop) {
                best_shop = want;
                out.shop = {m.x, m.y, m.z, facing(m.ox, m.oz)};
                out.shop_there = true;
            }
        }
        if (bank >= 0) for (int c = 0; c + 1 < w.cols; ++c) {
            const int a = g[w.grid + uint32_t(c)], b = g[w.grid + uint32_t(c) + 1];
            if (!((a == 13 && b == 14) || (a == 14 && b == 13))) continue;
            const float d = city::street_distance(bank, x, z),
                        on = city::street_distance(bank, x + m.ox * 2, z + m.oz * 2);
            const float want = std::hypot(x - 183.6f, z - 225.7f);
            if (d > 6 || on > d || want >= best_room) continue;
            best_room = want;
            const Wall window = middle(w, w.cell[0] * (float(a == 14 ? c : c + 1) + .5f)),
                       door = middle(w, w.cell[0] * (float(a == 13 ? c : c + 1) + .5f));
            // The room's own axes: its window at -z looks out, so +z looks into the house.
            out.room = {double(window.x) - window.ox * 620., double(window.y), double(window.z) - window.oz * 620.,
                facing(-window.ox, -window.oz)};
            out.door = {door.x, door.y, door.z, facing(door.ox, door.oz)};
            out.room_there = true;
        }
    }
    // Name plates at the mouths of the streets, on the right-hand pavement, readable from the road they leave.
    for (int i = 0; i < city::kStreets; ++i) {
        const auto& st = city::kStreet[i];
        if (st.bare || st.count < 2) continue;
        for (int end = 0; end < 2; ++end) {
            const short* a = city::kStreetPoint[st.first + (end ? st.count - 1 : 0)];
            const short* b = city::kStreetPoint[st.first + (end ? st.count - 2 : 1)];
            float dx = float(b[0] - a[0]), dz = float(b[1] - a[1]);
            const float l = std::hypot(dx, dz);
            if (l < 1) continue;
            dx /= l; dz /= l;
            // Past the kerb of the road it opens into.
            float x = 0, z = 0, in = 2.2f;
            const float side = st.width / 16.f - .42f;
            for (; in < 9; in += .5f) {
                x = a[0] / 16.f + dx * in + dz * side; z = a[1] / 16.f + dz * in - dx * side;
                bool clear = true;
                for (int k = 0; k < city::kStreets && clear; ++k)
                    if (k != i) clear = city::street_distance(k, x, z) > city::kStreet[k].width / 16.f + .25f;
                if (clear) break;
            }
            if (in >= 9 || x < 1 || z < 1 || x > 510 || z > 510) continue;
            out.plate.push_back({{x * 1024., 0, z * 1024., facing(-dx, -dz)}, i});
        }
    }
    return out;
}
} }
