// See year_show.h. The days themselves are in year_things.inl.
#define NOMINMAX
#include "tide_bay.h" // JOY tide
#include "year_show.h"
#include "sea_glow.h"
#include "boat_near.h" // JOY boat

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <set>

#include "city_seats.h"
#include "city_address.h"
#include "city_cars.h"
#include "city_fame.h"
#include "city_rooms.h"
#include "year.h"
#include "winter.h" // JOY winter
#include "snowball.h" // JOY winter
#include "litter.h" // JOY leaves
#include "city_loose.h" // JOY leaves
#include "year_gl.h"
#include "street_life.h"
#include "year_models.h"
#include "city_play.h"
#include "year_paint.h"
#include "year_places.h"
#include "city_beach.h"
#include "shore_life.h" // JOY flats
#include "tide.h"
#include "city_data.h"

namespace trmod {
void log(const char* fmt, ...);
namespace yearshow {
void (*ears)(const char*, const float*, float) = nullptr;
int (*extras)(Extra*, int) = nullptr;
namespace {
using namespace kit;
using namespace yearmodel;
using yeargl::Item;
using yeargl::Glow;
constexpr float B = 1024, M_ = 434, kPi = 3.14159265f;
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
uint32_t mix(uint32_t n) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; return n ^ n >> 16; }
float roll(uint32_t n) { return float(mix(n) & 0xFFFFu) / 65535.f; }
int on(int month, int day) { return almanac::day_of(month, day); }
float line(float c) { return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }

struct Solid { float x, z, r, y; bool house = false; };    // round things one cannot walk through; house: one can, by its door, when rooms.trr has it
struct Stage {
    // ---- the moment
    int day = 0, week = 0;                                 // week: 0 Monday
    float hour = 12, night = 0, lamps = 0, rain = 0, snow = 0, wind = .2f, fog = 0, warm = 12, from[2] = {};
    double t = 0;                                          // the picture's seconds
    float dt = 0;
    float ex = 0, ey = 0, ez = 0;                          // the eye
    // ---- what comes of it
    bool b = false;                                        // what stands still is being put out anew; else what moves, every picture
    std::vector<Item> still, moving;
    std::vector<Glow> still_glow, glow;
    std::vector<city::Moving>* props = nullptr;
    std::vector<city::Person> folk;
    std::vector<Solid> solid;
    struct Board { V3 p; const wchar_t *text, *ko; };
    std::vector<Board> board;                              // what there is to read
    const char* now = "";
    std::string out;

    float far_(float u, float v) const { return std::hypot(u * B - ex, v * B - ez) / B; }
    bool between(int a, int c) const { return day >= a && day <= c; }
    bool between(float a, float c) const { return hour >= a && hour < c; }
    V3 at(float u, float v, float up = 0) const { return {u * B, yearplace::floor(u * B, v * B) + up, v * B}; }

    Item* add(Id id, V3 p, const Mat& m = Mat(), uint32_t rgb = 0xFFFFFF, int pic = -1);
    Item* pole(V3 a, V3 c, float r, uint32_t rgb);
    void light(V3 p, float size, uint32_t rgb, float power, float reach = 200000);
    void soft(V3 p, float wide, float deep, float yaw = 0, float dark = .55f) {
        if (Item* q = add(SOFT, p + V3{0, 3, 0}, ry(-yaw) * scale(wide, 1, deep), 0)) q->tint[3] = dark;
    }
    void prop(const char* name, V3 p, float yaw, uint32_t tint = 0xFFFFFFFF, uint32_t seed = 1, uint32_t flags = 0, float size = 1);
    // Somebody. yaw as people have it: 0 north, a quarter turn east.
    void person(const char* kind, uint32_t seed, V3 p, float yaw, city::Act act, uint8_t flags = 0, float walked = 0, uint8_t sea = 0, float since = -1);
    void crowd(int n, float u, float v, float r, float to_u, float to_v, uint32_t seed, const std::function<void(int, V3, float)>& f, bool on_road = false);
    void noise(const char* sound, V3 p, float every, float gain = 1, uint32_t salt = 0);
};
// Yaw of a person at a who looks at c.
float toward(V3 a, V3 c) { return std::atan2(c.x - a.x, c.z - a.z); }

struct State {
    bool ok = false;
    int mesh[kModels];
    std::map<std::string, int> prop;
    struct Pic { int id; unsigned used; };
    std::map<std::string, Pic> pic;
    int budget = 0;
    bool wants = false;                                    // a picture was put off: build again
    unsigned serial = 0;
    uint64_t key = 0;
    double last = -1, built = -9;
    float build_ms = 0;
    Stage s;
} st;
std::mutex g_solid_lock;
std::atomic<bool> g_museum_taken{false}, g_museum_drawn{false};
std::vector<Solid> g_solid;
std::vector<Stage::Board> g_board;

// A picture by name, painted when first wanted; the one that has not been seen for longest makes room.
int pic_of(const std::string& name, int w, int h, const std::function<std::vector<uint32_t>()>& f) {
    const auto it = st.pic.find(name);
    if (it != st.pic.end()) { it->second.used = st.serial; return it->second.id; }
    if (st.budget <= 0) { st.wants = true; return -2; }
    --st.budget;
    const std::vector<uint32_t> px = f();
    int id = yeargl::picture(w, h, px.data());
    if (id < 0) {
        auto old = st.pic.end();
        for (auto q = st.pic.begin(); q != st.pic.end(); ++q) if (q->second.used != st.serial && (old == st.pic.end() || q->second.used < old->second.used)) old = q;
        if (old == st.pic.end()) return -2;
        id = old->second.id;
        st.pic.erase(old);
        yeargl::repaint(id, w, h, px.data());
    }
    st.pic[name] = {id, st.serial};
    return id;
}
int pic(const std::string& name, int w, int h, const std::function<void(paint::Canvas&)>& f) {
    return pic_of(name, w, h, [&] { paint::Canvas c(w, h); f(c); return c.rgba(); });
}
// One wider than the stack holds (512): half n of what f paints, 0 the left one.
int pic_half(const std::string& name, int w, int h, int n, const std::function<void(paint::Canvas&)>& f) {
    return pic_of(name + (n ? "R" : "L"), w / 2, h, [&] {
        paint::Canvas c(w, h);
        f(c);
        const std::vector<uint32_t>& all = c.rgba();
        std::vector<uint32_t> out;
        for (int y = 0; y < h; ++y) out.insert(out.end(), all.begin() + (ptrdiff_t(y) * w + n * (w / 2)), all.begin() + (ptrdiff_t(y) * w + n * (w / 2) + w / 2));
        return out;
    });
}
int bill(int style, const wchar_t* text, int w = 364, int h = 512) {
    std::string name = "b" + std::to_string(style) + (w > h ? "w" : "h") + std::to_string(w);
    uint32_t n = 2166136261u;
    for (const wchar_t* p = text; *p; ++p) n = (n ^ uint32_t(*p)) * 16777619u;
    return pic(name + std::to_string(n), w, h, [=](paint::Canvas& c) { paint::board(c, style, text); });
}

Item* Stage::add(Id id, V3 p, const Mat& m, uint32_t rgb, int picture) {
    if (picture == -2) return nullptr;                     // not painted yet
    auto& list = b ? still : moving;
    list.emplace_back();
    Item& q = list.back();
    q.mesh = st.mesh[id];
    q.picture = picture;
    const double o[3] = {p.x, p.y, p.z};
    yeargl::place(q, o, m);
    q.tint[0] = line(float(rgb >> 16 & 255) / 255); q.tint[1] = line(float(rgb >> 8 & 255) / 255); q.tint[2] = line(float(rgb & 255) / 255);
    return &q;
}
Item* Stage::pole(V3 a, V3 c, float r, uint32_t rgb) {     // a rod from a to c
    const V3 d = c - a, x = unit(d);
    const V3 n = unit(cross(x, std::fabs(x.y) > .9f ? V3{1, 0, 0} : V3{0, 1, 0})), w = cross(x, n);
    const float l = length(d);
    Mat m;
    for (int i = 0; i < 3; ++i) { const float X[3] = {x.x, x.y, x.z}, N[3] = {n.x, n.y, n.z}, W[3] = {w.x, w.y, w.z}; m.m[i][0] = X[i] * l; m.m[i][1] = N[i] * r; m.m[i][2] = W[i] * r; }
    return add(ROD, a, m, rgb);
}
void Stage::light(V3 p, float size, uint32_t rgb, float power, float reach) {
    (b ? still_glow : glow).push_back({{p.x, p.y, p.z}, size, {line(float(rgb >> 16 & 255) / 255) * power, line(float(rgb >> 8 & 255) / 255) * power, line(float(rgb & 255) / 255) * power}, reach});
}
void Stage::prop(const char* name, V3 p, float yaw, uint32_t tint, uint32_t seed, uint32_t flags, float size) {
    if (b || !props) return;
    auto it = st.prop.find(name);
    if (it == st.prop.end()) it = st.prop.emplace(name, city::prop(name)).first;
    if (it->second < 0) return;
    city::Moving m = {};
    m.p[0] = p.x; m.p[1] = p.y; m.p[2] = p.z;
    m.q[1] = std::sin(-yaw / 2); m.q[3] = std::cos(yaw / 2);
    m.mesh = uint32_t(it->second); m.tint = tint; m.seed = seed; m.flags = flags; m.scale = size;
    props->push_back(m);
}
void Stage::person(const char* kind, uint32_t seed, V3 p, float yaw, city::Act act, uint8_t flags, float walked, uint8_t sea, float since) {
    if (b || folk.size() > 700) return;
    city::Person q = {};
    q.now.p[0] = p.x; q.now.p[1] = p.y; q.now.p[2] = p.z;
    q.now.yaw = yaw; q.now.walked = walked;
    q.now.since = float(std::fmod(t, 4000.)) + 5 + float(seed % 97) * .37f;
    if (since >= 0) q.now.since = since;
    q.now.act = uint8_t(act); q.now.flags = flags; q.now.beach = sea;
    q.was = q.now;
    q.before = uint8_t(act);
    q.look = uint16_t(city::people_look(kind, mix(seed))); q.wears = city::people_wears(q.look, mix(seed + 5));
    folk.push_back(q);
}
// People standing about a place, none in a wall, in the water or (unless they may) on the road, all looking one way.
void Stage::crowd(int n, float u, float v, float r, float to_u, float to_v, uint32_t seed, const std::function<void(int, V3, float)>& f, bool on_road) {
    if (b || far_(u, v) > 95 + r) return;
    const V3 to{to_u * B, 0, to_v * B};
    int k = 0;
    for (int i = 0; i < n * 3 && k < n; ++i) {
        const float a = float(i) * 2.39996f, q = r * std::sqrt((float(i) + .5f) / (float(n) * 1.5f)), x = (u + std::cos(a) * q + .35f * (roll(seed + uint32_t(i)) - .5f)) * B,
                    z = (v + std::sin(a) * q + .35f * (roll(seed * 3 + uint32_t(i)) - .5f)) * B;
        if (yearplace::built(x, z) || (!on_road && yearplace::road(x, z))) continue;
        const float y = yearplace::floor(x, z);
        if (y < -2300) continue;
        const V3 p{x, y, z};
        f(k++, p, toward(p, to) + .5f * (roll(seed * 7 + uint32_t(i)) - .5f));
    }
}
// Every so many seconds, not evenly, by a clock of its own.
void Stage::noise(const char* sound, V3 p, float every, float gain, uint32_t salt) {
    if (b || !ears || dt <= 0) return;
    if (std::hypot(p.x - ex, p.z - ez) > 400 * M_) return;
    const uint32_t n = uint32_t(t / .25), key = mix(n * 2654435761u ^ salt * 7919u ^ uint32_t(sound[0]) * 131u ^ uint32_t(sound[1]) * 7u);
    static std::map<uint32_t, uint32_t> done;
    if (float(key & 0xFFFF) / 65536.f > .25f / every) return;
    uint32_t& d = done[salt * 31u + uint32_t(sound[0]) * 257u + uint32_t(sound[1])];
    if (d == n) return;
    d = n;
    const float o[3] = {p.x + 800 * (roll(key) - .5f), p.y + 650, p.z + 800 * (roll(key + 1) - .5f)};
    ears(sound, o, gain * (.7f + .6f * roll(key + 2)));
}

Told g_told;
std::mutex g_told_lock;
#include "year_things.inl"
}

// ---------------------------------------------------------------------------------------------- the television
namespace {
const Goal kFinal[] = {{15.40f, false}, {16.02f, true}, {16.62f, true}}, kEurope[] = {{20.05f, true}, {20.60f, false}, {21.33f, true}}, kNation[] = {{19.45f, true}, {20.38f, true}},
           kReplay[] = {{20.20f, false}, {20.95f, true}, {21.52f, true}};
// Two on days one can look forward to, two that are simply on. The names are nobody's.
const Match kMatch[] = {{105, 19.75f, "City Rovers", "Gasworks Ath", kReplay, 3}, {136, 15.f, "City Rovers", "Ringway United", kFinal, 3},
                        {260, 19.75f, "City Rovers", "Sporting Lorne", kEurope, 3}, {283, 19.f, "The home side", "the visitors", kNation, 2}};
constexpr float kLong = 1.85f;                             // two halves, a quarter of an hour, a little over
}
const Match* match_on(int day) { for (const auto& m : kMatch) if (m.day == day) return &m; return nullptr; }
bool playing(const Match& m, float hour) { return hour >= m.kick && hour < m.kick + kLong; }
float goal_age(int day, float hour, bool* ours) {
    const Match* m = match_on(day);
    float age = 1e9f;
    if (m) for (int i = 0; i < m->goals; ++i) if (hour >= m->goal[i].at) { age = (hour - m->goal[i].at) * 180; if (ours) *ours = m->goal[i].ours; }
    return age;
}
Telly telly(int day, float hour, double t) {
    Telly o = {};
    const float h = hour < 4 ? hour + 24 : hour;
    const auto date = almanac::date(day);
    const bool hush = day >= on(8, 31) && day <= on(9, 6), five = day > 88 || (day == 88 && hour >= 18);
    // Who has a set on: a third of the homes at tea time, two thirds at nine; the day the whole town watched.
    float share = .12f * ease((h - 7) / .7f) * ease((9.5f - h) / 1) + .10f * ease((h - 12) / 1) + .22f * ease((h - 16) / 1.4f) + .34f * ease((h - 19) / 1.2f);
    share *= 1 - ease((h - 22.6f) / 2.6f);
    if (h > 24.7f && h < 27) share = (std::max)(share, .03f);
    float part[5] = {.34f, .12f, .36f, .11f, five ? .07f : 0.f};                 // of those who watch
    int all = -1;
    o.dim = .18f;
    const Match* m = match_on(day);
    const bool ball = m && playing(*m, hour);
    if (ball) { all = 0; share = .95f; o.dim = .80f; }
    if (date.month == 5 && date.day == 1 && h > 22) { all = 2; share = .75f * (1 - ease((h - 26.5f) / 2)); }
    if (day == 88 && hour >= 17.9f && hour < 18.6f) { all = 4; share = .62f; }
    if (day == on(6, 30) && hour >= 16.7f && hour < 17.6f) { all = 0; share = .5f; }
    if (day == on(9, 6) && hour >= 9.f && hour < 13.2f) { all = 0; share = .92f; o.dim = .3f; }
    if (day == on(12, 25) && hour >= 15.f && hour < 15.3f) { all = 0; share = .6f; }
    if (day == 364 && hour >= 23.8f) { all = 0; share = .8f; }
    const bool closed = day <= on(11, 9) && h >= 24.72f;         // the first channel has gone to bed; after the ninth of November it never does
    float sum = 0;
    for (int c = 0; c < 5; ++c) {
        const float w = all < 0 ? part[c] : c == all ? .9f : .1f * part[c];
        sum += w * share;
        o.light[c][3] = c == 4 ? (std::max)(sum, share) : sum;
        // Shots: each lasts a second and a half to six; a new one is another colour and another brightness.
        const float pace = c == 2 ? 2.2f : c == 0 ? 3.4f : c == 4 ? 1.7f : 4.6f;
        const double q = t / pace;
        double cut = std::floor(q);
        const uint32_t n = uint32_t(cut) * 7919u + uint32_t(c) * 104729u;
        if (q - cut < roll(n + 5) * .6f) cut -= 1;
        const uint32_t k = uint32_t(cut) * 2654435u + uint32_t(c) * 977u;
        float rgb[3] = {.62f, .72f, 1.f}, l = .35f + .75f * roll(k);
        const float tone = roll(k + 1);
        if (ball && c == all) {                                  // grass, and now and then a face
            const bool wide_ = tone < .72f;
            rgb[0] = wide_ ? .42f : .95f; rgb[1] = wide_ ? .95f : .78f; rgb[2] = wide_ ? .52f : .66f;
            l = wide_ ? .85f + .1f * std::sin(float(t) * 1.3f) : .6f;
            bool ours = false;
            const float age = goal_age(day, hour, &ours);
            if (age < 9) { l = age < .35f ? 2.4f : .7f + .8f * roll(uint32_t(t * 7)); rgb[0] = rgb[1] = rgb[2] = 1; }
            const float into = hour - m->kick;
            if (into > .78f && into < 1.02f) { rgb[0] = .7f; rgb[1] = .75f; rgb[2] = 1; l = .5f + .5f * roll(k + 9); }        // the interval: men at a desk
        } else if (c == 0 || hush) { rgb[0] = .66f + .2f * tone; rgb[1] = .78f; rgb[2] = 1.05f - .2f * tone; if (hush) l = .5f + .15f * roll(k); }
        else if (c == 1) { rgb[0] = .7f + .3f * tone; rgb[1] = .8f; rgb[2] = .9f - .3f * tone; l *= .7f; }
        else if (c == 2) { rgb[0] = .8f + .4f * tone; rgb[1] = .75f; rgb[2] = .85f; l *= 1.15f; }
        else if (c == 3) { rgb[0] = .5f + .4f * tone; rgb[1] = .65f; rgb[2] = 1.f; l *= .55f + .6f * roll(k + 2); }          // an old film
        else { static const float w5[5][3] = {{1.2f, .35f, .3f}, {1.1f, .8f, .3f}, {.4f, 1.f, .5f}, {.35f, .6f, 1.2f}, {.9f, .4f, 1.f}}; for (int i = 0; i < 3; ++i) rgb[i] = w5[int(tone * 4.99f)][i]; }
        if (closed && c != 3) l = c == 0 ? .16f : .05f;
        l *= .94f + .06f * std::sin(float(t) * 9 + float(c));
        for (int i = 0; i < 3; ++i) o.light[c][i] = rgb[i] * l * (ball && c == all ? 1.15f : .70f);
    }
    return o;
}

bool open(city::Loader gl, std::string& why) {
    close();
    if (!yearplace::open()) { why = "no places"; return false; }
    if (!yeargl::open(gl, why)) return false;
    for (int i = 0; i < kModels; ++i) st.mesh[i] = yeargl::add(make(Id(i)));
    strand::open();
    highstreet::open([](V3 p, float r) {
        for (const auto& q : st.s.solid) {
            const float x = p.x-q.x, z = p.z-q.z;
            if (x*x+z*z < (r+q.r)*(r+q.r)) return true;
        }
        for (const auto& b : st.s.board) {
            const float x = p.x-b.p.x, z = p.z-b.p.z;
            if (x*x+z*z < (r+150)*(r+150)) return true;
        }
        return false;
    });
    city::also_cast(&yeargl::cast);
    st.ok = true;
    tag_spots(); tuesday_spots();
    return true;
}
bool ready() { return st.ok; }
float warmth() { return st.s.warm; }
void tell(const Told& t) {
    const std::lock_guard<std::mutex> hold(g_told_lock);
    if (t.touched != g_told.touched || t.brought != g_told.brought || t.taken != g_told.taken || t.inside != g_told.inside || t.words[2] != g_told.words[2] || (t.scope > 0) != (g_told.scope > 0)) st.key = 0;
    g_told = t;
}
double seconds() { return st.s.t; }
bool tag_there(int id, int day) { return can_be(id, day); }
namespace { Place of(const Spot_& s) { return {{s.p.x, s.p.y, s.p.z}, s.yaw, s.there}; } }
Place tag_place(int id) { return st.ok && id >= 0 && id < kTags ? of(tag_spots()[size_t(id)]) : Place(); }
Place tuesday_place(int id) { return st.ok && id >= 0 && id < kTuesday ? of(tuesday_spots()[size_t(id)]) : Place(); }
Place museum_place() { return st.ok ? of(here(kMuseumU, kMuseumV, kMuseumYaw)) : Place(); }
void museum_taken(bool q) { g_museum_taken = q; if (!q) g_museum_drawn = false; }
void museum_drawn(bool q) { if (g_museum_drawn.exchange(q) != q) st.key = 0; }
std::mutex g_carol_lock;
Carol g_carol_now;
Caller g_caller, g_caller_was;
void caller(const Caller& c) {
    const std::lock_guard<std::mutex> hold(g_carol_lock);
    g_caller_was = g_caller.there ? g_caller : c;
    g_caller = c;
}
Carol carol() {
    const std::lock_guard<std::mutex> hold(g_carol_lock);
    return g_carol_now;
}
bool sounding(const char* what, int n, float* at) {
    if (!st.ok) return false;
    if (!strcmp(what, "closedown")) { const auto* c = closing_window(); if (!c || n) return false; const V3 p = on_face(*c, 0, 705, 60); at[0] = p.x; at[1] = p.y; at[2] = p.z; return true; }
    struct Point { float p[3]; uint16_t kind, flags; float gain, reach; uint32_t seed; float to[3]; uint32_t pad[2]; };        // SNDP, as city_sound.cpp reads it
    static std::map<std::string, std::vector<V3>> found;
    auto it = found.find(what);
    if (it == found.end()) {
        size_t bytes = 0;
        const auto* q = static_cast<const Point*>(city::section("SNDP", bytes));
        size_t nh = 0, nn = 0;
        const auto* head = static_cast<const uint32_t*>(city::section("SNDH", nh));
        const auto* names = static_cast<const char*>(city::section("SNDN", nn));
        int k = -1, w = 0;                                   // the names of the beds come first
        if (head && nh >= 32 && names) for (size_t i = 0; i < nn; i += strlen(names + i) + 1, ++w) if (w >= int(head[2]) && !strcmp(names + i, what)) k = w - int(head[2]);
        std::vector<V3> list;
        for (size_t i = 0; q && k >= 0 && i < bytes / sizeof(Point); ++i) if (q[i].kind == k) list.push_back({q[i].p[0], q[i].p[1], q[i].p[2]});
        it = found.emplace(what, list).first;
    }
    if (n < 0 || n >= int(it->second.size())) return false;
    const V3 p = it->second[size_t(n)];
    at[0] = p.x; at[1] = p.y; at[2] = p.z;
    return true;
}
bool scope(int n, float* at, float& yaw) {
    if (!st.ok) return false;
    const auto list = scopes_today(st.s);
    if (n < 0 || n >= int(list.size())) return false;
    const auto& q = list[size_t(n)];
    at[0] = q.p.x; at[1] = q.p.y; at[2] = q.p.z; yaw = q.yaw;
    return true;
}
int windows_near(float x, float z, float reach, float (*out)[3], int room) {
    const std::lock_guard<std::mutex> hold(g_solid_lock);
    if (!st.ok) return 0;
    int n = 0;
    uint32_t k = 0;
    std::vector<const yearplace::Cell*> all;
    for (const auto& c : yearplace::windows()) if (std::fabs(c.x - x) < reach && std::fabs(c.z - z) < reach && std::hypot(c.x - x, c.z - z) < reach) all.push_back(&c);
    for (; n < room && n < int(all.size()); ++n) {             // any of them, not those of one house
        k = mix(k + 77u);
        const size_t i = size_t(n) + k % (all.size() - size_t(n));
        std::swap(all[size_t(n)], all[i]);
        out[n][0] = all[size_t(n)]->x; out[n][1] = all[size_t(n)]->y; out[n][2] = all[size_t(n)]->z;
    }
    return n;
}
Place moon_man() { return st.ok ? of(here(346.4f, 182.4f, .1f)) : Place(); }
void close() {
    city::also_cast(nullptr);
    yeargl::close();
    const std::lock_guard<std::mutex> hold(g_solid_lock);
    yearplace::close();
    st = State();
    g_solid.clear(); g_board.clear();
}
void firelight(const city::View& v,std::vector<city::GuestLamp>& lamps) {
    if (!st.ok || lamps.size()>=2 || v.day<120 || v.day>=265 || v.hour<20 || v.hour>=23.35f ||
        v.rain>.09f || v.wind>.74f) return;
    double o[3]; city::origin(o);
    float x=float(o[0]+337*1024),z=float(o[2]+16.5*1024);
    if (std::hypot(x-v.rows[3],z-v.rows[11])>45*434) return;
    float y=float(o[1]-yearplace::floor(337*1024,16.5f*1024)-203);
    lamps.push_back({{x,y,z},1880,{1.f,.39f,.105f},-2.8f,false,{}});
}
void before(const city::View& v, std::vector<city::Moving>& props, std::vector<city::Person>& folk) {
    if (!st.ok) return;
    Stage& s = st.s;
    double o[3];
    city::origin(o);
    s.day = v.day; s.week = year::weekday(v.day); s.hour = v.hour;
    s.night = v.night; s.lamps = v.lamps; s.rain = v.rain; s.snow = v.snow; s.wind = v.wind; s.fog = v.fog;
    s.from[0] = v.from[0]; s.from[1] = v.from[1];
    s.warm = year::now().warm;
    s.ex = float(v.rows[3] - o[0]); s.ey = float(o[1] - v.rows[7]); s.ez = float(v.rows[11] - o[2]);
    s.dt = st.last < 0 ? 0.f : float((std::min)(.2, (std::max)(0., v.seconds - st.last)));
    st.last = s.t = v.seconds;
    s.props = &props;
    s.folk.clear(); s.moving.clear(); s.glow.clear();
    // Put out anew when the day, ten minutes, the weather or the neighbourhood have changed.
    const uint64_t key = uint64_t(s.day) << 48 ^ uint64_t(int(s.hour * 6)) << 40 ^ uint64_t(int(s.ex / (20 * B)) + 64) << 24 ^ uint64_t(int(s.ez / (20 * B)) + 64) << 8 ^
                         uint64_t(s.lamps > .25f) << 1 ^ uint64_t(s.rain > .1f) ^ uint64_t(s.wind > .55f) << 2 ^ uint64_t(fame::changes()) << 56;
    if (key != st.key || (st.wants && s.t - st.built > .03)) {
        const bool same = key == st.key;
        st.key = key;
        st.wants = false;
        st.budget = same ? 1 : 3;
        st.built = s.t;
        ++st.serial;
        s.still.clear(); s.still_glow.clear(); s.solid.clear(); s.board.clear(); s.out.clear();
        s.b = true;
        for (const Event& e : kEvent) if (s.day >= e.first && s.day <= e.last) { s.now = e.name; const size_t n = s.still.size(); e.f(s); if (s.still.size() != n) { s.out += e.name; s.out += ' '; } }
        s.b = false;
        yeargl::show(s.still, st.serial);
        const std::lock_guard<std::mutex> hold(g_solid_lock);
        g_solid = s.solid;
        g_board = s.board;
    }
    for (const Event& e : kEvent) if (s.day >= e.first && s.day <= e.last) { s.now = e.name; e.f(s); }
    litter::Heap pile;
    if (loose::spill && litter::found(pile)) { // JOY leaves
        const float at[]={pile.x,pile.y+35,pile.z},way[]={390,560,-186};
        int apple=city::prop("loose_apple");
        if (apple>=0) loose::spill(apple,at,way,18);
    }
    if (s.hour>=8 && s.hour<15 && s.rain<.4f && litter::sweep(s.ex,s.ez,pile)) { // JOY leaves
        s.person("sweeper",7123,s.at(pile.x/B,(pile.z-655)/B),0,city::ActSweep);
        s.prop("yard97_wheelbarrow_0",s.at((pile.x+475)/B,(pile.z-534)/B),.85f);
    }
    put_there(s);
    city::playground::draw(st.mesh, s.moving, s.glow, props, s.folk); // JOY folk: join takes this list into the street
    folk.insert(folk.end(), s.folk.begin(), s.folk.end());
    {
        const std::lock_guard<std::mutex> hold(g_carol_lock);
        g_carol_now = s.day >= on(11, 22) ? g_carol : Carol{};
    }
    float scope = 0;
    { const std::lock_guard<std::mutex> hold(g_told_lock); scope = g_told.scope; }
    if (scope > 0) {                                           // the tube round the picture
        const float d = 160, r = d * .95f / (std::max)(.01f, std::fabs(v.proj[5]));
        const V3 x{v.rows[0], -v.rows[1], v.rows[2]}, y{v.rows[4], -v.rows[5], v.rows[6]}, z{-v.rows[8], v.rows[9], -v.rows[10]};
        Mat m;
        for (int i = 0; i < 3; ++i) { m.m[i][0] = (&x.x)[i] * r; m.m[i][1] = (&y.x)[i] * r; m.m[i][2] = (&z.x)[i]; }
        s.add(EYEPIECE, V3{s.ex, s.ey, s.ez} + z * d, m, 0x000000);
    }
}
void more(const std::vector<Item>& items, const std::vector<Glow>& glow, const std::vector<city::Person>& folk) {
    if (!st.ok) return;
    st.s.moving.insert(st.s.moving.end(), items.begin(), items.end());
    st.s.glow.insert(st.s.glow.end(), glow.begin(), glow.end());
    st.s.folk.insert(st.s.folk.end(), folk.begin(), folk.end());
}
void join(std::vector<city::Person>& folk) {
    {                                                       // whoever stands outside the town, with or without a day's things in it
        const std::lock_guard<std::mutex> hold(g_carol_lock);
        if (g_caller.there) {
            city::Person q = {};
            const auto put = [](city::PersonState& w, const Caller& c) { std::copy(c.p, c.p + 3, w.p); w.yaw = c.yaw; w.since = c.since; w.act = c.act; };
            put(q.now, g_caller);
            put(q.was, g_caller_was.act == g_caller.act ? g_caller_was : g_caller);
            q.before = city::ActStand;
            q.look = uint16_t(g_caller.look);
            folk.push_back(q);
        }
    }
    if (!st.ok) return;
    // Those who are on their way go round what stands there today: the toll house, a ride, a fir.
    for (const Solid& s : st.s.solid) {
        const float r = s.r + 190;
        for (auto& q : folk) for (auto* w : {&q.now, &q.was}) {
            const float dx = w->p[0] - s.x, dz = w->p[2] - s.z, d2 = dx * dx + dz * dz;
            if (d2 >= r * r || std::fabs(w->p[1] - s.y) > 900 || (s.house && (w->flags & city::kIndoors))) continue;      // the museum's own
            const float k = d2 > 1 ? r / std::sqrt(d2) : 0;
            w->p[0] = s.x + (k > 0 ? dx * k : r); w->p[2] = s.z + dz * k;
        }
    }
    folk.insert(folk.end(), st.s.folk.begin(), st.s.folk.end());
}
bool spot(const char* event, int n, float* at, float* yaw) {
    if (!st.ok) return false;
    Stage& s = st.s;
    for (const Event& e : kEvent) {
        if (strcmp(e.name, event) || s.day < e.first || s.day > e.last) continue;
        // From wherever it is near enough to show itself: the town is looked over by squares.
        for (float u = 20; u < 512; u += 40) for (float v = 10; v < 512; v += 40) for (int pass = 0; pass < 2; ++pass) {
            s.ex = u * B; s.ez = v * B; s.ey = 800;
            s.still.clear(); s.still_glow.clear(); s.solid.clear(); s.folk.clear(); s.moving.clear();
            st.budget = 40;
            s.b = pass == 0;
            e.f(s);
            s.b = false;
            const size_t k = pass ? s.folk.size() : s.still.size();
            if (k <= size_t(n)) continue;
            for (int i = 0; i < 3; ++i) at[i] = pass ? s.folk[size_t(n)].now.p[i] : s.still[size_t(n)].m[i][3];
            if (yaw) *yaw = pass ? s.folk[size_t(n)].now.yaw : std::atan2(-s.still[size_t(n)].m[0][2], -s.still[size_t(n)].m[2][2]);      // the way one looks who looks at its front
            st.key = 0;
            return true;
        }
    }
    return false;
}
void halos(const std::vector<city::Moving>& list) {
    Stage& s = st.s;
    if (!st.ok || (s.fog < .10f && s.night < .5f)) return;
    static std::map<uint32_t, std::pair<city::CarSize, const city::CarSeat*>> size;
    const float day = 1 - s.night, k = ease((s.fog - .08f) / .4f), clear = (1 - k) * .22f * s.night;     // on a clear night only the glare of the lamp itself
    for (const auto& m : list) {
        if (!(m.flags & 1u) || std::hypot(m.p[0] - s.ex, m.p[2] - s.ez) > 60 * B) continue;
        auto it = size.find(m.mesh);
        if (it == size.end()) {
            char name[40] = "";
            city::CarSize c;
            city::car_size("saloon", c);                    // (which reads the table)
            c = {};
            city::car_kind(int(m.mesh), name, sizeof name);
            if (!name[0] || !city::car_size(name, c)) c.front = 0;
            it = size.emplace(m.mesh, std::make_pair(c, c.front > 0 ? city::car_seat(name) : nullptr)).first;
        }
        const auto& c = it->second.first;
        const city::CarSeat* const lamp = it->second.second;    // the glass, not the bumper before it: that is up to a foot further on
        if (c.front <= 0) continue;
        const float x = m.q[0], y = m.q[1], z = m.q[2], w = m.q[3];
        const V3 ahead{-2 * (x * z + w * y), -2 * (y * z - w * x), -(1 - 2 * (x * x + y * y))}, side = unit(cross({0, 1, 0}, ahead));
        const V3 o{m.p[0], m.p[1], m.p[2]}, eye = unit(V3{s.ex, s.ey, s.ez} - o);
        const float to = dot(ahead, eye), nose = lamp ? lamp->lamp_ahead + 10 : c.front, tail = -c.rear;
        for (float i : {-1.f, 1.f}) {
            const V3 l = o + side * (i * c.half * .72f) + V3{0, 290, 0};
            if (to > -.1f) { const float q = .25f + .75f * ease(to); const V3 g = lamp ? o + side * (i * lamp->lamp_right) + V3{0, lamp->lamp_up, 0} : o + side * (i * c.half * .72f) + V3{0, 290, 0}; s.light(g + ahead * nose, 380, 0xFFF2D0, (.60f + 2.6f * day) * k * q + clear * q * q, 60000); if (k > 0) s.light(g + ahead * (nose + 60), 2100, 0xFFEBC0, (.10f + .26f * day) * k * q * q, 60000); }
            if (to < .1f && k > 0) s.light(l + ahead * tail, 520, 0xFF2010, (.30f + .9f * day) * k, 40000);
        }
    }
}
void draw(const city::View& v) {
    if (!st.ok) return;
    static std::vector<Glow> all;
    all = st.s.still_glow;
    all.insert(all.end(), st.s.glow.begin(), st.s.glow.end());
    yeargl::draw(v, st.s.moving, all);
}
std::string story() {
    const auto c = yeargl::count();
    char t[200];
    snprintf(t, sizeof t, "%u items in %u draws, %u k triangles, %u glows, %zu people, %d pictures, %.2f ms on the card: ", c.items, c.draws, c.triangles / 1000, c.glows, st.s.folk.size(),
        yeargl::pictures(), yeargl::milliseconds());
    return t + st.s.out;
}
const wchar_t* board_near(float x, float y, float z, const wchar_t** ko) {
    const std::lock_guard<std::mutex> hold(g_solid_lock);
    const wchar_t* text = nullptr;
    float d = 1050;
    for (const auto& b : g_board) if (std::fabs(b.p.y - y) < 1300) if (const float q = std::hypot(b.p.x - x, b.p.z - z); q < d) { d = q; text = b.text; if (ko) *ko = b.ko; }
    return text;
}
bool push(float& x, float y, float& z, float radius) {
    const std::lock_guard<std::mutex> hold(g_solid_lock);
    bool any = false;
    for (const Solid& s : g_solid) {
        const float dx = x - s.x, dz = z - s.z, r = s.r + radius, d2 = dx * dx + dz * dz;
        if (d2 >= r * r || std::fabs(y - s.y) > 1200 || d2 < 1 || (s.house && g_museum_taken)) continue;
        const float k = r / std::sqrt(d2);
        x = s.x + dx * k; z = s.z + dz * k;
        any = true;
    }
    return any;
}
} }
