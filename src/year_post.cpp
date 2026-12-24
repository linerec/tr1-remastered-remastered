// See year_post.h.
#define NOMINMAX
#include "year_post.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#include "almanac.h"
#include "city_fame.h"
#include "city_press.h"
#include "hud.h"
#include "machine_gl.h"
#include "machine_paint.h"
#include "machine_synth.h"
#include "town_day.h"
#include "year.h"
#if __has_include("city_rooms_rail.h")
#include "city_rooms_rail.h"
#define POST_CARDS
#endif

namespace trmod {
void log(const char* fmt, ...);
bool cfg_testing();
namespace post {
namespace {
struct Words { const wchar_t *en, *ko; const wchar_t* in(bool k) const { return k ? ko : en; } };
struct Row { uint8_t kind; int8_t chapter; int16_t first, last; uint8_t step; Words who, text[4], note; };
const Row kRow[] = {
#include "post_words.inl"
};
constexpr int kRows = int(sizeof kRow / sizeof *kRow), kShown = 9;
static_assert(kRows <= 64, "a bit for each");
enum Kind : uint8_t { Letter, Typed, Card_, Bill, Invitation, Child, Parcel, Own };

// kept().card[7]: the letters in the order they came (row + 1); card[0..6]: her own cards; post[0..1]: read, a bit for each row, post[2]: her cards that have been read,
// post[3]: her cards that Winston has had; news[12]: the day of the last delivery + 1.
uint8_t* came() { return year::kept().card[7]; }
int came_n() { int n = 0; while (n < 64 && came()[n]) ++n; return n; }
bool was_read(int row) { return year::kept().post[row / 32] >> (row % 32) & 1; }
float roll(uint32_t n) { n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; n *= 3266489917u; n ^= n >> 16; return float(n & 0xFFFFu) / 65535.f; }

struct Page { int row = -1, own = -1; };                    // one of the two
struct State {
    std::vector<Page> pile;                                 // topmost first
    bool reading = false, stale = true;
    int at = 0;
    double looked = 0;
} st;
std::mutex gate;
struct Sheet { std::vector<uint32_t> px; int w = 0, h = 0; uint64_t of = 0; bool up = false; } sheet_;

bool due(int i) {
    const Row& q = kRow[i];
    const int day = year::today();
    if (day >= 242 && day <= 248) return false;             // that week the post is late
    if (day < q.first || day > q.last || fame::step() < q.step) return false;
    if (q.chapter < 0) return true;
    if (!fame::finished(fame::Chapter(q.chapter))) return false;
    const double b = fame::broke(q.chapter);                // when the news of it broke; long ago: at once
    return b < 0 || double(year::count()) * 1440 + 480 - b > 2 * 1440;
}
// One morning's delivery: what belongs to the season first, then what has come of her journeys, then anything.
int deliver(int most, int count) {
    uint8_t* const l = came();
    int n = came_n(), done = 0;
    const auto here = [&](int i) { for (int k = 0; k < n; ++k) if (l[k] == i + 1) return true; return false; };
    for (int pass = 0; pass < 3 && done < most; ++pass) {
        for (;;) {
            int best = -1;
            float score = 9;
            for (int i = 0; i < kRows; ++i) {
                const Row& q = kRow[i];
                const int group = q.last - q.first < 364 ? 0 : q.chapter >= 0 || q.step ? 1 : 2;
                if (group != pass || here(i) || !due(i)) continue;
                const float s = roll(uint32_t(i) * 40503u + uint32_t(count) * 977u);
                if (s < score) { score = s; best = i; }
            }
            if (best < 0 || n >= 64 || done >= most) break;
            l[n++] = uint8_t(best + 1);
            ++done;
            if (pass) break;                                // one of a kind a morning
        }
    }
    return done;
}
#ifdef POST_CARDS
using city::rail::Card;
static_assert(sizeof(Card) <= 95, "a card fits into its place");
bool own(int i, Card& c) { const uint8_t* p = year::kept().card[i]; if (!p[0]) return false; memcpy(&c, p + 1, sizeof c); return true; }
#endif
void lay() {
    st.pile.clear();
    st.stale = false;
#ifdef POST_CARDS
    for (int i = 6; i >= 0; --i) { Card c; if (own(i, c) && year::kept().post[3] >> i & 1 && !(year::kept().post[2] >> i & 1)) st.pile.push_back({-1, i}); }
#endif
    const int n = came_n();
    for (int k = n - 1; k >= 0; --k) if (!was_read(came()[k] - 1)) st.pile.push_back({came()[k] - 1, -1});
    for (int k = n - 1; k >= 0 && int(st.pile.size()) < kShown; --k) if (was_read(came()[k] - 1)) st.pile.push_back({came()[k] - 1, -1});
#ifdef POST_CARDS
    for (int i = 6; i >= 0; --i) { Card c; if (own(i, c) && year::kept().post[2] >> i & 1) st.pile.push_back({-1, i}); }
#endif
}

// ------------------------------------------------------------------------------------------------ paper
constexpr uint32_t ink(int r, int g, int b) { return 0xFF000000u | uint32_t(r) << 16 | uint32_t(g) << 8 | uint32_t(b); }
void paint_row(paint::Canvas& c, int i, bool ko) {
    const Row& q = kRow[i];
    const float W = float(c.w), H = float(c.h);
    const uint32_t seed = uint32_t(i) * 2654435761u;
    const bool hand = q.kind == Letter || q.kind == Card_ || q.kind == Child || q.kind == Parcel;
    const wchar_t* const face = ko ? (hand ? L"Gungsuh" : L"Batang") : q.kind == Typed || q.kind == Bill ? L"Courier New" : q.kind == Invitation ? L"Georgia" : L"Segoe Print";
    static const uint32_t paper[] = {ink(244, 236, 214), ink(247, 246, 240), ink(240, 232, 208), ink(238, 226, 196), ink(250, 247, 238), ink(250, 250, 246), ink(206, 170, 124)};
    static const uint32_t pen[] = {ink(28, 40, 92), ink(34, 34, 38), ink(24, 60, 96), ink(60, 30, 26), ink(50, 40, 34), ink(70, 44, 110), ink(44, 32, 26)};
    const float x0 = 78, wide = W - 156;
    c.box(10, 14, W - 14, H - 14, 0x60000000, 10);          // its shadow
    c.box(0, 0, W - 14, H - 14, paper[q.kind], q.kind == Card_ ? 10.f : 3.f);
    float y = 74;
    if (q.kind == Child) for (float l = 150; l < H - 60; l += 46) c.line(30, l, W - 44, l, 0x70789CC4, 1.4f);
    if (q.kind == Child) c.line(110, 20, 110, H - 34, 0x60D06060, 1.6f);
    if (q.kind == Invitation) { c.frame(30, 30, W - 74, H - 74, ink(168, 132, 60), 3, 6); c.frame(42, 42, W - 98, H - 98, ink(168, 132, 60), 1.2f, 4); }
    if (q.kind == Parcel) {                                 // brown paper, string, a label stuck on
        for (int k = 0; k < 5; ++k) c.line(20 + 190.f * float(k) + 60 * roll(seed + uint32_t(k)), 0, 40 + 190.f * float(k), H - 14, 0x22000000, 2);
        c.line(0, 150, W - 14, 158, ink(232, 220, 190), 5); c.line(W * .5f, 0, W * .5f + 6, H - 14, ink(232, 220, 190), 5);
        c.ring(W * .5f + 24, 140, 22, ink(232, 220, 190), 5); c.ring(W * .5f - 24, 140, 22, ink(232, 220, 190), 5);
        c.box(56, 210, W - 126, H - 290, ink(246, 240, 224), 4);
        y = 240;
    }
    if (q.kind == Card_) {                                  // the back of a postcard: the line in the middle, a stamp with a gull, waves over it
        c.line(W * .64f, 60, W * .64f, H - 74, 0x80604830, 2);
        c.frame(W - 190, 44, 120, 144, ink(120, 60, 50), 2); c.box(W - 184, 50, 108, 132, ink(222, 206, 170));
        c.lines({W - 164, 120, W - 146, 104, W - 130, 116, W - 114, 104, W - 96, 120}, ink(70, 60, 60), 5);
        for (int k = 0; k < 4; ++k) c.line(W - 330, 70 + 18.f * float(k), W - 150, 62 + 18.f * float(k), 0xA0302A30, 3);
        c.ring(W - 300, 100, 46, 0xA0302A30, 3);
    }
    if (q.kind == Typed || q.kind == Bill) {                // a letterhead: whose it is, a rule
        y += c.text(q.who.in(ko), ko ? L"Malgun Gothic" : L"Georgia", 34, q.kind == Bill ? ink(130, 40, 34) : ink(40, 60, 88), x0, y, wide, paint::Canvas::LEFT, true, false, true) + 10;
        c.line(x0, y, W - 92, y, q.kind == Bill ? ink(130, 40, 34) : ink(40, 60, 88), 2.4f);
        y += 40;
    }
    const float body = q.kind == Card_ ? W * .64f - x0 - 26 : wide, size = (ko ? 36.f : hand ? 33.f : q.kind == Invitation ? 35.f : 29.f);
    float total = 0, px = size;
    for (int turn_ = 0; turn_ < 12; ++turn_, px -= 1.5f) {  // as large as it fits
        total = 0;
        for (const Words& t : q.text) if (t.en[0]) total += c.text(t.in(ko), face, px, 0x00000000, x0, 0, body, paint::Canvas::LEFT, false, false, true) + px * .8f;
        if (total < H - y - (q.note.en[0] ? 250 : 170)) break;
    }
    if (q.kind == Invitation) y += (std::max)(0.f, (H - y - 260 - total) * .4f);
    for (const Words& t : q.text) if (t.en[0]) y += c.text(t.in(ko), face, px, pen[q.kind], q.kind == Child ? 126 : x0, y, q.kind == Child ? wide - 48 : body, q.kind == Invitation ? paint::Canvas::CENTRE : paint::Canvas::LEFT, false, false, true) + px * .8f;
    if (q.kind != Typed && q.kind != Bill) y += c.text(q.who.in(ko), face, px * .94f, pen[q.kind], x0, y + 8, body, q.kind == Card_ ? paint::Canvas::LEFT : paint::Canvas::RIGHT, false, !ko, true) + 12;
    if (q.note.en[0]) {                                     // Winston's pencil, across the foot
        c.turn(-1.4f, W * .5f, H - 120);
        c.text(q.note.in(ko), ko ? L"Batang" : L"Segoe Print", ko ? 28.f : 25.f, 0xE0606468, x0, H - 176, wide, paint::Canvas::LEFT, false, true, true);
        c.turn(0, 0, 0);
    }
    c.speckle(seed, .035f);
    c.line(0, H * .5f - 7, W - 14, H * .5f - 7, 0x18000000, 2);          // the fold
}
void show(bool ko) {
    Sheet s;
    if (st.reading && st.at < int(st.pile.size())) {
        const Page p = st.pile[size_t(st.at)];
        s.w = 860; s.h = 880;
        if (p.row >= 0 && kRow[p.row].kind == Card_) { s.w = 1080; s.h = 760; }
#ifdef POST_CARDS
        Card card;
        const bool mine = p.own >= 0 && own(p.own, card);
        if (mine) { s.w = 660; s.h = 1080; }
#endif
        paint::Canvas c(s.w, s.h + 56);
        if (p.row >= 0) { paint::Canvas q(s.w, s.h); paint_row(q, p.row, ko); s.px = q.rgba(); }
#ifdef POST_CARDS
        if (mine) {                                         // the picture above, her words below, and what he says to it
            s.px.assign(size_t(s.w) * s.h, 0u);
            for (int side = 0; side < 2; ++side) {
                paint::Canvas q(600, 420);
                city::rail::face(q, card, side != 0);
                const auto& from = q.rgba();
                for (int y = 0; y < 420; ++y) for (int x = 0; x < 600; ++x) s.px[size_t(y + 20 + side * 440) * s.w + size_t(x + 30)] = from[size_t(y) * 600 + size_t(x)];
            }
            paint::Canvas q(s.w, 170);
            q.box(30, 14, 600, 140, 0xE0221E1A, 8);
            q.text(city::rail::thanks(card, ko), ko ? L"Batang" : L"Segoe Print", 27, 0xFFE8DEC8, 50, 30, 560, paint::Canvas::LEFT, false, true, true);
            const auto& from = q.rgba();
            for (int y = 0; y < 170; ++y) for (int x = 0; x < s.w; ++x) if (from[size_t(y) * s.w + size_t(x)] >> 24) s.px[size_t(y + 900) * s.w + size_t(x)] = from[size_t(y) * s.w + size_t(x)];
        }
#endif
        s.up = true;
        s.of = uint64_t(p.row + 1) * 1000003u + uint64_t(p.own + 1) * 7919u + uint64_t(st.at) * 31u + uint64_t(ko) + 1;
    }
    const std::lock_guard<std::mutex> hold(gate);
    if (s.up) sheet_ = std::move(s); else sheet_.up = false;
}
void turn_to(int k, bool ko) {
    st.at = k;
    const Page p = st.pile[size_t(k)];
    auto& kept = year::kept();
    if (p.row >= 0 && !was_read(p.row)) { kept.post[p.row / 32] |= 1u << (p.row % 32); year::keep(); }
    if (p.own >= 0) { kept.post[2] |= 1u << p.own; year::keep(); }
    machsnd::shot(machsnd::PAPER, .5f, .5f);
    show(ko);
}
bool g_ko = false;
bool cfg_told = false;
bool more(const char* c) {                                 // year post .. | year press .. | year fame news N, BITS, truth
    if (!strncmp(c, "post ", 5)) return test(c + 5);
    if (!strncmp(c, "press ", 6)) return press::test(c + 6);
    if (strncmp(c, "fame ", 5)) return false;
    int n = 0;
    if (!strncmp(c + 5, "truth", 5)) fame::rehearse(~0u, -1);
    else if (sscanf_s(c + 5, "news %d", &n) == 1) fame::rehearse_news(n, double(town::minutes(daylight::clock_ticks().load())));
    else if (strncmp(c + 5, "sees", 4)) fame::rehearse(uint32_t(strtoul(c + 5, nullptr, 0)), 0);
    log("fame: %s", fame::story().c_str());
    return true;
}
}

void tick(float x, float y, float z) {
    static double last = -1;
    (void)y;
    if (!cfg_told) { cfg_told = true; if (cfg_testing()) year::hooks().more = &more; }
    // The ledger of her fame is looked at by the town's people; while she is at home nobody of them is about.
    if (!fame::fed()) {
        const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed);
        fame::tick(double(town::minutes(ticks)) + double(ticks % 90) / 90, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }
#ifdef POST_CARDS
    for (Card c; city::rail::take(c);) {                    // she has put one into the box: it is on its way
        auto& kept = year::kept();
        int i = 0;
        while (i < 7 && kept.card[i][0]) ++i;
        if (i == 7) { memmove(kept.card[0], kept.card[1], 6 * 96); kept.post[2] >>= 1; kept.post[3] >>= 1; i = 6; }       // the oldest goes into the album
        kept.card[i][0] = 1;
        memcpy(kept.card[i] + 1, &c, sizeof c);
        kept.post[2] &= ~(1u << i); kept.post[3] &= ~(1u << i);
        year::keep();
    }
#endif
    const double now = double(year::count()) + year::hour() / 24;
    if (std::fabs(now - last) > .01 || st.stale) {
        last = now;
        auto& kept = year::kept();
        const int today = year::count(), was = kept.news[12] - 1;
        const bool morning = year::hour() >= 8, sunday = year::weekday(year::today()) == 6 || year::holiday(year::today());
        if (was != today && morning && !sunday && !st.reading) {
            const int days = was < 0 ? 3 : (std::max)(1, today - was);
            const int n = deliver((std::min)(6, days < 0 ? 1 : 1 + days), today);
            kept.news[12] = today + 1;
            if (n) log("post: %d on the hall table", n);
            year::keep();
            st.stale = true;
        }
#ifdef POST_CARDS
        for (int i = 0; i < 7; ++i) {
            Card c;
            if (!own(i, c) || kept.post[3] >> i & 1) continue;
            const int comes = city::rail::comes(c), day = year::today();
            if (day == comes ? year::hour() >= 8 : (day - comes + year::kDays) % year::kDays < 180) { kept.post[3] |= 1u << i; st.stale = true; year::keep(); }
        }
#endif
        if (st.stale && !st.reading) lay();
    }
    if (st.reading && std::hypot(x - kTable[0], z - kTable[2]) > 1400) { st.reading = false; show(g_ko); }          // she has been carried off
}
bool offered(float x, float y, float z, float yaw, std::wstring& prompt, bool ko) {
    if (st.pile.empty() || std::fabs(y - kTable[1]) > 300 || std::fabs(z - kTable[2]) > 430 || x > kTable[0] || x < kTable[0] - 760) return false;
    if (std::fabs(std::remainder(std::atan2(kTable[0] - x, kTable[2] - z) - yaw, 6.2831853f)) > 1.05f) return false;
    int fresh = 0;
    for (const Page& p : st.pile) fresh += p.row >= 0 ? !was_read(p.row) : !(year::kept().post[2] >> p.own & 1);
    wchar_t t[80];
    if (fresh) swprintf_s(t, ko ? L"\uc6b0\ud3b8\ubb3c \uc77d\uae30 (\uc0c8\ub85c \uc628 \uac83 %d)" : fresh == 1 ? L"Read the post (one new)" : L"Read the post (%d new)", fresh);
    else wcscpy_s(t, ko ? L"\uc6b0\ud3b8\ubb3c \ub4a4\uc801\uc774\uae30" : L"Go through the post");
    prompt = t;
    return true;
}
void open() { if (!st.pile.empty()) { st.reading = true; turn_to(0, g_ko); } }
bool reading() { return st.reading; }
void count(int& at, int& of) { at = st.at + 1; of = int(st.pile.size()); }
void step(int side, bool action, bool back, bool ko) {
    if (!st.reading) return;
    if (ko != g_ko) { g_ko = ko; show(ko); }
    if (action || back) { st.reading = false; st.stale = true; machsnd::shot(machsnd::PAPER, .4f, .4f); show(ko); return; }
    if (side) { const int n = int(st.pile.size()); turn_to((st.at + side + n) % n, ko); }
}
int lying(Lying* out, int room) {
    int n = 0;
    for (const Page& p : st.pile) if (n < room) out[n++] = {uint8_t(p.row >= 0 ? kRow[p.row].kind : Own), p.row >= 0 && was_read(p.row)};
    return n;
}
bool test(const char* cmd) {
    int a = 0;
    if (sscanf_s(cmd, "morning %d", &a) == 1) { for (int i = 0; i < a; ++i) deliver(2, year::count() + i); st.stale = true; lay(); log("post: %d lie there, %d have come", int(st.pile.size()), came_n()); }
    else if (!strncmp(cmd, "open", 4)) open();
    else if (!strncmp(cmd, "next", 4)) step(1, false, false, g_ko);
    else if (!strncmp(cmd, "back", 4)) step(0, false, true, g_ko);
    else if (!strncmp(cmd, "sees", 4)) { log("post: %d lie there, %d have come, reading %d at %d", int(st.pile.size()), came_n(), int(st.reading), st.at); for (const Page& p : st.pile) if (p.row >= 0) { std::string s; for (const wchar_t* q = kRow[p.row].who.en; *q; ++q) s += *q < 128 ? char(*q) : '?'; log("post:   %s%s", s.c_str(), was_read(p.row) ? " (read)" : ""); } }
    else return false;
    return true;
}
void overlay(int width, int height) {
    if (!machgl::ready()) return;
    static int id = -1, w = 0, h = 0;
    static uint64_t of = 0;
    static float in = 0;
    static std::vector<uint32_t> px;
    bool up, fresh = false;
    {
        const std::lock_guard<std::mutex> hold(gate);
        up = sheet_.up;
        if (up && (sheet_.of != of || sheet_.w != w || sheet_.h != h)) { px = sheet_.px; fresh = true; if (sheet_.w != w || sheet_.h != h) id = -1; w = sheet_.w; h = sheet_.h; of = sheet_.of; }
    }
    if (fresh) { if (id >= 0) machgl::repaint(id, px.data()); else id = machgl::picture(w, h, px.data(), true); }
    in += ((up ? 1.f : 0.f) - in) * .16f;
    if (id < 0 || in < .01f) return;
    const hud::Place p = hud::sheet(width, height, float(w), float(h));      // its keys stand under it, not on it
    machgl::overlay({{id, p.x, p.y + height * .12f * (1 - in), p.w, p.h, in}}, width, height);
}
} }
