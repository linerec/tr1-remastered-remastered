// See country_life.h.
#define NOMINMAX
#include "country_life.h"
#include "strip.h" // JOY strip

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "city_cars.h"
#include "home_weather.h"
#include "year.h"
#include "year_gl.h"
#include "year_show.h"

namespace trmod {
void log(const char* fmt, ...);
namespace country {
namespace {
using namespace kit;
using yeargl::Glow;
using yeargl::Item;

float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mixed(float a, float b, float k) { return a + (b - a) * k; }
uint32_t stir(uint32_t n) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; return n ^ n >> 16; }
float roll(uint32_t n) { return float(stir(n) & 0xFFFFu) / 65535.f; }

struct Pasture { Herd herd; const Place* place; float seen = 0; };
struct Feeding { float rise = 0, hold = 0; };                              // rooks on a field: 0 pecking .. 1 in the air
struct Tour { const Place* place; std::vector<P2> at; std::vector<float> s; float length = 0; unsigned look = 0, dog = 0; float pace = 1.2f; };
struct State {
    unsigned serial = ~0u;
    bool there = false, meshes = false;
    Life life;
    std::vector<int> mesh;                                                 // of life.model, at the card
    int soft = -1, puff = -1;
    std::vector<Pasture> pasture;
    std::vector<Feeding> feeding;                                          // by place
    std::vector<Tour> tour;                                                // by place, those with a line
    double last = -1;
    float her[3] = {}, her_speed = 0;
    int tractor = -1, plough = -1, trailer = -1;
    unsigned farmer = 0;
    float wheel = 12;
    std::vector<Item> item;
    std::vector<Glow> glow;
    std::vector<city::Person> folk;
    unsigned beasts = 0, people = 0, eyes = 0;
    std::vector<Animal> voice;                                             // what can be heard of this picture
} st;
std::mutex g_lock;
std::vector<Animal> g_animals;
// Lara and whoever walks a footpath (city_crowd.h). His way, his hours and his pace go by the clock, here on the render thread; what
// she does to him is a place beside that, kept by the control thread. Both under g_lock. by the number of his tour.
struct Beside {
    crowd::Nearby by;
    float x = 0, z = 0;                                                    // city units beside his way
    float px = 0, pz = 0;                                                  // as the last picture showed it
    float tight = .8f;                                                     // metres it may be at most
    bool there = false;
};
std::vector<Beside> g_beside;
std::vector<crowd::Body> g_passers;
crowd::Body g_meet;                                                        // for a test: the nearest who is on his way, however far
constexpr int kSitting = 1000;                                             // who only sits has a number from here on, and is not moved
constexpr float kHeard = 130;                              // blocks: as far as a sheep or a rook carries (citysound)

struct Now {                                                               // this picture
    const city::View* v;
    double t; float dt;
    float ex, ey, ez, fx, fy, fz;                                          // the eye and where it looks, city units
    float ox, oz;                                                          // the city's corner in the level
    float hour, night, lamps, wind, to_x, to_z;
    int day, week;
    float far_(float x, float z) const { return std::hypot(x * kBlock - ox - ex, z * kBlock - oz - ez) / kBlock; }
    V3 at(float x, float up, float z) const { return {x * kBlock - ox, up, z * kBlock - oz}; }
    bool shows(V3 p, float r) const { return (p.x - ex) * fx + (p.y - ey) * fy + (p.z - ez) * fz > -r; }
} now;
float up_at(float x, float z, float other = 0) {
    float up = other;
    return height(field(), x * kBlock, z * kBlock, up) || ground(field(), int(std::floor(x + .5f)), int(std::floor(z + .5f)), up) ? up : other;
}
int mesh_of(const char* name) {
    for (size_t i = 0; i < st.life.model.size(); ++i) if (st.life.model[i].name == name) return st.mesh[i];
    return -1;
}
void put(int mesh, V3 p, const Mat& m, float tint = 1, float a = 1, float seed = 0) {
    if (mesh < 0) return;
    Item q;
    q.mesh = mesh;
    const double o[3] = {p.x, p.y, p.z};
    yeargl::place(q, o, m);
    q.tint[0] = q.tint[1] = q.tint[2] = tint;
    q.tint[3] = a;
    q.seed = seed;
    q.reach = 250000;                                                      // whoever puts it looked how far it is
    st.item.push_back(q);
}

bool g_working = false;                                                    // the tractor, as of the last picture
V3 g_tractor;

// ---------------------------------------------------------------------------------------------- the herds
V3 metres(const float* p) { return {p[0] * kMetre, p[1] * kMetre, p[2] * kMetre}; }
struct Parts { int body, neck, head, upper, lower, lie, far_graze, far_stand, far_lie; };
Parts parts_of(const char* kind) {
    const auto f = [&](const char* s) { return mesh_of((std::string(kind) + s).c_str()); };
    return {f("_body"), f("_neck"), f("_head"), f("_upper"), f("_lower"), f("_lie"), f("_far_graze"), f("_far_stand"), f("_far_lie")};
}
void draw_beast(const Beast& b, bool cow, const Parts& k) {
    const Frame& f = st.life.frame[cow];
    const float far_ = now.far_(b.x, b.z);
    if (far_ > 135) return;
    const float up = up_at(b.x, b.z), reach = f.legs[0][2] * kMetre / kBlock, sn = std::sin(b.yaw), cs = std::cos(b.yaw);
    const V3 p = now.at(b.x, up, b.z);
    if (!now.shows(p, 1500)) return;
    ++st.beasts;
    const float tint = (cow ? .92f : .86f) + .16f * roll(b.seed);
    // It stands on its slope: its back goes along with the ground from the hind feet to the fore feet.
    const float rise = (up_at(b.x + sn * reach, b.z + cs * reach, up) - up_at(b.x - sn * reach, b.z - cs * reach, up)) / (2 * reach * kBlock);
    const Mat stand = ry(b.yaw) * rx(-std::atan(rise));
    const bool lies = b.doing == Lies;
    if (st.soft >= 0 && far_ < 60) put(st.soft, p + V3{0, 5, 0}, stand * scale(cow ? 430.f : 260.f, 1, cow ? 640.f : 380.f), 0, lies ? .75f : .55f);
    if (far_ > 26) { put(lies ? k.far_lie : b.head > .5f ? k.far_stand : k.far_graze, p, stand, tint); return; }
    const Gait& g = st.life.gait;
    const float t = float(std::fmod(now.t, 4096.)) + float(b.seed % 997);
    const float look = g.idle(g.look, t * .8f), nod = g.idle(g.nod, t * .8f), size = b.go * (b.doing == Steps ? .75f : 1.f);
    const float neck = mixed(f.graze[0], f.up[0], b.head) + nod * .5f, head = mixed(f.graze[1], f.up[1], b.head) + nod;
    put(lies ? k.lie : k.body, p, stand, tint);
    const Mat n = stand * move(metres(lies ? f.neck_lie : f.neck)) * ry(look * (b.head > .5f ? .8f : .35f)) * rx(neck);
    put(k.neck, p, n, tint);
    put(k.head, p, n * move({0, 0, f.length * kMetre}) * ry(look * .3f) * rx(head), tint);
    if (lies) return;
    for (int i = 0; i < 4; ++i) {
        const Leg l = leg(g, i, b.walked / f.stride, size);
        const Mat a = stand * move(metres(f.legs[i])) * rx(l.upper);
        put(k.upper, p, a, tint);
        put(k.lower, p, a * move({0, -f.knee * kMetre, 0}) * rx(l.lower), tint);
    }
}
void herds() {
    static const char* const kind[4] = {"sheep", "cow0", "cow1", "cow2"};
    Parts parts[4];
    for (int i = 0; i < 4; ++i) parts[i] = parts_of(kind[i]);
    const bool resting = now.night > .55f || (now.hour > 12.2f && now.hour < 14.2f && year::now().warm > 21);
    if (auto path=strip::read(); path.active) for (const auto& b:path.sheep) draw_beast(b,false,parts[0]); // JOY strip
    for (Pasture& q : st.pasture) {
        const Place& a = *q.place;
        if (now.far_(a.x, a.z) > 170) continue;
        if (q.herd.beast.empty()) q.herd.settle(a.seed, a.x, a.z, a.b, a.n, resting);
        const bool seen = now.far_(a.x, a.z) < 60;
        // They make room for the tractor as for her: whichever is nearer.
        const float tx = (g_tractor.x + now.ox) / kBlock, tz = (g_tractor.z + now.oz) / kBlock;
        const bool worked = g_working && std::hypot(tx - a.x, tz - a.z) < std::hypot(st.her[0] - a.x, st.her[2] - a.z);
        q.herd.step(now.dt, worked ? tx : st.her[0], worked ? tz : st.her[2], !worked && st.her_speed > 5 ? 1.9f : 1.f, resting, seen);
        for (const Beast& b : q.herd.beast) draw_beast(b, q.herd.cow, parts[q.herd.cow ? 1 + b.seed % 3 : 0]);
    }
}

// ---------------------------------------------------------------------------------------------- birds
struct Bird { V3 p; float yaw, bank, flap; };
void draw_bird(const Bird& b, int body, int wing, float wings, float tint) {
    if (!now.shows(b.p, 600)) return;
    const Mat m = ry(b.yaw) * rz(-b.bank);
    put(body, b.p, m, tint);
    if (wings <= 0) return;
    const Mat w = move({9, 9, 9}) * rz(b.flap) * scale(wings, 1, 1);
    put(wing, b.p, m * w, tint);
    put(wing, b.p, m * scale(-1, 1, 1) * w, tint);
}
// Somewhere round the place, on its own loop; no two alike, none jumps.
Bird aloft(V3 middle, float wide, float high, uint32_t seed, float speed, bool gull) {
    const float t = float(std::fmod(now.t, 86400.)), s1 = roll(seed), s2 = roll(seed + 1), s3 = roll(seed + 2), s4 = roll(seed + 3), dir = roll(seed + 5) < .72f ? 1.f : -1.f;
    const float r = wide * (.30f + .70f * s1), a = dir * (t * speed / (r * kBlock / kMetre) + s2 * kTau);
    const float k = r * kBlock * (1 + .22f * std::sin(t * .11f + s4 * kTau));
    Bird b;
    b.p = middle + V3{std::cos(a) * k + 2600 * std::sin(t * .023f + s3 * 6), (high + 1.8f * std::sin(t * .31f + s4 * 9) + 9.f * s3) * kMetre, std::sin(a) * k * .8f + 2600 * std::cos(t * .017f + s1 * 6)};
    b.yaw = std::atan2(-std::sin(a) * dir, std::cos(a) * .8f * dir);
    b.bank = -dir * (std::min)(.55f, speed * speed / (r * kBlock / kMetre * 9.8f) * 1.5f);
    const float beat = gull ? 2.7f : 3.7f, work = ease((std::sin(t * .37f + s2 * 40) + std::sin(t * .61f + s3 * 30) + (gull ? -.2f : .9f)) * .8f);
    b.flap = (gull ? .16f : .10f) + work * (gull ? .42f : .62f) * std::sin(t * beat * kTau + s1 * 50);
    return b;
}
void birds() {
    const int rook = mesh_of("rook_body"), rook_wing = mesh_of("rook_wing"), gull = mesh_of("gull_body"), gull_wing = mesh_of("gull_wing");
    const float day = 1 - ease(now.night * 1.5f), wet = now.v->rain > .35f ? .4f : 1.f;
    for (size_t i = 0; i < st.life.place.size(); ++i) {
        const Place& a = st.life.place[i];
        if ((a.kind != Rooks && a.kind != Gulls) || now.far_(a.x, a.z) > 150 || day <= .02f) continue;
        const bool sea = a.kind == Gulls;
        const V3 middle = now.at(a.x, a.up, a.z);
        const int n = int(float(a.n) * day * wet + .5f);
        if (!sea && n && now.far_(a.x, a.z) < kHeard) st.voice.push_back({500 + int(i), 2, {middle.x, middle.y + 900, middle.z}, (std::min)(1.f, float(n) / 12)});
        if (!(a.flags & 1)) {
            for (int k = 0; k < n; ++k) draw_bird(aloft(middle, a.a, a.b, a.seed + uint32_t(k) * 31, sea ? 8.f : 9.5f, sea), sea ? gull : rook, sea ? gull_wing : rook_wing, 1, 1);
            continue;
        }
        // On the field. They go up together when somebody comes, and come down again one after the other.
        Feeding& f = st.feeding[i];
        const float off = std::hypot(st.her[0] - a.x, st.her[2] - a.z) - a.a;
        if (off < (st.her_speed > 5 ? 5.f : 9.f)) f.hold = 16;
        f.hold -= now.dt;
        f.rise = (std::max)(0.f, (std::min)(1.6f, f.rise + (f.hold > 0 ? now.dt / 1.7f : -now.dt / 6.f)));
        for (int k = 0; k < n; ++k) {
            const uint32_t s = a.seed + uint32_t(k) * 131;
            const float late = .6f * roll(s + 7), go = ease(f.rise - late);
            const double turn = now.t / (9 + 8 * roll(s + 3)) + roll(s + 4);
            const uint32_t stay = uint32_t(turn);
            const float x = a.x + a.a * (2 * roll(s + stay * 17) - 1), z = a.z + a.a * (2 * roll(s + stay * 29 + 1) - 1), hop = float(turn - stay);
            const float x1 = a.x + a.a * (2 * roll(s + (stay + 1) * 17) - 1), z1 = a.z + a.a * (2 * roll(s + (stay + 1) * 29 + 1) - 1), fly = ease((hop - .86f) / .14f);
            const float gx = mixed(x, x1, fly), gz = mixed(z, z1, fly);
            Bird b = aloft(middle, a.a + 6, 7, s, 9.5f, sea);
            const float yaw = fly > 0 && fly < 1 ? std::atan2(x1 - x, z1 - z) : roll(s + stay) * kTau;
            const V3 g = now.at(gx, up_at(gx, gz, a.up) + 64 + 1300 * fly * (1 - fly) * 4 * .5f, gz);
            const bool air = go > .01f || (fly > 0 && fly < 1);
            b.p = lerp(g, b.p, go);
            if (go < .5f) { b.yaw = yaw; b.bank = 0; }
            if (air) b.flap = .1f + .75f * std::sin(float(std::fmod(now.t, 4096.)) * 4.2f * kTau + float(k));
            draw_bird(b, sea ? gull : rook, sea ? gull_wing : rook_wing, air ? 1.f : 0.f, 1);
        }
    }
}

// ---------------------------------------------------------------------------------------------- smoke, light
void puffs(V3 at, float strength, float tall, float grey, uint32_t seed, int n) {
    if (st.puff < 0 || strength <= .02f) return;
    const V3 z = unit(V3{now.ex, now.ey, now.ez} - at), x = unit(cross({0, 1, 0}, z)), y = cross(z, x);
    for (int k = 0; k < n; ++k) {
        const double life = now.t * (.055 + .02 * roll(seed + 9)) * 7 / tall + double(k) / n + roll(seed);
        const float age = float(life - std::floor(life));
        const uint32_t s = seed + uint32_t(k) * 7 + uint32_t(std::floor(life)) * 101;
        const float w = now.wind, size = (.26f + age * tall * .26f * (.8f + .5f * roll(s))) * kMetre;
        const float side = age * age * tall * (.35f + 3.1f * w) * kMetre, lift = age * tall * (1.05f - .75f * w) * kMetre;
        const V3 p = at + V3{now.to_x * side + 90 * age * std::sin(float(k) + float(now.t)), lift, now.to_z * side + 90 * age * std::cos(float(k) * 2)};
        Mat m;
        for (int i = 0; i < 3; ++i) { m.m[i][0] = (&x.x)[i] * size; m.m[i][1] = (&y.x)[i] * size; m.m[i][2] = (&z.x)[i]; }
        put(st.puff, p, m, grey, .50f * strength * std::pow(1 - age, 1.4f) * (std::min)(1.f, age * 9), float(s % 61));
    }
}
void chimneys() {
    const float cold = ease((15 - year::now().warm) / 8), h = now.hour;
    const float fire = cold * (.45f + .55f * (std::max)(ease((h - 5.7f) / 1) * ease((10 - h) / 1.5f), ease((h - 15.5f) / 1.5f) * ease((23.6f - h) / 1.2f)));
    const float kettle = .55f * (std::max)(ease((h - 6.4f) / .5f) * ease((8.6f - h) / .6f), ease((h - 17) / .6f) * ease((19.4f - h) / .8f));
    for (const Place& a : st.life.place)
        if (a.kind == Smoke && now.far_(a.x, a.z) < 220) puffs(now.at(a.x, a.up, a.z), a.a * (std::max)(fire, kettle), 9, .62f, a.seed, 13);
}
void shine(V3 p, float size, float r, float g, float b, float power, float reach = 260000) { st.glow.push_back({{p.x, p.y, p.z}, size, {r * power, g * power, b * power}, reach}); }
// The lamp of the lighthouse turns once in twenty seconds and looks two ways: a flash every ten.
void lighthouse(const Place& a) {
    const float on = ease(now.lamps * 1.6f) * (std::max)(ease(now.night * 2.5f), ease((now.v->fog - .15f) / .2f) * .8f);
    if (on <= .01f) return;
    const V3 lamp = now.at(a.x, a.up, a.z), eye = V3{now.ex, now.ey, now.ez} - lamp;
    const float turn = float(std::fmod(now.t, 20.)) / 20 * kTau, haze = .5f + 2.4f * (std::min)(.5f, now.v->fog + .3f * now.v->rain);
    shine(lamp, 700, 1, .93f, .74f, .9f * on);
    for (int k = 0; k < 2; ++k) {
        const V3 d{std::sin(turn + k * 3.14159265f), -.012f, std::cos(turn + k * 3.14159265f)};
        const float to = dot(d, unit(eye));
        if (to > .97f) shine(lamp, 1500 + 5200 * std::pow(ease((to - .97f) / .03f), 3.f), 1, .95f, .82f, (.5f + 9 * std::pow(ease((to - .985f) / .015f), 4.f)) * on);
        // The beam itself: long soft sheets one in the other, each turned about it towards the eye, wider as they reach further.
        for (const auto& q : {std::array<float, 3>{9, .55f, .20f}, {26, 1.2f, .13f}, {70, 2.6f, .085f}}) {
            const V3 mid = lamp + d * (q[0] * .47f * kBlock), y = unit(cross(d, V3{now.ex, now.ey, now.ez} - mid));
            if (st.puff < 0 || std::fabs(to) > .995f || !now.shows(mid, q[0] * .5f * kBlock)) continue;
            const V3 z = cross(d, y);
            Mat m;
            for (int i = 0; i < 3; ++i) { m.m[i][0] = (&d.x)[i] * q[0] * kBlock; m.m[i][1] = (&y.x)[i] * q[1] * kBlock; m.m[i][2] = (&z.x)[i]; }
            put(st.puff, mid, m, 1, q[2] * on * (std::min)(1.6f, haze), float(k));
            Item& e = st.item.back();
            e.tint[0] = 1.f; e.tint[1] = 2.1f; e.tint[2] = 5.6f;          // smoke glows like embers: this makes a white lamp of it
            e.glow = .62f;
        }
    }
}
// Glass studs that throw a headlamp's light back where it came from: seen from the driver's seat, and hardly from beside it.
void cats_eyes() {
    const float dark = (std::max)(now.lamps, ease(now.v->rain * 2));
    if (dark <= .02f) return;
    const auto fleet = weather::channel().read();
    struct Ray { V3 p, d; float reach; };
    Ray lamp[weather::capacity];
    int n = 0;
    for (int i = 0; i < fleet.count; ++i) {
        const auto& c = fleet.car[i];
        if (!(c.lamp_mask & 3)) continue;
        const V3 p = {c.x + c.dx * c.length - now.ox, 2560.f - c.y, c.z + c.dz * c.length - now.oz};
        // Only a car whose lamps are near the line of sight can light one for this eye.
        if (std::hypot(p.x - now.ex, p.z - now.ez) < 14 * kBlock) lamp[n++] = {p, {c.dx, 0, c.dz}, c.high_beam ? 90.f : 62.f};
    }
    if (!n) return;
    for (const Place& a : st.life.place) {
        if (a.kind != Eye) continue;
        const float far_ = now.far_(a.x, a.z);
        if (far_ > 95) continue;
        const V3 p = now.at(a.x, a.up, a.z);
        if (!now.shows(p, 0)) continue;
        const V3 to_eye = unit(V3{now.ex, now.ey, now.ez} - p);
        float best = 0;
        for (int i = 0; i < n; ++i) {
            const V3 l = lamp[i].p - p;
            const float d = length(l) / kBlock, on = -dot(unit(l), lamp[i].d);
            if (d > lamp[i].reach || on < .80f) continue;
            const float off = length(to_eye - unit(l));
            const float back = std::exp(-off * off / (.085f * .085f)) + .22f * std::exp(-off * off / (.24f * .24f));
            best = (std::max)(best, back * ease((on - .80f) / .17f) * ease((lamp[i].reach - d) / 22) * (1.6f / (1 + d * d / 900)));
        }
        if (best <= .01f) continue;
        ++st.eyes;
        const bool red = a.flags & 1;
        shine(p, 46 + 26 * best, 1, red ? .06f : .97f, red ? .03f : .84f, 1.5f * best * dark, 110000);
    }
}

// ---------------------------------------------------------------------------------------------- people, the tractor
float along(const Tour& r, float s, float& x, float& z, float& yaw) {      // s metres from its beginning; the yaw there
    const auto it = std::upper_bound(r.s.begin(), r.s.end(), s);
    const size_t i = (std::min)(size_t((std::max)(ptrdiff_t(1), it - r.s.begin())), r.s.size() - 1);
    const float k = r.s[i] > r.s[i - 1] ? (std::max)(0.f, (std::min)(1.f, (s - r.s[i - 1]) / (r.s[i] - r.s[i - 1]))) : 0.f;
    x = mixed(r.at[i - 1].x, r.at[i].x, k); z = mixed(r.at[i - 1].z, r.at[i].z, k);
    yaw = std::atan2(r.at[i].x - r.at[i - 1].x, r.at[i].z - r.at[i - 1].z);
    return yaw;
}
city::Person somebody(unsigned look, float x, float up, float z, float yaw, city::Act act, float walked, float since, uint8_t flags) {
    city::Person q = {};
    const V3 p = now.at(x, up, z);
    q.now.p[0] = p.x; q.now.p[1] = p.y; q.now.p[2] = p.z;
    q.now.yaw = yaw; q.now.walked = walked; q.now.since = since;
    q.now.act = uint8_t(act); q.now.flags = flags;
    q.was = q.now; q.before = uint8_t(act);
    q.look = uint16_t(look);
    return q;
}
// Him beside his way, and his shoulders; who he is for her.
void beside(city::Person& q, Beside& b, float share) {
    b.px += (b.x - b.px) * share; b.pz += (b.z - b.pz) * share;
    for (city::PersonState* o : {&q.was, &q.now}) {
        o->p[0] += b.px; o->p[2] += b.pz;
        o->p[1] = up_at((o->p[0] + now.ox) / kBlock, (o->p[2] + now.oz) / kBlock, o->p[1]);
        const float layer = (std::max)(-.5f, (std::min)(.5f, b.by.turned));
        o->yaw -= b.by.turned - layer;
        o->turned = int8_t(layer / .5f * 127);
        for (int k = 0; k < 2; ++k) o->sway[k] = int8_t(b.by.sway[k] * 127);
    }
}
crowd::Body passer(const city::Person& q, int who, float pace, bool old, bool dog) {
    crowd::Body b = crowd::grown(q.now.p[0], q.now.p[2], q.now.yaw - (q.now.turned / 127.f) * .5f);
    b.y = q.now.p[1];
    b.vx = std::sin(q.now.yaw) * pace * kMetre; b.vz = std::cos(q.now.yaw) * pace * kMetre;
    b.who = who;
    if (old) b.trait |= crowd::Aged;
    if (dog) b.trait |= crowd::Wide;
    if (pace > 0) b.trait |= crowd::Walks;
    return b;
}
void walkers() {
    std::vector<city::Person>& folk = st.folk;
    if (!city::people_ready()) return;
    const std::lock_guard<std::mutex> hold(g_lock);
    g_passers.clear();
    if (g_beside.size() != st.tour.size()) g_beside.assign(st.tour.size(), Beside());
    for (Beside& b : g_beside) b.there = false;                            // foul weather, the evening: nobody finds his place beside the way again
    const float share = (std::min)(1.f, now.dt * 16);
    float far_one = 0;
    g_meet.who = -1;
    static const char* const who[] = {"oldman", "woman", "man", "oldwoman", "youngwoman", "youngman"};
    const bool foul = now.v->rain > .30f || now.v->fog > .5f || now.wind > .8f;
    for (Tour& r : st.tour) {
        const Place& a = *r.place;
        if (a.kind != Walk || foul || now.hour < a.b || now.hour > a.c || r.length < 5) continue;
        // To its end, a while to look about, and back.
        const double lap = r.length / r.pace, rest = 24, turn = std::fmod(now.t + roll(a.seed) * 900, 2 * (lap + rest));
        const bool back = turn >= lap + rest;
        const float in = float(back ? turn - lap - rest : turn), gone = (std::min)(in * r.pace, r.length);
        float x, z, yaw;
        along(r, back ? r.length - gone : gone, x, z, yaw);
        if (back) yaw += 3.14159265f;
        if (in * r.pace < r.length - 8 && (g_meet.who < 0 || now.far_(x, z) < far_one)) {
            const V3 p = now.at(x, up_at(x, z), z);
            far_one = now.far_(x, z);
            g_meet = crowd::grown(p.x, p.z, yaw); g_meet.y = p.y; g_meet.who = int(&r - st.tour.data());
        }
        if (now.far_(x, z) > 140) continue;
        const bool goes = in * r.pace < r.length;
        const float stood = in - float(lap);
        if (!goes) yaw += 3.14159265f * ease((stood - float(rest) + 2.4f) / 2.2f);       // about face before they go again
        const float walked = float(std::fmod(std::floor((now.t + roll(a.seed) * 900) / (2 * (lap + rest))) * 2 * r.length, 4096.)) + (back ? r.length : 0) + gone;
        const bool dog = a.flags & 1;
        const uint8_t flags = uint8_t((dog ? city::PersonDog : 0) | (now.v->rain > .04f ? city::PersonUmbrella : 0));
        const size_t me = size_t(&r - st.tour.data());
        folk.push_back(somebody(r.look, x, up_at(x, z), z, yaw, goes ? city::ActWalk : stood < 14 ? city::ActLookUp : city::ActStand, walked, goes ? in : stood, flags));
        ++st.people;
        Beside& by = g_beside[me];
        by.there = true;
        by.tight = z > 138 && z < 156 ? .4f : .8f;                     // the footbridge (shire/plan.py) has walls
        beside(folk.back(), by, share);
        if (now.far_(x, z) < 12) g_passers.push_back(passer(folk.back(), int(me), goes ? r.pace : 0.f, r.place->n % 6 == 0 || r.place->n % 6 == 3, dog));
        if (dog) {
            const float sn = std::sin(yaw), cs = std::cos(yaw), dx = x + (cs * .42f + sn * .67f) * kMetre / kBlock, dz = z + (-sn * .42f + cs * .67f) * kMetre / kBlock;
            folk.push_back(somebody(r.dog, dx, up_at(dx, dz), dz, yaw, goes ? city::ActDog : city::ActStand, walked, goes ? in : stood, 0));
            for (city::PersonState* o : {&folk.back().was, &folk.back().now}) { o->p[0] += by.px; o->p[2] += by.pz; }        // and his dog with him
            const V3 p = now.at(dx, up_at(dx, dz) + 200, dz);
            if (now.far_(dx, dz) < kHeard) st.voice.push_back({800 + int(&r - st.tour.data()), 3, {p.x, p.y, p.z}, 1});
        }
    }
    for (const Place& a : st.life.place) {
        if (a.kind != Sits || foul || now.v->rain > .03f || now.hour < a.b || now.hour > a.c || year::now().warm < a.d || now.far_(a.x, a.z) > 90) continue;
        folk.push_back(somebody(city::people_look(who[a.seed % 6], a.seed), a.x, a.up, a.z, a.yaw, city::Act(a.n), 0, float(std::fmod(now.t, 4000.)) + float(a.seed % 97), 0));
        if (now.far_(a.x, a.z) < 12) { crowd::Body b = passer(folk.back(), kSitting + int(&a - st.life.place.data()), 0, false, false); b.trait |= crowd::Sits; g_passers.push_back(b); }
        ++st.people;
    }
}
void tractor(std::vector<city::Moving>& props) {
    g_working = false;
    if (st.tractor < 0) return;
    const Place *job = nullptr, *home = nullptr;
    const Tour* way = nullptr;
    const bool hours = (now.hour > 7.6f && now.hour < 12.2f) || (now.hour > 13 && now.hour < 17.4f);
    for (const Tour& r : st.tour) {
        const Place& a = *r.place;
        if (a.kind != Tractor) continue;
        if (!home) home = &a;
        if (now.day >= int(a.a) && now.day <= int(a.b) && hours && now.week < 6 && now.v->rain < .12f && now.v->snow < .1f) { job = &a; way = &r; }
    }
    if (!home) return;
    float x = home->x, z = home->z, yaw = home->yaw, gone = 0, steer = 0;
    if (job) {
        gone = float(std::fmod(now.t * job->c, double(way->length)));
        along(*way, gone, x, z, yaw);
        float ax, az, bx, bz, ya, yb;                                      // the frame follows a line drawn between its axles
        along(*way, std::fmod(gone + 1.2f, way->length), ax, az, ya);
        along(*way, std::fmod(gone - 1.0f + way->length, way->length), bx, bz, yb);
        yaw = std::atan2(ax - bx, az - bz);
        steer = (std::max)(-.6f, (std::min)(.6f, std::remainder(ya - yb, kTau) * 1.1f));
    }
    if (now.far_(x, z) > 170) return;
    const float up = up_at(x, z), sn = std::sin(yaw), cs = std::cos(yaw), l = 1.1f * kMetre / kBlock;
    const float pitch = std::atan((up_at(x + sn * l, z + cs * l, up) - up_at(x - sn * l, z - cs * l, up)) / (2.2f * kMetre));
    const V3 p = now.at(x, up, z);
    const float at[3] = {p.x, p.y, p.z};
    const uint32_t lamps = job && now.lamps > .1f ? 1u : 0u;
    city::car_moving(props, st.tractor, at, yaw, pitch, gone * kMetre / st.wheel, steer, 0xC0FFFFFFu, 7, lamps, now.far_(x, z) < 45);
    if (!job) return;
    const float hx = p.x - sn * 1.55f * kMetre, hz = p.z - cs * 1.55f * kMetre;
    if ((job->flags & 1) && st.plough >= 0) {                              // out of the ground while it turns at the headland
        const float lift = ease((std::fabs(steer) - .10f) / .22f), q[3] = {hx, p.y + lift * .42f * kMetre, hz};
        city::car_moving(props, st.plough, q, yaw, pitch - lift * .105f, 0, 0, 0xC0FFFFFFu, 9, 0, false);
    }
    if ((job->flags & 2) && st.trailer >= 0) {                             // its axle runs after the hitch along the same way
        float tx, tz, ty;
        along(*way, std::fmod(gone - 4.9f + way->length, way->length), tx, tz, ty);
        const V3 m = now.at(tx, up_at(tx, tz, up), tz);
        ty = std::atan2(hx - m.x, hz - m.z);
        const float q[3] = {hx - std::sin(ty) * 3.35f * kMetre, m.y, hz - std::cos(ty) * 3.35f * kMetre};
        city::car_moving(props, st.trailer, q, ty, std::atan((p.y - m.y) / (4.9f * kMetre)), gone * kMetre / 180, 0, 0xC0FFFFFFu, 11, 0, false);
    }
    if (city::people_ready() && now.far_(x, z) < 70) {                     // the man in the cab, his hands on the wheel
        const float sx = p.x - sn * .60f * kMetre, sz = p.z - cs * .60f * kMetre;
        st.folk.push_back(somebody(st.farmer, (sx + now.ox) / kBlock, up + .90f * kMetre, (sz + now.oz) / kBlock, yaw, city::ActTable, 0, float(std::fmod(now.t, 4000.)), 0));
    }
    g_working = true;
    g_tractor = p;
    puffs(p + V3{sn * 480, 1150, cs * 480}, .8f, 2.4f, .16f, 4711, 8);
    const int gull = mesh_of("gull_body"), wing = mesh_of("gull_wing");
    if (job->flags & 1)
        for (uint32_t k = 0; k < 14; ++k) draw_bird(aloft(p - V3{sn * 5200, 0, cs * 5200}, 3.4f, 1.5f, 900 + k * 31, 6.5f, true), gull, wing, 1, 1);
}

void load() {
    st.serial = field_serial();
    st.there = read(field(), st.life);
    st.pasture.clear(); st.tour.clear(); st.mesh.clear();
    st.meshes = false;
    st.feeding.assign(st.life.place.size(), {});
    if (!st.there) { if (!field().h.empty()) log("country: nobody lives there"); return; }
    for (const Place& a : st.life.place) {
        if (a.kind == HerdSpot && a.line >= 0) {
            Pasture q;
            q.herd.cow = a.a > .5f;
            q.herd.field = st.life.line[size_t(a.line)];
            q.place = &a;
            st.pasture.push_back(std::move(q));
        }
        if ((a.kind == Walk || a.kind == Tractor) && a.line >= 0) {
            Tour r;
            r.place = &a;
            r.at = st.life.line[size_t(a.line)];
            if (r.at.size() < 2) continue;
            r.s.assign(1, 0.f);
            for (size_t i = 1; i < r.at.size(); ++i) r.s.push_back(r.s.back() + std::hypot(r.at[i].x - r.at[i - 1].x, r.at[i].z - r.at[i - 1].z) * kBlock / kMetre);
            r.length = r.s.back();
            st.tour.push_back(std::move(r));
        }
    }
    log("country: %zu places, %zu herds, %zu models", st.life.place.size(), st.pasture.size(), st.life.model.size());
}
void arm() {                                                               // what needs the card and the city's own things
    st.meshes = true;
    st.mesh.clear();
    for (const Model& m : st.life.model) st.mesh.push_back(yeargl::add(m.mesh));
    Mesh soft, puff;
    soft.with({0x000000, 1, 0, SHADE}).quad({-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1});
    puff.with({0xFFFFFF, 1, 0, kit::Kind(14)}).sheet(-.5f, -.5f, .5f, .5f, 0);
    st.soft = yeargl::add(soft); st.puff = yeargl::add(puff);
    static const char* const who[] = {"oldman", "woman", "man", "oldwoman", "youngwoman", "youngman"};
    if (city::people_ready())
        for (Tour& r : st.tour) {
            r.look = city::people_look(who[r.place->n % 6], r.place->seed);
            r.dog = city::people_look("dog", r.place->seed);
            const float pace = city::people_pace(r.look, city::ActWalk);
            if (pace > .3f) r.pace = pace;
        }
    city::CarSize size;
    st.tractor = city::car_size("tractor", size) ? size.number : -1;
    if (st.tractor >= 0 && size.wheel > 5) st.wheel = size.wheel;
    st.plough = city::prop("tractor_plough");
    st.trailer = city::prop("farm_trailer");
    if (city::people_ready()) st.farmer = city::people_look("oldman", 1997);
}
}

void life_before(const city::View& v, const float* her, std::vector<city::Moving>& props) {
    st.item.clear(); st.glow.clear(); st.folk.clear(); st.voice.clear();
    st.beasts = st.people = st.eyes = 0;
    if (!yeargl::ready()) { st.meshes = false; return; }
    if (field_serial() != st.serial) load();
    if (!st.there) return;
    double o[3];
    city::origin(o);
    if (v.rows[11] > float(o[2]) + 90 * kBlock || v.under) { st.last = v.seconds; const std::lock_guard<std::mutex> hold(g_lock); g_animals.clear(); g_passers.clear(); return; }   // deep in the town
    if (!st.meshes) arm();
    now.v = &v;
    now.dt = st.last < 0 ? 0.f : float((std::min)(.2, (std::max)(0., v.seconds - st.last)));
    st.last = now.t = v.seconds;
    now.ox = float(o[0]); now.oz = float(o[2]);
    now.ex = v.rows[3] - now.ox; now.ey = float(o[1]) - v.rows[7]; now.ez = v.rows[11] - now.oz;
    now.fx = -v.rows[8]; now.fy = v.rows[9]; now.fz = -v.rows[10];
    now.hour = v.hour; now.night = v.night; now.lamps = v.lamps; now.wind = v.wind;
    const float l = (std::max)(.01f, std::hypot(v.from[0], v.from[1]));
    now.to_x = -v.from[0] / l; now.to_z = -v.from[1] / l;
    now.day = v.day; now.week = year::weekday(v.day);
    if (her) {
        const float x = her[0] / kBlock, z = her[2] / kBlock;
        if (now.dt > 0) st.her_speed += ((std::min)(60.f, std::hypot(x - st.her[0], z - st.her[2]) * kBlock / kMetre / now.dt) - st.her_speed) * .2f;
        st.her[0] = x; st.her[1] = her[1]; st.her[2] = z;
    }
    herds();
    birds();
    chimneys();
    for (const Place& a : st.life.place) {
        if (a.kind == Beam) lighthouse(a);
        if (a.kind == Halo && now.lamps > .02f && now.far_(a.x, a.z) < 200) shine(now.at(a.x, a.up, a.z), a.a, 1, .72f, .38f, .22f * now.lamps);
    }
    cats_eyes();
    walkers();
    tractor(props);
    yearshow::more(st.item, st.glow, st.folk);
    int id = 0;
    for (const Pasture& q : st.pasture)
        for (const Beast& b : q.herd.beast) {
            ++id;
            if (now.far_(b.x, b.z) > kHeard) continue;
            const V3 p = now.at(b.x, up_at(b.x, b.z), b.z);
            st.voice.push_back({id, q.herd.cow, {p.x, p.y + 300, p.z}, b.doing == Walks ? 1.f : b.doing == Lies ? .1f : .4f});
        }
    if (g_working) st.voice.push_back({1000, 5, {g_tractor.x, g_tractor.y + 400, g_tractor.z}, .7f});
    const std::lock_guard<std::mutex> hold(g_lock);
    g_animals = st.voice;
}
void life_close() {
    st = State();
    const std::lock_guard<std::mutex> hold(g_lock);
    g_animals.clear();
    g_passers.clear();
    g_beside.clear();
}
std::string life_story() {
    char t[160];
    snprintf(t, sizeof t, "%u beasts, %u people, %u cat's eyes, %zu items, %zu lights", st.beasts, st.people, st.eyes, st.item.size(), st.glow.size());
    return t;
}
int passers(float x, float y, float z, float reach, crowd::Body* out, int room) {
    const std::lock_guard<std::mutex> hold(g_lock);
    int n = 0;
    for (const crowd::Body& b : g_passers) if (n < room && std::hypot(b.x - x, b.z - z) < reach && std::fabs(b.y - y) < 500) out[n++] = b;
    return n;
}
bool pass_meet(crowd::Body& out) {
    const std::lock_guard<std::mutex> hold(g_lock);
    out = g_meet;
    return out.who >= 0;
}
void pass_nudge(const crowd::Push& p) {
    const std::lock_guard<std::mutex> hold(g_lock);
    if (p.who < 0 || size_t(p.who) >= g_beside.size()) return;
    crowd::Nearby& s = g_beside[size_t(p.who)].by;
    s.px = p.dx; s.pz = p.dz; s.hit = p.body;
    s.rest = (std::max)(s.rest, 1.2f);
    float yaw = 0;
    for (const crowd::Body& b : g_passers) if (b.who == p.who) yaw = b.yaw;
    if (p.hard > 0) crowd::knock(s, {p.nx, p.nz}, yaw, p.hard);
    if (p.touch) { s.aware = 1; s.rest = 2; }
}
void pass_step(const crowd::Her& her, float dt) {
    const std::lock_guard<std::mutex> hold(g_lock);
    for (size_t i = 0; i < g_beside.size(); ++i) {
        Beside& b = g_beside[i];
        crowd::Nearby& s = b.by;
        const crowd::Body* he = nullptr;
        for (const crowd::Body& q : g_passers) if (q.who == int(i)) he = &q;
        if (!b.there) { b.x = b.z = b.px = b.pz = 0; s = {}; continue; }
        if (!he && b.x == 0 && b.z == 0 && s.turned == 0) continue;
        s.rest = (std::max)(0.f, s.rest - dt);
        if (he) {
            const float dx = her.x - he->x, dz = her.z - he->z, d = std::hypot(dx, dz);
            crowd::Manners how;
            how.most = .4f;                                                // a path is narrow: whoever meets there makes room
            how.share = he->trait & crowd::Aged ? .35f : .6f;
            s.aware = d < 9 * kMetre && crowd::in_view(dx, dz, he->yaw) > 0 ? (std::min)(1.f, s.aware + dt / how.delay) : (std::max)(0.f, s.aware - dt / 2.5f);
            crowd::V2 by, go{he->vx, he->vz};
            if (d < 7 * kMetre) {
                if (crowd::size(go) > 1) { crowd::give(s, how, *he, her, go, kMetre, kMetre, dt); by = (go - crowd::V2{he->vx, he->vz}) * dt; }
                else crowd::aside(s, how, *he, her, .35f, (i & 1) != 0, [](float, float) { return true; }, by, dt);
                b.x += by.x; b.z += by.z;
                if (s.u != 0) s.rest = (std::max)(s.rest, .8f);
            } else { s.u = 0; s.turned *= .8f; }
        }
        const float ax = s.px - s.ex, az = s.pz - s.ez, l = std::hypot(ax, az), most = (s.hit ? 48.f : s.px != 0 || s.pz != 0 ? 14.f : 4.f) * kMetre * dt, k = l > most ? most / l : 1.f;
        s.ex += ax * k; s.ez += az * k;
        s.px = s.pz = 0; s.hit = false;
        b.x += s.ex * dt; b.z += s.ez * dt;
        const float off = std::hypot(b.x, b.z), top = b.tight * kMetre;
        if (off > top) { b.x *= top / off; b.z *= top / off; }
        else if (off > 0 && s.rest <= 0) { const float back = (std::max)(0.f, off - .25f * kMetre * dt) / off; b.x *= back; b.z *= back; if (off < 2) b.x = b.z = 0; }
        crowd::swing(s, dt);
        if (std::fabs(s.turned) < .01f && std::fabs(s.turn_v) < .01f) s.turned = 0;
    }
}
int life_animals(Animal* out, int room) {
    const std::lock_guard<std::mutex> hold(g_lock);
    const int n = (std::min)(room, int(g_animals.size()));
    std::copy(g_animals.begin(), g_animals.begin() + n, out);
    return n;
}
} }  // namespace trmod::country
