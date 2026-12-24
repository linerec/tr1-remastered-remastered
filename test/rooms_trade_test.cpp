// Victory Video, Pennington's the baker's and Tolliver's Toys without a game: everything one can do there, begun alone and hundreds of
// times with somebody's elbow on the keys. Nothing holds her, every eye stays inside its room, every line is there in both languages,
// every sound has a name in the bank; then the errands themselves, from the shelf to the seat and from the oven to the sparrow, a train
// round its line, and Last Boat Home as three kinds of people play it. Takes the source in whole; links src\city_rooms_trade_film.cpp.
#define NOMINMAX
#include "../src/city_rooms_trade.cpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <thread>

#ifdef _WIN32
#pragma comment(lib, "user32.lib")
#endif

using namespace trmod;
using namespace trmod::city;
using namespace trmod::city::play;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad < 40) { printf("FAILED line %d: %s  ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

// ------------------------------------------------------------------------------------------ what the game is for the three shops
struct Spot { const char* name; int room; float x, y, z; int yaw; };
struct Use { const char* name; int room; float x, y, z; };
static const Spot kMarks[] = {                      // as laras_home/city/trade_*.py leave them on the lots of today
    {"shut_vv", 0, -1.95f, 1.440f, -0.11f, 0}, {"vv_car", 0, 1.55f, 1.040f, -3.32f, 64}, {"vv_desk", 0, 1.58f, 1.040f, -3.82f, -90}, {"vv_tv0", 0, 2.06f, 2.201f, -5.06f, -38},
    {"vv_night", 0, 3.00f, 0.000f, -5.10f, 0}, {"vv_ask", 0, 2.79f, 2.100f, -6.00f, -90}, {"vv_slot", 0, 2.48f, 0.395f, -9.73f, -90}, {"vv_tv1", 0, 2.54f, 0.841f, -9.65f, -90},
    {"vv_seat", 0, 1.02f, 0.450f, -9.94f, -90},
    {"shut_pn", 1, 1.50f, 1.460f, -0.09f, 0}, {"pn_s0", 1, -2.27f, 0.981f, -4.43f, 0}, {"pn_s1", 1, -2.27f, 1.316f, -4.43f, 0}, {"pn_s2", 1, -2.27f, 1.651f, -4.43f, 0},
    {"pn_s3", 1, -2.27f, 1.986f, -4.43f, 0}, {"pn_s4", 1, -2.27f, 2.321f, -4.43f, 0}, {"pn_c0", 1, -2.16f, 0.946f, -2.94f, 0}, {"pn_c1", 1, -2.16f, 1.186f, -2.94f, 0},
    {"pn_c2", 1, -1.46f, 0.946f, -2.94f, 0}, {"pn_c3", 1, -1.46f, 1.186f, -2.94f, 0}, {"pn_desk", 1, 0.28f, 0.941f, -2.77f, 0}, {"pn_w0", 1, -2.18f, 0.751f, -0.87f, 0},
    {"pn_w3", 1, -2.18f, 1.051f, -0.48f, 0}, {"pn_w1", 1, -1.50f, 0.751f, -0.87f, 0}, {"pn_w4", 1, -1.50f, 1.051f, -0.48f, 0}, {"pn_w2", 1, -0.82f, 0.751f, -0.87f, 0},
    {"pn_w5", 1, -0.82f, 1.051f, -0.48f, 0}, {"pn_ledge0", 1, 0.35f, 1.020f, -0.52f, 180}, {"pn_night", 1, -2.70f, 1.860f, -3.02f, 90}, {"pn_light", 1, -1.62f, 1.420f, -12.98f, 0},
    {"pn_door", 1, 1.36f, 1.345f, -11.58f, 0}, {"pn_clock", 1, 0.12f, 2.420f, -11.56f, 0}, {"pn_peel", 1, 1.36f, 1.352f, -11.55f, 0}, {"pn_r0", 1, -2.42f, 0.200f, -6.77f, 90},
    {"pn_r1", 1, -2.42f, 0.200f, -7.49f, 90}, {"pn_r2", 1, -2.42f, 0.200f, -8.21f, 90},
    {"shut_tt", 2, 1.52f, 1.520f, -0.09f, 0}, {"tt_l0", 2, -2.50f, 2.620f, -8.05f, 0}, {"tt_l1", 2, -2.50f, 2.620f, -0.65f, 0}, {"tt_l2", 2, 2.50f, 2.620f, -0.65f, 0},
    {"tt_l3", 2, 2.50f, 2.620f, -8.05f, 0}, {"tt_beam", 2, -2.70f, 2.604f, -1.27f, 0}, {"tt_halt", 2, 2.50f, 2.620f, -4.95f, 0}, {"tt_horse", 2, -1.44f, 0.436f, -0.14f, 62},
    {"tt_game", 2, 1.59f, 0.976f, -4.02f, -90}, {"tt_walk0", 2, 1.48f, 0.961f, -4.54f, 0}, {"tt_walk1", 2, 1.48f, 0.961f, -5.98f, 0}, {"tt_card", 2, -0.83f, 0.601f, -3.72f, 0},
    {"tt_night", 2, -0.82f, 0.651f, -5.56f, 0},
};
static const Use kUses[] = {
    {"vv_shelf", 0, -2.50f, 1.10f, -4.30f}, {"vv_shelf2", 0, -2.50f, 1.10f, -7.18f}, {"vv_red", 0, -0.70f, 1.00f, -2.59f}, {"h_vv_lend", 0, 1.18f, 1.10f, -3.15f},
    {"h_vv_back", 0, 1.18f, 1.10f, -2.85f}, {"vv_talk", 0, 1.28f, 1.20f, -3.35f}, {"vv_watch", 0, 1.25f, 0.80f, -9.94f}, {"pn_ledge", 1, 0.35f, 1.00f, -0.97f},
    {"pn_photo", 1, -2.20f, 1.60f, -3.02f}, {"h_pn_roll", 1, 0.28f, 1.10f, -2.70f}, {"h_pn_ask", 1, 0.10f, 1.10f, -2.70f}, {"pn_talk", 1, 0.35f, 1.20f, -3.57f},
    {"pn_oven", 1, 1.82f, 1.00f, -2.87f}, {"tt_horse", 2, -1.32f, 0.90f, -1.10f}, {"h_tt_game", 2, 1.22f, 1.00f, -4.02f}, {"tt_talk", 2, 1.22f, 1.20f, -5.30f},
    {"tt_hospital", 2, 1.22f, 1.00f, -6.65f}, {"tt_train", 2, 2.30f, 1.20f, -2.80f},
};
struct Room { const char* name; float w, d, h; };
static const Room kRooms[3] = {{"victory_video", 6.f, 10.6f, 2.95f}, {"penningtons", 5.4f, 12.5f, 3.15f}, {"tollivers", 5.6f, 8.f, 3.5f}};
static std::vector<std::pair<std::string, Maker>>& makers() { static std::vector<std::pair<std::string, Maker>> m; return m; }
static std::map<std::string, Dress>& dresses() { static std::map<std::string, Dress> m; return m; }
static std::vector<std::string>& models() { static std::vector<std::string> m; return m; }
static std::string models_text;
static bool g_ko = false;
static int uploads = 0, texts = 0;

namespace trmod {
bool quest_in_korean() { return g_ko; }
bool cfg_testing() { return true; }
void log(const char*, ...) {}
namespace roomgl { const rooms::File* file() { static rooms::File f; return &f; } }
namespace city { namespace play {
Registered::Registered(const char* prefix, Maker m) { makers().push_back({prefix, m}); }
Dressed::Dressed(const char* room, Dress f) { dresses()[room] = f; }
Mark mark_of(const std::string& room, const std::string& n) {
    Mark m;
    for (const Spot& s : kMarks) if (n == s.name && room == kRooms[s.room].name) { m.p[0] = s.x; m.p[1] = s.y; m.p[2] = s.z; m.yaw = float(s.yaw) * 3.14159265f / 180; m.there = true; break; }
    return m;
}
Mark Play::mark(const std::string& n) const { return mark_of(name, n); }
int model(const std::string& n) {
    for (size_t i = 0; i < models().size(); ++i) if (models()[i] == n) return int(i);
    models().push_back(n);
    return int(models().size()) - 1;
}
// as in the game: picture() knows what lies in the file, never a canvas
std::set<std::string> painted;
int canvas(const std::string& n, int w, int h, const std::vector<uint32_t>& px, uint64_t) { painted.insert(n); OK(px.size() == size_t(w) * size_t(h), "%zu dots for %d x %d", px.size(), w, h); ++uploads; return 7; }
int picture(const std::string& n) { return painted.count(n) ? -1 : 7; }
} }
namespace paint {                                   // a canvas that only counts
Canvas::Canvas(int w_, int h_, uint32_t) : w(w_), h(h_) {}
Canvas::~Canvas() {}
void Canvas::box(float, float, float, float, uint32_t, float) {}
void Canvas::frame(float, float, float, float, uint32_t, float, float) {}
void Canvas::line(float, float, float, float, uint32_t, float) {}
void Canvas::lines(const std::vector<float>&, uint32_t, float) {}
void Canvas::shape(const std::vector<float>&, uint32_t) {}
void Canvas::ring(float, float, float, uint32_t, float, float, float) {}
void Canvas::disc(float, float, float, float, uint32_t) {}
void Canvas::oval(float, float, float, float, uint32_t, float) {}
void Canvas::zoom(float) {}
float Canvas::text(const std::wstring&, const wchar_t*, float, uint32_t, float, float, float, Align, bool, bool, bool, float) { ++texts; return 0; }
float Canvas::width(const std::wstring&, const wchar_t*, float, bool, bool) { return 0; }
void Canvas::speckle(uint32_t, float) {}
void Canvas::turn(float, float, float) {}
void Canvas::picture(void*, float, float) {}
const std::vector<uint32_t>& Canvas::rgba() { out_.assign(size_t(w) * size_t(h), 0xFF808080u); return out_; }
}
}

// ------------------------------------------------------------------------------------------ words and sounds, as the sources have them
static std::map<std::string, int> words;            // key: how many languages it is there in
static std::string sounds_text;
static std::string whole(const std::string& path) { std::ifstream f(path, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void read(const char* name, int least = 60) {
    std::istringstream in(whole(std::string("laras_home/city/rooms_words_") + name + ".txt"));
    int n = 0;
    for (std::string l; std::getline(in, l); ++n) {
        if (l.empty() || l[0] == '#') continue;
        const size_t a = l.find('|'), b = l.find('|', a + 1);
        OK(a != std::string::npos && b != std::string::npos && l.find('|', b + 1) == std::string::npos, "%s", l.c_str());
        if (b == std::string::npos) continue;
        const std::string key = l.substr(0, a), en = l.substr(a + 1, b - a - 1), ko = l.substr(b + 1);
        OK(!words.count(key), "twice: %s", key.c_str());
        words[key] = int(!en.empty()) + int(!ko.empty());
        bool hangul = ko == "{t}";
        for (unsigned char c : ko) hangul = hangul || (c >= 0xEA && c <= 0xED);
        OK(hangul, "no Korean: %s", key.c_str());
        for (unsigned char c : en) OK(c < 0xEA || c > 0xED, "Korean in the English of %s", key.c_str());
    }
    OK(n >= least, "no words for %s", name);
}

// ------------------------------------------------------------------------------------------ a visitor
static uint32_t dice = 97;
static float unit() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
static std::set<std::string> said, heard;
static bool inside(const Room& r, const float* p, float over) { return std::fabs(p[0]) < r.w / 2 + over && p[1] > -.2f && p[1] < r.h + over && p[2] < .4f + over && p[2] > -.35f - r.d - over; }

struct Visit {                                      // the room with everything in it, and her
    const Room& r;
    int n;
    Play p;
    std::vector<std::pair<std::string, std::unique_ptr<Thing>>> all;
    std::vector<std::string> lines;                 // said since somebody last asked
    Thing* now = nullptr;
    float clock = 0;
    size_t screens = 0;                             // sets that show a picture, at the last step
    uint64_t seen = 0;                              // the sheet she had before her last
    Visit(int room, float hour, int day) : r(kRooms[room]), n(room) {
        p.name = r.name; p.at = 3; p.hour = hour; p.day = day; p.lara[2] = -r.d * .4f; unit(); p.dice = dice;
        for (const Use& u : kUses) if (u.room == room) {
            const float at[3] = {u.x, u.y, u.z};
            std::unique_ptr<Thing> t;
            for (const auto& m : makers()) if (!t && !std::string(u.name).compare(0, m.first.size(), m.first)) t = m.second(u.name, at);
            OK(t != nullptr, "nothing to do at %s", u.name);
            if (t) all.push_back({u.name, std::move(t)});
        }
    }
    void hear() {
        for (const auto& s : p.said) {
            said.insert(s.first); lines.push_back(s.first);
            const auto w = words.find(s.first);
            OK(w != words.end() && w->second == 2, "said but not written: %s", s.first.c_str());
        }
        const auto sound = [](const std::string& s) { if (heard.insert(s).second) OK(sounds_text.find("'" + s + "'") != std::string::npos, "no such sound: %s", s.c_str()); };
        for (const auto& s : p.sounds) sound(s.name);
        if (!p.music.empty()) sound(p.music);
        for (const auto& h : p.hints) {             // what the strip says the keys do
            said.insert(h.second);
            const auto w = words.find(h.second);
            OK(!h.first.empty() && w != words.end() && w->second == 2, "a key without a word: %s", h.second.c_str());
        }
        OK(p.hints.size() <= 4, "%zu keys at once", p.hints.size());
        p.said.clear(); p.sounds.clear();
    }
    void begin(const std::string& what) {
        for (auto& t : all) if (t.first == what) {
            for (const Use& u : kUses) if (what == u.name) { p.lara[0] = u.x; p.lara[2] = u.z + .3f; }
            now = t.second.get(); now->begin(p); hear();
            OK(now->onlooker() == (what == "tt_train"), "%s: is that what she sees herself, or does somebody look at her?", what.c_str());
        }
    }
    void step(bool e = false, uint32_t keys = 0, uint32_t fresh = 0, float dt = 1 / 30.f) {
        p.music.clear(); p.hush = 0; p.lens = 1; p.hints.clear();
        clock += dt;
        if (now && ((now->seated() && (fresh & WALK)) || !now->step(p, e, keys, fresh, dt))) now = nullptr;
        for (auto& t : all) if (t.second.get() != now) t.second->idle(p, dt);
        std::vector<roomgl::Extra> x, d;
        std::vector<roomgl::Screen> q;
        for (auto& t : all) t.second->show(p, x, q);
        dresses()[r.name](3, p.hour, p.day, clock, d);
        screens = q.size();
        OK(d.size() <= 60 && x.size() <= 60 && q.size() <= 4, "%zu by itself, %zu extras, %zu screens in %s", d.size(), x.size(), q.size(), r.name);
        for (const auto* v : {&x, &d}) for (const auto& o : *v) {
            const float l = o.q[0] * o.q[0] + o.q[1] * o.q[1] + o.q[2] * o.q[2] + o.q[3] * o.q[3];
            OK(std::fabs(l - 1) < .01f && o.scale > 0 && o.scale < 3 && std::isfinite(o.p[0] + o.p[1] + o.p[2]) && inside(r, o.p, .2f), "%s at %.2f %.2f %.2f, turn %.3f, in %s", models()[size_t(o.model)].c_str(), o.p[0], o.p[1], o.p[2], l, r.name);
        }
        float from[3] = {}, look[3] = {};
        if (now && now->view(from, look))
            OK(inside(r, from, 0) && std::isfinite(look[0] + look[1] + look[2]) && std::fabs(from[0] - look[0]) + std::fabs(from[1] - look[1]) + std::fabs(from[2] - look[2]) > .01f, "an eye at %.2f %.2f %.2f in %s", from[0], from[1], from[2], r.name);
        std::vector<uint32_t> px; int w = 0, h = 0; uint64_t of = 0;
        if (now && now->page(px, w, h, of)) OK(px.size() == size_t(w) * size_t(h) && w > 0, "a page of %d x %d", w, h);
        hear();
    }
    void wait(float s, bool e = false, uint32_t fresh = 0) { for (int k = 0; k < int(s * 30); ++k) step(e && !k, 0, k ? 0u : fresh); }
    // Sheets and films are painted beside the game, by threads that get their turn when the PC has one to spare: whoever needs what they
    // paint waits for the thing itself, never for a time.
    template <class F> bool until(const char* what, F there) {
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (!there()) {
            if (std::chrono::steady_clock::now() > limit) { OK(false, "a minute, and still no %s", what); return false; }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            step();
        }
        return true;
    }
    bool sheet() {                                  // the next one: not the one she has already seen
        return until("sheet", [&] {
            std::vector<uint32_t> px; int w = 0, h = 0; uint64_t of = 0;
            if (!now || !now->page(px, w, h, of) || of == seen) return false;
            seen = of;
            return true;
        });
    }
    bool pictures(size_t many) { return until("picture on the sets", [&] { return screens >= many; }); }
    bool told(const char* key) const { return std::find(lines.begin(), lines.end(), key) != lines.end(); }
};

// ------------------------------------------------------------------------------------------ everything, with an elbow on the keys
static void elbows() {
    int tries = 0, held = 0;
    for (int n = 0; n < 3; ++n) for (int k = 0; k < 48; ++k) {
        Visit v(n, 0, 0);
        for (int i = 0; i < 24; ++i) {
            v.p.hour = 24 * unit(); v.p.day = int(365 * unit()); v.p.rain = unit() < .3f ? unit() : 0.f; v.p.keeper = unit() < .7f; g_ko = unit() < .5f;
            const std::string what = v.all[size_t(unit() * (float(v.all.size()) - .01f))].first;
            v.begin(what);
            float s = 0;
            for (; v.now && s < 150; s += 1 / 30.f) {
                const uint32_t fresh = s > .3f && unit() < .02f ? unit() < .1f ? uint32_t(tr1::IN_LOOK) : 1u << int(unit() * 3.99f) : 0u, held_ = (fresh & WALK) | (unit() < .3f ? 1u << int(unit() * 3.99f) : 0u);
                v.step(unit() < .06f, held_, fresh, i % 7 == 3 ? 1 / 12.f : 1 / 30.f);
            }
            ++tries; held += v.now != nullptr;
            OK(!v.now, "%s held her", what.c_str());
            v.now = nullptr;
            v.wait(.5f);
        }
    }
    for (const Use& u : kUses) {                    // and with nobody at the keys: a sheet and the footplate she keeps as long as she likes
        Visit v(u.room, 11.f, 62);
        OK(words.count(std::string("do_") + u.name) && strlen(u.name) < 16, "no prompt for %s", u.name);
        v.begin(u.name);
        v.wait(!strcmp(u.name, "h_tt_game") ? 100.f : 30.f);
    }
    printf("%d turns, %d held her\n", tries, held);
}
// What they show by themselves at any hour of the year; and never a loaf at three.
static void windows() {
    std::set<std::string> night;
    for (int k = 0; k < 9000; ++k) for (int n = 0; n < 3; ++n) {
        const float hour = std::fmod(float(k) * .37f, 24.f);
        const int day = k % 365;
        std::vector<roomgl::Extra> d;
        dresses()[kRooms[n].name](3, hour, day, float(k) * .11f, d);
        OK(d.size() <= 60, "%zu things by itself", d.size());
        for (const auto& e : d) { const std::string& m = models()[size_t(e.model)]; if (m.find("_night") != std::string::npos) { night.insert(m); OK(dark(hour, day), "%s at %.1f", m.c_str(), hour); } }
    }
    OK(night.size() == 3, "%zu lights are left on", night.size());
    for (int day = 0; day < 365; ++day) {
        OK(bread::left(15, day) == 0 && bread::left(3.9f, day) == 0, "bread at the wrong hour");
        OK(bread::sunday(day) ? bread::left(8, day) == 0 : bread::left(8, day) > 50 && bread::left(6, day) > 40, "day %d", day);
    }
}
static void video() {
    tapes::back(); hand_ = -1;
    Visit v(0, 15, 61);
    v.begin("vv_shelf"); v.sheet(); v.wait(.5f); const int first = hand_;
    v.wait(.1f, false, RIGHT); v.sheet(); v.wait(.5f); v.wait(1, true);
    OK(first < 0 && !v.now && hand_ >= 0 && v.told("vv_take"), "the box did not come along");
    v.begin("h_vv_lend"); v.wait(10);
    OK(!v.now && tapes::lent().film >= 0 && tapes::lent().day == 61, "not lent");
    v.lines.clear(); v.begin("h_vv_lend"); v.wait(.5f); OK(v.told("vv_have"), "two at once");
    v.begin("vv_shelf2"); v.sheet(); v.wait(.5f); v.wait(1, true); OK(v.told("vv_take_two"), "another one, and not a word");
    v.begin("vv_shelf"); v.sheet(); v.wait(.5f); v.wait(1, false, BACK); OK(v.told("vv_put") && hand_ < 0 && !v.now, "not put back");
    v.begin("vv_watch"); v.pictures(2); v.wait(80);
    OK(v.told("vv_verdict") && tapes::lent().seen && !v.now, "the film did not end");
    v.lines.clear(); v.p.day = 64; v.begin("h_vv_back"); v.wait(.2f); OK(v.told("vv_back_good") && tapes::lent().film < 0, "not taken back");
    tapes::lend(5, 80); tapes::saw(); v.lines.clear(); v.p.day = 81; v.begin("h_vv_back"); v.wait(.2f); OK(v.told("vv_back_early"), "early, and nobody is surprised");
    tapes::lend(3, 60); v.lines.clear(); v.p.day = 70; v.begin("h_vv_back"); v.wait(.2f); OK(v.told("vv_back_late"), "no word about seven nights");
    v.lines.clear(); hand_ = -1; v.begin("vv_watch"); v.wait(80); OK(v.told("vv_minute") && !v.now, "a minute for nothing, and no end to it");
    for (int f = 0; f < 12; ++f) for (int ko = 0; ko < 2; ++ko) OK(!tapes::name(f, ko != 0).empty() && !tapes::verdict(f, ko != 0).empty(), "film %d has no name", f);
}
static void bakery() {
    Visit v(1, 7, 61);
    bought_ = Bought();
    v.begin("h_pn_roll"); v.wait(6); OK(!v.now && bought_.bites == 0, "no roll");
    v.begin("pn_ledge"); v.wait(1); for (int i = 0; i < 3; ++i) v.wait(3, true); v.wait(8);
    OK(v.told("pn_bite_1") && v.told("pn_bite_2") && v.told("pn_crumbs") && v.told("pn_fed"), "the sparrow has not been paid");
    v.now = nullptr; v.lines.clear(); v.p.hour = 15.2f;
    v.begin("h_pn_roll"); v.wait(6); OK(v.told("pn_kept_1") && v.told("pn_kept_2") && bought_.loaf, "the last loaf was not given");
    bought_ = Bought(); v.lines.clear(); v.begin("h_pn_roll"); v.wait(1); OK(v.told("pn_gone") && !v.told("pn_kept_2"), "the last loaf was given twice");
    v.p.day = 62; v.lines.clear(); v.begin("h_pn_roll"); v.wait(6); OK(v.told("pn_kept_2"), "none kept the day after");
}
static void railway() {
    const toys::Way way = toys::way();
    Visit v(2, 12, 62);
    int stood = 0; float was = 1;
    for (int k = 0; k < 30 * 200; ++k) {            // by itself: it stops at the Halt and nowhere else
        v.step();
        const float s = toys::train_.speed;
        if (s == 0 && was > 0) { ++stood; float d = std::fabs(toys::train_.pos - way.halt); d = (std::min)(d, way.length() - d); OK(d < .1f, "it stands %.2f m off", d); }
        was = s;
    }
    OK(stood >= 2, "it stood %d times", stood);
    for (float s = 0; s < way.length(); s += .05f) {
        float u[3], w[3], d[2];
        way.at(s, u, d); way.at(s + .05f, w, nullptr);
        OK(std::fabs(std::hypot(w[0] - u[0], w[2] - u[2]) - .05f) < .002f && std::hypot((w[0] - u[0]) / .05f - d[0], (w[2] - u[2]) / .05f - d[1]) < .08f, "a gap in the line at %.2f", s);
    }
    v.lines.clear(); v.begin("tt_train");
    for (int round = 0; round < 6; ++round) {       // to the Halt and to a stand, five times; then a good step too far
        for (int k = 0; k < 30 * 9; ++k) v.step(false, k < 120 ? FWD : 0u, k == 1 ? FWD : 0u);
        for (int k = 0; k < 3000 && toys::train_.speed > 0; ++k) {
            const float ahead = std::fmod(way.halt + (round > 4 ? .7f : 0.f) - toys::train_.pos + way.length(), way.length()), s = toys::train_.speed;
            v.step(false, ahead < s * s / 1.5f + .03f || toys::train_.want < .01f ? BACK : toys::train_.want < .5f ? FWD : 0u, 0);
        }
        v.wait(1);
        OK(v.now && toys::train_.speed == 0, "it does not stand");
    }
    OK(v.told("tt_halt_1") && v.told("tt_halt_miss"), "nobody notices a stop");
    v.step(false, LEFT, LEFT); OK(!v.now && !toys::train_.driven, "she cannot get down");
}
// Last Boat Home. kind: 0 anything, 1 the greedy, 2 whoever sees through it, 3 whoever has listened: the tide first, home when home is
// one move away, one and two when they can be left, and else whatever comes to hand. How many she wins of many.
static void listened(const Harbour& h, int& q, int& n) {
    if (h.left() == 12) { q = Harbour::kTide; n = 1; return; }
    for (int wanted = 0; wanted < 2; ++wanted) for (q = Harbour::kTide; q >= 0; --q) for (n = 1; h.may(q) && n <= (q == Harbour::kTide ? 1 : h.pile[q]); ++n) {
        Harbour g = h;
        g.take(q, n);
        if (wanted ? g.left() == 3 && g.quays() == 2 : g.left() == 0) return;
    }
    do q = int(unit() * 3.999f); while (!h.may(q));
    n = q == Harbour::kTide ? 1 : 1 + int(unit() * (float(h.pile[q]) - .01f));
}
static int games(int many, int kind, int lost) {
    int won = 0;
    for (int g = 0; g < many; ++g) {
        g_lost = lost; g_won = 0;
        Visit v(2, 12, 60 + g % 200);
        v.begin("h_tt_game");
        bool mine = false; int q0 = 0, n0 = 1, k = 0;
        Harbour h;
        while (v.now && ++k < 30 * 400) {
            std::vector<roomgl::Extra> x; std::vector<roomgl::Screen> s;
            for (auto& t : v.all) if (t.second.get() == v.now) t.second->show(v.p, x, s);
            int pile[3] = {}, ring[3] = {};          // read off the board: boats by their quay, rings under those that are meant
            const Mark m = v.p.mark("tt_game");
            for (const auto& o : x) {
                const std::string& n = models()[size_t(o.model)];
                for (int i = 0; i < 3; ++i) {
                    float c[3];
                    at(m, 0, 0, (.155f + .195f * float(i) - .375f) * .512f, c);
                    const bool here = std::fabs((o.p[0] - c[0]) * std::sin(m.yaw) + (o.p[2] - c[2]) * std::cos(m.yaw)) < .02f;
                    pile[i] += here && n.compare(0, 7, "tt_ship") == 0; ring[i] += here && n == "tt_ring";
                }
            }
            const int rings = ring[0] + ring[1] + ring[2], rows = (ring[0] > 0) + (ring[1] > 0) + (ring[2] > 0);
            bool e = false; uint32_t f = 0;
            if (rings) {
                if (!mine) {
                    mine = true;
                    for (int i = 0; i < 3; ++i) h.pile[i] = pile[i];
                    if (kind == 2) OK(h.best(q0, n0) , "she was told to and there is no way home");
                    else if (kind == 3) listened(h, q0, n0);
                    else { do q0 = int(unit() * 3.999f); while (!h.may(q0)); n0 = q0 == Harbour::kTide ? 1 : kind == 1 ? h.pile[q0] : 1 + int(unit() * (float(h.pile[q0]) - .01f)); }
                }
                if (k % 4 == 0) {
                    const int now = rows > 1 ? int(Harbour::kTide) : ring[0] ? 0 : ring[1] ? 1 : 2;
                    if (now != q0) f = BACK; else if (now == Harbour::kTide || rings == n0) e = true; else f = rings < n0 ? LEFT : RIGHT;
                }
            } else mine = false;
            v.step(e, f, f);
        }
        OK(!v.now, "a game that does not end");
        OK(g_lost + g_won == lost + 1, "a game that nobody won");
        won += g_won;
    }
    return won;
}
static void boats() {
    int homes = 0;                                  // from every harbour there is a way home or there is none, and best() knows
    for (int a = 0; a < 4; ++a) for (int b = 0; b < 5; ++b) for (int c = 0; c < 6; ++c) if (a + b + c) {
        Harbour h; h.pile[0] = a; h.pile[1] = b; h.pile[2] = c;
        int q = 0, n = 0;
        const bool good = h.best(q, n);
        OK(good == Harbour::home(a, b, c) && h.may(q), "%d %d %d", a, b, c);
        homes += good;
        h.take(q, n);
        OK(h.left() < a + b + c && (!good || !Harbour::home(h.pile[0], h.pile[1], h.pile[2])), "%d %d %d", a, b, c);
    }
    OK(!Harbour::home(0, 1, 2) && !Harbour::home(2, 3, 4) && Harbour::home(3, 4, 5), "what Mrs Finnis says about one and two is not true");
    const int first = games(12, 0, 0), told_ = games(12, 2, 1), any = games(80, 0, 4), greedy = games(80, 1, 4), once = games(80, 3, 2), twice = games(80, 3, 4);
    OK(first == 0, "%d of 12 first games won: the first is hers", first);
    OK(told_ == 12, "%d of 12 won by whoever does what she says", told_);
    OK(once > 16 && once < 74 && twice >= once && any > 2, "listening wins %d, later %d, anything goes %d of 80: too hard or too easy", once, twice, any);
    printf("harbours with a way home %d of 119; won: first game %d of 12, seeing through it %d of 12, having listened %d of 80, and two games later %d, anything %d, greedy %d\n", homes, first, told_, once, twice, any, greedy);
}

int main() {
    read("trade"); read("keys", 4);
    for (const char* f : {"a", "b", "c", "cafe", "d", "t", "trade"}) sounds_text += whole(std::string("laras_home/city/sound_rooms_") + f + ".py");
    sounds_text += whole("laras_home/city/sound_rooms.py");
    for (const Room& r : kRooms) OK(words.count(r.name) && dresses().count(r.name), "%s has no name or shows nothing", r.name);
    elbows(); windows(); video(); bakery(); railway(); boats();
    for (const char* f : {"things_trade_video.py", "things_trade_bakery.py", "things_trade_toys.py"}) models_text += whole(std::string("laras_home/city/") + f);
    const std::string films_text = whole("laras_home/city/paint_trade_video.py");
    for (const std::string& m : models()) {         // every model by its name, or by the name without what a loop counts up
        const size_t end = m.find_last_not_of("0123456789ab") + 1;
        const bool there = models_text.find(m) != std::string::npos || models_text.find(m.substr(0, end)) != std::string::npos || !m.compare(0, 7, "d_hand_") || (!m.compare(0, 5, "vv_b_") && films_text.find("@film('" + m.substr(5) + "'") != std::string::npos) || (!m.compare(0, 3, "pn_") && models_text.find(m.substr(3, m.size() - 5) + "=(") != std::string::npos);
        OK(there, "no model %s", m.c_str());
    }
    for (const char* key : {" E ", " Esc", "E\xeb\xa5\xbc", "E\xeb\xa1\x9c", "\xeb\xb0\xa9\xed\x96\xa5\xed\x82\xa4"})      // no key is named in a sentence: it may be another one, or a pad's
        OK((" " + whole("laras_home/city/rooms_words_trade.txt")).find(key) == std::string::npos, "a key by its name: %s", key);
    const std::string cards = whole("laras_home/city/things_card.py");
    for (int n = 0; n < 3; ++n) {                   // the card for the hours when nobody is in: a mark on the door, a model of the same name, and both in PLACES
        int there = 0;
        for (const Spot& s : kMarks) if (s.room == n && !std::string(s.name).compare(0, 5, "shut_")) { ++there; OK(models_text.find("shut_card('" + std::string(s.name + 5) + "'") != std::string::npos && whole("laras_home/city/places_trade.py").find("'" + std::string(s.name) + "'") != std::string::npos, "%s", s.name); }
        OK(there == 1 && !cards.empty(), "%d cards for the door of %s", there, kRooms[n].name);
    }
    static const char* const old[][2] = {{"places_a.py", "nell"}, {"places_arch.py", "eastwick"}, {"b_books.py", "marlowe"}, {"b_news.py", "oxley"}, {"b_records.py", "mere"}, {"places_cafe.py", "kettle"}, {"places_press_radio.py", "radio"}, {"places_toll.py", "toll"}, {"places_sovereign.py", "sovereign"}};
    for (const auto& q : old) {                     // and in the older houses: hung once, spare once, painted, made
        const std::string n = q[1], f = whole(std::string("laras_home/city/") + q[0]), places = q[0][0] == 'b' ? whole("laras_home/city/places_b.py") : f;
        const auto once = [](const std::string& t, const std::string& w) { const size_t i = t.find(w); return i != std::string::npos && t.find(w, i + 1) == std::string::npos; };
        OK(once(f, "hang_shut(k, '" + n + "'") && once(places, "'shut_" + n + "'") && once(whole("laras_home/city/paint_card.py"), "@picture('shut_" + n + "'") && once(cards, "('" + n + "', "), "the card of %s", n.c_str());
        OK(("shut_" + n).size() < 16, "%s is too long a name", n.c_str());
    }
    int mute = 0;
    for (const auto& w : words) if ((!w.first.compare(0, 3, "vv_") || !w.first.compare(0, 3, "pn_") || !w.first.compare(0, 3, "tt_")) && !said.count(w.first)) { ++mute; printf("never said: %s\n", w.first.c_str()); }
    OK(mute == 0, "%d lines nobody ever hears", mute);
    printf("%zu lines, %zu sounds, %zu models, %d pictures of films, %d texts\n", said.size(), heard.size(), models().size(), uploads, texts);
    printf(bad ? "RESULT: %d FAILED\n" : "ALL PASS\n", bad);
    fflush(stdout);
    std::_Exit(bad ? 1 : 0);                        // at once: a painter may still be at it, and must not lose his tables under his hands
}
