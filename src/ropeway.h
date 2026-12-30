// The cable car of the garden festival (ROPEWAY.md): where each cabin is, how it hangs and which of its doors is open.
// City units, y up, 434 to a metre, as toys.h has them; seconds; angles as dir(): 0 along z, turning to x. The way with its
// times lies in the town's file as the points that each set of rows with toys' CABLE flag shares (laras_home/city/fit_cable_ride.py).
// Control thread only; no game in it: test/ropeway_test.cpp. What one sees of it, its people and its sound: ropeway.cpp.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace city { struct Moving; struct Person; struct GuestLamp; } namespace citymix { struct Scene; class Bank; } }
namespace trmod { namespace rope {
constexpr float M = 434, kPi = 3.14159265f;
struct V { float x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float f) { return {a.x * f, a.y * f, a.z * f}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V a) { return std::sqrt(dot(a, a)); }
inline V unit(V a) { const float n = len(a); return n > 1e-6f ? a * (1 / n) : V{0, 0, 1}; }
inline V right(V a) { return {a.z, 0, -a.x}; }          // of a way along the ground
inline float unit(float f) { return f < 0 ? 0 : f > 1 ? 1 : f; }
inline float ease(float f) { f = unit(f); return f * f * (3 - 2 * f); }

enum Side { Left, Right };
struct Point { float p[3], w; };                        // toys::Tpt
struct Place { V p, way; float speed = 0; };            // the grip on the rope; its way, a unit; metres a second
struct Stop { float from, to; Side side; bool both = false; };     // it crawls by a platform that lies on that side, or on either
constexpr float kDoor = 1.3f;                           // seconds a door takes
// Leave space inside the curved .89 m rail for a shoulder during sway.
constexpr float kBench = .305f, kSeat = .44f, kSeatSide = .34f, kSeatDepth = .54f;
struct RiderHealth {
    int64_t trip = 0;
    float remaining = 100;
    double struck = -1000;
    void hurt(int64_t current, float loss, double now) {
        if (current != trip) { trip = current; remaining = 100; }
        remaining = std::fmax(0.f,remaining-loss);
        struck = now;
    }
};
struct RiderHit {
    int cabin=-1, seat=-1;
    int64_t trip=0;
    float distance=0;
    bool head=false;
};
RiderHit target(const float* start,const float* direction,float farthest);
bool injure(const RiderHit&,float damage);

// The closed way. Speed and direction run on evenly between the points, or the cabins would jerk at each of them.
struct Route {
    const Point* row = nullptr;
    int n = 0;
    float round = 0;
    std::vector<Stop> stops;
    std::vector<float> bumps;                           // when a grip runs over a pylon's sheaves
    V at(int i) const { return {row[i].p[0], row[i].p[1], row[i].p[2]}; }
    int legs() const { return n - 1; }
    V tangent(int leg) const { return unit(at(leg + 1) - at(leg)); }
    float speed(int leg) const { return len(at(leg + 1) - at(leg)) / M / (row[leg + 1].w - row[leg].w); }
    float wrap(double t) const { const double f = std::fmod(t, double(round)); return float(f < 0 ? f + round : f); }
    int leg(float t) const {
        int a = 0, b = legs();
        while (b - a > 1) { const int c = (a + b) / 2; (row[c].w <= t ? a : b) = c; }
        return a;
    }
    Place place(double when) const {
        const float t = wrap(when);
        const int i = leg(t), k = legs();
        const float f = (t - row[i].w) / (row[i + 1].w - row[i].w);
        const int j = f < .5f ? (i + k - 1) % k : (i + 1) % k;
        const float g = f < .5f ? .5f - f : f - .5f;
        Place out;
        out.p = at(i) + (at(i + 1) - at(i)) * f;
        out.way = unit(tangent(i) * (1 - g) + tangent(j) * g);
        out.speed = speed(i) * (1 - g) + speed(j) * g;
        return out;
    }
    bool bind(const Point* points, int count) {
        row = points; n = count; stops.clear(); bumps.clear();
        if (!row || n < 16 || row[0].w != 0) { row = nullptr; n = 0; return false; }
        round = row[n - 1].w;
        constexpr float slow = .45f;
        int first = 0;                                  // begin where it runs, so that no stop is cut in two
        while (first < legs() && speed(first) < slow) ++first;
        for (int k = 0; k < legs(); ++k) {
            const int i = (first + k) % legs();
            if (speed(i) >= slow) continue;
            float turn = 0, end = row[i].w;
            const float from = row[i].w;
            int j = i, some = 0;
            for (; some < legs() && speed(j) < slow; ++some, j = (j + 1) % legs()) {
                const V a = tangent(j), b = tangent((j + 1) % legs());
                turn += std::atan2(a.z * b.x - a.x * b.z, a.x * b.x + a.z * b.z);
                end += row[j + 1].w - row[j].w;
            }
            // Half round a wheel the platform lies outside; at the bend in the middle people wait between both lanes.
            // The lane that has the wide floor on its other hand, inside the bend, opens both doors: out there, in here.
            if (end - from > 12) stops.push_back({from, end, std::fabs(turn) > 2 ? Right : Left, turn > .1f && turn <= 2});
            k += some;
        }
        float most = 0, when = 0;                       // where the rope bends down over something
        for (int i = 0; i < legs(); ++i) {
            const float bend = tangent((i + legs() - 3) % legs()).y - tangent((i + 3) % legs()).y;
            if (bend > .05f) { if (bend > most) { most = bend; when = row[i].w; } }
            else if (most > 0) { bumps.push_back(when); most = 0; }
        }
        return true;
    }
    // Which stop a time falls into, and how far into it.
    const Stop* stop(float t, float* into = nullptr) const {
        for (const Stop& s : stops) {
            float d = t - s.from;
            if (d < 0) d += round;
            if (d < s.to - s.from) { if (into) *into = d; return &s; }
        }
        return nullptr;
    }
    // The rails either side of a platform that take hold of a cabin and keep it upright: 0 on the span .. 1 in them.
    float guided(float t) const {
        float most = 0;
        for (const Stop& s : stops) {
            const float in = wrap(double(s.from) - t), out = wrap(double(t) - s.to);
            const float stay = s.to - s.from;
            if (wrap(double(t) - s.from) < stay) return 1;
            most = (std::fmax)(most, (std::fmax)(1 - in / 4, 1 - out / 2.5f));
        }
        return ease(most);
    }
    float door(float t, Side side) const {
        float d = 0;
        const Stop* s = stop(t, &d);
        if (!s || (s->side != side && !s->both)) return 0;
        return ease((d - 1.2f) / kDoor) * ease((s->to - s->from - 1.6f - d) / kDoor);
    }
};

struct Cabin {
    RiderHealth rider[4];
    size_t line = 0;
    float phase = 0, quiet = 0;
    Place now, was;
    V hang, hung, rate;                                 // how far aside it hangs, radians along x and z: this step's, the last one's; a second
    V pull;                                             // what she weighs at it, as the same angle; she says it every step
    float door[2] = {}, shut[2] = {}, hand[2] = {};     // 0 shut .. 1 open: this step's, the last one's; opened by hand
    bool wants[2] = {};
    bool tied = false;                                  // somebody has tied its right door back with string, one summer
    bool near_ = false, fresh = true;
};

struct Line {
    // The toys and the bench use town-wide cabin numbers. Group them by their
    // shared TPTS span. The first route also works alone, as in the old file.
    Route route;
    std::vector<Route> others;
    size_t lines() const { return route.row ? others.size() + 1 : 0; }
    const Route& way(size_t i) const { return i ? others[i - 1] : route; }
    const Route& trip(size_t k) const { return way(cabin[k].line); }
    int number(size_t i, int local) const {
        for (size_t k = 0; k < cabin.size(); ++k)
            if (cabin[k].line == i && !local--) return int(k);
        return -1;
    }
    std::vector<Cabin> cabin;
    float roof = 2.35f, floor = 4.35f, wide = .98f;     // metres under the rope; and the glass from the middle
    float wind = .3f, from[2] = {-.8f, -.6f};
    double now = 0;
    float hour = 12;
    bool settled = true;                                // she has been taken along in this step (toys.cpp)
    int aboard = -1;                                    // the cabin she stands in or on
    bool on_roof = false;
    float up_there = 0;                                 // seconds on a roof out on the span

    void clear() { route = {}; others.clear(); cabin.clear(); up_there = 0; aboard = -1; settled = true; }
    void add(unsigned number, float phase, float drop, const Point* start = nullptr, int count = 0) {
        size_t i = 0;
        if (start) {
            while (i < lines() && way(i).row != start) ++i;
            if (i == lines()) {
                Route& r = i ? others.emplace_back() : route;
                if (!r.bind(start, count)) { if (i) others.pop_back(); return; }
            }
        }
        if (cabin.size() <= number) cabin.resize(number + 1);
        cabin[number].line = i;
        cabin[number].phase = phase;
        cabin[number].tied = number % 9 == 7;
        if (drop > 3) floor = drop; else roof = drop;
    }
    // One step of a thirtieth of a second. Near her a cabin is a weight on a rod: it swings when the rope speeds up, bends or
    // climbs over a pylon, in the wind, and when she lands on it. Far off nobody would see that.
    void tick(double seconds, V focus) {
        const bool on = std::fabs(seconds - now - 1. / 30) < 1e-3;
        now = seconds;
        settled = false;
        if (!route.row) return;
        const float L = floor - .5f, w2 = 9.81f / L, damp = .34f, dt = 1.f / 30;
        for (size_t i = 0; i < cabin.size(); ++i) {
            Cabin& c = cabin[i];
            c.was = c.now; c.hung = c.hang; c.shut[0] = c.door[0]; c.shut[1] = c.door[1];
            const Route& path = trip(i);
            c.now = path.place(seconds + c.phase);
            const bool jump = c.fresh || !on || len(c.now.p - c.was.p) > 300;
            if (jump) { c.was = c.now; c.rate = {}; c.hang = c.hung = {}; }
            const V d = c.now.p - focus;
            c.near_ = d.x * d.x + d.z * d.z < (170 * M) * (170 * M);
            if (c.near_ && !jump) {
                const V a = (c.now.way * c.now.speed - c.was.way * c.was.speed) * (1 / dt);
                const float gust = wind * wind * (.035f + .03f * std::sin(float(std::fmod(seconds * .71 + i * 1.3, 2. * kPi))) + .018f * std::sin(float(std::fmod(seconds * 1.63 + i * 2.1, 2. * kPi))));
                const float held = path.guided(path.wrap(seconds + c.phase)), slack = 1 - .92f * held;
                const float brake = damp + 4.2f * held, own = .62f / L * slack;     // there is a damper in the hanger, too
                const V aim = (c.pull + V{-from[0] * gust, 0, -from[1] * gust}) * slack;
                c.rate.x += (-w2 * (c.hang.x - aim.x) - brake * c.rate.x - a.x * own) * dt;
                c.rate.z += (-w2 * (c.hang.z - aim.z) - brake * c.rate.z - a.z * own) * dt;
                c.hang = c.hang + c.rate * dt;
                const float far_ = std::hypot(c.hang.x, c.hang.z), most = .24f;
                if (far_ > most) { c.hang = c.hang * (most / far_); c.rate = c.rate * .5f; }
            } else { c.hang = c.hang * .93f; c.rate = {}; }
            c.pull = {};
            const float t = path.wrap(seconds + c.phase);
            const bool in = path.stop(t) != nullptr;
            for (int s = 0; s < 2; ++s) {
                if (in && c.wants[s]) c.wants[s] = false;               // the next platform's bar shuts what was left open
                c.hand[s] += ((c.wants[s] ? dt : -dt) / kDoor);
                c.hand[s] = unit(c.hand[s]);
                c.door[s] = (std::fmax)(path.door(t, Side(s)), ease(c.hand[s]));
                if (s == Right && c.tied) c.door[s] = 1;
                if (jump) c.shut[s] = c.door[s];
            }
            c.fresh = false;
        }
    }
    // Her weight, metres from the middle along x and z; what she brings along when she lands or leaves, metres a second.
    void weigh(int k, V off, V knock = {}) {
        if (unsigned(k) >= cabin.size()) return;
        Cabin& c = cabin[size_t(k)];
        constexpr float share = .17f;                   // of all that hangs there; she is felt a little more than is true
        const float L = floor - .5f;
        c.pull = V{off.x, 0, off.z} * (share / L);
        c.rate = c.rate + V{knock.x, 0, knock.z} * (share / L);
    }
    static V down(V hang) { return {hang.x, -std::sqrt((std::fmax)(.1f, 1 - hang.x * hang.x - hang.z * hang.z)), hang.z}; }
    static V below(V grip, V hang, float metres) { return grip + down(hang) * (metres * M); }
    V middle(int k, float drop, bool before = false) const {
        const Cabin& c = cabin[size_t(k)];
        return before ? below(c.was.p, c.hung, drop) : below(c.now.p, c.hang, drop);
    }
    static float yaw(const Place& p) { return std::atan2(p.way.x, p.way.z); }
    // Its two benches, in front (0) and behind (1): the middle of the seat's front edge on the floor, and the way one looks there.
    void bench(int k, int which, V& edge, V& out) const {
        const Cabin& c = cabin[size_t(k)];
        const float a = yaw(c.now), to = which ? 1.f : -1.f;
        out = {std::sin(a) * to, 0, std::cos(a) * to};
        const V at = middle(k, floor);
        edge = at - out * (kBench * M);
        edge.y = level(at, c.hang, edge.x, edge.z);
    }
    // Between two stops she can push a door open herself: the one she faces, or -1. feet: hers.
    int door_at(V feet, float face, float* off = nullptr, float* metres = nullptr) const {
        if (aboard < 0 || on_roof || trip(aboard).stop(trip(aboard).wrap(now + cabin[size_t(aboard)].phase))) return -1;
        const Cabin& c = cabin[size_t(aboard)];
        const V at = middle(aboard, floor);
        for (int s = 0; s < 2; ++s) {
            if (s == Right && c.tied) continue;
            const V way = right(c.now.way) * (s == Right ? wide * M : -wide * M), d = at + way - feet;
            const float a = std::fabs(std::remainder(std::atan2(d.x, d.z) - face, 2 * kPi)), m = std::hypot(d.x, d.z) / M;
            if (a > .8f || m > 1.3f) continue;
            if (off) *off = a;
            if (metres) *metres = m;
            return s;
        }
        return -1;
    }
    // The height of the tilted floor or roof through `at` over x z.
    static float level(V at, V hang, float x, float z) {
        const V d = down(hang);
        return at.y - (d.x * (x - at.x) + d.z * (z - at.z)) / d.y;
    }
    // Its glass and doors as short straight walls: fn(ax, az, bx, bz). A door that is half open lets her through.
    template <class F> void walls(int k, V middle, F fn) const {
        const Cabin& c = cabin[size_t(k)];
        constexpr int N = 16;
        const float a = yaw(c.now), r = wide * M;
        for (int j = 0; j < N; ++j) {
            const float q = (j + .5f) * 2 * kPi / N, off = std::fabs(std::fmod(q, kPi) - kPi / 2);
            if (off < .25f && c.door[q < kPi ? Right : Left] > .45f) continue;
            const float u = a + j * 2 * kPi / N, v = u + 2 * kPi / N;
            fn(middle.x + std::sin(u) * r, middle.z + std::cos(u) * r, middle.x + std::sin(v) * r, middle.z + std::cos(v) * r);
        }
    }
};
// How much of the way from a to b is open before a round body about c: so wide, from low to high. Who is in it or close to it sees through it.
inline float open_before(V a, V b, V c, float r, float low, float high) {
    const V d = b - a, o = a - c;
    if (o.x * o.x + o.z * o.z < 1.2f * r * r && a.y > low - r && a.y < high + r) return 1;
    const float dd = d.x * d.x + d.z * d.z, od = o.x * d.x + o.z * d.z, root = od * od - dd * (o.x * o.x + o.z * o.z - r * r);
    if (dd < 1e-3f || root <= 0) return 1;
    float in = (-od - std::sqrt(root)) / dd, out = (-od + std::sqrt(root)) / dd;
    if (std::fabs(d.y) > 1e-3f) {                       // between its floor and its roof
        const float p = (low - a.y) / d.y, q = (high - a.y) / d.y;
        in = (std::max)(in, (std::min)(p, q)); out = (std::min)(out, (std::max)(p, q));
    } else if (a.y < low || a.y > high) return 1;
    return in < out && in < 1 && in >= 0 ? in : 1.f;
}
// Which places of a bench are full, as city_bench.h counts them. x: where people sit, metres to the right of the cabin's way.
inline int full(int which, const float* x, int n) {
    int out = 0;
    for (int k = 0; k < 3; ++k) {
        const float along = k == 0 ? 0 : k == 1 ? -kSeatSide : kSeatSide, at = which ? along : -along;
        for (int i = 0; i < n; ++i) if (std::fabs(x[i] - at) < .6f) out |= 1 << k;
    }
    return out;
}
inline Line& line() { static Line l; return l; }

// ropeway.cpp. share: how much of this step the picture has gone, 0 .. 1. The picture is another thread's: it gets a copy.
void publish();
void draw(std::vector<city::Moving>& out, float share);
void lights(std::vector<city::GuestLamp>& air, std::vector<city::GuestLamp>& near_, const float eye[3]);     // after draw, the same thread
void join(std::vector<city::Person>& out, float ex, float ez);  // who rides in it
void mix(citymix::Scene& scene, const citymix::Bank& bank, const float* ear, const float* look);
float sight(const float from[3], const float to[3]);           // how much of the way is open before the cabins she is not in
bool offer(uint8_t* lara, bool act, bool ko, std::wstring& prompt);     // the action key in a cabin
int near_to(float seconds, bool roof, double out[4]);              // for a test: the cabin next to that second of its round, a place in or on it, its way in degrees
int hill_cabin(int local, double out[4]);
bool rode_on_top();                                             // she has been up on a roof, out on the span, for a while
} }
