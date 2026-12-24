// Pictures of the machines in the city, without the game.
//   machineview FOLDER GAME_1 WIDTH HEIGHT SCENES.txt OUT_DIR
// SCENES: name PLACE HOUR ex ey ez tx ty tz FOV [key=value ...]    one a line
// PLACE is box<N>, room, door or shop: eye and target in its own axes (x along the front, y up, z out of it).
// Keys: lift fig flash card key button book behind page turn coin tray hand=POSE,x,y,z,press,holds hint sub ko day=M/D
// rain
//       tv=KEYS (teletext::Set::press, _ waits a second) rec=... lid deck keys unheard hlift pager band bare light=0/1
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/city_gl.h"
#include "../src/machine_places.h"
#include "../src/machine_show.h"
#include "../src/almanac.h"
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
namespace trmod {
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    putchar('\n');
    fflush(stdout);
}
}
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
using kit::V3;
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
        p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template <class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }
static void look(city::View& v, const double* e, V3 f, float hour, float fov, int W, int H) {
    const float D = 3.14159265f / 180.f;
    const V3 l = kit::unit({f.x, -f.y, f.z}), r = kit::unit(kit::cross(l, {0, -1, 0})),
             u = kit::cross(r, l);    // level axes, y down
    const V3 row[3] = {r, u, l * -1.f};
    for (int i = 0; i < 3; ++i) {
        v.rows[4 * i] = row[i].x;
        v.rows[4 * i + 1] = row[i].y;
        v.rows[4 * i + 2] = row[i].z;
    }
    v.rows[3] = float(e[0]); v.rows[7] = float(-e[1]); v.rows[11] = float(e[2]);
    memset(v.proj, 0, sizeof v.proj);
    const float t = 1.f / tanf(fov * .5f * D), zn = 20.f, zf = 1.2e6f;
    v.proj[0] = t * H / W;
    v.proj[5] = t;
    v.proj[10] = -(zf + zn) / (zf - zn);
    v.proj[11] = -1;
    v.proj[14] = -2 * zf * zn / (zf - zn);
    v.width = W; v.height = H;
    const auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    const float q = hour < 12 ? (8.f - hour) / 3.5f : (hour - 17.f) / 4.f;
    v.night = ease(q);
    v.amber = ease(q / .51f) * (1 - ease((q - .51f) / .4f));
    v.lamps = ease((q - .39f) / .29f);
    v.hour = hour;
    const float day[3] = {.50f, .62f, .76f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k)
        v.mist[k] = (day[k] * (1 - v.night) + dark[k] * v.night) * (1 - .55f * v.amber) +
                    .55f * v.amber * dusk[k] * (1 - v.night * .7f);
    v.mist[3] = 1; v.clear = 900000.f; v.reach = 1.1e6f;
}
static std::wstring wide(const std::string& s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), int(w.size()));
    for (auto& c : w)
        if (c == L'_') c = L' ';
    return w;
}

int wmain(int argc, wchar_t** a) {
    if (argc < 7) { puts("machineview FOLDER GAME_1 WIDTH HEIGHT SCENES.txt OUT_DIR"); return 2; }
    const int W = _wtoi(a[3]), H = _wtoi(a[4]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"machineview";
    wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"machineview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {
        sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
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
    // Twice the size: the game smooths its picture, here the halving does.
    const int S = 2, WW = W * S, HH = H * S;
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, WW, HH); bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, WW, HH);
    bindf(0x8D40, fb); att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);
    en(0x8DB9);
    std::string why;
    if (!city::open(a[1], load, why)) { printf("no city: %s\n", why.c_str()); return 1; }
    city::place(0, 0, 0);
    LARGE_INTEGER f0, t0, t1;
    QueryPerformanceFrequency(&f0); QueryPerformanceCounter(&t0);
    if (!show::open(load, a[2], why)) { printf("no machines: %s\n", why.c_str()); return 1; }
    finish(); QueryPerformanceCounter(&t1);
    const auto found = places::find();
    printf("machines ready in %.0f ms, %zu boxes, shop %d, room %d, %zu plates\n",
        (t1.QuadPart - t0.QuadPart) * 1000. / f0.QuadPart, found.box.size(), found.shop_there, found.room_there,
        found.plate.size());
    std::vector<exchange::Exchange::Box> at;
    for (const auto& b : found.box) at.push_back({float(b.x / 1024), float(b.z / 1024)});
    for (unsigned r : found.row) city::hide(r, true);

    FILE* in = nullptr;
    if (_wfopen_s(&in, a[5], L"r") || !in) { puts("no scenes"); return 1; }
    char line[1200];
    std::vector<unsigned char> px(size_t(WW) * HH * 4), half(size_t(W) * H * 4);
    double seconds = 100;
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string name, place;
        double hour, e[3], t[3], fov;
        if (!(s >> name) || name[0] == '#') continue;
        if (!(s >> place >> hour >> e[0] >> e[1] >> e[2] >> t[0] >> t[1] >> t[2] >> fov)) {
            printf("bad line %s", line);
            continue;
        }
        std::map<std::string, std::string> k;
        std::string q;
        while (s >> q) {
            const size_t eq = q.find('=');
            k[q.substr(0, eq)] = eq == std::string::npos ? "1" : q.substr(eq + 1);
        }
        const auto num = [&](const char* n, double d) { return k.count(n) ? atof(k[n].c_str()) : d; };
        auto x = std::make_shared<exchange::Exchange>();
        x->place_boxes(at);
        tape::stock(*x);
        int mo = 4, da = 2;
        if (k.count("day")) sscanf_s(k["day"].c_str(), "%d/%d", &mo, &da);
        x->now.day = almanac::day_of(mo, da); x->now.second = hour * 3600;
        x->air.rain = float(num("rain", 0));
        show::Show sh;
        sh.serial = 1; sh.ko = k.count("ko") > 0;
        const bool dark = hour < 7 || hour > 18.4;
        // The nearest boxes to the scene.
        const show::Place* own = nullptr;
        int box = -1;
        if (place.compare(0, 3, "box") == 0) { box = atoi(place.c_str() + 3); own = &found.box[size_t(box)];
        } else if (place == "room") own = &found.room;
        else if (place == "door") own = &found.door;
        else own = &found.shop;
        std::vector<int> order;
        for (int i = 0; i < int(found.box.size()); ++i) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](int p, int r) {
            return std::hypot(found.box[p].x - own->x, found.box[p].z - own->z) <
                   std::hypot(found.box[r].x - own->x, found.box[r].z - own->z);
        });
        for (int i = 0; i < 3; ++i) {
            auto& b = sh.box[sh.boxes++];
            b.at = found.box[order[i]];
            b.index = order[i];
            b.light = num("light", dark) != 0;
            b.door = i == 0 ? float(num("door", 0)) : 0;
        }
        sh.shop = found.shop;
        sh.shop_there = found.shop_there;
        sh.room = found.room;
        sh.door = found.door;
        sh.room_there = found.room_there;
        for (const auto& p : found.plate)
            if (sh.plates < 10 && std::hypot(p.at.x - own->x, p.at.z - own->z) < 40000) {
                auto& d = sh.plate[sh.plates++];
                d.at = p.at;
                d.at.y = city::height(float(p.at.x), float(p.at.z));
                d.street = p.street;
            }
        const std::string mode = k.count("in") ? k["in"] : "";
        if (mode == "box") {
            sh.where = show::IN_BOX;
            sh.use = 0;
        } else if (mode == "book") {
            sh.where = show::AT_BOOK;
            sh.use = 0;
        } else if (mode == "room") sh.where = show::IN_ROOM;
        else if (mode == "shop") sh.where = show::AT_SHOP;
        sh.lifted = num("lift", 0) != 0;
        if (k.count("fig")) strcpy_s(sh.figures, k["fig"].c_str());
        sh.flash = k.count("flash") > 0;
        for (int& c : sh.coins) c = -1;
        if (k.count("coins")) for (size_t i = 0; i < k["coins"].size() && i < 8; ++i) sh.coins[i] = k["coins"][i] - '0';
        if (k.count("cards")) {
            int i = 0;
            std::istringstream c(k["cards"]);
            std::string z;
            while (std::getline(c, z, ',') && i < 4) sh.cards[i++] = atoi(z.c_str());
        }
        sh.card_in = int(num("card", 0));
        sh.key = int(num("key", -1));
        sh.button = int(num("button", -1));
        sh.book = float(num("book", 0));
        sh.behind = int(num("behind", 0));
        sh.page = int(num("page", 0));
        sh.turning = float(num("turn", 0));
        sh.tray = int(num("tray", 0));
        sh.house_lifted = num("hlift", 0) != 0;
        sh.unheard = int(num("unheard", 2));
        sh.dish = num("dish", 1) != 0;
        sh.pager_there = num("pager", 1) != 0;
        sh.deck_keys = int(num("keys", 0));
        sh.lid = float(num("lid", 0));
        sh.cassette = int(num("deck", 1));
        sh.recording = num("rec", 0) != 0;
        sh.loose = float(num("loose", 0));
        sh.lying[0] = 2;
        sh.lying[1] = 3;
        sh.needle = float(num("needle", .42));
        sh.house_key = int(num("hkey", -1));
        sh.remote_key = int(num("rkey", -1));
        {
            tape::Deck d;
            x->s.deck_at = float(num("at", 120));
            sh.reels = d.mechanics(*x);
            sh.reels.counter = int(num("count", 47));
        }
        if (k.count("hand")) {
            float h[5] = {};
            char pose[16] = "";
            int holds = 0;
            for (char& c : k["hand"])
                if (c == ',') c = ' ';
            std::istringstream z(k["hand"]);
            std::string p;
            z >> p >> h[0] >> h[1] >> h[2] >> h[3] >> holds;
            (void)pose;
            sh.hand.there = true;
            sh.hand.pose = p == "point"   ? show::POINT
                           : p == "grip"  ? show::GRIP
                           : p == "flat"  ? show::FLAT
                           : p == "pinch" ? show::PINCH
                                          : show::REST;
            sh.hand.tip = {h[0], h[1], h[2]};
            sh.hand.press = h[3];
            sh.hand.holds = holds;
        }
        sh.gloves = !k.count("bare");
        sh.remote_up = k.count("held") != 0;
        if (k.count("sub")) { sh.words = wide(k["sub"]); sh.who = k.count("who") ? wide(k["who"]) : L""; }
        if (k.count("hint")) {
            std::istringstream z(k["hint"]);
            std::string p;
            while (std::getline(z, p, '|')) {
                const size_t c = p.find(':');
                sh.hint.push_back({wide(p.substr(0, c)), wide(p.substr(c + 1))});
            }
        }
        if (k.count("note")) { sh.note = wide(k["note"]); sh.note_age = 1; }
        if (k.count("up")) { sh.pager_up = true; sh.pager_line = wide(k["up"]); sh.pager_number = 12; }
        for (int i = 0; i < 2; ++i) {
            auto set = std::make_shared<teletext::Set>();
            const std::string keys = k.count("tv") ? k["tv"] : "";
            for (char c : keys) { if (c == '_') for (int j = 0; j < 20; ++j) set->tick(*x, .05); else set->press(c); }
            sh.set[i] = set;
        }
        sh.x = x;
        const kit::Mat m = show::frame(*own);
        const V3 e1 = m({float(e[0]), float(e[1]), float(e[2])}), t1_ = m({float(t[0]), float(t[1]), float(t[2])});
        const double eye[3] = {own->x + e1.x, own->y + e1.y, own->z + e1.z};
        city::View v;
        look(v, eye, t1_ - e1, float(hour), float(fov), WW, HH);
        v.rain = float(num("rain", 0)); v.wet = v.rain > 0 ? 1.f : 0.f;
        for (int i = 0; i < 42; ++i) {
            bindf(0x8D40, fb); view(0, 0, WW, HH);
            clearc(v.mist[0], v.mist[1], v.mist[2], 1); clear(0x4100);
            v.seconds = seconds; seconds += 1 / 30.;
            if (k.count("flash")) seconds = std::floor(seconds / .9) * .9 + .1;
            if (i < 6 || i > 40) city::draw(v);
            show::draw(v, sh, seconds);
            show::overlay(sh, seconds, WW, HH);
            finish();
        }
        read(0, 0, WW, HH, 0x80E1, 0x1401, px.data());
        for (int j = 0; j < H; ++j)
            for (int i = 0; i < W; ++i)
                for (int c = 0; c < 4; ++c) {
                    int sum = 0;
                    for (int b = 0; b < S; ++b)
                        for (int d = 0; d < S; ++d) sum += px[(size_t(j * S + b) * WW + i * S + d) * 4 + c];
                    half[(size_t(j) * W + i) * 4 + c] = uint8_t(sum / (S * S));
                }
        wchar_t path[500];
        swprintf_s(path, L"%ls\\%hs.bmp", a[6], name.c_str());
        FILE* o = nullptr;
        if (!_wfopen_s(&o, path, L"wb") && o) {
            BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + half.size()), 0, 0, 54};
            BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(half.size())};
            fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(half.data(), 1, half.size(), o); fclose(o);
        }
        printf("%-12s machines %.2f ms%s\n", name.c_str(), show::milliseconds(), err() ? "  GL ERROR" : "");
    }
    fclose(in);
    show::close();
    city::close();
    return 0;
}
