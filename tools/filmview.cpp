// A film without the game: stills, a sheet, or a small film of a .film file, by the same renderer the game uses.
//   filmview ROOT DATA FILM.film WIDTH HEIGHT OUT_DIR stills [SHOT ...]       three pictures of each shot
//   filmview ROOT DATA FILM.film WIDTH HEIGHT OUT_DIR at SHOT MS [MS ...]     single moments
//   filmview ROOT DATA FILM.film WIDTH HEIGHT OUT_DIR film [FROM TO]          an mp4 of these shots, 30 pictures a second (ffmpeg)
//   filmview ROOT DATA FILM.film WIDTH HEIGHT OUT_DIR numbers [FROM TO]       every picture of these shots: which points of it have no number
// ROOT holds sets\ and models\, DATA people.trp and people.tex (- : nobody). WORLD=first,snow,companion:callum in the environment: what holds.
// LANG_=ko: Korean captions. TIMES=1: milliseconds of the card for every still.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../src/city_data.h"
#include "../src/city_gl.h"
#include "../src/city_people.h"
#include "../src/film_gl.h"
#include "../src/film_stage.h"
#include "../src/made.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdiplus.lib")

namespace trmod { void log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); fflush(stdout); } }
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement = 1; }
using namespace trmod;
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template<class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }

static std::wstring wide(const std::string& s) { std::wstring o(s.size() + 1, 0); o.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], int(o.size())))); return o; }
static std::vector<unsigned char> slurp(const wchar_t* p) {
    std::vector<unsigned char> b; FILE* f = nullptr;
    if (_wfopen_s(&f, p, L"rb") || !f) return b;
    fseek(f, 0, SEEK_END); b.resize(size_t(ftell(f))); fseek(f, 0, SEEK_SET);
    if (!b.empty()) b.resize(fread(b.data(), 1, b.size(), f));
    fclose(f);
    return b;
}
static void words(std::vector<unsigned char>& px, int W, int H, const std::wstring& t, float y, float size, bool caption, float much) {
    if (t.empty() || much <= 0) return;
    using namespace Gdiplus;
    Bitmap b(W, H, -W * 4, PixelFormat32bppRGB, px.data() + size_t(W) * 4 * (H - 1));       // the rows run from below
    Graphics g(&b);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    FontFamily face(caption ? L"Georgia" : L"Malgun Gothic"), other(L"Malgun Gothic");
    bool east = false;
    for (wchar_t c : t) east = east || c > 0x1100;
    Font f(east ? &other : &face, size * H, FontStyleRegular, UnitPixel);
    StringFormat s; s.SetAlignment(StringAlignmentCenter); s.SetLineAlignment(StringAlignmentCenter);
    const RectF r(W * .08f, (y - .1f) * H, W * .84f, .2f * H);
    SolidBrush dark(Color(BYTE(170 * much), 0, 0, 0)), pale(Color(BYTE(255 * much), 244, 240, 230));
    RectF d = r; d.Offset(H * .002f, H * .0025f);
    g.DrawString(t.c_str(), -1, &f, d, &s, &dark);
    g.DrawString(t.c_str(), -1, &f, r, &s, &pale);
}

int wmain(int argc, wchar_t** a) {
    if (argc < 8) { puts("filmview ROOT DATA FILM.film WIDTH HEIGHT OUT_DIR stills|at|film ..."); return 2; }
    setvbuf(stdout, nullptr, _IONBF, 0);
    ULONG_PTR gdi = 0; Gdiplus::GdiplusStartupInput in_; Gdiplus::GdiplusStartup(&gdi, &in_, nullptr);
    const int W = _wtoi(a[4]), H = _wtoi(a[5]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"filmview"; wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"filmview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB"))) if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);

    unsigned fb = 0, tx[3] = {};
    get<void(__stdcall*)(int, unsigned*)>("glCreateFramebuffers")(1, &fb);
    get<void(__stdcall*)(unsigned, int, unsigned*)>("glCreateTextures")(0x0DE1, 3, tx);
    get<void(__stdcall*)(unsigned, int, unsigned, int, int)>("glTextureStorage2D")(tx[0], 1, 0x8C43, W, H);
    get<void(__stdcall*)(unsigned, int, unsigned, int, int)>("glTextureStorage2D")(tx[1], 1, 0x81A6, W, H);
    get<void(__stdcall*)(unsigned, int, unsigned, int, int)>("glTextureStorage2D")(tx[2], 1, 0x81A6, W, H);
    auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, int)>("glNamedFramebufferTexture");
    att(fb, 0x8CE0, tx[0], 0); att(fb, 0x8D00, tx[1], 0);
    auto bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    auto finish = get<void(__stdcall*)()>("glFinish");
    auto read = get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    auto clearc = get<void(__stdcall*)(float, float, float, float)>("glClearColor");
    auto clear = get<void(__stdcall*)(unsigned)>("glClear");
    auto port = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    get<void(__stdcall*)(unsigned)>("glEnable")(0x8DB9);
    bindf(0x8D40, fb); port(0, 0, W, H);
    g_once.open(load);

    filmstage::root(a[1]);
    { wchar_t g[300]; filmstage::game(GetEnvironmentVariableW(L"GAME", g, 300) ? g : L"game"); }       // a copy; never the installed one
    // There are no voices here: whoever speaks moves the mouth as if somebody read out numbers.
    filmstage::voices([](const char*, const char*, int* steps) -> const uint8_t* {
        static uint8_t loud[1000];
        for (int k = 0; k < 1000; ++k) { const float t = k * .02f, v = std::sin(t * 13.f) * (.6f + .4f * std::sin(t * 3.1f)); loud[k] = uint8_t(v > 0 ? v * 200 : 0); }
        *steps = 1000;
        return loud;
    });
    std::string why;
    const auto text = slurp(a[3]);
    films::Film film = films::read(std::string(text.begin(), text.end()), &filmstage::mark);
    for (const auto& s : film.wrong) printf("wrong: %s\n", s.c_str());
    std::set<std::string> truth;
    { char e[600] = {}; GetEnvironmentVariableA("WORLD", e, 600); std::istringstream s(e); for (std::string t; std::getline(s, t, ',');) truth.insert(t); }
    const films::World world = [&](const films::Cond& c) { return truth.count(c.arg.empty() ? c.what : c.what + ":" + c.arg) != 0; };
    std::vector<films::Cast> cast;
    const auto shots = films::resolve(film, world, {}, &cast);
    printf("%s: %zu shots, %.1f s, %zu in the cast\n", film.name.c_str(), shots.size(), films::length(shots) * .001, cast.size());
    if (shots.empty()) return 1;
    bool folk = false;
    for (const auto& c : cast) folk = folk || c.kind == "person";
    filmstage::motions(film.name);
    if (folk && wcscmp(a[2], L"-") && !city::people_open(a[2], load, why)) printf("no people: %s\n", why.c_str());
    filmgl::all_the_time(true);
    if (!filmgl::open(load, why)) printf("no effects: %s\n", why.c_str());
    char env[8] = {};
    const bool times = GetEnvironmentVariableA("TIMES", env, 8) != 0, ko = GetEnvironmentVariableA("LANG_", env, 8) && env[0] == 'k';
    for (const auto& s : shots) filmgl::sky_ahead(s.air.v[films::Air::Hour], s.air.v[films::Air::Cloud], s.air.v[films::Air::Rain]);
    std::vector<unsigned char> px(size_t(W) * H * 4);
    double clock = 20;
    const auto frame = [&](size_t i, float ms) {
        const films::Shot& s = shots[i];
        if (!filmstage::open(s.set, load, why)) { printf("shot %d: set %s: %s\n", s.number, s.set.c_str(), why.c_str()); return false; }
        const filmstage::Scene scene{&s, &cast, ms, clock, i + 1 < shots.size() ? &shots[i + 1] : nullptr};
        bindf(0x8D40, fb); port(0, 0, W, H);
        clearc(0, 0, 0, 1); clear(0x4100);
        filmgl::picture(scene, nullptr, W, H);                            // the same way as in the game
        bindf(0x8D40, fb);
        return true;
    };
    const auto lettered = [&](size_t i, float ms) {
        read(0, 0, W, H, 0x80E1, 0x1401, px.data());
        const films::Shot& s = shots[i];
        for (const auto& c : s.captions) if (ms >= c.at && ms < c.at + c.length) words(px, W, H, wide(ko ? c.ko : c.en), .82f, .038f, true, films::clamp01((ms - c.at) / 600));
        for (size_t k = 0; k < s.lines.size(); ++k) if (ms >= s.begin[k] && ms < s.begin[k] + s.lasts[k]) words(px, W, H, wide(ko ? s.lines[k].ko : s.lines[k].en), .92f, .034f, false, 1);
    };
    const auto still = [&](size_t i, float ms, const wchar_t* name) {
        // It runs up to the moment: who changes from one thing he does to the next needs .4 s of film for it.
        for (int k = 15; k >= 0; --k) { if (!frame(i, (std::max)(0.f, ms - float(k) * 33.3f))) return; finish(); clock += 1 / 30.; }
        if (times) { double best = 1e9; for (int k = 0; k < 24; ++k) { frame(i, ms); SwapBuffers(dc); finish(); if (k > 8) best = (std::min)(best, filmstage::milliseconds()); } printf("shot %d at %.0f: set %.2f ms, effects %.2f ms\n", shots[i].number, ms, best, filmgl::milliseconds()); }
        lettered(i, ms);
        wchar_t path[600];
        swprintf_s(path, L"%ls\\%ls.bmp", a[6], name);
        FILE* o = nullptr;
        if (_wfopen_s(&o, path, L"wb") || !o) return;
        BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + px.size()), 0, 0, 54};
        BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(px.size())};
        fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(px.data(), 1, px.size(), o); fclose(o);
        const unsigned e = get<unsigned(__stdcall*)()>("glGetError")();
        printf("%ls%s\n", path, e ? "  GL ERROR" : "");
    };
    const std::wstring what = a[7];
    wchar_t name[80];
    if (what == L"check") {                                                   // may this viewer take the old one's place? One picture with everything in it
        for (int k = 0; k < 6; ++k) { if (!frame(0, 900 + k * 33.f)) return 1; finish(); clock += 1 / 30.; }
        read(0, 0, W, H, 0x80E1, 0x1401, px.data());
        double sum = 0, square = 0;
        for (size_t i = 0; i < px.size(); i += 4) { const double v = (px[i] + px[i + 1] + px[i + 2]) / 3.; sum += v; square += v * v; }
        const double n = double(px.size() / 4), mean = sum / n, spread = std::sqrt((std::max)(0., square / n - mean * mean));
        const unsigned e = get<unsigned(__stdcall*)()>("glGetError")();
        const bool people = folk && city::people_ready();                   // (their programs are the town's, and change without us)
        const bool good = filmgl::whole() && people && !e && mean > 25 && mean < 235 && spread > 8;
        still(0, 1100, L"check");
        printf("check: programs %s, people %s, mean %.0f, spread %.0f, error %u: %s\n", filmgl::whole() ? "all there" : "MISSING", people ? "there" : "MISSING", mean, spread, e, good ? "good" : "BAD");
        return good ? 0 : 1;
    }
    if (what == L"at" && argc > 9) {
        for (size_t i = 0; i < shots.size(); ++i) if (shots[i].number == _wtoi(a[8])) for (int k = 9; k < argc; ++k) { swprintf_s(name, L"s%02d_%05d", shots[i].number, _wtoi(a[k])); still(i, float(_wtof(a[k])), name); }
    } else if (what == L"stills") {
        std::set<int> only;
        for (int k = 8; k < argc; ++k) only.insert(_wtoi(a[k]));
        for (size_t i = 0; i < shots.size(); ++i) if (only.empty() || only.count(shots[i].number))
            for (int k = 0; k < 3; ++k) { swprintf_s(name, L"s%02d_%d", shots[i].number, k); still(i, shots[i].total * (k == 0 ? .04f : k == 1 ? .5f : .97f), name); }
    } else if (what == L"numbers") {                                          // one such point, and the lens makes a white star of it
        const int from = argc > 8 ? _wtoi(a[8]) : INT_MIN, to = argc > 9 ? _wtoi(a[9]) : argc > 8 ? from : INT_MAX;
        auto image = get<void(__stdcall*)(unsigned, int, unsigned, unsigned, int, void*)>("glGetTextureImage");
        std::vector<unsigned short> half;
        int all = 0, bad = 0;
        for (size_t i = 0; i < shots.size(); ++i) {
            if (shots[i].number < from || shots[i].number > to) continue;
            for (int k = 0; k * 1000 / 30 < shots[i].total; ++k, ++all) {
                const float ms = k * 1000.f / 30;
                if (!k) for (int q = 0; q < 3; ++q) frame(i, ms);
                if (!frame(i, ms)) break;
                clock += 1 / 30.;
                int wide_ = 0, high = 0, n = 0, x = 0, y = 0;
                const unsigned t = filmgl::drawn(wide_, high);
                if (!t) break;
                half.resize(size_t(wide_) * high * 4);
                image(t, 0, 0x1908, 0x140B, int(half.size() * 2), half.data());
                for (size_t p = 0; p < half.size(); ++p) if (p % 4 != 3 && (half[p] & 0x7C00) == 0x7C00) { if (!n) { x = int(p / 4) % wide_; y = high - 1 - int(p / 4) / wide_; } ++n; p |= 3; }
                if (n) { ++bad; printf("shot %d at %.0f: %d points without a number, the first at %.3f %.3f\n", shots[i].number, ms, n, float(x) / wide_, float(y) / high); }
            }
        }
        printf("numbers: %d pictures, %d with a point that has none\n", all, bad);
    } else if (what == L"film") {
        const int from = argc > 8 ? _wtoi(a[8]) : INT_MIN, to = argc > 9 ? _wtoi(a[9]) : argc > 8 ? from : INT_MAX;
        char cmd[900];
        sprintf_s(cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s %dx%d -r 30 -i - -vf vflip -c:v libx264 -crf 20 -preset fast -pix_fmt yuv420p \"%ls\\%s.mp4\"", W, H, a[6], film.name.c_str());
        FILE* pipe = _popen(cmd, "wb");
        int n = 0;
        for (size_t i = 0; pipe && i < shots.size(); ++i) {
            if (shots[i].number < from || shots[i].number > to) continue;
            for (int k = 0; k * 1000 / 30 < shots[i].total; ++k, ++n) {
                const float ms = k * 1000.f / 30;
                if (!k) for (int q = 0; q < 3; ++q) frame(i, ms);
                if (!frame(i, ms)) break;
                lettered(i, ms);
                fwrite(px.data(), 1, px.size(), pipe);
                clock += 1 / 30.;
            }
        }
        if (pipe) _pclose(pipe);
        printf("%d pictures\n", n);
    }
    filmstage::close();
    return 0;
}
