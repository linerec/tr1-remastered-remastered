// See year_paint.h.
#define NOMINMAX
#include "year_paint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "year.h"

namespace trmod { namespace paint {
namespace {
constexpr float kPi = 3.14159265f;
const wchar_t* const kWeek[] = {L"MONDAY", L"TUESDAY", L"WEDNESDAY", L"THURSDAY", L"FRIDAY", L"SATURDAY", L"SUNDAY"};
const wchar_t* const kMonth[] = {L"JANUARY", L"FEBRUARY", L"MARCH", L"APRIL", L"MAY", L"JUNE", L"JULY", L"AUGUST", L"SEPTEMBER", L"OCTOBER", L"NOVEMBER", L"DECEMBER"};
std::wstring clock(float h) {
    wchar_t t[12];
    const int m = int(h * 60 + .5f);
    swprintf_s(t, L"%d.%02d", m / 60, m % 60);
    return t;
}
// High water, twice a day, by the moon: a port on the Channel has it about eleven hours after she has crossed the south.
int tides(int day, float* out) {
    int n = 0;
    double last = 9;
    for (float h = -.1f; h < 24 && n < 2; h += .05f) {
        const double jd = almanac::julian(day, h), st = (280.46061837 + 360.98564736629 * (jd - 2451545.) + almanac::kLongitude) * almanac::kDeg;
        const double a = std::remainder(2 * (st - almanac::moon(jd).ra - 11.2 * 14.49 * almanac::kDeg), 2 * almanac::kPi);
        if (h > 0 && last < 0 && a >= 0 && a < 1) out[n++] = h;
        last = a;
    }
    return n;
}
void ring(Canvas& c, float x, float y, float rx, float ry, uint32_t ink, float thick) {          // by hand: it overshoots
    std::vector<float> p;
    for (int i = 0; i <= 64; ++i) {
        const float t = -2.1f + float(i) / 64 * 2 * kPi * 1.09f, w = 1 + .05f * std::sin(t * 1.7f + 1) + .055f * float(i) / 64;
        p.push_back(x + std::cos(t) * rx * w); p.push_back(y + std::sin(t) * ry * w);
    }
    c.lines(p, ink, thick);
}
}

void calendar(Canvas& c) {                                 // 512 x 888
    c.box(0, 0, 512, 888, 0xFFE9E2CF);
    c.box(18, 18, 476, 330, 0xFFBFD2D8);
    c.box(18, 200, 476, 148, 0xFF3F6E78);
    for (int i = 0; i < 26; ++i) c.line(30 + float(i * 83 % 440), 214 + float(i * 37 % 124), 58 + float(i * 83 % 440), 214 + float(i * 37 % 124), 0x506FA0A8, 2);
    c.shape({18, 206, 18, 168, 90, 150, 190, 160, 260, 146, 330, 166, 420, 150, 494, 164, 494, 206}, 0xFF7C8C86);
    c.shape({150, 268, 170, 296, 330, 296, 356, 258, 330, 266, 170, 270}, 0xFF7A2A26);
    c.box(210, 232, 74, 36, 0xFFEDE7D6); c.box(222, 240, 10, 10, 0xFF31444C); c.box(244, 240, 10, 10, 0xFF31444C); c.box(266, 240, 10, 10, 0xFF31444C);
    c.box(238, 196, 20, 38, 0xFF22303A); c.box(238, 200, 20, 8, 0xFFC8A03A);
    c.line(196, 266, 196, 150, 0xFF3A2C20, 5); c.line(196, 156, 300, 232, 0xFF3A2C20, 2);
    for (int i = 0; i < 4; ++i) { const float x = 330 + float(i) * 34, y = 70 + float(i * 53 % 60); c.lines({x - 12, y - 6, x, y, x + 12, y - 7}, 0xFFF4F1E6, 3); }
    c.frame(18, 18, 476, 330, 0xFF8A7A56, 3);
    c.text(L"T. R. PURBRIGHT", L"Georgia", 32, 0xFF3A2A1C, 0, 356, 512, Canvas::CENTRE, true);
    c.text(L"Electrical  \u00b7  Cheap Street  \u00b7  With the season's compliments", L"Georgia", 17, 0xFF5A4630, 0, 394, 512, Canvas::CENTRE);
    c.speckle(3, .05f);
}
void day_page(Canvas& c, int day) {                        // 512 x 680
    day = ((day % year::kDays) + year::kDays) % year::kDays;
    const auto d = almanac::date(day);
    const bool red = d.weekday == 6 || year::holiday(day);
    const uint32_t ink = red ? 0xFFA8242A : 0xFF26282C;
    c.box(0, 0, 512, 680, 0xFFF7F2E4);
    c.box(0, 0, 512, 84, red ? 0xFFA8242A : 0xFF2C4A56);
    c.text(kMonth[d.month - 1], L"Georgia", 50, 0xFFF7F2E4, 28, 12, 340, Canvas::LEFT, true);
    c.text(L"1997", L"Georgia", 40, 0xFFF7F2E4, 330, 18, 156, Canvas::RIGHT);
    c.text(std::to_wstring(d.day), L"Georgia", 292, ink, 0, 70, 512, Canvas::CENTRE, true);
    c.text(kWeek[d.weekday], L"Georgia", 52, ink, 0, 408, 512, Canvas::CENTRE, true);
    c.line(40, 480, 472, 480, 0xFF9A917C, 2);
    const auto sun = year::sun_hours(day);
    c.text(L"Sun " + clock(sun.rise) + L" \u2013 " + clock(sun.set - 12), L"Georgia", 25, 0xFF4A4A46, 40, 490, 270);
    float t[2];
    const int n = tides(day, t);
    std::wstring w = L"High water";
    for (int i = 0; i < n; ++i) w += (i ? L", " : L" ") + clock(t[i] >= 13 ? t[i] - 12 : t[i]);
    c.text(w, L"Georgia", 25, 0xFF4A4A46, 40, 522, 340);
    // The moon of that evening.
    const double jd = almanac::julian(day, 21.);
    const float lit = float(almanac::moon_lit(jd)), x = 436, y = 522, r = 26;
    const bool more = almanac::moon_lit(jd + .5) > lit;
    c.disc(x, y, r, r, 0xFF54585E);
    std::vector<float> p;
    for (int i = 0; i <= 24; ++i) { const float a = -kPi / 2 + kPi * float(i) / 24, s = more ? 1.f : -1.f; p.push_back(x + s * std::cos(a) * r); p.push_back(y + std::sin(a) * r); }
    for (int i = 24; i >= 0; --i) { const float a = -kPi / 2 + kPi * float(i) / 24, s = more ? 1.f : -1.f; p.push_back(x + s * std::cos(a) * r * (1 - 2 * lit)); p.push_back(y + std::sin(a) * r); }
    if (lit > .01f) c.shape(p, 0xFFF0EAD2);
    c.oval(x, y, r, r, 0xFF6A6455, 2);
    // Mrs Pell's pencil.
    const year::Marked* list;
    year::marked(&list);
    const int k = year::marked_on(day);
    if (k >= 0 && list[k].first == day) {
        ring(c, 256, 250, d.day > 9 ? 196.f : 124.f, 150, 0xC0A83A30, 7);
        c.turn(-3.5f, 256, 600);
        c.text(list[k].en, L"Segoe Print", 36, 0xFF39486E, 20, 566, 472, Canvas::CENTRE, true, false, true, .92f);
        c.turn(3.5f, 256, 600);
    } else if (k < 0) c.text(L"PURBRIGHT  \u00b7  repairs while you wait, within reason", L"Georgia", 19, 0xFF9A917C, 0, 628, 512, Canvas::CENTRE, false, true);
    c.speckle(uint32_t(day) + 9, .035f);
}
void alarm(Canvas& c, float now, float set) {              // 256 x 256
    c.box(0, 0, 256, 256, 0xFFF6F0DC);
    const auto hand = [&](float turn, float l, float thick, uint32_t ink) {
        const float a = turn * 2 * kPi;
        c.line(128 - std::sin(a) * l * .15f, 128 + std::cos(a) * l * .15f, 128 + std::sin(a) * l, 128 - std::cos(a) * l, ink, thick);
    };
    for (int i = 0; i < 60; ++i) {
        const float a = float(i) / 60 * 2 * kPi, r = i % 5 ? 116.f : 110.f;
        c.line(128 + std::sin(a) * r, 128 - std::cos(a) * r, 128 + std::sin(a) * 122, 128 - std::cos(a) * 122, 0xFF2A2C2C, i % 5 ? 1.6f : 4.f);
        if (i % 5 == 0) c.text(std::to_wstring(i ? i / 5 : 12), L"Georgia", 33, 0xFF23302E, 128 + std::sin(a) * 88 - 30, 128 - std::cos(a) * 88 - 21, 60, Canvas::CENTRE, true);
    }
    hand(set / 12, 58, 4, 0xFFB03A2C);
    hand(now / 12, 62, 9, 0xFF1C2222);
    hand(now - std::floor(now), 92, 6, 0xFF1C2222);
    c.disc(128, 128, 8, 8, 0xFF1C2222);
}
namespace {
// Lines are parted by |; one that begins with * is as big as it fits, with _ small.
void fitted(Canvas& c, const std::wstring& s, const wchar_t* font, float px, uint32_t ink, float x, float y, float w, bool bold, bool italic = false) {
    const float l = c.width(s, font, px, bold, italic);
    if (l > w) px *= w / l;
    c.text(s, font, px, ink, x - 20, y, w + 40, Canvas::CENTRE, bold, italic);
}
}
void board(Canvas& c, int style, const wchar_t* text) {
    static const struct { uint32_t ground, ink, big; const wchar_t* font; bool bold; } look[] = {
        {0xFFF6F4EC, 0xFF1C1E20, 0xFF1C1E20, L"Arial", true}, {0xFFF4EDD2, 0xFF243A74, 0xFFB02A24, L"Comic Sans MS", true}, {0xFF23282A, 0xFFF0EEE2, 0xFFF4D878, L"Segoe Print", true},
        {0xFFF4F4EE, 0xFF1E2A28, 0xFF1F5A4C, L"Arial", false}, {0xFFF2C62A, 0xFFB01E1C, 0xFFB01E1C, L"Impact", false}, {0xFFFFFFFF, 0xFF000000, 0xFF000000, L"Arial", true},
        {0xFFA8302A, 0xFFF6E8B8, 0xFFFFE27A, L"Georgia", true}, {0xFF1C2F4A, 0xFFF0EAD8, 0xFFF0EAD8, L"Georgia", true}};
    const auto& k = look[style & 7];
    const float W = float(c.w), H = float(c.h), u = (std::min)(W, H * 2.4f), m = u * .06f;        // a banner is long and has small edges all the same
    c.box(0, 0, W, H, k.ground);
    if (style == 2) for (int i = 0; i < 26; ++i) c.line(float(i * 97 % c.w), float(i * 61 % c.h), float(i * 97 % c.w) + 60, float(i * 61 % c.h) + 14, 0x0EFFFFFF, 18);
    if (style == 5) c.frame(u * .025f, u * .025f, W - u * .05f, H - u * .05f, 0xFF000000, u * .018f);
    if (style == 6 || style == 7) c.frame(u * .03f, u * .03f, W - u * .06f, H - u * .06f, k.ink, u * .014f);
    float top = m;
    if (style == 3) { c.box(0, 0, W, H * .13f, 0xFF1F5A4C); fitted(c, L"CITY OF KINGSMERE", L"Arial", H * .058f, 0xFFF4F4EE, m, H * .028f, W - 2 * m, true); top = H * .17f; }
    std::vector<std::wstring> line(1);
    for (const wchar_t* p = text; *p; ++p) { if (*p == L'|') line.emplace_back(); else line.back() += *p; }
    float sum = 0;
    const auto tall = [&](const std::wstring& s) { return s.empty() ? .35f : s[0] == L'*' ? 1.7f : s[0] == L'_' ? .62f : 1.f; };
    for (const auto& s : line) sum += tall(s);
    const float unit = (std::min)((H - top - m) / sum, W * .19f);
    float y = top + (H - top - m - unit * sum) * .5f;
    int n = 0;
    for (const auto& s : line) {
        const float h = unit * tall(s);
        const bool big = !s.empty() && s[0] == L'*', small_ = !s.empty() && s[0] == L'_';
        if (!s.empty()) {
            const float tilt = style == 1 || style == 2 ? (n % 2 ? 1.2f : -1.6f) : 0;
            if (tilt != 0) c.turn(tilt, W / 2, y + h / 2);
            fitted(c, big || small_ ? s.substr(1) : s, k.font, h * .72f, big ? k.big : k.ink, m, y + h * .02f, W - 2 * m, k.bold || big);
            if (tilt != 0) c.turn(0, 0, 0);
        }
        y += h;
        ++n;
    }
    if (style != 2) c.speckle(uint32_t(text[0]) * 7u + uint32_t(line.size()), .05f);
}
// Five sorts of hopeful; colours and marks of nobody who ever stood.
void election(Canvas& c, int party) {
    static const struct { uint32_t a, b; const wchar_t *who, *what, *line; } p[] = {
        {0xFF0E6A70, 0xFFF2EEDC, L"ELLERY", L"HARBOUR FIRST", L"She'll say it to their faces"}, {0xFF6A1E3E, 0xFFF0D9A0, L"THRIPP", L"RATEPAYERS' LEAGUE", L"Every penny. Twice."},
        {0xFF7A9A1E, 0xFF20261A, L"RAO", L"FORWARD KINGSMERE", L"Doctor. Listens."}, {0xFFE8E2D0, 0xFF3A2A6A, L"Capt. PYM", L"INDEPENDENT", L"Save the ferry. Save the swan."},
        {0xFF4A3A66, 0xFFF4C8B0, L"BUNTING", L"THE BUNTING PARTY", L"Longer weekends"}};
    const auto& q = p[party % 5];
    const float W = float(c.w), H = float(c.h);
    c.box(0, 0, W, H, q.a);
    if (party % 5 == 0) { for (int i = 0; i < 3; ++i) { std::vector<float> w; for (int k = 0; k <= 24; ++k) { w.push_back(W * float(k) / 24); w.push_back(H * (.80f + .05f * float(i)) + std::sin(float(k) * .8f + float(i)) * H * .012f); } c.lines(w, 0x60F2EEDC, H * .012f); } }
    if (party % 5 == 1) c.box(0, H * .60f, W, H * .02f, q.b);
    if (party % 5 == 2) c.shape({0, H, W, H * .62f, W, H}, 0xFF5A7614);
    if (party % 5 == 4) for (int i = 0; i < 9; ++i) c.shape({W * float(i) / 9, 0, W * float(i + 1) / 9, 0, W * (float(i) + .5f) / 9, H * .11f}, i % 2 ? 0xFFF4C8B0 : 0xFFD87A5A);
    if (party % 5 == 3) {                                  // he painted these himself, in the shed
        c.turn(-3, W / 2, H / 2);
        fitted(c, q.who, L"Segoe Print", H * .2f, q.b, W * .06f, H * .10f, W * .88f, true);
        fitted(c, L"Save the ferry.", L"Segoe Print", H * .11f, q.b, W * .08f, H * .42f, W * .84f, true);
        fitted(c, L"Save the swan.", L"Segoe Print", H * .11f, q.b, W * .08f, H * .58f, W * .84f, true);
        c.turn(0, 0, 0);
    } else {
        fitted(c, L"VOTE", L"Arial", H * .10f, q.b, W * .08f, H * .13f, W * .84f, true);
        fitted(c, q.who, L"Arial", H * .26f, q.b, W * .06f, H * .25f, W * .88f, true);
        fitted(c, q.line, L"Georgia", H * .075f, q.b, W * .08f, H * .63f, W * .84f, false, true);
        fitted(c, q.what, L"Arial", H * .062f, q.b, W * .08f, H * .86f, W * .84f, true);
    }
    c.speckle(uint32_t(party), .04f);
}
void colours(Canvas& c, int which) {                       // flags: 0 the city's, 1 the club's, 2 .. signal flags of our own, 9 a swimmer's towel ..
    const float W = float(c.w), H = float(c.h);
    if (which == 0) {
        c.box(0, 0, W, H, 0xFF12505E);
        std::vector<float> w;
        for (int k = 0; k <= 40; ++k) { w.push_back(W * float(k) / 40); w.push_back(H * .66f + std::sin(float(k) * .62f) * H * .05f); }
        c.lines(w, 0xFFF0EAD6, H * .10f);
        c.shape({W * .34f, H * .46f, W * .37f, H * .18f, W * .44f, H * .34f, W * .5f, H * .13f, W * .56f, H * .34f, W * .63f, H * .18f, W * .66f, H * .46f}, 0xFFD8AE4A);
        return;
    }
    if (which == 1) { for (int i = 0; i < 8; ++i) c.box(W * float(i) / 8, 0, W / 8 + 1, H, i % 2 ? 0xFFF2EEDC : 0xFF1C6A72); fitted(c, L"UP THE ROVERS", L"Impact", H * .30f, 0xFFB02A24, W * .12f, H * .33f, W * .76f, false); return; }
    static const uint32_t k[5] = {0xFFD8BE2A, 0xFFB8302A, 0xFF23448A, 0xFFF0EEE4, 0xFF1C1E22};
    const uint32_t a = k[which % 5], b = k[(which * 2 + (which % 5 == 4 ? 2 : 1)) % 5];
    c.box(0, 0, W, H, a);
    switch (which % 6) {
    case 0: c.box(W * .33f, 0, W * .34f, H, b); break;
    case 1: c.box(0, H * .5f, W, H * .5f, b); break;
    case 2: c.box(W * .28f, H * .28f, W * .44f, H * .44f, b); break;
    case 3: c.shape({0, 0, W, 0, 0, H}, b); break;
    case 4: c.box(0, H * .36f, W, H * .28f, b); c.box(W * .38f, 0, W * .24f, H, b); break;
    default: c.disc(W / 2, H / 2, W * .24f, H * .3f, b); break;
    }
}
void washing(Canvas& c, int which) {                       // a thing on the line, cut out of nothing
    const float W = float(c.w), H = float(c.h);
    static const uint32_t ink[8] = {0xFFF0EEE6, 0xFF3E5A86, 0xFFA8403A, 0xFFE8D8A0, 0xFF6A8A6A, 0xFFC890A0, 0xFF44464C, 0xFFD8E2E8};
    const uint32_t k = ink[which % 8], dark = 0x40000000;
    switch (which % 5) {
    case 0:                                                // a shirt, by its tails
        c.shape({W * .28f, H * .02f, W * .72f, H * .02f, W * .74f, H * .72f, W * .98f, H * .52f, W * .99f, H * .80f, W * .70f, H * .97f, W * .58f, H * .93f, W * .5f, H * .97f, W * .42f, H * .93f, W * .30f, H * .97f, W * .01f, H * .80f, W * .02f, H * .52f, W * .26f, H * .72f}, k);
        c.line(W * .5f, H * .04f, W * .5f, H * .92f, dark, W * .015f);
        break;
    case 1: c.box(W * .02f, H * .01f, W * .96f, H * .96f, k); c.box(W * .02f, H * .80f, W * .96f, H * .05f, dark); break;       // a sheet
    case 2:                                                // trousers
        c.shape({W * .22f, H * .01f, W * .78f, H * .01f, W * .80f, H * .98f, W * .56f, H * .98f, W * .5f, H * .32f, W * .44f, H * .98f, W * .20f, H * .98f}, ink[(which + 1) % 3 ? 6 : 1]);
        break;
    case 3: for (int i = 0; i < 3; ++i) { const float x = W * (.06f + .32f * float(i)); c.shape({x, H * .02f, x + W * .13f, H * .02f, x + W * .13f, H * .60f, x + W * .25f, H * .66f, x + W * .25f, H * .78f, x, H * .78f}, ink[(which + i) % 8]); } break;    // socks, never two of a kind
    default: c.shape({W * .30f, H * .02f, W * .70f, H * .02f, W * .66f, H * .42f, W * .92f, H * .98f, W * .08f, H * .98f, W * .34f, H * .42f}, k); break;       // a dress
    }
}
void chalk(Canvas& c, int which) {                         // on the pavement
    const float W = float(c.w), H = float(c.h);
    const uint32_t w = 0xE8F0EEE4, p = 0xD8E8A8B8, b = 0xD8A8C8E8, y = 0xD8F0E090;
    const auto rough = [&](float x0, float y0, float x1, float y1, uint32_t ink) { for (int i = 0; i < 3; ++i) c.line(x0 + float(i) - 1, y0 + float(i * 2 % 3) - 1, x1 + float(i * 2 % 3), y1 - float(i), ink, 5); };
    if (which % 5 == 0) {                                  // hopscotch
        for (int i = 0; i < 8; ++i) {
            const bool two = i == 3 || i == 6;
            const float s = H / 9, yy = H - s * float(i + 1) - 6;
            for (int k = 0; k < (two ? 2 : 1); ++k) {
                const float x = two ? W / 2 - s + s * float(k) : W / 2 - s / 2;
                rough(x, yy, x + s, yy, w); rough(x + s, yy, x + s, yy + s, w); rough(x + s, yy + s, x, yy + s, w); rough(x, yy + s, x, yy, w);
                c.text(std::to_wstring(i + 1 + k), L"Segoe Print", s * .52f, i % 2 ? p : b, x, yy + s * .02f, s, Canvas::CENTRE, true);
            }
        }
    } else if (which % 5 == 1) { rough(W * .05f, H * .95f, W * .05f, H * .1f, w); rough(W * .05f, H * .1f, W * .95f, H * .1f, w); rough(W * .95f, H * .1f, W * .95f, H * .95f, w); c.text(L"GOAL", L"Segoe Print", H * .2f, w, 0, H * .3f, W, Canvas::CENTRE, true); }
    else if (which % 5 == 2) { c.ring(W / 2, H / 2, H * .24f, y, 9); for (int i = 0; i < 11; ++i) { const float a = float(i) * .571f; rough(W / 2 + std::cos(a) * H * .30f, H / 2 + std::sin(a) * H * .30f, W / 2 + std::cos(a) * H * .44f, H / 2 + std::sin(a) * H * .44f, y); } c.disc(W * .44f, H * .45f, 7, 9, w); c.disc(W * .56f, H * .45f, 7, 9, w); c.ring(W / 2, H * .5f, H * .11f, w, 7, 20, 140); }
    else if (which % 5 == 3) { c.text(L"NO MORE", L"Segoe Print", H * .24f, p, 0, H * .14f, W, Canvas::CENTRE, true); c.text(L"SCHOOL!!", L"Segoe Print", H * .24f, b, 0, H * .46f, W, Canvas::CENTRE, true); }
    else { c.text(L"DANNY", L"Segoe Print", H * .26f, w, 0, H * .06f, W, Canvas::CENTRE, true); c.text(L"4", L"Segoe Print", H * .22f, y, 0, H * .36f, W, Canvas::CENTRE, true); c.text(L"NOBODY", L"Segoe Print", H * .26f, w, 0, H * .62f, W, Canvas::CENTRE, true); }
}
void dial(Canvas& c) {                                     // a clock's face without its hands
    const float r = float(c.w) / 2;
    c.box(0, 0, 2 * r, 2 * r, 0xFFF4F0E2);
    for (int i = 0; i < 60; ++i) { const float a = float(i) / 60 * 2 * kPi, q = i % 5 ? .92f : .86f; c.line(r + std::sin(a) * r * q, r - std::cos(a) * r * q, r + std::sin(a) * r * .97f, r - std::cos(a) * r * .97f, 0xFF1C1E20, i % 5 ? r * .012f : r * .035f); }
    static const wchar_t* const n[] = {L"XII", L"I", L"II", L"III", L"IIII", L"V", L"VI", L"VII", L"VIII", L"IX", L"X", L"XI"};
    for (int i = 0; i < 12; ++i) { const float a = float(i) / 12 * 2 * kPi; c.text(n[i], L"Georgia", r * .22f, 0xFF1C1E20, r + std::sin(a) * r * .70f - r * .25f, r - std::cos(a) * r * .70f - r * .15f, r * .5f, Canvas::CENTRE, true); }
}
void daybook(Canvas& c, int day, int sky) {
    const float W = float(c.w), H = float(c.h);
    static const wchar_t* const week[] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
    static const wchar_t* const month[] = {L"Jan", L"Feb", L"March", L"April", L"May", L"June", L"July", L"Aug", L"Sept", L"Oct", L"Nov", L"Dec"};
    static const wchar_t* const air[] = {L"rain", L"fog", L"snow", L"too hot", L"dry"};
    c.box(0, 0, W, H, 0xFFF6F0DE);
    c.box(W * .495f, 0, W * .01f, H, 0x50806040);
    for (int i = 0; i < 9; ++i) c.line(W * .04f, H * (.18f + .09f * float(i)), W * .96f, H * (.18f + .09f * float(i)), 0x404A6A9A, 1);
    for (int page = 0; page < 2; ++page) {                     // yesterday that it was open, and today
        const auto d = almanac::date((day + 364 + page) % 365);
        const float x = W * (.05f + .5f * float(page));
        const std::wstring a = std::wstring(week[d.weekday]) + L" " + std::to_wstring(d.day) + L" " + month[d.month - 1];
        const float fit = (std::min)(1.f, W * .42f / (std::max)(1.f, c.width(a, L"Segoe Print", H * .075f, true)));        // Wednesday 24 September is long
        c.text(a.c_str(), L"Segoe Print", H * .075f * fit, 0xFF20305A, x, H * .06f, W * .42f, Canvas::LEFT, true, false, false, 1);
        const std::wstring b = page ? std::wstring(air[sky]) + L"\nvisitors 1" : std::wstring(d.weekday > 2 ? L"visitors " + std::to_wstring(2 + day % 5) + L"\nmugs admired 0" : L"shut\nswept");
        c.text(b.c_str(), L"Segoe Print", H * .07f, 0xFF2A2A44, x, H * .21f, W * .42f, Canvas::LEFT, false, false, true, 1.3f);
    }
}
void luggage(Canvas& c, const wchar_t* text) {             // a brown label, written on by hand
    const float W = float(c.w), H = float(c.h);
    c.box(0, 0, W, H, 0xFFC8A068);
    c.shape({0, 0, W * .22f, 0, 0, H * .10f}, 0xFF8A6A40); c.shape({W, 0, W * .78f, 0, W, H * .10f}, 0xFF8A6A40);
    c.disc(W / 2, H * .055f, W * .10f, W * .10f, 0xFFA83A2C); c.disc(W / 2, H * .055f, W * .045f, W * .045f, 0xFF3A2C1C);
    for (int i = 0; i < 4; ++i) c.line(W * .1f, H * (.44f + .13f * float(i)), W * .9f, H * (.44f + .13f * float(i)), 0x506A4A2A, 2);
    c.text(text, L"Segoe Print", H * .098f, 0xFF2A2A44, W * .08f, H * .22f, W * .86f, Canvas::LEFT, true, false, true, .92f);
    c.speckle(uint32_t(text[0]), .08f);
}
// 0 hearts, 1 eggs, 2 paper boats, 3 leaves, 4 bats and turnip faces, 5 fir and stars, 6 daffodils, 7 strawberries, 8 the sun and the sea,
// 9 rockets, 10 small flags. Cut out of paper by somebody with other things to do.
void window(Canvas& c, int which) {
    const float W = float(c.w), H = float(c.h);
    const auto r = [](int i) { uint32_t n = uint32_t(i) * 2654435761u; n ^= n >> 15; n *= 2246822519u; n ^= n >> 13; return float(n & 0xFFFFu) / 65535.f; };
    static const uint32_t gay[] = {0xFFE8402C, 0xFFF0B428, 0xFF3CA04A, 0xFF3078D0, 0xFFD85AA0, 0xFFF4F0E4};
    const auto string = [&](float sag, int n, auto f) {     // a thread across, and what hangs on it
        std::vector<float> l;
        for (int i = 0; i <= 40; ++i) { const float t = float(i) / 40, u = std::fmod(t * 4, 1.f); l.push_back(W * t); l.push_back(8 + sag * 4 * u * (1 - u)); }
        c.lines(l, 0xFFF0ECE0, 3);
        for (int i = 0; i < n; ++i) { const float t = (float(i) + .5f) / float(n), u = std::fmod(t * 4, 1.f); f(i, W * t, 8 + sag * 4 * u * (1 - u)); }
    };
    if (which == 0) string(H * .2f, 22, [&](int i, float x, float y) {
        const float z = H * (.17f + .07f * r(i)); const uint32_t k = i % 3 ? 0xFFD02840 : 0xFFF098A8;
        y += z * 1.1f; c.line(x, y - z * 1.1f, x, y, 0xFFF0ECE0, 2); c.disc(x - z * .45f, y, z * .5f, z * .5f, k); c.disc(x + z * .45f, y, z * .5f, z * .5f, k); c.shape({x - z * .9f, y + z * .2f, x + z * .9f, y + z * .2f, x, y + z * 1.35f}, k);
    });
    else if (which == 1) string(H * .16f, 20, [&](int i, float x, float y) {
        const float z = H * .2f; y += z * 1.5f; c.line(x, y - z * 1.5f, x, y - z, 0xFFF0ECE0, 2); c.disc(x, y, z * .74f, z, gay[i % 5]);
        for (int k = -1; k < 2; ++k) c.line(x - z * .6f, y + z * .38f * float(k), x + z * .6f, y + z * .38f * float(k) + (i & 1 ? 8.f : -8.f), 0xFFF8F4EA, 4);
    });
    else if (which == 2) for (int i = 0; i < 11; ++i) {
        const float x = W * (float(i) + .5f) / 11, y = H * (.56f + .14f * std::sin(float(i) * 1.9f)), z = H * .27f;
        c.shape({x - z, y, x + z, y, x + z * .62f, y + z * .5f, x - z * .62f, y + z * .5f}, 0xFFF6F2E6); c.shape({x - z * .5f, y - 3, x + z * .5f, y - 3, x, y - z * 1.1f}, gay[i % 5]); c.line(x, y - z * 1.1f, x, y, 0xFF8A7C60, 2);
        for (int k = 0; k < 2; ++k) c.ring(x - z * .9f + z * 1.8f * float(k), y + z * 1.05f, z * .46f, 0xFF3078D0, 6, 200, 140);
    }
    else if (which == 3) for (int i = 0; i < 70; ++i) {
        static const uint32_t leaf[] = {0xFFC8541C, 0xFFE09428, 0xFF9A3A1C, 0xFFD8B030, 0xFF7A5A24};
        const float x = W * r(i * 3 + 1), y = H * (.04f + .80f * r(i * 3 + 2) * r(i * 3 + 3)), z = H * (.09f + .07f * r(i + 90)), a = 6.28f * r(i + 200), cs = std::cos(a), sn = std::sin(a);
        c.shape({x + z * cs, y + z * sn, x - z * .55f * sn, y + z * .55f * cs, x - z * cs, y - z * sn, x + z * .55f * sn, y - z * .55f * cs}, leaf[i % 5]); c.line(x - z * 1.35f * cs, y - z * 1.35f * sn, x + z * .8f * cs, y + z * .8f * sn, 0xFF5A3418, 2);
    }
    else if (which == 4) for (int i = 0; i < 12; ++i) {
        const float x = W * (float(i) + .5f) / 12, y = H * (.34f + .2f * r(i)), z = H * .26f;
        if (i % 3 == 1) { c.disc(x, y + z * .3f, z * .85f, z * .8f, 0xFFE0C890); c.disc(x, y - z * .1f, z * .84f, z * .42f, 0xFF9A6A98); for (int k : {-1, 1}) c.shape({x + z * (.22f * float(k)), y + z * .2f, x + z * .55f * float(k), y + z * .02f, x + z * .5f * float(k), y + z * .3f}, 0xFF201418); c.lines({x - z * .5f, y + z * .55f, x - z * .25f, y + z * .75f, x, y + z * .58f, x + z * .25f, y + z * .75f, x + z * .5f, y + z * .55f}, 0xFF201418, 6); }
        else { c.shape({x, y, x - z * .5f, y - z * .5f, x - z * 1.3f, y - z * .2f, x - z * .9f, y + z * .05f, x - z * .5f, y + z * .02f, x, y + z * .5f, x + z * .5f, y + z * .02f, x + z * .9f, y + z * .05f, x + z * 1.3f, y - z * .2f, x + z * .5f, y - z * .5f}, 0xFF241C28); c.disc(x, y - z * .06f, z * .2f, z * .24f, 0xFF241C28); }
    }
    else if (which == 5) {
        const auto low = [&](float t) { const float u = std::fmod(t * 4, 1.f); return H * (.12f + 1.1f * u * (1 - u)); };       // it hangs in four bows
        for (int i = 0; i < 9; ++i) {                          // stars of straw and red card on threads, behind the green
            const float t = (float(i) + .5f) / 9, x = W * t, y = H * (.66f + .13f * float(i & 1)), z = H * .11f; c.line(x, low(t), x, y, 0xFFB8B0A0, 1.5f);
            std::vector<float> l;
            for (int k = 0; k < 10; ++k) { const float a = .62832f * float(k) - 1.5708f, q = k & 1 ? z * .42f : z; l.push_back(x + q * std::cos(a)); l.push_back(y + q * std::sin(a)); }
            c.shape(l, i % 3 == 1 ? 0xFFB02A28 : 0xFFD8B458);
        }
        static const uint32_t fir[] = {0xFF12301C, 0xFF1C4426, 0xFF285A32, 0xFF3A7040};
        for (int i = 0; i < 2600; ++i) {                      // needles: the dark ones first, the light ones on top
            const float t = r(i * 3 + 1), x = W * t, y = low(t) + H * .085f * (r(i * 3 + 2) + r(i * 5 + 7) - 1), a = 6.2832f * r(i * 3 + 3), z = H * (.05f + .05f * r(i + 77));
            c.line(x, y, x + z * std::cos(a), y + z * std::sin(a) * .8f + z * .25f, fir[(std::min)(3, i * 4 / 2600)], 2);
        }
        for (int i = 0; i < 26; ++i) {
            const float t = (float(i) + .2f + .6f * r(i + 400)) / 26, x = W * t, y = low(t) + H * .05f * (r(i + 500) - .3f);
            if (i % 3 == 0) { const float z = H * .055f; const uint32_t k = i % 2 ? 0xFFB4262A : 0xFFC89A34; c.disc(x, y + z, z, z, k); c.disc(x - z * .3f, y + z * .65f, z * .28f, z * .28f, 0xFFFFF2DC); }
            else { c.disc(x, y, H * .05f, H * .05f, 0x50FFC860); c.disc(x, y, H * .024f, H * .024f, 0xFFFFF0C0); }
        }
    }
    else if (which == 6) for (int i = 0; i < 16; ++i) {
        const float x = W * (float(i) + .5f) / 16, y = H * (.38f + .18f * r(i)), z = H * .17f; c.line(x, y, x + 9 * (r(i + 9) - .5f), H, 0xFF3C8A3A, 7);
        for (int k = 0; k < 6; ++k) c.disc(x + z * .68f * std::cos(1.047f * float(k)), y + z * .68f * std::sin(1.047f * float(k)), z * .42f, z * .42f, 0xFFF8E060); c.disc(x, y, z * .42f, z * .42f, 0xFFE88820);
    }
    else if (which == 7) for (int i = 0; i < 15; ++i) {
        const float x = W * (float(i) + .5f) / 15, y = H * (.36f + .16f * float(i & 1)), z = H * .22f; c.shape({x - z * .8f, y - z * .3f, x - z * .4f, y - z * .6f, x + z * .4f, y - z * .6f, x + z * .8f, y - z * .3f, x + z * .35f, y + z * .8f, x, y + z * 1.05f, x - z * .35f, y + z * .8f}, 0xFFD82838);
        c.shape({x - z * .7f, y - z * .5f, x, y - z * .95f, x + z * .7f, y - z * .5f, x, y - z * .28f}, 0xFF3C9A40); for (int k = 0; k < 7; ++k) c.disc(x + z * (.9f * r(i * 9 + k) - .45f), y + z * (.8f * r(i * 9 + k + 50) - .1f), 2.4f, 3.4f, 0xFFF8E8A0);
    }
    else if (which == 8) {
        c.disc(W * .5f, 0, H * .62f, H * .62f, 0xFFF8C830); for (int k = 0; k < 11; ++k) { const float a = .31f * float(k) + .02f; c.line(W * .5f + H * .7f * std::cos(a), H * .7f * std::sin(a), W * .5f + H * .95f * std::cos(a), H * .95f * std::sin(a), 0xFFF8C830, 9); }
        for (int i = 0; i < 10; ++i) if (i != 4 && i != 5) { const float x = W * (float(i) + .5f) / 10, y = H * .34f, z = H * .26f; if (i & 1) { c.shape({x - z * .7f, y - z * .4f, x + z * .7f, y - z * .4f, x + z * .5f, y + z, x - z * .5f, y + z}, gay[i % 5]); c.ring(x, y - z * .4f, z * .7f, 0xFFF4F0E4, 4, 180, 180); } else { c.shape({x - z * 1.2f, y + z * .3f, x - z * .4f, y - z * .4f, x, y, x + z * .4f, y - z * .4f, x + z * 1.2f, y + z * .3f, x + z * .4f, y - z * .1f, x, y + z * .3f, x - z * .4f, y - z * .1f}, 0xFFF8F8F4); } }
    }
    else if (which == 9) for (int i = 0; i < 9; ++i) {
        const float x = W * (float(i) + .5f) / 9, y = H * (.42f + .16f * r(i)), z = H * .36f;
        for (int k = 0; k < 14; ++k) { const float a = .4488f * float(k); c.line(x + z * .22f * std::cos(a), y + z * .22f * std::sin(a), x + z * std::cos(a), y + z * std::sin(a), gay[(i + (k & 1)) % 5], 6); c.disc(x + z * 1.1f * std::cos(a), y + z * 1.1f * std::sin(a), 4, 4, gay[(i + 1) % 6]); }
    }
    else string(H * .22f, 34, [&](int i, float x, float y) { const float z = H * .2f; c.shape({x - z * .62f, y, x + z * .62f, y, x, y + z * 1.9f}, i % 3 == 0 ? 0xFF3C9A50 : i % 3 == 1 ? 0xFFF4F0E4 : 0xFFF0B428); });
}
void her_book(Canvas& c, int which) {
    const float W = float(c.w), H = float(c.h);
    c.box(0, 0, W, H, which ? 0xFFDDE4E8 : 0xFFD8A24A);
    if (which) {                                           // snow, a line of sledge tracks, one far lamp
        c.shape({0, H * .56f, W * .4f, H * .50f, W, H * .58f, W, H, 0, H}, 0xFFF6F8F8);
        for (int i = 0; i < 9; ++i) { const float a = float(i) / 9; c.line(W * (.30f + .16f * a), H * (1 - .44f * a), W * (.31f + .16f * a), H * (.965f - .44f * a), 0xFF8AA0B4, 3 - 2 * a); c.line(W * (.52f - .02f * a), H * (1 - .44f * a), W * (.52f - .02f * a), H * (.965f - .44f * a), 0xFF8AA0B4, 3 - 2 * a); }
        c.disc(W * .5f, H * .53f, 5, 5, 0xFFE8A030);
    } else {                                               // a ship in the sand, small
        c.shape({0, H * .66f, W * .5f, H * .60f, W, H * .68f, W, H, 0, H}, 0xFFB87A30);
        c.shape({W * .30f, H * .56f, W * .74f, H * .545f, W * .68f, H * .635f, W * .36f, H * .64f}, 0xFF4A2A1C); c.line(W * .52f, H * .55f, W * .53f, H * .45f, 0xFF4A2A1C, 3); c.box(W * .56f, H * .50f, W * .05f, H * .05f, 0xFF4A2A1C);
        c.disc(W * .80f, H * .40f, 13, 13, 0xFFF8E8B8);
    }
    c.text(which ? L"The Slow Post" : L"Eleven Days to Read a Bell", L"Georgia", H * (which ? .095f : .078f), 0xFF22201E, W * .08f, H * .07f, W * .84f, Canvas::LEFT, true, false, true, .95f);
    c.text(L"LARA CROFT", L"Georgia", H * .055f, 0xFF22201E, W * .08f, H * .90f, W * .84f, Canvas::LEFT, false);
}
void screen(Canvas& c, int which, float t) {               // a television seen through a window, 256 x 192. No broadcast that ever was.
    const float W = float(c.w), H = float(c.h);
    if (which == 0) {                                      // a harbour far away, at midnight, in the rain
        c.box(0, 0, W, H, 0xFF0A1024);
        for (int i = 0; i < 15; ++i) { const float x = W * float(i) / 15, h = H * (.16f + .26f * std::fabs(std::sin(float(i) * 2.3f))); c.box(x, H * .72f - h, W / 15 - 2, h, 0xFF141C34); for (int k = 0; k < 10; ++k) if ((i * 7 + k * 13) % 5 < 2) c.box(x + 3 + float(k % 3) * 5, H * .72f - h + 6 + float(k / 3) * 9, 3, 4, 0xFFE8C878); }
        c.box(0, H * .72f, W, H * .28f, 0xFF101A34);
        for (int i = 0; i < 4; ++i) {
            const float q = t * .8f + float(i) * .37f, f = q - std::floor(q), x = W * (.14f + .72f * std::fabs(std::sin(std::floor(q) * 3.7f + float(i)))), y = H * (.14f + .24f * std::fabs(std::sin(std::floor(q) * 1.9f + float(i) * 2)));
            static const uint32_t ink[4] = {0xFF5A50, 0xFFD860, 0x80D8FF, 0xFFFFFF};
            for (int k = 0; k < 18; ++k) { const float a = float(k) * .349f, r = H * .22f * std::sqrt(f); c.disc(x + std::cos(a) * r, y + std::sin(a) * r + f * f * 14, 2.2f, 2.2f, uint32_t(255 * (1 - f)) << 24 | ink[i]); }
        }
    } else if (which == 1) {                               // a red plain with stones, and part of a wheel
        c.box(0, 0, W, H, 0xFFC89868); c.shape({0, H * .42f, W * .3f, H * .36f, W * .5f, H * .40f, W * .8f, H * .33f, W, H * .4f, W, H, 0, H}, 0xFF9A5432);
        for (int i = 0; i < 40; ++i) { const float y = H * (.46f + .5f * float(i) / 40), s = 2 + 9 * float(i) / 40, x = std::fmod(float(i) * 61.7f, W); c.disc(x, y, s, s * .6f, 0xFF6E3820); c.disc(x - s * .2f, y - s * .25f, s * .7f, s * .35f, 0xFFB06A44); }
        c.box(W * .70f, H * .70f, W * .22f, H * .10f, 0xFFD8D8DC); c.box(W * .72f, H * .64f, W * .18f, H * .07f, 0xFF2A3050);
        for (int i = 0; i < 3; ++i) c.disc(W * (.73f + .08f * float(i)), H * .82f, 9, 9, 0xFFB8B8BC);
        c.box(0, 0, W, H * std::fmod(t * .05f, 1.4f) * 0, 0xFF000000);
    } else if (which == 2) {                               // the new channel: five colours and a great deal of confidence
        static const uint32_t bar[5] = {0xFFE8402C, 0xFFF0A820, 0xFF48B048, 0xFF2C78C8, 0xFFA040A0};
        for (int i = 0; i < 5; ++i) c.box(W * float(i) / 5, 0, W / 5 + 1, H, bar[(i + int(t * 1.6f)) % 5]);
        c.disc(W / 2, H / 2, H * .34f, H * .34f, 0xFFF8F4EA); c.text(L"FIVE", L"Impact", H * .30f, 0xFF20222A, 0, H * .32f, W, Canvas::CENTRE);
    } else if (which == 4) {                               // half past six: a doorway, somebody with a plait in it, and a strap under her
        const float k = std::fmod(t * .06f, 1.f), g = H * (.90f + .05f * k), z = 1 + .22f * k, cx = W * (.52f + .03f * std::sin(t * .4f));
        c.box(0, 0, W, H, 0xFF2A3440);
        for (int i = 0; i < 6; ++i) for (int j = 0; j < 8; ++j) c.box(float(j) * W / 7 - float(i % 2) * W / 14 + 1, float(i) * H / 6 + 1, W / 7 - 3, H / 6 - 3, 0xFF36424E);
        c.box(cx - 44 * z, H * .30f, 88 * z, H, 0xFFE8D8A8); c.disc(cx, H * .30f, 44 * z, 40 * z, 0xFFE8D8A8);
        const uint32_t ink = 0xFF1E1A1C;
        c.disc(cx, g - 104 * z, 9 * z, 11 * z, 0xFFC89878); c.shape({cx - 10 * z, g - 104 * z, cx - 7 * z, g - 118 * z, cx + 8 * z, g - 117 * z, cx + 9 * z, g - 106 * z, cx, g - 112 * z}, 0xFF4A2C1C);
        c.lines({cx - 8 * z, g - 108 * z, cx - 14 * z, g - 88 * z, cx - 10 * z, g - 66 * z}, 0xFF4A2C1C, 4 * z);
        c.shape({cx - 12 * z, g - 92 * z, cx + 12 * z, g - 92 * z, cx + 9 * z, g - 58 * z, cx - 9 * z, g - 58 * z}, 0xFF4E9A98);
        c.shape({cx - 10 * z, g - 58 * z, cx + 10 * z, g - 58 * z, cx + 15 * z, g, cx + 5 * z, g, cx, g - 46 * z, cx - 6 * z, g, cx - 15 * z, g}, ink);
        c.lines({cx + 11 * z, g - 90 * z, cx + 24 * z, g - 74 * z, cx + 12 * z, g - 62 * z}, 0xFFC89878, 5 * z);
        c.box(0, H * .80f, W, H * .20f, 0xFF16306A); c.box(0, H * .80f, W, 3, 0xFFF0C040);
        c.text(int(t / 4) % 2 ? L"LARA CROFT" : L"HALF PAST SIX", L"Arial", H * .10f, 0xFFFFFFFF, W * .05f, H * .835f, W * .9f, Canvas::LEFT, true);
    } else {                                               // a count: two swing hands, a map that changes its mind
        c.box(0, 0, W, H, 0xFF14205A); c.box(0, H * .84f, W, H * .16f, 0xFFB02A24);
        for (int i = 0; i < 40; ++i) c.box(W * .06f + float(i % 8) * 13, H * .14f + float(i / 8) * 22, 11, 19, (i * 7 + int(t * .4f)) % 5 < 2 ? 0xFF0E6A70 : (i * 3) % 4 ? 0xFF6A1E3E : 0xFF7A9A1E);
        c.ring(W * .74f, H * .70f, H * .42f, 0xFFD8D8E0, 5, 180, 180);
        const float a = std::sin(t * .7f) * .5f + .3f;
        c.line(W * .74f, H * .70f, W * .74f + std::sin(a) * H * .38f, H * .70f - std::cos(a) * H * .38f, 0xFFF4E8B0, 7);
        c.text(L"KINGSMERE: RECOUNT", L"Arial", H * .10f, 0xFFFFFFFF, 0, H * .86f, W, Canvas::CENTRE, true);
    }
}
} }
