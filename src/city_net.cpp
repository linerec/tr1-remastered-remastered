// Checks and indexes the networks in the city file. See city_net.h.
#include "city_net.h"
#include "city_prom.h"
#include <algorithm>

namespace trmod { namespace traffic {
namespace {
template<class T> bool take(const city::File& f, const char* tag, Span<T>& out) {
    size_t n = 0;
    out.at = f.get<T>(tag, n);
    out.n = uint32_t(n);
    return out.at != nullptr;
}
bool within(uint64_t first, uint64_t n, uint64_t total) { return first <= total && n <= total - first; }
constexpr float kAmber = 3.f, kClear = 2.f;
}

bool Net::bind(const city::File& f, std::string& why) {
    why = "no traffic in this city file";
    if (!(take(f, "TLAN", lanes) && take(f, "TPNT", points) && take(f, "TLNK", links) && take(f, "TCNF", conflicts) &&
          take(f, "TJCT", joints) && take(f, "TXNG", crossings) && take(f, "TXLN", covers) &&
          take(f, "TXOF", cover_of) && take(f, "TBUS", routes) && take(f, "TRTE", chains) && take(f, "TSTP", stops) &&
          take(f, "TBAY", bays) && take(f, "WNOD", nodes) && take(f, "WLNK", node_ways) && take(f, "WWAY", ways) &&
          take(f, "WPNT", steps) && take(f, "WPLC", places)))
        return false;
    size_t nh = 0, ns = 0;
    high_ = f.get<int16_t>("HGHT", nh);
    face_ = f.get<uint8_t>("SURF", ns);
    side_ = int(f.size) * 2 + 1;
    cells_ = int(f.size) * 4;
    if (!take(f, "TEND", ends) || !take(f, "TTIM", times)) { ends = {}; times = {}; }
    size_t np = 0;
    const Slope* const plat = f.get<Slope>("PLAT", np);
    take(f, "LFHT", decks);
    take(f, "LFMS", front_mesh);
    down_.clear();
    for (size_t i = 0; i < np; ++i) if ((std::max)(plat[i].a[2], plat[i].b[2]) < 200.f && plat[i].thick > 1e5f) down_.push_back(plat[i]);
    why = "damaged traffic";
    if (!hill_.load(f) || !high_ || !face_ || nh != size_t(side_) * side_ || ns != size_t(cells_) * cells_ || lanes.n > 32000 ||
        ways.n > 32000 || places.n > 65000)
        return false;
    // Every number that is used as an index, once.
    const auto lane_ok = [&](int k) { return k >= -1 && k < int(lanes.n); };
    for (const Lane& l : lanes) {
        if (l.count < 2 || !within(l.first, l.count, points.n) || !within(l.next, l.nnext, links.n) ||
            !within(l.conf, l.nconf, conflicts.n) || !within(l.cross, l.ncross, cover_of.n) || !lane_ok(l.left) ||
            !lane_ok(l.right) || !lane_ok(l.facing) || l.joint < 0 || l.joint >= int(joints.n) || !(l.length > 1.f) ||
            !(l.speed > 1.f))
            return false;
        if (!l.nnext && !(l.flags & Leaves)) return false;
    }
    for (uint16_t k : links) if (k >= lanes.n) return false;
    for (uint16_t k : cover_of) if (k >= covers.n) return false;
    for (const Conflict& c : conflicts) if (c.other >= lanes.n) return false;
    for (const Cover& c : covers) if (c.lane >= lanes.n) return false;
    for (const Crossing& c : crossings)
        if (!within(c.first, c.count, covers.n) || c.joint >= int(joints.n) || c.way >= int(ways.n)) return false;
    for (const Joint& j : joints) if (j.stages > 5) return false;
    for (const Route& r : routes)
        for (int k = 0; k < 2; ++k) {
            if (!r.nlanes[k] || !within(r.lanes[k], r.nlanes[k], chains.n) ||
                !within(r.stops[k], r.nstops[k], chains.n))
                return false;
            for (int i = 0; i < r.nlanes[k]; ++i) if (chains[r.lanes[k] + i] >= lanes.n) return false;
            for (int i = 0; i < r.nstops[k]; ++i) if (chains[r.stops[k] + i] >= stops.n) return false;
        }
    for (const Stop& s : stops) if (s.lane >= lanes.n || s.place >= places.n && s.place != kNowhere) return false;
    for (const End& e : ends) if (e.lane >= lanes.n || e.kind >= Ends) return false;
    for (const Times& t : times) if (t.route >= routes.n || t.leg > 1 || !(t.every > 1) || !t.buses) return false;
    for (const Bay& b : bays) if (b.lane >= lanes.n) return false;
    for (const Node& n : nodes) if (!within(n.first, n.count, node_ways.n)) return false;
    for (uint16_t k : node_ways) if (k >= ways.n) return false;
    for (const Way& w : ways)
        if (w.a >= nodes.n || w.b >= nodes.n || w.count < 2 || !within(w.first, w.count, steps.n) ||
            w.crossing >= int(crossings.n))
            return false;
    for (const Place& p : places) if (p.way >= ways.n || p.kind >= PlaceKinds || p.zone >= Zones) return false;

    // Written for a town in which 50 km/h was fast. She is no longer stuck behind them, and they still stop at every zebra.
    brisk.assign(lanes.at, lanes.at + lanes.n);
    for (Lane& l : brisk) if (l.kind == Road || l.kind == Turn) l.speed *= l.kind == Road ? 1.14f : 1.05f;
    lanes.at = brisk.data();

    along.assign(points.n, 0.f);
    pace.assign(points.n, 1e9f);
    middle.assign(lanes.n, 0.f);
    apart.assign(lanes.n, 0.f);
    for (uint32_t i = 0; i < lanes.n; ++i) {
        const Lane& l = lanes[i];
        const Point* p = points.at + l.first;
        float* s = along.data() + l.first;
        float* v = pace.data() + l.first;
        for (int k = 1; k < l.count; ++k) s[k] = s[k - 1] + hypotf(p[k].x - p[k - 1].x, p[k].z - p[k - 1].z);
        const float scale = l.length / s[l.count - 1];
        for (int k = 1; k < l.count; ++k) s[k] *= scale;
        // As fast as the bend allows: 2.3 m/s2 sideways; out on the A37 3.6, which is 66 km/h round the hill. In a turn in the road, a stop at every change of gear.
        const float side = l.flags & Country && !(l.flags & Yard) ? 3.6f : 2.3f;
        for (int k = 0; k < l.count; ++k) {
            const int a = (std::max)(k - 1, 0), b = (std::min)(k + 1, l.count - 1);
            const float bend = fabsf(turn_to(p[a].yaw, p[b].yaw)) / (std::max)(s[b] - s[a], 60.f);
            v[k] = (std::min)(l.speed, sqrtf(side * kMetre / (std::max)(bend, 1e-6f)));
            // Over the ridge one sees 52 metres: 40 miles, as the board says.
            if (l.flags & Country && p[k].z > (391 - 488) * kBlock && p[k].z < (449 - 488) * kBlock) v[k] = (std::min)(v[k], 18.f * kMetre);
            if (l.kind == About && k && k + 1 < l.count) {
                const auto ahead = [&](int q) {
                    return (p[q + 1].x - p[q].x) * sinf(p[q].yaw) + (p[q + 1].z - p[q].z) * cosf(p[q].yaw) > 0;
                };
                v[k] = ahead(k) != ahead(k - 1) ? 90.f : l.speed;
            }
        }
        for (int k = l.count - 2; k >= 0; --k)
            v[k] = (std::min)(v[k], sqrtf(v[k + 1] * v[k + 1] + 2 * 1.5f * kMetre * (s[k + 1] - s[k])));
    }
    // Who leads into a lane.
    from_first.assign(lanes.n + 1, 0);
    for (const Lane& l : lanes) for (int k = 0; k < l.nnext; ++k) ++from_first[links[l.next + k] + 1];
    for (uint32_t i = 0; i < lanes.n; ++i) from_first[i + 1] += from_first[i];
    from.assign(from_first.back(), 0);
    std::vector<uint32_t> at(from_first.begin(), from_first.end() - 1);
    for (uint32_t i = 0; i < lanes.n; ++i)
        for (int k = 0; k < lanes[i].nnext; ++k) from[at[links[lanes[i].next + k]]++] = uint16_t(i);
    // Bays along a lane, in order.
    bay_first.assign(lanes.n + 1, 0);
    for (const Bay& b : bays) ++bay_first[b.lane + 1];
    for (uint32_t i = 0; i < lanes.n; ++i) bay_first[i + 1] += bay_first[i];
    bay_of.resize(bays.n);
    at.assign(bay_first.begin(), bay_first.end() - 1);
    for (uint32_t i = 0; i < bays.n; ++i) bay_of[at[bays[i].lane]++] = uint16_t(i);
    cover_cross.assign(covers.n, 0);
    for (uint32_t i = 0; i < crossings.n; ++i)
        for (int k = 0; k < crossings[i].count; ++k) cover_cross[crossings[i].first + k] = uint16_t(i);
    for (uint32_t i = 0; i < lanes.n; ++i) {
        const Lane& l = lanes[i];
        middle[i] = l.over;
        uint32_t h = 0;
        const Spot q = this->at(i, l.length * .5f, h);
        float side = 0;
        if (l.left >= 0 || l.right >= 0) {
            nearest(uint32_t(l.left >= 0 ? l.left : l.right), q.x, q.z, side);
            apart[i] = fabsf(side);
        }
        if (l.facing < 0) continue;
        nearest(uint32_t(l.facing), q.x, q.z, side);
        middle[i] = (std::min)(l.over, fabsf(side) * .5f);
    }
    way_along_first.resize(ways.n);
    uint32_t total_steps = 0;
    for (uint32_t i = 0; i < ways.n; ++i) {
        way_along_first[i] = total_steps;
        total_steps += ways[i].count;
    }
    step_along.assign(total_steps, 0.f);
    for (uint32_t i = 0; i < ways.n; ++i) {
        const Way& w = ways[i];
        const Step* p = steps.at + w.first;
        float* s = step_along.data() + way_along_first[i];
        s[0] = 0.f;
        for (int k = 1; k < w.count; ++k)
            s[k] = (k == 1 ? 0.f : s[k - 1]) + 8.f * hypotf(float(p[k].x) - p[k - 1].x, float(p[k].z) - p[k - 1].z);
        const float scale = w.length / (std::max)(s[w.count - 1], 1.f);
        for (int k = 1; k < w.count; ++k) s[k] *= scale;
    }
    cross.assign(crossings.n, CrossBoard{});
    halt.assign(stops.n, StopBoard{});
    lamps.assign(joints.n, Lamps{});
    for (uint32_t i = 0; i < joints.n; ++i) lamps[i].t = float(i * 37 % 20);
    clock = 0;
    why.clear();
    return true;
}

Spot Net::at(uint32_t lane, float s, uint32_t& hint) const {
    const Lane& l = lanes[lane];
    const Point* p = points.at + l.first;
    const float* a = along.data() + l.first;
    uint32_t k = hint < uint32_t(l.count - 1) ? hint : 0;
    while (k && s < a[k]) --k;
    while (k + 2 < l.count && s >= a[k + 1]) ++k;
    hint = k;
    const float t = clampf((s - a[k]) / (std::max)(a[k + 1] - a[k], .01f), -4.f, 5.f);
    const float u = clampf(t, 0.f, 1.f);
    return {p[k].x + (p[k + 1].x - p[k].x) * t, p[k].z + (p[k + 1].z - p[k].z) * t,
            p[k].yaw + (p[k + 1].yaw - p[k].yaw) * u};
}
float Net::pace_at(uint32_t lane, float s, uint32_t k) const {
    const Lane& l = lanes[lane];
    if (k + 1 >= l.count) k = 0;
    const float* a = along.data() + l.first;
    const float* v = pace.data() + l.first;
    const float t = clampf((s - a[k]) / (std::max)(a[k + 1] - a[k], .01f), 0.f, 1.f);
    return v[k] + (v[k + 1] - v[k]) * t;
}
float Net::nearest(uint32_t lane, float x, float z, float& side) const {
    const Lane& l = lanes[lane];
    const Point* p = points.at + l.first;
    const float* a = along.data() + l.first;
    float best = 1e30f, s = 0;
    for (int k = 0; k + 1 < l.count; ++k) {
        const float dx = p[k + 1].x - p[k].x, dz = p[k + 1].z - p[k].z, n = (std::max)(dx * dx + dz * dz, 1e-3f);
        const float t = clampf(((x - p[k].x) * dx + (z - p[k].z) * dz) / n, 0.f, 1.f);
        const float ex = x - p[k].x - dx * t, ez = z - p[k].z - dz * t, d = ex * ex + ez * ez;
        if (d >= best) continue;
        best = d;
        s = a[k] + (a[k + 1] - a[k]) * t;
        side = (ez * dx - ex * dz) / sqrtf(n);              // left of north is west
    }
    return s;
}
Spot Net::walk(uint32_t way, float s, float d, float& left, float& right) const {
    const Way& w = ways[way];
    const Step* p = steps.at + w.first;
    const float* a = step_along.data() + way_along_first[way];
    int lo = 0, hi = w.count - 1;
    while (hi - lo > 1) {
        const int m = (lo + hi) / 2;
        (a[m] <= s ? lo : hi) = m;
    }
    const float base = lo == 0 ? 0.f : a[lo];
    const float t = clampf((s - base) / (std::max)(a[hi] - base, .01f), 0.f, 1.f);
    const float x0 = p[lo].x * 8.f, z0 = p[lo].z * 8.f, dx = p[hi].x * 8.f - x0, dz = p[hi].z * 8.f - z0,
                n = (std::max)(hypotf(dx, dz), .01f);
    left = p[lo].left + (float(p[hi].left) - p[lo].left) * t;
    right = p[lo].right + (float(p[hi].right) - p[lo].right) * t;
    return {x0 + dx * t - dz / n * d, z0 + dz * t + dx / n * d, atan2f(dx, dz)};
}

float Net::height(float x, float z) const {
    #include "city_front_floor.inl"
    if (z < 0 && land) {                // the downs, and the road on top of them that comes from the city
        float up = 0;
        bool any = country::height(*land, x + kWest, z + kSouth, up);
        for (const Slope& p : down_) {
            const float dx = p.b[0] - p.a[0], dz = p.b[2] - p.a[2], l2 = dx * dx + dz * dz, rx = x - p.a[0], rz = z - p.a[2],
                        t = (rx * dx + rz * dz) / (std::max)(l2, 1.f), side = rx * dz - rz * dx;
            if (t < 0 || t > 1 || side * side > p.half * p.half * l2) continue;
            const float top = p.a[1] + (p.b[1] - p.a[1]) * t;
            up = any ? (std::max)(up, top) : top;
            any = true;
        }
        if (any) return up;
    }
    if (hill_.inside(x/512,z/512)) return hill_.at(x,z); // JOY grid
    const float u = clampf(x / 512.f, 0.f, side_ - 1.001f), v = clampf(z / 512.f, 0.f, side_ - 1.001f);
    const int i = int(u), j = int(v);
    const float f = u - i, g = v - j;
    const int16_t* a = high_ + size_t(i) * side_ + j;
    const int16_t* b = a + side_;
    return (a[0] * (1 - f) + b[0] * f) * (1 - g) + (a[1] * (1 - f) + b[1] * f) * g;
}
int Net::lies(float x, float z) const {
    const int i = int(floorf(x / 256.f)), j = int(floorf(z / 256.f));
    return i < 0 || j < 0 || i >= cells_ || j >= cells_ ? -1 : face_[size_t(i) * cells_ + j];
}
bool Net::sees(float x, float z, float tx, float tz) const {
    const float dx = tx - x, dz = tz - z, n = hypotf(dx, dz);
    if (land && (z < 0 || tz < 0)) {    // hills: a car's roof seen from a camera behind her
        const int k = (std::min)(int(n / 1500.f), 160);
        const float a = height(x, z) + 800.f, b = height(tx, tz) + 700.f;
        for (int i = 1; i < k; ++i) {
            const float t = float(i) / k, px = x + dx * t, pz = z + dz * t;
            if (pz < 0 && height(px, pz) > a + (b - a) * t) return false;
        }
    }
    const bool hills=hill_.inside(x/512,z/512) || hill_.inside(tx/512,tz/512);
    const float ha=hills ? height(x,z)+800 : 0, hb=hills ? height(tx,tz)+700 : 0;
    const int m = int(n / 480.f);
    for (int k = 1; k < m; ++k) {
        if (hills && height(x+dx*k/m,z+dz*k/m)>ha+(hb-ha)*k/m) return false;
        const int s = lies(x + dx * k / m, z + dz * k / m);
        if (s >= 0 && s & 16) return false;
    }
    return true;
}

Aspect Net::aspect(int joint, int stage) const {
    const Joint& j = joints[joint];
    if (j.kind != Lights) return Green;
    const Lamps& l = lamps[joint];
    if (stage == l.stage && l.part == Going) return Green;
    if (stage == l.stage && l.part == Closing) return Amber;
    // Red and amber together belong to the time the others need to clear.
    const float left = l.part == Clearing ? kClear - l.t : l.part == Emptying ? j.clear - l.t : 99.f;
    return stage == l.next && left < 2.f && !(l.part == Clearing && l.walk) ? RedAmber : Red;
}
bool Net::walkers_go(int joint, float need) const {
    const Joint& j = joints[joint];
    if (j.kind != Lights) return true;
    const Lamps& l = lamps[joint];
    return l.part == Walking && l.t >= .3f && l.t + need < j.walk + j.clear;
}
void Net::run_lights(float dt) {
    for (uint32_t i = 0; i < crossings.n; ++i) {
        const Crossing& x = crossings[i];
        if (x.kind == LightsX && x.joint >= 0 && cross[i].waiting && lamps[x.joint].part != Walking)
            lamps[x.joint].people = true;
    }
    for (uint32_t i = 0; i < joints.n; ++i) {
        const Joint& j = joints[i];
        if (j.kind != Lights || !j.stages) continue;
        Lamps& l = lamps[i];
        if (j.pad == prom::crossing) {
            if (prom::button.exchange(false) && l.part != Walking) l.people = true;
            prom::lamps.store(unsigned(aspect(int(i),0)) | (l.part == Walking ? 4u : 0u) |
                (l.people ? 8u : 0u) | (l.part == Emptying && l.t < j.clear-2.f ? 16u : 0u));
        }
        l.t += dt;
        l.quiet += dt;
        l.pressed = l.people ? l.pressed + dt : 0.f;
        const uint8_t others = uint8_t(l.calls & ~(1u << l.stage));
        const auto after = [&](int from) {
            for (int k = 1; k <= j.stages; ++k)
                if (l.calls >> ((from + k) % j.stages) & 1) return uint8_t((from + k) % j.stages);
            return uint8_t((from + 1) % j.stages);
        };
        const auto enter = [&](uint8_t part) { l.part = part; l.t = 0; };
        const auto open = [&] {
            l.stage = l.next;
            l.calls &= uint8_t(~(1u << l.stage));
            l.quiet = 0;
            enter(Going);
        };
        switch (l.part) {
        case Going:
            // Long enough, and either the stream has a hole in it or the others have waited their time.
            if ((others || l.people) && l.t > 8 && (l.quiet > 4.6f || l.t > j.green[l.stage])) {
                l.next = others ? after(l.stage) : l.stage;
                enter(Closing);
            }
            break;
        case Closing:
            if (l.t < kAmber) break;
            // Walkers once a round, when it begins again, or when they have stood there for long.
            l.walk = l.people && (l.next <= l.stage || l.pressed > 32);
            enter(Clearing);
            break;
        case Clearing:
            if (l.t < kClear) break;
            if (l.walk) { l.people = l.walk = false; l.pressed = 0; enter(Walking); }
            else open();
            break;
        case Walking: if (l.t >= j.walk) enter(Emptying); break;
        default: if (l.t >= j.clear) open(); break;
        }
    }
}
} }
