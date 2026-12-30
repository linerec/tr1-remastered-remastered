// The stage server's eye and hands: the game's own film renderer behind a pipe. serve.py beside it asks for pictures and lays hands on
// joints; the page in page\ shows them. One line in, one answer out: "STG1", bytes of JSON, bytes of JPEG, then both. What it says to people
// goes to stderr.
//   open FILE <tab> VERSION <tab> CONDS        a film; CONDS: what holds, by commas (again,snow,companion:callum, hour:14, day:172)
//   frame SHOT MS WIDTH SETTLE [EX EY EZ AX AY AZ LENS]        SHOT: its place in the list; with a lens of its own at the end
//   tracks N, then N lines: SHOT WHO BONE FADE HOLD KEYS, then for each key MS QX QY QZ QW PX PY PZ       WHO @camera: P eye, Q look and lens
//   clips FILE.fmd        what a model can do
//   quit
//     server ROOT DATA VOICES GAME HOME LARA        ROOT: trr_films; DATA: people.trp; GAME: holds 1, 2, 3; HOME: pack.py's; LARA: holds GYM.PDP, GYM.MOT
#define FILM_TOUCH
#include "../../src/film_gl.cpp"

#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#include <cstdarg>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <sstream>

#include "../../src/city_people.h"
#include "../../src/speech.h"
#include "../../src/year.h"
#include "home.h"
#include "stage.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")

namespace trmod { void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a); fputc('\n', stderr); fflush(stderr); } }
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;

namespace stage {
struct Key { float ms, q[4], p[3]; };
struct Track { int shot; std::string who; int bone; float fade; bool hold; std::vector<Key> keys; };
static std::vector<Track> tracks;
static int at_shot = -1;                                                  // the shot that is on, by its place in the list
static float at_ms = 0;
static std::vector<Figure> own;                                           // of models of ours, in this picture
static std::map<std::string, std::vector<std::pair<std::string, int>>> rigs;
static std::vector<std::string> fresh;                                    // rigs nobody was told of yet

static void between(const Key& a, const Key& b, float t, Key& o) {
    float d = 0;
    for (int k = 0; k < 4; ++k) d += a.q[k] * b.q[k];
    const float s = d < 0 ? -1.f : 1.f, w = std::acos((std::min)(1.f, d * s)), n = std::sin(w);
    const float x = n < 1e-4f ? 1 - t : std::sin((1 - t) * w) / n, y = (n < 1e-4f ? t : std::sin(t * w) / n) * s;
    float l = 0;
    for (int k = 0; k < 4; ++k) { o.q[k] = a.q[k] * x + b.q[k] * y; l += o.q[k] * o.q[k]; }
    for (float& q : o.q) q /= (std::max)(1e-6f, std::sqrt(l));
    for (int k = 0; k < 3; ++k) o.p[k] = a.p[k] + (b.p[k] - a.p[k]) * t;
}
static bool now(const Track& t, float ms, Key& o) {
    if (t.keys.empty()) return false;
    const Key none = {0, {0, 0, 0, 1}, {}};
    const auto soft = [](float x) { x = films::clamp01(x); return x * x * (3 - 2 * x); };
    const Key &a = t.keys.front(), &z = t.keys.back();
    if (ms <= a.ms) { const float u = t.fade > 0 ? soft(1 - (a.ms - ms) / t.fade) : ms >= a.ms ? 1.f : 0.f; between(none, a, u, o); return u > 0; }
    if (ms >= z.ms) { const float u = t.hold ? 1.f : t.fade > 0 ? soft(1 - (ms - z.ms) / t.fade) : 0.f; between(none, z, u, o); return u > 0; }
    for (size_t k = 1; k < t.keys.size(); ++k) if (ms <= t.keys[k].ms) { between(t.keys[k - 1], t.keys[k], soft((ms - t.keys[k - 1].ms) / (std::max)(1.f, t.keys[k].ms - t.keys[k - 1].ms)), o); return true; }
    return false;
}
std::vector<Touch> touches(int shot, const std::string& who, float ms) {
    std::vector<Touch> o;
    for (const Track& t : tracks) {
        Key k;
        if (t.shot != shot || t.who != who || !now(t, ms, k)) continue;
        Touch q;
        q.bone = t.bone; memcpy(q.q, k.q, sizeof q.q); memcpy(q.p, k.p, sizeof q.p);
        o.push_back(q);
    }
    return o;
}
static bool lens(int shot, float ms, films::View& o) {                    // the owner's own camera of this shot, if there is one
    for (const Track& t : tracks) {
        if (t.shot != shot || t.who != "@camera" || t.keys.empty()) continue;
        const auto see = [&](const Key& k, float* v) { for (int i = 0; i < 3; ++i) { v[i] = k.p[i]; v[3 + i] = k.q[i]; } v[6] = k.q[3]; };
        float a[7], b[7], u = 0;
        see(t.keys.front(), a); memcpy(b, a, sizeof a);
        if (ms >= t.keys.back().ms) { see(t.keys.back(), a); memcpy(b, a, sizeof a); }
        else for (size_t k = 1; k < t.keys.size(); ++k) if (ms >= t.keys[k - 1].ms && ms <= t.keys[k].ms) { see(t.keys[k - 1], a); see(t.keys[k], b); u = (ms - t.keys[k - 1].ms) / (std::max)(1.f, t.keys[k].ms - t.keys[k - 1].ms); u = u * u * (3 - 2 * u); }
        for (int i = 0; i < 3; ++i) { o.eye[i] = films::mix(a[i], b[i], u); o.at[i] = films::mix(a[3 + i], b[3 + i], u); }
        o.lens = films::mix(a[6], b[6], u); o.roll = 0;
        return true;
    }
    return false;
}
static M34 plain(const filmmodel::M34& m) { M34 o; for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) o.m[i][k] = m.m[i][k]; return o; }
}

namespace stage { static std::wstring data; }              // the game's 1/DATA
static bool lara_seen = false;                            // she was in the picture that has just been drawn
namespace trmod { namespace filmgl { namespace {
// One of the game's own moves (`act lara a0`), carried as she carries it while she is played: posture_play.h, wanted() and lay(). A film's rules
// for hands and joints do not count there.
void played(const filmmodel::Model& m, const std::string& wears, int move, Posed& o) {
    const int state = stage::lara_state(move);
    if (state < 0 || o.a.size() < posture::Pieces + 1) return;
    m.stand(o.a, o.world);
    posture::Joint j[posture::Pieces];
    for (int k = 0; k < posture::Pieces; ++k) {
        const auto& q = o.world[size_t(k) + 1].m;
        j[k] = {{q[0][3] * kUnit, -q[1][3] * kUnit, q[2][3] * kUnit}, street::Mat{{q[0][0], -q[1][0], q[2][0]}, {-q[0][1], q[1][1], -q[2][1]}, {q[0][2], -q[1][2], q[2][2]}}};
    }
    posture::Way w;
    switch (state) { case 0: case 16: case 21: case 22: w.body = .8f; break; case 1: case 3: case 5: case 23: case 45: w.body = .5f; }
    switch (state) { case 10: case 19: case 30: case 31: case 36: case 37: case 38: case 39: case 40: case 41: case 42: case 43: case 46: case 50: case 54: case 55: w.loose = 0; }
    w.stands = float(state == 2 && (move == 11 || move == 103));
    for (float& q : w.near_) q = w.loose > 0 ? posture::kTouches : 0;
    posture::dress(w, posture::cloth(wears)); w.skin = m.sewn;
    w.body *= posture::much() * posture::open(j);
    if (!posture::lay(j, w)) return;
    for (int k = posture::Chest; k < posture::Pieces; ++k) {
        const auto& r = j[k].r;
        o.world[size_t(k) + 1] = {{{r.x.x, -r.y.x, r.z.x, j[k].p.x / kUnit}, {-r.x.y, r.y.y, -r.z.y, -j[k].p.y / kUnit}, {r.x.z, -r.y.z, r.z.z, j[k].p.z / kUnit}}};
    }
}
// Her fingers round the receiver, as the game's own programs bend them (src/npc_speech_gl.inl, the case of GYM.GRP), on the corners themselves.
void fingers(Loaded& l, const films::Shot& s, float ms) {
    struct Hand { const Loaded* of = nullptr; size_t from = 0; float load = -1; std::vector<filmmodel::Vertex> rest; };
    static std::map<const filmmodel::Model*, Hand> all;
    static std::vector<float> grip;
    constexpr size_t N = 1874;
    Hand& h = all[l.m.get()];
    auto& v = l.m->v;
    if (h.of != &l) {
        h = Hand(); h.of = &l;
        std::vector<uint8_t> file;
        if (grip.empty()) { filmgame::whole(stage::data + L"\\GYM.GRP", file); grip.resize(2 * N * 4); if (file.size() >= 12 + grip.size() * 4 && !memcmp(file.data(), "GRP2", 4)) memcpy(grip.data(), file.data() + 12, grip.size() * 4); }
        filmgame::whole(stage::data + L"\\..\\ITEM\\HAND_BARE_REST.TRM", file);
        if (file.size() > N * 24) {
            const uint8_t* c = file.data() + file.size() - N * 24;                 // where these corners are among hers
            const auto same = [&](size_t at) { for (size_t k = 0; k < N; k += 97) { float p[3]; memcpy(p, c + 24 * k, 12); const auto& q = v[at + k].p; if (std::abs(q[0] * kUnit - p[0]) + std::abs(q[1] * kUnit + p[1]) + std::abs(q[2] * kUnit - p[2]) > .01f) return false; } return true; };
            for (size_t at = 0; at + N <= v.size(); ++at) if (same(at)) { h.from = at; h.rest.assign(v.begin() + ptrdiff_t(at), v.begin() + ptrdiff_t(at + N)); break; }
        }
        if (h.rest.empty()) trmod::log("her hands are others here: the fingers stay as they are");
    }
    if (h.rest.empty()) return;
    float load = 0;
    bool holding = false;
    for (const auto& q : s.holds) {
        if (q.who != "lara" || q.hand != "right") continue;
        const bool take = q.prop == "telephone";
        if (take == holding || (take ? ms + 245.f : ms) < float(q.at)) continue;
        holding = take; load = filmcontact::fingerLoad(ms, q.at, take, 0);
    }
    if (std::abs(load - h.load) < .004f) return;
    h.load = load;
    const auto step = [](float a, float b, float x) { x = (std::max)(0.f, (std::min)(1.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
    for (size_t k = 0; k < N; ++k) {
        const auto& r = h.rest[k];
        auto& o = v[h.from + k];
        const bool right = k >= N / 2;
        const float* d = &grip[((right ? N : 0) + k) * 4];
        const float p[3] = {r.p[0] * kUnit, -r.p[1] * kUnit, r.p[2] * kUnit};
        float q[3] = {p[0], p[1], p[2]};
        if (right && load > 0) {
            const float thumb = step(5, 13, p[2]) * (1 - step(49, 61, p[0])) * (1 - step(45, 58, p[1])), late = .15f * step(2, 14, p[2]) + .09f * step(5, 17, -p[2]) + .13f * thumb;
            const float curl = step(late, .83f + .55f * late, load), pad = step(49, 72, p[1]) * (1 - thumb), a = pad * (.15f + .06f * step(-10, 9, p[2])), x = p[0] + d[0] - 55, y = p[1] + d[1] - 45, t = step(22, 40, p[1]);
            const float end[3] = {55 + x * std::cos(a) - y * std::sin(a) - .8f * thumb * t, 45 + x * std::sin(a) + y * std::cos(a), p[2] + d[2] - 1.4f * thumb * t};
            for (int i = 0; i < 3; ++i) q[i] = films::mix(p[i], end[i], curl);
            q[0] -= 8.4f * pad * curl * (1 - curl);
        }
        o.p[0] = q[0] / kUnit; o.p[1] = -q[1] / kUnit; o.p[2] = q[2] / kUnit;
    }
    gl.NamedBufferData(l.vb, GLintptr(v.size() * sizeof(filmmodel::Vertex)), v.data(), STATIC);
}
bool engine_lit(const filmstage::Scene& s, const films::Cast& c, const Posed& o) {
    float u[15][4] = {};
    if (c.kind != "lara" || !filmstage::at_home(*s.shot) || o.world.size() < 9) return false;
    const filmmodel::M34 chest = o.place * o.world[8];
    const float at[3] = {chest.m[0][3], chest.m[1][3], chest.m[2][3]};
    if (!stage::home_light(58368 + at[0] * 434., 2560 - at[1] * 434., 40960 + at[2] * 434., u)) return false;
    int n = 0;
    for (const films::Light& q : s.shot->lights) {                        // as src/film_live.inl gives them to the game; those that hang on somebody are left out
        if (n == 4 || !q.p.set || !q.p.on.empty() || s.ms < float(q.at) || s.ms >= float(q.at) + float(q.length)) continue;
        const float t = films::clamp01((s.ms - float(q.at)) / float((std::max)(1, (std::min)(q.length, s.shot->total - q.at)))), power = q.last >= 0 ? films::mix(q.power, q.last, t) : q.power;
        float* a = u[7 + 2 * n];
        for (int k = 0; k < 3; ++k) { a[k] = ((q.to.set ? films::mix(q.p.p[k], q.to.p[k], t) : q.p.p[k]) - stage::eye[k]) * 434; a[4 + k] = std::pow(films::clamp01(q.rgb[k] * power), 2.2f); }
        a[3] = q.reach * 434;
        ++n;
    }
    u[6][0] = float(n);
    static const auto put = reinterpret_cast<void(__stdcall*)(unsigned, int, int, const float*)>(wglGetProcAddress("glProgramUniform4fv"));
    put(st.solid, 40, 15, u[0]);
    return true;
}
void touched(const filmstage::Scene& s, const films::Cast& c, Posed& o) {
    const bool lara = c.kind == "lara";
    if (lara && filmstage::at_home(*s.shot)) {
        static stage::Hers her;
        films::Pose at = o.at;
        if (stage::lara_home(*s.shot, s.ms, at, clothes(c), her) && o.world.size() >= 16) {
            for (int k = 1; k < 16; ++k) for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) o.world[size_t(k)].m[i][j] = her.bone[k].m[i][j];
            o.look = her.face; lara_seen = true;
            fingers(*o.l, *s.shot, s.ms);
        }
    }
    const auto& m = *o.l->m;
    if (lara && !filmstage::at_home(*s.shot)) {
        const auto play = films::playing(*s.shot, c.id, s.ms);
        if (play.now && play.now->clip.size() > 1 && play.now->clip[0] == 'a' && isdigit((unsigned char)play.now->clip[1])) played(m, clothes(c), atoi(play.now->clip.c_str() + 1), o);
    }
    for (const auto& t : stage::touches(stage::at_shot, c.id, s.ms)) {
        if (t.bone < 0) {
            stage::M34 root;
            for (int i = 0; i < 3; ++i) root.m[i][3] = o.place.m[i][3];
            stage::Turn(root, t.q).on(o.place.m);
            for (int i = 0; i < 3; ++i) o.place.m[i][3] += t.p[i];
            continue;
        }
        if (size_t(t.bone) >= o.world.size()) continue;
        const stage::Turn turn(stage::plain(o.world[size_t(t.bone)]), t.q);
        for (size_t k = size_t(t.bone); k < o.world.size(); ++k) {
            int up = int(k);
            while (up > t.bone) up = m.bone[size_t(up)].parent;
            if (up == t.bone) turn.on(o.world[k].m);
        }
    }
    if (!st.posing || std::abs(s.ms - stage::at_ms) > .01f) return;            // (a braid asks where she was a moment ago)
    stage::Figure* f = nullptr;
    for (auto& q : stage::own) if (q.id == c.id) f = &q;
    if (!f) { stage::own.push_back({}); f = &stage::own.back(); }
    f->id = c.id; f->rig = lara ? "LARA" : c.kind + " " + c.model;
    f->world.clear();
    for (const auto& w : o.world) f->world.push_back(stage::plain(o.place * w));
    auto& rig = stage::rigs[f->rig];
    if (rig.empty()) { for (const auto& b : m.bone) rig.push_back({b.name, b.parent}); stage::fresh.push_back(f->rig); }
}
} } }

static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template<class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }
static std::wstring wide(const std::string& s) { std::wstring o(s.size() + 1, 0); o.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], int(o.size())))); return o; }
static std::string slurp(const std::wstring& p) {
    std::string b; FILE* f = nullptr;
    if (_wfopen_s(&f, p.c_str(), L"rb") || !f) return b;
    fseek(f, 0, SEEK_END); b.resize(size_t(ftell(f))); fseek(f, 0, SEEK_SET);
    if (!b.empty()) b.resize(fread(&b[0], 1, b.size(), f));
    fclose(f);
    return b;
}
struct Json {
    std::string s;
    Json& put(const char* f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); s += b; return *this; }
    Json& text(const std::string& t) {
        s += '"';
        for (unsigned char c : t) { if (c == '"' || c == '\\') { s += '\\'; s += char(c); } else if (c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); s += b; } else s += char(c); }
        s += '"';
        return *this;
    }
};
static void answer(const std::string& json, const void* jpg = nullptr, size_t n = 0) {
    const uint32_t h[3] = {0x31475453, uint32_t(json.size()), uint32_t(n)};
    fwrite(h, 4, 3, stdout); fwrite(json.data(), 1, json.size(), stdout);
    if (n) fwrite(jpg, 1, n, stdout);
    fflush(stdout);
}
static void refuse(const std::string& why) { Json j; j.put("{\"error\":").text(why).put("}"); answer(j.s); }

struct Show {
    films::Film film; std::vector<films::Shot> shots; std::vector<films::Cast> cast; std::vector<int> start;
    std::set<std::string> truth; float hour = 14, day = 172;
} g;
static films::World world() {
    return [](const films::Cond& c) {
        const auto& w = c.what;
        const bool again = g.truth.count("again") != 0;
        const auto between = [](float x, float a, float b) { return a <= b ? x >= a && x <= b : x >= a || x <= b; };
        if (w == "first") return !again;
        if (w == "again") return again;
        if (w == "hour") return between(g.hour, c.lo, c.hi);
        if (w == "night") return g.hour >= 21 || g.hour < 5;
        if (w == "day") return between(g.day, c.lo, c.hi);
        if (w == "season") return c.arg == (g.day < 59 || g.day >= 334 ? "winter" : g.day < 151 ? "spring" : g.day < 243 ? "summer" : "autumn");
        if (w == "clear") return !g.truth.count("rain") && !g.truth.count("snow") && !g.truth.count("fog");
        if (w == "turn") return films::turn(c, 0);
        if (w == "companion" && c.arg == "none") return !g.truth.count("companion:callum") && !g.truth.count("companion:geoffrey");
        return g.truth.count(w) != 0 || g.truth.count(c.arg.empty() ? w : w + ":" + c.arg) != 0 || (!c.arg.empty() && g.truth.count(c.arg) != 0);
    };
}
static bool floor_under(float x, float y, float z, float* high) {
    float h;
    if (!stage::home_floor(58368 + double(x) * 434, 2560 - double(y) * 434 - 700, 40960 + double(z) * 434, &h)) return false;
    const float up = (2560 - h) / 434;
    if (std::abs(up - y) > 7000 / 434.f) return false;
    *high = up;
    return true;
}
// In the live level: whoever has no height of his own stands on its floor; she as the game has her.
static bool standing(const films::Shot& s, const std::string& who, float ms, films::Pose& o) {
    if (who.find('.') != std::string::npos) return false;
    o = films::place(s, who, ms);
    bool loose = o.there && o.in.empty();
    for (const auto& q : s.paths) if (q.who == who) for (const auto& m : q.at) loose = loose && !m.exact;
    float h;
    if (loose && floor_under(o.p[0], o.p[1], o.p[2], &h)) o.p[1] = h;
    if (who == "lara" && o.there && o.in.empty() && !o.turned) {
        const float a = o.yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
        const float m[3][3] = {{cs, 0, sn}, {0, 1, 0}, {-sn, 0, cs}};
        memcpy(o.m, m, sizeof m);
        o.turned = true;
    }
    return true;
}
static bool people_there = false;
static void open_film(const std::string& rest) {
    std::vector<std::string> f;
    { std::istringstream in(rest); for (std::string t; std::getline(in, t, '\t');) f.push_back(t); }
    f.resize(3);
    const std::string text = slurp(wide(f[0]));
    if (text.empty()) return refuse("no such file");
    Show n;
    { std::istringstream in(f[2]); for (std::string t; std::getline(in, t, ',');) if (!t.compare(0, 5, "hour:")) n.hour = float(atof(t.c_str() + 5)); else if (!t.compare(0, 4, "day:")) n.day = float(atof(t.c_str() + 4)); else if (!t.empty()) n.truth.insert(t); }
    n.film = films::read(text, &filmstage::mark);
    films::Conds force;
    for (const auto& v : n.film.versions) if (v.id == f[1]) force = v.force;
    g = n;
    const auto length = [](const films::Line& l) { const int k = speech::length_ms(speech::key(l.who.c_str(), l.en.c_str())); return k > 0 ? k + 260 : 0; };
    g.shots = films::resolve(g.film, films::chosen(world(), force), length, &g.cast);
    int at = 0;
    for (const auto& s : g.shots) { g.start.push_back(at); at += s.total; filmgl::sky_ahead(s.air.v[films::Air::Hour], s.air.v[films::Air::Cloud], s.air.v[films::Air::Rain]); }
    filmstage::motions(g.film.name);
    stage::at_shot = -1;
    Json j;
    j.put("{\"name\":").text(g.film.name).put(",\"en\":").text(g.film.en).put(",\"ko\":").text(g.film.ko).put(",\"total\":%d,\"wrong\":[", at);
    for (size_t i = 0; i < g.film.wrong.size(); ++i) { if (i) j.s += ','; j.text(g.film.wrong[i]); }
    j.put("],\"cast\":[");
    for (size_t i = 0; i < g.cast.size(); ++i) { const auto& c = g.cast[i]; j.put(i ? ",{\"id\":" : "{\"id\":").text(c.id).put(",\"kind\":").text(c.kind).put(",\"model\":").text(c.model).put("}"); }
    j.put("],\"shots\":[");
    for (size_t i = 0; i < g.shots.size(); ++i) {
        const auto& s = g.shots[i];
        j.put("%s{\"number\":%d,\"line\":%d,\"at\":%d,\"total\":%d,\"set\":", i ? "," : "", s.number, s.line, g.start[i], s.total).text(s.set).put(",\"lines\":[");
        for (size_t k = 0; k < s.lines.size(); ++k) { const auto& l = s.lines[k]; j.put("%s{\"at\":%d,\"ms\":%d,\"who\":", k ? "," : "", s.begin[k], s.lasts[k]).text(l.who).put(",\"en\":").text(l.en).put(",\"ko\":").text(l.ko).put(",\"key\":\"%016llx\"}", static_cast<unsigned long long>(speech::key(l.who.c_str(), l.en.c_str()))); }
        j.put("],\"captions\":[");
        for (size_t k = 0; k < s.captions.size(); ++k) { const auto& l = s.captions[k]; j.put("%s{\"at\":%d,\"ms\":%d,\"en\":", k ? "," : "", l.at, l.length).text(l.en).put(",\"ko\":").text(l.ko).put("}"); }
        j.put("],\"sounds\":[");
        for (size_t k = 0; k < s.sounds.size(); ++k) { const auto& l = s.sounds[k]; j.put("%s{\"at\":%d,\"gain\":%.3f,\"music\":%s,\"name\":", k ? "," : "", l.at, l.gain, l.music ? "true" : "false").text(l.name).put("}"); }
        j.put("],\"acts\":[");
        for (size_t k = 0; k < s.acts.size(); ++k) { const auto& l = s.acts[k]; j.put("%s{\"at\":%d,\"who\":", k ? "," : "", l.at).text(l.who).put(",\"clip\":").text(l.clip).put("}"); }
        j.put("]}");
    }
    j.put("]}");
    answer(j.s);
}

struct Canvas { unsigned fb = 0, colour = 0, depth = 0; int w = 0, h = 0;
    void size(int W, int H) {
        if (w == W && h == H) return;
        const auto drop = get<void(__stdcall*)(int, const unsigned*)>("glDeleteTextures");
        if (!fb) get<void(__stdcall*)(int, unsigned*)>("glCreateFramebuffers")(1, &fb); else { drop(1, &colour); drop(1, &depth); }
        const auto make = get<void(__stdcall*)(unsigned, int, unsigned*)>("glCreateTextures");
        const auto room = get<void(__stdcall*)(unsigned, int, unsigned, int, int)>("glTextureStorage2D");
        const auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, int)>("glNamedFramebufferTexture");
        make(0x0DE1, 1, &colour); make(0x0DE1, 1, &depth);
        room(colour, 1, 0x8C43, W, H); room(depth, 1, 0x81A6, W, H);
        att(fb, 0x8CE0, colour, 0); att(fb, 0x8D00, depth, 0);
        w = W; h = H;
    }
} little, big;
static CLSID jpeg;
static bool packed(const std::vector<uint8_t>& px, int w, int h, std::string& out) {
    using namespace Gdiplus;
    Bitmap b(w, h, -w * 4, PixelFormat32bppRGB, const_cast<BYTE*>(px.data()) + size_t(w) * 4 * size_t(h - 1));       // the rows run from below
    IStream* s = nullptr;
    if (CreateStreamOnHGlobal(nullptr, TRUE, &s) != S_OK) return false;
    ULONG much = 86;
    EncoderParameters p; p.Count = 1; p.Parameter[0].Guid = EncoderQuality; p.Parameter[0].Type = EncoderParameterValueTypeLong; p.Parameter[0].NumberOfValues = 1; p.Parameter[0].Value = &much;
    const bool ok = b.Save(s, &jpeg, &p) == Ok;
    STATSTG t = {};
    if (ok && s->Stat(&t, STATFLAG_NONAME) == S_OK) { out.resize(size_t(t.cbSize.QuadPart)); LARGE_INTEGER z = {}; s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n = 0; s->Read(&out[0], ULONG(out.size()), &n); }
    s->Release();
    return ok && !out.empty();
}
static void frame(const std::string& rest) {
    std::istringstream in(rest);
    int i = 0, W = 1280, settle = 0; float ms = 0, free_[7]; int n = 0;
    in >> i >> ms >> W >> settle;
    while (n < 7 && in >> free_[n]) ++n;
    if (i < 0 || size_t(i) >= g.shots.size()) return refuse("no such shot");
    W = (std::max)(320, (std::min)(2560, W)) & ~7;
    const int H = int(float(W) / filmgl::kShape) & ~1;
    std::string why;
    const films::Shot& script = g.shots[size_t(i)];
    const bool home = filmstage::at_home(script);
    if (!filmstage::open(home ? std::string("nothing") : script.set, &load, why)) return refuse("set " + script.set + ": " + why);
    const auto bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    const auto port = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    const auto clearc = get<void(__stdcall*)(float, float, float, float)>("glClearColor");
    const auto clear = get<void(__stdcall*)(unsigned)>("glClear");
    little.size(W, H);
    static films::Shot shot;
    films::View seen, film_view;
    stage::at_shot = i;
    for (int k = settle; k >= 0; --k) {
        const float t = (std::max)(0.f, ms - float(k) * 33.3f);
        shot = script;
        const double clock = 20 + (g.start[size_t(i)] + t) * .001;
        filmstage::Scene scene{&shot, &g.cast, t, clock, size_t(i) + 1 < g.shots.size() ? &g.shots[size_t(i) + 1] : nullptr};
        film_view = filmstage::camera(scene);
        films::View own = film_view;
        bool other = stage::lens(i, t, own);
        if (n == 7) { memcpy(own.eye, free_, 12); memcpy(own.at, free_ + 3, 12); own.lens = free_[6]; own.roll = 0; own.focus = 0; other = true; }
        if (other) {                                                      // one camera that stands still, in place of the script's
            films::Cam c;
            for (int a = 0; a < 3; ++a) { c.a[a] = c.b[a] = own.eye[a]; c.a[3 + a] = c.b[3 + a] = own.at[a]; }
            c.lens = own.lens;
            shot.cams = {c};
            if (n == 7) { shot.shakes.clear(); shot.fades.clear(); shot.slit.on = false; }
        }
        seen = filmstage::camera(scene);
        memcpy(stage::eye, seen.eye, sizeof stage::eye);
        stage::at_ms = t;
        stage::own.clear(); stage::town.clear();
        for (const auto& c : g.cast) if (people_there && c.kind == "person" && films::shown(shot, c.id, t) && filmstage::pose(scene, c.id).there) {
            stage::Figure f;
            f.id = c.id; f.rig = "TOWN"; f.number = int(stage::town.size()); f.touch = stage::touches(i, c.id, t);
            stage::town.push_back(f);
        }
        if (!home) {
            bindf(0x8D40, little.fb); port(0, 0, W, H); clearc(0, 0, 0, 1); clear(0x4100);
            filmgl::picture(scene, nullptr, W, H);
            continue;
        }
        const int w = W * 3 / 2 & ~1, h = H * 3 / 2 & ~1;
        big.size(w, h);
        bindf(0x8D40, big.fb); port(0, 0, w, h); clearc(0, 0, 0, 1);
        get<void(__stdcall*)(unsigned char)>("glDepthMask")(1); clear(0x4100);
        city::View v;
        filmstage::look_from(seen, w, h, v);
        for (int a = 0; a < 2; ++a) v.proj[5 * a] /= .75f;                // the game's picture is as high as the window, and bars lie over a quarter of it
        v.rows[3] = 58368 + seen.eye[0] * 434; v.rows[7] = 2560 - seen.eye[1] * 434; v.rows[11] = 40960 + seen.eye[2] * 434;
        filmstage::Moment air = {};
        const float is[films::Air::Values] = {g.hour, .3f, g.truth.count("fog") ? .5f : 0.f, .15f, 250, g.truth.count("snow") ? 1.f : 0.f, g.truth.count("rain") ? .6f : 0.f, g.day, 0};
        memcpy(air.v, is, sizeof is);
        filmstage::air(shot, &air, clock, v);
        v.quality = 3; v.target = big.fb;
        stage::home_draw(v, clock);
        bindf(0x8D40, big.fb); port(0, 0, w, h);
        lara_seen = false;
        filmstage::draw_live(scene, v, &load);
        bindf(0x8D40, big.fb); port(0, 0, w, h);
        stage::lara_things(g.hour, lara_seen);
        stage::props_draw(v);
        filmgl::keep_depth(w, h);
        filmgl::regrade(scene, w, h, 0);
        float rgb[3] = {};
        const float dark = films::curtain(shot, t, rgb);
        if (dark > 0) filmgl::veil(rgb, dark, 0, 1, w, h);
        get<void(__stdcall*)(unsigned, unsigned, int, int, int, int, int, int, int, int, unsigned, unsigned)>("glBlitNamedFramebuffer")(big.fb, little.fb, 0, 0, w, h, 0, 0, W, H, 0x4000, 0x2601);
    }
    static std::vector<uint8_t> px;
    px.resize(size_t(W) * size_t(H) * 4);
    bindf(0x8D40, little.fb);
    get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels")(0, 0, W, H, 0x80E1, 0x1401, px.data());
    const unsigned e = get<unsigned(__stdcall*)()>("glGetError")();
    static unsigned told = 0;
    if (e && told != e) log("GL error %u", told = e);
    std::string jpg;
    if (!packed(px, W, H, jpg)) return refuse("no JPEG");
    Json j;
    const float tall = 1 / std::tan(32 * .01745329f) / (home ? .75f : 1.f);
    const auto view = [&](const char* name, const films::View& v) { j.put(",\"%s\":[%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f]", name, v.eye[0], v.eye[1], v.eye[2], v.at[0], v.at[1], v.at[2], v.lens, v.roll); };
    j.put("{\"shot\":%d,\"ms\":%.1f,\"w\":%d,\"h\":%d,\"tall\":%.5f", i, ms, W, H, tall);
    view("view", seen); view("film", film_view);
    j.put(",\"figures\":[");
    bool first = true;
    if (std::any_of(stage::town.begin(), stage::town.end(), [](const auto& f) { return !f.world.empty(); }) && stage::rigs["TOWN"].empty()) {
        for (int k = 0; k < stage::kTownBones; ++k) stage::rigs["TOWN"].push_back({stage::town_bone(k), stage::town_parent(k)});
        stage::fresh.push_back("TOWN");
    }
    for (const auto* list : {&stage::own, &stage::town}) for (const auto& f : *list) {
        if (f.world.empty()) continue;
        j.put(first ? "{\"id\":" : ",{\"id\":").text(f.id).put(",\"rig\":").text(f.rig).put(",\"m\":[");
        first = false;
        for (size_t k = 0; k < f.world.size(); ++k) for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) j.put(k || r || c ? ",%.4g" : "%.4g", c == 3 ? std::round(f.world[k].m[r][c] * 1e4) / 1e4 : f.world[k].m[r][c]);
        j.put("]}");
    }
    j.put("],\"rigs\":{");
    for (size_t k = 0; k < stage::fresh.size(); ++k) {
        if (k) j.s += ',';
        j.text(stage::fresh[k]).put(":[");
        const auto& rig = stage::rigs[stage::fresh[k]];
        for (size_t b = 0; b < rig.size(); ++b) j.put(b ? ",[" : "[").text(rig[b].first).put(",%d]", rig[b].second);
        j.put("]");
    }
    stage::fresh.clear();
    j.put("}}");
    answer(j.s, jpg.data(), jpg.size());
}
static void take_tracks(int n) {
    std::vector<stage::Track> all;
    std::string line;
    for (int k = 0; k < n && std::getline(std::cin, line); ++k) {
        std::istringstream in(line);
        stage::Track t; int hold = 1, keys = 0;
        if (!(in >> t.shot >> t.who >> t.bone >> t.fade >> hold >> keys)) continue;
        t.hold = hold != 0;
        for (int i = 0; i < keys; ++i) { stage::Key q; in >> q.ms; for (float& x : q.q) in >> x; for (float& x : q.p) in >> x; if (in) t.keys.push_back(q); }
        std::sort(t.keys.begin(), t.keys.end(), [](const auto& a, const auto& b) { return a.ms < b.ms; });
        all.push_back(t);
    }
    stage::tracks = all;
    answer("{\"ok\":true}");
}

int wmain(int argc, wchar_t** a) {
    if (argc < 7) { fputs("server ROOT DATA VOICES GAME HOME LARA\n", stderr); return 2; }
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stdin), _O_BINARY);
    static char out[1 << 20];
    setvbuf(stdout, out, _IOFBF, sizeof out);
    ULONG_PTR gdi = 0; Gdiplus::GdiplusStartupInput in_; Gdiplus::GdiplusStartup(&gdi, &in_, nullptr);
    CLSIDFromString(L"{557CF401-1A04-11D3-9A73-0000F81EF32E}", &jpeg);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"stageserver"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"stageserver", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 4, 0x2092, 6, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB"))) if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);
    get<void(__stdcall*)(unsigned)>("glEnable")(0x8DB9);
    g_once.open(load);
    filmstage::root(a[1]);
    filmstage::game(a[4]);
    filmstage::standing(&standing);
    speech::open(a[3]);
    filmstage::voices([](const char* who, const char* words, int* steps) -> const uint8_t* { const uint64_t k = speech::key(who, words); speech::ready(k); return speech::shape(k, steps); });
    std::string why;
    people_there = city::people_open(a[2], load, why);
    if (!people_there) log("no people: %s", why.c_str());
    filmgl::all_the_time(true);
    if (!filmgl::open(load, why)) log("no effects: %s", why.c_str());
    if (!stage::home_open(a[5], a[4], load, why)) log("no home: %s", why.c_str());
    stage::data = a[6];
    stage::props_open(a[6], load);
    if (!stage::lara_open(a[6], a[1], why)) log("no Lara for the live films: %s", why.c_str());
    log("ready");
    for (std::string line; std::getline(std::cin, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        const size_t sp = line.find(' ');
        const std::string verb = line.substr(0, sp), rest = sp == std::string::npos ? "" : line.substr(sp + 1);
        try {
            if (verb == "open") open_film(rest);
            else if (verb == "frame") frame(rest);
            else if (verb == "tracks") take_tracks(atoi(rest.c_str()));
            else if (verb == "rigs") { stage::fresh.clear(); for (const auto& r : stage::rigs) stage::fresh.push_back(r.first); answer("{\"ok\":true}"); }
            else if (verb == "clips") {                                 // what a model of ours can do: FILE.fmd
                std::string how;
                const auto m = filmmodel::read(wide(rest).c_str(), how, true);
                Json j;
                j.put("{\"clips\":[");
                if (m) for (size_t k = 0; k < m->clip.size(); ++k) j.put(k ? ",[" : "[").text(m->clip[k].name).put(",%.2f,%d]", m->seconds(int(k)), int(m->clip[k].loop));
                j.put("]}");
                answer(j.s);
            }
            else if (verb == "wear") {                                  // OUTFIT_... in the house and on the set, OUTFIT_... in the stages: the game gives them (film_play.cpp)
                std::istringstream in(rest); std::string house, stages;
                in >> house >> stages;
                filmstage::lara_wears(house); filmstage::lara_expedition(stages);
                answer("{\"ok\":true}");
            }
            else if (verb == "quit") break;
            else refuse("what is " + verb);
        } catch (const std::exception& e) { refuse(e.what()); }
    }
    speech::close();
    filmstage::close();
    return 0;
}
