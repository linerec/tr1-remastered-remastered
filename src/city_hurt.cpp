// See city_hurt.h.
#include "city_hurt.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace trmod { namespace city {
namespace {
std::mutex gate;
std::unordered_map<int, Hurt> all;
std::vector<HurtRow> rows;
}

void hurt_dent(int thing, const Dent& d) {
    if (thing < 0 || !(d.depth > 0) || !(d.reach > 0)) return;
    const std::lock_guard<std::mutex> hold(gate);
    Hurt& h = all[thing];
    int k = -1, least = 0;
    for (int i = 0; i < h.dents; ++i) {
        const Dent& o = h.dent[i];
        const float x = o.at[0] - d.at[0], y = o.at[1] - d.at[1], z = o.at[2] - d.at[2];
        if (std::sqrt(x * x + y * y + z * z) < (std::min)(o.reach, d.reach) * .5f && (o.reach < 40) == (d.reach < 40)) k = i;
        if (o.depth < h.dent[least].depth) least = i;
    }
    if (k >= 0) { if (d.depth > h.dent[k].depth) h.dent[k] = d; return; }
    if (h.dents < kDents) h.dent[h.dents++] = d;
    else if (d.depth > h.dent[least].depth) h.dent[least] = d;
}
uint32_t hurt_break(int thing, uint32_t bits) {
    if (thing < 0 || !bits) return 0;
    const std::lock_guard<std::mutex> hold(gate);
    uint32_t& b = all[thing].broken;
    const uint32_t fresh = bits & ~b;
    b |= bits;
    return fresh;
}
bool hurt(int thing, Hurt& out) {
    const std::lock_guard<std::mutex> hold(gate);
    const auto k = all.find(thing);
    if (k == all.end()) return false;
    out = k->second;
    return true;
}
void hurt_clear() {
    const std::lock_guard<std::mutex> hold(gate);
    all.clear();
}
void hurt_forget(int thing) {
    const std::lock_guard<std::mutex> hold(gate);
    all.erase(thing);
}

void hurt_rows_begin() { rows.clear(); }
unsigned hurt_row(const Hurt& h, const float at[3], float split) {
    if (rows.size() >= size_t(kHurtRows)) return 0;
    HurtRow r = {};
    for (int k = 0; k < 3; ++k) r.at[k] = at[k];
    r.split = split;
    r.broken = h.broken;
    r.dents = uint32_t(h.dents);
    for (int i = 0; i < h.dents; ++i) {
        const Dent& d = h.dent[i];
        for (int k = 0; k < 3; ++k) { r.dent[i][k] = d.at[k]; r.way[i][k] = d.way[k]; }
        r.dent[i][3] = d.reach; r.way[i][3] = d.depth;
    }
    rows.push_back(r);
    return unsigned(rows.size());
}
const HurtRow* hurt_rows(unsigned& n) { n = unsigned(rows.size()); return rows.data(); }
} }
