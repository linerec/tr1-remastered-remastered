// The streets of Kingsmere with everybody in them who is there, their minds on, without the game: to watch what they do.
//   mindview CITY MINDS WIDTH HEIGHT SCRIPT OUT       CITY has city.trc/.tex and people.trp/.tex, MINDS citizens.dat and minds.dat
// SCRIPT, a command a line:
//   day N | hour H            days since 29 March; the clock (twenty minutes to a real one)
//   at U V HEIGHT YAW PITCH [FOV]      the eye: blocks, metres over the ground there, degrees, yaw 0 looks north
//   lara U V                  where she stands, else where the eye is
//   run SECONDS               they go on, unseen
//   shot NAME | film NAME SECONDS
//   show 0|1|2 | lang en|ko   "show minds"
//   deed KIND [METRES]        she does it, to the nearest one within so many metres (minds_deeds.txt)
//   find CARD SECONDS [AWAY]  goes on until somebody plays that card within 60 m, and puts the eye before him
//   watch AWAY                the eye before whoever was found, again
//   sheet NAME SECONDS N      N pictures of him, so many seconds apart
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/city_citizens.h"
#include "../src/city_gl.h"
#include "../src/city_mind.h"
#include "../src/city_mind_show.h"
#include "../src/city_moves.h"
#include "../src/city_data.h"
#include "../src/city_traffic.h"
#include "../src/year_air.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")

namespace trmod { void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); fflush(stdout); } }
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
namespace {
void* load(const char* n) {
    void* p = reinterpret_cast<void*>(wglGetProcAddress(n));
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n));
    return p;
}
template<class F> F get(const char* n) { return reinterpret_cast<F>(load(n)); }
constexpr float kM = 434;

void look(city::View& v, const float* eye, float yaw, float pitch, float hour, float fov, int W, int H) {      // eye: city units, y up
    const float D = 3.14159265f / 180.f, cy = cosf(yaw * D), sy = sinf(yaw * D), cp = cosf(pitch * D), sp = sinf(pitch * D);
    const float f[3] = {sy * cp, -sp, cy * cp}, r[3] = {cy, 0, -sy}, up[3] = {-sy * sp, -cp, -cy * sp};
    for (int k = 0; k < 3; ++k) { v.rows[k] = r[k]; v.rows[4 + k] = up[k]; v.rows[8 + k] = -f[k]; }
    v.rows[3] = eye[0]; v.rows[7] = -eye[1]; v.rows[11] = eye[2];
    memset(v.proj, 0, sizeof v.proj);
    const float t = 1.f / tanf(fov * .5f * D), zn = 32.f, zf = 1.2e6f;
    v.proj[0] = t * H / W; v.proj[5] = t; v.proj[10] = -(zf + zn) / (zf - zn); v.proj[11] = -1; v.proj[14] = -2 * zf * zn / (zf - zn);
    v.width = W; v.height = H;
    const auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    const float q = hour < 12 ? (8.f - hour) / 3.5f : (hour - 17.f) / 4.f;
    v.night = ease(q); v.amber = ease(q / .51f) * (1 - ease((q - .51f) / .4f)); v.lamps = ease((q - .39f) / .29f); v.hour = hour;
    const float day[3] = {.50f, .62f, .76f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k) v.mist[k] = (day[k] * (1 - v.night) + dark[k] * v.night) * (1 - .55f * v.amber) + .55f * v.amber * dusk[k] * (1 - v.night * .7f);
    v.mist[3] = 1; v.clear = 900000.f; v.reach = 1.1e6f;
}
city::Act act_of(const walkers::Walker& w) {               // as city_life.cpp
    using namespace city;
    switch (w.doing) {
    case walkers::Walk: case walkers::Board: return w.extra & walkers::Bag ? ActShop : ActWalk;
    case walkers::Hurry: return ActHurry;
    case walkers::Run: return w.mood == walkers::Scared ? ActFlee : ActRun;
    case walkers::WaitKerb: case walkers::Queue: return ActWait;
    case walkers::Sit: return w.with >= 0 ? ActSitTalk : w.look % 5 == 0 ? ActSitRead : ActSit;
    case walkers::Lie: return ActSit;
    case walkers::Lean: return ActLean;
    case walkers::Talk: return w.look & 1 ? ActTalk : ActListen;
    case walkers::Browse: return ActBrowse;
    case walkers::Call: return ActPhone;
    case walkers::Gape: return ActLookUp;
    case walkers::Cower: return ActCower;
    default: return ActStand;
    }
}
struct Town {
    citizens::Citizens book;
    city::File file;
    traffic::Net net;
    traffic::Traffic cars;
    walkers::Walkers folk;
    double minute = 0, seconds = 40;
    int day = 19;
    float hour = 12.5f, eye[3] = {}, yaw = 0, pitch = 0, fov = 60, lara[2] = {};
    bool placed = false;
    minds::Now now;
    std::vector<float> gone, since;
    std::vector<uint32_t> whose;
    std::vector<uint8_t> act, manner, was, was_manner;
    std::vector<city::Person> shown;
    std::vector<mindshow::Tag> tags;
    int level = 0, found = -1;
    bool ko = false;
} t;
void step() {
    const int doy = citizens::day_of_year(t.day);
    t.minute += 1 / 90.;
    t.hour = float(std::fmod(t.minute, 1440.) / 60);
    const auto air = year::air(doy, t.hour);
    const auto sun = year::sun_hours(doy);
    walkers::Scene p;
    p.x = t.lara[0]; p.z = t.lara[1];
    p.hour = t.hour; p.day = (t.day + 6) % 7; p.plan = citizens::day_plan(t.day); p.rain = air.rain; p.minute = t.minute;
    auto& n = t.now;
    n.minute = t.minute; n.seconds += 1 / 30.;
    n.x = t.lara[0]; n.z = t.lara[1]; n.y = t.net.height(n.x, n.z);
    n.ex = t.eye[0]; n.ez = t.eye[2]; n.lx = std::sin(t.yaw * .0174533f); n.lz = std::cos(t.yaw * .0174533f);
    n.rain = air.rain; n.snow = air.snow; n.fog = air.fog; n.wind = air.wind;
    const auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    n.dark = 1 - ease((t.hour - sun.rise + .5f) / .8f) * ease((sun.set + .6f - t.hour) / .8f);
    traffic::Scene c;
    c.x = p.x; c.z = p.z; c.hour = t.hour;
    t.cars.step(c);
    minds::step(n);
    t.folk.step(p, t.cars);
    const size_t slots = size_t(t.folk.size());
    if (t.gone.size() != slots) { t.gone.assign(slots, 0.f); t.since.assign(slots, 9.f); t.whose.assign(slots, ~0u); t.act.assign(slots, 0); t.manner.assign(slots, 0); t.was = t.act; t.was_manner = t.act; }
    std::vector<city::Person>& out = t.shown;
    out.clear();
    for (size_t i = 0; i < slots; ++i) {
        const auto& w = t.folk[int(i)];
        if (w.doing == walkers::Away) { t.whose[i] = ~0u; continue; }
        city::PersonState s = {};
        s.flags = uint8_t(w.extra & walkers::Umbrella ? city::PersonUmbrella : 0);
        mindshow::dress(int(i), w, act_of(w), n.seconds, n, s);
        if (s.act == city::ActShop) s.flags |= city::PersonBags;
        if (t.whose[i] != w.id) { t.whose[i] = w.id; t.gone[i] = float(w.id % 100) * .13f; t.act[i] = t.was[i] = s.act; t.manner[i] = t.was_manner[i] = s.manner; t.since[i] = 9; }
        if (t.act[i] != s.act || t.manner[i] != s.manner) { t.was[i] = t.act[i]; t.was_manner[i] = t.manner[i]; t.act[i] = s.act; t.manner[i] = s.manner; t.since[i] = 0; }
        city::Person q = {};
        const auto put = [&](city::PersonState& o, const walkers::Pose& at) { o = s; o.p[0] = at.x; o.p[1] = at.y; o.p[2] = at.z; o.yaw = at.yaw; o.walked = t.gone[i]; o.since = t.since[i]; };
        put(q.was, w.was);
        t.gone[i] += std::hypot(w.now.x - w.was.x, w.now.z - w.was.z) / kM;
        t.since[i] += 1 / 30.f;
        put(q.now, w.now);
        q.before = t.was[i];
        q.before_manner = t.was_manner[i];
        q.look = uint16_t(city::people_look(t.book.look(w.id, w.purpose == walkers::ToWork || w.purpose == walkers::ToSchool), w.look));
        if (out.size() < city::kPeople) out.push_back(q);
    }
}
void before_him(float away) {                              // the eye a few steps from him, a little to the side, at the height of a face
    if (t.found < 0) return;
    const auto& w = t.folk[t.found];
    float best = -1;
    for (int k = 0; k < 9; ++k) {                          // where nothing stands between
        const float a = w.now.yaw + (k & 1 ? -1.f : 1.f) * (.55f + .32f * float(k / 2)), x = w.now.x + std::sin(a) * away * kM, z = w.now.z + std::cos(a) * away * kM;
        const int lies = t.net.lies(x, z);
        const float good = (t.net.sees(x, z, w.now.x, w.now.z) ? 10.f : 0.f) + (lies >= 0 && !(lies & 16) ? 5.f : 0.f) - float(k) * .3f;
        if (good <= best) continue;
        best = good;
        t.eye[0] = x; t.eye[2] = z; t.eye[1] = t.net.height(x, z) + 1.75f * kM;
        t.yaw = std::atan2(w.now.x - x, w.now.z - z) * 57.29578f;
        t.pitch = -5;
    }
}
}

int wmain(int argc, wchar_t** a) {
    if (argc < 7) { puts("mindview CITY MINDS WIDTH HEIGHT SCRIPT OUT"); return 2; }
    const int W = _wtoi(a[3]), H = _wtoi(a[4]);
    std::string why;
    if (!t.book.load((std::wstring(a[2]) + L"\\citizens.dat").c_str()) || !t.file.load((std::wstring(a[1]) + L"\\city.trc").c_str(), why) || !t.net.bind(t.file, why)) { printf("no town: %s\n", why.c_str()); return 1; }
    traffic::Settings cs;
    cs.standing = 0;
    t.cars.start(t.net, cs);
    walkers::Settings ws;
    t.folk.start(t.net, ws, &t.book);
    minds::World world;
    world.book = &t.book; world.net = &t.net; world.folk = &t.folk;
    if (!minds::open(a[2], world)) { puts("no minds"); return 1; }
    t.folk.think_with({&minds::move, &minds::where_is, &minds::called, &minds::altered, &minds::shunned});

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"mindview"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    const HWND win = CreateWindowW(L"mindview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    const HDC dc = GetDC(win);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    const HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (const auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB"))) if (const HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);
    const auto gen = get<void(__stdcall*)(int, unsigned*)>("glGenFramebuffers"), genr = get<void(__stdcall*)(int, unsigned*)>("glGenRenderbuffers");
    const auto bindr = get<void(__stdcall*)(unsigned, unsigned)>("glBindRenderbuffer"), bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    const auto stor = get<void(__stdcall*)(unsigned, unsigned, int, int)>("glRenderbufferStorage");
    const auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, unsigned)>("glFramebufferRenderbuffer");
    const auto clearc = get<void(__stdcall*)(float, float, float, float)>("glClearColor");
    const auto clear = get<void(__stdcall*)(unsigned)>("glClear"), en = get<void(__stdcall*)(unsigned)>("glEnable");
    const auto view = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    const auto read = get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    const auto finish = get<void(__stdcall*)()>("glFinish");
    unsigned fb, rb[2];
    gen(1, &fb); genr(2, rb);
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, W, H);
    bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, W, H);
    bindf(0x8D40, fb);
    att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);
    en(0x8DB9);
    view(0, 0, W, H);
    if (!city::open(a[1], load, why)) { printf("not opened: %s\n", why.c_str()); return 1; }
    if (!city::people_open(a[1], load, why)) printf("no people: %s\n", why.c_str());
    if (!machgl::open(load, why)) printf("no pictures: %s\n", why.c_str());
    city::place(0, 0, 0);
    bindf(0x8D40, fb); view(0, 0, W, H);

    std::vector<unsigned char> px(size_t(W) * H * 4);
    const auto frame = [&]() {
        city::View v;
        look(v, t.eye, t.yaw, t.pitch, t.hour, t.fov, W, H);
        const auto air = year::air(citizens::day_of_year(t.day), t.hour);
        v.day = citizens::day_of_year(t.day); v.rain = air.rain; v.wet = air.wet; v.snow = air.cover; v.cloud = air.cloud;
        clearc(v.mist[0], v.mist[1], v.mist[2], 1); clear(0x4100);
        t.seconds += 1 / 30.;
        v.seconds = t.seconds;
        city::people(t.shown.data(), unsigned(t.shown.size()), 1);
        static std::vector<city::Moving> loose;
        loose.clear();
        city::moves_draw(loose, {v.seconds, v.hour, 0, v.rows[3], v.rows[11]});
        city::move(loose.data(), unsigned(loose.size()));
        city::draw(v);
        if (t.level) {
            mindshow::gather(t.folk, t.now, world, t.eye[1], t.level, t.ko, t.tags);
            static std::vector<machgl::Sprite> pictures;
            pictures.clear();
            const double base[3] = {};
            mindshow::probe(t.tags, v.rows, v.proj, base, 1, W, H);
            mindshow::sprites(t.tags, t.level, t.ko, v.rows, v.proj, base, 1, W, H, t.seconds, pictures);
            machgl::overlay(pictures, W, H);
        }
        finish();
    };
    const auto here = [&]() { if (!t.placed) { t.lara[0] = t.eye[0]; t.lara[1] = t.eye[2]; } };
    FILE* in = nullptr;
    if (_wfopen_s(&in, a[5], L"r") || !in) { puts("no script"); return 1; }
    char line[400];
    t.minute = t.day * 1440. + t.hour * 60;
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string op, name;
        if (!(s >> op) || op[0] == '#') continue;
        if (op == "day") { s >> t.day; t.minute = t.day * 1440. + t.hour * 60; }
        else if (op == "hour") { s >> t.hour; t.minute = t.day * 1440. + t.hour * 60; }
        else if (op == "at") {
            float u = 0, v = 0, h = 1.7f;
            s >> u >> v >> h >> t.yaw >> t.pitch >> t.fov;
            t.eye[0] = u * 1024; t.eye[2] = v * 1024; t.eye[1] = t.net.height(t.eye[0], t.eye[2]) + h * kM;
            here();
        } else if (op == "lara") { float u = 0, v = 0; s >> u >> v; t.lara[0] = u * 1024; t.lara[1] = v * 1024; t.placed = true; }
        else if (op == "show") s >> t.level;
        else if (op == "lang") { s >> name; t.ko = name == "ko"; }
        else if (op == "run") { double n = 0; s >> n; for (int i = 0; i < int(n * 30); ++i) step(); }
        else if (op == "meet") {                          // meet 1..8: the nearest whom it suits recognises her
            int how = 1;
            s >> how;
            t.found = -1;
            for (float reach = 3; reach < 16 && t.found < 0; reach += 1)
                for (int i = 0; i < t.folk.size() && t.found < 0; ++i) { const auto& w = t.folk[i]; if (w.doing != walkers::Away && std::hypot(w.now.x - t.lara[0], w.now.z - t.lara[1]) < reach * kM && minds::recognises(i, uint8_t(how))) t.found = i; }
            step();
            printf("meet %d: %s\n", how, t.found < 0 ? "nobody" : minds::card_name(t.folk[t.found].card));
        } else if (op == "deed") {
            float reach = 6;
            s >> name >> reach;
            int best = -1;
            for (int i = 0; i < t.folk.size(); ++i) { const auto& w = t.folk[i]; const float d = std::hypot(w.now.x - t.lara[0], w.now.z - t.lara[1]) / kM; if (w.doing != walkers::Away && d < reach) { reach = d; best = i; } }
            for (int k = 1; k < minds::DeedKinds; ++k) if (name == minds::deed_name(uint8_t(k)))
                minds::deed({minds::kLara, best < 0 ? minds::kNobody : minds::as_who(t.folk[best].id), uint8_t(k), t.lara[0], t.lara[1], t.minute, 0});
            t.found = best;
        } else if (op == "find") {
            double n = 60; float away = 3.4f;
            s >> name >> n >> away;
            t.found = -1;
            for (int i = 0; i < int(n * 30) && t.found < 0; ++i) {
                step();
                for (int k = 0; k < t.folk.size() && t.found < 0; ++k) { const auto& w = t.folk[k]; if (w.doing != walkers::Away && name == minds::card_name(w.card) && std::hypot(w.now.x - t.lara[0], w.now.z - t.lara[1]) < 60 * kM && w.act != minds::kActNone) t.found = k; }
            }
            if (t.found < 0) { printf("%s: nobody does it\n", name.c_str()); continue; }
            for (int i = 0; i < 24; ++i) step();           // well into it
            before_him(away);
            const auto& w = t.folk[t.found];
            printf("%s: k%05u at %.1f %.1f, act %d manner %d\n", name.c_str(), w.id, w.now.x / 1024, w.now.z / 1024, w.act, w.manner);
        } else if (op == "sheet") {                        // sheet CARD SECONDS N: a picture every so many seconds of what follows
            float every = 1; int n = 4;
            s >> name >> every >> n;
            if (t.found < 0) continue;
            for (int k = 0; k < n; ++k) {
                for (int i = 0; i < int(every * 30); ++i) step();
                before_him(3.6f);
                for (int i = 0; i < 4; ++i) frame();
                read(0, 0, W, H, 0x80E1, 0x1401, px.data());
                wchar_t path[500];
                swprintf_s(path, L"%ls\\%hs_%d.bmp", a[6], name.c_str(), k);
                FILE* o = nullptr;
                if (!_wfopen_s(&o, path, L"wb") && o) {
                    BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + px.size()), 0, 0, 54};
                    BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(px.size())};
                    fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
                }
            }
        } else if (op == "watch") { float away = 3.4f; s >> away; before_him(away); }
        else if (op == "shot") {
            s >> name;
            for (int i = 0; i < (t.level ? 34 : 6); ++i) { if (i > 2) step(); frame(); }       // the words come softly
            read(0, 0, W, H, 0x80E1, 0x1401, px.data());
            wchar_t path[500];
            swprintf_s(path, L"%ls\\%hs.bmp", a[6], name.c_str());
            FILE* o = nullptr;
            if (!_wfopen_s(&o, path, L"wb") && o) {
                BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + px.size()), 0, 0, 54};
                BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(px.size())};
                fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
            }
            printf("%s\n", name.c_str());
        } else if (op == "film") {
            double n = 10;
            s >> name >> n;
            char cmd[900];
            sprintf_s(cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s %dx%d -r 30 -i - -vf vflip -c:v libx264 -crf 18 -pix_fmt yuv420p \"%ls\\%s.mp4\"", W, H, a[6], name.c_str());
            FILE* pipe = _popen(cmd, "wb");
            for (int i = 0; pipe && i < int(n * 30); ++i) { step(); frame(); read(0, 0, W, H, 0x80E1, 0x1401, px.data()); fwrite(px.data(), 1, px.size(), pipe); }
            if (pipe) _pclose(pipe);
            printf("%s filmed\n", name.c_str());
        } else printf("? %s", line);
        fflush(stdout);
    }
    fclose(in);
    city::close();
    return 0;
}
