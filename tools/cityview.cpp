// Pictures and timings of the city without the game.
//   cityview FOLDER WIDTH HEIGHT VIEWS.txt OUT_DIR
// VIEWS: name  u v height(m)  yaw pitch  hour  [fov]   one a line; u v in blocks from the city's corner, yaw 0 looks north.
// "path name u0 v0 u1 v1 height frames" flies a line and prints the times instead of keeping pictures.
// "go METRES BEARING TURN SECONDS [SMALLER]": the glides after it go that fast that way, the look turning so many degrees a second; the film a so many times smaller picture.
// "film" before a view keeps ten seconds of it (ffmpeg), "glide" the same going forward half a metre a second; "side" and "film side" look at the first of the crowd from its
// right, the numbers after the name being metres away, metres up, turn against its own, pitch, hour, fov. "on": the
// height counts from the ground there. "game" on a line of its own turns the axes over as the game has them, and back.
// WITH_STREET (year_gl.cpp, street_life.cpp): "street 0|1", "startle U V RUN", "shot". Trial 1024 skips street life.
// "seconds T" pins a still at T (-1 resumes), "settle N" chooses its warm-up pictures.
// "holds 1" colours climbing grips by kind on stills. "holds 0" switches them off.
// "holdtime N" measures N pairs of groups of frames with and without the climbing furniture in the same shot.
// "time N": the views after it are drawn N times more and every pass's share of the card is printed (card_clock.h); "tier N": 0 low .. 3 ultra; "shapes": is city::shape() right;
// "trials A B ..": every view in each of these ways (card::trial), timed turn and turn about; the first as NAME, the others as NAME_B.
// "day N [WIND]": the day of the year from there on, how hard it blows. crowd.h: people. Built with /DWITH_MARKET and
// src/city_market.cpp the market trades, too; with /DWITH_ROOMS and src/city_rooms_gl.cpp the houses one can go into stand open, and
// "in NAME ROOM x y z yaw pitch hour [fov]" looks round one of them (metres of the room, yaw 0 out at the street); "clock H": by that hour whatever the light, -1 by the view's.
// "manor NAME KIND X Z YAW FLAGS  x z metres yaw pitch hour [fov]": a car of hers at the manor (blocks of the level), 440 from the town, over plain
// ground and in a plain coach house, as city_pass.inl has it there (View.only).
// "ram ROW EAST NORTH SECONDS": the stall in that row of THNG is pushed at so many metres a second, and the next view waits that long.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/city_data.h"
#include "../src/made.h"
#include "../src/city_gl.h"
#include "../src/card_clock.h"
#include "crowd.h"
#ifdef WITH_STREET
#include "../src/street_life.h"
#include "../src/year_air.h"
#endif
#ifdef CITY_PLAY_VIEW
#include "../src/city_play_view.inl"
#endif
#include "../src/city_moves.h"
#ifdef WITH_MARKET
#include "../src/city_market.h"
#endif
#ifdef WITH_ROOMS
#include "../src/city_rooms_gl.h"
#include "../src/city_deep_picture.h"
#include "../src/city_deep.h"
#ifdef WITH_TUBE
#include "../src/city_tube.h"
#endif
#include "../src/city_deep_folk.h"
#ifdef WITH_WILD
#include "../src/city_wild_detail.h"
#endif
#endif
namespace trmod { namespace city { bool bus_aboard() { return false; } } }      // nobody rides here (city_bus.cpp)
namespace trmod { namespace citizens { class Citizens; }                        // nor has the town a book (city_life.cpp)
namespace city { const citizens::Citizens* life_book() { return nullptr; } unsigned life_face(uint32_t) { return 0; } } }
#include <windows.h>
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
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdiplus.lib")

namespace trmod {
void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); fflush(stdout); }
namespace city { Stats count(); Stats people_count(); void people_parts(double*); bool people_foot(unsigned, int, float*); }
}
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template<class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }

// Draw on the readback only. Test against the picture's depth so another street won't show through.
static void grips(const city::View& v, std::vector<unsigned char>& px, const std::vector<float>& depth) {
    struct Hold { float a[3], b[3], n[2]; uint16_t kind, flags; float room; uint32_t owner, pad; };
    static_assert(sizeof(Hold) == 48, "holds.py");
    size_t size = 0;
    const auto* h = static_cast<const Hold*>(city::section("HOLD", size));
    if (!h || size % sizeof(Hold)) return;
    const unsigned colours[] = {0x50eaff, 0xff784d, 0xffcc52, 0xf788fe, 0xa980ff, 0xff527b, 0x6cff95, 0xffefe0};
    const int w = v.width, height = v.height;
    const auto* r = v.rows;
    for (size_t i = 0; i < size / sizeof(Hold); ++i) {
        const Hold& a = h[i];
        const float dx = a.a[0] - r[3], dz = a.a[2] - r[11];
        if (a.kind >= 8 || dx * dx + dz * dz > 32000.f * 32000 || a.n[0] * dx + a.n[1] * dz > 50) continue;
        const unsigned c = colours[a.kind];
        const int radius = (a.flags & 32) ? 3 : (a.kind ? 2 : 1);
        const auto point = [&](const float* p, int j) {
            return (p[0] - r[3]) * r[j] - (p[1] + r[7]) * r[j + 1] + (p[2] - r[11]) * r[j + 2];
        };
        float z0 = -point(a.a, 8), z1 = -point(a.b, 8);
        if (std::min(z0, z1) < 64) continue;
        const auto project = [&](const float* p, int j, float d) {
            return .5f * float(j ? height : w) * (1 + point(p, j) * v.proj[j ? 5 : 0] / d);
        };
        const float x = project(a.a, 0, z0), y = project(a.a, 4, z0);
        const float u = project(a.b, 0, z1) - x, t = project(a.b, 4, z1) - y;
        int steps = 1 + int(std::min(16000.f, std::max(fabsf(u), fabsf(t))));
        for (int k = 0; k <= steps; ++k) {
            const float f = float(k) / float(steps), z = 1 / ((1 - f) / z0 + f / z1);
            const int X = int(x + f * u), Y = int(y + f * t);
            if (X < 0 || X >= w || Y < 0 || Y >= height) continue;
            if (.5f * (1 - v.proj[10] + v.proj[14] / std::max(32.f, z - 135)) > depth[Y * w + X]) continue;
            for (int b = -radius; b <= radius; ++b) for (int j = -radius; j <= radius; ++j) {
                if (X+j < 0 || X+j >= w || Y+b < 0 || Y+b >= height || j*j+b*b > radius*radius) continue;
                auto* p = px.data() + 4 * ((Y+b)*w+X+j);
                for (int l = 0; l < 3; ++l) p[l] = static_cast<unsigned char>(c >> (l*8));
            }
        }
    }
}

#ifdef WITH_ROOMS
#include "deep_stage.inl"
#endif
static int today = 200;
static float blows = .2f, trades = -1;
static int timed = 0, tier = 3;
static std::vector<int> modes = {0};
static struct { bool on; double speed, way, turn, seconds; int less; } going = {false, .225, 0, 0, 10, 1};
static card::Clock passes[8], *clock_ = passes;
static bool upside = false;      // as the game has it: the view's second axis points down, the projection turns it back
static void look(city::View& v, double u, double w, double metres, float yaw, float pitch, float hour, float fov, int W, int H) {
    const float D = 3.14159265f / 180.f, cy = cosf(yaw * D), sy = sinf(yaw * D), cp = cosf(pitch * D), sp = sinf(pitch * D);
    // Level axes: x east, y down, z north. The view looks along -z of its own frame.
    const float f[3] = {sy * cp, -sp, cy * cp}, r[3] = {cy, 0, -sy};
    const float up[3] = {-sy * sp, -cp, -cy * sp};      // level "up" is -y
    const float eye[3] = {float(u * 1024), float(-metres * 434), float(w * 1024)};
    for (int k = 0; k < 3; ++k) { v.rows[k] = r[k]; v.rows[4 + k] = up[k]; v.rows[8 + k] = -f[k]; }
    for (int i = 0; i < 3; ++i) v.rows[4 * i + 3] = eye[i];
    memset(v.proj, 0, sizeof v.proj);
    const float t = 1.f / tanf(fov * .5f * D), zn = 32.f, zf = 1.2e6f;
    v.proj[0] = t * H / W; v.proj[5] = t; v.proj[10] = -(zf + zn) / (zf - zn); v.proj[11] = -1; v.proj[14] = -2 * zf * zn / (zf - zn);
    if (upside) { for (int k = 0; k < 3; ++k) v.rows[4 + k] = -v.rows[4 + k]; v.proj[5] = -v.proj[5]; }
    v.width = W; v.height = H; v.quality = tier;
    auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    const float q = hour < 12 ? (8.f - hour) / 3.5f : (hour - 17.f) / 4.f;
    v.night = ease(q); v.amber = ease(q / .51f) * (1 - ease((q - .51f) / .4f)); v.lamps = ease((q - .39f) / .29f); v.hour = hour;
    const float day[3] = {.50f, .62f, .76f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k) v.mist[k] = (day[k] * (1 - v.night) + dark[k] * v.night) * (1 - .55f * v.amber) + .55f * v.amber * dusk[k] * (1 - v.night * .7f);
    v.mist[3] = 1; v.clear = 900000.f; v.reach = 1.1e6f;
    v.day = today; v.wind = blows;
}

std::vector<city::Moving> cars;
struct Ram { bool on = false; unsigned row = 0; double v[2] = {}, wait = 0, at = 0; } ram;
#ifdef WITH_MARKET
void shove(const Ram& r, double now) {                          // so far it slides in nine tenths of a second
    city::Moving m = {};
    size_t n = 0;
    const city::File* f = city::file();
    const auto* t = f ? f->get<city::Thing>("THNG", n) : nullptr;
    if (r.row >= n || !city::thing(r.row, m)) return;
    const float a = t[r.row].yaw * (6.28318531f / 65536.f);
    m.q[0] = m.q[2] = 0; m.q[1] = sinf(-a / 2); m.q[3] = cosf(a / 2);
    std::copy(t[r.row].p, t[r.row].p + 3, m.p);
    const double e = (std::min)((std::max)(now - r.at - .1, 0.), .9), slid = 434 * (e - e * e / 1.8);
    m.p[0] += float(r.v[0] * slid); m.p[2] += float(r.v[1] * slid);
    market::moved(r.row, m);
}
#endif
// The level's part of a picture at the manor: ground, and the coach house of Shed without its doors.
void manor(const city::View& v) {
    static const char* const vs = R"(#version 450 core
out gl_PerVertex { vec4 gl_Position; };
layout(location=0) uniform mat4 uRow; layout(location=1) uniform mat4 uProj; layout(location=0) out vec3 p; layout(location=1) flat out int id;
const vec3 Q[27] = vec3[27](vec3(30,2560,0),vec3(80,0,0),vec3(0,0,90), vec3(72,256,48.66),vec3(7,0,0),vec3(0,2304,0), vec3(72,256,45.5),vec3(0,2304,0),vec3(0,0,3.16),
    vec3(79,256,45.5),vec3(0,2304,0),vec3(0,0,3.16), vec3(72,256,45.5),vec3(7,0,0),vec3(0,0,3.16), vec3(73.7,256,45.5),vec3(.1,0,0),vec3(0,2304,0),
    vec3(75.45,256,45.5),vec3(.1,0,0),vec3(0,2304,0), vec3(77.2,256,45.5),vec3(.1,0,0),vec3(0,2304,0), vec3(72,-600,45.3),vec3(7,0,0),vec3(0,856,0));
void main() {
    const vec2 K[6] = vec2[6](vec2(0,0),vec2(1,0),vec2(0,1),vec2(0,1),vec2(1,0),vec2(1,1));
    id = gl_VertexID/6; vec2 k = K[gl_VertexID%6];
    p = (Q[3*id]+Q[3*id+1]*k.x+Q[3*id+2]*k.y)*vec3(1024,1,1024);
    vec3 e = vec3(uRow[0].w,uRow[1].w,uRow[2].w), r = p-e;
    gl_Position = uProj*vec4(dot(uRow[0].xyz,r),dot(uRow[1].xyz,r),dot(uRow[2].xyz,r),1);
})";
    static const char* const fs = R"(#version 450 core
layout(location=0) in vec3 p; layout(location=1) flat in int id; layout(location=2) uniform vec4 uDay; out vec4 c;
void main() {
    vec2 q = id == 0 || id == 4 ? p.xz : id == 2 || id == 3 ? p.zy : p.xy;
    float g = .85+.15*step(.5,fract(q.x/512.))*step(.5,fract(q.y/512.)), in_ = p.z > 46592. && p.x > 73728. && p.x < 80896. && p.z < 49828. ? .55 : 1.;
    c = vec4((id == 0 ? vec3(.30,.25,.15) : id == 1 || id == 2 || id == 3 ? vec3(.42,.27,.12) : vec3(.12,.07,.04))*g*in_*mix(1.,.10,uDay.x),1);
})";
    static unsigned prog[2] = {}, pipe = 0, vao = 0;
    static const auto use = get<void(__stdcall*)(unsigned)>("glBindProgramPipeline"), none = get<void(__stdcall*)(unsigned)>("glUseProgram"), arr = get<void(__stdcall*)(unsigned)>("glBindVertexArray"), on = get<void(__stdcall*)(unsigned)>("glEnable"), off = get<void(__stdcall*)(unsigned)>("glDisable");
    static const auto m4 = get<void(__stdcall*)(unsigned, int, int, unsigned char, const float*)>("glProgramUniformMatrix4fv");
    static const auto f4 = get<void(__stdcall*)(unsigned, int, int, const float*)>("glProgramUniform4fv");
    if (!pipe) {
        const auto make = get<unsigned(__stdcall*)(unsigned, int, const char* const*)>("glCreateShaderProgramv");
        const auto say = get<void(__stdcall*)(unsigned, int, int*, char*)>("glGetProgramInfoLog");
        prog[0] = make(0x8B31, 1, &vs); prog[1] = make(0x8B30, 1, &fs);
        char why[600] = "";
        for (unsigned p : prog) { say(p, 600, nullptr, why); if (why[0]) puts(why); }
        get<void(__stdcall*)(int, unsigned*)>("glGenProgramPipelines")(1, &pipe);
        get<void(__stdcall*)(unsigned, unsigned, unsigned)>("glUseProgramStages")(pipe, 1, prog[0]);
        get<void(__stdcall*)(unsigned, unsigned, unsigned)>("glUseProgramStages")(pipe, 2, prog[1]);
        get<void(__stdcall*)(int, unsigned*)>("glGenVertexArrays")(1, &vao);
    }
    const float day[4] = {v.night, 0, 0, 0};
    m4(prog[0], 0, 1, 0, v.rows); m4(prog[0], 1, 1, 0, v.proj); f4(prog[1], 2, 1, day);
    none(0); use(pipe); arr(vao); on(0x0B71); off(0x0B44);
    get<void(__stdcall*)(unsigned)>("glDepthFunc")(0x0203); get<void(__stdcall*)(unsigned char)>("glDepthMask")(1);
    get<void(__stdcall*)(unsigned, int, int)>("glDrawArrays")(4, 0, 54);
    use(0);
}
int wmain(int argc, wchar_t** a) {
    if (argc < 6) { puts("cityview FOLDER WIDTH HEIGHT VIEWS.txt OUT_DIR"); return 2; }
    setvbuf(stdout, nullptr, _IONBF, 0);
    const int W = _wtoi(a[2]), H = _wtoi(a[3]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"cityview"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"cityview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    // The game asks for a 3.2 core context: so do we.
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB"))) if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);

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
    for (auto& p : passes) {
        p.gen = get<card::Clock::Gen>("glGenQueries"); p.count = get<card::Clock::Count>("glQueryCounter");
        p.get = get<card::Clock::Int>("glGetQueryObjectiv"); p.time = get<card::Clock::Long>("glGetQueryObjectui64v");
    }
    card::listener = [](int p) { clock_->mark(p); };
    unsigned fb, rb[2];
    gen(1, &fb); genr(2, rb);
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, W, H);
    bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, W, H);
    bindf(0x8D40, fb);
    att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);
    en(0x8DB9);
    view(0, 0, W, H);

    std::string why;
    LARGE_INTEGER f0, t0, t1;
    QueryPerformanceFrequency(&f0); QueryPerformanceCounter(&t0);
    g_once.open(load);
    g_once.off = GetEnvironmentVariableW(L"CITY_LATE", nullptr, 0) != 0;       // as before: the driver finishes them at the first picture
    const auto since = [&] { QueryPerformanceCounter(&t1); const double ms = (t1.QuadPart - t0.QuadPart) * 1000. / f0.QuadPart; t0 = t1; return ms; };
    // CITY_COLD=1: programs as no driver has seen them, a first start. CITY_AHEAD=1: handed over as at the title, one a picture, before anything opens.
    wchar_t env[8];
    if (GetEnvironmentVariableW(L"CITY_COLD", env, 8)) g_salt = "\nconst int NEVER_" + std::to_string(GetTickCount64()) + " = 1;\n";
    if (GetEnvironmentVariableW(L"CITY_STRICT", env, 8)) g_strict = "#pragma optionNV(strict on)\n";     // what other makes of cards would refuse
    if (GetEnvironmentVariableW(L"CITY_AHEAD", env, 8)) {
        double longest = 0, all = 0;
        int n = 0, left = 1;
        while (left) {
            left = 0;
            for (const auto make : {&city::ahead, &city::people_ahead,
#ifdef WITH_ROOMS
                                    &roomgl::ahead
#endif
                                   }) { left += make(load); if (left && !city::side_by_side()) break; }
            const double ms = since();
            longest = (std::max)(longest, ms); all += ms; ++n;
            Sleep(10);
            all += since();
        }
        printf("handed over ahead: done after %.0f ms, %d pictures, the longest %.0f ms\n", all, n, longest);
    }
    if (!city::open(a[1], load, why)) { printf("not opened: %s\n", why.c_str()); return 1; }
    finish();
    printf("opened in %.0f ms\n", since());
    if (!city::people_open(a[1], load, why)) printf("no people: %s\n", why.c_str());
    finish();
    printf("people in %.0f ms\n", since());
    city::place(0, 0, 0);
#ifdef WITH_STREET
    if (!yeargl::open(load, why)) { printf("no year: %s\n", why.c_str()); return 1; }
    highstreet::open();
    city::also_cast(yeargl::cast);
    bool alive = true;
    highstreet::Visitor visitor;
    double spent = 0;
    int samples = 0;
    size_t pieces = 0;
#endif
#ifdef WITH_ROOMS
    if (!roomgl::open(a[1], load, why)) printf("no rooms: %s\n", why.c_str());
    finish();
    printf("rooms in %.0f ms\n", since());
    size_t rooms_n = 0;
    const auto* rooms_ = roomgl::file() ? roomgl::file()->get<rooms::Plan>("PLAN", rooms_n) : nullptr;
    static DeepStage stage;
    bool wild_below = false;                                // a room of the closed line is looked at
    (void)wild_below;
    stage.open(rooms_, rooms_n);
    roomgl::set(std::vector<roomgl::State>(rooms_n), {}, {});
#ifdef WITH_WILD
    if (roomgl::file()) city::wild::open(*roomgl::file(),roomgl::house);
#endif
#endif
    bindf(0x8D40, fb); view(0, 0, W, H);

    FILE* in = nullptr;
    if (_wfopen_s(&in, a[4], L"r") || !in) { puts("no views"); return 1; }
    char line[400];
    std::vector<unsigned char> px(size_t(W) * H * 4);
    std::vector<float> depth;
    int holds = 0, holdtime = 0;
    float graded = 0;
    double seconds = 40, exact = -1;
    int settle = 160;
#ifdef CITY_PLAY_VIEW
    playview::open(load,why);
#endif
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string name;
        if (!(s >> name) || name[0] == '#' || crowd::command(name, s)) continue;
#ifdef CITY_PLAY_VIEW
        if (playview::command(name,s)) continue;
#endif
        if (name == "game") { upside = !upside; continue; }
        if (name == "clock") { s >> trades; continue; }
        if (name == "graded") { s >> graded; continue; }            // as the game with its finish at that strength
        if (name == "day") { s >> today >> blows; continue; }
        if (name == "car") {                        // car NAME U V YAW FLAGS [TINT]: one that moves stands there from now on; car off: none
            std::string kind;
            city::Moving m = {};
            double u = 0, w2 = 0, turn = 0;
            unsigned lights = 0, tint = 0xFFFFFFFFu;
            s >> kind;
            if (kind == "off") { cars.clear(); continue; }
            s >> u >> w2 >> turn >> lights >> std::hex >> tint;
            const int k = city::prop(kind.c_str());
            if (k < 0) { printf("no %s\n", kind.c_str()); continue; }
            m.p[0] = float(u * 1024); m.p[2] = float(w2 * 1024); m.p[1] = city::height(m.p[0], m.p[2]);
            m.q[1] = float(sin(-turn * .01745329 / 2)); m.q[3] = float(cos(turn * .01745329 / 2));
            m.mesh = unsigned(k); m.tint = tint; m.seed = unsigned(cars.size()) * 7919u + 12345u; m.flags = lights; m.scale = 1;
            cars.push_back(m);
            continue;
        }
        if (name == "seconds") { s >> exact; continue; }       // exact picture time, including the warm-up
        if (name == "settle") { s >> settle; settle = std::clamp(settle, 2, 240); continue; }
#ifdef WITH_STREET
        if (name == "street") { s >> alive; continue; }
        if (name == "startle") { s >> visitor.feet.x >> visitor.feet.z >> visitor.brisk; visitor.feet = visitor.feet * 1024; continue; }
        if (name == "shot") { highstreet::shot(); continue; }
#endif
        if (name == "holdtime") { s >> holdtime; continue; }
        if (name == "holds") { s >> holds; continue; }
        if (name == "time") { s >> timed; continue; }
        if (name == "shapes") {                     // city::shape() against the file itself, for every prop
            city::File f;
            size_t nm = 0, nv = 0, ni = 0;
            if (!f.load((std::wstring(a[1]) + L"\\city.trc").c_str(), why)) { printf("shapes: no file\n"); continue; }
            const auto* m = f.get<city::Mesh>("MESH", nm);
            const auto* v = f.get<city::Vertex>("VERT", nv);
            const auto* ix = f.get<uint32_t>("INDX", ni);
            unsigned good = 0, bad = 0, none = 0;
            std::vector<float> got;
            for (uint32_t k = f.first_prop; k < f.first_chunk; ++k) {
                if (!city::shape(k - f.first_prop, got)) { ++(m[k].count[0] ? bad : none); continue; }
                bool same = got.size() == size_t(m[k].count[0]) * 3;
                for (uint32_t j = 0; same && j < m[k].count[0]; ++j)
                    for (int c = 0; c < 3; ++c) same = same && got[size_t(j) * 3 + c] == v[m[k].base + ix[m[k].first[0] + j]].p[c] * m[k].scale;
                ++(same ? good : bad);
            }
            printf("shapes: %u right, %u wrong, %u empty\n", good, bad, none);
            continue;
        }
        if (name == "go") { s >> going.speed >> going.way >> going.turn >> going.seconds; if (!(s >> going.less)) going.less = 1; going.on = true; continue; }
        if (name == "tier") { s >> tier; continue; }
        if (name == "trials") { modes.clear(); for (int k; s >> k && modes.size() < 8;) modes.push_back(k); continue; }
        if (name == "ram") { s >> ram.row >> ram.v[0] >> ram.v[1] >> ram.wait; ram.at = seconds; ram.on = true; continue; }
        if (name == "feet" || name == "shoes") {    // feet KIND ACT N: how far planted shoes wander while N of them walk four seconds
            std::string kind;                       // shoes KIND ACT OTHER DEGREES N: the same while they change and turn
            int act = 1, n = 20, other = 0;
            float round_ = 0;
            s >> kind >> act;
            if (name == "shoes") s >> other >> round_;
            s >> n;
            const auto draw = [&](double t) {
                city::View v;
                look(v, 204, 180, 6, 0, -8, 13, 62, W, H);
                clear(0x4100);
                v.seconds = t;
                crowd::advance(v);
                city::draw(v);
            };
            if (name == "feet") crowd::feet(kind.c_str(), act, n, draw); else crowd::shoes(kind.c_str(), act, other, round_, n, draw);
            continue;
        }
        if (name == "wait") {                       // wait SECONDS HOUR: boats, trains and the wheel go on that long
            double n = 0, hour = 13;
            s >> n >> hour;
            std::vector<city::Moving> none;
            for (double e = seconds + n; seconds < e; seconds += .25) { none.clear(); city::moves_draw(none, {seconds, float(hour), 0, 0, 0}); }
            printf("trains %s\n", city::moves_story());
            continue;
        }
        const bool hers = name == "manor";
        std::string kind;
        double hx = 0, hz = 0, hyaw = 0;
        unsigned hlamps = 0;
        if (hers) { s >> name >> kind >> hx >> hz >> hyaw >> hlamps; city::place(city::kX * 1024.f, 2560.f, city::kZ * 1024.f); }
        struct Back { ~Back() { city::place(0, 0, 0); } } back;
        const bool film = name == "film", glide = name == "glide";
        if (film || glide) s >> name;
        const bool side = name == "side", on = name == "on";
        if (side || on) s >> name;
        const float more = on ? 1.f : 0.f;
        city::View v;
        auto frame = [&]() {
            clearc(v.mist[0], v.mist[1], v.mist[2], 1); clear(0x4100);
            v.give = card::trial >> 4 & 7;
            v.graded = graded;
            v.seconds = seconds; seconds += film || glide ? 1 / 30. : 1 / 60.;
            static std::vector<city::Moving> loose;
            if (hers) {
                v.only = true; v.reach = 160 * 1024.f;
                manor(v);
                loose.clear();
                const int k = city::prop(kind.c_str());
                city::Moving m = {};
                m.p[0] = float(hx - city::kX) * 1024; m.p[2] = float(hz - city::kZ) * 1024;
                m.q[1] = float(sin((180 - hyaw) * -.01745329 / 2)); m.q[3] = float(cos((180 - hyaw) * .01745329 / 2));     // modelled looking south
                m.mesh = unsigned(k); m.tint = 0xFF1C2C0Cu; m.seed = 35; m.flags = hlamps; m.scale = 1;
                const city::Shade under = {{m.p[0], m.p[1], m.p[2]}, {m.q[0], m.q[1], m.q[2], m.q[3]}, 330, 900, 900};
                if (k >= 0) { loose.push_back(m); city::shades(&under, 1); }
                city::move(loose.data(), unsigned(loose.size()));
                city::draw(v);
                clock_->turn();
                return;
            }
            loose = cars;
#ifdef WITH_MARKET
            crowd::others.clear();
            if (ram.on) shove(ram, v.seconds);
            { city::View by = v; if (trades >= 0) by.hour = trades; market::draw(by, loose); }
            market::join(crowd::others);
#ifdef WITH_ROOMS
            roomgl::sets(stage.on || wild_below, true, city::kPerPicture);
            if (stage.on) {
                static bool half = false;
                half = !half;
                if (!stage.pinned && (film || glide || half)) stage.step();
                if (stage.pinned) v.seconds+=stage.epoch; // separate foot and pose history for independent stills
                stage.draw(rooms_n, v.night);
                crowd::others.insert(crowd::others.end(), stage.folk.people.begin(), stage.folk.people.end());
            }
#endif
#ifdef CITY_PLAY_VIEW
            playview::before(v,loose,crowd::others);
#endif
#endif
#ifdef WITH_STREET
            crowd::advance(v, false);
            const auto air = year::air(v.day, v.hour);
            std::copy_n(air.from, 2, v.from);
            const bool street_on = alive && !(card::trial & 1024);
            if (street_on) {
                LARGE_INTEGER c0, c1;
                QueryPerformanceCounter(&c0);
                highstreet::draw(v, visitor, air.warm, nullptr, crowd::me.out, loose);
                highstreet::join(crowd::me.out);
                QueryPerformanceCounter(&c1);
                spent += (c1.QuadPart - c0.QuadPart) * 1000. / f0.QuadPart;
                ++samples;
                pieces = highstreet::items().size();
            }
            city::people(crowd::me.out.data(), unsigned(crowd::me.out.size()), float(1 - (crowd::me.at - v.seconds) * 30));
#else
            crowd::advance(v);
#endif
            city::moves_draw(loose, {v.seconds, v.hour, 0, v.rows[3], v.rows[11]});
            city::move(loose.data(), unsigned(loose.size()));
            static int pictures = 0;
            if (pictures < 6) { finish(); since(); }
            city::draw(v);
            if (pictures < 6) { finish(); printf("picture %d: %.0f ms\n", ++pictures, since()); }
#ifdef WITH_ROOMS
            card::part(card::Glass);
            roomgl::glass(v);
#ifdef CITY_PLAY_VIEW
            playview::after(v);
#endif
            card::part(card::None);
#endif
#ifdef WITH_STREET
            card::part(card::Year);
            if (street_on) yeargl::draw(v, highstreet::items(), {});
            else yeargl::draw(v, {}, {});
            card::part(card::None);
#endif
            clock_->turn();
        };
        if (name == "path") {
            double u0, v0, u1, v1, m; int n;
            if (!(s >> name >> u0 >> v0 >> u1 >> v1 >> m >> n)) continue;
            std::vector<double> gpu, cpu, folk;
            const float yaw = float(atan2(u1 - u0, v1 - v0) * 57.29578);
            double sum[5] = {}, part[5];
            for (int i = 0; i < n; ++i) {
                const double pu = u0 + (u1 - u0) * i / n, pv = v0 + (v1 - v0) * i / n;
                look(v, pu, pv, m + (on ? city::height(float(pu * 1024), float(pv * 1024)) / 434 : 0), yaw, 0, 13, 62, W, H);
                LARGE_INTEGER c0, c1;
                QueryPerformanceCounter(&c0); frame(); QueryPerformanceCounter(&c1);
                SwapBuffers(dc);
                finish();
                cpu.push_back((c1.QuadPart - c0.QuadPart) * 1000. / f0.QuadPart);
                if (i > 6) { gpu.push_back(city::stats().gpu_ms); folk.push_back(city::people_stats().gpu_ms); city::people_parts(part); for (int k = 0; k < 5; ++k) sum[k] += part[k] / (n - 7); }
            }
            std::sort(gpu.begin(), gpu.end()); std::sort(cpu.begin(), cpu.end());
            printf("%-14s card ms: median %.2f  p95 %.2f  worst %.2f   processor ms: median %.2f p95 %.2f\n", name.c_str(), gpu[gpu.size() / 2],
                   gpu[gpu.size() * 95 / 100], gpu.back(), cpu[cpu.size() / 2], cpu[cpu.size() * 95 / 100]);
            std::sort(folk.begin(), folk.end());
            printf("%-14s people: p10 %.3f median %.3f p95 %.3f  mean of lists %.3f, shadows %.3f, picture %.3f, processor %.3f (%.3f choosing rows)\n", name.c_str(), folk[folk.size() / 10], folk[folk.size() / 2], folk[folk.size() * 95 / 100], sum[0], sum[1], sum[2], sum[3], sum[4]);
            continue;
        }
#ifdef WITH_ROOMS
        const rooms::House* home = nullptr;
        stage.on = false;
        if (name == "in") {
            std::string which;
            s >> name >> which;
            for (size_t i = 0; i < rooms_n; ++i) if (which == std::string(rooms_[i].name, strnlen(rooms_[i].name, 16))) home = roomgl::house(int(i));
            if (!home) { printf("no room %s\n", which.c_str()); continue; }
        }
#endif
        double u, w2, m; float yaw, pitch, hour, fov = 62;
        if (!(s >> u >> w2 >> m >> yaw >> pitch >> hour)) { printf("bad view %s\n", line); continue; }
        std::string mode;                               // the liner: away, or dark
        s >> fov >> mode;
        city::ship(mode != "away", mode != "dark");
#ifdef WITH_ROOMS
        if (home) {
            const int part = stage.room_of(home);
            if (part >= 0) stage.start(part, float(u), float(w2), float(m), hour, mode.empty() ? "c24" : mode); else stage.on = false;
#ifdef WITH_WILD
            wild_below = false;
            for (int j=0; j<int(rooms_n); ++j) if (roomgl::house(j)==home) {
#ifdef WITH_TUBE
                const int tube=city::deep::tube_number(home->name);
#else
                const int tube=0;
#endif
                if (part>=0 || (strncmp(home->name,"kc_",3) && !tube)) continue;
                wild_below = rooms_[j].deep!=0;
                roomgl::sets(wild_below,true,city::kPerPicture);
                std::vector<roomgl::Extra> extras;
                std::vector<roomgl::Screen> screens;
                city::wild::P feet{home->o[0],home->o[1],home->o[2]};
                if (mode=="wade") {
                    feet.x+=float((home->along[0]*u+home->along[1]*(m-2))*434);
                    feet.z+=float((home->along[1]*u-home->along[0]*(m-2))*434);
                }
                int ticks = 14;
                if (mode=="half" || mode=="high" || mode=="drain") {
                    float t = mode=="high" ? 1.f : mode=="half" ? .5f : 0.f;
                    city::wild::set("kc_water",t);
                    city::wild::set("kc_float",t);
                    ticks = 362;
                }
                if (mode=="turn" || mode=="home") {
                    city::wild::set("kc_table",mode=="turn" ? 1.f : 0.f);
                    ticks = 182;
                }
                for (int i=0;i<ticks;++i) city::wild::step(j,feet,false);
                city::wild::dress(extras,screens);
                std::vector<roomgl::State> state(rooms_n);
#ifdef WITH_TUBE
                if (tube) {
                    using namespace city::deep;
                    Travel travel;
                    travel.hour=hour; travel.rate=0;
                    const int l=2*(tube-1);
                    travel.clock=9600+offset(l)+kGo+stops[tube-1].seconds*.5+(mode=="pass" ? -3.31 : -17);
                    travel.step(0);
                    if (mode=="empty") travel.midnight=18;
                    tube_mood(travel,tube,state[j].lamps,state[j].day);
                    std::vector<Put> pieces;
                    dress_tube(travel,tube,{},pieces);
                    for (const auto& a_:pieces) {
                        roomgl::Extra e{};
                        e.room=j; e.model=stage.model(a_.name);
                        e.p[0]=a_.p.x; e.p[1]=a_.p.y; e.p[2]=a_.p.z;
                        const float cy=cosf(a_.yaw*.5f),sy=sinf(a_.yaw*.5f),cz=cosf(a_.tilt*.5f),sz=sinf(a_.tilt*.5f);
                        e.q[0]=sy*sz; e.q[1]=sy*cz; e.q[2]=cy*sz; e.q[3]=cy*cz; e.scale=a_.scale;
                        extras.push_back(e);
                    }
                }
#endif
                roomgl::set(state,extras,screens);
            }
#endif
            const double x = u, y = w2, z = m;
            u = (home->o[0] + (home->along[0] * x + home->along[1] * z) * 434.) / 1024; m = home->o[1] / 434. + y; w2 = (home->o[2] + (home->along[1] * x - home->along[0] * z) * 434.) / 1024;
            const float t = yaw * .01745329f, dx = sinf(t), dz = cosf(t);
            yaw = atan2f(home->along[0] * dx + home->along[1] * dz, home->along[1] * dx - home->along[0] * dz) * 57.29578f;
        }
#endif
        const double man = m;
        if (on) m += city::height(float(u * 1024), float(w2 * 1024)) / 434;
        const auto aim = [&]() {
            if (!side || crowd::me.men.empty()) { look(v, u, w2, m, yaw, pitch, hour, fov, W, H); if (hers) v.rows[7] += 2560; return; }
            const city::Person& e = crowd::me.men[0].e;
            const float f = float(1 - (crowd::me.at - seconds) * 30), g = e.was.yaw + float(m) * .01745329f;
            const auto at = [&](int k) { return e.was.p[k] + (e.now.p[k] - e.was.p[k]) * f; };
            look(v, (at(0) - sinf(g) * u * 434) / 1024, (at(2) - cosf(g) * u * 434) / 1024, at(1) / 434 + w2, g * 57.29578f, yaw, pitch, hour, W, H);
        };
        aim();
        card::trial = modes[0];
        clock_ = passes;
        for (int i = 0; i < settle; ++i) { if (exact >= 0) seconds = exact; frame(); if (i % 8 == 7) finish(); aim(); }     // the bounced light comes to rest
        for (; ram.wait > 0; ram.wait -= 1 / 60.) { frame(); finish(); }
        if (film || glide) {
            char cmd[900];
            sprintf_s(cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s %dx%d -r 30 -i - -vf vflip,scale=%d:-2:flags=area -c:v libx264 -crf 17 -pix_fmt yuv420p \"%ls\\%s.mp4\"", W, H, W / going.less, a[5], name.c_str());
            FILE* pipe = _popen(cmd, "wb");
            for (int i = 0; pipe && i < int(going.seconds * 30); ++i) {
                aim();
                frame();
                finish();
                read(0, 0, W, H, 0x80E1, 0x1401, px.data());
                fwrite(px.data(), 1, px.size(), pipe);
                if (glide && going.on) {
                    const double t = going.way * .01745329, soft = (std::min)(1., (std::min)(i / 45., (going.seconds * 30 - i) / 45.));
                    u += sin(t) * going.speed * soft * 434 / 30 / 1024; w2 += cos(t) * going.speed * soft * 434 / 30 / 1024; yaw += float(going.turn * soft / 30);
                    if (more > 0) m += (man + city::height(float(u * 1024), float(w2 * 1024)) / 434 - m) * .15;
                } else if (glide) { u += sinf(yaw * .01745329f) * .0075; w2 += cosf(yaw * .01745329f) * .0075; }     // half a metre a second
            }
            if (pipe) _pclose(pipe);
            printf("%-14s filmed\n", name.c_str());
            continue;
        }
#ifdef CITY_PLAY_VIEW
        playview::measured();
#endif
        const auto st = city::count();
        read(0, 0, W, H, 0x80E1, 0x1401, px.data());
        if (holds && !hers) {
            depth.resize(size_t(W) * H);
            read(0, 0, W, H, 0x1902, 0x1406, depth.data());
            grips(v, px, depth);
        }
        wchar_t path[500];
        swprintf_s(path, L"%ls\\%hs.bmp", a[5], name.c_str());
        FILE* o = nullptr;
        const auto keep = [&] {
            if (_wfopen_s(&o, path, L"wb") || !o) return;
            BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + px.size()), 0, 0, 54};
            BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(px.size())};
            fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
        };
        keep();
        for (size_t k = 1; k < modes.size(); ++k) {     // the very same moment
            card::trial = modes[k];
            clock_ = passes + k;
            for (int i = 0; i < 2; ++i) { seconds -= 1 / 60.; frame(); }
            finish();
            read(0, 0, W, H, 0x80E1, 0x1401, px.data());
            swprintf_s(path, L"%ls\\%hs_%d.bmp", a[5], name.c_str(), modes[k]);
            keep();
        }
        printf("%-14s card %.2f ms  %u things, %.2f M triangles, %u chunks%s\n", name.c_str(), st.gpu_ms, st.instances, st.triangles / 1e6, st.chunks,
               err() ? "  GL ERROR" : "");
        if (holdtime > 0 && city::file()) {
            const auto* file = city::file();
            size_t nt = 0, bytes = 0;
            const auto* things = file->get<city::Thing>("THNG", nt);
            const auto* names = file->get<char>("PNAM", bytes);
            std::vector<bool> grip(file->first_chunk);
            size_t at = 0;
            for (unsigned k = file->first_prop; k < file->first_chunk && at < bytes; ++k) {
                const size_t len = strnlen(names + at, bytes - at);
                grip[k] = len >= 5 && !memcmp(names + at, "grip_", 5);
                at += len + 1;
            }
            std::vector<unsigned> props;
            for (unsigned j = 0; j < nt; ++j) if (grip[things[j].mesh]) props.push_back(j);
            std::vector<double> gpu[2], cpu[2];
            const double start = seconds;
            for (int pass = 0; pass < holdtime * 2; ++pass) {
                const int show = (pass ^ (pass >> 1)) & 1;
                for (unsigned id : props) city::hide(id, !show);
                finish();
                seconds = start;
                for (int j = 0; j < 16; ++j) {
                    LARGE_INTEGER t, end;
                    QueryPerformanceCounter(&t);
                    frame();
                    QueryPerformanceCounter(&end);
                    finish();
                    if (j < 6 || !clock_->fresh) continue;     // clear the ring of timestamps from the preceding group
                    double ms = 0;
                    for (int p = card::Lists; p <= card::Plain; ++p) ms += clock_->last[p];
                    gpu[show].push_back(ms);
                    cpu[show].push_back(double(end.QuadPart - t.QuadPart) * 1000. / double(f0.QuadPart));
                }
            }
            for (unsigned id : props) city::hide(id, false);
            seconds = start;
            for (int k = 0; k < 2; ++k) {
                std::sort(gpu[k].begin(), gpu[k].end());
                std::sort(cpu[k].begin(), cpu[k].end());
                const size_t mid = gpu[k].size() / 2;
                if (!gpu[k].empty()) printf("%-14s fittings %d  samples %zu  lists, shadows, depth and plain %.3f ms  processor %.3f ms\n",
                                             name.c_str(), k, gpu[k].size(), gpu[k][mid], cpu[k][mid]);
            }
        }
        if (timed) {
            std::vector<std::vector<double>> each(modes.size() * card::Parts);
#ifdef WITH_TUBE
            std::vector<double> roomTimes;
#endif
            for (int done = 0; done < timed; done += 12)
                for (size_t k = 0; k < modes.size(); ++k) {
                    card::trial = modes[k];
                    clock_ = passes + k;
                    for (int i = 0; i < 12; ++i) {
                        if (exact >= 0) seconds = exact;
                        frame();
                        if (exact<0) SwapBuffers(dc); else finish();   // fixed frame, no window or queued pictures
#ifdef WITH_TUBE
                        if (i>=4) roomTimes.push_back(roomgl::milliseconds());
#endif
                        if (!clock_->fresh || i < 4) continue;
                        double all = 0;
                        for (int p = 1; p < card::Parts; ++p) { all += clock_->last[p]; each[k * card::Parts + p].push_back(clock_->last[p]); }
                        each[k * card::Parts].push_back(all);
                    }
                }
            finish();
            for (size_t k = 0; k < modes.size(); ++k) {
#ifdef WITH_TUBE
                std::sort(roomTimes.begin(),roomTimes.end());
                if (!roomTimes.empty()) printf("%s rooms %.4f ms\n",name.c_str(),roomTimes[roomTimes.size()/2]);
#endif
                const auto middle = [&](int p) { auto& t = each[k * card::Parts + p]; if (t.empty()) return 0.; std::sort(t.begin(), t.end()); return t[t.size() / 2]; };
                printf("%-14s way %d: %.2f ms:", name.c_str(), modes[k], middle(0));
                const auto& all = each[k * card::Parts];
                if (!all.empty()) printf(" (%zu samples, p10 %.2f p90 %.2f)", all.size(), all[all.size()/10], all[all.size()*9/10]);
                for (int p = 1; p < card::Parts; ++p) if (middle(p) > .004) printf(" %s %.2f,", card::kName[p], middle(p));
                puts("");
            }
        }
#ifdef WITH_STREET
        if (samples) printf("street cpu %.4f ms, year gpu %.4f ms, %u items\n", spent/samples, yeargl::milliseconds(), unsigned(pieces));
        samples = 0; spent = 0;
#endif
        const auto pc = city::people_count();
        double part[5];
        city::people_parts(part);
        if (city::people_there()) printf("%-14s people %.3f ms (%.3f %.3f %.3f) processor %.3f  %u pieces, %.2f M triangles, shadows %.2f M\n", "", pc.gpu_ms, part[0], part[1], part[2], part[3], pc.instances, pc.triangles / 1e6, pc.chunks / 1e6);
    }
    fclose(in);
#ifdef WITH_STREET
    yeargl::close();
#endif
#ifdef WITH_ROOMS
#ifdef CITY_PLAY_VIEW
    yeargl::close();
#endif
    roomgl::close();
#endif
    city::close();
    return 0;
}
