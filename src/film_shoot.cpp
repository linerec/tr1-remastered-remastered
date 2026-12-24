// (film_shoot.h)
#include "film_shoot.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <objidl.h>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include "common.h"
#include "game_tr1.h"

namespace trmod { namespace filmshoot {
namespace {
std::string g_folder, g_film, g_cues;
int g_fps = 30, g_sub = 0;
bool g_asked = false, g_live = false;
std::atomic<bool> g_on{false};
std::atomic<int> g_pictures{0};
std::atomic<double> g_first{0}, g_off{0};
int g_wide = 0, g_high = 0;
ULONGLONG g_began = 0;
bool g_way = false;                                                       // asked for
ULONGLONG g_way_from = 0, g_way_last = 0;

// ---- the pictures: read here, pressed and written by others
struct Picture { int number = 0, w = 0, h = 0; std::vector<uint8_t> px; };
std::mutex g_gate;
std::condition_variable g_more, g_less;
std::deque<std::unique_ptr<Picture>> g_queue;
std::vector<std::unique_ptr<Picture>> g_spare;                          // their memory is used again
int g_busy = 0;
std::atomic<int> g_failed{0};
constexpr size_t kMost = 8;
bool press(const Picture& p, const std::string& path) {
    using namespace Gdiplus;
    static ULONG_PTR token = 0;
    static const bool ok = [] { GdiplusStartupInput in; return GdiplusStartup(&token, &in, nullptr) == Ok; }();
    if (!ok) return false;
    const CLSID jpeg = {0x557cf401, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    ULONG quality = 96;
    EncoderParameters how;
    how.Count = 1;
    how.Parameter[0].Guid = EncoderQuality;
    how.Parameter[0].Type = EncoderParameterValueTypeLong;
    how.Parameter[0].NumberOfValues = 1;
    how.Parameter[0].Value = &quality;
    const int row = p.w * 4;                                             // the card counts from the lowest row
    Bitmap b(p.w, p.h, -row, PixelFormat32bppRGB, const_cast<BYTE*>(p.px.data()) + size_t(p.h - 1) * size_t(row));
    const std::wstring file(path.begin(), path.end());
    return b.GetLastStatus() == Ok && b.Save(file.c_str(), &jpeg, &how) == Ok;
}
void worker() {
    for (;;) {
        std::unique_ptr<Picture> p;
        std::string path;
        {
            std::unique_lock<std::mutex> hold(g_gate);
            g_more.wait(hold, [] { return !g_queue.empty(); });
            p = std::move(g_queue.front());
            g_queue.pop_front();
            ++g_busy;
            char name[24];
            sprintf_s(name, "\\%05d.jpg", p->number);
            path = g_folder + name;
        }
        if (!press(*p, path)) ++g_failed;
        const std::lock_guard<std::mutex> hold(g_gate);
        --g_busy;
        if (g_spare.size() < kMost) g_spare.push_back(std::move(p));
        g_less.notify_all();
    }
}
void workers() {
    static const bool once = [] {
        const unsigned n = (std::min)(6u, (std::max)(2u, std::thread::hardware_concurrency() / 3));
        for (unsigned i = 0; i < n; ++i) std::thread(worker).detach();
        return true;
    }();
    (void)once;
}

// ---- how many ticks are due, and where between two of them the picture lies
constexpr uint32_t T_TICKS_DUE = 0x80;                                   // of the program's table: int (int32* share)
using Due = int(__fastcall*)(int32_t*);
Due g_due = nullptr;
int __fastcall due(int32_t* share) {
    int32_t nobody = 0;
    if (g_due) g_due(&nobody);                                           // its own clock goes on: no hundred ticks at once behind the film
    const int n = g_fps / 30;
    g_sub = (g_sub + 1) % n;
    if (share) *share = 256 * (g_sub + 1) / n;
    return g_sub ? 0 : 1;
}
void** slot() {
    uint8_t* const table = g_base ? *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR) : nullptr;
    return table ? reinterpret_cast<void**>(table + T_TICKS_DUE) : nullptr;
}
bool put(void** where, void* what) {
    DWORD was = 0;
    if (!where || !VirtualProtect(where, sizeof *where, PAGE_READWRITE, &was)) return false;
    *where = what;
    VirtualProtect(where, sizeof *where, was, &was);
    return true;
}
std::string quoted(const std::string& s) {
    std::string o = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        if (static_cast<unsigned char>(c) >= 32) o += c;
    }
    return o + "\"";
}
}   // namespace

bool way(const std::string& folder) {
    if (g_asked || !ask(folder, 30)) return false;
    g_asked = false;
    g_way = true;
    return true;
}
void way_on(const std::string& film) {
    if (!g_way || on()) return;
    g_way = false;
    workers();
    g_film = film;
    g_pictures = 0; g_failed = 0;
    g_way_from = GetTickCount64(); g_way_last = 0;
}
bool ask(const std::string& folder, int fps) {
    if (on() || folder.size() < 4 || folder.size() > 200 || folder[1] != ':' || (fps != 30 && fps != 60)) return false;
    for (const char c : folder) if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126) return false;
    std::string clean = folder;
    for (char& c : clean) if (c == '/') c = '\\';
    while (clean.size() > 3 && clean.back() == '\\') clean.pop_back();
    for (size_t i = 3; i <= clean.size(); ++i) if (i == clean.size() || clean[i] == '\\') CreateDirectoryA(clean.substr(0, i).c_str(), nullptr);
    const DWORD is = GetFileAttributesA(clean.c_str());
    if (is == INVALID_FILE_ATTRIBUTES || !(is & FILE_ATTRIBUTE_DIRECTORY)) return false;
    g_folder = clean;
    g_fps = fps;
    g_asked = true;
    return true;
}
bool on() { return g_on.load(std::memory_order_acquire); }
bool wanted() { return g_asked; }
float step() { return 1000.f / float(g_fps); }
bool start(const std::string& film, bool live) {
    if (!g_asked) return false;
    g_asked = false;
    workers();
    g_film = film; g_live = live; g_cues.clear();
    g_pictures = 0; g_failed = 0; g_sub = 0; g_wide = g_high = 0;
    g_began = GetTickCount64();
    if (live) {
        void** const s = slot();
        g_due = s ? reinterpret_cast<Due>(*s) : nullptr;
        if (!g_due || !put(s, reinterpret_cast<void*>(&due))) { g_due = nullptr; log("film: %s cannot be shot: the engine's clock is not where it was", film.c_str()); return false; }
    }
    g_first = -1;
    g_on.store(true, std::memory_order_release);
    log("film: %s is shot, %d pictures a second, into %s", film.c_str(), g_fps, g_folder.c_str());
    return true;
}
void cue(const char* kind, const std::string& name, float ms, float gain, const float* at, const std::string& words, int length) {
    char t[160];
    if (at) sprintf_s(t, "\"ms\": %.0f, \"gain\": %.3f, \"at\": [%.2f, %.2f, %.2f], \"length\": %d", ms, gain, at[0], at[1], at[2], length);
    else sprintf_s(t, "\"ms\": %.0f, \"gain\": %.3f, \"length\": %d", ms, gain, length);
    g_cues += (g_cues.empty() ? "  {" : ",\n  {") + std::string("\"kind\": \"") + kind + "\", \"name\": " + quoted(name) + ", " + t + (words.empty() ? "" : ", \"words\": " + quoted(words)) + "}";
}
void swap(HDC dc) {
    const ULONGLONG now = GetTickCount64();
    if (!on()) {
        if (!g_way_from) return;
        if (now - g_way_from > 8000) {
            log("film: %s: %d pictures of the way out of it, %d could not be written", g_film.c_str(), g_pictures.load(), g_failed.load());
            g_way_from = 0;
            return;
        }
        if (g_way_last && now - g_way_last < 95) return;
        g_way_last = now;
    }
    RECT rc = {};
    const HWND w = WindowFromDC(dc);
    if (!w || !GetClientRect(w, &rc) || rc.right < 16 || rc.bottom < 16) return;
    const HMODULE lib = GetModuleHandleW(L"opengl32.dll");
    if (!lib) return;
    using Proc = PROC(WINAPI*)(LPCSTR);
    static const auto find = reinterpret_cast<Proc>(reinterpret_cast<void*>(GetProcAddress(lib, "wglGetProcAddress")));
    static const auto get = reinterpret_cast<void(WINAPI*)(unsigned, int*)>(reinterpret_cast<void*>(GetProcAddress(lib, "glGetIntegerv")));
    static const auto from = reinterpret_cast<void(WINAPI*)(unsigned)>(reinterpret_cast<void*>(GetProcAddress(lib, "glReadBuffer")));
    static const auto store = reinterpret_cast<void(WINAPI*)(unsigned, int)>(reinterpret_cast<void*>(GetProcAddress(lib, "glPixelStorei")));
    static const auto read = reinterpret_cast<void(WINAPI*)(int, int, int, int, unsigned, unsigned, void*)>(reinterpret_cast<void*>(GetProcAddress(lib, "glReadPixels")));
    static const auto target = find ? reinterpret_cast<void(WINAPI*)(unsigned, unsigned)>(reinterpret_cast<void*>(find("glBindFramebuffer"))) : nullptr;
    static const auto buffer = find ? reinterpret_cast<void(WINAPI*)(unsigned, unsigned)>(reinterpret_cast<void*>(find("glBindBuffer"))) : nullptr;
    if (!get || !from || !store || !read || !target || !buffer) return;
    std::unique_ptr<Picture> p;
    {
        std::unique_lock<std::mutex> hold(g_gate);                       // the disk is slower than the card: the film waits, it does not hurry
        g_less.wait(hold, [] { return g_queue.size() < kMost; });
        if (!g_spare.empty()) { p = std::move(g_spare.back()); g_spare.pop_back(); }
    }
    if (!p) p = std::make_unique<Picture>();
    p->w = rc.right; p->h = rc.bottom; p->number = on() ? g_pictures.load() : int(now - g_way_from);
    p->px.resize(size_t(p->w) * size_t(p->h) * 4);
    int bound = 0, pack = 0, was = 0, keep[4] = {};
    const unsigned rows[4] = {0x0D05 /*GL_PACK_ALIGNMENT*/, 0x0D02 /*GL_PACK_ROW_LENGTH*/, 0x0D03 /*GL_PACK_SKIP_ROWS*/, 0x0D04 /*GL_PACK_SKIP_PIXELS*/};
    get(0x8CAA /*GL_READ_FRAMEBUFFER_BINDING*/, &bound);
    get(0x88ED /*GL_PIXEL_PACK_BUFFER_BINDING*/, &pack);
    for (int i = 0; i < 4; ++i) { get(rows[i], &keep[i]); store(rows[i], i ? 0 : 4); }
    if (pack) buffer(0x88EB /*GL_PIXEL_PACK_BUFFER*/, 0);
    target(0x8CA8 /*GL_READ_FRAMEBUFFER*/, 0);
    get(0x0C02 /*GL_READ_BUFFER*/, &was);
    from(0x0405 /*GL_BACK*/);
    read(0, 0, p->w, p->h, 0x80E1 /*GL_BGRA*/, 0x1401 /*GL_UNSIGNED_BYTE*/, p->px.data());
    from(unsigned(was));
    target(0x8CA8, unsigned(bound));
    if (pack) buffer(0x88EB, unsigned(pack));
    for (int i = 0; i < 4; ++i) store(rows[i], keep[i]);
    g_wide = p->w; g_high = p->h;
    ++g_pictures;
    {
        const std::lock_guard<std::mutex> hold(g_gate);
        g_queue.push_back(std::move(p));
    }
    g_more.notify_one();
}
void finish(float length_ms) {
    if (!on()) return;
    g_on.store(false, std::memory_order_release);
    if (g_live && g_due) { put(slot(), reinterpret_cast<void*>(g_due)); g_due = nullptr; }
    {
        std::unique_lock<std::mutex> hold(g_gate);
        g_less.wait_for(hold, std::chrono::seconds(20), [] { return g_queue.empty() && !g_busy; });
        g_spare.clear();
    }
    FILE* f = nullptr;
    if (!fopen_s(&f, (g_folder + "\\cues.json").c_str(), "wb") && f) {
        fprintf(f, "{\"film\": %s, \"fps\": %d, \"pictures\": %d, \"wide\": %d, \"high\": %d, \"length\": %.0f, \"cues\": [\n%s\n]}\n", quoted(g_film).c_str(), g_fps, g_pictures.load(), g_wide, g_high, length_ms, g_cues.c_str());
        fclose(f);
    }
    const double took = double(GetTickCount64() - g_began) * .001;
    log("film: %s: %d pictures of %d x %d in %.1f s, %d could not be written", g_film.c_str(), g_pictures.load(), g_wide, g_high, took, g_failed.load());
}
double seconds(double real) {
    if (!on()) return real + g_off.load(std::memory_order_relaxed);
    if (g_first.load() < 0) g_first = real + g_off.load();
    const double now = g_first.load() + double(g_pictures.load()) / double(g_fps);
    g_off = now - real;
    return now;
}
} }
