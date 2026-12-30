// The city from above: everything upright in it as convex outlines with a foot and a top. Houses, garden walls, quays
// and the parts of props all fit that, so whoever walks or drives is answered here exactly, whatever Jolt has loaded.
// City units: x east, y up, z north, 1024 to a block. Outlines run counter-clockwise in x and z.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace cityphys { namespace walls {

constexpr int kCorners = 10;
constexpr float kHidden = 1e9f, kCell = 4096.f;

struct Outline {                        // a piece in the coordinates of whoever asks
    float x[kCorners], z[kCorners];
    float nx[kCorners], nz[kCorners];   // outward normal of the edge that starts at each corner
    float cover[kCorners];              // below this height something else hides the edge
    float bare[kCorners] = {-1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f};    // and below this one it is free again: the neighbour is an arch
    bool seen(int k, float y) const { return cover[k] <= y || y < bare[k]; }
    float r, low, high;                 // r: a circle round the only corner
    int n, index;
    uint8_t kind, matter;
};
struct Hit { float t = 2, nx = 0, nz = 0; int i = -1; };

inline void normals(Outline& o) {
    for (int i = 0; i < o.n; ++i) {
        const int j = i + 1 < o.n ? i + 1 : 0;
        const float dx = o.x[j] - o.x[i], dz = o.z[j] - o.z[i], l = (std::max)(sqrtf(dx * dx + dz * dz), 1e-6f);
        o.nx[i] = dz / l;
        o.nz[i] = -dx / l;
    }
}
// The hull of points seen from above. False when there is nothing to stand in the way.
inline bool hull(const float* px, const float* pz, int n, Outline& o) {
    int id[16], h[34], k = 0;
    n = (std::min)(n, 16);
    for (int i = 0; i < n; ++i) id[i] = i;
    std::sort(id, id + n, [&](int a, int b) { return px[a] != px[b] ? px[a] < px[b] : pz[a] < pz[b]; });
    const auto left = [&](int a, int b, int c) {
        return (px[b] - px[a]) * (pz[c] - pz[a]) - (pz[b] - pz[a]) * (px[c] - px[a]) > .5f;
    };
    for (int i = 0; i < n; ++i) {
        while (k >= 2 && !left(h[k - 2], h[k - 1], id[i])) --k;
        h[k++] = id[i];
    }
    for (int i = n - 2, low = k + 1; i >= 0; --i) {
        while (k >= low && !left(h[k - 2], h[k - 1], id[i])) --k;
        h[k++] = id[i];
    }
    if (--k < 3 || k > kCorners) return false;
    o.n = k;
    o.r = 0;
    for (int i = 0; i < k; ++i) { o.x[i] = px[h[i]]; o.z[i] = pz[h[i]]; o.cover[i] = -kHidden; }
    normals(o);
    return true;
}

// ---------------------------------------------------------------------------------------------- a circle that walks
// p + d*t, t up to 1: when does a circle of radius R touch? y: the lowest height that matters to it.
inline void sweep(const Outline& o, float px, float pz, float dx, float dz, float R, float y, int i, Hit& h) {
    const float dd = dx * dx + dz * dz;
    const auto corner = [&](float cx, float cz, float r) {
        const float mx = px - cx, mz = pz - cz, b = mx * dx + mz * dz, c = mx * mx + mz * mz - r * r;
        if (b >= 0) return;
        float t = 0;
        if (c > 0) {
            const float q = b * b - dd * c;
            if (q < 0) return;
            t = (-b - sqrtf(q)) / dd;
        }
        if (t >= h.t || t > 1) return;
        const float x = mx + dx * t, z = mz + dz * t, l = (std::max)(sqrtf(x * x + z * z), 1e-6f);
        h = {t, x / l, z / l, i};
    };
    if (o.n == 1) return corner(o.x[0], o.z[0], R + o.r);
    for (int k = 0; k < o.n; ++k) {
        const int j = k + 1 < o.n ? k + 1 : 0;
        if (!o.seen(k, y)) {
            // A little less than R: rounded to whole units he may stand that close, and corners in the middle of a
            // straight wall must not trip him then.
            if (o.seen(j, y)) corner(o.x[j], o.z[j], R - 1.7f);
            continue;
        }
        const float v = dx * o.nx[k] + dz * o.nz[k], s = (px - o.x[k]) * o.nx[k] + (pz - o.z[k]) * o.nz[k];
        // Along a slanting wall the rest of a step has a rounding error towards it. Taken for a second wall that held whoever
        // brushed along; a thirtieth of a unit is nothing.
        if (v < -.03f && s >= 0) {
            // When he is near enough and beside the edge, not beyond its ends.
            const float u = (px - o.x[k]) * -o.nz[k] + (pz - o.z[k]) * o.nx[k], du = dz * o.nx[k] - dx * o.nz[k];
            const float l = (o.x[j] - o.x[k]) * -o.nz[k] + (o.z[j] - o.z[k]) * o.nx[k];
            float t = (std::max)((s - R) / -v, 0.f);
            if (u + du * t < 0) t = du > 1e-6f ? -u / du : 2.f;
            else if (u + du * t > l) t = du < -1e-6f ? (l - u) / du : 2.f;
            if (t <= 1 && t < h.t && s + v * t >= 0) h = {t, o.nx[k], o.nz[k], i};
        }
        corner(o.x[j], o.z[j], R - 1.7f);
    }
}
// How deep a circle is inside, and the way out.
inline float sunk(const Outline& o, float px, float pz, float R, float y, float& nx, float& nz) {
    if (o.n == 1) {
        const float mx = px - o.x[0], mz = pz - o.z[0], l = sqrtf(mx * mx + mz * mz);
        if (l >= R + o.r) return 0;
        nx = l > 1e-3f ? mx / l : 1.f;
        nz = l > 1e-3f ? mz / l : 0.f;
        return R + o.r - l;
    }
    float out = -1e30f;
    int side = -1;
    bool inside = true;
    for (int k = 0; k < o.n; ++k) {
        const float s = (px - o.x[k]) * o.nx[k] + (pz - o.z[k]) * o.nz[k];
        if (s >= R) return 0;
        inside = inside && s < 0;
        if (o.seen(k, y) && s > out) { out = s; side = k; }
    }
    if (inside) {
        if (side < 0) return 0;
        nx = o.nx[side]; nz = o.nz[side];
        return R - out;
    }
    float best = R * R, bx = 0, bz = 0;
    bool open = false;
    for (int k = 0; k < o.n; ++k) {
        const int j = k + 1 < o.n ? k + 1 : 0;
        const float ex = o.x[j] - o.x[k], ez = o.z[j] - o.z[k], mx = px - o.x[k], mz = pz - o.z[k];
        const float u = (std::min)((std::max)((mx * ex + mz * ez) / (std::max)(ex * ex + ez * ez, 1e-6f), 0.f), 1.f);
        const float x = mx - ex * u, z = mz - ez * u, q = x * x + z * z;
        const bool seen = o.seen(k, y);
        if (q < best - 1e-3f) { best = q; bx = x; bz = z; open = seen; }
        else if (q < best + 1e-3f) open = open || seen;         // the corner two edges share
    }
    if (!open) return 0;
    const float l = (std::max)(sqrtf(best), 1e-3f);
    nx = bx / l; nz = bz / l;
    return R - l;
}

// ---------------------------------------------------------------------------------------------- an outline that drives
inline void along(const Outline& o, float nx, float nz, float& lo, float& hi) {
    lo = 1e30f; hi = -1e30f;
    for (int k = 0; k < o.n; ++k) {
        const float s = o.x[k] * nx + o.z[k] * nz;
        lo = (std::min)(lo, s);
        hi = (std::max)(hi, s);
    }
    lo -= o.r; hi += o.r;
}
// m moves by d and keeps `skin` away. Already overlapping pieces are sunk()'s business.
inline void sweep(const Outline& o, const Outline& m, float dx, float dz, float skin, float y, int i, Hit& h) {
    if (o.n == 1) {                     // the other way round: the circle comes to the box
        Hit g;
        sweep(m, o.x[0], o.z[0], -dx, -dz, o.r + skin, y, i, g);
        if (g.i >= 0 && g.t < h.t) h = {g.t, -g.nx, -g.nz, i};
        return;
    }
    float first = -1, open = -1, last = 1, nx = 0, nz = 0;
    const auto axis = [&](float ax, float az, bool seen) {      // from the piece towards the box
        float a, b, c, e;
        along(o, ax, az, a, b);
        along(m, ax, az, c, e);
        const float s = c - b - skin, v = dx * ax + dz * az;
        if (s > -.5f && v >= -1e-6f) return false;              // clear, and stays so
        if (v < -1e-6f) last = (std::min)(last, (e - a) / -v);
        if (s <= -.5f) return true;
        const float t = (std::max)(s / -v, 0.f);
        first = (std::max)(first, t);
        if (seen && t > open) { open = t; nx = ax; nz = az; }
        return first <= 1;
    };
    for (int k = 0; k < o.n; ++k) if (!axis(o.nx[k], o.nz[k], o.seen(k, y))) return;
    for (int k = 0; k < m.n; ++k) if (!axis(-m.nx[k], -m.nz[k], true)) return;
    if (first < 0 || first > last || open < 0 || open >= h.t) return;
    h = {open, nx, nz, i};
}
inline float sunk(const Outline& o, const Outline& m, float skin, float y, float& nx, float& nz) {
    if (o.n == 1) {
        const float d = sunk(m, o.x[0], o.z[0], o.r + skin, y, nx, nz);
        nx = -nx; nz = -nz;
        return d;
    }
    float best = 1e30f;
    for (int pass = 0; pass < 2; ++pass) {
        const Outline& w = pass ? m : o;
        for (int k = 0; k < w.n; ++k) {
            const float ax = pass ? -w.nx[k] : w.nx[k], az = pass ? -w.nz[k] : w.nz[k];
            float a, b, c, e;
            along(o, ax, az, a, b);
            along(m, ax, az, c, e);
            const float deep = b + skin - c;
            if (deep <= 0) return 0;
            const float cost = pass ? deep * 1.2f + 4 : deep;   // a wall knows best where it faces
            if ((pass || o.seen(k, y)) && cost < best) { best = cost; nx = ax; nz = az; }
        }
    }
    if (best > 1e29f) return 0;
    float a, b, c, e;
    along(o, nx, nz, a, b);
    along(m, nx, nz, c, e);
    return b + skin - c;
}
// Where a box leans against a piece: one or two points, for a normal that points at the box.
inline int touch(const Outline& o, const Outline& m, float nx, float nz, float* px, float* pz) {
    const float tx = -nz, tz = nx, soft = 14;
    const auto face = [&](const Outline& w, float sx, float sz, float& lo, float& hi, float& at) {
        float a, b;
        along(w, sx, sz, a, b);
        lo = 1e30f; hi = -1e30f;
        for (int k = 0; k < w.n; ++k) {
            if (w.x[k] * sx + w.z[k] * sz > b - w.r - soft) {
                const float u = w.x[k] * tx + w.z[k] * tz;
                lo = (std::min)(lo, u);
                hi = (std::max)(hi, u);
            }
        }
        at = b;
    };
    float a, b, c, e, at, us;
    face(o, nx, nz, a, b, at);
    face(m, -nx, -nz, c, e, us);
    float lo = (std::max)(a, c), hi = (std::min)(b, e);
    if (hi < lo) lo = hi = (lo + hi) / 2;
    const int n = hi - lo > 40 ? 2 : 1;
    if (n == 1) lo = hi = (lo + hi) / 2;
    for (int k = 0; k < n; ++k) {
        const float u = k ? hi : lo;
        px[k] = nx * at + tx * u;
        pz[k] = nz * at + tz * u;
    }
    return n;
}

// ---------------------------------------------------------------------------------------------- a ray
// o + d*t: the first t in (0, best) at which it comes in from outside.
inline bool pierce(const Outline& o, const float* a, const float* d, float& best, float* n) {
    float in = 0, out = best, m[3] = {};
    if (fabsf(d[1]) < 1e-9f) { if (a[1] < o.low || a[1] > o.high) return false; }
    else {
        const float t0 = (o.low - a[1]) / d[1], t1 = (o.high - a[1]) / d[1], s = d[1] < 0 ? 1.f : -1.f;
        if ((std::min)(t0, t1) > in) { in = (std::min)(t0, t1); m[1] = s; }
        out = (std::min)(out, (std::max)(t0, t1));
    }
    if (o.n == 1) {
        const float mx = a[0] - o.x[0], mz = a[2] - o.z[0], dd = d[0] * d[0] + d[2] * d[2];
        const float b = mx * d[0] + mz * d[2], c = mx * mx + mz * mz - o.r * o.r;
        if (dd < 1e-9f) { if (c > 0) return false; }
        else {
            const float q = b * b - dd * c;
            if (q < 0) return false;
            const float s = sqrtf(q), t = (-b - s) / dd;
            if (t > in) { in = t; m[0] = (mx + d[0] * t) / o.r; m[1] = 0; m[2] = (mz + d[2] * t) / o.r; }
            out = (std::min)(out, (-b + s) / dd);
        }
    } else for (int k = 0; k < o.n; ++k) {
        const float s = (a[0] - o.x[k]) * o.nx[k] + (a[2] - o.z[k]) * o.nz[k], v = d[0] * o.nx[k] + d[2] * o.nz[k];
        if (fabsf(v) < 1e-9f) { if (s > 0) return false; continue; }
        const float t = -s / v;
        if (v < 0) { if (t > in) { in = t; m[0] = o.nx[k]; m[1] = 0; m[2] = o.nz[k]; } }
        else out = (std::min)(out, t);
        if (in > out) return false;
    }
    if (in <= 0 || in >= out) return false;
    best = in;
    for (int k = 0; k < 3; ++k) n[k] = m[k];
    return true;
}

// ---------------------------------------------------------------------------------------------- the whole city
struct Corner { float x, z, nx, nz, cover, bare; };
struct Piece {
    float x0, z0, x1, z1, low, high, r;
    uint32_t first;
    int index;
    uint8_t n, kind, matter, parts;     // parts: which one of its owner
};
struct Plan {
    std::vector<Piece> piece;
    std::vector<Corner> corner;
    std::vector<uint32_t> start, item;
    int side = 0;

    void read(const Piece& p, float ox, float oz, Outline& o) const {
        const Corner* c = corner.data() + p.first;
        o.n = p.n; o.r = p.r; o.low = p.low; o.high = p.high; o.kind = p.kind; o.matter = p.matter; o.index = p.index;
        for (int i = 0; i < o.n; ++i) {
            o.x[i] = c[i].x - ox; o.z[i] = c[i].z - oz; o.nx[i] = c[i].nx; o.nz[i] = c[i].nz; o.cover[i] = c[i].cover; o.bare[i] = c[i].bare;
        }
    }
    int cell(float v) const { return (std::min)((std::max)(int(v / kCell), 0), side - 1); }
    // Calls see(piece number) once for every piece that may reach into the box.
    template<class See> void look(float x0, float z0, float x1, float z1, float low, float high, See see) const {
        if (!side || !(x1 >= 0 && z1 >= 0)) return;
        const int a0 = cell(x0), a1 = cell(x1), b0 = cell(z0), b1 = cell(z1);
        for (int a = a0; a <= a1; ++a) for (int b = b0; b <= b1; ++b)
            for (uint32_t k = start[size_t(a) * side + b], e = start[size_t(a) * side + b + 1]; k < e; ++k) {
                const Piece& p = piece[item[k]];
                if (p.x0 > x1 || p.x1 < x0 || p.z0 > z1 || p.z1 < z0 || p.low >= high || p.high <= low) continue;
                if ((std::max)(cell(p.x0), a0) == a && (std::max)(cell(p.z0), b0) == b) see(item[k]);
            }
    }
    void add(const Outline& o, int part) {
        Piece p = {};
        p.first = uint32_t(corner.size());
        p.n = uint8_t(o.n); p.r = o.r; p.low = o.low; p.high = o.high; p.kind = o.kind; p.matter = o.matter;
            p.index = o.index;
        p.parts = uint8_t(part);
        p.x0 = p.z0 = 1e30f; p.x1 = p.z1 = -1e30f;
        for (int i = 0; i < o.n; ++i) {
            corner.push_back({o.x[i], o.z[i], o.nx[i], o.nz[i], o.cover[i], o.bare[i]});
            p.x0 = (std::min)(p.x0, o.x[i] - o.r); p.x1 = (std::max)(p.x1, o.x[i] + o.r);
            p.z0 = (std::min)(p.z0, o.z[i] - o.r); p.z1 = (std::max)(p.z1, o.z[i] + o.r);
        }
        piece.push_back(p);
    }
    // A house of any plan, cut into convex pieces.
    void ring(const float* xz, int n, Outline base) {
        struct Poly { std::vector<int> v; };
        std::vector<Poly> cut;
        std::vector<int> v;
        const auto X = [&](int i) { return xz[2 * i]; };
        const auto Z = [&](int i) { return xz[2 * i + 1]; };
        const auto turn = [&](int a, int b, int c)
            { return double(X(b) - X(a)) * (Z(c) - Z(b)) - double(Z(b) - Z(a)) * (X(c) - X(b)); };
        double area = 0;
        for (int i = 0; i < n; ++i) area += double(X(i)) * Z((i + 1) % n) - double(X((i + 1) % n)) * Z(i);
        for (int i = 0; i < n; ++i) v.push_back(area > 0 ? i : n - 1 - i);
        const auto convex = [&](const std::vector<int>& p) {
            for (size_t i = 0, k = p.size(); i < k; ++i) {
                const int a = p[i], b = p[(i + 1) % k], c = p[(i + 2) % k];
                const double l = std::hypot(X(b) - X(a), Z(b) - Z(a)) * std::hypot(X(c) - X(b), Z(c) - Z(b));
                if (turn(a, b, c) < -1e-3 * l) return false;
            }
            return true;
        };
        if (convex(v) && n <= kCorners) cut.push_back({v});
        else {
            while (v.size() > 3) {                              // ears off
                const size_t k = v.size();
                size_t best = k;
                for (size_t i = 0; i < k && best == k; ++i) {
                    const int a = v[(i + k - 1) % k], b = v[i], c = v[(i + 1) % k];
                    if (turn(a, b, c) <= 0) continue;
                    bool free = true;
                    for (int q : v) if (free && q != a && q != b && q != c)
                        free = !(turn(a, b, q) >= 0 && turn(b, c, q) >= 0 && turn(c, a, q) >= 0);
                    if (free) best = i;
                }
                if (best == k) best = 0;
                cut.push_back({{v[(best + k - 1) % k], v[best], v[(best + 1) % k]}});
                v.erase(v.begin() + ptrdiff_t(best));
            }
            cut.push_back({v});
            for (bool again = true; again;) {                   // and together again where that stays convex
                again = false;
                for (size_t i = 0; i < cut.size() && !again; ++i) for (size_t j = i + 1; j < cut.size() && !again; ++j)
                    {
                    const std::vector<int> &p = cut[i].v, &q = cut[j].v;
                    for (size_t a = 0; a < p.size() && !again; ++a) for (size_t b = 0; b < q.size() && !again; ++b) {
                        if (p[a] != q[(b + 1) % q.size()] || p[(a + 1) % p.size()] != q[b]) continue;
                        std::vector<int> w;
                        for (size_t k = 1; k <= p.size(); ++k) w.push_back(p[(a + k) % p.size()]);
                        for (size_t k = 2; k < q.size(); ++k) w.push_back(q[(b + k) % q.size()]);
                        if (int(w.size()) > kCorners || !convex(w)) continue;
                        cut[i].v = w;
                        cut.erase(cut.begin() + ptrdiff_t(j));
                        again = true;
                    }
                }
            }
        }
        for (const Poly& c : cut) {
            Outline o = base;
            o.n = int(c.v.size());
            o.r = 0;
            for (int i = 0; i < o.n; ++i) {
                const int a = c.v[size_t(i)], b = c.v[size_t(i + 1) % c.v.size()];
                o.x[i] = X(a); o.z[i] = Z(a);
                o.cover[i] = (area > 0 ? (a + 1) % n == b : (b + 1) % n == a) ? -kHidden : kHidden;
            }
            normals(o);
            add(o, 0);
        }
    }
    void finish(float size, uint8_t houses) {
        side = int(ceilf(size / kCell));
        for (int pass = 0; pass < 2; ++pass) {
            if (!pass) start.assign(size_t(side) * side + 1, 0);
            else {
                for (size_t i = 1; i < start.size(); ++i) start[i] += start[i - 1];
                item.resize(start.back());
            }
            for (size_t i = piece.size(); i-- > 0;) {
                const Piece& p = piece[i];
                for (int a = cell(p.x0); a <= cell(p.x1); ++a) for (int b = cell(p.z0); b <= cell(p.z1); ++b) {
                    uint32_t& s = start[size_t(a) * side + b];
                    if (pass) item[--s] = uint32_t(i); else ++s;
                }
            }
        }
        // Houses stand wall to wall: what the neighbour hides cannot be run into. A storey over a passage hides nothing below it.
        for (size_t i = 0; i < piece.size(); ++i) {
            const Piece& p = piece[i];
            if (p.kind != houses) continue;
            for (int k = 0; k < p.n; ++k) {
                Corner& c = corner[p.first + k];
                if (c.cover >= kHidden) continue;
                const Corner& e = corner[p.first + (k + 1) % p.n];
                float cover = kHidden, bare = -kHidden;
                // Closer together than she is wide: between a cupboard and a cross wall there is room for her.
                const int steps = (std::max)(4, int(ceilf(std::hypot(e.x - c.x, e.z - c.z) * .92f / 200)));
                for (int n = 0; n <= steps; ++n) {
                    const float u = .04f + .92f * n / steps;
                    const float x = c.x + (e.x - c.x) * u + c.nx * 14, z = c.z + (e.z - c.z) * u + c.nz * 14;
                    float top = -kHidden, foot = kHidden;
                    look(x, z, x, z, p.low, p.high, [&](uint32_t j) {
                        const Piece& q = piece[j];
                        if (j != i && q.kind == houses && holds(q, x, z)) { top = (std::max)(top, q.high); foot = (std::min)(foot, q.low); }
                    });
                    cover = (std::min)(cover, top);
                    if (foot < kHidden) bare = (std::max)(bare, foot);
                }
                c.cover = cover;
                c.bare = bare;
            }
        }
    }
    bool holds(const Piece& p, float x, float z) const {
        const Corner* c = corner.data() + p.first;
        if (p.n == 1) return (x - c->x) * (x - c->x) + (z - c->z) * (z - c->z) <= p.r * p.r;
        for (int i = 0; i < p.n; ++i) if ((x - c[i].x) * c[i].nx + (z - c[i].z) * c[i].nz > 0) return false;
        return true;
    }
};
} } }
