// Pictures of the rooms without the game.
//   roomview FOLDER WIDTH HEIGHT VIEWS.txt OUT_DIR
// VIEWS: name ROOM x y z yaw pitch hour [key=value ...]   metres of the room, yaw 0 looks out at the street, 180 in.
//   keys: fov, rain, lamps (0..1), leaf (0..1 the door), steam, day (the eye's gain), folk (how many sit about), turns
// "bench name ROOM x y z yaw pitch hour": the card's time for the rooms, over 200 pictures.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/city_data.h"
#include "../src/city_gl.h"
#include "../src/city_people.h"
#include "../src/city_rooms_gl.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <map>
#include <sstream>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")

namespace trmod { void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); fflush(stdout); } }
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template<class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }
static float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }

static void look(city::View& v, const double* eye, float yaw, float pitch, float hour, float fov, int W, int H) {
    const float D = 3.14159265f / 180.f, cy = cosf(yaw * D), sy = sinf(yaw * D), cp = cosf(pitch * D), sp = sinf(pitch * D);
    const float f[3] = {sy * cp, -sp, cy * cp}, r[3] = {cy, 0, -sy}, up[3] = {-sy * sp, -cp, -cy * sp};
    for (int k = 0; k < 3; ++k) { v.rows[k] = r[k]; v.rows[4 + k] = up[k]; v.rows[8 + k] = -f[k]; }
    v.rows[3] = float(eye[0]); v.rows[7] = float(-eye[1]); v.rows[11] = float(eye[2]);
    memset(v.proj, 0, sizeof v.proj);
    const float t = 1.f / tanf(fov * .5f * D), zn = 32.f, zf = 1.2e6f;
    v.proj[0] = t * H / W; v.proj[5] = t; v.proj[10] = -(zf + zn) / (zf - zn); v.proj[11] = -1; v.proj[14] = -2 * zf * zn / (zf - zn);
    v.width = W; v.height = H;
    const float q = hour < 12 ? (8.f - hour) / 3.5f : (hour - 17.f) / 4.f;
    v.night = ease(q); v.amber = ease(q / .51f) * (1 - ease((q - .51f) / .4f)); v.lamps = ease((q - .39f) / .29f); v.hour = hour;
    const float day[3] = {.50f, .62f, .76f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k) v.mist[k] = (day[k] * (1 - v.night) + dark[k] * v.night) * (1 - .55f * v.amber) + .55f * v.amber * dusk[k] * (1 - v.night * .7f);
    v.mist[3] = 1; v.clear = 900000.f; v.reach = 1.1e6f;
}

int wmain(int argc, wchar_t** a) {
    if (argc < 6) { puts("roomview FOLDER WIDTH HEIGHT VIEWS.txt OUT_DIR"); return 2; }
    const int W = _wtoi(a[2]), H = _wtoi(a[3]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"roomview"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"roomview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB"))) if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);
    unsigned fb, rb[2];
    get<void(__stdcall*)(int, unsigned*)>("glGenFramebuffers")(1, &fb);
    get<void(__stdcall*)(int, unsigned*)>("glGenRenderbuffers")(2, rb);
    auto bindr = get<void(__stdcall*)(unsigned, unsigned)>("glBindRenderbuffer");
    auto stor = get<void(__stdcall*)(unsigned, unsigned, int, int)>("glRenderbufferStorage");
    auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, unsigned)>("glFramebufferRenderbuffer");
    auto bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    auto finish = get<void(__stdcall*)()>("glFinish");
    auto err = get<unsigned(__stdcall*)()>("glGetError");
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, W, H);
    bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, W, H);
    bindf(0x8D40, fb);
    att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);
    get<void(__stdcall*)(unsigned)>("glEnable")(0x8DB9);
    auto view = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    // What each part costs: time, the process' own memory, the most it ever had, the card's memory (where the driver says so).
    double last = 0;
    auto cost = [&](const char* what) {
        finish();
        LARGE_INTEGER now, per;
        QueryPerformanceCounter(&now); QueryPerformanceFrequency(&per);
        const double t = double(now.QuadPart) * 1000 / double(per.QuadPart);
        PROCESS_MEMORY_COUNTERS_EX m = {};
        m.cb = sizeof m;
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
        int all = 0, left = 0;
        const auto geti = get<void(__stdcall*)(unsigned, int*)>("glGetIntegerv");
        geti(0x9048, &all); geti(0x9049, &left);
        err();
        printf("cost %-8s %7.0f ms, own memory %5.0f MB (most %5.0f), working set %5.0f MB, card in use %6.0f MB\n", what, last > 0 ? t - last : 0., double(m.PrivateUsage) / 1048576, double(m.PeakPagefileUsage) / 1048576, double(m.WorkingSetSize) / 1048576, double(all - left) / 1024);
        last = t;
    };
    std::string why;
    cost("nothing");
    if (!city::open(a[1], load, why)) { printf("not opened: %s\n", why.c_str()); return 1; }
    cost("city");
    if (!city::people_open(a[1], load, why)) printf("no people: %s\n", why.c_str());
    city::place(0, 0, 0);
    cost("people");
    if (!roomgl::open(a[1], load, why)) { printf("no rooms: %s\n", why.c_str()); return 1; }
    cost("rooms");
    size_t np = 0, ns = 0;
    const auto* plan = roomgl::file()->get<rooms::Plan>("PLAN", np);
    const auto* seat = roomgl::file()->get<rooms::Seat>("SEAT", ns);
    FILE* in = nullptr;
    if (_wfopen_s(&in, a[4], L"r") || !in) { puts("no views"); return 1; }
    char line[500];
    std::vector<unsigned char> px(size_t(W) * H * 4);
    double seconds = 40;
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string name, room, more;
        if (!(s >> name) || name[0] == '#') continue;
        const bool bench = name == "bench";
        if (bench) s >> name;
        float x, y, z, yaw, pitch, hour;
        if (!(s >> room >> x >> y >> z >> yaw >> pitch >> hour)) { printf("bad view %s", line); continue; }
        std::map<std::string, float> k;
        while (s >> more) if (const size_t e = more.find('='); e != std::string::npos) k[more.substr(0, e)] = float(atof(more.c_str() + e + 1));
        const auto key = [&](const char* n, float d) { const auto i = k.find(n); return i == k.end() ? d : i->second; };
        int r = -1;
        for (size_t i = 0; i < np; ++i) if (room == std::string(plan[i].name, strnlen(plan[i].name, 16)) && roomgl::house(int(i))) r = int(i);
        if (r < 0) { printf("no room %s\n", room.c_str()); continue; }
        const rooms::House& h = *roomgl::house(r);
        const double eye[3] = {h.o[0] + (h.along[0] * x + h.along[1] * z) * 434., h.o[1] + y * 434., h.o[2] + (h.along[1] * x - h.along[0] * z) * 434.};
        const auto way = [&](float deg) {                    // of the room as a yaw of the level: 0 north, 90 east
            const float t = deg * .01745329f, dx = sinf(t), dz = cosf(t);
            return atan2f(h.along[0] * dx + h.along[1] * dz, h.along[1] * dx - h.along[0] * dz) * 57.29578f;
        };
        city::View v;
        std::vector<roomgl::State> state(np);
        state[size_t(r)].lamps = key("lamps", 1);
        state[size_t(r)].leaf[0] = key("leaf", 0);
        state[size_t(r)].steam = key("steam", 0);
        state[size_t(r)].day = key("day", state[size_t(r)].day);
        std::vector<city::Person> folk;
        int left = int(key("folk", 0));
        for (uint32_t i = 0; i < plan[r].seats[1] && left > 0; ++i) {
            const auto& q = seat[plan[r].seats[0] + (i * 7) % plan[r].seats[1]];
            city::Person e = {};
            const float up = q.high * 434.f;
            e.now.p[0] = float(h.o[0] + (h.along[0] * q.p[0] + h.along[1] * q.p[2]) * 434.); e.now.p[1] = h.o[1] + q.p[1] * 434.f + up;
            e.now.p[2] = float(h.o[2] + (h.along[1] * q.p[0] - h.along[0] * q.p[2]) * 434.);
            e.now.yaw = way(q.yaw * 57.29578f) * .01745329f;
            e.now.act = uint8_t(q.act); e.now.since = 2.f + i;
            e.was = e.now; e.before = e.now.act;
            e.look = uint16_t(city::people_look("", 77 + i * 131));
            folk.push_back(e);
            --left;
        }
        std::vector<double> ms;
        const auto frame = [&]() {
            look(v, eye, way(yaw), pitch, hour, key("fov", 62), W, H);
            v.rain = key("rain", 0); v.wet = v.rain;
            v.seconds = seconds; seconds += 1 / 60.;
            bindf(0x8D40, fb); view(0, 0, W, H);
            get<void(__stdcall*)(float, float, float, float)>("glClearColor")(v.mist[0], v.mist[1], v.mist[2], 1);
            get<void(__stdcall*)(unsigned)>("glClear")(0x4100);
            roomgl::set(state, {}, {});
            city::people(folk.data(), unsigned(folk.size()), 1.f);
            city::draw(v);
            roomgl::glass(v);
        };
        for (int i = 0; i < (bench ? 200 : 8); ++i) { frame(); finish(); if (i > 8) ms.push_back(roomgl::milliseconds()); }
        if (bench) {
            std::sort(ms.begin(), ms.end());
            printf("%-14s rooms: median %.3f ms, p95 %.3f, worst %.3f; the city %.2f ms\n", name.c_str(), ms[ms.size() / 2], ms[ms.size() * 95 / 100], ms.back(), city::stats().gpu_ms);
            continue;
        }
        get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels")(0, 0, W, H, 0x80E1, 0x1401, px.data());
        wchar_t path[500];
        swprintf_s(path, L"%ls\\%hs.bmp", a[5], name.c_str());
        FILE* o = nullptr;
        if (!_wfopen_s(&o, path, L"wb") && o) {
            BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + px.size()), 0, 0, 54};
            BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(px.size())};
            fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
        }
        printf("%-14s rooms %.3f ms, all %.2f ms%s\n", name.c_str(), roomgl::milliseconds(), city::stats().gpu_ms, err() ? "  GL ERROR" : "");
    }
    fclose(in);
    roomgl::close();
    city::close();
    return 0;
}
