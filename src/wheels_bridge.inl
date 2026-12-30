// JOY wheels. Ways that leave the ground: footbridges with their stairs and ramps. The city file says for every
// point of such a way how high it is and how much room there is beside it (WALT, laras_home/city/fit_j_bridge.py).
// A ramp may lie above itself: so the place on it is looked for only near where he is on his way.
#pragma once
namespace trmod { namespace walkbridge {
struct Alt { uint32_t way, step; float y, half; };
static_assert(sizeof(Alt) == 16, "WALT");
struct Point { float x, z, y, half, s; };
struct Span { uint32_t first, count; };
inline std::vector<Point> points;
inline std::vector<Span> spans;
inline std::vector<int> by_way;
inline const traffic::Net* owner = nullptr;
constexpr float kBody = .27f * traffic::kMetre;             // half of him between the rails

// False: the rows are of another town than the ways.
inline bool bind(const traffic::Net& n, const city::File& f) {
    owner = &n;
    points.clear();
    spans.clear();
    by_way.assign(n.ways.n, -1);
    size_t count = 0;
    const auto* p = f.get<Alt>("WALT", count);
    for (size_t i = 0; i < count;) {
        const uint32_t way = p[i].way;
        size_t e = i;
        while (e < count && p[e].way == way && p[e].step == e - i) ++e;
        if (e == i || way >= n.ways.n || n.ways[way].count != e - i || e - i < 2) return false;
        Span span = {uint32_t(points.size()), uint32_t(e - i)};
        float s = 0;
        for (size_t k = i; k < e; ++k) {
            const auto& q = n.steps[n.ways[way].first + k - i];
            const Point a = {q.x * 8.f, q.z * 8.f, p[k].y, p[k].half, 0};
            if (k > i) s += hypotf(a.x - points.back().x, a.z - points.back().z);
            points.push_back(a);
            points.back().s = s;
        }
        by_way[way] = int(spans.size());
        spans.push_back(span);
        i = e;
    }
    return true;
}

inline const Span* on(const traffic::Net& n, unsigned way) {
    return owner == &n && way < by_way.size() && by_way[way] >= 0 ? &spans[by_way[way]] : nullptr;
}

struct Hit { float x, z, y, room, d; };
inline Hit nearest(const Span& span, float s, float x, float z) {
    constexpr float reach = 2.5f * traffic::kMetre;
    const Point* p = &points[span.first];
    Hit best = {x, z, 0, 0, 1e12f};
    s = traffic::clampf(s, 0, p[span.count - 1].s);
    for (uint32_t i = 0; i + 1 < span.count; ++i) {
        const Point &a = p[i], &b = p[i + 1];
        if (b.s < s - reach) continue;
        if (a.s > s + reach) break;
        const float dx = b.x - a.x, dz = b.z - a.z;
        const float t = traffic::clampf(((x - a.x) * dx + (z - a.z) * dz) / fmaxf(1, dx * dx + dz * dz), 0, 1);
        const float px = a.x + t * dx, pz = a.z + t * dz, d = hypotf(x - px, z - pz);
        if (d < best.d) best = {px, pz, a.y + (b.y - a.y) * t, fmaxf(40, a.half + (b.half - a.half) * t - kBody), d};
    }
    return best;
}
inline float height(const Span& span, float s, float x, float z, float base) {
    const Hit h = nearest(span, s, x, z);
    return h.d < 1e11f ? fmaxf(base, h.y) : base;
}
// Shown is the body between the two rails.
inline float keep(const Span& span, float s, float& x, float& z, float base) {
    const Hit h = nearest(span, s, x, z);
    if (h.d >= 1e11f) return base;
    if (h.d > h.room) { x = h.x + (x - h.x) * h.room / h.d; z = h.z + (z - h.z) * h.room / h.d; }
    return fmaxf(base, h.y);
}
// One above the other, on two turns of a ramp or on the bridge and below it: they do not meet.
inline bool apart(const traffic::Net& n, unsigned a, float ya, unsigned b, float yb) {
    return fabsf(ya - yb) > 650 && (on(n, a) || on(n, b));
}
} }
