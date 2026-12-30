#include "city_moves.h"
#include "boat_near.h" // JOY boat
#include "wonders.h" // JOY wonder
#include "nights.h" // JOY night
#include "lures.h" // JOY lure
#include "city_rides.h"
#include "toys.h" // JOY toys
#include "city_pier.h"
#include "city_bus.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "city_cars.h"
#include "city_data.h"
#include "common.h"
#include "shortage.h"

namespace trmod { namespace city {
namespace {
constexpr float kPi = 3.14159265f, kM = 434.f;
constexpr uint32_t kFlag = 0x4000;
enum { Floats, Turns, Hangs, Runs };
struct Bob { uint32_t kind, group; float heave, roll, pitch, period, length, phase; };
struct Track { char name[16]; uint32_t first, count; float gauge, speed; int32_t way; uint32_t pad[3]; };
struct Point { float x, y, z, s; };
static_assert(sizeof(Bob) == 32 && sizeof(Track) == 48 && sizeof(Point) == 16, "landmarks.py, tracks.py");

struct Q { float x, y, z, w; };
Q mul(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Q about(int axis, float a) { Q q = {0, 0, 0, std::cos(a / 2)}; (&q.x)[axis] = std::sin(a / 2); return q; }
void turn(const Q& q, float x, float y, float z, float* out) {
    const float tx = 2 * (q.y * z - q.z * y), ty = 2 * (q.z * x - q.x * z), tz = 2 * (q.x * y - q.y * x);
    out[0] = x + q.w * tx + q.y * tz - q.z * ty;
    out[1] = y + q.w * ty + q.z * tx - q.x * tz;
    out[2] = z + q.w * tz + q.x * ty - q.y * tx;
}
float ease(float a) { a = (std::min)(1.f, (std::max)(0.f, a)); return a * a * (3 - 2 * a); }

struct Part { uint32_t row; float off, pivot, way; bool body; };  // off: behind the train's nose
struct Train { std::vector<Part> part; float length = 0; };
struct Box { float x, y, z, ax, az, half, speed; int train; float wait; bool nose; uint32_t row; float lead; };
struct {
    const Thing* thing = nullptr;
    const Bob* bob = nullptr;
    const Track* track = nullptr;
    const Point* point = nullptr;
    size_t things = 0, bobs = 0, tracks = 0, points = 0;
    std::vector<uint32_t> boat, wheel;
    std::vector<uint8_t> out;           // boats the game draws now
    Train train[2], shunter;            // at platforms 1 and 2; along the docks
    float dock = 0;                     // where the shunter's nose stands in the file
    bool tried = false, on = false, dark = false;
    double then = -1, yard = 0;
    TrainClock clock;
    float round_ = 0, go = 0;           // the wheel
    float wait[3] = {-1, -1, -1};       // seconds until each train leaves
    char story[160] = {};
} t;
std::mutex gate;
std::vector<Box> made, boxes;
TrainClock published;
bool has_tracks = false;
struct Lies { uint32_t row; Moving m; };
std::vector<Lies> lain, lying;         // what one can stand on, near the camera

const Track* line(uint32_t i) { return i < t.tracks ? t.track + i : nullptr; }
// A point of the main line: s along the down track, w over to the up track beside it.
void place(float s, float w, float* out) {
    const Track &a = t.track[0], &b = t.track[1];
    const Point* p = t.point + a.first;
    uint32_t lo = 0, hi = a.count - 1;
    while (hi - lo > 1) { const uint32_t m = (lo + hi) / 2; (p[m].s <= s ? lo : hi) = m; }
    const float f = (std::min)(1.f, (std::max)(0.f, (s - p[lo].s) / (std::max)(1.f, p[hi].s - p[lo].s)));
    const Point *q = t.point + b.first, &u = q[b.count - 1 - lo], &v = q[b.count - 1 - hi];
    out[0] = (p[lo].x + (p[hi].x - p[lo].x) * f) * (1 - w) + (u.x + (v.x - u.x) * f) * w;
    out[1] = (p[lo].y + (p[hi].y - p[lo].y) * f) * (1 - w) + (u.y + (v.y - u.y) * f) * w;
    out[2] = (p[lo].z + (p[hi].z - p[lo].z) * f) * (1 - w) + (u.z + (v.z - u.z) * f) * w;
}
void along(const Track& a, float s, float* out) {
    const Point* p = t.point + a.first;
    uint32_t lo = 0, hi = a.count - 1;
    while (hi - lo > 1) { const uint32_t m = (lo + hi) / 2; (p[m].s <= s ? lo : hi) = m; }
    const float f = (s - p[lo].s) / (std::max)(1.f, p[hi].s - p[lo].s);
    out[0] = p[lo].x + (p[hi].x - p[lo].x) * f; out[1] = p[lo].y + (p[hi].y - p[lo].y) * f; out[2] = p[lo].z + (p[hi].z - p[lo].z) * f;
}

bool set_out(const File* f) {
    t.thing = f->get<Thing>("THNG", t.things);
    t.bob = f->get<Bob>("BOBS", t.bobs);
    t.track = f->get<Track>("TRAK", t.tracks);
    t.point = f->get<Point>("TRKP", t.points);
    if (!t.thing || !t.bob) return false;
    for (size_t i = 0; i < t.tracks; ++i)
        if (t.track[i].count < 2 || size_t(t.track[i].first) + t.track[i].count > t.points) t.tracks = 0;
    if (t.tracks < 2 || t.track[0].count != t.track[1].count) t.tracks = 0;
    for (size_t i = 0; i < t.things; ++i) {
        if (!(t.thing[i].flags & kFlag) || t.thing[i].seed >= t.bobs) continue;
        const Bob& b = t.bob[t.thing[i].seed];
        const uint32_t row = uint32_t(i);
        if (b.kind == Floats) t.boat.push_back(row);
        else if (b.kind == Turns || b.kind == Hangs) t.wheel.push_back(row);
        else if (b.kind == Runs && b.group < t.tracks) {
            Train* const w = b.group < 2 ? &t.train[b.group] : b.group == 4 ? &t.shunter : nullptr;
            if (w) w->part.push_back({row, b.length, b.period, b.phase, b.period > 0});
        }
    }
    // From the place along the track in the file to the distance behind the nose, which is the buffers' end for a train
    // and the engine's for the shunter.
    for (Train* w : {&t.train[0], &t.train[1], &t.shunter}) {
        if (w->part.empty()) continue;
        const bool up = w == &t.train[1];
        float lo = 1e9f, hi = -1e9f;
        for (const Part& p : w->part) { lo = (std::min)(lo, p.off); hi = (std::max)(hi, p.off); }
        const float end = (w == &t.shunter ? 4.2f : 2.8f) * kM;     // from the last axle or middle to the buffers
        if (w == &t.shunter) t.dock = hi + end;
        for (Part& p : w->part) {
            p.off = up ? p.off - lo + end : hi + end - p.off;
            if (up) p.way = -p.way;
        }
        w->length = hi - lo + 2 * end;
    }
    t.out.assign(t.boat.size(), 0);
    for (const Train& w : {t.train[0], t.train[1], t.shunter}) for (const Part& p : w.part) hide(p.row, true);
    for (uint32_t r : t.wheel) hide(r, true);
    log("city: %zu boats, trains of %zu, %zu and %zu parts", t.boat.size(), t.train[0].part.size(), t.train[1].part.size(), t.shunter.part.size());
    return t.on = true;
}
bool start() {
    if (t.tried) return t.on;
    const File* const f = file();
    if (!f) return false;
    t.tried = true;
    return shortage::open(shortage::Loose, 0, [f] { return set_out(f); }, [] { moves_shut(); t.tried = true; });
}

void add(std::vector<Moving>& out, uint32_t row, const float* p, const Q& q, uint32_t flags = 0) {
    Moving m;
    if (!thing(row, m)) return;
    m.flags = (m.flags & ~kFlag) | flags;
    std::memcpy(m.p, p, sizeof m.p);
    m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
    out.push_back(m);
}
Q lie(const Thing& a) { return about(1, -a.yaw * (2 * kPi / 65536.f)); }

// where(s, out): a point of its way. nose: how far its nose has come.
template<class Way> void draw(std::vector<Moving>& out, const Train& w, float nose, float speed, float end, Way&& where) {
    for (const Part& p : w.part) {
        const float s = nose - p.off, reach = p.pivot > 0 ? p.pivot : kM;
        if (s - reach < 2 * kM || s + reach > end) continue;       // still in the hill
        float a[3], b[3], c[3];
        where(s - reach, a); where(s + reach, b);
        for (int k = 0; k < 3; ++k) c[k] = (a[k] + b[k]) / 2;
        float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
        if (p.way < 0) { dx = -dx; dy = -dy; dz = -dz; }
        const float flat = std::hypot(dx, dz);
        add(out, p.row, c, mul(about(1, -std::atan2(dz, dx)), about(2, std::atan2(dy, flat))), t.dark ? 64u : 0u);
        if (p.body && !out.empty()) lain.push_back({p.row, out.back()});
        if (p.body && flat > 1) made.push_back({c[0], c[1], c[2], dx / flat, dz / flat, p.pivot + 2.8f * kM, speed, &w == &t.train[0] ? 0 : &w == &t.train[1] ? 1 : 2,
                                      t.wait[&w == &t.train[0] ? 0 : &w == &t.train[1] ? 1 : 2],
                                      speed >= 0 ? p.off < 12 * kM : p.off > w.length - 12 * kM, p.row, p.way < 0 ? 1.f : -1.f});
    }
}

// How far a train is from where it stops, that many seconds before it does (or after it left), and how fast.
float gone(float s, float top, float rate, float& speed) {
    s = (std::max)(0.f, s);
    const float run = top / rate;
    speed = (std::min)(top, rate * s);
    return s < run ? rate * s * s / 2 : top * run / 2 + top * (s - run);
}

void trains(std::vector<Moving>& out, double step, float hour) {
    if (!t.tracks) return;
    t.clock.advance(step, hour);
    const float l = t.point[t.track[0].first + t.track[0].count - 1].s, stop = l - 5 * kM, top = 15 * kM;
    char* s = t.story;
    for (int i = 0; i < 2; ++i) {
        const Train& w = t.train[i];
        if (w.part.empty()) continue;
        // seconds of its own day: 0 as it comes to a stand
        const float arrive = TrainClock::arrival[i];
        double at = t.clock.phase - arrive;
        if (at < -100) at += TrainClock::period;
        const float stand = TrainClock::departure[i] - arrive + (i ? TrainClock::period : 0);
        float speed = 0, off = 0;
        if (at < 0) off = gone(float(-at), top, .8f * kM, speed);
        else if (at > stand) { off = gone(float(at - stand), top, .6f * kM, speed); speed = -speed; }
        t.wait[i] = at >= 0 && at <= stand ? float(stand - at) : -1.f;
        const float nose = stop - off;
        const bool leaving = at > stand;
        s += std::snprintf(s, size_t(t.story + sizeof t.story - s), "%s%d: %.0f m out at %.0f m/s", i ? ", " : "", i + 1, off / kM, speed / kM);
        if (nose < 0) continue;
        const float cross = l - 85 * kM;
        // The first stands on the down side and crosses over as it leaves, the other as it comes.
        draw(out, w, nose, speed, l, [&](float a, float* p) {
            const float over = i ? leaving ? 1.f : ease((a - cross + 70 * kM) / (70 * kM)) : leaving ? ease((cross - a) / (70 * kM)) : 0.f;
            place(a, over, p);
        });
    }
}

// The shunter pushes its three flats to the end of the docks and fetches them again.
void docks(std::vector<Moving>& out, double step, float hour) {
    if (t.shunter.part.empty()) return;
    const Track* const a = line(4);
    if (!a) return;
    if (hour > 6 && hour < 21 || std::fmod(t.yard, 300.) > 1) t.yard += step;
    const float at = float(std::fmod(t.yard, 300.)), run = 34.f, far_ = 44.f * kM;
    const auto there = [&](float s) { return ease(s / run); };
    const float s = there(at - 20) - there(at - 100) - there(at - 170) + there(at - 250);
    const float ds = there(at + .05f - 20) - there(at - 100 + .05f) - there(at - 170 + .05f) + there(at - 250 + .05f) - s;
    draw(out, t.shunter, t.dock + s * far_, ds * far_ * 20, t.point[a->first + a->count - 1].s, [&](float d, float* p) { along(*a, d, p); });
}

void wheel(std::vector<Moving>& out, double step, float hour) {
    if (t.wheel.empty()) return;
    const float want = hour > 10 && hour < 22.5f ? 1.f : 0.f;
    t.go += (std::min)(1.f, float(step) * .12f) * (want - t.go);
    const Thing* hub = nullptr;
    for (uint32_t r : t.wheel) if (t.bob[t.thing[r].seed].kind == Turns) hub = t.thing + r;
    if (!hub) return;
    t.round_ = std::fmod(t.round_ + float(step) * t.go * t.bob[hub->seed].roll * kPi / 180, 2 * kPi);
    const Q base = lie(*hub);
    for (uint32_t r : t.wheel) {
        const Bob& b = t.bob[t.thing[r].seed];
        if (b.kind == Turns) { add(out, r, hub->p, mul(base, about(2, t.round_))); continue; }
        const float a = b.phase + t.round_;
        float p[3];
        turn(base, b.length * std::cos(a), b.length * std::sin(a), 0, p);
        for (int k = 0; k < 3; ++k) p[k] += hub->p[k];
        add(out, r, p, mul(base, about(2, .05f * t.go * std::sin(float(t.then) * 1.9f + b.phase * 7))));
    }
}

void boats(std::vector<Moving>& out, const Moves& m) {
    const float rough = .45f + 2.f * (std::min)(1.f, m.wind), day = float(std::fmod(m.seconds, 100000.));
    for (size_t i = 0; i < t.boat.size(); ++i) {
        const uint32_t r = t.boat[i];
        const Thing& a = t.thing[r];
        const Bob& b = t.bob[a.seed];
        const float far_ = std::hypot(a.p[0] - m.ex, a.p[2] - m.ez), reach = 170 * kM + 3 * b.length;
        const bool on = far_ < reach * (t.out[i] ? 1.05f : 1.f);
        if (on != (t.out[i] != 0)) { hide(r, on); t.out[i] = on; }
        if (!on) continue;
        // Far off it lies as the file has it, so nothing jumps where the game takes over.
        const float w = 2 * kPi / (std::max)(1.f, b.period), k = rough * ease((reach - far_) / (.25f * reach)), h = kPi / 180 * k;
        const float roll = (std::sin(day * w + b.phase) + .35f * std::sin(day * w * 1.73f + 2 * b.phase)) * b.roll * h * .74f;
        const float pitch = (std::sin(day * w * .81f + 1.7f * b.phase) + .3f * std::sin(day * w * 1.37f)) * b.pitch * h * .77f;
        const float rise = (std::sin(day * w * .9f + b.phase + 1.1f) + .4f * std::sin(day * w * .47f + 3 * b.phase)) * b.heave * k * .71f;
        float wash=0;
#ifdef WITH_RIDES
        wash=boat::nearBoat.wave(a.p[0],a.p[2]); // JOY boat
#endif
        const float p[3] = {a.p[0], a.p[1] + rise + wash*kM, a.p[2]};
        add(out, r, p, mul(mul(lie(a), about(0, roll+wash*(b.roll>5?1.6f:.38f))), about(2, pitch)), t.dark ? 64u : 0u);
        if (far_ < 60 * kM + b.length && !out.empty()) lain.push_back({r, out.back()});
    }
}
}

void moves_draw(std::vector<Moving>& out, const Moves& m) {
    if (!ready() || !start()) return;
    double step = t.then < 0 ? 0 : m.seconds - t.then;
    if (!(step > 0) || step > 1) step = step > 1 ? 1 : 0;
    t.then = m.seconds;
    t.dark = m.lamps > .15f || m.rain > .35f || m.hour < 7.5f || m.hour > 16.5f;
    made.clear(); lain.clear();
    boats(out, m);
    if (!rides::draw(out, m.hour, m.seconds, m.ex, m.ez)) wheel(out, step, m.hour);
#ifdef WITH_RIDES
    wonders::draw(out); // JOY wonder
    nights::draw(out); // JOY night
    lures::draw(out); // JOY lure
    toys::draw(out,m.hour,m.seconds,m.ex,m.ez); // JOY toys
#endif
    trains(out, step, m.hour);
    docks(out, step, m.hour);
    pier::draw(out, m);
    const std::lock_guard<std::mutex> hold(gate);
    published = t.clock;
    has_tracks = t.tracks != 0;
    boxes.swap(made);
    lying.swap(lain);
}

namespace {
void lays(const Lies& l, CarPose& c) {
    c = {};
    std::copy(l.m.p, l.m.p + 3, c.p); std::copy(l.m.q, l.m.q + 4, c.q);
    c.scale = l.m.scale; c.number = int(l.m.mesh); c.rail = int(l.row);
}
}
int moves_round(float x, float y, float z, float reach, CarPose* out, int room) {
    const std::lock_guard<std::mutex> hold(gate);
    size_t mb = 0;
    const auto* mesh = static_cast<const Mesh*>(section("MESH", mb));
    int n = 0;
    for (const Lies& l : lying) {
        const size_t k = size_t(first_prop()) + l.m.mesh;
        const float r = mesh && k < mb / sizeof(Mesh) ? mesh[k].r + std::hypot(mesh[k].c[0], mesh[k].c[2]) : 0.f;
        if (n < room && std::hypot(l.m.p[0] - x, l.m.p[2] - z) < reach + r && std::fabs(l.m.p[1] - y) < 6000.f) lays(l, out[n++]);
    }
    return n;
}
bool moves_pose(int row, CarPose& out) {
    const std::lock_guard<std::mutex> hold(gate);
    for (const Lies& l : lying) if (int(l.row) == row) { lays(l, out); return true; }
    return false;
}

bool moves_push(float& x, float y, float& z, float radius, Touch& touch) {
    if (bus_aboard()) return false;                         // she sits in one
    const std::lock_guard<std::mutex> hold(gate);
    for (const Box& b : boxes) {
        const float dx = x - b.x, dz = z - b.z;
        if (std::fabs(dx) > 6000 || std::fabs(dz) > 6000 || y < b.y - 500 || y > b.y + 3.6f * kM) continue;
        const float s = dx * b.ax + dz * b.az, d = -dx * b.az + dz * b.ax, wide = 1.42f * kM + radius, end = b.half + radius;
        if (std::fabs(s) >= end || std::fabs(d) >= wide) continue;
        const float side = wide - std::fabs(d), ahead = end - std::fabs(s);
        if (side <= ahead) { const float k = d < 0 ? -side : side; x -= b.az * k; z += b.ax * k; }
        else { const float k = s < 0 ? -ahead : ahead; x += b.ax * k; z += b.az * k; }
        touch.vx = b.ax * b.speed; touch.vz = b.az * b.speed; touch.side = d < 0 ? 1.f : -1.f;    // to the right of its axis
        touch.ahead = b.nose && s * b.speed > 0 && ahead < 700;
        return true;
    }
    return false;
}

int moves_heard(const float near_[3], TrainAt out[3], TrainClock* clock) {
    const std::lock_guard<std::mutex> hold(gate);
    if (clock && has_tracks) *clock = published;
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        float best = 1e18f;
        for (const Box& b : boxes) {
            if (b.train != i) continue;
            const float dx = b.x - near_[0], dz = b.z - near_[2], d = dx * dx + dz * dz;
            if (d < best) { best = d; out[n] = {i, {b.x, b.y, b.z}, b.speed / kM, b.wait}; }
        }
        n += best < 1e17f;
    }
    return has_tracks ? n : -1;
}

bool moves_carriage(int row, const float near_[3], Carriage& out) {
    const std::lock_guard<std::mutex> hold(gate);
    float best = 1e18f;
    for (const Box& b : boxes) {
        if (row >= 0 ? int(b.row) != row : b.train > 1) continue;
        const float dx = near_[0] - b.x, dz = near_[2] - b.z, along_ = std::fabs(dx * b.ax + dz * b.az), side = std::fabs(-dx * b.az + dz * b.ax);
        const float d = row >= 0 ? 0.f : std::hypot((std::max)(along_ - b.half, 0.f), (std::max)(side - 1.42f * kM, 0.f)) + (std::max)(std::fabs(near_[1] - b.y) - 700.f, 0.f);
        if (d >= best) continue;
        best = d;
        out = {b.train, int(b.row), {b.x, b.y, b.z}, b.ax * b.lead, b.az * b.lead, b.half, -b.speed / kM, b.wait, d / kM};
    }
    return best < 1e17f;
}

void moves_shut() {
    const std::lock_guard<std::mutex> hold(gate);
    t.thing = nullptr; t.bob = nullptr; t.track = nullptr; t.point = nullptr;
    t.things = t.bobs = t.tracks = t.points = 0;
    t.boat.clear(); t.wheel.clear(); t.out.clear();
    for (Train* w : {&t.train[0], &t.train[1], &t.shunter}) { w->part.clear(); w->length = 0; }
    t.tried = t.on = false;
    t.then = -1;
    has_tracks = false;
    made.clear(); boxes.clear(); lain.clear(); lying.clear();
}
const char* moves_story() { return t.story; }
} }
