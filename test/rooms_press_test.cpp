// The Kingsmere Courier and Radio 97.1 without a game: every thing begun alone and hundreds of times with somebody's elbow on the
// keys. None holds her, every eye stays inside its room, every line is there in both languages and is said some time, every sound has
// a name in the bank; the file about her names nothing she has not done; a record of hers runs from the line before it to the line
// after it. Built together with src\city_rooms_press.cpp and the town's own paper and programme (city_press.cpp and what it needs).
#include "../src/almanac.h"
#include "../src/city_fame.h"
#include "../src/city_press.h"
#include "../src/city_rooms_play.h"
#include "../src/citytape.h"
#include "../src/exchange.h"
#include "../src/machine_paint.h"
#include "../src/year.h"

#include <atomic>
#include <filesystem>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

using namespace trmod;
using namespace trmod::city::play;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad < 40) { printf("FAILED line %d: %s  ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

// ------------------------------------------------------------------------------------------ what the game is for the two houses
static std::vector<std::pair<std::string, Maker>>& makers() { static std::vector<std::pair<std::string, Maker>> m; return m; }
static std::map<std::string, Mark> marks;
static std::set<std::string> drawn_models;
static bool korean = false;
static std::mutex gate;                             // the painters work beside the game
static std::set<std::wstring> written;
static int canvases = 0;
static std::atomic<bool> slow{false};               // painters who take their time
namespace trmod { namespace city { namespace play { int press_painters(); } } }
// No verdict hangs on how fast the PC is: whatever has been asked for is there before the next step, however long that takes.
static bool patient = true;
static void settle() {
    const auto since = std::chrono::steady_clock::now();
    while (press_painters() > 0) {
        if (std::chrono::steady_clock::now() - since > std::chrono::minutes(3)) { OK(false, "%d painters are not done after three minutes", press_painters()); return; }
        std::this_thread::yield();
    }
}

namespace trmod {
uint8_t* g_base = nullptr;
void log(const char*, ...) {}
int cfg_int(const wchar_t*, const wchar_t*, int d) { return d; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
bool cfg_testing() { return true; }
bool quest_in_korean() { return korean; }
namespace press { std::vector<uint32_t> sheet(int, int, bool, int& w, int& h) { w = 98; h = 130; return std::vector<uint32_t>(size_t(w) * size_t(h), 0xFFFFFFFFu); } }
namespace city { namespace play {
Registered::Registered(const char* prefix, Maker m) { makers().push_back({prefix, m}); }
Dressed::Dressed(const char*, Dress) {}
Mark mark_of(const std::string&, const std::string& n) { const auto i = marks.find(n); return i == marks.end() ? Mark() : i->second; }
Mark Play::mark(const std::string& n) const { return mark_of(name, n); }
std::map<std::string, int> numbers;
int model(const std::string& n) { drawn_models.insert(n); return numbers.emplace(n, int(numbers.size())).first->second; }
// as in the game: picture() knows what lies in the file, never a canvas
std::set<std::string> painted;
int canvas(const std::string& n, int w, int h, const std::vector<uint32_t>& px, uint64_t) { painted.insert(n); OK(px.size() == size_t(w) * size_t(h), "%zu dots for %s, %d x %d", px.size(), n.c_str(), w, h); ++canvases; return 7; }
int picture(const std::string& n) { return painted.count(n) ? -1 : 7; }
} }
namespace paint {                                   // a canvas that only reads what is written on it
Canvas::Canvas(int w_, int h_, uint32_t) : w(w_), h(h_) { if (slow) std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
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
float Canvas::text(const std::wstring& s, const wchar_t*, float px, uint32_t, float, float, float, Align, bool, bool, bool, float) { const std::lock_guard<std::mutex> l(gate); written.insert(s); return px; }
float Canvas::width(const std::wstring& s, const wchar_t*, float px, bool, bool) { return float(s.size()) * px * .5f; }
void Canvas::speckle(uint32_t, float) {}
void Canvas::turn(float, float, float) {}
void Canvas::picture(void*, float, float) {}
const std::vector<uint32_t>& Canvas::rgba() { out_.assign(size_t(w) * size_t(h), 0xFF808080u); return out_; }
}
}

// ------------------------------------------------------------------------------------------ words, sounds, uses, as the sources have them
static std::map<std::string, int> words;            // key: in how many languages
static std::string sounds_text;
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
        const std::string key = l.substr(0, a), en = l.substr(a + 1, b - a - 1), kr = l.substr(b + 1);
        OK(!words.count(key), "twice: %s", key.c_str());
        bool hangul = false;
        for (unsigned char c : kr) hangul = hangul || (c >= 0xEA && c <= 0xED);
        words[key] = int(!en.empty()) + int(hangul || kr.find("{t}") != std::string::npos);
        for (unsigned char c : en) OK(c < 0xEA || c > 0xED, "Korean in the English of %s", key.c_str());
        for (const char* k : {"LEFT", "RIGHT", "BACK", " E ", "|E ", "E\xEB\xA5\xBC", "E\xEB\xA1\x9C", "\xEB\x8B\xB9\xEC\x8B\xA0"}) OK(l.find(k) == std::string::npos, "a key by its name, or the narrator speaks to her: %s", key.c_str());
    }
}
static std::vector<std::string> uses_of(const char* file) {
    const std::string t = whole(std::string("laras_home/city/") + file);
    OK(!t.empty(), "no %s", file);
    std::vector<std::string> out;
    for (size_t i = t.find("k.use('"); i != std::string::npos; i = t.find("k.use('", i + 1)) out.push_back(t.substr(i + 7, t.find('\'', i + 7) - i - 7));
    return out;
}

// ------------------------------------------------------------------------------------------ the two houses, a visitor
struct Room { const char* name; float w, d, h; std::vector<std::string> uses; };
struct At { const char* name; float x, y, z; int yaw; };
static const At kCourier[] = {                      // the marks of places_press.py
    {"np_clock0", 3.30f, 2.86f, -4.86f, -0}, {"paper_top", -3.55f, 0.89f, -1.10f, -0}, {"press_desk", 4.28f, 4.97f, -1.94f, 180}, {"np_tube", 2.84f, 5.93f, -3.82f, -0},
    {"np_phone0", -5.07f, 4.91f, -5.78f, 14}, {"np_phone1", 5.22f, 4.91f, -5.80f, -14}, {"press_ticker", 1.92f, 4.97f, -7.35f, 90}, {"np_oldpage", 5.29f, 5.11f, -8.35f, -90},
    {"press_board", -1.50f, 5.80f, -11.72f, -0}, {"np_page0", 0.24f, 5.79f, -11.73f, -0}, {"np_page1", 1.04f, 5.79f, -11.73f, -0}, {"np_page2", 1.84f, 5.79f, -11.73f, -0},
    {"np_clock1", -1.00f, 7.07f, -11.71f, -0}, {"np_clock2", 0.00f, 7.07f, -11.71f, -0}, {"np_clock3", 1.00f, 7.07f, -11.71f, -0}, {"press_pile", 1.90f, 4.91f, -11.33f, -0},
    {"np_bath", -4.78f, 5.09f, -11.43f, -0},
};
static const At kRadio[] = {                        // and of places_press_radio.py
    {"air_lamp", -0.44f, 2.33f, -3.96f, -90}, {"air_clock", -0.16f, 1.98f, -2.38f, 90}, {"ra_vu0", 2.34f, 0.92f, -2.23f, 90}, {"ra_vu1", 2.34f, 0.92f, -2.53f, 90},
    {"ra_fa", 2.79f, 0.81f, -2.13f, -90}, {"ra_fb", 2.48f, 0.86f, -2.13f, -90}, {"ra_disc0", 2.55f, 0.84f, -1.79f, -90}, {"ra_arm0", 2.42f, 0.84f, -1.57f, -90},
    {"ra_disc1", 2.55f, 0.84f, -3.31f, -90}, {"ra_arm1", 2.42f, 0.84f, -3.10f, -90}, {"air_mike", 1.10f, 1.18f, -2.44f, -90}, {"ra_rack", 1.60f, 0.76f, -1.80f, -90},
    {"ra_guest", 0.74f, 0.00f, -2.50f, 90}, {"ra_eye", 1.78f, 0.79f, -2.50f, 90}, {"air_sheet", 1.83f, 0.76f, -4.98f, 180}, {"air_window", 1.94f, 1.62f, -4.46f, 180},
    {"ra_spool00", 3.70f, 0.84f, -5.71f, -90}, {"ra_spool01", 3.70f, 0.84f, -5.42f, -90}, {"ra_spool10", 3.70f, 0.84f, -6.42f, -90}, {"ra_spool11", 3.70f, 0.84f, -6.13f, -90},
    {"ra_clock", -3.93f, 2.62f, -3.62f, 90}, {"ra_kettle", -3.72f, 0.90f, -5.60f, -70},
};
static const At kUses[] = {                         // where one stands to do it: k.use of both
    {"h_np_hours", -3.60f, 1.10f, -3.56f, 0}, {"paper", -3.55f, 0.95f, -1.15f, 0}, {"np_editor", 4.43f, 5.12f, -2.70f, 0}, {"np_phone0", -5.07f, 5.12f, -5.50f, 0},
    {"np_phone1", 5.12f, 5.12f, -5.50f, 0}, {"np_ticker", 2.20f, 5.22f, -7.35f, 0}, {"np_old", 4.86f, 5.17f, -8.35f, 0}, {"np_pages", 1.04f, 5.67f, -11.30f, 0},
    {"np_board", -1.50f, 5.67f, -11.30f, 0}, {"np_proofs", -4.95f, 5.77f, -1.80f, 0}, {"np_morgue", 4.04f, 5.12f, -10.42f, 0}, {"np_bath", -4.66f, 5.22f, -11.05f, 0},
    {"ra_names", -0.69f, 1.55f, -3.14f, 0}, {"ra_mike", 0.84f, 0.95f, -2.50f, 0}, {"ra_sheet", 1.83f, 0.95f, -5.33f, 0}, {"h_ra_ask", -2.90f, 1.10f, -3.47f, 0},
    {"ra_shelf", -0.40f, 1.40f, -8.60f, 0}, {"ra_kettle", -3.30f, 1.05f, -5.70f, 0},
};
static const At& use_at(const std::string& u) { for (const At& a : kUses) if (u == a.name) return a; OK(false, "where is %s", u.c_str()); return kUses[0]; }
static uint32_t dice = 97;
static float unit() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
static std::set<std::string> said, heard, now_said;
static exchange::Exchange x;
static void air(float dt) { x.now.second += dt; x.s.air += dt; press::tick(x, dt); }

static bool inside(const Room& r, const float* p, float over) { return std::fabs(p[0]) < r.w / 2 + over && p[1] > -.2f && p[1] < r.h + over && p[2] < 1.f + over && p[2] > -.45f - r.d - over; }
static void hear(Play& p) {
    for (const auto& s : p.said) {
        said.insert(s.first); now_said.insert(s.first);
        const auto w = words.find(s.first);
        OK(w != words.end() && w->second == 2, "said but not written: %s", s.first.c_str());
    }
    for (const auto& s : p.sounds) if (heard.insert(s.name).second) OK(sounds_text.find(std::string("'") + s.name + "'") != std::string::npos, "no such sound: %s", s.name);
    p.said.clear(); p.sounds.clear();
}
struct Visit {
    const Room& r;
    std::vector<std::unique_ptr<Thing>> all;
    Play p;
    bool on = false;
    size_t at = 0;
    std::vector<roomgl::Extra> shown;                 // what the last step showed, and where she looked
    float sees[3] = {};
    explicit Visit(const Room& r_) : r(r_) {
        for (const std::string& u : r.uses) {
            const At& a = use_at(u);
            const float there[3] = {a.x, a.y, a.z};
            std::unique_ptr<Thing> t;
            for (const auto& m : makers()) if (!t && !u.compare(0, m.first.size(), m.first)) t = m.second(u, there);
            OK(t != nullptr, "nothing to do at %s", u.c_str());
            if (t) all.push_back(std::move(t));
        }
        p.name = r.name; p.at = 3; p.hour = year::hour(); p.day = year::today(); p.dice = dice;
    }
    size_t index(const char* u) const { for (size_t i = 0; i < r.uses.size(); ++i) if (r.uses[i] == u) return i; OK(false, "no %s", u); return 0; }
    void begin(size_t i) {
        at = i; on = true;
        const At& a = use_at(r.uses[i]);
        p.lara[0] = a.x; p.lara[1] = a.y > 4 ? 4.17f : 0; p.lara[2] = a.z;
        all[i]->begin(p);
        if (patient) settle();
        hear(p);
    }
    void step(bool pressed, uint32_t fresh, float dt) {
        air(dt);
        p.hints.clear();
        if (on) { on = all[at]->step(p, pressed, fresh, fresh, dt); if (all[at]->seated() && (fresh & 15u)) on = false; }        // as Play does it: walking keys end it
        for (size_t i = 0; i < all.size(); ++i) if (i != at || !on) all[i]->idle(p, dt);
        std::vector<roomgl::Extra> e;
        std::vector<roomgl::Screen> scr;
        for (auto& o : all) o->show(p, e, scr);
        OK(e.size() <= 60 && scr.size() <= 12, "%zu extras, %zu screens in %s", e.size(), scr.size(), r.name);
        for (const auto& q : e) {
            const float n = q.q[0] * q.q[0] + q.q[1] * q.q[1] + q.q[2] * q.q[2] + q.q[3] * q.q[3];
            OK(std::isfinite(q.p[0] + q.p[1] + q.p[2]) && inside(r, q.p, .3f) && std::fabs(n - 1) < .01f, "an extra at %.2f %.2f %.2f in %s, turned %.3f", q.p[0], q.p[1], q.p[2], r.name, n);
        }
        for (const auto& q : scr) OK(std::isfinite(q.o[0] + q.u[0] + q.v[1]) && inside(r, q.o, .3f), "a sheet at %.2f %.2f %.2f in %s", q.o[0], q.o[1], q.o[2], r.name);
        float from[3] = {}, look[3] = {};
        if (on && all[at]->view(from, look)) OK(inside(r, from, 0) && std::isfinite(look[0] + look[1] + look[2]) && std::fabs(from[0] - look[0]) + std::fabs(from[1] - look[1]) + std::fabs(from[2] - look[2]) > .05f,
            "%s sees from %.2f %.2f %.2f to %.2f %.2f %.2f", r.uses[at].c_str(), from[0], from[1], from[2], look[0], look[1], look[2]);
        shown = e; memcpy(sees, look, sizeof sees);
        std::vector<uint32_t> px; int w = 0, h = 0; uint64_t of = 0;
        if (on && all[at]->page(px, w, h, of)) {
            OK(w > 0 && h > 0 && px.size() == size_t(w) * size_t(h), "%s holds up %zu dots for %d x %d", r.uses[at].c_str(), px.size(), w, h);
            OK(!p.hints.empty(), "%s holds up a sheet and does not say what the keys do", r.uses[at].c_str());
        }
        for (const auto& q : p.hints) {
            const auto i = words.find(q.second);
            OK(i != words.end() && i->second == 2, "a key without words: %s", q.second.c_str());
            OK(q.first == L"E" || q.first == L"\u2190 \u2192" || q.first == L"{down}", "a key the strip does not know, for %s", q.second.c_str());
            said.insert(q.second);
        }
        hear(p);
        p.hour = std::fmod(p.hour + dt / 60, 24.f);
        if (patient) settle();
    }
    void wait(float s) { for (float t = 0; t < s; t += 1.f / 30) step(false, 0, 1.f / 30); }
};

static void clock_to(int count, float hour) {
    daylight::clock_ticks() = int(((count - 87) * 1440 + hour * 60 - 480) * 90);
    x.now.day = count; x.now.second = hour * 3600.; x.s.air += 200;
    press::tick(x, .1f);
}
// With an elbow on the keys, on days all over her year and with more and more done; then she wants to go.
static int tries = 0, held = 0, late = 0;
static float longest = 0;
static void elbows(Room* rooms, int turns) {
    static const uint32_t kDone[4] = {0, 0x7C1, 0x3FFFFF, 0x1F};
    std::unique_ptr<Visit> v;
    for (int k = 0; k < turns; ++k) {
        if (k % 24 == 0) {
            korean = (k / 24) % 2 != 0;
            clock_to(100 + int(unit() * 200), k % 72 ? 9 + 13 * unit() : 24 * unit());
            fame::rehearse(kDone[k / 24 % 4], 0);
            v = std::make_unique<Visit>(rooms[k / 24 / 2 % 2]);
        }
        v->begin(size_t(k) % v->all.size());
        const float hasty = k % 3 ? .006f : .04f;
        for (float s = 0, end = 4 + unit() * 40; v->on && s < end; s += 1.f / 30) {
            const float dt = unit() < .002f ? .4f : 1.f / 30;
            v->step(unit() < hasty, unit() < .04f ? 1u << (2 + int(unit() * 1.99f)) : 0u, dt);
        }
        float out = 0;                                                                  // BACK, again and again
        for (int i = 0; v->on && out < 20; ++i, out += 1.f / 30) v->step(false, i % 12 == 0 ? 2u : 0u, 1.f / 30);
        longest = (std::max)(longest, out);
        ++tries; held += v->on; late += out > 0;
        OK(!v->on, "%s holds her", v->r.uses[v->at].c_str());
        v->on = false;
    }
}
int main() {
    read("press"); read("keys");
    for (const auto& f : std::filesystem::directory_iterator("laras_home/city"))             // every bank there is: a new one needs no word here
        if (const std::string n = f.path().filename().string(); !n.compare(0, 11, "sound_rooms") && f.path().extension() == ".py") sounds_text += whole(f.path().string());
    const auto put = [](const At& a) { Mark m; m.p[0] = a.x; m.p[1] = a.y; m.p[2] = a.z; m.yaw = float(a.yaw) * 3.14159265f / 180; m.there = true; marks[a.name] = m; };
    for (const At& a : kCourier) put(a);
    for (const At& a : kRadio) put(a);
    tape::stock(x);
    fame::open(nullptr);
    Room rooms[2] = {{"courier_news", 11.f, 11.4f, 8.1f, {}}, {"radio_971", 8.f, 9.f, 4.9f, {}}};
    for (int n = 0; n < 2; ++n) {
        for (const std::string& u : uses_of(n ? "places_press_radio.py" : "places_press.py")) {
            if (u == "door" || u == "paper") continue;                                  // the pile of papers is city_rooms_b.cpp's
            rooms[n].uses.push_back(u);
            OK(words.count("do_" + u), "no prompt for %s", u.c_str());
        }
        OK(words.count(rooms[n].name) && rooms[n].uses.size() >= 6, "%s has %zu uses", rooms[n].name, rooms[n].uses.size());
    }
    elbows(rooms, 480);
    // ---- and with nobody at the keys: she looks as long as she likes
    for (int lang = 0; lang < 2; ++lang) for (Room& r : rooms) {
        korean = lang != 0;
        clock_to(150 + lang, 14.f);
        Visit v(r);
        static const std::set<std::string> kAtOnce = {"np_phone0", "np_phone1", "np_ticker", "np_proofs", "h_np_hours", "h_ra_ask", "ra_shelf", "ra_kettle"};      // a line, and she is free again
        for (size_t i = 0; i < v.all.size(); ++i) {                                     // nothing gives up as soon as it has begun; what is over at once has at least said something
            now_said.clear();
            v.begin(i);
            OK(!now_said.empty() || !kAtOnce.count(r.uses[i]), "%s does nothing at all", r.uses[i].c_str());
            v.wait(1);
            OK(v.on == !kAtOnce.count(r.uses[i]), "%s: one second later she is %s", r.uses[i].c_str(), v.on ? "still at it" : "not at it any more");
            v.wait(30); v.on = false;
        }
        for (size_t i = 0; i < v.all.size(); ++i) {                                     // BACK takes her out of everything
            v.begin(i); v.wait(1.5f);
            float out = 0;
            for (int s = 0; v.on && out < 20; ++s, out += 1.f / 30) v.step(false, s % 12 == 0 ? 2u : 0u, 1.f / 30);
            OK(!v.on, "%s holds her", r.uses[i].c_str());
            longest = (std::max)(longest, out); v.on = false; ++late;
        }
        for (size_t i = 0; i < v.all.size(); ++i) { v.begin(i); for (int s = 0; v.on && s < 900; ++s) v.step(s % 40 == 39, 0, 1.f / 30); v.on = false; }       // and with action only
    }
    // ---- a record of hers: the line, the record, the line, and then it is over
    {
        korean = false;
        clock_to(160, 11.f);
        Visit v(rooms[1]);
        while (press::chosen().record >= 0) air(1.f / 30);
        v.begin(v.index("ra_mike"));
        v.wait(2); v.step(false, 8, 1.f / 30); v.wait(1); v.step(true, 0, 1.f / 30);
        OK(press::chosen().record == 1 || press::chosen().record == -1, "record %d", press::chosen().record);
        now_said.clear();
        bool rang = false, right = false;
        const auto arm = [&](int d) {                                                   // how far that arm is turned: more over a disc than on its rest
            for (const auto& e : v.shown) if (e.model == numbers["ra_arm"] && (e.p[2] < -2.5f) == (d == 1)) return std::fabs(e.q[1]);
            return 0.f;
        };
        for (int i = 0; i < 30 * 150 && !now_said.count("ra_over"); ++i) {
            v.step(false, 0, 1.f / 30);
            const auto a = press::on_air(false);
            if (!a.music || a.tune != 1 || press::chosen().record != 1) continue;
            rang = true;
            if (a.into < 2 || a.into > 4) continue;                                     // the needle is down: she looks at the disc that turns, not at the other one
            const int turns = arm(0) > arm(1) ? 0 : 1, looks = std::fabs(v.sees[2] - marks["ra_disc0"].p[2]) < .1f ? 0 : std::fabs(v.sees[2] - marks["ra_disc1"].p[2]) < .1f ? 1 : -1;
            OK(arm(turns) > arm(1 - turns) + .05f && turns == looks, "the arm of deck %d is down, she looks at deck %d", turns, looks);
            right = true;
        }
        OK(right, "she never sees her record begin");
        OK(rang && now_said.count("ra_line") && now_said.count("ra_over"), "her record: heard %d, said %d, over %d", int(rang), int(now_said.count("ra_line")), int(now_said.count("ra_over")));
        OK(v.on, "she is still sitting there");
        for (int i = 0; i < 30 * 900 && !now_said.count("ra_other"); ++i) v.step(false, 0, 1.f / 30);        // an advertisement, a caller
        for (int q = 0; q < 2; ++q) { v.step(false, 2, 1.f / 30); v.wait(.2f); }
        OK(!v.on, "and can get up");
    }
    // ---- one line for the paper, and only one
    {
        clock_to(170, 18.f);
        Visit v(rooms[0]);
        const size_t ed = v.index("np_editor");
        OK(press::given() < 0, "a new day, a new line");
        v.begin(ed); v.wait(1); v.step(false, 8, 1.f / 30); v.wait(.6f); v.step(true, 0, 1.f / 30); v.wait(8);
        OK(press::given() >= 0 && !v.on, "the line is on its way: %d", press::given());
        const int was = press::given();
        now_said.clear();
        v.begin(ed); v.wait(3);
        OK(now_said.count("np_ed_have") && press::given() == was, "he takes one a day");
    }
    // ---- the file about her says what she has done and nothing else
    for (uint32_t done : {0u, 0x5u, 0x41u, 0x3FFFFFu}) {
        fame::rehearse(done, 0);
        Visit v(rooms[0]);
        { const std::lock_guard<std::mutex> l(gate); written.clear(); }
        v.begin(v.index("np_morgue"));
        for (int i = 0; i < 30; ++i) { v.wait(.5f); v.step(false, 8, 1.f / 30); }
        const std::lock_guard<std::mutex> l(gate);
        for (int c = 0; c < fame::Before; ++c) {
            const auto h = fame::print(c, fame::Headline, 0, false);
            if (!h.empty()) OK((written.count(h) != 0) == fame::finished(fame::Chapter(c)), "chapter %d of %x: finished %d, in the file %d", c, done, int(fame::finished(fame::Chapter(c))), int(written.count(h)));
        }
    }
    // ---- the one evening on which nobody knows what will be in the paper; and late, when he has eleven minutes
    for (const float h : {18.f, 22.f}) {
        clock_to(almanac::day_of(8, 30), h);
        Visit v(rooms[0]);
        for (const char* u : {"np_pages", "np_editor"}) { v.begin(v.index(u)); v.wait(3); v.step(false, 2, 1.f / 30); OK(!v.on, "%s holds her", u); }
    }
    // ---- the old typewriter to the end of its page, and a kettle that finds the microphone open
    {
        clock_to(180, 15.f);
        Visit v(rooms[0]), w(rooms[1]);
        for (int i = 0; i < 4; ++i) { v.begin(v.index("np_old")); v.wait(25); OK(!v.on, "the old typewriter does not come to an end"); v.on = false; }
        for (int i = 0; i < 80 && !said.count("ra_kettle_air"); ++i) { w.begin(w.index("ra_kettle")); w.wait(11); OK(!w.on, "the kettle holds her"); w.on = false; }
    }
    // ---- whoever rings the Courier
    {
        Visit v(rooms[0]);
        const auto all_nine = [] { for (int i = 1; i < 10; ++i) if (!said.count("np_call_" + std::to_string(i))) return false; return true; };
        for (int i = 0; i < 900 && !all_nine(); ++i) { v.wait(12); v.begin(v.index(i % 2 ? "np_phone1" : "np_phone0")); v.wait(5); OK(!v.on, "a telephone holds her"); v.on = false; }
    }
    // ---- all eleven records, one after the other, E at each; then two wishes at once
    {
        clock_to(200, 12.f);
        for (int rec = 10; rec >= 0; --rec) {
            Visit v(rooms[1]);
            v.begin(v.index("ra_mike")); v.wait(1.2f);
            for (int q = 0; q < rec; ++q) { v.step(false, 8, 1.f / 30); v.wait(.3f); }
            v.step(true, 0, 1.f / 30); v.wait(.5f);
        }
    }
    int mute = 0;                                   // but two guards: a wire without news, a wish before the programme has taken up the last
    for (const auto& w : words) if ((!w.first.compare(0, 3, "np_") || !w.first.compare(0, 3, "ra_")) && !said.count(w.first) && w.first != "np_wire_none" && w.first != "ra_wait") { ++mute; printf("never said: %s\n", w.first.c_str()); }
    OK(mute == 0, "%d lines nobody ever hears", mute);
    // ---- and once more with painters who come late, as in the game on a busy PC: sheets are not there yet, or for a thing she has left
    patient = false; slow = true;
    elbows(rooms, 96);
    settle();                                                                           // nobody paints any more when the program ends
    printf("%d turns, in %d of them she had to go by herself and was out within %.1f s, %d held her; %zu lines, %zu sounds, %zu models, %d sheets shown\n", tries, late, longest, held, said.size(), heard.size(), drawn_models.size(), canvases);
    printf(bad ? "RESULT: %d FAILED\n" : "ALL PASS\n", bad);
    return bad ? 1 : 0;
}
