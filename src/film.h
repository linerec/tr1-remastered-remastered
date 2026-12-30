// The films of the mod: a film is a text file (laras_home/films/*.film, docs/FILMS.md describes it). Here it is read, its conditions are
// put to the world, and what the picture shows at a moment is worked out: camera, actors' places, air, effects. Nothing of the game and
// nothing of the card: the DLL (film_play.cpp), the viewer (tools/filmview.cpp) and the tests share it.
// Metres of the set, x right, y up, z away; yaw in degrees, 0 along +z, 90 along +x.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace trmod { namespace films {

struct Cond { std::string what, arg; float lo = 0, hi = 0; bool no = false; };
using Conds = std::vector<Cond>;
using World = std::function<bool(const Cond&)>;                   // does it hold now ("no" is dealt with here)
using Marks = std::function<bool(const std::string& set, const std::string& name, float* xyzyaw)>;

inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
enum Ease { Both, In, Out, None };
inline float eased(float t, int how) {
    t = clamp01(t);
    return how == None ? t : how == In ? t * t : how == Out ? t * (2 - t) : t * t * (3 - 2 * t);
}

// Hour, weather and day. A number that is not given is the game's own of the moment ("air game"), or the rule here.
struct Air {
    enum { Hour, Cloud, Fog, Wind, From, Snow, Rain, Day, Sees, Values };
    float v[Values] = {12, .2f, 0, .2f, 225, 0, 0, 200, 0};
    unsigned given = 0;
    bool game = false;                      // the rest as the game has it
    float sun[2] = {}, haze[3] = {}, bright = 1, skylight = 1;                      // where another sun stands (from, high: degrees), its strength, and the colour of the distance
    bool own_sun = false, hazy = false;
    float sea = 0, waves = .35f, deep[3] = {.012f, .042f, .046f}, clear = 1;      // the height of the water in the set's own metres; how high it goes; its colour; how far one sees into it
    std::string sea_of;                     // the set that has it; none: nothing
    bool mirror_near = false;               // somebody stands in the water close to the lens (film_shaders.h, met_near)
    float lies = -1;                        // in the live level: how deep the fresh snow lies at most, metres; below 0: as deep as it has fallen
};
struct Grade { float exposure = 1, contrast = 1, saturation = 1, shadows[3] = {1, 1, 1}, lights[3] = {1, 1, 1}, vignette = 0; bool on = false; };
struct Cast { std::string id, kind, model, more, level, wears; int game = 1, object = 0; float scale = 1, roll = 0; float rough = -1; uint64_t without = 0, bare = 0; uint32_t seed = 1; Conds when; };      // level, object: where a game's model has its moves; wears: Lara, the file's name behind OUTFIT_
struct Mark { float f = 0, p[3] = {}, yaw = 0; bool high = false, exact = false; };   // high: the height is said; else the ground gives it
struct Path { std::string who, in; std::vector<Mark> at; int block = -1; };
struct Act { std::string who, clip, with; int at = 0, blend = 250; float from = 0, speed = 1; bool loop = false; int block = -1; };
struct Face { std::string who, face; float f = 0, much = 1; int block = -1; };
struct Look { std::string who, target; float p[3] = {}; bool point = false; int at = 0, block = -1; };
struct Hold { std::string who, hand, prop; int at = 0, block = -1; bool level = false; };       // level: it stays upright whatever the hand does (what holds tea)
struct Show { std::string who; bool on = true; int at = 0, block = -1; };
struct Shine { std::string who; float from = 1, to = 1, rise[2] = {-1, -1}; int block = -1; };         // what glows of a model of ours: so many times
struct Spin { std::string part; float rate = 0; int block = -1; };
struct Furrow { int at = 0, length = 0; float wide = 0; std::vector<float> p; int block = -1; };      // p: x and z, evenly in time
// A place that may hang on something: an actor, a part of him ("lara.mouth", "heli.door"), a mark, metres.
struct Spot { std::string on, part; float p[3] = {}; bool set = false; };
struct Rope { Spot a, b; float slack = 0, thick = .011f; std::string material; int at = 0, block = -1; };
struct Fx {
    std::string name; int at = 0, length = 0; Spot p, to;
    float size = 1, strength = 1, count = 0, spread = 0; uint32_t colour = 0; bool coloured = false; uint32_t seed = 1; std::map<std::string, float> more;
    int block = -1;
};
constexpr float kFlash = .066f;                                             // seconds the fire of a shot lasts: two pictures of thirty
struct Light { std::string name; Spot p, to; float reach = 8, rgb[3] = {1, .7f, .4f}, power = 1, last = -1, flicker = 0; int at = 0, length = 0, block = -1; bool things = false; };      // things: at home it lights the film's own models, too
// The last strip of light between two leaves: only what lies in an upright slit keeps its light, on everything in the picture.
struct Slit { bool on = false; int block = -1, from = 0, to = 0; float p[3] = {}, yaw = 0, wide[2] = {.4f, 0}, dark = .04f, power = 1.15f, rgb[3] = {1, 1, 1}; };
struct Sound { std::string name; int at = 0; float gain = 1; Spot p; bool music = false; int block = -1; };
struct Caption { int at = 0, length = 0; std::string en, ko; int block = -1; };
struct Line { std::string who, mood, en, ko, gesture; int block = -1, rest = 0; bool thought = false; };       // rest: ms of silence before it; thought: heard, and nobody's mouth moves
struct Stop { float f = 0, lens = 1, v[6] = {}; };                         // of a flight: at this part of the shot this lens, eye and look
struct Cam {
    float f = 0; std::string space = "world"; float lens = 1, last = -1; float a[6] = {}, b[6] = {}; bool moves = false; int ease = Both;
    float hand = 0, focus[3] = {0, 0, 0}, roll[2] = {}; int block = -1;     // focus: metres from, to; how shallow
    std::vector<Stop> way;                                                  // `fly`: one curve through all of these, for the rest of the shot
};
struct Shake { int at = 0, length = 600; float hard = .5f; int block = -1; };
struct Fade { bool in = true; int length = 600; float rgb[3] = {}; int block = -1; };
// Many of one model: soldiers far off. They stand in rows or anywhere in a rectangle and may all go one way.
struct Crowd { std::string id, model, clip; int count = 0, rows = 0; float box[4] = {}, yaw = 0, go[2] = {}, loose = .3f; uint32_t seed = 1; int block = -1; };
struct Flat { std::string who; float rgb[3] = {}, much = 1; int block = -1; };         // one colour instead of his own: a figure against the light
struct Glass { float a, b; int block; };
struct Shot {
    int number = 0, length = 0, lead = 0, line = 0;                         // line: of the file, for complaints
    std::string set; Air air; Grade grade; Slit slit; float pane[2] = {}; bool expose = false; float exposure[2] = {1, 1}; float key[4] = {};
    Conds when;
    std::vector<Glass> glass;
    std::vector<Conds> blocks;
    std::vector<Path> paths; std::vector<Act> acts; std::vector<Face> faces; std::vector<Look> looks; std::vector<Hold> holds; std::vector<Show> shows;
    std::vector<Furrow> furrows; std::vector<Spin> spins; std::vector<Rope> ropes; std::vector<Fx> fx; std::vector<Light> lights; std::vector<Sound> sounds; std::vector<Caption> captions;
    std::vector<Line> lines; std::vector<Cam> cams; std::vector<Shake> shakes; std::vector<Fade> fades; std::vector<Crowd> crowds; std::vector<Flat> flats; std::vector<Shine> shines;
    int dissolve = 0;                                                       // the last picture of the shot before lies over the first so many ms
    float sync[3] = {};                                                     // .80 3 .704: this part of the shot lies at that part of line 3
    // Worked out by resolve(): the length with its voices, when each line begins and how long it lasts.
    int total = 0; std::vector<int> begin, lasts;
};
struct Version { std::string id, en, ko; Conds force; };
struct Film {
    std::string name, en, ko, whenEn, whenKo, plays, instead, then;
    std::vector<std::string> flags;                                         // of the quests, set when it was watched or skipped
    Caption coda;                                                           // words over the first seconds of what follows
    bool skip_once = false;                                                 // any key ends it at once
    bool stays = false; Mark stay;                                          // `then stand X Z YAW`: a film in the live level leaves her there
    Grade grade;                                                            // the rule for all shots
    std::vector<Version> versions; std::vector<Cast> cast; std::vector<Shot> shots;
    std::vector<std::string> wrong;                                         // what could not be read, with its line
};

// ------------------------------------------------------------------------------------------------------------------ reading
namespace detail {
struct Words {
    std::string all; std::vector<std::string> w; std::vector<size_t> at; size_t i = 0;
    explicit Words(const std::string& s) : all(s) {
        for (size_t k = 0; k < s.size();) {
            while (k < s.size() && (s[k] == ' ' || s[k] == '\t')) ++k;
            if (k >= s.size()) break;
            const size_t a = k;
            while (k < s.size() && s[k] != ' ' && s[k] != '\t') ++k;
            w.push_back(s.substr(a, k - a)); at.push_back(a);
        }
    }
    bool more() const { return i < w.size(); }
    std::string next() { return i < w.size() ? w[i++] : std::string(); }
    const std::string& peek() const { static const std::string none; return i < w.size() ? w[i] : none; }
    bool take(const char* s) { if (more() && w[i] == s) { ++i; return true; } return false; }
    std::string rest() const { return i < at.size() ? all.substr(at[i]) : std::string(); }
    static bool number(const std::string& s, float& v) {
        if (s.empty()) return false;
        char* e = nullptr;
        const float q = float(strtod(s.c_str(), &e));
        if (!e || *e || !std::isfinite(q)) return false;
        v = q;
        return true;
    }
    bool number(float& v) { if (more() && number(w[i], v)) { ++i; return true; } return false; }
    float want(const std::string& what) { float v = 0; if (!number(v)) throw "a number is missing: " + what + (more() ? " (there stands \"" + peek() + "\")" : ""); return v; }
};
inline std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    return s.substr(a);
}
inline std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> o; size_t a = 0;
    for (size_t k = 0; k <= s.size(); ++k) if (k == s.size() || s[k] == by) { o.push_back(trim(s.substr(a, k - a))); a = k + 1; }
    return o;
}
inline bool colour(const std::string& s, float* rgb) {
    if (s.size() != 6) return false;
    char* e = nullptr; const unsigned long v = strtoul(s.c_str(), &e, 16);
    if (*e) return false;
    for (int k = 0; k < 3; ++k) rgb[k] = std::pow(float(v >> (16 - 8 * k) & 255) / 255.f, 2.2f);
    return true;
}
inline Conds conds(const std::string& s) {
    Conds o;
    for (const auto& one : split(s, '&')) {
        Words w(one); Cond c;
        c.what = w.next();
        if (c.what.empty()) throw std::string("an empty condition");
        if (c.what[0] == '!') { c.no = true; c.what.erase(0, 1); if (c.what.empty()) c.what = w.next(); }
        c.arg = w.next();
        const size_t d = c.arg.find("..");
        if (d != std::string::npos) { c.lo = float(atof(c.arg.c_str())); c.hi = float(atof(c.arg.c_str() + d + 2)); } else c.lo = c.hi = float(atof(c.arg.c_str()));
        if (c.what == "turn") {                                                // turn 2 of 5: whose turn it is, of so many
            float n = 0;
            if (!w.take("of") || !w.number(n) || n < 1 || c.lo < 1 || c.lo > n) throw std::string("turn 2 of 5");
            c.hi = n;
        }
        if (!w.rest().empty()) throw "an & is missing before: " + w.rest();        // (it used to be swallowed, and the condition never held)
        o.push_back(c);
    }
    return o;
}
}   // namespace detail

// `turn 2 of 5`: shown so many times before.
inline bool turn(const Cond& c, int before) { const int n = (std::max)(1, int(c.hi)); return ((before % n) + n) % n == int(c.lo) - 1; }
// A version somebody has chosen forces its conditions: what it names is so, others of the same word are not. Who chooses a version that says neither
// `first` nor `again` means the film as it is shown first: or it would have no shots for a player who has seen it.
inline World chosen(const World& free_, Conds force) {
    if (force.empty()) return free_;
    bool said = false;
    for (const auto& f : force) said = said || f.what == "first" || f.what == "again";
    if (!said) { Cond c; c.what = "first"; force.push_back(c); }
    return [free_, force](const Cond& c) {
        bool named = false;
        for (const auto& f : force) if (f.what == c.what || (f.what == "first" && c.what == "again") || (f.what == "again" && c.what == "first")) { named = true; if (f.what == c.what && f.arg == c.arg) return !f.no; if (f.what != c.what) return f.no; }
        return named ? false : free_(c);
    };
}
inline bool holds(const Conds& all, const World& world) { for (const auto& c : all) if (world(c) == c.no) return false; return true; }

class Reader {
public:
    Film film;
    Reader(const std::string& text, const Marks& marks) : marks_(marks) {
        size_t a = 0; int n = 0;
        while (a <= text.size()) {
            size_t e = text.find('\n', a);
            if (e == std::string::npos) e = text.size();
            std::string s = text.substr(a, e - a);
            if (!n && s.size() >= 3 && !memcmp(s.data(), "\xEF\xBB\xBF", 3)) s.erase(0, 3);
            a = e + 1; ++n;
            s = detail::trim(s);
            const size_t hash = s.find(" #");                                 // a remark behind a line
            if (hash != std::string::npos && s.compare(0, 4, "say ")) s = detail::trim(s.substr(0, hash));
            if (s.empty() || s[0] == '#') continue;
            row_ = n;
            try { statement(s); } catch (const std::string& why) { film.wrong.push_back("line " + std::to_string(n) + ": " + why + " in: " + s.substr(0, 90)); }
        }
        if (film.shots.empty()) film.wrong.push_back("no shots");
        for (auto& s : film.shots) if (s.cams.empty()) film.wrong.push_back("shot " + std::to_string(s.number) + " (line " + std::to_string(s.line) + ") has no camera");
    }
private:
    float origin_[4] = {}; bool moved_ = false;                                 // `origin`: where the shots' own 0 0 0 lies in the set, and how it is turned
    Marks marks_; int row_ = 0; std::string set_; Air air_; std::string gesture_; int rest_ = 0; std::vector<int> open_;
    Shot* shot() { if (film.shots.empty()) throw std::string("before the first shot"); return &film.shots.back(); }
    int block() const { return open_.empty() ? -1 : open_.back(); }
    bool mark(const std::string& s, float* v) {
        if (s.size() < 2 || s[0] != '@') return false;
        if (!marks_ || !marks_(film.shots.empty() ? set_ : film.shots.back().set, s.substr(1), v)) throw "no such mark " + s;
        return true;
    }
    void moved(float* p) const {
        if (!moved_) return;
        const float a = origin_[3] * .01745329f, s = std::sin(a), c = std::cos(a), x = p[0], z = p[2];
        p[0] = origin_[0] + x * c + z * s; p[1] += origin_[1]; p[2] = origin_[2] - x * s + z * c;
    }
    void point(detail::Words& w, float* p, bool world = true) {                 // three numbers, or @mark (+ x y z)
        float q[4];
        if (mark(w.peek(), q)) {
            w.next();
            for (int k = 0; k < 3; ++k) p[k] = q[k];
            if (w.take("+")) for (int k = 0; k < 3; ++k) p[k] += w.want("offset");
            return;
        }
        for (int k = 0; k < 3; ++k) p[k] = w.want("x y z");
        if (world) moved(p);
    }
    static bool numeric(const std::string& s) { float v; return detail::Words::number(s, v) || (!s.empty() && s[0] == '@'); }
    Spot spot(detail::Words& w) {
        Spot s; s.set = true;
        if (numeric(w.peek())) { point(w, s.p); return s; }
        const std::string q = w.next();
        const size_t dot = q.find('.');
        s.on = q.substr(0, dot);
        if (dot != std::string::npos) s.part = q.substr(dot + 1);
        if (numeric(w.peek())) point(w, s.p, false);                            // and so far off it
        return s;
    }
    static void air(detail::Words& w, Air& a) {
        static const char* const names[] = {"hour", "cloud", "fog", "wind", "from", "snow", "rain", "day", "sees"};
        while (w.more()) {
            const std::string k = w.next();
            if (k == "game") { a.game = true; a.given = 0; continue; }
            if (k == "sun") { a.sun[0] = w.want("from"); a.sun[1] = w.want("high"); a.own_sun = true; continue; }
            if (k == "bright") { a.bright = w.want(k); continue; }
            if (k == "sea") { if (w.take("none")) a.sea_of = "-"; else { a.sea = w.want("sea HEIGHT | none"); a.sea_of = "+"; } continue; }
            if (k == "waves") { a.waves = w.want(k); continue; }
            if (k == "deep") { if (!detail::colour(w.next(), a.deep)) throw std::string("deep rrggbb"); continue; }
            if (k == "mirror") { if (!w.take("near")) throw std::string("mirror near"); a.mirror_near = true; continue; }        // of this shot alone
            if (k == "murky") { a.clear = 1 / (std::max)(.05f, w.want(k)); continue; }
            if (k == "lies") { a.lies = (std::max)(0.f, w.want("metres of snow")); continue; }
            if (k == "skylight") { a.skylight = w.want(k); continue; }        // how much of what the sky gives: rooms, the dark
            if (k == "haze") { if (!detail::colour(w.next(), a.haze)) throw std::string("haze rrggbb"); a.hazy = true; continue; }
            int i = 0;
            while (i < Air::Values && k != names[i]) ++i;
            if (i == Air::Values) throw "no such thing in the air: " + k;
            a.v[i] = w.want(k); a.given |= 1u << i;
        }
    }
    static void two(std::string& en, std::string& ko, const std::string& of) { const auto q = detail::split(of, '|'); en = q[0]; ko = q.size() > 1 ? q[1] : q[0]; }
    bool head(const std::string& k, detail::Words& w) {
        if (k == "film") { film.name = w.next(); return true; }
        if (k == "sets") { w.take("flag"); film.flags.push_back(w.next()); return true; }
        if (k == "skip") { film.skip_once = w.next() == "once"; return true; }
        if (k == "coda") { film.coda.at = int(w.want("ms")); film.coda.length = int(w.want("ms")); two(film.coda.en, film.coda.ko, w.rest()); return true; }
        if (k == "title") { two(film.en, film.ko, w.rest()); return true; }
        if (k == "shown") { two(film.whenEn, film.whenKo, w.rest()); return true; }
        if (k == "plays") { film.plays = w.rest(); return true; }
        if (k == "instead") { film.instead = w.next(); return true; }
        if (k == "then") {
            film.then = w.rest();
            if (w.take("stand")) { film.stay.p[0] = w.want("then stand X Z YAW"); film.stay.p[2] = w.want("Z"); moved(film.stay.p); film.stay.yaw = w.want("YAW") + origin_[3]; film.stays = true; }
            return true;
        }
        if (k == "version") {
            const auto q = detail::split(w.rest(), '|');
            if (q.size() != 4) throw std::string("version ID | English | Korean | conditions");
            film.versions.push_back({q[0], q[1], q[2], detail::conds(q[3])});
            return true;
        }
        if (k == "cast") { cast(w); return true; }
        if (k == "set") { const std::string s = w.next(); set_ = s; moved_ = false; if (!film.shots.empty() && film.shots.back().cams.empty()) film.shots.back().set = s; return true; }        // behind a shot's cameras it is meant for the next one
        if (k == "origin") { for (float& v : origin_) v = w.want("origin X Y Z YAW"); moved_ = true; return true; }
        if (k == "air") {
            Air& a = film.shots.empty() ? air_ : film.shots.back().air;
            air(w, a);
            if (a.sea_of == "+") a.sea_of = film.shots.empty() || film.shots.back().set.empty() ? set_ : film.shots.back().set;
            if (a.sea_of == "-") a.sea_of.clear();
            air_ = a;
            air_.mirror_near = false;
            return true;
        }
        if (k == "grade") {                                                     // before the first shot: for all of them
            Grade& g = film.shots.empty() ? film.grade : film.shots.back().grade;
            g = Grade(); g.on = true;
            while (w.more()) {
                const std::string o = w.next();
                if (o == "exposure") g.exposure = w.want(o); else if (o == "contrast") g.contrast = w.want(o); else if (o == "saturation") g.saturation = w.want(o);
                else if (o == "vignette") g.vignette = w.want(o);
                else if (o == "shadows" || o == "lights") { if (!detail::colour(w.next(), o == "shadows" ? g.shadows : g.lights)) throw std::string("no colour"); } else throw "what is \"" + o + "\"";
            }
            return true;
        }
        if (k == "shot") {
            open_.clear();
            Shot n; n.number = int(w.want("number")); n.length = int(w.want("milliseconds")); n.set = set_; n.air = air_; n.line = row_; n.grade = film.grade;
            if (n.length < 60 || n.length > 300000) throw std::string("a shot lasts 60 to 300000 ms");
            film.shots.push_back(n);
            return true;
        }
        return false;
    }
    void lens(const std::string& k, detail::Words& w, Shot& q) {
        if (q.cams.empty()) throw k + " belongs behind a cam line";
        Cam& c = q.cams.back();
        if (k == "ease") { const std::string e = w.next(); c.ease = e == "in" ? In : e == "out" ? Out : e == "no" ? None : Both; }
        if (k == "hand") c.hand = w.want("how much");
        if (k == "roll") { c.roll[0] = c.roll[1] = w.want("degrees"); if (w.take(">")) c.roll[1] = w.want("degrees"); }
        if (k == "focus") {
            c.focus[0] = c.focus[1] = w.want("metres");
            if (w.take(">")) c.focus[1] = w.want("metres");
            c.focus[2] = .6f;
            w.number(c.focus[2]);
        }
    }
    void fly(detail::Words& w, Shot& q) {                                       // fraction lens eye look > fraction lens eye look > ...
        Cam c; c.block = block(); c.moves = true;
        for (const auto& one : detail::split(w.rest(), '>')) {
            detail::Words o(one); Stop t;
            t.f = o.want("fraction"); t.lens = o.want("lens"); point(o, t.v); point(o, t.v + 3);
            if (o.more()) throw "what is \"" + o.peek() + "\" in the flight";
            if (t.f < 0 || t.f > 1 || t.lens < .3f || t.lens > 40 || (!c.way.empty() && t.f < c.way.back().f + .004f)) throw std::string("the flight's stops out of order or out of bounds");
            c.way.push_back(t);
        }
        if (c.way.size() < 2 || c.way.size() > 24) throw std::string("a flight has 2 to 24 stops");
        c.f = c.way.front().f; c.lens = c.way.front().lens; c.last = c.way.back().lens;
        memcpy(c.a, c.way.front().v, sizeof c.a); memcpy(c.b, c.way.back().v, sizeof c.b);
        if (!q.cams.empty() && c.block == q.cams.back().block && c.f <= q.cams.back().f) throw std::string("cameras out of order");
        q.cams.push_back(c);
    }
    void path(detail::Words& w, Shot& q) {
        Path p; p.block = block(); p.who = w.next();
        if (w.take("in")) p.in = w.next();                                   // his marks count from a part of somebody: metres, turned with it
        for (const auto& one : detail::split(w.rest(), '>')) {
            detail::Words o(one); Mark m;
            m.f = o.want("fraction");
            float v[4];
            if (mark(o.peek(), v)) { o.next(); for (int i = 0; i < 3; ++i) m.p[i] = v[i]; m.yaw = v[3]; m.high = m.exact = true; o.number(m.yaw); }
            else {
                std::vector<float> n; float x;
                while (o.number(x)) n.push_back(x);
                if (n.size() == 3) { m.p[0] = n[0]; m.p[2] = n[1]; m.yaw = n[2]; }
                else if (n.size() == 4) { m.p[0] = n[0]; m.p[1] = n[1]; m.p[2] = n[2]; m.yaw = n[3]; m.high = m.exact = true; }
                else throw std::string("path ACTOR fraction x z yaw (or fraction x y z yaw) > ...");
                if (p.in.empty()) { moved(m.p); m.yaw += moved_ ? origin_[3] : 0; } else m.high = true;
                if (p.in.empty() && moved_ && origin_[1] != 0) m.high = true;                     // a deck, a roof: the ground of the set knows nothing of it
            }
            if (!p.at.empty() && m.f < p.at.back().f) throw std::string("marks out of order");
            p.at.push_back(m);
        }
        q.paths.push_back(p);
    }
    void effect(detail::Words& w, Shot& q) {
        Fx f; f.block = block(); f.name = w.next();
        f.length = q.length;
        if (w.take("always")) f.length = 1 << 29; else { f.at = int(w.want("at ms")); f.length = int(w.want("length ms")); }
        while (w.more()) {
            const std::string o = w.next(); float v;
            if (o == "at" || o == "on") f.p = spot(w);
            else if (o == "to") f.to = spot(w);
            else if (o == "size") f.size = w.want("metres");
            else if (o == "strength") f.strength = w.want("strength");
            else if (o == "count") f.count = w.want("count");
            else if (o == "spread") f.spread = w.want("spread");
            else if (o == "seed") f.seed = uint32_t(w.want("seed"));
            else if (o == "colour") {
                float c[3]; const std::string h = w.next();
                if (!detail::colour(h, c)) throw "no colour: " + h;
                f.colour = uint32_t(strtoul(h.c_str(), nullptr, 16)); f.coloured = true;
            } else if (w.number(v)) f.more[o] = v; else throw "what is \"" + o + "\"";
        }
        q.fx.push_back(f);
    }
    void lamp(detail::Words& w, Shot& q) {
        Light l; l.block = block(); l.name = w.next(); l.length = 1 << 29;
        if (l.name == "off") { l.name = w.next(); l.power = l.reach = 0; if (w.take("at")) l.at = int(w.want("ms")); q.lights.push_back(l); return; }
        while (w.more()) {
            const std::string o = w.next();
            if (o == "at" || o == "on") l.p = spot(w); else if (o == "to") l.to = spot(w); else if (o == "reach") l.reach = w.want("metres");
            else if (o == "power") { l.power = w.want("power"); if (w.take(">")) l.last = w.want("power"); } else if (o == "flicker") l.flicker = w.want("flicker");
            else if (o == "things") l.things = true;
            else if (o == "from") l.at = int(w.want("ms")); else if (o == "for") l.length = int(w.want("ms"));
            else if (o == "colour") { if (!detail::colour(w.next(), l.rgb)) throw std::string("no colour"); } else throw "what is \"" + o + "\"";
        }
        q.lights.push_back(l);
    }
    void statement(const std::string& s) {
        detail::Words w(s);
        const std::string k = w.next();
        if (head(k, w)) return;
        Shot& q = *shot();
        const auto at_ = [&](int& at) { if (w.take("at")) at = int(w.want("ms")); };
        if (k == "when") { q.when = detail::conds(w.rest()); return; }
        if (k == "if") {
            Conds c = detail::conds(w.rest());
            if (block() >= 0) c.insert(c.begin(), q.blocks[size_t(block())].begin(), q.blocks[size_t(block())].end());
            q.blocks.push_back(c); open_.push_back(int(q.blocks.size()) - 1);
            return;
        }
        if (k == "else") {
            if (open_.empty()) throw std::string("else without if");
            Conds c = q.blocks[size_t(open_.back())];
            open_.pop_back();
            if (c.size() != (block() >= 0 ? q.blocks[size_t(block())].size() : 0) + 1) throw std::string("else goes with an if of one condition only");
            c.back().no = !c.back().no;
            q.blocks.push_back(c); open_.push_back(int(q.blocks.size()) - 1);
            return;
        }
        if (k == "end") { if (open_.empty()) throw std::string("end without if"); open_.pop_back(); return; }
        if (k == "shine") { Shine h; h.block = block(); h.who = w.next(); h.from = h.to = w.want("how much"); if (w.take(">")) h.to = w.want("how much"); if (w.take("rise")) { h.rise[0] = h.rise[1] = w.want("rise METRES > METRES"); if (w.take(">")) h.rise[1] = w.want("metres"); } q.shines.push_back(h); return; }
        if (k == "dissolve") { q.dissolve = int(w.want("ms")); return; }
        if (k == "flatten") { Flat f; f.block = block(); f.who = w.next(); if (!detail::colour(w.next(), f.rgb)) throw std::string("flatten all|ACTOR rrggbb strength"); w.number(f.much); q.flats.push_back(f); return; }
        if (k == "lead") { q.lead = int(w.want("ms")); return; }
        if (k == "sync") { for (float& v : q.sync) v = w.want("sync"); return; }
        if (k == "cam") {
            Cam c; c.block = block();
            c.f = w.want("fraction"); c.space = w.next(); c.lens = w.want("lens");
            const bool world = c.space == "world";
            point(w, c.a, world); point(w, c.a + 3, world);
            memcpy(c.b, c.a, sizeof c.b); c.last = c.lens;
            if (w.take(">")) { c.moves = true; point(w, c.b, world); point(w, c.b + 3, world); if (w.take("lens")) c.last = w.want("lens"); }
            if (w.more()) throw "what is \"" + w.peek() + "\" behind the camera";
            if (c.f < 0 || c.f >= 1 || c.lens < .3f || c.lens > 40) throw std::string("camera out of bounds");
            if (!q.cams.empty() && c.block == q.cams.back().block && c.f <= q.cams.back().f) throw std::string("cameras out of order");
            q.cams.push_back(c);
            return;
        }
        if (k == "fly") { fly(w, q); return; }
        if (k == "ease" || k == "hand" || k == "focus" || k == "roll") { lens(k, w, q); return; }
        if (k == "shake") { Shake h; h.block = block(); h.at = int(w.want("ms")); h.hard = w.want("how hard"); float l = 600; w.number(l); h.length = int(l); q.shakes.push_back(h); return; }
        if (k == "path") { path(w, q); return; }
        if (k == "act") {
            Act a; a.block = block(); a.who = w.next(); a.clip = w.next();
            while (w.more()) {
                const std::string o = w.next();
                if (o == "at") a.at = int(w.want("ms")); else if (o == "from") a.from = w.want("seconds"); else if (o == "speed") a.speed = w.want("speed");
                else if (o == "blend") a.blend = int(w.want("ms")); else if (o == "loop") a.loop = true; else if (o == "with") a.with = w.next(); else throw "what is \"" + o + "\"";
            }
            q.acts.push_back(a);
            return;
        }
        if (k == "face" || k == "beat") {
            const std::string who = k == "beat" ? "lara" : w.next();
            if (w.take("still")) { Face f; f.block = block(); f.who = who; f.face = "still"; q.faces.push_back(f); return; }        // in a set: no expression, no look, no blink
            for (const auto& one : detail::split(w.rest(), '>')) { detail::Words o(one); Face f; f.block = block(); f.who = who; f.f = o.want("fraction"); f.face = o.next(); o.number(f.much); q.faces.push_back(f); }
            return;
        }
        if (k == "look") {
            Look l; l.block = block(); l.who = w.next();
            if (numeric(w.peek())) { point(w, l.p); l.point = true; } else l.target = w.next();
            at_(l.at);
            q.looks.push_back(l);
            return;
        }
        if (k == "hold") { Hold h; h.block = block(); h.who = w.next(); h.hand = w.next(); h.prop = w.next(); h.level = w.take("level"); at_(h.at); q.holds.push_back(h); return; }
        if (k == "hide" || k == "show") { Show h; h.block = block(); h.on = k == "show"; h.who = w.next(); float at = 0; w.take("at"); w.number(at); h.at = int(at); q.shows.push_back(h); return; }
        if (k == "furrow") {                                               // furrow AT LENGTH WIDTH X Z > X Z ...: what is dragged there over the live level's snow
            Furrow h; h.block = block(); h.at = int(w.want("ms")); h.length = int(w.want("ms it lasts")); h.wide = w.want("metres wide");
            for (const auto& one : detail::split(w.rest(), '>')) { detail::Words o(one); float a[3] = {}; a[0] = o.want("x"); a[2] = o.want("z"); moved(a); h.p.push_back(a[0]); h.p.push_back(a[2]); }
            if (h.p.size() < 4 || h.length <= 0) throw std::string("a furrow needs a length and two places");
            q.furrows.push_back(h);
            return;
        }
        if (k == "spin") { Spin h; h.block = block(); h.part = w.next(); h.rate = w.want("turns a minute"); q.spins.push_back(h); return; }
        if (k == "rope" || k == "line") {
            Rope r; r.block = block();
            if (k == "line") w.next();
            r.a = spot(w); w.take(">"); r.b = spot(w);
            while (w.more()) {
                const std::string o = w.next();
                if (o == "slack") r.slack = w.want("slack"); else if (o == "thick") r.thick = w.want("metres"); else if (o == "at") r.at = int(w.want("ms")); else r.material = o;
            }
            q.ropes.push_back(r);
            return;
        }
        if (k == "fx") { effect(w, q); return; }
        if (k == "crowd") {
            Crowd c; c.block = block(); c.id = w.next(); w.take("own"); c.model = w.next(); c.count = int(w.want("how many"));
            while (w.more()) {
                const std::string o = w.next();
                if (o == "in") { float a[3] = {}, b[3] = {}; a[0] = w.want("x0"); a[2] = w.want("z0"); b[0] = w.want("x1"); b[2] = w.want("z1"); moved(a); moved(b); c.box[0] = a[0]; c.box[1] = a[2]; c.box[2] = b[0]; c.box[3] = b[2]; }
                else if (o == "act") c.clip = w.next(); else if (o == "face") c.yaw = w.want("degrees"); else if (o == "seed") c.seed = uint32_t(w.want("seed"));
                else if (o == "rows") c.rows = int(w.want("rows")); else if (o == "loose") c.loose = w.want("loose"); else if (o == "go") { c.go[0] = w.want("metres a second"); c.go[1] = w.want("metres a second"); }
                else throw "what is \"" + o + "\"";
            }
            if (moved_) c.yaw += origin_[3];
            if (c.count < 1 || c.count > 4000) throw std::string("1 to 4000 of them");
            q.crowds.push_back(c);
            return;
        }
        if (k == "light") { lamp(w, q); return; }
        if (k == "sound" || k == "music") {
            Sound o; o.block = block(); o.music = k == "music"; o.name = w.next(); float v = 0;
            if (w.number(v)) o.at = int(v);
            if (w.number(v)) o.gain = v;
            if (w.take("at") || w.take("on")) o.p = spot(w);
            q.sounds.push_back(o);
            return;
        }
        if (k == "caption") {
            Caption c; c.block = block(); c.length = 1 << 29; float v;
            if (w.number(v)) { c.at = int(v); if (w.number(v)) c.length = int(v); }
            two(c.en, c.ko, w.rest());
            q.captions.push_back(c);
            return;
        }
        if (k == "gesture") { gesture_ = w.next(); return; }
        if (k == "rest") { rest_ = int(w.want("ms of silence before the next line")); return; }
        if (k == "say" || k == "think") {
            const auto t = detail::split(w.rest(), '|');
            if (t.size() != 4 || t[2].empty()) throw k + " who|how|English|Korean";
            Line l; l.block = block(); l.who = t[0]; l.mood = t[1]; l.en = t[2]; l.ko = t[3]; l.gesture = gesture_; gesture_.clear(); l.rest = rest_; rest_ = 0;
            if (k == "think") { l.thought = true; l.gesture.clear(); }
            q.lines.push_back(l);
            return;
        }
        if (k == "fade") {
            Fade f; f.block = block(); std::string o = w.next();
            if (o == "white") { f.rgb[0] = f.rgb[1] = f.rgb[2] = 1; o = w.peek() == "out" || w.peek() == "in" ? w.next() : "in"; }
            f.in = o != "out"; f.length = int(w.want("ms"));
            q.fades.push_back(f);
            return;
        }
        if (k == "slit") {                                                      // slit X Y Z YAW WIDTH > WIDTH from MS to MS dark .04 power 1.15 colour rrggbb
            Slit& l = q.slit;
            l = Slit(); l.on = true;
            for (float& v : l.p) v = w.want("slit X Y Z YAW WIDTH > WIDTH");
            moved(l.p);
            l.yaw = w.want("yaw") + (moved_ ? origin_[3] : 0);
            l.wide[0] = l.wide[1] = w.want("width");
            if (w.take(">")) l.wide[1] = w.want("width");
            l.to = 1 << 28;
            while (w.more()) {
                const std::string o = w.next();
                if (o == "from") l.from = int(w.want("ms")); else if (o == "to") l.to = int(w.want("ms"));
                else if (o == "dark") l.dark = w.want("dark"); else if (o == "power") l.power = w.want("power");
                else if (o == "colour") { if (!detail::colour(w.next(), l.rgb)) throw std::string("colour rrggbb"); }
                else throw "what is \"" + o + "\"";
            }
            return;
        }
        if (k == "pane") {
            const float wet = w.want("how wet, 0 to 1");
            q.glass.push_back({wet, w.take(">") ? w.want("how wet") : wet, block()});
            return;
        }
        if (k == "expose") { q.expose = true; q.exposure[0] = q.exposure[1] = w.want("exposure"); if (w.take(">")) q.exposure[1] = w.want("exposure"); return; }
        if (k == "key") { if (!detail::colour(w.next(), q.key)) throw std::string("key rrggbb strength"); q.key[3] = w.want("strength"); return; }
        throw "unknown word \"" + k + "\"";
    }
    void cast(detail::Words& w) {
        Cast c; c.id = w.next();
        std::string body = w.rest();
        const size_t q = body.find(" when ");
        if (q != std::string::npos) { c.when = detail::conds(body.substr(q + 6)); body = body.substr(0, q); }
        detail::Words b(body);
        c.kind = b.next();
        if (c.kind == "game") { c.game = int(b.want("1, 2 or 3")); c.model = b.next(); if (b.take("from")) { c.level = b.next(); c.object = int(b.want("the object's number")); } }
        else if (c.kind == "own" || c.kind == "city" || c.kind == "person") c.model = b.next();
        else if (c.kind == "lara") { if (b.take("outfit")) c.wears = b.next(); }
        else { c.model = c.kind; c.kind = "person"; }
        float s = 0;
        for (bool more = true; more;) {
            more = false;
            if (b.take("scale")) { c.scale = b.want("scale"); more = true; }
            if (b.take("roll")) { c.roll = b.want("roll"); more = true; }       // degrees about its own z, before it is set down
            if (b.take("rough")) { c.rough = b.want("rough 0..1"); more = true; }             // his clothes: .82 as they are, .9 wool
            if (b.take("without")) {                                            // bones of a game's model that are not drawn: 8..17
                const std::string q_ = b.next();
                const size_t dots = q_.find("..");
                const int from = atoi(q_.c_str()), to = dots == std::string::npos ? from : atoi(q_.c_str() + dots + 2);
                if (from < 0 || to > 62 || to < from) throw std::string("without 8..17");
                for (int k = from; k <= to; ++k) c.without |= 1ull << k;
                more = true;
            }
            if (b.take("bare")) {                                               // the pieces that are his hands: what he holds in the game stays at home
                for (int k = 0; k < 2; ++k) { const float q_ = b.want("bare 10 13"); if (q_ < 0 || q_ > 62) throw std::string("bare 10 13"); c.bare |= 1ull << int(q_); }
                more = true;
            }
        }
        if (b.take("seed")) c.seed = uint32_t(b.want("seed")); else if (c.kind == "person" && b.number(s)) c.seed = uint32_t(s);
        c.more = b.rest();
        if (c.id.empty() || (c.kind != "lara" && c.model.empty())) throw std::string("cast NAME lara | person KIND [SEED] | game N MODEL | own MODEL | city PROP");
        film.cast.push_back(c);
    }
};
inline Film read(const std::string& text, const Marks& marks = {}) { return Reader(text, marks).film; }

// ------------------------------------------------------------------------------------------------------------------ choosing
// What is played now: of shots with the same number the first that fits, and in each only the lines that hold. voice: how long a recording
// lasts, in ms with its pause; 0: none is there, then by the number of words.
using Voice = std::function<int(const Line&)>;
inline int spoken(const std::string& en) { int n = 1; for (char c : en) n += c == ' '; return 420 + 330 * n; }
inline std::vector<Shot> resolve(const Film& film, const World& world, const Voice& voice = {}, std::vector<Cast>* cast = nullptr) {
    std::vector<Shot> out;
    int last = INT32_MIN;
    for (const Shot& s : film.shots) {
        if (s.number == last || !holds(s.when, world)) continue;
        Shot q = s;
        const auto keep = [&](auto& list) {
            list.erase(std::remove_if(list.begin(), list.end(), [&](const auto& e) { return e.block >= 0 && !holds(s.blocks[size_t(e.block)], world); }), list.end());
        };
        keep(q.glass);
        for (const auto& g : q.glass) { q.pane[0] = g.a; q.pane[1] = g.b; }
        q.glass.clear();
        keep(q.paths); keep(q.acts); keep(q.faces); keep(q.looks); keep(q.holds); keep(q.shows); keep(q.spins); keep(q.furrows); keep(q.ropes); keep(q.fx); keep(q.lights); keep(q.sounds);
        keep(q.captions); keep(q.lines); keep(q.cams); keep(q.shakes); keep(q.fades); keep(q.crowds); keep(q.flats); keep(q.shines);
        if (q.cams.empty()) continue;
        q.cams.front().f = 0;
        int at = q.lead;
        for (const Line& l : q.lines) {
            const int n = voice ? voice(l) : 0;
            at += l.rest;
            q.begin.push_back(at); q.lasts.push_back(n > 0 ? n : spoken(l.en));
            at += q.lasts.back();
        }
        q.total = (std::max)(q.length, at);
        last = s.number;
        out.push_back(std::move(q));
    }
    if (cast) {
        cast->clear();
        for (const Cast& c : film.cast) {
            bool had = false;
            for (const Cast& o : *cast) had = had || o.id == c.id;
            if (!had && holds(c.when, world)) cast->push_back(c);
        }
    }
    return out;
}
inline int length(const std::vector<Shot>& shots) { int n = 0; for (const auto& s : shots) n += s.total; return n; }
inline size_t shot_at(const std::vector<Shot>& shots, int& ms) {              // which one, and how far into it
    for (size_t i = 0; i < shots.size(); ++i) { if (ms < shots[i].total || i + 1 == shots.size()) return i; ms -= shots[i].total; }
    return 0;
}

// ------------------------------------------------------------------------------------------------------------------ the moment
// A part of the shot at a moment: with `sync` the point that is tied to a spoken line keeps to it.
inline float part(const Shot& s, float ms) {
    const float t = clamp01(ms / float((std::max)(1, s.total)));
    const size_t n = size_t(s.sync[1]);
    if (s.sync[0] <= 0 || !n || n > s.lines.size()) return t;
    const float at = (float(s.begin[n - 1]) + s.sync[2] * float(s.lasts[n - 1])) / float(s.total);
    return t < at ? t / at * s.sync[0] : s.sync[0] + (t - at) / (std::max)(1e-6f, 1 - at) * (1 - s.sync[0]);
}
struct Pose { float p[3] = {}, yaw = 0, walked = 0, speed = 0; bool there = false, turned = false; float m[3][3] = {}; std::string in; };      // turned: m is how he stands (a part of a machine), not yaw
using Ground = std::function<float(float x, float z)>;
inline float turn(float a, float b) { return std::remainder(b - a, 360.f); }
// Where an actor stands. walked: metres since the shot began (of the way on the floor); speed: metres a second.
inline Pose place(const Shot& s, const std::string& who, float ms, const Ground& ground = {}) {
    Pose o;
    const float t = clamp01(ms / float((std::max)(1, s.total)));                // marks keep the shot's own clock, as in the reel
    for (const Path& p : s.paths) {
        if (p.who != who || p.at.empty()) continue;
        o.there = true;
        o.in = p.in;
        size_t i = 0;
        while (i + 1 < p.at.size() && p.at[i + 1].f <= t) ++i;
        const Mark& a = p.at[i], & b = i + 1 < p.at.size() ? p.at[i + 1] : p.at[i];
        const float u = b.f > a.f ? clamp01((t - a.f) / (b.f - a.f)) : 0;
        for (int k = 0; k < 3; ++k) o.p[k] = mix(a.p[k], b.p[k], u);
        const float leg = std::hypot(b.p[0] - a.p[0], b.p[2] - a.p[2]);
        o.yaw = a.yaw + turn(a.yaw, b.yaw) * (leg > .05f ? u : eased(u, Both));
        if (ground && !(a.high && b.high)) {
            const float g = ground(o.p[0], o.p[2]);
            o.p[1] = a.high ? mix(a.p[1], g, u) : b.high ? mix(g, b.p[1], u) : g;
        }
        for (size_t k = 0; k < i; ++k) o.walked += std::hypot(p.at[k + 1].p[0] - p.at[k].p[0], p.at[k + 1].p[2] - p.at[k].p[2]);
        o.walked += leg * u;
        o.speed = b.f > a.f && t < b.f ? leg / ((b.f - a.f) * float(s.total) * .001f) : 0;
    }
    return o;
}
// Whose hand a thing is in just now (`hold lara right knife at 900`): "lara.hand_r", or nothing. The last line for a hand holds; `none` lets go.
inline std::string in_hand(const Shot& s, const std::string& prop, float ms) {
    std::string o;
    for (size_t i = 0; i < s.holds.size(); ++i) {
        const Hold& h = s.holds[i];
        if (h.prop != prop || float(h.at) > ms) continue;
        bool still = true;
        for (size_t k = 0; k < s.holds.size(); ++k) {
            const Hold& q = s.holds[k];
            if (k != i && q.who == h.who && q.hand == h.hand && float(q.at) <= ms && (q.at > h.at || (q.at == h.at && k > i))) still = false;
        }
        if (still) o = h.who + "." + (h.hand == "right" ? "hand_r" : h.hand == "left" ? "hand_l" : h.hand);
    }
    return o;
}
// How far there is a thing in somebody's right or left hand just now, whatever it is: 0 nothing, 1 all of it, two fifths of a second between.
inline float held(const Shot& s, const std::string& who, const char* hand, float ms) {
    float in = 0;
    for (const Hold& h : s.holds) {
        if (h.who != who || h.hand != hand || float(h.at) > ms) continue;
        in += (float(h.prop != "none") - in) * (h.at <= 0 ? 1.f : eased((ms - float(h.at)) / 400.f, Both));
    }
    return in;
}
inline bool held_level(const Shot& s, const std::string& prop, float ms) {
    bool level = false;
    for (const Hold& h : s.holds) if (h.prop == prop && float(h.at) <= ms) level = h.level;
    return level;
}
// Of the act lines of an actor the one that is on, the one before it, how far each is (seconds of the clip), and how much of the new one.
struct Playing { const Act* now = nullptr; const Act* was = nullptr; float at = 0, before = 0, much = 1; };
inline Playing playing(const Shot& s, const std::string& who, float ms) {
    Playing o;
    for (const Act& a : s.acts) {
        if (a.who != who || float(a.at) > ms) continue;
        o.was = o.now; o.before = o.was ? o.was->from + (ms - float(o.was->at)) * .001f * o.was->speed : 0;
        o.now = &a; o.at = a.from + (ms - float(a.at)) * .001f * a.speed;
        o.much = o.was && a.blend > 0 ? eased((ms - float(a.at)) / float(a.blend), Both) : 1;
    }
    return o;
}
inline bool shown(const Shot& s, const std::string& who, float ms) {
    bool on = true, any = false;
    for (const Show& h : s.shows) if (h.who == who) { if (!any && h.on) on = false; any = true; if (float(h.at) <= ms) on = h.on; }
    return on;
}
// Where a furrow has come to at a moment, and how far it is by then (metres); false: not yet, or no more.
inline bool furrow_at(const Furrow& h, float ms, float* xz, float* way, float& far_) {
    if (ms < float(h.at) || ms >= float(h.at + h.length)) return false;
    const size_t n = h.p.size() / 2 - 1;
    const float t = (ms - float(h.at)) / float(h.length) * float(n);
    const size_t k = (std::min)(size_t(t), n - 1);
    const float f = t - float(k), *a = &h.p[2 * k];
    far_ = 0;
    for (size_t i = 0; i <= k; ++i) far_ += (i < k ? 1.f : f) * std::sqrt((h.p[2 * i + 2] - h.p[2 * i]) * (h.p[2 * i + 2] - h.p[2 * i]) + (h.p[2 * i + 3] - h.p[2 * i + 1]) * (h.p[2 * i + 3] - h.p[2 * i + 1]));
    for (int i = 0; i < 2; ++i) { xz[i] = a[i] + (a[2 + i] - a[i]) * f; way[i] = a[2 + i] - a[i]; }
    return true;
}
// Smooth and never the same: a held camera, a flame.
inline float wander(float t, float seed) { return .5f * std::sin(t * 1.7f + seed * 5.1f) + .3f * std::sin(t * 2.9f + seed * 2.3f) + .2f * std::sin(t * 5.3f + seed * 8.7f); }
struct View { float eye[3] = {}, at[3] = {}, lens = 1, roll = 0, focus = 0, shallow = 0; };
// A flight at a part of the shot: one curve through all its stops, whose speed and bend never jump (a cubic spline). With `ease` it begins
// or ends at rest; without, it comes and goes as if it had been under way. out: eye, look, lens.
inline void flight(const Cam& c, float t, float* out) {
    constexpr int kMost = 24;
    const int n = (std::min)(int(c.way.size()), kMost);
    double h[kMost] = {}, up[kMost] = {}, m[kMost] = {};
    for (int i = 0; i + 1 < n; ++i) h[i] = double(c.way[size_t(i + 1)].f) - c.way[size_t(i)].f;
    int i = 0;
    while (i + 2 < n && c.way[size_t(i + 1)].f <= t) ++i;
    const double x = (std::min)((std::max)(double(t) - c.way[size_t(i)].f, 0.), h[i]);
    const bool still0 = c.ease == Both || c.ease == In, still1 = c.ease == Both || c.ease == Out;
    for (int k = 0; k < 7; ++k) {
        const auto y = [&](int j) { const Stop& q = c.way[size_t(j)]; return k < 6 ? double(q.v[k]) : std::log(double(q.lens)); };
        const auto rise = [&](int j) { return (y(j + 1) - y(j)) / h[j]; };
        // second derivatives, by elimination: 2 m0 + m1 = 6 rise / h at an end at rest, 0 at one that goes on
        double b = still0 ? 2 * h[0] : 1, r = still0 ? 6 * rise(0) : 0;
        up[0] = still0 ? h[0] / b : 0; m[0] = r / b;
        for (int j = 1; j < n; ++j) {
            const bool end = j == n - 1;
            const double lo = end && !still1 ? 0 : h[j - 1], mid = end ? (still1 ? 2 * h[j - 1] : 1) : 2 * (h[j - 1] + h[j]);
            r = end ? (still1 ? -6 * rise(j - 1) : 0) : 6 * (rise(j) - rise(j - 1));
            b = mid - lo * up[j - 1];
            up[j] = end ? 0 : h[j] / b;
            m[j] = (r - lo * m[j - 1]) / b;
        }
        for (int j = n - 2; j >= 0; --j) m[j] -= up[j] * m[j + 1];
        const double g = h[i], v = y(i) + x * (rise(i) - g * (2 * m[i] + m[i + 1]) / 6 + x * (m[i] / 2 + x * (m[i + 1] - m[i]) / (6 * g)));
        out[k] = float(k < 6 ? v : std::exp(v));
    }
}
// actor: where somebody of the cast stands now (camera spaces).
inline View camera(const Shot& s, float ms, const std::function<Pose(const std::string&)>& actor) {
    View o;
    const float t = part(s, ms);
    size_t i = 0;
    while (i + 1 < s.cams.size() && s.cams[i + 1].f <= t) ++i;
    const Cam& c = s.cams[i];
    const float end = i + 1 < s.cams.size() ? s.cams[i + 1].f : 1, u = eased((t - c.f) / (std::max)(1e-6f, end - c.f), c.moves ? c.ease : None);
    float v[6];
    for (int k = 0; k < 6; ++k) v[k] = mix(c.a[k], c.b[k], u);
    o.lens = c.lens * std::pow((c.last > 0 ? c.last : c.lens) / c.lens, u);
    if (!c.way.empty()) { float w[7]; flight(c, t, w); memcpy(v, w, sizeof v); o.lens = w[6]; }
    if (c.space != "world" && actor) {
        const Pose p = actor(c.space);
        const float a = p.yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
        if (p.turned) for (int k = 0; k < 6; k += 3) {
            const float q[3] = {v[k], v[k + 1], v[k + 2]};
            for (int i_ = 0; i_ < 3; ++i_) v[k + i_] = p.p[i_] + p.m[i_][0] * q[0] + p.m[i_][1] * q[1] + p.m[i_][2] * q[2];
        } else for (int k = 0; k < 6; k += 3) { const float x = v[k], z = v[k + 2]; v[k] = p.p[0] + x * cs + z * sn; v[k + 1] += p.p[1]; v[k + 2] = p.p[2] - x * sn + z * cs; }
    }
    for (int k = 0; k < 3; ++k) { o.eye[k] = v[k]; o.at[k] = v[3 + k]; }
    const float far_ = std::sqrt((v[3] - v[0]) * (v[3] - v[0]) + (v[4] - v[1]) * (v[4] - v[1]) + (v[5] - v[2]) * (v[5] - v[2])), sec = ms * .001f;
    float jolt = 0;
    for (const Shake& h : s.shakes) if (ms >= float(h.at) && ms < float(h.at + h.length)) { const float q = 1 - (ms - float(h.at)) / float(h.length); jolt += h.hard * q * q; }
    for (int k = 0; k < 3; ++k) {
        const float n = float(k);
        o.at[k] += far_ * (c.hand * .035f * wander(sec, n + 1.3f) / (std::max)(1.f, o.lens * .6f) + jolt * .045f * (std::sin(sec * (41 + 7 * n) + n) + .6f * std::sin(sec * (73 - 9 * n) + 2 * n)));
        o.eye[k] += c.hand * .05f * wander(sec * .8f, n + 7.7f) + jolt * .03f * std::sin(sec * (57 + 5 * n) + n);
    }
    o.roll = mix(c.roll[0], c.roll[1], u) + c.hand * .8f * wander(sec * .7f, 21) + jolt * 1.6f * std::sin(sec * 38);
    o.focus = mix(c.focus[0], c.focus[1], u); o.shallow = c.focus[2];
    return o;
}
// The curtain: how much of which colour lies over the picture.
inline float curtain(const Shot& s, float ms, float* rgb) {
    float most = 0;
    for (const Fade& f : s.fades) {
        const float k = f.in ? 1 - ms / float((std::max)(1, f.length)) : (ms - float(s.total - f.length)) / float((std::max)(1, f.length));
        if (k > most) { most = (std::min)(1.f, k); memcpy(rgb, f.rgb, sizeof f.rgb); }
    }
    return most;
}
} }
