// The Grand Hotel and the Sovereign without a game: everything one can do there, begun alone and hundreds of times with somebody's
// elbow on the keys. Nothing holds her, every eye stays inside its room, every line is there in both languages, every sound has a name
// in the bank, and the film runs from its leader to THE END. Built together with src\city_rooms_grand.cpp and src\city_rooms_sovereign.cpp.
#include "../src/city_rooms_play.h"
#include "../src/machine_paint.h"

#include <cmath>
#include <filesystem>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>

using namespace trmod;
using namespace trmod::city::play;
static int bad = 0;
#define OK(x, ...) do { if (!(x)) { if (++bad < 40) { printf("FAILED line %d: %s  ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); } } } while (0)

// ------------------------------------------------------------------------------------------ what the game is for the two houses
static std::vector<std::pair<std::string, Maker>>& makers() { static std::vector<std::pair<std::string, Maker>> m; return m; }
static std::map<std::string, Dress>& dresses() { static std::map<std::string, Dress> m; return m; }
static std::map<std::string, Mark> marks;           // as the places have them, roughly: the room's own metres
static std::set<std::string> drawn_models;
static uint64_t stamp_ = 0;
static int uploads = 0, shapes = 0, texts = 0;
static void put(const char* n, float x, float y, float z, float yaw = 0) { Mark m; m.p[0] = x; m.p[1] = y; m.p[2] = z; m.yaw = yaw * 3.14159265f / 180; m.there = true; marks[n] = m; }

namespace trmod { namespace city { namespace play {
Registered::Registered(const char* prefix, Maker m) { makers().push_back({prefix, m}); }
Dressed::Dressed(const char* room, Dress f) { dresses()[room] = f; }
Mark mark_of(const std::string&, const std::string& n) { const auto i = marks.find(n); return i == marks.end() ? Mark() : i->second; }
Mark Play::mark(const std::string& n) const { return mark_of(name, n); }
int model(const std::string& n) { drawn_models.insert(n); return 1; }
// as in the game: picture() knows what lies in the file, never a canvas
std::set<std::string> canvases;
int canvas(const std::string& name, int w, int h, const std::vector<uint32_t>& px, uint64_t stamp) {
    canvases.insert(name);
    OK(px.size() == size_t(w) * size_t(h), "%zu dots for %d x %d", px.size(), w, h);
    if (stamp != stamp_) { stamp_ = stamp; ++uploads; }
    return 7;
}
int picture(const std::string& name) { return canvases.count(name) ? -1 : 7; }
} }
namespace paint {                                   // a canvas that only counts
Canvas::Canvas(int w_, int h_, uint32_t) : w(w_), h(h_) {}
Canvas::~Canvas() {}
void Canvas::box(float, float, float, float, uint32_t, float) { ++shapes; }
void Canvas::frame(float, float, float, float, uint32_t, float, float) { ++shapes; }
void Canvas::line(float, float, float, float, uint32_t, float) { ++shapes; }
void Canvas::lines(const std::vector<float>& xy, uint32_t, float) { OK(xy.size() >= 4 && xy.size() % 2 == 0, "lines of %zu", xy.size()); ++shapes; }
void Canvas::shape(const std::vector<float>& xy, uint32_t) { OK(xy.size() >= 6 && xy.size() % 2 == 0, "a shape of %zu", xy.size()); ++shapes; }
void Canvas::ring(float, float, float, uint32_t, float, float, float) { ++shapes; }
void Canvas::disc(float, float, float, float, uint32_t) { ++shapes; }
void Canvas::oval(float, float, float, float, uint32_t, float) { ++shapes; }
void Canvas::zoom(float) {}
float Canvas::text(const std::wstring& s, const wchar_t*, float, uint32_t, float, float, float, Align, bool, bool, bool, float) { OK(!s.empty(), "an empty card"); ++texts; return 0; }
float Canvas::width(const std::wstring&, const wchar_t*, float, bool, bool) { return 0; }
void Canvas::speckle(uint32_t, float) {}
void Canvas::turn(float, float, float) {}
void Canvas::picture(void*, float, float) {}
const std::vector<uint32_t>& Canvas::rgba() { out_.assign(size_t(w) * size_t(h), 0xFF808080u); return out_; }
}
}

// ------------------------------------------------------------------------------------------ words, sounds, uses, as the sources have them
static std::map<std::string, int> words;            // key: how many languages it is there in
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
        const std::string key = l.substr(0, a), en = l.substr(a + 1, b - a - 1), ko = l.substr(b + 1);
        OK(!words.count(key), "twice: %s", key.c_str());
        words[key] = int(!en.empty()) + int(!ko.empty());
        bool hangul = false;
        for (unsigned char c : ko) hangul = hangul || (c >= 0xEA && c <= 0xED);
        OK(hangul, "no Korean: %s", key.c_str());
        for (unsigned char c : en) OK(c < 0xEA || c > 0xED, "Korean in the English of %s", key.c_str());
        // a key is {use} and not a letter, in both languages or in none; and the Korean narrator never says "you" to her
        OK((en.find("{use}") == std::string::npos) == (ko.find("{use}") == std::string::npos), "{use} in one language only: %s", key.c_str());
        for (const std::string& s : {en, ko}) for (size_t i = s.find('E'); i != std::string::npos; i = s.find('E', i + 1)) {
            const auto word = [&](size_t k) { return k < s.size() && ((s[k] >= 'a' && s[k] <= 'z') || (s[k] >= 'A' && s[k] <= 'Z') || s[k] == '\'' || s[k] == '&'); };
            OK(word(i + 1) || (i && word(i - 1)), "a key by its letter: %s", key.c_str());
        }
        if (name[0] != 't') OK(ko.find("\xEB\x8B\xB9\xEC\x8B\xA0") == std::string::npos, "the narrator says you: %s", key.c_str());
    }
}
static std::vector<std::string> uses_of(const char* file) {
    const std::string t = whole(std::string("laras_home/city/") + file);
    OK(!t.empty(), "no %s", file);
    std::vector<std::string> out;
    for (size_t i = t.find("k.use('"); i != std::string::npos; i = t.find("k.use('", i + 1)) out.push_back(t.substr(i + 7, t.find('\'', i + 7) - i - 7));
    return out;
}

// ------------------------------------------------------------------------------------------ a room, a visitor
struct Room { const char* name; float w, d, h; std::vector<std::string> uses; };
static uint32_t dice = 97;
static float unit() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
static std::set<std::string> said, heard;
static float longest = 0;

static bool inside(const Room& r, const float* p, float over) { return std::fabs(p[0]) < r.w / 2 + over && p[1] > -.2f && p[1] < r.h + over && p[2] < 1.f + over && p[2] > -.35f - r.d - over; }
static void hear(Play& p) {
    for (const auto& s : p.said) {
        said.insert(s.first);
        const auto w = words.find(s.first);
        OK(w != words.end() && w->second == 2, "said but not written: %s", s.first.c_str());
    }
    for (const auto& s : p.sounds) {
        if (!heard.insert(s.name).second) continue;
        OK(sounds_text.find(std::string("'") + s.name + "'") != std::string::npos, "no such sound: %s", s.name);
    }
    p.said.clear(); p.sounds.clear();
}
// One turn at one thing, with every other thing of the room standing by. keys: whether anybody touches any. Returns seconds until it let go.
static float turn(const Room& r, std::vector<std::unique_ptr<Thing>>& all, size_t at, float hour, int day, bool keys, float patience) {
    Play p;
    p.name = r.name; p.at = 3; p.hour = hour; p.day = day; p.rain = unit(); p.dice = dice;
    p.lara[0] = 0; p.lara[1] = 0; p.lara[2] = -r.d * .5f;
    Thing& t = *all[at];
    t.begin(p);
    hear(p);
    const float dt = 1.f / 30;
    float s = 0;
    for (bool on = true; on && s < patience; s += dt) {
        const bool pressed = keys && unit() < .06f, step = keys && s > .3f && unit() < .02f;
        const uint32_t fresh = step ? 1u << int(unit() * 3.99f) : 0u;
        on = t.step(p, pressed, fresh, fresh, dt);
        if (t.seated() && (fresh & 15u)) on = false;                                    // as Play does it: walking keys end it
        for (size_t i = 0; i < all.size(); ++i) if (i != at || !on) all[i]->idle(p, dt);
        std::vector<roomgl::Extra> e;
        std::vector<roomgl::Screen> scr;
        for (auto& o : all) o->show(p, e, scr);
        for (const auto& q : scr) for (int k = 0; k < 3; ++k) OK(std::fabs(q.o[k]) < 32.7f && std::fabs(q.o[k] + q.u[k] + q.v[k]) < 32.7f, "a picture %.1f m from the middle of %s: corners end at 32.7", q.o[k], r.name);
        OK(e.size() <= 60 && scr.size() <= 2, "%zu extras, %zu screens in %s", e.size(), scr.size(), r.name);
        for (const auto& q : e) { OK(std::isfinite(q.p[0] + q.p[1] + q.p[2] + q.q[3]) && inside(r, q.p, .1f), "an extra at %.2f %.2f %.2f in %s", q.p[0], q.p[1], q.p[2], r.name);
                                  const float n = q.q[0] * q.q[0] + q.q[1] * q.q[1] + q.q[2] * q.q[2] + q.q[3] * q.q[3]; OK(std::fabs(n - 1) < .01f, "a turn of length %.3f", n); }
        float from[3] = {}, look[3] = {};
        if (on && t.view(from, look)) OK(std::hypot(from[0] - look[0], from[2] - look[2]) > .1f, "%s is seen from straight above or below: which way is up then?", r.uses[at].c_str());
        if (on && t.view(from, look)) OK(inside(r, from, 0) && std::isfinite(look[0] + look[1] + look[2]) && std::fabs(from[0] - look[0]) + std::fabs(from[1] - look[1]) + std::fabs(from[2] - look[2]) > .05f,
            "%s sees from %.2f %.2f %.2f to %.2f %.2f %.2f", r.uses[at].c_str(), from[0], from[1], from[2], look[0], look[1], look[2]);
        hear(p);
        p.hour += dt / 60;
    }
    return s;
}

int main() {
    read("grand"); read("sovereign"); read("t");
    for (const auto& f : std::filesystem::directory_iterator("laras_home/city"))             // every bank there is: a new one needs no word here
        if (const std::string n = f.path().filename().string(); !n.compare(0, 11, "sound_rooms") && f.path().extension() == ".py") sounds_text += whole(f.path().string());
    // the marks of places_grand.py and places_sovereign.py
    put("gr_bell", -7.47f, 1.10f, -8.18f, 90); put("gr_book", -7.7f, 1.13f, -8.92f, 90); put("gr_founder", -10.29f, 2.42f, -3.35f, 90); put("gr_events", -2.15f, 1.13f, -12.87f, -12);
    put("gr_arrow", -3.35f, 2.59f, -13.37f); put("gr_clock", 2.98f, 1.91f, -13.08f); put("gr_pend", 2.98f, 1.46f, -13.1f); put("gr_mine", 6.25f, .743f, -4.75f);
    put("sv_ticket", .05f, 1.126f, -6.15f); put("sv_bag", -7.15f, 1.04f, -9.6f); put("sv_poster", -5.4f, 2.15f, -2.4f, 90); put("sv_times", 2.36f, 2.2f, -10.98f); put("sv_clock", 0, 4.02f, -10.98f);
    put("sv_box", 0, 3.62f, -11.25f, 180); put("sv_screen", 0, 1.45f, -35.18f); put("sv_mine", .29f, 0, -21.56f, 180);
    Room rooms[2] = {{"grand_hotel", 20.8f, 15.4f, 6.3f, {}}, {"sovereign", 20.8f, 35.25f, 10.f, {}}};
    int tries = 0, held = 0;
    for (int n = 0; n < 2; ++n) {
        Room& r = rooms[n];
        for (const std::string& u : uses_of(n ? "places_sovereign.py" : "places_grand.py")) {
            if (u == "door" || u == "piano") continue;                                  // the piano is city_rooms_t.cpp's
            r.uses.push_back(u);
            OK(words.count("do_" + u), "no prompt for %s", u.c_str());
        }
        OK(words.count(r.name) && r.uses.size() >= 7, "%s has %zu uses", r.name, r.uses.size());
        const auto all_of = [&] {
            std::vector<std::unique_ptr<Thing>> all;
            for (const std::string& u : r.uses) {
                const float at[3] = {0, 1, -r.d * .5f};
                std::unique_ptr<Thing> t;
                for (const auto& m : makers()) if (!t && !u.compare(0, m.first.size(), m.first)) t = m.second(u, at);
                OK(t != nullptr, "nothing to do at %s", u.c_str());
                if (!t) return std::vector<std::unique_ptr<Thing>>();
                all.push_back(std::move(t));
            }
            return all;
        };
        auto all = all_of();
        if (all.empty()) continue;
        for (int k = 0; k < 800; ++k) {                                                 // with an elbow: a walking key comes within some seconds
            if (k % 40 == 0) all = all_of();                                            // she has been out and is in again
            const size_t at = size_t(k) % all.size();
            const float s = turn(r, all, at, 24 * unit(), int(unit() * 365), true, 120);
            longest = (std::max)(longest, s);
            ++tries; held += s >= 119;
        }
        for (size_t at = 0; at < all.size(); ++at) turn(r, all, at, 18.f, 40, false, 20);       // and with nobody at the keys: she looks as long as she likes
        const auto dress = dresses().find(r.name);
        OK(dress != dresses().end(), "%s shows nothing by itself", r.name);
        for (int k = 0; k < 2000 && dress != dresses().end(); ++k) {
            std::vector<roomgl::Extra> e;
            dress->second(3, std::fmod(k * .37f, 24.f), k % 365, k * .11f, e);
            OK(e.size() >= 2 && e.size() <= 60, "%zu things by itself", e.size());
            for (const auto& q : e) OK(std::isfinite(q.p[1] + q.q[0] + q.q[3]), "by itself, nowhere");
        }
    }
    OK(held == 0, "%d of %d held her", held, tries);
    // somebody with time: orders, sits down, and finishes what there is
    const auto patient = [&](const Room& r, const char* order, const char* seat, const char* last) {
        std::vector<std::unique_ptr<Thing>> two;
        const float at[3] = {0, 1, -5};
        for (const char* u : {order, seat}) for (const auto& m : makers()) if (!std::string(u).compare(0, m.first.size(), m.first)) { two.push_back(m.second(u, at)); break; }
        Play p;
        p.name = r.name; p.hour = 15; p.lara[2] = -r.d * .5f;
        two[0]->begin(p);
        for (int i = 0; i < 300; ++i) for (auto& t : two) t->idle(p, 1.f / 30);
        two[1]->begin(p);
        std::set<std::string> end;
        for (int i = 0; i < 30 * 90; ++i) {
            two[1]->step(p, i % 20 == 0, 0, 0, 1.f / 30);
            two[0]->idle(p, 1.f / 30);
            for (const auto& q : p.said) end.insert(q.first);
            hear(p);
        }
        OK(end.count(last), "%s never comes to its end", order);
    };
    patient(rooms[0], "h_gr_tea", "gr_sit", "gr_done");
    patient(rooms[1], "h_sv_pop", "sv_sit", "sv_corn_end");
    // the film once through, from the seat, then the slides between the shows
    {
        std::vector<std::unique_ptr<Thing>> one;
        const float at[3] = {0, 1, -21};
        for (const auto& m : makers()) if (one.empty() && m.first == "sv_") one.push_back(m.second("sv_sit", at));
        // The town's clock runs up to sixty times as fast as hers (year.cpp), or stands: her film takes its 96 seconds all the same.
        for (const float fast : {20.f, 60.f, 1.f, 0.f}) {
            uploads = shapes = texts = 0;
            Play p;
            p.name = "sovereign"; p.hour = 14.25f; p.lara[2] = -21;
            one[0]->idle(p, 0);
            one[0]->begin(p);
            std::set<std::string> cards;
            for (float s = 0; s < 96; s += 1.f / 30) {
                p.hour = 14.25f + s * fast / 3600;
                if (p.hour > 15.9f) p.hour = 15.9f;
                one[0]->step(p, false, 0, 0, 1.f / 30);
                std::vector<roomgl::Extra> e; std::vector<roomgl::Screen> scr;
                one[0]->show(p, e, scr);
                OK(scr.size() == 1 && scr[0].picture == 7, "no picture at %.1f s, the clock %.0f times as fast", s, fast);
                for (const auto& q : p.said) cards.insert(q.first);
                hear(p);
            }
            OK(uploads > 1000 && uploads < 1200, "%d pictures in 96 s, the clock %.0f times as fast", uploads, fast);
            for (const char* c : {"sv_card_1", "sv_card_2", "sv_card_3", "sv_card_4"}) OK(cards.count(c), "the film never says %s, the clock %.0f times as fast", c, fast);
            OK(shapes > uploads * 8 && texts > 100, "%d shapes, %d cards", shapes, texts);
            p.hour = 12; one[0]->idle(p, 0);
        }
        const int was = uploads;
        for (float s = 0; s < 96; s += 1) {
            Play p; p.name = "sovereign"; p.lara[2] = -21; p.hour = 12 + s * 20 / 3600;
            one[0]->idle(p, 1);
            std::vector<roomgl::Extra> e; std::vector<roomgl::Screen> scr; one[0]->show(p, e, scr); OK(scr.size() == 1, "no slide");
        }
        OK(uploads - was >= 7 && uploads - was <= 10, "%d slides in 96 s", uploads - was);
    }
    int mute = 0;
    for (const auto& w : words) if ((!w.first.compare(0, 3, "gr_") || !w.first.compare(0, 3, "sv_")) && !said.count(w.first)) { ++mute; printf("never said: %s\n", w.first.c_str()); }
    OK(mute == 0, "%d lines nobody ever hears", mute);
    printf("%d turns, the longest %.0f s, none held her: %s; %zu lines, %zu sounds, %zu models, %d pictures of the film\n", tries, longest, held ? "NO" : "yes", said.size(), heard.size(), drawn_models.size(), uploads);
    printf(bad ? "RESULT: %d FAILED\n" : "ALL PASS\n", bad);
    return bad ? 1 : 0;
}
