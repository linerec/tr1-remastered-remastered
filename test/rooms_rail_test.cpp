// The post office, the booking hall and the Refreshment Room without a game: everything one can do there, begun alone and hundreds of
// times with somebody's elbow on the keys. Nothing holds her, every eye stays inside its room, every line is there in both languages.
// Besides: the cards to Winston and the day each of them lies at Home, the stamp of her own, the ticket, tea that will not cool.
#pragma optimize("gt", on)                             // the board has 200,000 dots, and the tests are built without /O2
#define NOMINMAX
#define ROOMS_RAIL_BOARDS                               // with somebody who carries her, whether he is in this tree yet or not
#include <windows.h>
#include "../src/city_rooms_rail.cpp"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

using namespace trmod;
using namespace trmod::city;
using namespace trmod::city::play;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad < 40) { printf("FAILED line %d: %s  ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

// ------------------------------------------------------------------------------------------ what the game is for the three rooms
static std::vector<std::pair<std::string, Maker>>& makers() { static std::vector<std::pair<std::string, Maker>> m; return m; }
static std::map<std::string, Dress>& dresses() { static std::map<std::string, Dress> m; return m; }
struct Spot { const char *room, *name; float x, y, z, yaw, reach; };        // reach -1000: a mark
static const Spot kSpots[] = {                          // of places_rail.py
    {"post_office", "door", -2.58f, 1.00f, -0.40f, 0, 1.10f},
    {"post_office", "pr_clerk", -2.81f, 1.40f, -8.45f, 0, 11.60f},
    {"post_office", "pr_led", 4.950f, 2.860f, -7.467f, 0.0f, -1000},
    {"post_office", "pr_call", 0.00f, 2.80f, -7.40f, 0, -400.0f},
    {"post_office", "pr_needle", 7.500f, 1.644f, -7.880f, 0.0f, -1000},
    {"post_office", "pr_pan", 7.500f, 0.982f, -7.700f, 0.0f, -1000},
    {"post_office", "h_pr_weigh", 7.50f, 1.00f, -7.50f, 0, 1.25f},
    {"post_office", "pr_card", -2.140f, 1.040f, -3.735f, 0.0f, -1000},
    {"post_office", "pr_card", -2.14f, 1.10f, -3.63f, 0, 1.15f},
    {"post_office", "pr_draw", 2.040f, 1.052f, -3.735f, 0.0f, -1000},
    {"post_office", "pr_draw", 2.04f, 1.10f, -3.63f, 0, 1.10f},
    {"post_office", "pr_slot", -9.362f, 1.236f, -2.000f, 90.0f, -1000},
    {"post_office", "pr_slot", -9.10f, 1.20f, -2.40f, 0, 1.20f},
    {"post_office", "pr_clock", -0.050f, 3.100f, -10.888f, 0.0f, -1000},
    {"post_office", "pr_clock", 0.00f, 3.10f, -10.85f, 0, -400.0f},
    {"booking_hall", "door", 3.20f, 1.00f, -0.40f, 0, 1.10f},
    {"booking_hall", "h_bh_ticket", -2.00f, 1.20f, -9.40f, 0, 1.35f},
    {"booking_hall", "bh_clerk", -2.00f, 1.40f, -10.51f, 0, 11.90f},
    {"booking_hall", "bh_flap", -4.650f, 3.400f, -9.818f, 0.0f, -1000},
    {"booking_hall", "bh_flaps", -2.00f, 3.40f, -9.85f, 0, -400.0f},
    {"booking_hall", "bh_locker", -6.98f, 1.10f, -4.50f, 0, 1.10f},
    {"booking_hall", "bh_lockdoor", -7.075f, 1.020f, -4.500f, 90.0f, -1000},
    {"booking_hall", "bh_booth", 6.65f, 1.20f, -8.77f, 0, 1.10f},
    {"booking_hall", "bh_eye", 7.17f, 1.27f, -8.39f, 0, -820.0f},
    {"booking_hall", "bh_sit", 7.170f, 0.000f, -8.810f, 0.0f, -1000},
    {"booking_hall", "bh_strip", 6.755f, 0.665f, -8.140f, -90.0f, -1000},
    {"booking_hall", "bh_weigh", 6.80f, 1.20f, -6.35f, 0, 1.00f},
    {"booking_hall", "bh_card", 7.265f, 0.545f, -6.350f, -90.0f, -1000},
    {"booking_hall", "bh_ride", 4.98f, 1.20f, -12.60f, 0, 1.45f},
    {"booking_hall", "pr_clock", 4.980f, 5.020f, -12.860f, 0.0f, -1000},
    {"booking_hall", "pr_clock", 4.98f, 5.00f, -12.85f, 0, -400.0f},
    {"booking_hall", "bh_ann", 0.00f, 4.00f, -6.00f, 0, -400.0f},
    {"booking_hall", "bh_horn", -0.500f, 4.900f, -6.000f, 0.0f, -1000},
    {"buffet", "door", 1.64f, 1.00f, -0.40f, 0, 1.10f},
    {"buffet", "rf_domed", -1.600f, 1.120f, -6.020f, 0.0f, -1000},
    {"buffet", "rf_tray", 0.280f, 1.021f, -5.920f, 0.0f, -1000},
    {"buffet", "h_rf_tea", 0.28f, 1.00f, -5.45f, 0, 1.35f},
    {"buffet", "h_rf_sand", -1.60f, 1.00f, -5.45f, 0, 1.05f},
    {"buffet", "rf_her", -0.20f, 1.40f, -6.95f, 0, 11.90f},
    {"buffet", "rf_tap", 0.285f, 1.060f, -8.765f, 0.0f, -1000},
    {"buffet", "pr_clock", 0.535f, 4.360f, -9.254f, 0.0f, -1000},
    {"buffet", "pr_clock", 0.53f, 4.40f, -9.25f, 0, -400.0f},
    {"buffet", "rf_spot", -1.641f, 0.731f, -1.240f, 0.0f, -1000},
    {"buffet", "rf_sit", -1.09f, 1.00f, -1.45f, 0, 0.85f},
    {"buffet", "bh_ann", 0.00f, 4.00f, -4.00f, 0, -400.0f},
    {"buffet", "bh_horn", 5.600f, 4.600f, -1.200f, 0.0f, -1000},
};
static uint8_t image[0x340000], item[4096];
static bool korean = false;
static int uploads = 0, laid = 0;
static bool sitting = false;                            // the thing she is at is a seat
static double seconds_ = 60;                                // seconds of the timetable
namespace trmod {
uint8_t* g_base = image;
bool quest_in_korean() { return korean; }
static std::vector<std::string> logged;
static bool testing = false;
bool cfg_testing() { return testing; }
void log(const char* f, ...) { char t[400]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); logged.push_back(t); }
namespace year {
int today() { return 80; }
static int pace_ = 1;
double rate() { static const double r[] = {3, 1, .4, .05}; return r[pace_]; }
}
namespace speech {                                      // the recordings: what was asked for, and whether two of them speak at once
static std::vector<std::string> asked;                  // in their order; the number of a line is its place, from 1
static std::set<std::string> known;
static double until_ = -1;                              // seconds_ when the voice is silent again
static float horn[3], echo_ = 0;
static int length = 7000, hushed = 0, over_each_other = 0;
uint64_t key(const char* who, const char* words) { asked.push_back(std::string(who) + "/" + words); return asked.size(); }
int announce(uint64_t k, const float* at, float echo, bool) {
    OK(k >= 1 && k <= asked.size(), "no such line");
    known.insert(asked[size_t(k) - 1]);
    memcpy(horn, at, sizeof horn); echo_ = echo;
    if (!length) return 0;
    over_each_other += seconds_ < until_;
    until_ = seconds_ + length / 1000.;
    return length;
}
void hush_hall(int ms) { OK(ms > 0 && ms < 2000, "%d ms", ms); ++hushed; until_ = -1; }
}
namespace roomgl { const rooms::File* file() { return nullptr; } }
namespace machgl {
int picture(int w, int h, const uint32_t* px, bool) { OK(px && w > 0 && h > 0, "no picture"); ++uploads; return 5; }
void repaint(int, const uint32_t* px) { OK(px != nullptr, "no picture"); ++uploads; }
void overlay(const std::vector<Sprite>& l, int w, int h) { for (const auto& q : l) { OK(q.w >= float(w) - 1 && q.h >= float(h) - 1 && q.alpha > 0 && q.alpha <= 1.01f, "%g by %g", q.w, q.h); ++laid; } }
}
namespace city {
void rooms_say(const char* key, const std::wstring&) { OK(key && *key, "nothing said"); }
static float gone(float s, float top, float rate) { s = (std::max)(0.f, s); const float run = top / rate; return s < run ? rate * s * s / 2 : top * run / 2 + top * (s - run); }
int moves_heard(const float*, TrainAt out[3], TrainClock* clock) { // straight track to the east
    if (clock) {
        clock->phase = std::fmod(seconds_, 360.);
        clock->rounds = int(seconds_ / 360.);
    }
    int n = 0;
    for (int i = 0; i < 2; ++i) {
        float at = float(std::fmod(seconds_, 360.)) - (i ? 205.f : 85.f);
        if (at < -100) at += 360;
        const float stand = i ? 215.f : 145.f, off = at < 0 ? gone(-at, 15, .8f) : at > stand ? gone(at - stand, 15, .6f) : 0;
        if (off > 960) continue;
        out[n++] = {i, {(off + 10) * 434, 5.7f * 434, (12 + (i ? 3.4f : 0)) * 434}, at < 0 ? (std::min)(15.f, -.8f * at) : at > stand ? -(std::min)(15.f, .6f * (at - stand)) : 0.f, at >= 0 && at <= stand ? stand - at : -1};
    }
    return n;
}
namespace play {
Registered::Registered(const char* prefix, Maker m) { makers().push_back({prefix, m}); }
Dressed::Dressed(const char* room, Dress f) { dresses()[room] = f; }
Mark mark_of(const std::string& room, const std::string& n) {
    Mark m;
    for (const Spot& s : kSpots) if (s.reach < -500 && room == s.room && n == s.name) { m.p[0] = s.x; m.p[1] = s.y; m.p[2] = s.z; m.yaw = (s.reach == -1000 ? s.yaw : -1000 - s.reach) * 3.14159265f / 180; m.there = true; }
    return m;
}
Mark Play::mark(const std::string& n) const { return mark_of(name, n); }
bool Play::seated() const { return sitting; }
bool Play::start(const std::string&, const float*) { static struct Other final : Thing { bool step(Play&, bool, uint32_t, uint32_t, float) override { return true; } } other; now_ = &other; return true; }       // she is busy with something
int model(const std::string&) { return 1; }
// as in the game: picture() knows what lies in the file, never a canvas
std::set<std::string> painted;
int canvas(const std::string& n, int w, int h, const std::vector<uint32_t>& px, uint64_t) { painted.insert(n); OK(px.size() == size_t(w) * size_t(h), "%zu dots for %d x %d", px.size(), w, h); return 7; }
int picture(const std::string& n) { return painted.count(n) ? -1 : 7; }
} }
namespace paint {                                       // a canvas that only counts
Canvas::Canvas(int w_, int h_, uint32_t) : w(w_), h(h_) {}
Canvas::~Canvas() {}
void Canvas::box(float, float, float, float, uint32_t, float) {}
void Canvas::frame(float, float, float, float, uint32_t, float, float) {}
void Canvas::line(float, float, float, float, uint32_t, float) {}
void Canvas::lines(const std::vector<float>& xy, uint32_t, float) { OK(xy.size() >= 4 && xy.size() % 2 == 0, "lines of %zu", xy.size()); }
void Canvas::shape(const std::vector<float>& xy, uint32_t) { OK(xy.size() >= 6 && xy.size() % 2 == 0, "a shape of %zu", xy.size()); }
void Canvas::ring(float, float, float, uint32_t, float, float, float) {}
void Canvas::disc(float, float, float, float, uint32_t) {}
void Canvas::oval(float, float, float, float, uint32_t, float) {}
void Canvas::zoom(float) {}
float Canvas::text(const std::wstring&, const wchar_t*, float, uint32_t, float, float, float, Align, bool, bool, bool, float) { return 20; }
float Canvas::width(const std::wstring& s, const wchar_t*, float px, bool, bool) { return float(s.size()) * px * .5f; }
void Canvas::speckle(uint32_t, float) {}
void Canvas::turn(float, float, float) {}
void Canvas::picture(void*, float, float) {}
const std::vector<uint32_t>& Canvas::rgba() { out_.assign(size_t(w) * size_t(h), 0xFF808080u); return out_; }
}
}

// ------------------------------------------------------------------------------------------ words and sounds, as the sources have them
static std::map<std::string, int> words;                // key: how many languages it is there in
static std::string sounds_text, awaited;
static std::string whole(const std::string& path) { std::ifstream f(path, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void read(const char* name) {
    const std::string t = whole(std::string("laras_home/city/rooms_words_") + name + ".txt");
    OK(!t.empty(), "no words for %s", name);
    std::istringstream in(t);
    for (std::string l; std::getline(in, l);) {
        if (l.empty() || l[0] == '#') continue;
        const size_t a = l.find('|'), b = l.find('|', a + 1);
        OK(a != std::string::npos && b != std::string::npos && l.find('|', b + 1) == std::string::npos, "%s", l.c_str());
        if (b == std::string::npos) continue;
        const std::string key = l.substr(0, a), en = l.substr(a + 1, b - a - 1), ko_ = l.substr(b + 1);
        OK(!words.count(key), "twice: %s", key.c_str());
        words[key] = int(!en.empty()) + int(!ko_.empty());
        bool hangul = false;
        for (unsigned char c : ko_) hangul = hangul || (c >= 0xEA && c <= 0xED);
        OK(hangul, "no Korean: %s", key.c_str());
        for (unsigned char c : en) OK(c < 0xEA || c > 0xED, "Korean in the English of %s", key.c_str());
        OK((en.find("{t}") == std::string::npos) == (ko_.find("{t}") == std::string::npos), "{t} in one language only: %s", key.c_str());
        for (const std::string& q : {en, ko_}) for (size_t i = 0; i < q.size(); ++i) OK(q[i] != 'E' || (i && isalpha(uint8_t(q[i - 1]))) || (i + 1 < q.size() && isalpha(uint8_t(q[i + 1]))), "a key by its letter: %s", key.c_str());
        std::string told = " " + ko_;                          // "you" as a word of its own: not the one in "too hot"
        for (size_t i; (i = told.find("\xE2\x80\x9C")) != std::string::npos;) told.replace(i, 3, " ");
        for (const char* q : {"\xEB\x8B\xB9\xEC\x8B\xA0", " " "\xEB\x84\x88\xEB\x8A\x94", " " "\xEB\x84\x88\xEB\xA5\xBC", " " "\xEB\x84\x88\xEC\x9D\x98", " " "\xEB\x84\x88\xEB\x8F\x84", " " "\xEB\x84\x88\xEC\x97\x90", " " "\xEB\x84\x88\xED\x95\x9C", " " "\xEB\x84\x88\xEC\x99\x80", " " "\xEB\x84\xA4\xEA\xB0\x80"}) OK(told.find(q) == std::string::npos, "the narrator says you: %s", key.c_str());
    }
}

// ------------------------------------------------------------------------------------------ a room, a visitor
struct Room { const char* name; float w, d, h; std::vector<std::string> uses; };
static uint32_t dice = 97;
static float unit() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
static std::set<std::string> said, heard, hinted;
static float longest = 0;
static std::string slowest;
static bool inside(const Room& r, const float* p, float over) { return std::fabs(p[0]) < r.w / 2 + over && p[1] > -.2f && p[1] < r.h + over && p[2] < over - .1f && p[2] > -.35f - r.d - over; }
static void out_there(void*, float x, float y, float z, float* o) { o[0] = x * 434; o[1] = y * 434; o[2] = z * 434; }
static void hear(Play& p) {
    for (const auto& q : p.hints) { hinted.insert(q.second); OK(!q.first.empty() && q.first.front() == L'{' && q.first.back() == L'}', "a key that is no key"); const auto w = words.find(q.second); OK(q.second == "leave" || w != words.end() && w->second == 2, "a hint not written: %s", q.second.c_str()); }
    p.hints.clear();
    for (const auto& s : p.said) { said.insert(s.first); const auto w = words.find(s.first); OK(w != words.end() && w->second == 2, "said but not written: %s", s.first.c_str()); }
    for (const auto& s : p.sounds) {
        for (float v : s.p) OK(std::isfinite(v) && std::fabs(v) < 40, "%s from nowhere", s.name);
        if (!heard.insert(s.name).second) continue;
        const std::string n = std::string("'") + s.name + "'";
        if (sounds_text.find(n) == std::string::npos) { awaited += std::string(" ") + s.name; OK(whole("laras_home/city/sound_rooms_w2.py").empty(), "no such sound: %s", s.name); }
    }
    p.said.clear(); p.sounds.clear();
}
static void develop() {                                 // the photo booth: over() reads the screen in the game
    const std::lock_guard<std::mutex> hold(snap_gate);
    if (snap.want < 0) return;
    snap.px[snap.want].assign(size_t(kSnapW) * kSnapH, 0xFF808080u); snap.done[snap.want] = true; snap.want = -1;
}
static void stand(Play& p, const Room& r) {
    p.name = r.name; p.at = 3; p.dice = dice; p.outside = out_there;
    p.lara[0] = 0; p.lara[1] = 0; p.lara[2] = -r.d * .5f;
}
// One moment of one thing, with every other thing of the room standing by.
static bool moment(const Room& r, std::vector<std::unique_ptr<Thing>>& all, size_t at, Play& p, bool on, bool pressed, uint32_t keys, uint32_t fresh) {
    const float dt = 1.f / 30;
    Thing& t = *all[at];
    sitting = on && t.seated();
    if (on) on = t.step(p, pressed, keys, fresh, dt);
    if (t.seated() && (fresh & 15u)) on = false;        // as Play does it: walking keys end it
    for (size_t i = 0; i < all.size(); ++i) if (i != at || !on) all[i]->idle(p, dt);
    std::vector<roomgl::Extra> e; std::vector<roomgl::Screen> scr;
    for (auto& o : all) o->show(p, e, scr);
    OK(e.size() <= 60 && scr.size() <= 4, "%zu extras, %zu screens in %s", e.size(), scr.size(), r.name);
    for (const auto& q : e) {
        OK(std::isfinite(q.p[0] + q.p[1] + q.p[2] + q.q[3]) && inside(r, q.p, .3f), "an extra at %.2f %.2f %.2f in %s", q.p[0], q.p[1], q.p[2], r.name);
        const float n = q.q[0] * q.q[0] + q.q[1] * q.q[1] + q.q[2] * q.q[2] + q.q[3] * q.q[3];
        OK(std::fabs(n - 1) < .01f, "a turn of length %.3f", n);
    }
    float from[3] = {}, look[3] = {};
    if (on && t.view(from, look)) OK(inside(r, from, 0) && std::isfinite(look[0] + look[1] + look[2]) && std::fabs(from[0] - look[0]) + std::fabs(from[1] - look[1]) + std::fabs(from[2] - look[2]) > .05f,
        "%s sees from %.2f %.2f %.2f to %.2f %.2f %.2f", r.uses[at].c_str(), from[0], from[1], from[2], look[0], look[1], look[2]);
    std::vector<uint32_t> px; int w = 0, h = 0; uint64_t of = 0;
    static int count = 0;
    if (++count % 23 == 0 && on && t.page(px, w, h, of)) OK(px.size() == size_t(w) * size_t(h), "a sheet of %zu dots for %d x %d", px.size(), w, h);
    hear(p);
    seconds_ += dt;
    p.hour = float(std::fmod(p.hour + dt * 20 / 3600., 24.));
    return on;
}
// Returns seconds until it let go. keys: whether anybody touches any.
static float turn(const Room& r, std::vector<std::unique_ptr<Thing>>& all, size_t at, float hour, int day, bool keys, float patience) {
    Play p;
    stand(p, r);
    p.hour = hour; p.day = day; p.rain = unit(); p.keeper = unit() < .5f;
    all[at]->begin(p);
    hear(p);
    float s = 0;
    uint32_t held = 0;
    for (bool on = true; on && s < patience; s += 1.f / 30) {
        const bool pressed = keys && unit() < .06f;
        const uint32_t was = held;
        if (keys && s > .3f && unit() < .05f) held = unit() < .5f ? 0 : 1u << int(unit() * 4.99f);
        if (unit() < .5f) develop();
        on = moment(r, all, at, p, on, pressed, held, held & ~was);
    }
    return s;
}
static std::vector<std::unique_ptr<Thing>> all_of(const Room& r) {
    std::vector<std::unique_ptr<Thing>> all;
    for (const std::string& u : r.uses) {
        std::unique_ptr<Thing> t;
        for (const Spot& s : kSpots) if (u == s.name && !strcmp(r.name, s.room) && s.reach != -1000) for (const auto& m : makers()) if (!t && !u.compare(0, m.first.size(), m.first)) { const float at[3] = {s.x, s.y, s.z}; t = m.second(u, at); }
        OK(t != nullptr, "nothing to do at %s", u.c_str());
        if (t) all.push_back(std::move(t));
    }
    return all;
}
// Is she herself in the picture that is shown as what she sees? She stands where she pressed the key, whatever her eyes do; nearer to
// them than .4 m the game does not draw her. (rooms_care_test.cpp has the same.) How much of her, 0..1.
static float in_the_way(const float* from, const float* look, float x, float z) {
    if (std::hypot(from[0] - x, from[2] - z) < .40f) return 0;
    float f[3] = {look[0] - from[0], look[1] - from[1], look[2] - from[2]};
    const float l = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float& v : f) v /= l;
    float r[3] = {-f[2], 0, f[0]};
    const float k = (std::max)(1e-4f, std::hypot(r[0], r[2]));
    for (float& v : r) v /= k;
    const float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
    int n = 0;
    for (int h = 0; h < 11; ++h) for (int c = 0; c < 8; ++c) {
        const float d[3] = {x + .27f * std::cos(c * .7854f) - from[0], .1f + .15f * h - from[1], z + .27f * std::sin(c * .7854f) - from[2]};
        const float ahead = d[0] * f[0] + d[1] * f[1] + d[2] * f[2], side = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], up = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
        n += ahead > .05f && std::fabs(side) < 1.118f * ahead && std::fabs(up) < .629f * ahead;
    }
    return float(n) / 88;
}
// The town of a recording's key, as the table of the station has it.
static std::wstring town_of(const std::string& key, bool ko_) {
    const std::string t = key.substr(key.find('|') + 1);
    for (const Town& q : kTo) if (std::wstring(t.begin(), t.end()) == q.en) return ko_ ? q.ko : q.en;
    return L"nowhere";
}
static std::wstring town_en(const std::string& key) { return town_of(key, false); }
static std::wstring town_ko(const std::string& key) { return town_of(key, true); }
static size_t which(const Room& r, const char* use) { for (size_t i = 0; i < r.uses.size(); ++i) if (r.uses[i] == use) return i; OK(false, "no %s", use); return 0; }

int main() {
    *reinterpret_cast<uint8_t**>(image + tr1::RVA_LARA_ITEM_PTR) = item;
    read("rail");
    for (const char* f : {"_a", "_b", "_c", "_cafe", "_care", "_d", "_rail", "_t", "_trade", "_press", "_w2", ""}) sounds_text += whole(std::string("laras_home/city/sound_rooms") + f + ".py");
    const std::string sources = whole("src/city_rooms_rail.cpp") + whole("src/city_rooms_rail_hall.inl") + whole("src/city_rooms_rail_tea.inl") + whole("src/city_bus.cpp");
    for (const auto& w : words) if (w.first.compare(0, 3, "do_") && w.first.find('_') < 3) OK(sources.find("\"" + w.first + "\"") != std::string::npos || sources.find("\"" + w.first.substr(0, w.first.size() - 1) + "\"") != std::string::npos || w.first == "bh_ride_off" || w.first == "bh_ride_back", "nobody ever says %s", w.first.c_str());
    Room rooms[3] = {{"post_office", 18.8f, 10.6f, 3.95f, {}}, {"booking_hall", 15.2f, 12.6f, 6.f, {}}, {"buffet", 12.5f, 9.f, 5.6f, {}}};
    int tries = 0, held = 0;
    for (Room& r : rooms) {
        for (const Spot& s : kSpots) if (!strcmp(s.room, r.name) && s.reach != -1000 && strcmp(s.name, "door") && strcmp(s.name, "bh_eye")) {
            r.uses.push_back(s.name);
            if (s.reach > 0) OK(words.count(std::string("do_") + s.name), "no prompt for %s", s.name);
        }
        OK(words.count(r.name) == 1, "%s has no name", r.name);
        auto all = all_of(r);
        if (all.size() != r.uses.size()) continue;
        std::vector<size_t> deeds;
        for (size_t i = 0; i < all.size(); ++i) if (words.count("do_" + r.uses[i])) deeds.push_back(i);
        for (int k = 0; k < 240; ++k) {
            if (k % 40 == 0) all = all_of(r);           // she has been out and is in again
            korean = unit() < .5f;
            const size_t at = deeds[k < 60 ? size_t(k) % deeds.size() : size_t(unit() * (float(deeds.size()) - .01f))];       // first in their order, then as it comes
            const float s = turn(r, all, at, 24 * unit(), int(unit() * 365), true, 200);
            if (s > longest) { longest = s; slowest = r.uses[at]; }
            ++tries; held += s >= 199;
        }
        for (size_t at : deeds) turn(r, all, at, 18.f, 40, false, 25);                      // nobody at the keys: she looks as long as she likes
        for (int k = 0; k < 3; ++k) for (size_t at : deeds) {                                // whatever she does, something comes of it, and at once
            Play p; stand(p, r); p.hour = 11; p.day = 150 + k; p.keeper = k > 0;
            all[at]->begin(p);
            bool on = true, told = !p.said.empty() || !p.sounds.empty();
            for (int i = 0; i < 90 && on; ++i) { float a[3], b[3]; on = moment(r, all, at, p, on, false, 0, 0); told = told || on && all[at]->view(a, b); }
            OK(told, "%s gives up without a word", r.uses[at].c_str());
        }
        for (size_t at : deeds) {                       // and then one step is enough; the form for a stamp has the arrows for its pencil, and is handed in with Jump
            Play p; stand(p, r); p.hour = 11; p.day = 100;
            all[at]->begin(p);
            bool on = true;
            for (int i = 0; i < 60 && on; ++i) on = moment(r, all, at, p, on, false, 0, 0);
            const uint32_t key = r.uses[at] == "pr_draw" ? 16u : 2u;
            float s = 0;
            for (; on && s < 20; s += 1.f / 30) { develop(); on = moment(r, all, at, p, on, false, key, s == 0 ? key : 0); }
            OK(s < 14, "%s holds her %.1f s after a step", r.uses[at].c_str(), s);
        }
        const auto dress = dresses().find(r.name);
        OK(dress != dresses().end(), "%s shows nothing by itself", r.name);
        for (int k = 0; k < 500 && dress != dresses().end(); ++k) {
            std::vector<roomgl::Extra> e;
            dress->second(3, std::fmod(k * .37f, 24.f), k % 365, k * .11f, e);
            OK(e.size() >= 2 && e.size() <= 60, "%zu things by itself", e.size());
            for (const auto& q : e) OK(std::isfinite(q.p[1] + q.q[0] + q.q[3]) && inside(r, q.p, 0), "by itself, nowhere");
        }
    }
    OK(held == 0, "%d of %d held her", held, tries);

    // ---- a card with a stamp of her own, and the day it lies at Home
    {
        rail::Card c;
        while (rail::take(c)) {}
        const Room& r = rooms[0];
        auto all = all_of(r);
        Play p; stand(p, r); p.hour = 10; p.day = 80;
        const auto until = [&](size_t at, bool press, int most) { bool on = true; for (int i = 0; i < most && on; ++i) on = moment(r, all, at, p, on, press && i % 30 == 29, 0, 0); return !on; };
        const size_t card = which(r, "pr_card"), draw = which(r, "pr_draw"), slot = which(r, "pr_slot");
        all[draw]->begin(p);
        bool on = true;
        for (int i = 0; i < 20; ++i) on = moment(r, all, draw, p, on, false, 0, 0);
        for (int i = 0; i < 24; ++i) { on = moment(r, all, draw, p, on, false, 0x40u | 8u, i == 0 ? 0x48u : i % 3 ? 0u : 8u); }       // E held, five steps to the right
        on = moment(r, all, draw, p, on, false, 0, 0);
        on = moment(r, all, draw, p, on, false, 16, 16);
        OK(until(draw, false, 60) || !on, "the form is not taken");
        all[card]->begin(p);
        OK(until(card, true, 900), "the card is never done");
        all[slot]->begin(p);
        OK(until(slot, false, 300), "the slot holds her");
        OK(rail::take(c), "no card came");
        OK(c.own && c.day == 80 && c.picture < rail::kPictures && c.line < rail::kLines, "own %d day %d", int(c.own), int(c.day));
        int dots = 0;
        for (int y = 0; y < rail::kStampH; ++y) for (int x = 0; x < rail::kStampW; ++x) dots += c.dot(x, y);
        OK(dots >= 3 && dots < rail::kStampW * rail::kStampH, "%d dots on her stamp", dots);
        OK(!rail::take(c), "the same card twice");
        for (int k = 0; k < rail::kLines; ++k) for (bool q : {false, true}) { c.line = uint8_t(k); OK(wcslen(rail::says(c, q)) > 8 && wcslen(rail::thanks(c, q)) > 8, "line %d", k); }
        for (int d = 0; d < 365; ++d) for (float h : {8.f, 12.6f, 18.f}) {
            c.day = int16_t(d); c.hour = h;
            const int k = rail::comes(c);
            OK(k > d && k < d + 7 && almanac::date(k).weekday != 6 && !year::holiday(k), "posted %d at %.1f, comes %d", d, h, k);
        }
        c.day = 85; c.hour = 18;                        // Thursday before Easter, after the last collection
        OK(rail::comes(c) == 90, "Easter: %d", rail::comes(c));
        int n = 0;                                      // more cards than the box remembers: no harm
        for (int k = 0; k < 12; ++k) { all[card]->begin(p); until(card, true, 900); all[slot]->begin(p); until(slot, false, 300); }
        while (rail::take(c)) ++n;
        OK(n > 0 && n <= 12, "%d cards", n);
        OK(said.count("pr_gone_0") || said.count("pr_gone_1"), "the clerk never saw a card go");
    }
    // ---- a ticket, the window of the carriage, the tunnel, the cord
    {
        const Room& r = rooms[1];
        auto all = all_of(r);
        const size_t buy = which(r, "h_bh_ticket"), arch = which(r, "bh_ride");
        Play p; stand(p, r); p.hour = 9; p.day = 120;
        for (int i = 0; i < 60; ++i) moment(r, all, arch, p, false, false, 0, 0);
        rail::ticket_used();
        int train = -1, to = -1;
        OK(!rail::ticket(train, to), "a ticket from nowhere");
        for (int k = 0; k < 8; ++k) {
            all[buy]->begin(p);
            bool on = true;
            for (int i = 0; i < 20; ++i) on = moment(r, all, buy, p, on, false, 0, 0);
            for (int i = 0; i < k; ++i) on = moment(r, all, buy, p, on, false, 8, 8);
            on = moment(r, all, buy, p, on, true, 0, 0);
            for (int i = 0; i < 300 && on; ++i) on = moment(r, all, buy, p, on, false, 0, 0);
            OK(!on && rail::ticket(train, to) && train == to / 4 && to >= 0 && to < 8, "ticket %d %d", train, to);
            OK(!rail::ticket_name(to, false).empty() && rail::ticket_name(to, true) != rail::ticket_name(to, false), "no name");
            p.said.clear(); all[arch]->begin(p);
            OK(p.said.size() == 1 && p.said[0].first == (train ? "bh_ride_on2" : "bh_ride_on1") && !p.said[0].second.empty(), "the arch says something else");
            hear(p);
            rail::ticket_used();
            OK(!rail::ticket(train, to), "used, and still there");
        }
        uploads = laid = 0;
        for (int s : {1, 2, 0, 1, 2}) { if (laid && s == 2) rail::line("bh_ride_cord"); rail::aboard(s); for (int i = 0; i < 40; ++i) rail::over(1600, 900); if (!s) { laid = 0; for (int i = 0; i < 30; ++i) rail::over(1600, 900); OK(laid == 0, "the window stays"); laid = 1; } }
        rail::aboard(0);
        OK(uploads == 4, "%d sheets for the carriage", uploads);
    }
    // ---- the photo booth: she is in it for the lens, and stands where she stood when it is over. The rooms hold her body meanwhile, as here
    {
        const Room& r = rooms[1];
        auto all = all_of(r);
        const size_t booth = which(r, "bh_booth");
        int32_t* const at = reinterpret_cast<int32_t*>(item + tr1::ITEM_POS_X);
        int16_t& turned = *reinterpret_cast<int16_t*>(item + tr1::ITEM_ROT_Y);
        for (int how = 0; how < 8; ++how) {                 // to the end; a step while it flashes, one at the strip; a blow at both; somebody takes her away at both; no picture comes
            Play p; stand(p, r); p.hour = 12; p.day = 140;
            const float door[3] = {6.2f, 0, -8.6f};
            memcpy(p.lara, door, sizeof door);
            at[0] = int32_t(door[0] * 434); at[1] = 0; at[2] = int32_t(door[2] * 434); turned = 1234;
            const int32_t home[3] = {at[0], at[1], at[2]};
            all[booth]->begin(p);
            int32_t stood[3] = {}; bool holding = false, on = true;
            int inside_ = 0, seen_ = 0; float s = 0;
            for (; on && s < 60; s += 1.f / 30) {
                if (how < 7) develop();
                for (int k = 0; k < 3; ++k) p.lara[k] = float(at[k]) / (k == 1 ? -434.f : 434.f);
                const uint32_t key = how == 1 && s > 5 ? 2u : how == 2 && s > 15 ? 2u : 0u;
                if (how > 2 && how < 7 && s > (how % 2 ? 5 : 15)) {    // the rooms end it (Play::stop), and the booth hears of it in idle()
                    if (how > 4) { at[0] -= 3 * 434; for (int k = 0; k < 3; ++k) p.lara[k] = float(at[k]) / (k == 1 ? -434.f : 434.f); }
                    moment(r, all, booth, p, false, false, 0, 0);
                    on = false;
                    break;
                }
                on = moment(r, all, booth, p, on, false, key, key);
                float a[3], b[3];
                const bool away = on && all[booth]->view(a, b);
                for (int k = 0; k < 3; ++k) if (away && holding) at[k] = stood[k]; else stood[k] = at[k];
                holding = away;
                if (on && all[booth]->onlooker()) { ++seen_; inside_ += std::abs(at[0] - int32_t(7.17f * 434)) < 6; }
            }
            OK(!on && s < 59, "the booth keeps her (%d)", how);
            { const std::lock_guard<std::mutex> hold(snap_gate); OK(snap.want < 0, "the lens is still open (%d)", how); }
            OK(seen_ > 100 && inside_ == seen_, "she is not before the lens: %d of %d (%d)", inside_, seen_, how);
            if (how == 7) OK(said.count("bh_booth_out"), "no word about the picture that did not come");
            if (how > 4 && how < 7) { OK(std::abs(at[0] - (int32_t(7.17f * 434) - 3 * 434)) < 6, "pulled out of somebody's hands: %d (%d)", at[0], how); continue; }
            OK(std::abs(at[0] - home[0]) < 4 && std::abs(at[1] - home[1]) < 4 && std::abs(at[2] - home[2]) < 4 && turned == 1234, "she stands %d %d %d from her place, turned %d (%d)", at[0] - home[0], at[1] - home[1], at[2] - home[2], int(turned), how);
        }
    }
    // ---- wherever she may stand for a thing, she is not in her own way; the photo booth alone wants her in the picture
    {
        const struct { int room; const char* use; float x0, x1, z0, z1; } spots[] = {{0, "pr_card", -2.5f, -1.8f, -3.25f, -2.95f}, {0, "pr_slot", -9.05f, -8.6f, -2.7f, -1.8f}, {0, "pr_draw", 1.7f, 2.4f, -3.25f, -2.95f},
            {0, "h_pr_weigh", 7.f, 8.f, -7.05f, -6.6f}, {1, "bh_weigh", 6.2f, 6.75f, -6.7f, -6.f}, {2, "h_rf_tea", 0.f, .9f, -5.35f, -4.7f}, {2, "h_rf_sand", -1.95f, -.9f, -5.35f, -4.7f}};
        rail::Card c;
        for (const auto& q : spots) {
            const Room& r = rooms[q.room];
            auto all = all_of(r);
            const size_t at = which(r, q.use);
            Play p; stand(p, r); p.hour = 11; p.day = 100; p.keeper = true;
            tea = {};
            if (!strcmp(q.use, "pr_slot")) { const size_t card = which(r, "pr_card"); while (rail::take(c)) {} all[card]->begin(p); for (int i = 0; i < 400; ++i) moment(r, all, card, p, i < 390, i % 40 == 39, 0, 0); }
            all[at]->begin(p);
            float worst = 0; int seen_ = 0;
            bool on = true;
            for (int i = 0; i < 240 && on; ++i) {
                on = moment(r, all, at, p, on, false, 0, 0);
                float from[3], look[3];
                if (!on || !all[at]->view(from, look)) continue;
                ++seen_;
                for (int a = 0; a < 7; ++a) for (int b = 0; b < 5; ++b) worst = (std::max)(worst, in_the_way(from, look, q.x0 + (q.x1 - q.x0) * a / 6, q.z0 + (q.z1 - q.z0) * b / 4));
            }
            OK(seen_ > 30, "%s shows nothing (%d)", q.use, seen_);
            OK(worst < .10f, "%s: %.0f %% of herself in the picture", q.use, worst * 100);
        }
        tea = {};
        while (rail::take(c)) {}
    }
    // ---- tea: too hot until the train has gone, then drunk to the end
    {
        const Room& r = rooms[2];
        auto all = all_of(r);
        const size_t order = which(r, "h_rf_tea"), sit = which(r, "rf_sit");
        Play p; stand(p, r); p.hour = 15; p.day = 130; p.keeper = true;
        tea = {};
        all[order]->begin(p);
        bool on = true;
        for (int i = 0; i < 600 && on; ++i) on = moment(r, all, order, p, on, false, 0, 0);
        OK(!on && tea.any() && tea.hot, "no tea");
        p.lara[0] = -1; p.lara[2] = -1.4f;
        for (int i = 0; i < 30; ++i) moment(r, all, sit, p, false, false, 0, 0);
        all[sit]->begin(p);
        on = true;
        float cool = 0;
        for (int i = 0; i < 30 * 160 && on && tea.hot; ++i, cool += 1.f / 30) on = moment(r, all, sit, p, on, i % 90 == 89, 0, 0);
        OK(on && !tea.hot, "it never cools");
        for (int i = 0; i < 30 * 60 && on && tea.sips > 0; ++i) on = moment(r, all, sit, p, on, i % 60 == 59, 0, 0);
        OK(tea.sips == 0, "%d sips left", tea.sips);
        printf("the tea could be drunk after %.0f s\n", cool);
    }
    // ---- the loudspeaker: every train as it brakes and before it goes, never two calls at once
    {
        const Room& r = rooms[1];
        auto all = all_of(r);
        const size_t ann = which(r, "bh_ann");
        Play p; stand(p, r); p.hour = 9; p.day = 60;
        std::map<std::string, int> calls;
        seconds_ = 400;
        float last = -99;
        for (float s = 0; s < 3 * 360; s += 1.f / 30) {
            seconds_ += 1 / 30.; p.hour = 9 + s / 180;
            all[ann]->idle(p, 1.f / 30);
            TrainAt t[3];
            const int n = moves_heard(nullptr, t);
            for (const auto& q : p.said) {
                const int i = q.first.back() - '1';
                float wait = -1, pace = 0;
                for (int k = 0; k < n; ++k) if (t[k].train == i) { wait = t[k].wait; pace = t[k].speed; }
                OK(q.first.find("_in") != std::string::npos ? wait < 0 && pace > 0 && pace < 14.5f : wait > 5 && wait < 35, "%s at the wrong time: %.0f s, %.1f m/s", q.first.c_str(), wait, pace);
                OK(s - last > 9 && !q.second.empty(), "%s %.0f s after the last call", q.first.c_str(), s - last);
                last = s; ++calls[q.first];
            }
            hear(p);
        }
        for (const char* q : {"bh_ann_in1", "bh_ann_in2", "bh_ann_go1", "bh_ann_go2"}) OK(calls[q] == 3, "%s %d times in three rounds", q, calls[q]);
        seconds_ = 85 + 145 - 15; calls.clear();            // the last train stands until five: nobody calls it all night
        all = all_of(r); p.hour = 2;
        for (int i = 0; i < 30 * 60; ++i) all[ann]->idle(p, 1.f / 30);
        OK(p.said.empty(), "called at two at night: %s", p.said.empty() ? "" : p.said[0].first.c_str());
        p.said.clear(); p.sounds.clear();
    }
    // Whole rounds missed, including exactly the same train positions on return.
    // The calendar can jump or stand still; a change of town requires a departure.
    {
        TrainClock clock;
        clock.advance(0, 12);
        for (int i = 0; i < 360; ++i) clock.advance(1, 2);
        OK(clock.phase == 215 && clock.rounds == 0, "midnight hold at %g", clock.phase);
        for (int i = 0; i < 145; ++i) clock.advance(1, 6);
        OK(clock.phase == 0 && clock.rounds == 1, "morning wrap at %g", clock.phase);
        Play p; stand(p, rooms[1]); p.hour = 23.9f;
        Timetable tt;
        p.hour = 11.7f;
        seconds_ = 360 + 1;
        tt.step(p, .03f);
        const float posted = tt.at(1, 0);
        seconds_ += 42;
        tt.step(p, .03f);
        OK(tt.at(1, 0) == posted, "held sky: %.2f became %.2f", posted, tt.at(1, 0));
        p.hour = 23.9f;
        seconds_ = 360 + 60;
        tt.step(p, .03f);
        const int earlier = tt.to(1, 0), later = tt.to(0, 0);
        OK(tt.first() == 1 && tt.next[1] == 0, "second train has not left yet");
        p.hour = .1f; ++p.day;
        tt.step(p, .03f);
        OK(tt.to(1, 0) == earlier && tt.to(0, 0) == later, "a change of day is not a departure");
        seconds_ += .01;
        tt.step(p, .03f);
        OK(tt.first() == 0 && tt.to(1, 0) != earlier && tt.to(0, 0) == later, "only train two left");
        const int a = tt.to(0, 3), b = tt.to(1, 3);
        seconds_ += 1080;
        tt.step(p, .03f);
        OK(tt.to(0, 0) == a && tt.to(1, 0) == b, "missed three full rounds");
        seconds_ = 4 * 360 + 230;
        tt.step(p, .03f);
        OK(tt.first() == 0 && tt.next[0] == 0 && tt.to(0, 0) == a, "first train still standing");
        seconds_ += .01;
        tt.step(p, .03f);
        OK(tt.first() == 1 && tt.to(0, 0) != a && tt.to(1, 0) == b, "only train one left");
    }
    // ---- the board: for an hour at each of the four paces, over midnight and through the night, and with a clock that is held. A town stands
    //      in its line until that very train has left, whatever she does meanwhile; it leaves at the time that was announced
    {
        const Room& r = rooms[1];
        const size_t ann = [&] { auto all = all_of(r); return which(r, "bh_ann"); }();
        const size_t buy = which(r, "h_bh_ticket");
        const struct { int pace; float from, minutes; bool held; } runs[] = {{1, 11.7f, 60, false}, {1, 22.5f, 60, false}, {0, 20.f, 60, false}, {2, 22.5f, 60, false}, {3, 23.6f, 60, false}, {3, .5f, 60, false}, {3, 4.8f, 60, false},
            {1, 11.7f, 60, true}, {1, 2.f, 20, true}};
        for (const auto& q : runs) {
            char name[60]; snprintf(name, sizeof name, "pace %g from %.1f h%s", (year::pace_ = q.pace, year::rate()), q.from, q.held ? ", held" : "");
            Play p; stand(p, r); p.day = 80;
            auto all = all_of(r);
            int64_t ticks = int64_t(q.from * 5400);         // of the town: 90 a minute, as town_day.inl has them
            seconds_ = 360 + unit() * 360;
            std::map<int, int> plan[2]; std::map<int, float> told[2];             // by the number of the departure: where to, at what minute
            const auto hour_of = [&] { return (float((ticks / 90) % 1440) + float(ticks % 90) / 90.f) / 60.f; };
            const auto leaves = [&](int i) { return int(std::floor((seconds_ - (i ? 60 : 230)) / 360)); };
            int changed = 0, wrong = 0, late = 0, called = 0, looked = 0, gone_ = 0, other = 0, timed = 0, sold = -1;
            float worst = 0, away = 0; int how = 0;                               // how she is away: outside; the game stands still; the city goes on and nobody looks
            std::string first_;
            const int steps = int(q.minutes * 1800);
            int left[2] = {leaves(0), leaves(1)};
            for (int s = 0; s < steps; ++s) {
                p.hour = hour_of();
                if (away <= 0 && s % 30 == 0 && unit() < .005f) { all.clear(); how = int(unit() * 2.99f); away = 5 + unit() * (how == 2 ? 330 : unit() < .3f ? 800 : 60); }
                if (away > 0 && (away -= 1 / 30.f) <= 0) { all = all_of(r); continue; }
                if (away <= 0 || how != 1) {                // the town's clock and the trains', as year.cpp and city_moves.cpp have them
                    static const int uneven[] = {2, 3, 4, 3};
                    if (!q.held) ticks += q.pace == 0 ? uneven[s & 3] : q.pace == 1 ? 1 : q.pace == 2 ? s % 5 < 2 : s % 20 == 0;
                    const double before = std::fmod(seconds_, 360.), round_ = seconds_ - before;
                    seconds_ += 1 / 30.;
                    const float h = hour_of();
                    if (h > .9f && h < 5.2f && before <= 215 && seconds_ - round_ > 215) seconds_ = round_ + 215;
                    p.hour = h;
                }
                if (away > 0) { if (how == 0) rail::over(1600, 900); continue; }
                all[ann]->idle(p, 1.f / 30);
                bool edge = false;                          // within a hair of leaving either is right
                for (int i = 0; i < 2; ++i) {
                    const double off = std::fmod(seconds_ - (i ? 60 : 230) + 360, 360.);
                    edge = edge || off < .002 || off > 359.998;
                }
                if (edge) { p.said.clear(); p.sounds.clear(); continue; }
                ++looked;
                for (int i = 0; i < 2; ++i) {
                    const int n = leaves(i) + 1;            // the number of the one that comes next
                    if (n - 1 != left[i]) {                 // it has left: when it was to, if she saw it go
                        ++gone_;
                        if (!q.held && n - 2 == left[i] && told[i].count(n - 1) && std::fmod(seconds_ - (i ? 60 : 230) + 360, 360.) < .1) {
                            const float by = std::fabs(std::remainder(p.hour * 60 - told[i][n - 1], 1440.f));
                            worst = (std::max)(worst, by); late += by > 1.6f; ++timed;
                        }
                        left[i] = n - 1;
                    }
                    for (int k = 0; k < 4; ++k) {
                        const int to = times.to(i, k), was = plan[i].emplace(n + k, to).first->second;
                        if (was != to || to / 4 != i) { ++changed; if (first_.empty()) first_ = "after " + std::to_string(s / 30) + " s " + kTo[was].board + " became " + kTo[to].board; plan[i][n + k] = to; }
                    }
                }
                for (const auto& w : p.said) {              // what is called is what the board says
                    const int i = w.first.back() - '1';
                    ++called; other += w.second != kTo[plan[i][leaves(i) + 1] & 7].en;
                }
                p.said.clear(); p.sounds.clear();
                if (s % 15) continue;
                int k[2] = {}, row = 0;
                for (const std::string& line : board_rows(0)) {
                    int h = 0, m = 0, platform = 0; char town_[20] = {};
                    if (sscanf_s(line.c_str(), "%d.%d  %13c  %d", &h, &m, town_, unsigned(sizeof town_), &platform) != 4 || platform < 1 || platform > 2) { ++wrong; continue; }
                    std::string t = town_; while (!t.empty() && t.back() == ' ') t.pop_back();
                    const int i = platform - 1, n = leaves(i) + 1 + k[i]++;
                    wrong += t != kTo[plan[i][n] & 7].board;
                    if (!row++) wrong += plan[i][n] != times.to(times.first(), 0);        // and what the window offers first
                    const float now = float(h * 60 + m), was = told[i].emplace(n, now).first->second;
                    if (std::fabs(std::remainder(now - was, 1440.f)) > (q.held ? .01f : 1.1f)) { ++late; if (first_.empty()) first_ = "after " + std::to_string(s / 30) + " s " + t + " leaves at " + std::to_string(now) + ", not " + std::to_string(was); }
                }
                if (s > 1500 && sold < 0) {                 // a ticket bought now is for that town an hour later, too
                    rail::ticket_used();
                    all[buy]->begin(p); for (int j = 0; j < 20; ++j) all[buy]->step(p, false, 0, 0, 1.f / 30); all[buy]->step(p, true, 0, 0, 1.f / 30);
                    p.said.clear(); p.sounds.clear(); p.hints.clear();
                    int train = -1;
                    OK(rail::ticket(train, sold) && sold == times.to(times.first(), 0), "%s: the ticket is to %d, the first on the board to %d", name, sold, times.to(times.first(), 0));
                }
            }
            int train = -1, to = -1;
            OK(sold >= 0 && rail::ticket(train, to) && to == sold && train == sold / 4, "%s: the ticket was to %d and is to %d", name, sold, to);
            OK(changed == 0 && wrong == 0 && other == 0, "%s: %d times another town though nothing had left, %d lines of the board wrong, %d of %d calls; %s", name, changed, wrong, other, called, first_.c_str());
            OK(late == 0, "%s: %d times another hour than announced, at most %.1f minutes; %s", name, late, worst, first_.c_str());
            OK(looked > steps / 4 && (q.held && q.from < 5 ? gone_ < 2 : gone_ > 3) && (q.held || timed > 0), "%s: she saw %d of %d, %d trains left, %d before her eyes", name, looked, steps, gone_, timed);
            printf("the board at %s: %d trains gone, %d before her eyes and at most %.1f minutes off, %d calls\n", name, gone_, timed, worst, called);
        }
        year::pace_ = 1;
        rail::ticket_used();
    }
    // ---- and its voice: the sixteen recordings, in English whatever the text is in; never two at once; silent when she has left
    {
        std::set<std::string> all16;
        for (int i = 0; i < 2; ++i) for (const char* a : {"in", "go"}) for (const char* t : i ? std::array<const char*, 4>{"London", "Westborough", "Coldharbour", "Netherfold"} : std::array<const char*, 4>{"Marsh End", "Shipley Halt", "Upper Barrow", "St Orrin"})
            all16.insert(std::string("station/bh_ann_") + a + char('1' + i) + "|" + t);
        OK(all16.size() == 16, "%zu lines", all16.size());
        // Five rounds of the trains: how many lines were shown, how many spoken.
        const auto rounds = [&](const Room& r, bool busy, bool seat, int& shown, int& spoken) {
            auto all = all_of(r);
            const size_t ann = which(r, "bh_ann");
            Play p; stand(p, r); p.day = 60;
            if (busy) p.start("", nullptr);
            sitting = seat;
            speech::asked.clear(); speech::known.clear(); speech::over_each_other = 0; speech::until_ = -1;
            seconds_ = 400; shown = 0;
            for (float s = 0; s < 5 * 360; s += 1.f / 30) {
                seconds_ += 1 / 30.; p.hour = 9 + s / 180;
                all[ann]->idle(p, 1.f / 30);
                for (const auto& q : p.said) OK(q.second == (korean ? town_ko(speech::asked.back()) : town_en(speech::asked.back())), "%s is read while another town is heard", speech::asked.back().c_str());
                shown += int(p.said.size());
                hear(p);
            }
            sitting = false;
            spoken = int(speech::asked.size());
            OK(speech::over_each_other == 0, "%d calls over one another in %s", speech::over_each_other, r.name);
        };
        int shown = 0, spoken = 0;
        for (int room : {1, 2}) for (bool k : {false, true}) {
            korean = k; speech::length = 7000;
            rounds(rooms[room], false, false, shown, spoken);
            OK(speech::known == all16, "%zu of the sixteen in %s, or others", speech::known.size(), rooms[room].name);
            OK(shown == 20 && spoken == 20, "%d shown, %d spoken in five rounds", shown, spoken);
            const Spot* h = nullptr;
            for (const Spot& s : kSpots) if (!strcmp(s.room, rooms[room].name) && !strcmp(s.name, "bh_horn")) h = &s;
            OK(h && std::fabs(speech::horn[0] - (kX * 1024.f + h->x * 434)) < 1 && std::fabs(speech::horn[1] - (2560 - h->y * 434)) < 1 && std::fabs(speech::horn[2] - (kZ * 1024.f + h->z * 434)) < 1, "the voice comes from %.0f %.0f %.0f", speech::horn[0], speech::horn[1], speech::horn[2]);
            OK(speech::echo_ == (room == 1 ? 1.f : .3f), "echo %.1f in %s", speech::echo_, rooms[room].name);
            float worst = 1, corner = 0;                // speech.h: full up to 6500 level units from the horn, gone at 10400. Wherever ears can be in here
            for (int a = 0; a <= 10; ++a) for (int b = 0; b <= 10; ++b) for (float y : {.3f, 1.6f, 3.f}) {
                const Room& r = rooms[room];
                const float x = r.w * (float(a) / 10 - .5f), z = -.35f - r.d * float(b) / 10, d = 434 * std::sqrt((x - h->x) * (x - h->x) + (y - h->y) * (y - h->y) + (z - h->z) * (z - h->z));
                corner = (std::max)(corner, d); worst = (std::min)(worst, 1 - (d - 6500) / 3900);
            }
            OK(worst > .97f, "only %.2f of the loudspeaker in a corner of %s", worst, rooms[room].name);
            if (!k) printf("the loudspeaker of %s: farthest ear %.1f m off, %.0f %% of it there\n", rooms[room].name, corner / 434, 100 * worst);
        }
        speech::length = 15000;                         // longer than any of them, and than the quiet by itself
        rounds(rooms[1], false, false, shown, spoken);
        OK(spoken >= 10 && shown == spoken, "%d shown, %d spoken when they are long", shown, spoken);
        speech::length = 0;                             // no recording: the text is there all the same
        rounds(rooms[1], false, false, shown, spoken);
        OK(shown == 20, "%d shown without a recording", shown);
        speech::length = 7000;
        rounds(rooms[1], true, false, shown, spoken);   // busy: heard, not read
        OK(shown == 0 && spoken == 20, "busy: %d shown, %d spoken", shown, spoken);
        rounds(rooms[2], true, true, shown, spoken);    // over her tea: both
        OK(shown == 20 && spoken == 20, "at the table: %d shown, %d spoken", shown, spoken);
        // The log of a test turn: a line for every call, with the length announce() gave and how far the horn is; else nothing.
        OK(logged.empty(), "%zu lines in the player's log: %s", logged.size(), logged.empty() ? "" : logged[0].c_str());
        testing = true;
        for (int ms : {4910, 0}) for (bool busy : {false, true}) {
            speech::length = ms; logged.clear();
            rounds(rooms[1], busy, false, shown, spoken);
            size_t good = 0;
            const float far_ = std::hypot(std::hypot(-.5f, 4.9f - 1.6f), -6.f + rooms[1].d * .5f);           // stand(): the middle of the room
            for (size_t i = 0; i < logged.size() && i < speech::asked.size(); ++i) {
                char want[200];
                snprintf(want, sizeof want, "rooms: the loudspeaker of booking_hall: %s, %d ms%s, %.1f m from her, %s", speech::asked[i].substr(8).c_str(), ms, ms ? "" : " (no recording)", far_, busy ? "without text, she is busy" : "with its text");
                good += logged[i] == want;
                if (logged[i] != want && !i) printf("   log: %s\n  want: %s\n", logged[i].c_str(), want);
            }
            OK(spoken == 20 && good == 20, "%zu of %zu lines of the log are right", good, logged.size());
        }
        speech::length = 7000;
        for (int room : {1, 2}) {                       // she leaves in the middle of it, and is back at once
            const Room& r = rooms[room];
            auto all = all_of(r);
            const size_t ann = which(r, "bh_ann");
            Play p; stand(p, r); p.day = 60; p.hour = 9;
            seconds_ = 400; speech::until_ = -1;
            for (int i = 0; i < 30 * 400 && (speech::until_ < 0 || speech::until_ - seconds_ > 4); ++i) { seconds_ += 1 / 30.; all[ann]->idle(p, 1.f / 30); }
            OK(speech::until_ > seconds_, "nobody speaks in %s", r.name);
            speech::hushed = 0; const size_t before = speech::asked.size();
            logged.clear();
            all.clear();
            OK(logged.size() == 1 && logged[0].find("she leaves, it is silenced 4.0 s before") != std::string::npos, "the log of leaving: %s", logged.empty() ? "nothing" : logged[0].c_str());
            OK(speech::hushed == 1 && speech::until_ < 0, "it speaks on when she has left %s (%d)", r.name, speech::hushed);
            all = all_of(r);
            p.said.clear(); p.sounds.clear();
            for (int i = 0; i < 30 * 18; ++i) { seconds_ += 1 / 30.; all[ann]->idle(p, 1.f / 30); }
            OK(speech::asked.size() == before && p.said.empty(), "back in %s, it begins in the middle", r.name);
            logged.clear(); all.clear();
            OK(logged.empty(), "nobody spoke, and the log says so: %s", logged.empty() ? "" : logged[0].c_str());
        }
        testing = false;
        korean = false;
    }
    // ---- what comes only in one order: a second card, a card for each day of the week, a second ticket, the table without tea, bread alone, no train
    {
        const auto next_ = [&](const char* key) { const bool was = said.count(key) != 0; said.erase(key); return was; };
        const auto now_ = [&](const char* key) { OK(said.count(key), "no word of it: %s", key); };
        const auto run = [&](const Room& r, std::vector<std::unique_ptr<Thing>>& all, Play& p, size_t at, int every, int most) {
            all[at]->begin(p); hear(p);
            bool on = true;
            for (int i = 0; i < most && on; ++i) on = moment(r, all, at, p, on, every && i % every == every - 1, 0, 0);
            for (int i = 0; i < 3; ++i) moment(r, all, at, p, false, false, 0, 0);
        };
        rail::Card c;
        while (rail::take(c)) {}
        {
            const Room& r = rooms[0];
            auto all = all_of(r);
            const size_t card = which(r, "pr_card"), slot = which(r, "pr_slot");
            Play p; stand(p, r); p.hour = 10;
            for (int d = 0; d < 7; ++d) {
                p.day = 40 + d;
                run(r, all, p, card, 30, 900);
                if (!d) { next_("pr_card_have"); run(r, all, p, card, 30, 900); now_("pr_card_have"); }
                run(r, all, p, slot, 0, 300);
            }
            for (int k = 0; k < 6; ++k) now_(("pr_gone_" + std::to_string(k)).c_str());
            OK(!said.count("pr_gone_6"), "a card on a Sunday");
            while (rail::take(c)) {}
        }
        {
            const Room& r = rooms[1];
            auto all = all_of(r);
            const size_t buy = which(r, "h_bh_ticket");
            Play p; stand(p, r); p.hour = 10; p.day = 40;
            rail::ticket_used();
            run(r, all, p, buy, 30, 600);
            next_("bh_ticket_have"); run(r, all, p, buy, 30, 600); now_("bh_ticket_have");
            next_("bh_ticket_pick"); p.day = 41; run(r, all, p, buy, 30, 600); now_("bh_ticket_pick");          // yesterday's is no ticket
            rail::ticket_used();
        }
        {
            const Room& r = rooms[2];
            auto all = all_of(r);
            const size_t order = which(r, "h_rf_tea"), bread = which(r, "h_rf_sand"), sit = which(r, "rf_sit");
            Play p; stand(p, r); p.hour = 15; p.keeper = true;
            for (int d = 0; d < 6; ++d) { tea = {}; p.day = 130 + d; p.rain = d ? 0.f : .8f; run(r, all, p, sit, 30, 130); }         // nothing before her: she looks out
            OK(hinted.count("rf_key_look"), "no key to look out with");
            for (const char* q : {"rf_none", "rf_rain_1", "rf_rain_2", "rf_day_1", "rf_day_2", "rf_day_3", "rf_day_4", "rf_day_5", "rf_day_6"}) now_(q);
            run(r, all, p, bread, 0, 300);
            OK(tea.plate && tea.bites == 3 && tea.cup < 0, "no sandwich");
            next_("rf_done"); run(r, all, p, sit, 30, 30 * 14); now_("rf_sit_sand"); now_("rf_done");
            OK(tea.bites == 0, "%d bites left", tea.bites);
            all = all_of(r);
            while (!(times.gone > 1 && times.gone < 3 && times.next[times.first()] > 130)) moment(r, all, sit, p, false, false, 0, 0);
            run(r, all, p, order, 0, 300);
            all[sit]->begin(p); hear(p);
            bool on = true;
            for (int i = 0; i < 30 * 100 && on && tea.hot; ++i) on = moment(r, all, sit, p, on, false, 0, 0);
            OK(on && !tea.hot && times.gone > 90, "no train, and the tea is %s after %.0f s", tea.hot ? "hot" : "cold", times.gone);
            now_("rf_cool_late");
            next_("rf_done"); for (int i = 0; i < 30 * 14 && on; ++i) on = moment(r, all, sit, p, on, i % 30 == 29, 0, 0);
            now_("rf_done");
            while (!(times.next[times.first()] > 30 && times.next[times.first()] < 40)) moment(r, all, sit, p, false, false, 0, 0);
            tea = {};
            run(r, all, p, order, 0, 300);                  // and one with a train: cool the moment it has gone. She gets up, and sits down to it again
            next_("rf_cool"); run(r, all, p, sit, 0, 30 * 50); now_("rf_cool");
            OK(!tea.hot && tea.sips == 3, "%d sips, %s", tea.sips, tea.hot ? "hot" : "cool");
            next_("rf_sit"); run(r, all, p, sit, 0, 30); now_("rf_sit");
            tea = {};
        }
    }
    // ---- every line has been heard, every key been named. What cannot be reached from here stands in the list, and why
    const std::map<std::string, const char*> elsewhere = {
        {"bh_ticket_shut", "only where nobody carries her: kBoards is true in every tree that has city_bus.h"}, {"bh_ride_shut", "the same"},
        {"bh_ride_off", "city_bus.cpp says it, through rail::line()"}, {"bh_ride_back", "city_bus.cpp"}, {"bh_ride_cord", "city_bus.cpp"},
    };
    int mute = 0;
    for (const auto& w : words) {
        if (!w.first.compare(0, 3, "do_") || w.first == "post_office" || w.first == "booking_hall" || w.first == "buffet") continue;       // prompts and names: looked at above
        const bool there = said.count(w.first) || hinted.count(w.first), known = elsewhere.count(w.first) != 0;
        if (!there) { mute += !known; printf("never said: %s%s%s\n", w.first.c_str(), known ? ": " : "", known ? elsewhere.at(w.first) : ""); }
        OK(!there || !known, "%s is said after all: out of the list", w.first.c_str());
    }
    OK(mute == 0, "%d lines nobody ever hears", mute);
    if (!awaited.empty()) printf("sounds still to come with sound_rooms_w2.py:%s\n", awaited.c_str());
    printf("%d turns, %zu lines said of %zu, the longest until she was free %.0f s (%s)\n", tries, said.size(), words.size(), longest, slowest.c_str());
    printf("%s\n", bad ? "RESULT: FAILED" : "RESULT: ALL PASS");
    return bad != 0;
}
