// See city_cars.h.
#include "city_gunplay.h" // GUNS
#include "city_cars.h"
#include "city_life.h"
#include "deck.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#include "city_data.h"
#include "city_hurt.h"
#include "city_physics.h"
#include "shortage.h"

namespace trmod { namespace city {
namespace {
struct PartRow { uint32_t kind, mesh, role; float at[3], open; uint32_t pad; };     // CARP
static_assert(sizeof(PartRow) == 32, "CARP of drive.py");
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f;
constexpr int kMost = 24;
constexpr float kHands = 2.2f;                 // a wheel in the hand turns so much more than those on the road

struct Table {                          // of the open city file
    const void* file = nullptr;
    const Thing* thing = nullptr;
    size_t things = 0;
    std::vector<uint32_t> car;          // rows of THNG one can drive
    std::vector<PartRow> part;
    std::vector<const char*> name;      // by number of the thing
    const Mesh* mesh = nullptr;
    const uint8_t* body = nullptr;      // BODY of bodies.py, 48 bytes each, the mass 8 in
    uint32_t first = 0;
    int box = -1, unload[8] = {};
    int glass = -1;                     // the crumbs of a pane, lying on the road
} t;
std::mutex gate;
Driven shown[kMost];
int shown_n = 0;
struct Crumbs { float p[3], yaw; };
Crumbs crumbs[32];
unsigned crumbs_n = 0;                  // laid down so far; the oldest make room

void read_early();
bool table() {
    size_t n = 0;
    const void* f = section("CARP", n);
    if (!f) { t.file = nullptr; return false; }
    if (f == t.file) return true;
    t = {};
    const auto* rows = static_cast<const PartRow*>(f);
    t.part.assign(rows, rows + n / sizeof(PartRow));
    size_t bytes = 0;
    t.thing = static_cast<const Thing*>(section("THNG", bytes));
    t.things = bytes / sizeof(Thing);
    const char* s = static_cast<const char*>(section("PNAM", bytes));
    for (size_t at = 0; s && at < bytes; at += strnlen(s + at, bytes - at) + 1) t.name.push_back(s + at);
    t.mesh = static_cast<const Mesh*>(section("MESH", bytes));
    if (!t.thing || !t.mesh || t.name.empty()) return false;
    t.first = first_prop();
    size_t size = 0;
    t.body = static_cast<const uint8_t*>(section("BODY", size));
    if (size < t.name.size() * 48) t.body = nullptr;
    t.glass = prop("debris.glass");
    t.box = prop("lorry_box");
    char name[] = "unload_1";
    for (int& row : t.unload) { row = prop(name); ++name[7]; }
    std::vector<uint8_t> drives(t.name.size(), 0);
    for (const auto& r : t.part) if (r.kind < drives.size() && r.mesh < drives.size()) drives[r.kind] = 1;
    for (uint32_t i = 0; i < t.things; ++i) {
        const uint32_t k = t.thing[i].mesh - t.first;
        if (k < drives.size() && drives[k]) t.car.push_back(i);
    }
    t.file = f;
    read_early();
    return true;
}

// How high a part hangs, for the shader: bits 16 to 23 of its flags, in steps of 8.
// The haze of a fast wheel's spokes, left and right: drawn in the wheel's place, never by itself.
bool spare_part(const PartRow& r) { return r.role == 8 || r.role == 9; }
uint32_t hangs(const PartRow& r) { return r.role && r.role < 10 ? (std::min)(uint32_t((std::max)(r.at[1], 0.f) / 8.f), 255u) << 16 : 0u; }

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
// The game turns by yaw, then pitch (nose up), then roll, y down; the city has y up, so the last two change sign. A model
// looks along its own -z once the renderer has mirrored it: half a turn more.
Q stance(float yaw, float pitch, float roll) {
    return mul(mul(mul(about(1, yaw), about(0, -pitch)), about(2, -roll)), about(1, kPi));
}
}

void car_kind(int number, char* out, size_t room) {
    if (!room) return;
    out[0] = 0;
    if (number < 0 || size_t(number) >= t.name.size()) return;
    const char* name = t.name[size_t(number)];
    const char* cut = std::strchr(name, '_');
    size_t n = std::strlen(name);
    if (cut && (!std::strcmp(cut, "_worn") || !std::strcmp(cut, "_dented"))) n = size_t(cut - name);
    n = (std::min)(n, room - 1);
    std::memcpy(out, name, n);
    out[n] = 0;
}
bool car_size(const char* kind, CarSize& out) {
    if (!table()) return false;
    for (size_t i = 0; i < t.name.size(); ++i) {
        if (std::strcmp(t.name[i], kind)) continue;
        const Mesh& m = t.mesh[t.first + i];
        out = {};
        out.number = int(i);
        float low = 1e9f, high = -1e9f;
        for (const auto& r : t.part) {
            if (r.kind != i || r.role < 10) continue;
            low = (std::min)(low, r.at[2]); high = (std::max)(high, r.at[2]);
            out.half = (std::max)(out.half, std::fabs(r.at[0]) + 40.f);
            out.wheel = r.at[1];
        }
        if (high < low) return false;
        const float long_ = std::sqrt((std::max)(m.r * m.r - out.half * out.half - 300.f * 300.f, 1.f));      // the mesh's ball, less its width and height
        out.axle_front = high; out.axle_rear = low;
        out.front = m.c[2] + long_; out.rear = long_ - m.c[2];
        return true;
    }
    return false;
}
int spare_car(int number, const std::vector<int>& lent) {
    if (!table()) return -1;
    for (const uint32_t i : t.car)
        if (t.thing[i].reach <= 0 && int(t.thing[i].mesh - t.first) == number && std::find(lent.begin(), lent.end(), int(i)) == lent.end()) return int(i);
    return -1;
}

namespace {
struct Build { bool good = false; float front = 0, rear = 0, half = 300, split = 0, tall = 0; };
Build build_of(uint32_t kind) {         // of a kind that has parts
    Build b;
    float low = 1e9f, high = -1e9f, door = 1e9f;
    for (const PartRow& r : t.part) {
        if (r.kind != kind) continue;
        if (r.role >= 10) { low = (std::min)(low, r.at[2]); high = (std::max)(high, r.at[2]); b.half = (std::max)(b.half, std::fabs(r.at[0]) + 40.f); }
        if (r.role == 3) door = r.at[2];
    }
    if (high < low) return b;
    const Mesh& m = t.mesh[t.first + kind];
    b.tall = (std::min)(2 * m.c[1], 1700.f);
    const float long_ = std::sqrt((std::max)(m.r * m.r - b.half * b.half - b.tall * b.tall * .25f, 1.f));
    b.front = m.c[2] + long_; b.rear = long_ - m.c[2];
    b.split = door < 1e8f ? door : (low + high) * .5f - 60.f;
    b.good = true;
    return b;
}
}
bool car_near(float x, float y, float z, float reach, Parked& out) {
    if (!ready() || !cityphys::ready() || z < kZ0 || !table()) return false;
    const float px = x - kX0, py = kY0 - y, pz = z - kZ0;
    float best = reach;
    out.thing = -1;
    // Those that the city file has near here, and those that have been driven somewhere since.
    int stray[768];
    const int strays = cityphys::strays(stray, 768);
    for (size_t k = 0; k < t.car.size() + size_t(strays); ++k) {
        const uint32_t i = k < t.car.size() ? t.car[k] : uint32_t(stray[k - t.car.size()]);
        const Thing& c = t.thing[i];
        float p[3], q[4];
        if (k < t.car.size() ? std::fabs(c.p[0] - px) > 16384.f || std::fabs(c.p[2] - pz) > 16384.f : !std::binary_search(t.car.begin(), t.car.end(), i)) continue;
        if (!cityphys::where(int(i), p, q)) continue;                   // somebody has it
        const float dx = px - p[0], dz = pz - p[2];
        if (dx * dx + dz * dz > 1.2e7f || py - p[1] > 260.f || p[1] - py > 420.f) continue;      // (not while she stands on it)
        float up[3], ahead[3];
        const Q s = {q[0], q[1], q[2], q[3]};
        turn(s, 0, 1, 0, up);
        turn(s, 0, 0, -1, ahead);
        if (up[1] < .85f) continue;                                     // on its side or roof
        const Build b = build_of(c.mesh - t.first);
        const float yaw = std::atan2(ahead[0], ahead[2]), cs = std::cos(yaw), sn = std::sin(yaw);
        const float side = std::fabs(dx * cs - dz * sn), along = dx * sn + dz * cs;
        const float d = std::hypot((std::max)(side - b.half, 0.f), (std::max)((std::max)(along - b.front, -b.rear - along), 0.f));
        if (d >= best) continue;
        best = d;
        car_kind(int(c.mesh - t.first), out.kind, sizeof out.kind);
        out.thing = int(i);
        out.x = p[0] + kX0; out.y = kY0 - p[1]; out.z = p[2] + kZ0;
        out.yaw = yaw; out.away = d; out.seed = c.seed;
        Moving now;
        if (thing(i, now)) out.seed = now.seed;                         // one of the traffic's has another than the file gave it
    }
    return out.thing >= 0;
}
namespace {
std::vector<Deck> decks;               // by number of the thing
std::vector<uint8_t> decked;
const void* decks_of = nullptr;

// The highest face over each cell of its floor plan.
bool deck_from(const std::vector<float>& corner, Deck& d) {
    const uint32_t corners = uint32_t(corner.size() / 3);
    const auto at = [&](uint32_t k, float* p) { std::memcpy(p, &corner[size_t(k) * 3], 12); };
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (uint32_t k = 0; k < corners; ++k) {
        float p[3]; at(k, p);
        x0 = (std::min)(x0, p[0]); x1 = (std::max)(x1, p[0]); z0 = (std::min)(z0, p[2]); z1 = (std::max)(z1, p[2]);
    }
    if (x1 - x0 < 160.f || z1 - z0 < 160.f || !d.begin(x0, x1, z0, z1)) return false;
    for (uint32_t k = 0; k + 2 < corners; k += 3) {
        float a[3], b[3], e[3];
        at(k, a); at(k + 1, b); at(k + 2, e);
        d.add(a, b, e);
    }
    d.done();
    return true;
}
// The corners lie on the disk. The first car of each kind would hold the game up while they are read, so all kinds one can drive are read when
// the city has opened, on a thread of its own. Whoever is asked for before that is read there and then.
struct Early { const void* of = nullptr; ShapeFile from; std::vector<int> number; std::vector<Deck> deck; std::atomic<bool> done{false}; };
std::shared_ptr<Early> early;
void read_early() {
    auto e = std::make_shared<Early>();
    e->of = t.file;
    if (!shape_file(e->from)) return;
    std::vector<uint8_t> has(t.name.size(), 0);
    for (uint32_t i : t.car) has[t.thing[i].mesh - t.first] = 1;
    for (const PartRow& r : t.part) if (r.kind < has.size()) has[r.kind] = 1;
    for (size_t k = 0; k < has.size(); ++k) if (has[k]) e->number.push_back(int(k));
    e->deck.resize(e->number.size());
    try {
        std::thread([e] {
            // (what is thrown in a thread and caught by nobody ends the game: then they are read when they are asked for)
            shortage::spare(shortage::Tick, [&] {
            std::vector<float> corner;
            for (size_t k = 0; k < e->number.size(); ++k) if (!shape(e->from, unsigned(e->number[k]), corner) || !deck_from(corner, e->deck[k])) e->deck[k] = {};
            e->done.store(true, std::memory_order_release);
            });
        }).detach();
        early = e;
    } catch (...) {}                    // no thread to be had: read when they are asked for
}
const Deck* deck_of(const CarPose& c) {
    if (c.deck) return c.deck;
    if (!table() || c.number < 0 || size_t(c.number) >= t.name.size()) return nullptr;
    if (decks_of != t.file) { decks.assign(t.name.size(), {}); decked.assign(t.name.size(), 0); decks_of = t.file; }
    if (early && (early->of != t.file || early->done.load(std::memory_order_acquire))) {
        for (size_t k = 0; early->of == t.file && k < early->number.size(); ++k) {
            const size_t n = size_t(early->number[k]);
            if (!decked[n]) { decks[n] = std::move(early->deck[k]); decked[n] = 1; }        // (one that is in use stays where it is)
        }
        early.reset();
    }
    Deck& d = decks[size_t(c.number)];
    if (decked[size_t(c.number)]) return d.empty() ? nullptr : &d;
    decked[size_t(c.number)] = 1;
    std::vector<float> corner;
    return shape(unsigned(c.number), corner) && deck_from(corner, d) ? &d : nullptr;
}

// ---- springs. Down at a point x, z of its own axes: y + rx z + rz x.
struct Give { int thing = -1, slot = -1; float y = 0, rx = 0, rz = 0, vy = 0, vx = 0, vz = 0, kilos = 0, x = 0, z = 0; bool loaded = false; };
Give gives[8];                          // control thread
struct Sag { int thing, slot; float y, rx, rz; Moving at; };
Sag sags[8];                            // the same for the renderer, under the gate
int sags_n = 0;
constexpr float kSpring = 8.6f, kDamp = .22f;                       // of a car's body on its wheels: 1.4 swings a second, dying away in two
bool sag_of(int thing, int slot, Sag& out) {
    const std::lock_guard<std::mutex> hold(gate);
    for (int i = 0; i < sags_n; ++i) if (sags[i].thing == thing && sags[i].slot == slot) { out = sags[i]; return true; }
    return false;
}
Q settled(const Q& stands, const Sag& s) { return mul(stands, mul(about(0, -s.rx), about(2, -s.rz))); }
float mass_of(int number) {
    float m = 1200;
    if (t.body && number >= 0) std::memcpy(&m, t.body + size_t(number) * 48 + 8, 4);
    return m > 60 ? m : 1200.f;
}
Give* give_of(const CarPose& c, bool make) {
    if (c.thing < 0 && c.slot < 0) return nullptr;
    Give* free_ = nullptr;
    for (Give& g : gives) {
        if (g.thing == c.thing && g.slot == c.slot) return &g;
        if (g.thing < 0 && g.slot < 0 && !free_) free_ = &g;
    }
    if (!make || !free_) return nullptr;
    *free_ = {};
    free_->thing = c.thing; free_->slot = c.slot;
    return free_;
}
// Where a level point lies on the thing (its own axes), and its own floor under that point.
bool into_axes(const CarPose& c, float x, float z, float& lx, float& lz, float& dy, float& upright) {
    const Q back = {-c.q[0], -c.q[1], -c.q[2], c.q[3]}, q = {c.q[0], c.q[1], c.q[2], c.q[3]};
    float up[3], l[3];
    turn(q, 0, 1, 0, up);
    if (up[1] < .8f) return false;                                  // it lies on its side
    const float dx = (x - c.p[0]) / c.scale, dz = (z - c.p[2]) / c.scale;
    dy = -(up[0] * dx + up[2] * dz) / up[1];
    turn(back, dx, dy, dz, l);
    lx = l[0]; lz = -l[2]; upright = up[1];
    return true;
}
}
CarTop car_top(const CarPose& c, float x, float z) {
    CarTop out;
    const Deck* const s = deck_of(c);
    float lx, lz, dy, upright;
    // A vertex v goes to p + q (v.x, v.y, -v.z) scale. On a slope the point's height matters little for where it lies on the car.
    if (!s || !into_axes(c, x, z, lx, lz, dy, upright)) return out;
    const Give* const g = give_of(c, false);
    const float x1 = s->x0 + s->nx * s->cell, z1 = s->z0 + s->nz * s->cell, least = c.rail >= 0 ? -900.f : 150.f;
    const auto height_ = [&](float a, float b) { return c.p[1] + (dy + s->at(a, b) - (g ? g->y + g->rx * b + g->rz * a : 0.f)) / upright * c.scale; };
    if (lx > s->x0 && lx < x1 && lz > s->z0 && lz < z1 && s->at(lx, lz) > least) { out.on = true; out.top = height_(lx, lz); }
    const float in = 90.f, ex = (std::min)((std::max)(lx, s->x0 + in), x1 - in), ez = (std::min)((std::max)(lz, s->z0 + in), z1 - in);
    out.rim = height_(ex, ez);
    if (out.rim < c.p[1] - 1e6f) out.rim = 0;
    return out;
}
bool car_rise(const CarPose& c, float x, float z, float& gx, float& gz) {
    const Deck* const s = deck_of(c);
    float lx, lz, dy, upright, a, b;
    if (!s || !into_axes(c, x, z, lx, lz, dy, upright)) return false;
    s->rise(lx, lz, a, b);
    // The slope of its skin and of the way it stands, as one plane.
    const Q q = {c.q[0], c.q[1], c.q[2], c.q[3]};
    float n[3];
    turn(q, -a, 1, b, n);                                           // (its axes are the mirror image of the city's in z)
    if (n[1] < .05f) return false;
    gx = -n[0] / n[1]; gz = -n[2] / n[1];
    return true;
}
void car_weigh(const CarPose& c, float x, float z, float kilos) {
    Give* const g = give_of(c, true);
    float lx, lz, dy, upright;
    if (!g || !into_axes(c, x, z, lx, lz, dy, upright)) return;
    g->kilos = kilos; g->x = lx; g->z = lz; g->loaded = true;
}
void car_drop(const CarPose& c, float x, float z, float kilos, float speed) {
    Give* const g = give_of(c, true);
    float lx, lz, dy, upright;
    if (!g || !into_axes(c, x, z, lx, lz, dy, upright)) return;
    const float share = 1.2f * kilos * speed * 434.f / (30.f * mass_of(c.number));    // units a tick that the body takes over
    g->vy += share; g->vx += share * lz / 7.e5f; g->vz += share * lx / 1.6e5f;
}
void cars_springs() {
    Sag out[8];
    int n = 0;
    for (Give& g : gives) {
        if (g.thing < 0 && g.slot < 0) continue;
        CarPose c;
        c.thing = g.thing; c.slot = g.slot;
        const bool there = g.thing >= 0 ? cityphys::where(g.thing, c.p, c.q) : life_pose(g.slot, c);
        if (!there) { g = {}; continue; }
        const int number = g.thing >= 0 ? int(t.thing[g.thing].mesh - t.first) : c.number;
        const float still = g.loaded ? 1.5f * g.kilos * 9.81f * 434.f / (mass_of(number) * kSpring * kSpring) : 0.f, dt = 1 / 30.f;
        const auto spring = [&](float& at, float& v, float rest) {
            v += (kSpring * kSpring * (rest - at) * dt - 2 * kDamp * kSpring * v) * dt;
            at += v;
        };
        spring(g.y, g.vy, still); spring(g.rx, g.vx, still * g.z / 7.e5f); spring(g.rz, g.vz, still * g.x / 1.6e5f);
        g.y = (std::max)(-30.f, (std::min)(55.f, g.y)); g.rx = (std::max)(-.05f, (std::min)(.05f, g.rx)); g.rz = (std::max)(-.09f, (std::min)(.09f, g.rz));
        const bool quiet = !g.loaded && std::fabs(g.y) < .5f && std::fabs(g.vy) < .1f && std::fabs(g.rx) < .0006f && std::fabs(g.rz) < .0012f;
        g.loaded = false;
        if (quiet) { g = {}; continue; }
        Sag& s = out[n++];
        s = {g.thing, g.slot, g.y, g.rx, g.rz, {}};
        std::copy(c.p, c.p + 3, s.at.p); std::copy(c.q, c.q + 4, s.at.q);
    }
    const std::lock_guard<std::mutex> hold(gate);
    std::copy(out, out + n, sags); sags_n = n;
}
int cars_round(float x, float y, float z, float reach, CarPose* out, int room) {
    if (!ready() || !cityphys::ready() || !table()) return 0;
    int stray[768], n = 0;
    const int strays = cityphys::strays(stray, 768);
    for (size_t k = 0; k < t.car.size() + size_t(strays) && n < room; ++k) {
        const uint32_t i = k < t.car.size() ? t.car[k] : uint32_t(stray[k - t.car.size()]);
        const Thing& c = t.thing[i];
        if (k < t.car.size()) { if (std::fabs(c.p[0] - x) > reach || std::fabs(c.p[2] - z) > reach) continue; }
        else if (!std::binary_search(t.car.begin(), t.car.end(), i)) continue;
        CarPose& a = out[n];
        a = {};
        if (!cityphys::where(int(i), a.p, a.q)) continue;
        if (std::fabs(a.p[0] - x) > reach || std::fabs(a.p[2] - z) > reach || std::fabs(a.p[1] - y) > 2600.f) continue;
        bool twice = false;
        for (int j = 0; j < n; ++j) twice |= out[j].thing == int(i);
        if (twice) continue;
        a.number = int(c.mesh - t.first); a.thing = int(i); a.slot = -1; a.scale = c.scale / 4096.f;
        ++n;
    }
    return n;
}
void car_pose(float x, float y, float z, float yaw, float pitch, CarPose& out) {
    const Q s = stance(yaw, pitch, 0.f);
    out = {};
    out.p[0] = x; out.p[1] = y; out.p[2] = z;
    out.q[0] = s.x; out.q[1] = s.y; out.q[2] = s.z; out.q[3] = s.w;
    out.scale = 1;
}
bool car_take(int thing) { return cityphys::take(thing); }
void car_park(int thing, float x, float y, float z, float yaw, float pitch, float roll) {
    const float p[3] = {x - kX0, kY0 - y, z - kZ0};
    const Q s = stance(yaw, pitch, roll);
    const float q[4] = {s.x, s.y, s.z, s.w};
    cityphys::put(thing, p, q);
}

// GUNS: the tyre collapses at its contact patch. Let the body down at that corner.
static float flat(const Hurt& h, const PartRow& r) {
    const unsigned bits=(h.broken>>24)&15u;
    if(!bits) return 0;
    if(r.role>=10) return r.role<14 && (bits & (1u<<(r.role-10))) ? 40.f : 0.f;
    return 17.f;
}
void car_moving(std::vector<Moving>& out, int number, const float at[3], float yaw, float pitch, float wheel, float steer, uint32_t tint, uint32_t seed,
                uint32_t flags, bool near_, int slot, uint8_t doors, float open, float lean, float dive, float shutter) {
    if (!table() || number < 0) return;
    const Q stands = stance(yaw, pitch, 0.f);
    Sag sag = {};
    const bool gives_ = slot >= 0 && sag_of(-1, slot, sag);
    // Springs move the body, never the tyre contact patches.
    const Q tilted = lean || dive ? stance(yaw, pitch + dive, lean) : stands;
    const Q body = gives_ ? settled(tilted, sag) : tilted;
    Hurt damage;
    const bool worn=slot>=0 && near_ && hurt(0x40000000|(slot<<16)|int(seed&65535),damage); // GUNS
    const float split=worn ? build_of(uint32_t(number)).split : 0;
    near_ |= gives_ || (doors && open > 0);
    const auto add = [&](uint32_t mesh, const float* p, const Q& q) {
        Moving m = {};
        std::memcpy(m.p, p, sizeof m.p);
        m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
        m.mesh = mesh; m.tint = tint; m.seed = seed; m.flags = flags; m.scale = 1.f;
        out.push_back(m);
    };
    if (!near_) { add(uint32_t(number), at, body); return; }
    for (const PartRow& r : t.part) {
        if (r.kind != uint32_t(number) || spare_part(r)) continue;
        Q q = body;
        if (r.role >= 10) {
            q = stands;
            if (r.role < 12) q = mul(q, about(1, steer));
            q = mul(q, about(0, -wheel));
        }
        float p[3];
        if (r.role && r.role < 7 && doors >> r.role & 1) {
            const float a = r.open * open * (kPi / 180);
            q = mul(q, r.role <= 4 ? about(1, r.role & 1 ? a : -a) : about(0, r.role == 5 ? a : -a));
        }
        turn(r.role >= 10 ? stands : body, r.at[0], r.at[1], -r.at[2], p);
        for (int k = 0; k < 3; ++k) p[k] += at[k];
        if (gives_ && r.role < 10) p[1] -= sag.y;
        const int up = int(shutter * 8 + .5f);
        const int back = !r.role && number == t.box && up > 0 && up <= 8 ? t.unload[up - 1] : -1;
        add(back < 0 ? r.mesh : uint32_t(back), p, q);
        out.back().flags |= hangs(r);
        if(worn) {
            out.back().p[1]-=flat(damage,r);
            if(r.role<10) out.back().flags |= hurt_row(damage,r.at,split)<<24;
        }
    }
}

// ---------------------------------------------------------------------------------------------- damage
namespace {
int kind_of(int thing) {
    if (!table() || thing < 0 || size_t(thing) >= t.things) return -1;
    const uint32_t k = t.thing[thing].mesh - t.first;
    for (const PartRow& r : t.part) if (r.kind == k) return int(k);
    return -1;
}
// From the city into the car's own axes, x to its left.
bool into(int thing, const float* at, const float* way, float* a, float* w) {
    float p[3], q[4];
    if (!cityphys::where(thing, p, q)) return false;
    const Q back = {-q[0], -q[1], -q[2], q[3]};
    turn(back, at[0] - p[0], at[1] - p[1], at[2] - p[2], a);
    a[2] = -a[2];
    if (!way) return true;
    turn(back, way[0], way[1], way[2], w);
    w[2] = -w[2];
    return true;
}
void strew(int thing) {                 // under it, as far as anybody can tell
    float p[3], q[4];
    if (t.glass < 0 || !cityphys::where(thing, p, q)) return;
    const std::lock_guard<std::mutex> hold(gate);
    Crumbs& c = crumbs[crumbs_n++ % 32];
    c.p[0] = p[0]; c.p[1] = p[1] + 3; c.p[2] = p[2];
    c.yaw = float(crumbs_n % 7);
}
void strew_at(float x, float y, float z) {
    if (t.glass < 0) return;
    const std::lock_guard<std::mutex> hold(gate);
    Crumbs& c = crumbs[crumbs_n++ % 32];
    c.p[0] = x; c.p[1] = height(x + kX0, z + kZ0) + 3; c.p[2] = z;
    if (std::fabs(c.p[1] - y) > 900) c.p[1] = y;                // a bridge, a quay's lower floor
    c.yaw = float(crumbs_n % 7);
}
// a: where; w: the way in, unit; much 0..1.
uint32_t batter(int thing, const Build& b, const float* a, const float* w, float much) {
    Dent d;
    std::copy(a, a + 3, d.at); std::copy(w, w + 3, d.way);
    d.depth = 20 + 85 * much; d.reach = 150 + 260 * much;
    hurt_dent(thing, d);
    const bool front = a[2] > b.front * .62f, rear = a[2] < -b.rear * .62f, left = a[0] > b.half * .25f, right = a[0] < -b.half * .25f;
    uint32_t bits = 0;
    if (much > .1f && a[1] < 560) {
        if (front) bits |= (right ? 0u : uint32_t(LampFrontLeft)) | (left ? 0u : uint32_t(LampFrontRight));
        if (rear) bits |= (right ? 0u : uint32_t(LampRearLeft)) | (left ? 0u : uint32_t(LampRearRight));
    }
    if (front && much > .32f) bits |= PaneFront;
    if (front && much > .72f) bits |= PaneFront << 1;
    if (rear && much > .3f) bits |= PaneRear << 1;
    if (!front && !rear && much > .22f) bits |= uint32_t(left ? (a[2] > b.split ? PaneLeftFront : PaneLeftRear) : (a[2] > b.split ? PaneRightFront : PaneRightRear)) << 1;
    if (front && much > .8f) bits |= PartOff << 5;
    if (rear && much > .85f) bits |= PartOff << 6;
    return hurt_break(thing, bits);
}
constexpr uint32_t kTempered = (PaneRear | PaneLeftFront | PaneLeftRear | PaneRightFront | PaneRightRear) << 1;
}

void car_struck(int thing, const float at[3], const float* way, float speed) {
    const int kind = kind_of(thing);
    if (kind < 0 || !(speed > 1.4f)) return;
    const Build b = build_of(uint32_t(kind));
    float a[3], w[3];
    if (!b.good || !into(thing, at, way, a, w)) return;
    // On the skin of it, and in level with the bumpers when only its middle height is known.
    a[0] = (std::max)(-b.half, (std::min)(b.half, a[0])); a[2] = (std::max)(-b.rear, (std::min)(b.front, a[2]));
    a[1] = (std::max)(130.f, (std::min)(b.tall, a[1]));
    if (!way) {
        const float x = std::fabs(a[0]) / b.half, z = a[2] > 0 ? a[2] / b.front : -a[2] / b.rear;
        w[0] = w[1] = w[2] = 0;
        if (a[1] > b.tall * .9f) w[1] = -1; else if (x > z) w[0] = a[0] > 0 ? -1.f : 1.f; else w[2] = a[2] > 0 ? -1.f : 1.f;
    }
    const uint32_t fresh = batter(thing, b, a, w, (std::min)(1.f, (speed - 1.2f) / 9.f));
    if (fresh & (kTempered | LampFrontLeft | LampFrontRight | LampRearLeft | LampRearRight)) strew_at(at[0], at[1], at[2]);
}
int car_round(int thing, const float at[3], const float way[3], const CarPose* moving) { // GUNS
    const int kind = moving ? moving->number : kind_of(thing);
    if (kind < 0) return -1;
    const Build b = build_of(uint32_t(kind));
    float a[3], w[3];
    if (!b.good) return -1;
    if (moving) {
        const auto* q=moving->q;
        const Q back={-q[0],-q[1],-q[2],q[3]};
        turn(back,at[0]-moving->p[0],at[1]-moving->p[1],at[2]-moving->p[2],a);
        turn(back,way[0],way[1],way[2],w);
        a[2]=-a[2]; w[2]=-w[2];
    } else if (!into(thing, at, way, a, w)) return -1;
    for (const auto& r:t.part) if (r.kind==uint32_t(kind) && r.role>=10 && r.role<14 &&
        std::fabs(a[0]-r.at[0])<155 && std::hypot(a[1]-r.at[1],a[2]-r.at[2])<r.at[1]+12) {
        hurt_break(thing,1u<<(r.role+14));
        return cityphys::RUBBER;
    }
    bool windscreen=false;
    const bool ends = a[2] > b.front - 130 || a[2] < 130 - b.rear;
    if (ends && a[1] > 190 && a[1] < 430 && std::fabs(a[0]) > b.half * .42f) {
        const uint32_t lamp = a[2] > 0 ? (a[0] > 0 ? LampFrontLeft : LampFrontRight) : (a[0] > 0 ? LampRearLeft : LampRearRight);
        if (hurt_break(thing, lamp)) { strew_at(at[0], at[1], at[2]); return cityphys::GLASS; }
    }
    if (a[1] > b.tall * .60f && a[1] < b.tall * .93f && a[2] < b.front * .62f) {     // the glass, or a post between
        const bool side = std::fabs(a[0]) > b.half * .70f;
        // GUNS. Keep the first strike as the centre of the crazing, let the next one take the pane out.
        const uint32_t pane = !side ? (w[2] < 0 ? PaneFront : PaneRear) :
            (a[0] > 0 ? (a[2] > b.split ? PaneLeftFront : PaneLeftRear) : (a[2] > b.split ? PaneRightFront : PaneRightRear));
        if(!hurt_break(thing,pane)) {
            if(hurt_break(thing,pane<<1)) strew_at(at[0],at[1],at[2]);
            return cityphys::GLASS;
        }
        windscreen=true;
    }
    Dent d;
    std::copy(a, a + 3, d.at); std::copy(w, w + 3, d.way);
    d.depth = 5; d.reach = 20;
    hurt_dent(thing, d);
    return windscreen ? fight::Crazed : int(cityphys::STEEL);
}
bool car_shot(int thing, const float at[3], const float way[3]) {
    return car_round(thing,at,way)>=0;
}
void car_dent(int thing, float x, float y, float z, float depth) {
    const int kind = kind_of(thing);
    if (kind < 0 || !(depth > .02f)) return;
    const Build b = build_of(uint32_t(kind));
    if (!b.good) return;
    float a[3] = {(std::max)(-b.half, (std::min)(b.half, -x)), (std::max)(130.f, (std::min)(b.tall, -y)), (std::max)(-b.rear, (std::min)(b.front, z))}, w[3] = {};
    const float u = std::fabs(a[0]) / b.half, v = a[2] > 0 ? a[2] / b.front : -a[2] / b.rear;
    if (u > v) w[0] = a[0] > 0 ? -1.f : 1.f; else w[2] = a[2] > 0 ? -1.f : 1.f;
    Dent d;
    std::copy(a, a + 3, d.at); std::copy(w, w + 3, d.way);
    d.depth = 20 + 85 * depth; d.reach = 150 + 260 * depth;
    hurt_dent(thing, d);
}
void car_break(int thing, uint32_t bits) {
    if (kind_of(thing) >= 0 && (hurt_break(thing, bits) & kTempered)) strew(thing);
}

bool car_worn(std::vector<Moving>& out, int thing, const Moving& whole) {
    Hurt h;
    Sag sag = {};
    const bool worn = hurt(thing, h), gives_ = sag_of(thing, -1, sag);
    if (!worn && !gives_) return false;
    const int kind = kind_of(thing);
    if (kind < 0) return false;
    const Build b = build_of(uint32_t(kind));
    const Q stands = {whole.q[0], whole.q[1], whole.q[2], whole.q[3]}, body = gives_ ? settled(stands, sag) : stands;
    bool any = false;
    for (const PartRow& r : t.part) {
        if (r.kind != uint32_t(kind) || spare_part(r) || (worn && r.role && r.role < 7 && h.broken & PartOff << r.role)) continue;
        any = true;
        Moving m = whole;
        const Q& q = r.role >= 10 ? stands : body;
        turn(q, r.at[0], r.at[1], -r.at[2], m.p);
        for (int k = 0; k < 3; ++k) m.p[k] += whole.p[k];
        if (gives_ && r.role < 10) m.p[1] -= sag.y;
        if (worn) m.p[1] -= flat(h,r); // GUNS
        m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
        m.mesh = r.mesh;
        m.flags = (m.flags & 0xFFFFu) | hangs(r) | (worn && r.role < 10 ? hurt_row(h, r.at, b.split) << 24 : 0u);
        out.push_back(m);
    }
    return any;
}
void cars_give(std::vector<Moving>& out, const std::vector<uint32_t>& done) {
    static std::vector<uint32_t> away;                              // hidden in the file because it is drawn here
    Sag now[8];
    int n;
    { const std::lock_guard<std::mutex> hold(gate); n = sags_n; std::copy(sags, sags + n, now); }
    for (size_t i = 0; i < away.size();) {
        const uint32_t thing_ = away[i];
        const bool goes_on = std::any_of(now, now + n, [&](const Sag& s) { return s.thing == int(thing_); }) && std::find(done.begin(), done.end(), thing_) == done.end();
        if (goes_on) { ++i; continue; }
        if (std::find(done.begin(), done.end(), thing_) == done.end()) hide(thing_, false);
        away[i] = away.back(); away.pop_back();
    }
    for (int i = 0; i < n; ++i) {
        if (now[i].thing < 0 || std::find(done.begin(), done.end(), uint32_t(now[i].thing)) != done.end()) continue;
        Moving m;
        if (!thing(unsigned(now[i].thing), m)) continue;
        std::copy(now[i].at.p, now[i].at.p + 3, m.p); std::copy(now[i].at.q, now[i].at.q + 4, m.q);
        if (!car_worn(out, now[i].thing, m)) continue;
        if (std::find(away.begin(), away.end(), uint32_t(now[i].thing)) == away.end()) { hide(uint32_t(now[i].thing), true); away.push_back(uint32_t(now[i].thing)); }
    }
}

void cars_show(const Driven* list, int n) {
    const std::lock_guard<std::mutex> hold(gate);
    shown_n = (std::min)(n, kMost);
    std::copy(list, list + shown_n, shown);
}
bool cars_near(float x, float z, float blocks) {
    const std::lock_guard<std::mutex> hold(gate);
    return std::any_of(shown, shown + shown_n, [&](const Driven& d) { return d.thing >= 0 && std::hypot(d.p[0] - x, d.p[2] - z) < blocks * 1024.f; });
}
void cars_draw(std::vector<Moving>& out, float f) {
    Driven now[kMost];
    Crumbs lie[32];
    int n;
    unsigned lies;
    {
        const std::lock_guard<std::mutex> hold(gate);
        n = shown_n;
        std::copy(shown, shown + n, now);
        lies = (std::min)(crumbs_n, 32u);
        std::copy(crumbs, crumbs + lies, lie);
    }
    if ((!n && !lies) || !table()) return;
    static std::vector<Shade> ground;
    ground.clear();
    for (unsigned i = 0; i < lies && t.glass >= 0; ++i) {
        const Q q = about(1, lie[i].yaw);
        Moving m = {};
        std::copy(lie[i].p, lie[i].p + 3, m.p);
        m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
        m.mesh = uint32_t(t.glass); m.tint = 0xFFFFFFFFu; m.scale = 1.f;
        out.push_back(m);
    }
    for (int i = 0; i < n; ++i) {
        const Driven& d = now[i];
        if (d.thing < 0 || size_t(d.thing) >= t.things) continue;
        Moving c;                                               // with the colour the traffic gave it, if any
        if (!thing(unsigned(d.thing), c)) continue;
        const uint32_t kind = c.mesh;
        const float yaw = d.yaw0 + std::remainder(d.yaw - d.yaw0, 2 * kPi) * f;
        const Q body = stance(yaw, d.pitch, d.roll);
        Hurt h;
        const bool worn = !d.burnt && hurt(d.thing, h);
        const float split = worn ? build_of(kind).split : 0.f;
        const float at[3] = {d.p0[0] + (d.p[0] - d.p0[0]) * f - kX0, kY0 - d.p0[1] - (d.p[1] - d.p0[1]) * f, d.p0[2] + (d.p[2] - d.p0[2]) * f - kZ0};
        if (at[2] < -8192.f && ground.size() < 24) {
            const Build b = build_of(kind);
            ground.push_back({{at[0], at[1], at[2]}, {body.x, body.y, body.z, body.w}, b.half, b.front, b.rear});
        }
        for (const PartRow& r : t.part) {
            if (r.kind != kind || spare_part(r) || (worn && r.role && r.role < 7 && h.broken & PartOff << r.role)) continue;
            Q q = body;
            float y = r.at[1];
            uint32_t mesh = r.mesh;
            if (r.role >= 10) {
                const uint32_t w = (std::min)(r.role - 10, 3u);
                const float spin = d.spin0[w] + (d.spin[w] - d.spin0[w]) * f;
                if (std::fabs(d.spin[w] - d.spin0[w]) > .55f)             // wire spokes run together
                    for (const PartRow& z : t.part) if (z.kind == kind && z.role == 8 + (w & 1)) mesh = z.mesh;
                if (w < 2) q = mul(q, about(1, d.steer));
                q = mul(q, about(0, -spin));
                y -= d.drop[w];
            } else if (r.role && r.role < 7 && d.open[r.role] > 0) {     // (an angle below nought: a door hung at its rear edge)
                const float a = r.open * d.open[r.role] * (kPi / 180);
                q = mul(q, r.role <= 4 ? about(1, r.role & 1 ? a : -a) : about(0, r.role == 5 ? a : -a));
            } else if (r.role == 7) {                                     // the wheel she holds: about its pillar, which leans back so far
                const float a = r.open * (kPi / 180), half = d.steer * kHands * .5f, s = std::sin(half);
                q = mul(q, Q{0, std::sin(a) * s, std::cos(a) * s, std::cos(half)});
            }
            Moving m = {};
            turn(body, r.at[0], y, -r.at[2], m.p);
            for (int k = 0; k < 3; ++k) m.p[k] += at[k];
            m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
            m.mesh = mesh;
            m.tint = d.burnt ? 0xF0101214u : c.tint;
            m.seed = c.seed;
            m.flags = d.burnt ? 0u : (d.flags & 0xFFFFu) | hangs(r) | (worn && r.role < 10 ? hurt_row(h, r.at, split) << 24 : 0u);
            m.scale = 1.f;
            out.push_back(m);
        }
    }
    shades(ground.data(), unsigned(ground.size()));
}
} }
