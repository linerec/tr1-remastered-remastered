// Pictures of the city on a day of 1997, without the game.
//   yearview FOLDER GAME_1 WIDTH HEIGHT SCENES.txt OUT_DIR
// SCENES: NAME M/D HOUR u v height yaw pitch fov [key=value ...]      one a line; u v in blocks from the city's corner, yaw 0
// looks north, the height in metres from the ground there.
//         NAME M/D HOUR room ex ey ez tx ty tz fov [...]              the lodging, in its own axes
// Keys: run=S (seconds that go by before the picture), ko, tear=S (the calendar's page), alarm=H, say=..., roar
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/city_gl.h"
#include "../src/city_moves.h"
#include "../src/city_people.h"
#include "../src/machine_places.h"
#include "../src/machine_show.h"
#include "../src/weather.h"
#include "../src/year.h"
#ifdef YEAR_SHOW
#include "../src/year_places.h"
#include "../src/city_fame.h"
#include "../src/year_show.h"
#endif
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")
namespace trmod {
uint8_t* g_base = nullptr;
void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); fflush(stdout); }
bool cfg_testing() { return true; }
int cfg_int(const wchar_t*, const wchar_t*, int def) { return def; }
void cfg_set_int(const wchar_t*, const wchar_t*, int) {}
namespace city { Stats count(); struct CarPose; bool life_pose(int, CarPose&) { return false; } }
}
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
using kit::V3;
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template <class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }
static void look(city::View& v, const double* e, V3 f, float fov, int W, int H) {
    const float D = 3.14159265f / 180.f;
    const V3 l = kit::unit({f.x, -f.y, f.z}), r = kit::unit(kit::cross(l, {0, -1, 0})), u = kit::cross(r, l);    // level axes, y down
    const V3 row[3] = {r, u, l * -1.f};
    for (int i = 0; i < 3; ++i) { v.rows[4 * i] = row[i].x; v.rows[4 * i + 1] = row[i].y; v.rows[4 * i + 2] = row[i].z; }
    v.rows[3] = float(e[0]); v.rows[7] = float(-e[1]); v.rows[11] = float(e[2]);
    memset(v.proj, 0, sizeof v.proj);
    const float t = 1.f / tanf(fov * .5f * D), zn = 20.f, zf = 1.2e6f;
    v.proj[0] = t * H / W; v.proj[5] = t; v.proj[10] = -(zf + zn) / (zf - zn); v.proj[11] = -1; v.proj[14] = -2 * zf * zn / (zf - zn);
    v.width = W; v.height = H;
}
// The light as city_pass.inl has it, near enough: the game's sky is not here.
namespace trmod { namespace cityphys {                       // nothing is knocked over here
bool ready() { return false; }
bool where(int, float[3], float[4]) { return false; }
bool take(int) { return false; }
int strays(int*, int) { return 0; }
void put(int, const float[3], const float[4]) {}
} }
static void air(city::View& v) {
    const int ticks = daylight::clock_ticks().load();
    const auto l = year::light(ticks);
    const auto a = year::now();
    v.night = l.night; v.amber = l.amber; v.lamps = l.lamps; v.hour = l.hour;
    v.day = year::today();
    v.rain = a.rain; v.wet = a.wet; v.snow = a.cover;
    v.cloud = a.cloud; v.fog = a.fog; v.wind = a.wind; v.from[0] = a.from[0]; v.from[1] = a.from[1];
    const float ov = (std::max)(a.rain > .02f ? 1.f : 0.f, year::ease((a.cloud - .38f) / .54f));
    const float day[3] = {.50f, .62f, .76f}, grey[3] = {.56f, .58f, .60f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k) {
        const float d = day[k] * (1 - ov) + grey[k] * ov, amber = .55f * v.amber * (1 - .8f * ov);
        v.mist[k] = (d * (1 - v.night) + dark[k] * v.night) * (1 - amber) + amber * dusk[k] * (1 - v.night * .7f);
    }
    v.mist[3] = 1; v.clear = 900000.f; v.reach = 1.1e6f;
    // As home_sky.inl has it, without its baked air.
    v.fret = a.fret; v.haze[3] = a.low;
    v.fog *= year::in_fret(a.fret, (v.rows[3] + 0) / 1024.f);
    v.clear = (std::min)(v.clear, year::sees(v.fog) * 434.f / 3);
    const float k = year::ease(v.fog / .22f), glow = v.fog * l.lamps * l.night, light = .50f * (1 - v.night) * (1 - .35f * v.amber) + .008f;
    const float own[3] = {light * (.965f + .10f * v.amber) + .06f * glow, light + .031f * glow, light * (1.03f - .13f * v.amber) + .011f * glow};
    for (int i = 0; i < 3; ++i) { v.haze[i] = own[i]; v.mist[i] += (own[i] - v.mist[i]) * k; }
}
int wmain(int argc, wchar_t** a) {
    if (argc < 7) { puts("yearview FOLDER GAME_1 WIDTH HEIGHT SCENES.txt OUT_DIR"); return 2; }
    const int W = _wtoi(a[3]), H = _wtoi(a[4]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"yearview"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"yearview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB")))
        if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);
    auto gen = get<void(__stdcall*)(int, unsigned*)>("glGenFramebuffers");
    auto genr = get<void(__stdcall*)(int, unsigned*)>("glGenRenderbuffers");
    auto bindr = get<void(__stdcall*)(unsigned, unsigned)>("glBindRenderbuffer");
    auto stor = get<void(__stdcall*)(unsigned, unsigned, int, int)>("glRenderbufferStorage");
    auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, unsigned)>("glFramebufferRenderbuffer");
    auto bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    auto clearc = get<void(__stdcall*)(float, float, float, float)>("glClearColor");
    auto clear = get<void(__stdcall*)(unsigned)>("glClear");
    auto view = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    auto en = get<void(__stdcall*)(unsigned)>("glEnable");
    auto read = get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    auto finish = get<void(__stdcall*)()>("glFinish");
    auto err = get<unsigned(__stdcall*)()>("glGetError");
    unsigned fb, rb[2];
    gen(1, &fb); genr(2, rb);
    const int S = 2, WW = W * S, HH = H * S;                  // twice the size: the game smooths its picture, here the halving does
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, WW, HH); bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, WW, HH);
    bindf(0x8D40, fb); att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);
    en(0x8DB9);
    std::string why;
    if (!city::open(a[1], load, why)) { printf("no city: %s\n", why.c_str()); return 1; }
    city::place(0, 0, 0);
    if (!show::open(load, a[2], why)) { printf("no machines: %s\n", why.c_str()); return 1; }
    if (!city::people_open(a[1], load, why)) printf("no people: %s\n", why.c_str());
    const auto found = places::find();
#ifdef YEAR_SHOW
    if (!yearshow::open(load, why)) { printf("no year: %s\n", why.c_str()); return 1; }
#endif
    FILE* in = nullptr;
    if (_wfopen_s(&in, a[5], L"r") || !in) { puts("no scenes"); return 1; }
    char line[1200];
    std::vector<unsigned char> px(size_t(WW) * HH * 4), half(size_t(W) * H * 4);
    double seconds = 100;
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string name, date, first;
        double hour = 12, u, m[7] = {};
        if (!(s >> name) || name[0] == '#') continue;
        if (!(s >> date >> hour >> first)) { printf("bad line %s", line); continue; }
        const bool room = first == "room";
        std::string event;
        int nth = 0;
        if (first[0] == '#') { event = first.substr(1); nth = -1; }        // #SIGN: before the shop with that sign nearest to the market place
        if (first[0] == '%' || first[0] == '=') { event = first.substr(0, 1); nth = atoi(first.c_str() + 1); }          // %N: before a thing with a label
        if (first[0] == '@') { event = first.substr(1); const size_t c = event.find(':'); if (c != std::string::npos) { nth = atoi(event.c_str() + c + 1); event.resize(c); } }
        const bool in_museum = first == "in";                // in ex ey ez tx ty tz fov: within the toll house, its own axes
        if (in_museum) event = "in";
        const int need = room || in_museum ? 7 : 5;                       // @EVENT[:N] distance height yaw pitch fov: from so many metres before it
        u = room || !event.empty() ? 0 : atof(first.c_str());
        for (int i = 0; i < need; ++i) s >> m[i];
        std::map<std::string, std::string> k;
        std::string q;
        while (s >> q) { const size_t eq = q.find('='); k[q.substr(0, eq)] = eq == std::string::npos ? "1" : q.substr(eq + 1); }
        const auto num = [&](const char* n, double d) { return k.count(n) ? atof(k[n].c_str()) : d; };
        int mo = 1, da = 1;
        sscanf_s(date.c_str(), "%d/%d", &mo, &da);
        const int day = almanac::day_of(mo, da), from = (day - 87 + 365) % 365;
        daylight::publish(int((from * 1440 + hour * 60 - 480) * 90) + (from ? 0 : 0));
        city::View v;
        double e[3];
        if (room) {
            const kit::Mat f = show::frame(found.room);
            const V3 at = f({float(m[0]), float(m[1]), float(m[2])}), to = f({float(m[3]), float(m[4]), float(m[5])});
            e[0] = found.room.x + at.x; e[1] = found.room.y + at.y; e[2] = found.room.z + at.z;
            look(v, e, to - at, float(m[6]), WW, HH);
        } else {
            const float D = .01745329f, yaw = float(m[2]) * D, pitch = float(m[3]) * D;
            e[0] = u * 1024; e[2] = m[0] * 1024;
            e[1] = m[1] * 434 + city::height(float(e[0]), float(e[2]));
            look(v, e, {sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)}, float(m[4]), WW, HH);
        }
#ifdef YEAR_SHOW
        // fame=BITS what she has finished; news=C@H that chapter broke so many hours ago
        if (k.count("fame") || k.count("news")) {
            const double minute = (daylight::clock_ticks().load() / 90) + 480.;
            fame::rehearse(uint32_t(strtoul(k["fame"].c_str(), nullptr, 0)), 0);
            fame::tick(minute, seconds);
            if (k.count("news")) { int c = 0; double h = 0; sscanf_s(k["news"].c_str(), "%d@%lf", &c, &h); fame::rehearse_news(c, minute - h * 60); fame::tick(minute, seconds + 3); }
        }
        if (!event.empty()) {
            const float D = .01745329f, pitch = float(m[3]) * D;
            float p[3] = {}, yaw = 0;
            std::vector<city::Moving> things; std::vector<city::Person> b;
            look(v, e, {0, 0, 1}, 60, WW, HH);
            air(v);
            v.seconds = seconds;
            yearshow::before(v, things, b);
            if (in_museum) {
                const auto q = yearshow::museum_place();
                const auto f = yearplace::face(q.yaw);
                const V3 a = f.turn({float(m[0]), float(m[1]), float(m[2])}), t = f.turn({float(m[3]), float(m[4]), float(m[5])});
                e[0] = q.p[0] + a.x; e[1] = q.p[1] + 34 + a.y; e[2] = q.p[2] + a.z;
                look(v, e, t - a, float(m[6]), WW, HH);
            } else {
            if (event == "%" || event == "=") { const auto q = event == "%" ? yearshow::tag_place(nth) : yearshow::tuesday_place(nth); for (int i = 0; i < 3; ++i) p[i] = q.p[i]; yaw = -q.yaw; if (m[2] < 500) m[2] += 999; }
            else if (nth < 0) { if (const auto* c = yearplace::named(yearplace::Sign(atoi(event.c_str())), 210, 300)) { p[0] = c->x; p[1] = c->y; p[2] = c->z; yaw = -c->yaw; printf("module %d\n", c->module); } if (m[2] < 500) m[2] += 999; }
            else if (!yearshow::spot(event.c_str(), nth, p, &yaw)) printf("nothing of %s\n", event.c_str());
            printf("%-14s %s at %.1f %.1f, ground %.2f m\n", name.c_str(), event.c_str(), p[0] / 1024, p[2] / 1024, city::height(p[0], p[2]) / 434);
            yaw = m[2] >= 500 ? yaw + float(m[2] - 999) * D : float(m[2]) * D;      // 999: from before it; 989: ten degrees to the left
            e[0] = p[0] - sinf(yaw) * m[0] * 434; e[2] = p[2] - cosf(yaw) * m[0] * 434;
            e[1] = city::height(float(e[0]), float(e[2])) + m[1] * 434;
            look(v, e, {sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)}, float(m[4]), WW, HH);
            }
        }
#endif
        air(v);
#ifdef YEAR_SHOW
        {                                                    // act=N since=S a thing with a label is touched; brought=N, words=1, inside=1, talk=1, tan=T a telescope
            yearshow::Told told;
            told.active = int(num("act", -1)); told.since = seconds - num("since", 1) + num("run", .3);
            told.brought = int(num("brought", -1)); told.words[0] = told.words[1] = told.words[2] = k.count("words") ? 0 : -1;
            told.inside = k.count("inside") > 0; if (k.count("tags")) told.touched = 0x5FFF; told.talking = k.count("talk") > 0; told.scope = float(num("tan", 0));
            yearshow::tell(told);
        }
#endif
        const double run = num("run", .3);
        if (run > 2) seconds += run - 2;
        const int frames = int(num("frames", 8));             // each board that is new wants a picture of its own
        for (int i = 0; i < frames; ++i) {
            clearc(v.mist[0], v.mist[1], v.mist[2], 1); view(0, 0, WW, HH); clear(0x4100);
            v.seconds = seconds; seconds += (std::min)(run, 2.) / 8;
            static std::vector<city::Moving> loose;
            loose.clear();
            city::moves_draw(loose, {v.seconds, v.hour, v.rain, v.rows[3], v.rows[11], v.wind, v.lamps});
#ifdef YEAR_SHOW
            static std::vector<city::Person> folk;
            folk.clear();
            yearshow::before(v, loose, folk);
            city::people(folk.data(), unsigned(folk.size()), 1);
#endif
#ifdef YEAR_SHOW
            if (k.count("cars")) {                           // some traffic that stands, its lamps on: cars=N ahead
                const V3 f{-v.rows[8], 0, -v.rows[10]};
                const char* const kind[] = {"hatch90", "saloon", "estate", "city", "executive"};
                for (int c = 0; c < int(num("cars", 1)); ++c) {
                    city::Moving m1 = {};
                    const float away = 16 * 434.f + 15 * 434.f * float(c), side = (c & 1 ? 1.f : -1.f) * 800, yaw = std::atan2(f.x, f.z);
                    m1.p[0] = float(e[0]) + f.x * away + f.z * side; m1.p[2] = float(e[2]) + f.z * away - f.x * side; m1.p[1] = city::height(m1.p[0], m1.p[2]) - 48;
                    const float t = c & 1 ? kit::V3{0, 0, 0}.x + 3.14159f - yaw : -yaw;
                    m1.q[1] = std::sin(t / 2); m1.q[3] = std::cos(t / 2);
                    m1.mesh = uint32_t(city::prop(kind[c % 5])); m1.tint = 0xFF7A2A20u + 0x203040u * unsigned(c); m1.seed = unsigned(c) + 3; m1.flags = v.lamps > .2f || v.fog > .3f ? 1u : 0u; m1.scale = 1;
                    loose.push_back(m1);
                }
            }
            yearshow::halos(loose);
            { const auto tv = yearshow::telly(v.day, v.hour, v.seconds); memcpy(v.telly, tv.light, sizeof v.telly); v.dim = tv.dim; }
#endif
            city::move(loose.data(), unsigned(loose.size()));
            city::draw(v);
#ifdef YEAR_SHOW
            yearshow::draw(v);
#endif
            if (room) {
                show::Show sh;
                sh.serial = 1; sh.ko = k.count("ko") > 0; sh.where = show::IN_ROOM; sh.room = found.room; sh.door = found.door; sh.room_there = true;
                sh.x = std::make_shared<exchange::Exchange>();
                for (auto& t : sh.set) { auto n = std::make_shared<teletext::Set>(); n->tick(*sh.x, .1); t = n; }
                if (num("film", -1) >= 0) {        // the recorder, a test card for its picture
                    auto n = std::make_shared<teletext::Set>(); n->cassette(1); n->press('0'); n->tick(*sh.x, num("film", 0)); sh.set[0] = n;
                    static std::vector<uint32_t> card(320 * 240);
                    for (int i = 0; i < 320 * 240; ++i) card[size_t(i)] = 0xFF000000u | uint32_t(i % 320 * 255 / 320) | uint32_t(i / 320) << 8 | (i % 320 / 40 + i / 320 / 40) % 2 * 0xA00000u;
                    teletext::film_frame = [](int, double t, bool& over) -> const uint32_t* { over = t > 69; return over ? nullptr : card.data(); };
                }
                sh.day = day; sh.clock = float(hour); sh.alarm = float(num("alarm", 7)); sh.dish = true;
                sh.torn = k.count("tear") ? day - 1 : -1; sh.torn_age = float(num("tear", 9));
                show::draw(v, sh, v.seconds);
            }
            finish();
        }
        read(0, 0, WW, HH, 0x80E1, 0x1401, px.data());
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int c = 0; c < 4; ++c) {
            int sum = 0;
            for (int j = 0; j < S; ++j) for (int i = 0; i < S; ++i) sum += px[(size_t(y * S + j) * WW + size_t(x * S + i)) * 4 + size_t(c)];
            half[(size_t(y) * W + x) * 4 + size_t(c)] = uint8_t(sum / (S * S));
        }
        wchar_t path[500];
        swprintf_s(path, L"%ls\\%hs.bmp", a[6], name.c_str());
        FILE* o = nullptr;
        if (!_wfopen_s(&o, path, L"wb") && o) {
            BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + half.size()), 0, 0, 54};
            BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(half.size())};
            fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(half.data(), 1, half.size(), o); fclose(o);
        }
        printf("%-14s city %.2f ms%s\n", name.c_str(), city::stats().gpu_ms, err() ? "  GL ERROR" : "");
#ifdef YEAR_SHOW
        printf("%-14s %s\n", "", yearshow::story().c_str());
#endif
    }
    fclose(in);
    PROCESS_MEMORY_COUNTERS used = {};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &used, sizeof used)) printf("memory: %.0f MB at most\n", double(used.PeakPagefileUsage) / 1048576);
    return 0;
}
