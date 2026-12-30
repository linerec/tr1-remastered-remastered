// See film_play.h.
#include "film_play.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <vector>

#include "city_gl.h"
#include "city_people.h"
#include "common.h"
#include "film_gl.h"
#include "film_home.h"
#include "film_loop.h"
#include "film_shoot.h"
#include "film_menu.h"
#include "film_open.h"
#include "film_sound.h"
#include "film_stage.h"
#include "film_words.h"
#include "game_tr1.h"
#include "hud.h"
#include "keys.h"
#include "shortage.h"
#include "speech.h"
#include "stage_images.h"
#include "stages.h"
#include "weather.h"
#include "year.h"

namespace trmod {
bool menu_is_open();
bool map_is_open();
void film_live_left();                              // film_live.inl
namespace filmplay {
namespace {
constexpr char kNames[][16] = {"prologue", "telephone", "mansion", "before_caves", "before_folly", "before_khamoon", "before_mines", "pyramid", "prison", "end",      // as the story goes: so they stand in the menu
                               "ancient", "modern"};
struct Playing {
    films::Film film;
    std::string file;                              // its name without .film
    FILETIME stamp = {};
    std::vector<films::Shot> shots;
    std::vector<films::Cast> cast;
    films::World world;
    int total = 0;
    float ms = 0;                                  // since it began
    size_t at = 0;                                 // the shot that plays
    float in = 0;                                  // and how far into it
    int sounded = -1;                              // of this shot's sounds and lines all before this moment have begun
    uint32_t line = 0;                             // what is being said (speech.h)
};
std::mutex g_gate;                                 // of g_now while a live film runs
Playing g_now;
std::atomic<bool> g_on{false}, g_live{false};
std::atomic<float> g_lies{-1.f};                                          // the live film's own snow, metres: one depth for all of it, or it would jump at a cut
std::atomic<ULONGLONG> g_lies_over{0};                                    // since when it grows back, 0: the film plays
std::atomic<int> g_begun{0};
std::string g_wanted;                              // a live film that begins at the next tick
std::string g_version;                             // and in which of its versions ("" as it comes)
LARGE_INTEGER g_last = {};
std::atomic<int> g_key_at{-1}, g_key_for{0};        // a test's finger on the key
filmwords::Leave g_leave;                          // (in the live level of g_gate: the tick asks the keys, the picture shows them)
bool g_asked = false;                            // the live film came by itself, as part of the game: nobody watches it again
std::atomic<ULONGLONG> g_dark_from{0};
bool g_lent = false;                             // the town's people were opened for a film alone
std::map<std::string, films::Pose> g_stands;       // the cast of a live film, where they were put last (of g_gate)
films::Caption g_coda;                             // words over what follows a film
ULONGLONG g_coda_from = 0;

std::wstring folder() { return std::wstring(module_dir()) + L"\\trr_films"; }
std::wstring wide(const std::string& s) {
    std::wstring o(s.size() + 1, 0);
    o.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], int(o.size()))));
    return o;
}
bool whole(const std::wstring& path, std::string& out, FILETIME* stamp) {
    const HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n = {};
    bool ok = GetFileSizeEx(h, &n) && n.QuadPart > 0 && n.QuadPart < 1 << 22;
    if (ok) { out.resize(size_t(n.QuadPart)); DWORD got = 0; ok = ReadFile(h, &out[0], DWORD(out.size()), &got, nullptr) && got == out.size(); }
    if (stamp) GetFileTime(h, nullptr, nullptr, stamp);
    CloseHandle(h);
    return ok;
}
bool changed(const Playing& p) {
    WIN32_FILE_ATTRIBUTE_DATA a = {};
    return GetFileAttributesExW((folder() + L"\\" + wide(p.file) + L".film").c_str(), GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &p.stamp) != 0;
}
std::wstring key(const std::string& film, const wchar_t* what = L"") { return wide(film) + what; }
int kept(const std::string& film, const wchar_t* what, int other) { return cfg_int(L"films", key(film, what).c_str(), other); }

// ---- what holds: the words of `when` and `if`
bool between(float x, float a, float b) { return a <= b ? x >= a && x <= b : x >= a || x <= b; }
films::World world(const std::string& film, bool first) {
    const int before = kept(film, L".turn", 0);
    return [film, first, before](const films::Cond& c) {
        const auto& w = c.what;
        if (w == "first") return first;
        if (w == "again") return !first;
        if (w == "stand_in") return false;
        if (w == "companion") {
            const bool callum = quest_knows("hired_callum"), geoffrey = quest_knows("hired_geoffrey");
            return c.arg == "callum" ? callum : c.arg == "geoffrey" ? geoffrey && !callum : c.arg == "none" ? !callum && !geoffrey : callum || geoffrey;
        }
        const float hour = year::hour();
        const int day = year::today();
        const auto air = year::now();
        if (w == "hour") return between(hour, c.lo, c.hi);
        if (w == "night") return hour >= 21 || hour < 5;
        if (w == "day") return between(float(day), c.lo, c.hi);
        if (w == "season") return c.arg == (day < 59 || day >= 334 ? "winter" : day < 151 ? "spring" : day < 243 ? "summer" : "autumn");
        // As it is outside, not as the almanac has it: the player, a story or a test may have chosen other weather.
        if (w == "rain") return weather::rain() > .12f;
        if (w == "snow") return weather::snow() > .12f || air.cover > .4f;
        if (w == "fog") return weather::fog() > .22f;
        if (w == "clear") return weather::rain() < .05f && weather::snow() < .05f && weather::fog() < .1f && weather::cloud() < .55f;
        if (w == "turn") return films::turn(c, before);
        if (w == "place") return c.arg == film_home::place();
        if (w == "lang") return (c.arg == "ko") == quest_in_korean();
        if (w == "outfit") return c.arg == std::to_string(lara_hd_wears());
        if (w == "version") return (c.arg == "original") == (kept(film, L"", films::New) == films::Own);
        if (w == "chance") return float(GetTickCount64() / 977 % 100) < c.lo;
        return quest_knows((c.arg.empty() ? w : c.arg).c_str());              // flag NAME, by ship, and what the quests know
    };
}
uint64_t voice(const films::Line& l) { return speech::key(l.who.c_str(), l.en.c_str()); }
const uint8_t* loudness(const char* who, const char* words, int* steps) { return speech::shape(speech::key(who, words), steps); }
bool read(Playing& p, const std::string& name, bool first, const std::string& version) {
    std::string text;
    if (!whole(folder() + L"\\" + wide(name) + L".film", text, &p.stamp)) return false;
    p.file = name;
    p.film = films::read(text, &filmstage::mark);
    for (size_t i = 0; i < p.film.wrong.size() && i < 12; ++i) log("film: %s: %s", name.c_str(), p.film.wrong[i].c_str());
    p.world = world(name, first);
    films::Conds force;
    for (const auto& v : p.film.versions) if (v.id == version) force = v.force;
    p.world = films::chosen(p.world, force);
    p.shots = films::resolve(p.film, p.world, [](const films::Line& l) { const int n = speech::length_ms(voice(l)); return n > 0 ? n + 260 : 0; }, &p.cast);
    p.total = films::length(p.shots);
    return !p.shots.empty();
}
bool at_home(const Playing& p) { for (const auto& s : p.shots) if (s.set.compare(0, 4, "home")) return false; return !p.shots.empty(); }
void here(Playing& p) {
    int ms = int(p.ms);
    const size_t was = p.at;
    p.at = films::shot_at(p.shots, ms);
    p.in = float(ms) + (p.ms - std::floor(p.ms));
    if (p.at != was) p.sounded = -1;
}
// The sounds and lines whose moment has come.
void cues(Playing& p) {
    const films::Shot& s = p.shots[p.at];
    if (p.sounded < 0) {
        if (!filmshoot::on()) filmsound::cut();
        else filmshoot::cue("shot", std::to_string(s.number), p.ms - p.in, 1);              // (for mix.py: some beds end with their shot)
        const auto ahead = [](const films::Shot& q) { for (const auto& o : q.sounds) filmsound::ready(o.name); for (const auto& l : q.lines) speech::ready(voice(l)); };
        if (p.at + 1 < p.shots.size()) ahead(p.shots[p.at + 1]);
        ahead(s);
    }
    const int now = int(p.in);
    for (const auto& o : s.sounds) {
        if (o.at <= p.sounded || o.at > now) continue;
        float m[3] = {};
        bool placed = o.p.set && o.p.on.empty();
        if (placed) {                                                     // metres from the eye: right, up, ahead
            const films::View v = films::camera(s, p.in, {});
            const float d[3] = {v.at[0] - v.eye[0], v.at[1] - v.eye[1], v.at[2] - v.eye[2]}, l = (std::max)(1e-3f, std::hypot(d[0], d[2]));
            const float q[3] = {o.p.p[0] - v.eye[0], o.p.p[1] - v.eye[1], o.p.p[2] - v.eye[2]};
            m[0] = (q[0] * d[2] - q[2] * d[0]) / l; m[1] = q[1]; m[2] = (q[0] * d[0] + q[2] * d[2]) / l;
        }
        if (filmshoot::on()) filmshoot::cue(o.music ? "music" : "sound", o.name, p.ms - p.in + float(o.at), o.gain, placed ? m : nullptr);
        else filmsound::play(o.name, o.gain, placed ? m : nullptr, o.music);
    }
    for (size_t i = 0; i < s.lines.size(); ++i) {
        if (s.begin[i] <= p.sounded || s.begin[i] > now) continue;
        if (filmshoot::on()) filmshoot::cue("line", s.lines[i].who, p.ms - p.in + float(s.begin[i]), s.lines[i].thought ? .72f : 1.f, nullptr, s.lines[i].en, s.lasts[i]);
        else p.line = speech::say(voice(s.lines[i]), nullptr, s.lines[i].thought ? speech::Herself : speech::Face);      // a thought: near, dry, three decibels lower
    }
    p.sounded = now;
}
float real_ms() {                                                         // since the last time, no more than a stumble
    LARGE_INTEGER f, n;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&n);
    const double ms = g_last.QuadPart ? double(n.QuadPart - g_last.QuadPart) * 1000. / double(f.QuadPart) : 0.;
    const bool first = !g_last.QuadPart;
    g_last = n;
    if (filmshoot::on()) return first ? 0 : g_live ? 1000.f / 30 : filmshoot::step();       // live: a tick of the game
    return float((std::min)(ms, 120.));
}
void volumes(bool paused) {
    const float words = speech::speaking();
    filmsound::step(paused, sound_volume(false), sound_volume(true), words);
}
void counted(const Playing& p, bool to_the_end) {
    const films::Leaves l = films::leaves(!g_asked, to_the_end);
    if (l.flags) for (const auto& f : p.film.flags) quest_set_flag(f.c_str(), true);
    if (l.seen) cfg_set_int(L"films", key(p.file, L".seen").c_str(), 1);
    if (l.turn) cfg_set_int(L"films", key(p.file, L".turn").c_str(), (kept(p.file, L".turn", 0) + 1) % 5040);
}
bool test_key(float ms) { const int at = g_key_at; return at >= 0 && ms >= float(at) && ms < float(at + g_key_for); }
// What is written over a film: its captions, what is said, the key that leaves it. On the thread that draws.
void words(const films::Shot* s, float ms, float bar, float hint, float held, int w, int h) {
    filmwords::Say q;
    q.korean = quest_in_korean();
    q.bar = bar; q.hint = hint; q.held = held;
    for (const auto& c : s->captions) if (ms >= float(c.at) && ms < float(c.at) + float(c.length)) {
        q.caption = wide(q.korean ? c.ko : c.en);
        q.caption_in = films::clamp01((ms - float(c.at)) / 600) * films::clamp01((float(c.at) + float(c.length) - ms) / 500);
    }
    for (size_t i = 0; i < s->lines.size(); ++i) if (ms >= float(s->begin[i]) && ms < float(s->begin[i] + s->lasts[i])) {
        q.line = wide(q.korean ? s->lines[i].ko : s->lines[i].en);
        q.thought = s->lines[i].thought;
        q.said = (ms - float(s->begin[i])) / float((std::max)(1, s->lasts[i]));
    }
    const filmwords::Sheet* const all = filmwords::draw(q, w, h);
    for (int i = 0; i < filmwords::Parts; ++i) filmgl::sheet(all[i], i, w, h);
}
// ---- the way out (film_play.h): everything here on the thread that draws, which is the game's own
struct Sheet { ULONGLONG from = 0; bool holds = false; float rgb[3] = {}, lifts = 900; } g_sheet;
void lay_sheet(const Playing& p, bool whole_) {
    Sheet q;
    const films::Shot& last = p.shots.back();
    if (whole_ && films::curtain(last, float(last.total), q.rgb) < .9f) return;                         // it ends with a cut
    if (!whole_) q.lifts = 350;                                            // left: out of black, and quickly
    q.from = GetTickCount64();
    q.holds = true;
    g_sheet = q;
}
void coda(const Playing& p) { if (p.film.coda.length > 0) { g_coda = p.film.coda; g_coda_from = GetTickCount64(); } }

// ---- a film of sets: whole pictures of our own
void* gl_proc(const char* name) {
    static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
    PROC p = wgl ? wgl(name) : nullptr;
    const auto n = reinterpret_cast<intptr_t>(p);
    if (n >= -1 && n <= 3) p = GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name);
    return reinterpret_cast<void*>(p);
}
bool installed(const Playing& p) {
    for (const auto& s : p.shots) if (s.set != "kingsmere" && GetFileAttributesW((folder() + L"\\sets\\" + wide(s.set) + L"\\city.trc").c_str()) == INVALID_FILE_ATTRIBUTES) { log("film: %s: the set %s is not here", p.file.c_str(), s.set.c_str()); return false; }
    return true;
}
bool run(Playing& p, bool home) {
    if (!installed(p)) return false;
    std::string why;
    film::Loop loop(home);
    int w = 0, h = 0;
    if (!loop.begin(w, h)) { log("film: %s: no picture can be shown now", p.file.c_str()); return false; }
    if (!filmgl::open(&gl_proc, why)) { log("film: %s: %s", p.file.c_str(), why.c_str()); return false; }
    bool folk = false;
    for (const auto& c : p.cast) folk = folk || c.kind == "person";
    filmstage::motions(p.film.name);
    if (folk && !city::people_ready()) g_lent = city::people_open((std::wstring(module_dir()) + L"\\trr_city").c_str(), &gl_proc, why);
    for (const auto& s : p.shots) filmgl::sky_ahead(s.air.v[films::Air::Hour], s.air.v[films::Air::Cloud], s.air.v[films::Air::Rain]);
    filmstage::quality(filmshoot::wanted() ? 3 : picture_tier());
    filmstage::lara_wears(lara_hd_file());
    filmstage::lara_expedition(lara_hd_file(expedition()));
    // Every set before the first picture: behind that nothing is waited for. The window goes on meanwhile, black.
    {
        static const auto clear = reinterpret_cast<void(WINAPI*)(unsigned)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glClear")));
        static const auto black = reinterpret_cast<void(WINAPI*)(float, float, float, float)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glClearColor")));
        std::set<std::string> sets;
        for (const auto& s : p.shots) {
            if (!sets.insert(s.set).second) continue;
            if (!filmstage::open(s.set, &gl_proc, why)) { log("film: set %s: %s", s.set.c_str(), why.c_str()); filmstage::close(); if (g_lent) { city::people_close(); g_lent = false; } return false; }
            if (!loop.picture()) break;
            if (clear && black) { black(0, 0, 0, 1); clear(0x4000 /*GL_COLOR_BUFFER_BIT*/); }
            loop.show();
        }
    }
    g_on = true;
    g_last = {};
    real_ms();
    stages::menu_step(("film " + p.file + ": its sets are there").c_str());      // (a test's clock from the menu to the house: stages.h)
    filmgl::all_the_time(filmshoot::start(p.file, false));
    log("film: %s: %zu shots, %.1f s, %d x %d", p.file.c_str(), p.shots.size(), p.total * .001, w, h);
    const ULONGLONG began = GetTickCount64();
    unsigned pictures = 0;
    ULONGLONG looked = began;
    keys::tick();
    g_leave.reset();
    bool whole_ = false, failed = false;
    double slow = 0;
    while (loop.picture()) {
        const float ms = real_ms();
        if (loop.paused()) { volumes(true); Sleep(15); continue; }
        if (pictures) p.ms += ms;
        slow = (std::max)(slow, double(ms));
        keys::pump();                                                      // (nobody else reads the pads now)
        const bool held = loop.held() || test_key(p.ms);
        const bool out = g_leave.step(!filmshoot::on(), held || filmwords::leaving(), held || filmwords::touched(), GetTickCount64());
        if (out || (p.film.skip_once && g_leave.pressed())) break;
        if (p.ms >= float(p.total)) { whole_ = true; break; }
        if (GetTickCount64() - looked > 500) {                             // saved again while it runs: go on in it
            looked = GetTickCount64();
            if (changed(p)) { Playing q; if (read(q, p.file, true, g_version)) { q.world = p.world; q.ms = (std::min)(p.ms, float(q.total - 1)); p.shots = q.shots; p.cast = q.cast; p.film = q.film; p.stamp = q.stamp; p.total = q.total; p.ms = q.ms; p.sounded = int(p.in); filmgl::forget(); log("film: %s read again", p.file.c_str()); } else p.stamp = q.stamp; }
        }
        here(p);
        const films::Shot& s = p.shots[p.at];
        if (!filmstage::open(s.set, &gl_proc, why)) { log("film: set %s: %s", s.set.c_str(), why.c_str()); failed = true; break; }
        cues(p);
        volumes(false);
        loop.size(w, h);
        const filmstage::Scene scene{&s, &p.cast, p.in, double(p.ms) * .001 + 20, p.at + 1 < p.shots.size() ? &p.shots[p.at + 1] : nullptr};
        filmstage::Moment now = {};
        {   // the game's air just now, for `air game`
            const auto a = year::now();
            const float v[films::Air::Values] = {year::hour(), weather::cloud(), weather::fog(), weather::wind(), std::atan2(a.from[0], a.from[1]) * 57.29578f, a.cover, weather::rain(), float(year::today()), 0};
            memcpy(now.v, v, sizeof v);
        }
        filmgl::picture(scene, &now, w, h);
        words(&s, p.in, .5f * float(h - (std::min)(h, int(float(w) / filmgl::kShape) & ~1)) / float(h), p.film.skip_once ? 0 : g_leave.hint(), g_leave.held(), w, h);
        loop.show();
        if (!pictures) stages::menu_step(("film " + p.file + ": its first picture").c_str());
        ++pictures;
    }
    filmshoot::finish(float(p.total));
    if (p.line) speech::stop(p.line, 200);
    filmsound::end(whole_ ? 900 : 400);
    const double sec = double(GetTickCount64() - began) * .001;
    log("film: %s: %s after %.1f s, %u pictures (%.0f a second), the longest %.0f ms", p.file.c_str(), whole_ ? "shown whole" : failed ? "broken off" : "left", sec, pictures, pictures / (std::max)(.1, sec), slow);
    filmshoot::way_on(p.file);
    stages::menu_step(("film " + p.file + ": its last picture").c_str());
    const ULONGLONG over = GetTickCount64();
    filmstage::close();
    filmgl::forget();
    if (g_lent) { city::people_close(); g_lent = false; }
    g_on = false;
    counted(p, whole_);
    log("film: %s: put away in %llu ms", p.file.c_str(), GetTickCount64() - over);
    if (!failed) { coda(p); lay_sheet(p, whole_); }
    return !failed;
}

// ---- which film answers which place
struct Answer { const char* place; const char* old; const char* film; };
constexpr Answer kAnswers[] = {{"caves", "CAFE.FMV", "prologue"}, {"mountain_gate", "", "before_caves"}, {"caves", "SNOW.FMV", "before_caves"}, {"wall", "ANCIENT.FMV", "ancient"}, {"wall", "MODERN.FMV", "modern"},
    {"home", "MANSION.FMV", "mansion"}, {"pyramid_end", "END.FMV", "end"}, {"atlantis_end", "PRISON.FMV", "prison"}, {"atlantis", "PYRAMID.FMV", "pyramid"}, {"folly", "LIFT.FMV", "before_folly"}, {"khamoon", "VISION.FMV", "before_khamoon"},
    {"mines", "CANYON.FMV", "before_mines"}, {"study", "", "telephone"}};

// ---- the menu's page
std::vector<std::string> g_list;
struct Known { films::Film film; bool there = false, home = false; };     // home: it plays in the live Home, or one of its versions does
std::vector<Known> g_known;
void list() {                                                             // once, when the mod starts
    for (const auto& n : kNames) {
        std::string text;
        Known k;
        if (!whole(folder() + L"\\" + wide(n) + L".film", text, nullptr)) continue;
        k.film = films::read(text);
        k.there = true;
        for (const auto& s : k.film.shots) k.home = k.home || !s.set.compare(0, 4, "home");
        g_list.push_back(n);
        g_known.push_back(k);
    }
}
int count() { return int(g_list.size()); }
void put(const std::string& en, const std::string& ko, wchar_t* a, wchar_t* b, int n) { wcsncpy_s(a, size_t(n), wide(en).c_str(), _TRUNCATE); wcsncpy_s(b, size_t(n), wide(ko).c_str(), _TRUNCATE); }
bool film_(int i, films::MenuFilm* out) {
    if (i < 0 || i >= count()) return false;
    const auto& k = g_known[size_t(i)].film;
    const auto& name = g_list[size_t(i)];
    put(k.en, k.ko, out->title[0], out->title[1], 64);
    put(k.whenEn, k.whenKo, out->where[0], out->where[1], 96);
    out->shown = kept(name, L"", films::New);
    out->has_own = !k.instead.empty();
    out->versions = int(k.versions.size());
    out->version = kept(name, L".version", -1);
    if (out->version >= out->versions) out->version = -1;
    out->watch = !films::may_watch(kept(name, L".seen", 0) != 0, kept(name, L".open", 0) != 0, cfg_int(L"films", L"open", 0) != 0) ? films::NotSeen : !game_in_level() ? films::NoLevel : on() || quest_scene_on() ? films::Busy :
                 g_known[size_t(i)].home && (!*film_home::place() || !quest_afoot()) ? films::NotHere : films::Ready;     // (begin_ asks again: the menu may stand open for long)
    return true;
}
void version_name(int i, int v, bool ko, wchar_t* out, int n) {
    out[0] = 0;
    if (i < 0 || i >= count()) return;
    const auto& l = g_known[size_t(i)].film.versions;
    if (v >= 0 && v < int(l.size())) wcsncpy_s(out, size_t(n), wide(ko ? l[size_t(v)].ko : l[size_t(v)].en).c_str(), _TRUNCATE);
}
void show(int i, int s) { if (i >= 0 && i < count()) cfg_set_int(L"films", key(g_list[size_t(i)]).c_str(), s); }
void version(int i, int v) { if (i >= 0 && i < count()) cfg_set_int(L"films", key(g_list[size_t(i)], L".version").c_str(), v); }
std::string g_watch;                                                      // asked for in the menu, played at the next tick
void watch(int i) { if (i >= 0 && i < count()) { const std::lock_guard<std::mutex> hold(g_gate); g_watch = g_list[size_t(i)]; } }
const films::MenuSource kSource = {&count, &film_, &version_name, &show, &version, &watch};

std::string chosen(const std::string& name) {                             // the version set in the menu
    const int v = kept(name, L".version", -1);
    for (size_t i = 0; i < g_list.size(); ++i) if (g_list[i] == name && v >= 0 && v < int(g_known[i].film.versions.size())) return g_known[i].film.versions[size_t(v)].id;
    return "";
}
// home: she stands in it now. follows: it is loaded next, and its first tick begins the film.
bool begin_(const std::string& name, bool first, bool home, bool follows) {
    Playing p;
    const std::string v = chosen(name);
    if (!read(p, name, first, v)) return false;
    g_version = v;
    if (!at_home(p)) return run(p, home);
    if (!home && !follows) { log("film: %s plays in the live Home, and that is not here: the old film's turn", name.c_str()); return false; }
    if (!home) { g_wanted = name; return true; }                            // Home's first tick will do
    // Out of the menu it may be asked for anywhere. In another level there is no Home to play in, and while she swims or drives the film would
    // leave her there: under water she would drown before its end.
    if (!g_asked && !cfg_testing() && (!*film_home::place() || !quest_afoot())) {
        hud::tell(quest_in_korean() ? L"\ub77c\ub77c\uc758 \uc9d1\uc5d0\uc11c\ub9cc \ubcfc \uc218 \uc788\uc2b5\ub2c8\ub2e4. \uc9d1\uc5d0\uc11c \ub450 \ubc1c\ub85c \uc120 \ub2e4\uc74c \ub2e4\uc2dc \uace0\ub974\uc138\uc694." : L"It plays at Lara's Home. Stand there on your own two feet and choose it again.");
        return false;
    }
    if (!film_home::begin()) return false;
    {
        const std::lock_guard<std::mutex> hold(g_gate);
        g_now = p;
        filmstage::motions(p.film.name);
        g_stands.clear();
        g_last = {};
        g_leave.reset();
    }
    float lies = -1;
    for (const films::Shot& q : p.shots) if (q.air.lies >= 0) lies = lies < 0 ? q.air.lies : (std::min)(lies, q.air.lies);
    g_lies_over = 0;
    g_lies = lies;
    input_gate_set(GATE_FILM, true);
    g_live = true;
    g_on = true;
    ++g_begun;
    filmshoot::start(name, true);
    log("film: %s: %zu shots, %.1f s, in the live level", name.c_str(), p.shots.size(), p.total * .001);
    return true;
}
// No memory in the middle of it: what it had opened is given back, and the old film plays, or the game goes on. (Whoever asks for a film
// stands in the game's own frames: nothing may be thrown through them.)
bool begin(const std::string& name, bool first, bool home, bool follows = false) {
    bool shown = false;
    if (shortage::spare(shortage::Picture, [&] { shown = begin_(name, first, home, follows); })) return shown;
    log("film: %s is broken off", name.c_str());
    speech::quiet();
    filmshoot::finish(0);
    shortage::spare(shortage::Picture, [] { filmsound::end(200); filmstage::close(); filmgl::forget(); });
    if (g_lent) { city::people_close(); g_lent = false; }
    film_home::end();
    g_on = false;
    return false;
}
}   // namespace

bool on() { return g_on.load(std::memory_order_relaxed); }
void key_at(int at, int length) { g_key_for = length; g_key_at = at; }
bool live() { return g_live.load(std::memory_order_relaxed); }
float snow_at_most() {
    const float lies = g_lies.load(std::memory_order_relaxed);
    const ULONGLONG over = g_lies_over.load(std::memory_order_relaxed);
    if (lies < 0 || !over) return lies;
    const float since = float(GetTickCount64() - over) * .001f;             // she stands in it again: it grows back to what has fallen
    if (since < 2.5f) return lies + since * since * .16f;
    g_lies = -1.f;
    return -1.f;
}
bool came_by_itself() { return g_asked; }
namespace { std::atomic<bool> g_without{false}; }
void without_her(bool yes) { g_without.store(yes, std::memory_order_relaxed); }
bool without_her() { return g_without.load(std::memory_order_relaxed) && live(); }
// `cast lara lara outfit expedition`: dressed for the stages. In the clothes of the house she does not go up the hill: she has on what
// she wears in Caves, the player's choice. What she has put on herself she keeps.
int expedition() {
    constexpr int HOUSE = 2, CLASSIC = 1;
    int o = lara_hd_wears();                                                // (15 to 44: the challenges' rewards, which she keeps on, too)
    if (o < 1 || o == HOUSE) o = images::wears(1);
    return o < 1 || o == HOUSE ? CLASSIC : o;
}
int begun() { return g_begun.load(); }
void open() {
    filmstage::root(folder().c_str());
    std::wstring game = module_dir();
    const size_t cut = game.find_last_of(L"\\/");
    if (cut != std::wstring::npos) game.resize(cut);
    filmstage::game(game.c_str());
    list();
    film::player() = &ask;
    // Home ends under a live film (one of her saves is loaded from the menu, the title): her tick does not come any more, and the game's
    // keys would stay locked.
    level_lifecycle_register([](int, bool exiting) { if (exiting) { stop(); film_live_left(); lara_hd_holds_over(false); lara_hd_braid(true); lara_hd_pack(true); g_lies = -1.f; } });      // (her own things back, too: this Home may be kept and come again)
    filmstage::voices(loudness);
    filmstage::standing([](const films::Shot& s, const std::string& who, float ms, films::Pose& out) {
        out = films::place(s, who, ms);
        const std::lock_guard<std::mutex> hold(g_gate);
        if (who=="book" && out.there) {
            const auto playing=films::playing(s,who,ms);
            const auto anchor=g_stands.find("lara.support");
            if (playing.now && playing.now->clip=="on_face" && anchor!=g_stands.end()) {
                out=anchor->second; out.speed=0; return true;
            }
        }
        const auto i = g_stands.find(who);
        if (i == g_stands.end()) return out.there;
        if (i->second.speed < 0) { out = i->second; out.speed = 0; }         // Lara: as the game has her
        else out.p[1] = i->second.p[1];
        return true;
    });
    if (!g_list.empty()) films::menu_source(&kSource);
    log("film: %zu films of ours", g_list.size());
}
std::atomic<bool> g_auto{false};
void by_itself(bool yes) { g_auto = yes; }
bool answers(const char* place) {
    if (cfg_testing() && !g_auto) return false;
    for (const Answer& a : kAnswers) {
        if (strcmp(a.place, place)) continue;
        const int s = kept(a.film, L"", films::New);
        return s != films::Own && s != films::Neither && std::find(g_list.begin(), g_list.end(), a.film) != g_list.end();
    }
    return false;
}
bool ask(const film::Due& d) {
    if (on()) return false;
    if (cfg_testing() && !strcmp(d.place, "home") && !g_auto) return true;       // a turn of a test begins in the house, not over it: `film auto 1`
    // The story waits for this one's yes: left out or in a test it says no, and the call is played as the quests have it.
    const bool study = !strcmp(d.place, "study");
    if (study && cfg_testing() && !g_auto) return false;
    for (const Answer& a : kAnswers) {
        if (strcmp(a.place, d.place) || strcmp(a.old, d.old)) continue;
        const int s = kept(a.film, L"", films::New);
        if (s == films::Own) return false;
        if (s == films::Neither) return !study;
        if (!d.due && !d.first && strcmp(d.place, "home")) return false;    // a later visit: only films that say so themselves (not yet)
        g_asked = true;
        return begin(a.film, d.first, d.live, !strcmp(d.place, "home"));
    }
    // A film for tests may be asked for by its file's name.
    return false;
}
bool watch_file(const char* name, int turn) {
    std::string text;
    if (!name || !*name || !whole(folder() + L"\\" + wide(name) + L".film", text, nullptr)) return false;
    if (turn >= 0) cfg_set_int(L"films", key(name, L".turn").c_str(), turn);
    const std::lock_guard<std::mutex> hold(g_gate);
    g_watch = name;
    return true;
}
void stop() {
    if (!live()) return;
    g_dark_from = GetTickCount64();                                       // the lens needs half a second to come down behind her: nobody sees it
    std::string name;
    uint32_t line = 0;
    float length = 0;
    { const std::lock_guard<std::mutex> hold(g_gate); name = g_now.file; line = g_now.line; length = float(g_now.total); }
    filmshoot::finish(length);
    if (line) speech::stop(line, 200);
    filmsound::end(400);
    filmshoot::way_on(name);
    film_home::end();
    if (g_lies >= 0) g_lies_over = GetTickCount64();
    g_live = false;
    g_on = false;
    input_gate_set(GATE_FILM, false);
    log("film: %s: over", name.c_str());
}
void tick() {
    if (!live()) {
        std::string w;
        { const std::lock_guard<std::mutex> hold(g_gate); w = g_watch; g_watch.clear(); }
        g_asked = w.empty();
        if (w.empty()) { w = g_wanted; g_wanted.clear(); }
        if (!w.empty() && !begin(w, true, true)) log("film: %s cannot begin", w.c_str());
        if (!live()) return;
    }
    if (*reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) != 0) { stop(); return; }
    film_home::tick();
    hud::film();
    const float ms = real_ms();
    const bool still = menu_is_open() || map_is_open();
    bool over = false, whole_ = false;
    {
        const std::lock_guard<std::mutex> hold(g_gate);
        Playing& p = g_now;
        if (!still) p.ms += ms;
        const bool held = test_key(p.ms);
        const bool out = g_leave.step(!still && !filmshoot::on() && (game_focused() || held), held || filmwords::leaving(), held || filmwords::touched(), GetTickCount64());
        whole_ = p.ms >= float(p.total);
        over = whole_ || out || (p.film.skip_once && g_leave.pressed());
        if (!over) {
            static ULONGLONG looked = 0;
            if (GetTickCount64() - looked > 500) {
                looked = GetTickCount64();
                if (changed(p)) { Playing q; if (read(q, p.file, true, g_version)) { q.ms = (std::min)(p.ms, float(q.total - 1)); q.sounded = int(p.in); g_now = q; log("film: %s read again", q.file.c_str()); } else p.stamp = q.stamp; }
            }
            here(g_now);
            cues(g_now);
        }
    }
    volumes(still);
    if (!over) return;
    counted(g_now, whole_);
    coda(g_now);
    stop();
}
bool ends(films::Mark& out) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (g_now.film.stays) out = g_now.film.stay;
    return g_now.film.stays;
}
bool shot(films::Shot& out, float& ms) {
    if (!live()) return false;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (g_now.shots.empty()) return false;
    out = g_now.shots[g_now.at];
    ms = g_now.in;
    return true;
}
bool cast(std::vector<films::Cast>& out) {
    if (!live()) return false;
    const std::lock_guard<std::mutex> hold(g_gate);
    out = g_now.cast;
    return true;
}
void stands(const std::string& who, const films::Pose& p) { const std::lock_guard<std::mutex> hold(g_gate); g_stands[who] = p; }
films::Pose where(const films::Shot& s, const std::string& who, float ms) {
    const std::lock_guard<std::mutex> hold(g_gate);
    const auto i = g_stands.find(who);
    return i != g_stands.end() ? i->second : films::place(s, who, ms);
}
std::vector<Print> g_prints;
void print(const Print& p) { const std::lock_guard<std::mutex> hold(g_gate); if (g_prints.size() < 256) g_prints.push_back(p); }
bool take_print(Print& p) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (g_prints.empty()) return false;
    p = g_prints.back();
    g_prints.pop_back();
    return true;
}
// The depth for the focus is taken when all that has one is drawn: the level, what is ours, a flask in her hand, and the house's telephone.
namespace { int g_deep[2] = {}; }
void house_drawn() {
    if (g_deep[0] > 0 && live()) filmgl::keep_depth(g_deep[0], g_deep[1]);
    g_deep[0] = 0;
}
// The engine shows a moment between its last two ticks: so do we.
void picture(const city::View& v) {
    if (!live()) return;
    std::string why;
    static bool tried = false;
    if (!filmgl::open(&gl_proc, why)) { if (!tried) log("film: %s", why.c_str()); tried = true; return; }
    films::Shot s;
    std::vector<films::Cast> all;
    float ms = 0;
    if (!shot(s, ms) || !cast(all)) return;
    const bool sharp = std::any_of(s.cams.begin(), s.cams.end(), [](const films::Cam& c) { return c.focus[0] > 0; });
    const bool wet = s.pane[0] > 0 || s.pane[1] > 0;
    bool any = wet || s.slit.on || !s.fx.empty() || !s.ropes.empty() || !s.crowds.empty() || sharp;
    for (auto i = all.begin(); i != all.end();) if (i->kind == "lara") i = all.erase(i); else { any = true; ++i; }        // she is the game's own
    if (!any) return;
    const float part = (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f));
    ms = (std::max)(0.f, ms - (1 - part) * 33.3f);
    const filmstage::Scene scene{&s, &all, ms, v.seconds};
    filmstage::draw_live(scene, v, &gl_proc);
    if (wet || sharp || s.slit.on) { g_deep[0] = v.width; g_deep[1] = v.height; }
}
void colours(int w, int h) {
    static bool was = false;                                              // behind a live film its pictures go back, on the thread that has the card
    if (!live() && was) filmgl::forget();
    was = live();
    if (!was) return;
    std::string why;
    films::Shot s;
    float ms = 0;
    std::vector<films::Cast> all;
    if (live() && filmgl::open(&gl_proc, why) && shot(s, ms) && cast(all)) filmgl::regrade({&s, &all, ms, 0, nullptr}, w, h, weather::snow());
}
bool sheet() { return g_sheet.from != 0 && !on(); }
void lift(int w, int h, bool level) {
    const ULONGLONG now = GetTickCount64();
    if (g_sheet.holds && level) {
        log("film: the level's first picture stands %llu ms after the film's last", now - g_sheet.from);
        stages::menu_step("the level's first picture, under the film's last colour");
        g_sheet.holds = false;
        g_sheet.from = now;
    }
    const float ms = float(now - g_sheet.from), k = g_sheet.holds ? 1.f : 1 - films::eased((ms - 120) / g_sheet.lifts, films::Both);
    std::string why;
    if ((g_sheet.holds && ms > 30000) || k <= 0 || !filmgl::open(&gl_proc, why)) { g_sheet.from = 0; return; }
    filmgl::veil(g_sheet.rgb, k, 0, 1, w, h);
}
void overlay(int w, int h) {
    std::string why;
    if (const ULONGLONG from = g_dark_from.load(); from && !live()) {
        const float ms = float(GetTickCount64() - from), black[3] = {}, k = 1 - films::eased((ms - 480) / 420, films::Both);
        if (ms > 900) g_dark_from = 0;
        else if (filmgl::open(&gl_proc, why)) filmgl::veil(black, ms < 480 ? 1.f : k, 0, 1, w, h);
    }
    if (g_coda_from && !live()) {                                         // the words over what follows
        const float ms = float(GetTickCount64() - g_coda_from);
        if (ms > float(g_coda.at + g_coda.length)) g_coda_from = 0;
        else if (ms >= float(g_coda.at) && filmgl::open(&gl_proc, why)) {
            films::Shot after;
            after.captions = {g_coda};
            words(&after, ms, 0, 0, 0, w, h);
        }
    }
    if (!live() || !filmgl::open(&gl_proc, why)) return;
    films::Shot s;
    float ms = 0;
    if (!shot(s, ms)) return;
    float rgb[3] = {};
    const float k = films::curtain(s, ms, rgb);
    if (k > 0) filmgl::veil(rgb, k, 0, 1, w, h);
    const float black[3] = {}, bar = (std::max)(0.f, .5f * (1.f - float(w) / 2.37f / float(h)));
    if (bar > .004f) { filmgl::veil(black, 1, 0, bar, w, h); filmgl::veil(black, 1, 1 - bar, 1, w, h); }
    float hint = 0, held = 0;
    { const std::lock_guard<std::mutex> hold(g_gate); if (!g_now.film.skip_once) { hint = g_leave.hint(); held = g_leave.held(); } }
    words(&s, ms, bar > .004f ? bar : 0, hint, held, w, h);
}
int ahead(void* (*gl)(const char*)) { return filmgl::ahead(gl); }
std::string story() {
    if (!on()) return "no film";
    const std::lock_guard<std::mutex> hold(g_gate);
    char t[120];
    sprintf_s(t, "%s: shot %d, %.0f ms", g_now.file.c_str(), g_now.shots.empty() ? 0 : g_now.shots[g_now.at].number, g_now.in);
    return t;
}
} }
