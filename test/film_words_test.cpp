// Offline test for the words over a film (film_words.cpp): at every size of window and in both languages they stay in the picture and off
// each other, no line of our films is longer than two rows of its bar, pixels are made anew only when they change, and the key that leaves a
// film wants to be held. With a folder and a picture as arguments it writes what it draws over that picture.
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/film.h"
#include "../src/film_words.h"
#include "../src/game_tr1.h"
#include "../src/hud.h"
#include "../src/keys.h"
#include "../src/look.h"
#include "../tools/uiio.inl"

namespace trmod {
uint8_t* g_base = nullptr;
bool game_focused() { return false; }
void log(const char*, ...) {}
bool quest_in_korean() { return false; }
}
using namespace trmod;

static int g_bad = 0;
static void check(bool ok, const std::string& what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++g_bad;
}
static void device(int d) {
    static uint8_t dll[tr1::RVA_IFACE_PTR + 16], iface[0x1000];
    static const int32_t modern[14][3] = {{1, 0x2B, 0x6A}, {2, 0x27, 0x6B}, {4, 0x15, 0x68}, {8, 0x18, 0x69}, {0x80, 0x0A, 0x5E}, {0x10, 0x04, 0x5C}, {0x40, 0x19, 0x5F},
        {0x20, 0x6D, 0x66}, {0x200, 0x6E, 0x65}, {0x1000, 0x09, 0x5D}, {0x80000, 0x1A, 0x75}, {0x20000000, 0x17, 0x60}, {0x40000000, 0x08, 0x64}, {0x2000000, 0x6C, 0x67}};
    memcpy(iface + tr1::IFACE_BINDINGS, modern, sizeof modern);
    memcpy(iface + tr1::IFACE_BINDINGS + sizeof modern, modern, sizeof modern);
    iface[tr1::IFACE_FLAGS] = 2;
    iface[tr1::IFACE_PAD_SCHEME] = uint8_t(d);
    *reinterpret_cast<uint8_t**>(dll + tr1::RVA_IFACE_PTR) = iface;
    g_base = dll;
    keys::tick();
}
static std::wstring wide(const std::string& s) {
    std::wstring o(s.size() + 1, 0);
    o.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], int(o.size()))));
    return o;
}
static float bar_of(int w, int h) { const float b = .5f * (1.f - float(w) / 2.37f / float(h)); return b > .004f ? b : 0; }

struct Text { std::string film; std::wstring en, ko; bool said; int over = 0; };      // over: words over the game after a film, gone after so many ms
static std::string g_unsaid;            // films whose line "shown" is no whole sentence: the menu's page writes another behind it
static std::vector<Text> texts() {
    std::vector<Text> out;
    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW(L"laras_home\\films\\*.film", &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::ifstream in(std::wstring(L"laras_home\\films\\") + f.cFileName, std::ios::binary);
        const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const films::Reader r(all, [](const std::string&, const std::string&, float* v) { v[0] = v[1] = v[2] = v[3] = 0; return true; });
        char name[64];
        sprintf_s(name, "%ls", f.cFileName);
        for (const std::string* w : {&r.film.whenEn, &r.film.whenKo}) if (w->empty() || w->back() != '.') { g_unsaid += std::string(" ") + name; break; }
        for (const auto& s : r.film.shots) {
            for (const auto& c : s.captions) out.push_back({name, wide(c.en), wide(c.ko), false});
            for (const auto& l : s.lines) out.push_back({name, wide(l.en), wide(l.ko), true});
        }
        if (r.film.coda.length > 0) out.push_back({name, wide(r.film.coda.en), wide(r.film.coda.ko), false, r.film.coda.at + r.film.coda.length});
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return out;
}

static void rows(const std::vector<Text>& all) {
    Gdiplus::Bitmap dot(1, 1, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&dot);
    look::prepare(g);
    size_t most = 0, plate = 0, place = 0;
    for (const auto& t : all) for (int k = 0; k < 2; ++k) {
        const look::Page p = look::page(g, 1920, 1080, 0, k == 1);
        const std::wstring& s = k ? t.ko : t.en;
        if (!t.said) { place = (std::max)(place, look::level(p, s, look::Speech, 1100).size()); continue; }
        most = (std::max)(most, look::level(p, s, look::Speech, 1560).size());
        plate = (std::max)(plate, look::level(p, s, look::Speech, 1130).size());
    }
    check(all.size() > 20, std::to_string(all.size()) + " lines and captions of our films read");
    check(most <= 2, "no line is longer than two rows of the bar (" + std::to_string(most) + "), on a plate " + std::to_string(plate));
    std::string late;
    for (const auto& t : all) if (t.over > 4000) late += " " + t.film + " " + std::to_string(t.over);
    check(late.empty(), "words over the game after a film are gone within four seconds" + (late.empty() ? "" : ":" + late));
    check(g_unsaid.empty(), "every film says in whole sentences when it is shown" + (g_unsaid.empty() ? "" : ":" + g_unsaid));
    check(place <= 2, "no caption is longer than two rows (" + std::to_string(place) + ")");
}

struct Size { int w, h; };
static const Size kSizes[] = {{960, 540}, {1024, 768}, {1280, 800}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {3440, 1440}, {3840, 2160}, {5120, 1440}, {2160, 1000}, {1920, 960}};
// What is painted of a sheet, in pixels of the window: its cells are higher than its letters.
struct Box { int x0 = 1 << 20, y0 = 1 << 20, x1 = 0, y1 = 0; };
static Box painted(const filmwords::Sheet& s) {
    Box b;
    for (int y = 0; y < s.h; ++y) for (int x = 0; x < s.w; ++x) if ((s.bgra[size_t(y) * size_t(s.w) + size_t(x)] >> 24) > 8) {
        b.x0 = (std::min)(b.x0, s.x + x); b.x1 = (std::max)(b.x1, s.x + x + 1); b.y0 = (std::min)(b.y0, s.y + y); b.y1 = (std::max)(b.y1, s.y + y + 1);
    }
    return b;
}
static bool apart(const Box& a, const Box& b) { return a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 || b.y1 <= a.y0; }
static void places(const std::vector<Text>& all) {
    bool in = true, off = true, black = true, over = true, top = true, there = true;
    for (const auto& z : kSizes) for (int k = 0; k < 2; ++k) for (size_t i = 0; i < all.size(); ++i) {
        filmwords::Say s;
        s.korean = k == 1; s.bar = bar_of(z.w, z.h); s.hint = 1; s.held = .5f; s.said = .2f;
        for (size_t j = 0; j < all.size() && (s.caption.empty() || s.line.empty()); ++j) {
            const auto& t = all[(i + j) % all.size()];
            auto& to = t.said ? s.line : s.caption;
            if (to.empty()) to = k ? t.ko : t.en;
        }
        const filmwords::Sheet* q = filmwords::draw(s, z.w, z.h);
        Box box[filmwords::Parts];
        for (int a = 0; a < filmwords::Parts; ++a) {
            box[a] = painted(q[a]);
            in = in && q[a].x >= 0 && q[a].y >= 0 && q[a].x + q[a].w <= z.w && q[a].y + q[a].h <= z.h;
            there = there && q[a].w > 0 && q[a].density > .99f && q[a].bgra.size() == size_t(q[a].w) * size_t(q[a].h);
            for (int b = 0; b < a; ++b) if (off && !apart(box[a], box[b])) { off = false; printf("      %d on %d at %d x %d%s\n", a, b, z.w, z.h, k ? " ko" : " en"); }
        }
        const float edge = float(z.h) * (1 - s.bar), scale = (std::min)(z.w / 1920.f, z.h / 1080.f);
        if (s.bar * float(z.h) / scale >= 112) black = black && float(box[filmwords::Line].y0) >= edge && box[filmwords::Line].y1 <= z.h - int(8 * scale);
        const Box& c = box[filmwords::Caption];
        if (s.bar * float(z.h) / scale >= 112) over = over && (float(c.y0) >= edge || float(c.y1) < edge);      // in the black, or wholly over it: never across its edge
        s.line.clear();
        const auto& alone = filmwords::draw(s, z.w, z.h)[filmwords::Caption];
        if (s.bar * float(z.h) / scale >= 112) over = over && float(painted(alone).y0) >= edge;
        if (s.bar * float(z.h) / scale >= 76) top = top && float(q[filmwords::Hint].y + q[filmwords::Hint].h) < float(z.h) * s.bar + 4;
    }
    check(in, "everything is in the picture, at eleven sizes, in both languages");
    check(there, "and all three are drawn");
    check(off, "nothing stands on anything else");
    check(black, "what is said stands in the lower bar where there is one");
    check(over, "a place and a year stand in the lower bar as well, alone always");
    check(top, "the key stands in the upper bar");
}
static void anew() {
    filmwords::Say s;
    s.caption = L"Kingsmere. A few days later."; s.line = L"No."; s.bar = .125f; s.hint = 1;
    const auto serial = [&](int k) { return filmwords::draw(s, 1920, 1080)[k].serial; };
    const unsigned a = serial(0), b = serial(1), c = serial(2);
    s.caption_in = .4f; s.hint = .3f;
    check(serial(0) == a && serial(1) == b && serial(2) == c, "coming and going changes no pixels");
    check(std::fabs(filmwords::draw(s, 1920, 1080)[0].density - .4f) < 1e-4f, "only how dense they are drawn");
    s.held = .5f;
    check(serial(2) != c && serial(0) == a && serial(1) == b, "the key held: its bar alone is drawn anew");
    s.line = L"Any fruit?";
    check(serial(1) != b && serial(0) == a, "another line: that alone");
    const unsigned d = serial(2);
    device(0);
    check(serial(2) != d, "a pad in her hands: its own button");
    device(5);
    s.line.clear(); s.caption.clear(); s.hint = 0;
    const auto* q = filmwords::draw(s, 1920, 1080);
    check(q[0].density <= 0 && q[1].density <= 0 && q[2].density <= 0, "nothing to say: nothing is drawn");
}
static void leave() {
    filmwords::Leave l;
    uint64_t t = 1000000;
    bool out = false;
    const auto run = [&](bool down, bool any, int ms) { for (int i = 0; i < ms; i += 20) out = l.step(true, down, any, t += 20) || out; };
    l.reset();
    run(true, true, 4000);
    check(!out && l.hint() <= 0 && l.held() <= 0, "a key still down from before the film does nothing");
    run(false, false, 200);
    run(false, true, 100);
    check(l.hint() > .3f && !out, "any key shows which one leaves it");
    run(false, false, 1500);
    check(l.hint() > .99f, "for a while");
    run(false, false, 2500);
    check(l.hint() <= 0, "and then it is gone");
    run(true, true, 700);
    check(!out && l.held() > .3f && l.held() < .6f && l.hint() > .99f, "held: the bar fills");
    run(false, false, 100);
    check(!out && l.held() <= 0, "let go too early: the film goes on");
    run(true, true, 1700);
    check(out, "held for a second and a half: she has left it");
    l.reset();
    run(false, false, 40);
    out = l.step(true, true, true, t += 20);
    check(!out && l.pressed(), "a fresh press is told at once, for films that any key ends");
    l.step(true, true, true, t += 20);
    check(!l.pressed(), "once");
}
static void pictures(const std::wstring& folder, const std::wstring& ground, const std::vector<Text>& all) {
    // 5: a place, a line and the key; 0: the same with a pad; 6: a place alone; 7: a place and a short line
    for (const auto& z : kSizes) for (int k = 0; k < 2; ++k) for (int d : {5, 0, 6, 7}) {
        if (d != 5 && z.w != 1920 && z.w != 3440) continue;
        device(d ? 5 : 0);
        filmwords::Say s;
        s.korean = k == 1; s.bar = bar_of(z.w, z.h); s.hint = d < 6 ? 1.f : 0.f; s.held = .45f;
        size_t longest = 0;
        for (const auto& t : all) if (!t.said && s.caption.empty() && t.film == "before_caves.film") s.caption = k ? t.ko : t.en;
        for (const auto& t : all) if (t.said && t.en.size() > longest) { longest = t.en.size(); s.line = k ? t.ko : t.en; }
        if (d == 6) s.line.clear();
        if (d == 7) s.line = k ? L"\ub2eb\ud78c \ucc99\ud558\ub294 \uac70\uc608\uc694." : L"It only looks shut.";
        uiio::Picture p(z.w, z.h, ground);
        if (s.bar > 0) {
            Gdiplus::SolidBrush b(Gdiplus::Color(255, 0, 0, 0));
            const float bar = s.bar * float(z.h);
            p.g->FillRectangle(&b, 0.f, 0.f, float(z.w), bar);
            p.g->FillRectangle(&b, 0.f, float(z.h) - bar, float(z.w), bar + 1);
        }
        const filmwords::Sheet* q = filmwords::draw(s, z.w, z.h);
        for (int i = 0; i < filmwords::Parts; ++i) {
            if (q[i].density <= 0 || q[i].w <= 0) continue;
            std::vector<uint32_t> px = q[i].bgra;
            Gdiplus::Bitmap o(q[i].w, q[i].h, q[i].w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(px.data()));
            p.g->DrawImage(&o, Gdiplus::Rect(q[i].x, q[i].y, q[i].w, q[i].h), 0, 0, q[i].w, q[i].h, Gdiplus::UnitPixel);
        }
        p.save(folder + L"\\w" + std::to_wstring(z.w) + L"x" + std::to_wstring(z.h) + (k ? L"_ko" : L"_en") + (d == 5 ? L".jpg" : d == 0 ? L"_pad.jpg" : d == 6 ? L"_alone.jpg" : L"_short.jpg"));
    }
}

int wmain(int n, wchar_t** a) {
    look::ready();
    device(5);
    const auto all = texts();
    if (n > 2) { pictures(a[1], a[2], all); return 0; }
    rows(all);
    places(all);
    anew();
    leave();
    printf(g_bad ? "%d FAILED\n" : "all good\n", g_bad);
    return g_bad ? 1 : 0;
}
