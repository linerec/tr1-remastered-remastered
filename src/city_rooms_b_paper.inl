// A part of city_rooms_b.cpp: the Kingsmere Courier of the day. Three pages, set when they are looked at, out of
// paper_words.inl (laras_home/city/rooms_paper.txt). No two days running read the same.
#include "paper_words.inl"

namespace courier {
using paint::Canvas;
using pen::Flow;
constexpr uint32_t PAPER = 0xFFDFD8C6, INK = 0xFF24201E, SOFT = 0xFF5C564E, DARK = 0xFF2C2A28, MID = 0xFF76716A, LIGHT = 0xFFEAE5D8, GROUND = 0xFFB9B3A5;
constexpr int W = 980, H = 1300;

const PaperRow* row(const char* key) {
    for (const auto& q : kPaper) if (!strcmp(q.key, key)) return &q;
    return nullptr;
}
std::wstring text(const char* key, const std::wstring& t = L"") {
    const PaperRow* const q = row(key);
    std::wstring s = !q ? L"" : ko() ? q->ko : q->en;
    const size_t k = s.find(L"{t}");
    if (k != std::wstring::npos) s.replace(k, 3, t);
    return s;
}
std::wstring text(const char* kind, int i, const char* part = "") { char s[40]; sprintf_s(s, "%s.%02d%s", kind, i, part); return text(s); }

// A story: its headline, two paragraphs, the picture that goes with it.
struct Story { const PaperRow* head = nullptr; std::string key, art; };
Story story(const std::string& key) {
    Story s;
    const std::string h = key + ".h.";
    for (const auto& q : kPaper) if (!strncmp(q.key, h.c_str(), h.size())) { s.head = &q; s.key = key; s.art = q.key + h.size(); return s; }
    return s;
}
int many(const char* kind, const char* tail) {              // how many there are of a kind: any.00.h, any.01.h ..
    int n = 0;
    for (;; ++n) {
        char s[40];
        sprintf_s(s, "%s.%02d%s", kind, n, tail);
        bool there = false;
        for (const auto& q : kPaper) if (!strncmp(q.key, s, strlen(s))) { there = true; break; }
        if (!there) return n;
    }
}
Story dated(int day) {
    const auto d = almanac::date(day);
    char s[8];
    sprintf_s(s, "%02d%02d", d.month, d.day);
    return story(s);
}
Story any(int i) { char s[12]; sprintf_s(s, "any.%02d", i % many("any", ".h.")); return story(s); }
Story lead(int day) {                                       // the days without a story of their own go through the others in turn
    day = (day % 365 + 365) % 365;
    const Story s = dated(day);
    if (s.head) return s;
    int k = 0;
    for (int i = 0; i < day; ++i) k += dated(i).head == nullptr;
    return any(k);
}
Story second(int day) {                                     // page two: neither yesterday's, nor today's or tomorrow's front
    const int n = many("any", ".h.");
    const std::string no[3] = {lead(day - 1).key, lead(day).key, lead(day + 1).key};
    int k = (day * 5 + 3) % n;
    for (int i = 0; i < n; ++i, k = (k + 1) % n) { const Story s = any(k); if (s.key != no[0] && s.key != no[1] && s.key != no[2]) return s; }
    return any(k);
}
// The front page after an evening on which the news had Lara Croft in it (city_fame.h): her chapter, else 0xFF.
int croft(int day) {
    fame::Story f[4];
    const int n = day >= almanac::day_of(8, 31) && day <= almanac::day_of(9, 6) ? 0 : fame::stories(day, 8.f, f, 4);
    for (int i = 0; i < n; ++i) if (f[i].stage == fame::FrontPage) return f[i].chapter;
    return 0xFF;
}
bool quiet(int day) { return day >= almanac::day_of(8, 31) && day <= almanac::day_of(9, 6); }

std::wstring date_words(int day) {
    const auto d = almanac::date(day);
    static const wchar_t* const we[7] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
    static const wchar_t* const wk[7] = {L"\uc6d4", L"\ud654", L"\uc218", L"\ubaa9", L"\uae08", L"\ud1a0", L"\uc77c"};
    static const wchar_t* const me[12] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"};
    wchar_t s[64];
    if (ko()) swprintf_s(s, L"1997\ub144 %d\uc6d4 %d\uc77c %ls\uc694\uc77c", d.month, d.day, wk[d.weekday]);
    else swprintf_s(s, L"%ls, %d %ls 1997", we[d.weekday], d.day, me[d.month - 1]);
    return s;
}

// ------------------------------------------------------------------------------------------------ pictures, in three greys
void art(Canvas& c, const std::string& what, float x, float y, float w, float h) {
    const auto is = [&](const char* s) { return what == s; };
    const float cx = x + w * .5f, cy = y + h * .5f;
    c.box(x, y, w, h, GROUND);
    const auto sea = [&](float top) {
        c.box(x, top, w, y + h - top, MID);
        for (int i = 0; i < 8; ++i) { const float yy = top + 8 + i * (y + h - top) / 8; for (int k = 0; k < 9; ++k) { const float q = x + 10 + k * w / 9 + (i * 17) % 23; if (q + 26 < x + w) c.line(q, yy, q + 26, yy, k % 2 ? LIGHT : DARK, 2); } }
    };
    const auto roofs = [&](float base) {
        for (int i = 0; i < 11; ++i) { const float q = x + i * w / 11, t = 26.f + float((i * 13) % 22); c.shape({q, base, q, base - t, q + w / 22, base - t - 18, q + w / 11, base - t, q + w / 11, base}, i % 2 ? DARK : 0xFF45423E); c.box(q + 9, base - t + 8, 7, 9, (i * 7) % 3 ? LIGHT : MID); }
    };
    const auto spokes = [&](float px, float py, float r0, float r1, int n, uint32_t ink, float t) { for (int i = 0; i < n; ++i) { const float a = kTurn * i / n; c.line(px + r0 * std::cos(a), py + r0 * std::sin(a), px + r1 * std::cos(a), py + r1 * std::sin(a), ink, t); } };
    if (is("croft")) {                                      // a door in the dark, and somebody in it with a plait
        c.box(x, y, w, h, DARK);
        for (int i = 0; i < 7; ++i) for (int k = 0; k < 9; ++k) { const float l = (std::max)(x, x + k * w / 8 - (i % 2) * w / 16 + 2), r = (std::min)(x + w, x + (k + 1) * w / 8 - (i % 2) * w / 16 - 2); if (r > l) c.box(l, y + i * h / 7 + 2, r - l, h / 7 - 4, 0xFF383532); }
        c.box(cx - 78, cy - 70, 156, y + h - cy + 70, LIGHT); c.disc(cx, cy - 70, 78, 78, LIGHT);
        c.shape({cx - 78, y + h, cx + 78, y + h, cx + 150, y + h + 0.f, cx + 40, cy + 90, cx - 40, cy + 90, cx - 150, y + h}, 0xFFCFC8B8);
        const float g = y + h - 26;
        c.disc(cx + 4, g - 178, 15, 18, INK);
        c.shape({cx - 17, g - 158, cx + 24, g - 158, cx + 18, g - 104, cx + 22, g - 84, cx - 16, g - 84, cx - 12, g - 104}, INK);
        c.shape({cx - 16, g - 86, cx + 3, g - 86, cx - 6, g, cx - 26, g}, INK); c.shape({cx + 4, g - 86, cx + 22, g - 86, cx + 36, g, cx + 18, g}, INK);
        c.lines({cx - 15, g - 154, cx - 34, g - 122, cx - 22, g - 96}, INK, 9); c.lines({cx + 22, g - 154, cx + 44, g - 128, cx + 66, g - 146}, INK, 9);
        c.lines(pen::smooth_line({cx - 6, g - 184, cx - 24, g - 166, cx - 26, g - 134, cx - 16, g - 106}), INK, 7);
        c.line(cx + 66, g - 146, cx + 66, g - 170, INK, 4); c.disc(cx + 66, g - 178, 9, 12, 0xFFFFFFFF); c.ring(cx + 66, g - 178, 20, 0x90FFFFFF, 6);
    } else if (is("ship") || is("morse")) {
        sea(cy + 56);
        c.shape({x + 60, cy + 30, x + w - 40, cy + 14, x + w - 78, cy + 84, x + 92, cy + 84}, DARK);
        c.box(cx - 70, cy - 22, 150, 46, LIGHT); c.box(cx - 40, cy - 54, 84, 34, LIGHT); c.box(cx - 8, cy - 104, 34, 52, DARK); c.box(cx - 8, cy - 96, 34, 10, LIGHT);
        for (int i = 0; i < 6; ++i) c.disc(cx - 52 + i * 23.f, cy + 2, 5, 5, DARK);
        c.lines(pen::smooth_line({cx + 10, cy - 108, cx - 20, cy - 130, cx - 70, cy - 122, cx - 120, cy - 138}), LIGHT, 14);
        if (is("ship")) { c.lines({x + 40, y + h, x + 40, y + 24, x + 160, y + 40}, DARK, 7); c.line(x + 40, y + 70, x + 110, y + 34, DARK, 4); c.line(x + 150, y + 40, x + 150, cy - 30, DARK, 2); }
        else for (int i = 0; i < 4; ++i) { c.ring(x + w - 60, y + 50, 16.f + i * 16, DARK, 4, 120, 120); }
    } else if (is("snow") || is("rain") || is("fog")) {
        roofs(y + h - 40);
        c.box(x, y + h - 42, w, 42, is("snow") ? LIGHT : MID);
        for (int i = 0; i < 90; ++i) {
            const unsigned r = unsigned(i + 7) * 2654435761u;
            const float q = x + float(r % unsigned(w)), t = y + float((r >> 12) % unsigned(h - 12)) + 4;
            if (is("snow")) c.disc(q, t, 2.f + i % 4, 2.f + i % 4, 0xFFFFFFFF); else if (is("rain")) c.line(q, t, q - 5, t + 20, i % 3 ? LIGHT : DARK, 2);
        }
        if (is("fog")) for (int i = 0; i < 9; ++i) c.box(x, y + i * h / 9 + 6, w, h / 9 - 4, 0xA0D8D2C4);
        if (!is("snow")) { c.shape({cx - 60, y + h - 66, cx, y + h - 128, cx + 60, y + h - 66}, DARK); c.line(cx, y + h - 70, cx, y + h - 18, DARK, 5); }
        else { c.disc(cx, y + h - 44, 34, 30, 0xFFFFFFFF); c.disc(cx, y + h - 92, 23, 22, 0xFFFFFFFF); c.box(cx - 22, y + h - 124, 44, 6, DARK); c.box(cx - 14, y + h - 146, 28, 24, DARK); c.disc(cx - 7, y + h - 95, 3, 3, DARK); c.disc(cx + 7, y + h - 95, 3, 3, DARK); }
    } else if (is("comet") || is("moon") || is("mars")) {
        c.box(x, y, w, h, is("mars") ? MID : DARK);
        for (int i = 0; i < 46; ++i) { const unsigned r = unsigned(i + 3) * 2654435761u; c.disc(x + 3 + float(r % unsigned(w - 6)), y + 3 + float((r >> 12) % unsigned(h * .7f)), 1.7f, 1.7f, LIGHT); }
        if (is("comet")) { c.shape({cx + 90, cy - 36, cx - 150, cy - 128, cx - 130, cy - 96}, 0x90EAE5D8); c.shape({cx + 90, cy - 36, cx - 90, cy - 140, cx - 100, cy - 128}, 0x70FFFFFF); c.disc(cx + 90, cy - 36, 13, 13, 0xFFFFFFFF); }
        if (is("moon")) { c.disc(cx, cy - 30, 78, 78, LIGHT); c.disc(cx - 16, cy - 38, 77, 77, 0xE82C2A28); c.ring(cx, cy - 30, 78, MID, 2); }
        if (is("mars")) { c.box(x, cy + 10, w, y + h - cy - 10, 0xFF9A948A); for (int i = 0; i < 30; ++i) { const float s = 5.f + float((i * 7) % 16); c.disc(x + 14 + float((i * 113) % int(w - 30)), cy + 26 + float((i * 47) % int(h * .4f)), s, s * .6f, i % 2 ? DARK : 0xFF605A52); } c.box(cx - 40, cy + 34, 80, 12, LIGHT); for (int i = 0; i < 3; ++i) c.disc(cx - 32 + i * 32.f, cy + 56, 11, 11, INK); c.line(cx + 20, cy + 34, cx + 20, cy + 8, LIGHT, 3); }
        else roofs(y + h);
    } else if (is("ball")) {
        c.box(x, y, w, h, MID);
        c.lines({x + 50, y + h - 20, x + 50, y + 50, x + w - 50, y + 50, x + w - 50, y + h - 20}, LIGHT, 8);
        for (int i = 1; i < 14; ++i) c.line(x + 50 + i * (w - 100) / 14, y + 54, x + 50 + i * (w - 100) / 14, y + h - 20, 0x80EAE5D8, 1.5f);
        for (int i = 1; i < 8; ++i) c.line(x + 54, y + 50 + i * (h - 70) / 8, x + w - 54, y + 50 + i * (h - 70) / 8, 0x80EAE5D8, 1.5f);
        c.disc(cx + 40, cy + 20, 42, 42, 0xFFFFFFFF); spokes(cx + 40, cy + 20, 16, 40, 5, DARK, 4); c.disc(cx + 40, cy + 20, 17, 17, DARK); c.ring(cx + 40, cy + 20, 42, DARK, 3);
        c.lines(pen::smooth_line({cx - 130, y + h, cx - 110, cy + 60, cx - 60, cy + 10, cx - 20, cy + 26, cx - 26, cy + 90}), DARK, 34);
    } else if (is("bridge")) {
        sea(cy + 50); roofs(cy + 52);
        c.box(x, cy - 10, w, 24, DARK);
        for (int i = 0; i < 4; ++i) { const float q = x + 60 + i * 110.f; c.box(q - 14, cy + 10, 28, 90, DARK); }
        for (int i = 0; i < 3; ++i) c.ring(x + 115 + i * 110.f, cy + 70, 52, DARK, 9, 180, 180);
        for (int i = 0; i < 20; ++i) c.line(x + i * w / 20, cy - 34, x + i * w / 20, cy - 10, DARK, 3);
        c.line(x, cy - 34, x + w, cy - 34, DARK, 4);
        c.box(cx - 20, cy - 76, 96, 54, LIGHT); c.box(cx - 20, cy - 50, 96, 6, DARK); for (int i = 0; i < 4; ++i) c.box(cx - 13 + i * 23.f, cy - 70, 16, 14, DARK);
    } else if (is("sun")) {
        sea(cy + 40);
        spokes(cx, cy - 30, 66, 100, 18, LIGHT, 8); c.disc(cx, cy - 30, 58, 58, 0xFFFFFFFF);
        c.lines({cx - 150, cy + 90, cx - 100, cy + 30, cx - 60, cy + 90}, DARK, 6); c.line(cx - 130, cy + 62, cx - 60, cy + 60, LIGHT, 12);
    } else if (is("veg")) {
        c.disc(cx, cy + 30, 86, 74, LIGHT); c.disc(cx, cy + 8, 82, 46, MID);
        for (int i = 0; i < 5; ++i) c.shape({cx - 10, cy - 34, cx + 10, cy - 34, cx + (i - 2) * 52.f, cy - 124 + std::abs(i - 2) * 22.f}, i % 2 ? DARK : 0xFF4A4742);
        c.lines({cx, cy + 100, cx + 10, cy + 136}, LIGHT, 10);
    } else if (is("ballot")) {
        c.box(cx - 90, cy - 20, 180, 130, DARK); c.box(cx - 100, cy - 34, 200, 20, 0xFF45423E); c.box(cx - 44, cy - 28, 88, 7, 0xFF000000);
        c.turn(-9, cx, cy - 80); c.box(cx - 40, cy - 124, 80, 98, 0xFFFFFFFF); for (int i = 0; i < 4; ++i) { c.box(cx - 32, cy - 114 + i * 20.f, 42, 5, MID); c.frame(cx + 16, cy - 118 + i * 20.f, 14, 14, DARK, 2); }
        c.line(cx + 18, cy - 96, cx + 28, cy - 86, INK, 3); c.line(cx + 28, cy - 96, cx + 18, cy - 86, INK, 3); c.turn(0, 0, 0);
    } else if (is("sheep")) {
        c.box(x, cy + 70, w, y + h - cy - 70, MID);
        for (int s = 0; s < 2; ++s) { const float q = cx - 100 + s * 190.f; for (int i = 0; i < 9; ++i) c.disc(q + 38 * std::cos(i * .7f), cy + 20 * std::sin(i * .7f), 27, 25, LIGHT); c.disc(q - 62, cy - 14, 18, 23, DARK); for (int k = 0; k < 4; ++k) c.box(q - 34 + k * 20.f, cy + 28, 8, 48, DARK); }
    } else if (is("milk")) {
        c.box(x, cy + 80, w, y + h - cy - 80, MID);
        for (int i = 0; i < 3; ++i) { const float q = cx - 90 + i * 90.f; c.box(q - 26, cy - 30, 52, 116, 0xFFFFFFFF, 10); c.box(q - 13, cy - 74, 26, 50, 0xFFFFFFFF); c.box(q - 16, cy - 84, 32, 13, i == 1 ? DARK : MID); }
    } else if (is("duck")) {
        sea(cy + 34);
        for (int i = 0; i < 3; ++i) { const float s = i == 1 ? 1.3f : .8f, q = cx - 130 + i * 126.f, t = cy + 30; c.disc(q, t, 48 * s, 28 * s, LIGHT); c.disc(q + 34 * s, t - 36 * s, 21 * s, 20 * s, LIGHT); c.shape({q + 52 * s, t - 40 * s, q + 78 * s, t - 33 * s, q + 52 * s, t - 27 * s}, DARK); c.disc(q + 40 * s, t - 40 * s, 4 * s, 4 * s, INK); }
    } else if (is("letter")) {
        for (int i = 3; i >= 0; --i) { c.turn(-10.f + i * 6, cx, cy); c.box(cx - 110 + i * 8.f, cy - 66 - i * 10.f, 220, 136, i % 2 ? 0xFFD0CABC : 0xFFFFFFFF); c.frame(cx - 110 + i * 8.f, cy - 66 - i * 10.f, 220, 136, MID, 2); }
        c.lines({cx - 108, cy - 64, cx, cy + 20, cx + 108, cy - 64}, MID, 3); c.turn(0, 0, 0);
    } else if (is("money")) {
        for (int i = 0; i < 4; ++i) for (int k = 0; k < 3 + (i * 5) % 6; ++k) { c.disc(x + 70 + i * 96.f, y + h - 40 - k * 17.f, 42, 14, DARK); c.disc(x + 70 + i * 96.f, y + h - 44 - k * 17.f, 42, 14, k % 2 ? LIGHT : 0xFFCFC8B8); }
    } else if (is("fair")) {
        c.box(x, y + h - 40, w, 40, MID);
        c.ring(cx + 60, cy - 10, 98, DARK, 7); spokes(cx + 60, cy - 10, 0, 98, 10, DARK, 3); for (int i = 0; i < 10; ++i) { const float a = kTurn * i / 10; c.box(cx + 50 + 98 * std::cos(a), cy - 12 + 98 * std::sin(a), 20, 16, i % 2 ? LIGHT : INK); }
        c.lines({cx, y + h - 40, cx + 60, cy - 10, cx + 120, y + h - 40}, DARK, 7);
        c.shape({x + 20, y + h - 40, x + 20, cy + 50, x + 90, cy - 20, x + 160, cy + 50, x + 160, y + h - 40}, LIGHT); for (int i = 0; i < 4; ++i) c.shape({x + 90, cy - 20, x + 20 + i * 38.f, cy + 50, x + 38 + i * 38.f, cy + 50}, DARK);
    } else if (is("beer")) {
        c.box(cx - 70, cy - 66, 124, 170, LIGHT, 12); c.box(cx - 60, cy - 40, 104, 134, 0xFF8A8478); c.ring(cx + 66, cy + 16, 40, LIGHT, 15, -90, 180);
        for (int i = 0; i < 6; ++i) c.disc(cx - 62 + i * 22.f, cy - 66, 20, 18, 0xFFFFFFFF);
        c.disc(cx - 8, cy + 118, 90, 12, DARK);
    } else if (is("castle")) {
        c.box(x, cy + 80, w, y + h - cy - 80, 0xFFCFC8B8);
        const float g = cy + 84;
        c.box(cx - 100, g - 70, 200, 70, MID); for (int s = -1; s <= 1; s += 2) { c.box(cx + s * 96 - 27, g - 126, 54, 126, 0xFF605A52); for (int i = 0; i < 3; ++i) c.box(cx + s * 96 - 27 + i * 20.f, g - 140, 13, 16, 0xFF605A52); c.line(cx + s * 96, g - 140, cx + s * 96, g - 184, DARK, 3); c.shape({cx + s * 96, g - 184, cx + s * 96 + 32, g - 174, cx + s * 96, g - 164}, DARK); }
        c.disc(cx, g - 26, 21, 26, DARK); c.box(cx - 21, g - 26, 42, 26, DARK);
    } else if (is("clock")) {
        c.disc(cx, cy, 118, 118, DARK); c.disc(cx, cy, 106, 106, 0xFFFFFFFF);
        for (int i = 0; i < 12; ++i) { const float a = kTurn * i / 12; c.line(cx + 88 * std::cos(a), cy + 88 * std::sin(a), cx + 100 * std::cos(a), cy + 100 * std::sin(a), INK, i % 3 ? 3.f : 7.f); }
        c.line(cx, cy, cx - 48, cy - 30, INK, 9); c.line(cx, cy, cx + 14, cy - 82, INK, 6); c.disc(cx, cy, 8, 8, INK);
    } else if (is("fire")) {
        c.box(x, y, w, h, DARK);
        for (int i = 0; i < 9; ++i) c.shape({cx - 120 + i * 24.f, y + h, cx - 60 + i * 24.f, y + h, cx - 80 + i * 20.f + float((i * 11) % 17), cy - 60 + float((i * 37) % 80)}, i % 2 ? LIGHT : 0xFFFFFFFF);
        for (int i = 0; i < 3; ++i) spokes(x + 70 + i * 140.f, y + 56 + (i % 2) * 34.f, 8, 40, 12, LIGHT, 3);
    } else if (is("poppy")) {
        for (int k = 0; k < 4; ++k) { const float a = kTurn * k / 4 + .4f; c.disc(cx + 44 * std::cos(a), cy + 40 * std::sin(a), 56, 50, k % 2 ? MID : 0xFF8A8478); }
        c.disc(cx, cy, 25, 25, INK); spokes(cx, cy, 25, 38, 14, INK, 3);
    } else if (is("tv")) {
        c.box(cx - 140, cy - 100, 280, 206, DARK, 16); c.box(cx - 120, cy - 82, 200, 166, LIGHT, 18);
        for (int i = 0; i < 260; ++i) c.box(cx - 116 + float((i * 71) % 190), cy - 78 + float((i * 43) % 156), 5, 3, i % 2 ? DARK : MID);
        c.disc(cx + 110, cy - 52, 13, 13, LIGHT); c.disc(cx + 110, cy - 14, 13, 13, LIGHT); c.lines({cx - 60, y + 6, cx, cy - 100, cx + 80, y + 10}, DARK, 4);
    } else if (is("lights")) {
        c.box(x, y, w, h, DARK); roofs(y + h);
        for (int r = 0; r < 3; ++r) { std::vector<float> l; for (int i = 0; i <= 12; ++i) { const float u = i / 12.f; l.push_back(x + u * w); l.push_back(y + 26 + r * 52 + 60 * u * (1 - u) * 2); } c.lines(l, MID, 2); for (int i = 1; i < 12; ++i) { c.disc(l[size_t(i) * 2], l[size_t(i) * 2 + 1] + 9, 9, 12, i % 3 ? 0xFFFFFFFF : LIGHT); c.disc(l[size_t(i) * 2], l[size_t(i) * 2 + 1] + 9, 17, 20, 0x30FFFFFF); } }
    } else if (is("bone")) {
        c.turn(-18, cx, cy); c.box(cx - 100, cy - 17, 200, 34, 0xFFFFFFFF); for (int s = -1; s <= 1; s += 2) for (int t = -1; t <= 1; t += 2) c.disc(cx + s * 106, cy + t * 19, 25, 25, 0xFFFFFFFF); c.turn(0, 0, 0);
    } else if (is("cock")) {
        c.line(cx, cy + 20, cx, y + h, DARK, 7); c.line(cx - 90, cy + 46, cx + 90, cy + 46, DARK, 5); c.shape({cx + 118, cy + 46, cx + 88, cy + 34, cx + 88, cy + 58}, DARK);
        c.shape({cx - 84, cy - 50, cx - 40, cy - 4, cx + 30, cy - 8, cx + 52, cy - 74, cx + 80, cy - 66, cx + 58, cy + 10, cx + 10, cy + 30, cx - 40, cy + 24}, DARK); c.shape({cx + 48, cy - 78, cx + 54, cy - 98, cx + 62, cy - 82, cx + 72, cy - 98, cx + 78, cy - 66}, DARK); c.shape({cx - 84, cy - 50, cx - 118, cy - 84, cx - 60, cy - 90, cx - 34, cy - 10}, 0xFF45423E);
        for (int i = 0; i < 6; ++i) c.lines(pen::smooth_line({x + 6, y + 30 + i * 42.f, x + 70, y + 20 + i * 42.f, x + 130, y + 36 + i * 42.f}), LIGHT, 3);
    } else if (is("egg")) {
        c.disc(cx, cy + 10, 92, 110, 0xFFFFFFFF); c.disc(cx - 26, cy - 34, 24, 30, 0xFFF4F0E6); c.ring(cx, cy + 10, 2, MID, 1);
        c.box(cx - 40, cy - 10, 80, 54, 0xFF9A948A); c.box(cx - 34, cy - 4, 68, 42, 0xFFCFD0B8); c.box(cx - 14, cy + 6, 8, 8, INK); c.box(cx + 8, cy + 6, 8, 8, INK); c.box(cx - 10, cy + 24, 22, 5, INK); for (int i = -1; i <= 1; ++i) c.disc(cx + i * 22.f, cy + 62, 7, 7, MID);
    } else if (is("cat")) {
        c.disc(cx, cy + 60, 80, 74, DARK); c.disc(cx, cy - 34, 52, 46, DARK); c.shape({cx - 48, cy - 50, cx - 42, cy - 106, cx - 8, cy - 74}, DARK); c.shape({cx + 48, cy - 50, cx + 42, cy - 106, cx + 8, cy - 74}, DARK);
        c.disc(cx - 19, cy - 38, 10, 12, LIGHT); c.disc(cx + 19, cy - 38, 10, 12, LIGHT); c.box(cx - 21, cy - 48, 4, 20, INK); c.box(cx + 17, cy - 48, 4, 20, INK); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; ++i) c.line(cx + s * 12, cy - 16 + i * 4.f, cx + s * 78, cy - 30 + i * 14.f, LIGHT, 1.5f);
        c.lines(pen::smooth_line({cx + 60, cy + 110, cx + 130, cy + 100, cx + 140, cy + 40, cx + 112, cy + 20}), DARK, 16);
    } else {                                                // a key, and whatever has no picture
        c.ring(cx - 90, cy, 46, DARK, 17); c.box(cx - 46, cy - 9, 190, 18, DARK); c.box(cx + 96, cy + 4, 14, 44, DARK); c.box(cx + 122, cy + 4, 14, 32, DARK);
    }
    for (float q = 3; q < h; q += 4) c.line(x, y + q, x + w, y + q, 0x22302C28, 1);             // the screen of the block
    c.frame(x, y, w, h, INK, 1.5f);
}
void sky_art(Canvas& c, char sky, char mark, float x, float y) {          // 150 x 110
    const bool sun = strchr("cfsmet", sky) != nullptr, cloud = sky != 'c';
    if (sun) { const float r = sky == 'c' ? 34.f : 26.f, px = x + (cloud ? 48 : 75), py = y + (cloud ? 38 : 54); for (int i = 0; i < 12; ++i) { const float a = kTurn * i / 12; c.line(px + (r + 7) * std::cos(a), py + (r + 7) * std::sin(a), px + (r + 18) * std::cos(a), py + (r + 18) * std::sin(a), INK, 4); } c.disc(px, py, r, r, INK); c.disc(px, py, r - 5, r - 5, LIGHT); }
    if (cloud) { const uint32_t k = strchr("RrSht", sky) ? SOFT : 0xFF8E887C; c.disc(x + 60, y + 66, 26, 22, k); c.disc(x + 92, y + 54, 32, 29, k); c.disc(x + 120, y + 68, 22, 19, k); c.box(x + 54, y + 66, 72, 22, k); }
    if (strchr("sreRmhtd", sky)) for (int i = 0; i < (sky == 'R' ? 9 : sky == 'd' ? 4 : 6); ++i) c.line(x + 50 + i % 6 * 15.f, y + 94 + (i / 6) * 12.f, x + 44 + i % 6 * 15.f, y + 110 + (i / 6) * 12.f, INK, 3);
    if (strchr("wSL", sky)) for (int i = 0; i < 6; ++i) c.disc(x + 48 + i * 16.f, y + 100 + (i % 2) * 10.f, 5, 5, INK);
    if (strchr("th", sky)) c.shape({x + 92, y + 82, x + 76, y + 108, x + 90, y + 106, x + 80, y + 130, x + 108, y + 98, x + 94, y + 100, x + 104, y + 82}, INK);
    if (mark == 'F') for (int i = 0; i < 3; ++i) c.line(x + 10, y + 96 + i * 10.f, x + 146, y + 96 + i * 10.f, SOFT, 3);
}
const wchar_t* heavy() { return ko() ? L"Malgun Gothic" : L"Georgia"; }

// ------------------------------------------------------------------------------------------------ pages
void sheet(Canvas& c, int page, int day) {
    c.box(16, 12, W - 24, 1244, 0x60000000);
    c.box(10, 8, W - 20, 1242, PAPER);
    c.box(10, 626, W - 20, 2, 0x28302820); c.box(10, 628, W - 20, 1, 0x50FFFFFF);               // where it was folded
    (void)page; (void)day;
}
float story_at(Canvas& c, const Story& s, float x, float y, float w, float head, float px, bool two) {       // returns where it ends
    if (!s.head) return y;
    const float hh = c.text(ko() ? s.head->ko : s.head->en, heavy(), pen::size(head), INK, x, y, w, Canvas::LEFT, true, false, true);
    y += hh + 8;
    const std::wstring a = text((s.key + ".a").c_str()), b = text((s.key + ".b").c_str());
    if (two) {
        const float g = 26, ww = (w - g) * .5f;
        const float ha = c.text(a, pen::serif(), pen::size(px), INK, x, y, ww, Canvas::LEFT, false, false, true), hb = c.text(b, pen::serif(), pen::size(px), INK, x + ww + g, y, ww, Canvas::LEFT, false, false, true);
        c.line(x + ww + g * .5f, y + 4, x + ww + g * .5f, y + (std::max)(ha, hb), 0x80302820, 1);
        return y + (std::max)(ha, hb) + 10;
    }
    Flow f{c, x, y, w};
    f.para(a, px, .35f, INK); f.para(b, px, .2f, INK);
    return f.y;
}
float brief_at(Canvas& c, int i, float x, float y, float w, float px) {
    const std::wstring s = text("brief", i);
    const size_t k = s.find(L':');
    Flow f{c, x, y, w};
    f.para(s.substr(0, k), px * .86f, .12f, INK, Canvas::LEFT, true);
    f.para(s.substr((std::min)(s.size(), k + 2)), px, .3f, INK);
    return f.y;
}
// lead false: as it hangs in the newsroom before five o'clock, the space of the main story still free.
void front(Canvas& c, int day, bool whole = true) {
    const Story s = lead(day);
    const bool train = lasttrain::printed(day);
    const bool still = !train && quiet(day);
    for (int e = 0; e < 2; ++e) {                           // an anchor on either side of the name
        const float x = e ? W - 78.f : 78.f, y = 62;
        c.ring(x, y - 26, 7, INK, 3.5f); c.line(x, y - 19, x, y + 24, INK, 5); c.line(x - 15, y - 10, x + 15, y - 10, INK, 4); c.ring(x, y + 2, 24, INK, 5, 20, 140);
    }
    c.text(text("name"), heavy(), ko() ? 64.f : 60.f, INK, 110, ko() ? 22.f : 28.f, W - 220, Canvas::CENTRE, true);
    c.line(34, 112, W - 34, 112, INK, 3); c.line(34, 144, W - 34, 144, INK, 1.5f);
    c.text(date_words(day), pen::serif(), pen::size(20), INK, 40, 116, 400);
    c.text(text("since"), pen::serif(), pen::size(18), SOFT, 300, 118, 380, Canvas::CENTRE, false, !ko());
    wchar_t no[24];
    swprintf_s(no, L"No. %d", 50112 + day - day / 7);
    c.text(no, L"Georgia", 20, INK, W - 240, 116, 200, Canvas::RIGHT);
    const auto pencil = [&](const wchar_t* t, float px, float x, float y0, float w) { c.text(t, L"Segoe Print", px, 0xFF3A68B8, x, y0, w, Canvas::CENTRE, true); };
    if (!whole && still) { pencil(ko() ? L"?" : L"?", 120, 100, 520, W - 200); return; }
    if (still) {                                            // a page with a border, and little on it
        c.frame(60, 190, W - 120, 1020, INK, 14);
        float y = 380;
        y += c.text(ko() ? s.head->ko : s.head->en, heavy(), pen::size(64), INK, 110, y, W - 220, Canvas::CENTRE, true, false, true) + 60;
        Flow f{c, 170, y, W - 340};
        f.para(text((s.key + ".a").c_str()), 36, 1.f, INK, Canvas::CENTRE);
        f.para(text((s.key + ".b").c_str()), 32, 0, INK, Canvas::CENTRE);
        return;
    }
    float y = 154;
    const int her = croft(day);
    const bool hers = her != 0xFF;
    if (!whole) {
        c.frame(40, y + 6, W - 80, 500, 0xFF3A68B8, 3);
        c.line(40, y + 6, W - 40, y + 506, 0xFF3A68B8, 2); c.line(W - 40, y + 6, 40, y + 506, 0xFF3A68B8, 2);
        c.box(W * .5f - 230, y + 190, 460, 120, PAPER);
        pencil(ko() ? L"\uae30\uc0ac \ub4e4\uc5b4\uac08 \uc790\ub9ac" : L"to come", 58, W * .5f - 230, y + 208, 460);
    } else y += c.text(train ? lasttrain::word(lasttrain::Headline,ko()) : hers ? fame::print(her, fame::Headline, 0, ko()) : std::wstring(ko() ? s.head->ko : s.head->en), heavy(), pen::size(hers ? 62.f : 70.f), INK, 38, y, W - 70, Canvas::LEFT, true, false, true, .95f) + 14;
    if (whole) art(c, train ? "rain" : hers ? "croft" : s.art, 40, y, 440, 330);
    Flow r{c, 504, y - 4, 440};
    if (whole) {
    r.para(train ? lasttrain::word(lasttrain::Lead,ko()) : hers ? fame::print(her, fame::Standfirst, 0, ko()) : text((s.key + ".a").c_str()), 33, .4f, INK);
    r.para(train ? lasttrain::word(lasttrain::Copy,ko()) : hers ? fame::print(her, fame::Inside, fame::print(her, fame::Inside, 1, ko()).empty() ? 0 : 1, ko()) : text((s.key + ".b").c_str()), 33, 0, INK);
    }
    const int n = many("brief", "");
    std::wstring head, said;
    float b0;
    if (!whole) b0 = y + 506;
    else if (fame::level_news(day, ko(), head, said)) {     // where she has got to since yesterday
        Flow f{c, 40, y + 350, 440};
        f.para(head, 27, .12f, INK, Canvas::LEFT, true); f.para(said, 27, .3f, INK);
        b0 = f.y;
    } else b0 = brief_at(c, (day * 5) % n, 40, y + 350, 440, 28);
    if (whole && r.y - b0 > 150) b0 = brief_at(c, (day * 5 + 5) % n, 40, b0 + 8, 440, 28);
    y = (std::max)(r.y, b0) + 14;
    c.line(34, y, W - 34, y, INK, 3); y += 14;
    const float room = 1240 - y;
    if (room > 120) {
        const auto column = [&](float x, float from, int i, int most) {     // short ones until the foot of the page
            for (int k = 0; k < most && from < 1236; ++k, ++i) {
                const std::wstring b = text("brief", (day * 5 + i) % n);
                const size_t cut = b.find(L':');
                const float need = c.text(b.substr((std::min)(b.size(), cut + 2)), pen::serif(), pen::size(26), 0x00000000, x, from, 290, Canvas::LEFT, false, false, true) + 34;
                if (from + need > 1240) continue;
                from = brief_at(c, (day * 5 + i) % n, x, from, 290, 26) + 6;
            }
            return from;
        };
        column(40, y, 6, 6);
        c.line(344, y + 4, 344, 1230, 0x80302820, 1);
        c.line(656, y + 4, 656, 1230, 0x80302820, 1);
        const Story t = second(day);
        std::vector<std::wstring> hers2;
        const bool talk = press::interview(day, ko(), head, hers2);
        const float hh = c.text(talk ? head : std::wstring(ko() ? t.head->ko : t.head->en), heavy(), pen::size(30), INK, 356, y, 290, Canvas::LEFT, true, false, true);
        Flow m{c, 356, y + hh + 6, 290};
        if (talk) {                                         // what she said to Toby Ferris, as he found it on his hand
            for (const auto& q : hers2) if (m.y + c.text(q, pen::serif(), pen::size(26), 0x00000000, 356, m.y, 290, Canvas::LEFT, false, false, true) < 1200) m.para(q, 26, .4f, INK);
            m.para(ko() ? L"\ud1a0\ube44 \ud398\ub9ac\uc2a4 \uae30\uc790" : L"Toby Ferris", 22, .3f, SOFT, Canvas::RIGHT, false, !ko());
        } else {
        const std::wstring first = text((t.key + ".a").c_str());
        const float tall_ = c.text(first, pen::serif(), pen::size(26), 0x00000000, 356, m.y, 290, Canvas::LEFT, false, false, true);
        m.para(first, m.y + tall_ > 1240 ? 26 * (std::max)(.72f, (1236 - m.y) / tall_) : 26.f, .4f, INK);
        }
        column(356, m.y + 4, 12, 4);
        const bool full = room < 430 && press::box(day, ko(), head, said);          // no room for both: hers goes first
        if (!full) {
        c.box(668, y, 278, (std::min)(room - 8, 210.f), INK);
        c.text(text("inside"), heavy(), pen::size(28), PAPER, 668, y + 12, 278, Canvas::CENTRE, true);
        c.text(L"2   " + text("inside.2"), pen::serif(), pen::size(22), PAPER, 686, y + 58, 246, Canvas::LEFT, false, false, true);
        c.text(L"3   " + text("inside.3"), pen::serif(), pen::size(22), PAPER, 686, y + 130, 246, Canvas::LEFT, false, false, true);
        }
        const float at = full ? y : y + 224, tall = 1238 - at;         // somebody who paid for the space
        if (tall > 185 && press::box(day, ko(), head, said)) {              // a sentence of hers, or what was wrong with it
            c.frame(668, at, 278, tall, INK, 5);
            const float h1 = c.text(head, heavy(), pen::size(26), INK, 680, at + 16, 254, Canvas::CENTRE, true, false, true);
            c.line(760, at + 24 + h1, 854, at + 24 + h1, INK, 2);
            float px = 25;
            while (px > 17 && c.text(said, pen::serif(), pen::size(px), 0x00000000, 688, at, 238, Canvas::CENTRE, false, false, true) > tall - h1 - 46) px -= 1;
            c.text(said, pen::serif(), pen::size(px), INK, 688, at + 34 + h1, 238, Canvas::CENTRE, false, false, true);
        } else if (tall > 185) {
            const std::wstring show = text("show", (day * 3) % many("show", ""));
            const size_t cut = show.find(L'\n');
            c.frame(668, at, 278, tall, INK, 5); c.frame(676, at + 8, 262, tall - 16, INK, 1.5f);
            const float lift = (std::max)(0.f, (tall - 170) * .5f);
            const float h1 = c.text(show.substr(0, cut), heavy(), pen::size(34), INK, 684, at + 18 + lift, 246, Canvas::CENTRE, true, false, true);
            c.line(760, at + 26 + lift + h1, 854, at + 26 + lift + h1, INK, 3);
            c.text(show.substr(cut + 1), pen::serif(), pen::size(24), INK, 688, at + 34 + lift + h1, 238, Canvas::CENTRE, false, !ko(), true);
        }
    }
}
// What the police had to do the day before, and who has died of it (minds:: and watch::): asked on the control thread, printed on any.
struct Late { int day = -1; std::vector<std::wstring> dead, police; };
std::mutex g_late_lock;
Late g_late;
Late asked(int day) {
    Late l;
    l.day = day;
    const int since = (year::today() - day + 365) % 365;
    if (since > 7) return l;
    int count = year::count() - citizens::day_of_year(0);
    if (count < 0) count += 365;
    count -= since;                                         // days since the town began, as the citizens count them
    minds::Dead d[6];
    const int n = minds::dead(d, 6);
    for (int i = 0; i < n && l.dead.size() < 3; ++i) {
        const int fell = int(std::floor((d[i].minute - 240) / 1440)), buried = int(std::floor(d[i].funeral / 1440));
        if (count <= fell || count > buried) continue;
        const std::wstring s = minds::notice(d[i].citizen, ko());
        if (!s.empty()) l.dead.push_back(s);
    }
#if __has_include("city_watch.h")
    for (int i = 0; i < 4; ++i) { const std::wstring s = watch::report(count - 1, i, ko()); if (s.empty()) break; l.police.push_back(s); }
#endif
    return l;
}
void ask(int day) {
    Late l = asked(day);
    const std::lock_guard<std::mutex> hold(g_late_lock);
    g_late = std::move(l);
}
void top_of(Canvas& c, int page, int day, const char* what) {
    c.text(date_words(day), pen::serif(), pen::size(17), SOFT, 40, 22, 400);
    c.text(text("name"), pen::serif(), pen::size(17), SOFT, 300, 22, 380, Canvas::CENTRE, false, !ko());
    c.text(std::to_wstring(page), L"Georgia", 22, INK, W - 140, 18, 100, Canvas::RIGHT, true);
    c.line(34, 48, W - 34, 48, INK, 1.5f);
    c.text(text(what), heavy(), pen::size(34), INK, 40, 56, W - 80, Canvas::LEFT, true);
    c.line(34, 104, W - 34, 104, INK, 4);
}
void town(Canvas& c, int day) {
    Late late;
    { const std::lock_guard<std::mutex> hold(g_late_lock); if (g_late.day == day) late = g_late; }
    top_of(c, 2, day, "town");
    if (quiet(day)) { Flow f{c, 170, 420, W - 340}; f.para(text("quiet.a"), 34, 1.f, INK, Canvas::CENTRE); f.para(text("quiet.b"), 34, 0, INK, Canvas::CENTRE); return; }
    const Story s = second(day);
    float y = story_at(c, s, 40, 114, 560, 46, 30, false);
    art(c, s.art, 40, y + 4, 560, 230);
    y += 244;
    const int n = many("brief", "");
    c.line(620, 116, 620, y, 0x80302820, 1);
    float b = 114;
    if (!late.dead.empty()) {
        Flow f{c, 652, b + 14, 278};
        f.para(ko() ? L"\ubd80\uace0" : L"DEATHS", 24, .3f, INK, Canvas::CENTRE, true);
        for (const auto& q : late.dead) f.para(q, 23, .4f, INK);
        c.frame(638, b + 2, 306, f.y - b, INK, 5);
        b = f.y + 14;
    }
    if (!late.police.empty()) {
        Flow f{c, 638, b, 306};
        f.para(ko() ? L"\uacbd\ucc30\uc11c\uc5d0\uc11c" : L"FROM THE POLICE", 24, .15f, INK, Canvas::LEFT, true);
        for (const auto& q : late.police) f.para(q, 24, .35f, INK);
        b = f.y;
        c.line(638, b, 944, b, 0x80302820, 1); b += 10;
    }
    for (int i = 2; i < 5 && b < y - 90; ++i) { b = brief_at(c, (day * 5 + i) % n, 638, b, 306, 25); if (i < 4) { c.line(638, b, 944, b, 0x80302820, 1); b += 10; } }
    y = (std::max)(y, b) + 10;
    c.line(34, y, W - 34, y, INK, 4);
    c.text(text("mail"), heavy(), pen::size(30), INK, 40, y + 8, W - 80, Canvas::LEFT, true);
    y += 58;
    const int m = many("mail", "");
    float col[2] = {y, y};
    fame::Story news[4];
    const int fresh = fame::stories(day, 8.f, news, 4);
    std::vector<std::wstring> hers;                         // what people write in about her, for a week
    for (int i = 0; i < fresh; ++i) if (news[i].stage >= fame::FrontPage && news[i].stage <= fame::Letters) for (int k = 0; k < 4; ++k) { const auto t = fame::print(news[i].chapter, fame::Letter, k, ko()); if (!t.empty() && hers.size() < 3) hers.push_back(t.compare(0, 4, L"Sir,") ? (ko() ? L"\ud3b8\uc9d1\uc790\uaed8. " : L"Sir, ") + t : t); }
    for (int i = 0; i < 11 + int(hers.size()); ++i) {       // letters, always into the shorter column
        const int k = col[0] <= col[1] ? 0 : 1;
        const std::wstring t = i < int(hers.size()) ? hers[size_t(i)] : text("mail", (day * 3 + i - int(hers.size())) % m);
        const float h = c.text(t, pen::serif(), pen::size(28), 0x00000000, 40.f + k * 466, col[k], 432, Canvas::LEFT, false, false, true);
        if (col[k] + h > 1240) continue;
        c.text(t, pen::serif(), pen::size(28), INK, 40.f + k * 466, col[k], 432, Canvas::LEFT, false, false, true);
        col[k] += h + 14;
        c.line(40.f + k * 466, col[k] - 8, 40.f + k * 466 + 90, col[k] - 8, INK, 2);
    }
    c.line(489, y, 489, 1234, 0x80302820, 1);
}
void useful(Canvas& c, int day) {
    top_of(c, 3, day, "sky");
    const auto w = year::word_of(day), t = year::word_of((day + 1) % 365);
    static const int warm[10] = {-1, 2, 6, 9, 12, 15, 18, 22, 26, 30};
    const auto line = [&](char sky) { char k[8] = "sky.?"; k[4] = sky; return text(k); };
    // the day
    sky_art(c, w.sky, w.mark, 44, 118);
    wchar_t d[24];
    swprintf_s(d, L"%d\u00b0", warm[(std::min)(9, (std::max)(0, w.warm))]);
    c.text(d, L"Georgia", 76, INK, 210, 124, 190, Canvas::LEFT, true);
    Flow f{c, 40, 262, 440};
    std::wstring s = line(w.sky);
    if (w.mark == 'F') s = text("sky.F") + L" " + s;
    if (w.mark == 'x') s = text("sky.x") + L" " + s;
    f.para(s, 25, .4f, INK);
    if (w.wind >= 8) f.para(text("sky.gale"), 25, .4f, INK, Canvas::LEFT, true);
    const auto sun = year::sun_hours(day);
    c.text(text("sky.sun", tides::clock(sun.rise)) + L"     " + text("sky.set", tides::clock(sun.set)), pen::serif(), pen::size(21), SOFT, 40, f.y, 440);
    f.y += 40;
    f.para(text("sky.next") + L": " + line(t.sky), 22, 0, SOFT, Canvas::LEFT, false, true);
    // the water
    const float x0 = 512, ww = 430;
    c.text(text("tide"), heavy(), pen::size(28), INK, x0, 114, ww, Canvas::LEFT, true);
    const float top = 168, tall = 130;
    std::vector<float> xy;
    for (int i = 0; i <= 96; ++i) { xy.push_back(x0 + ww * i / 96.f); xy.push_back(top + tall * (1 - tide::printed(tide::level(day,i*.25)) / 3.f)); }
    auto fill = xy;
    for (float q : {x0 + ww, top + tall, x0, top + tall}) fill.push_back(q);
    c.shape(fill, 0x60504C48); c.lines(xy, INK, 3); c.line(x0, top + tall, x0 + ww, top + tall, INK, 2);
    for (int i = 0; i <= 8; ++i) { c.line(x0 + ww * i / 8, top + tall, x0 + ww * i / 8, top + tall + 7, INK, 1.5f); if (i % 2 == 0) c.text(std::to_wstring(i * 3), L"Georgia", 15, SOFT, x0 + ww * i / 8 - 20, top + tall + 8, 40, Canvas::CENTRE); }
    const tide::Page table(day);
    for (int i=0;i<table.count;++i) {
        const auto q=table.row[i];
        wchar_t v[32];
        swprintf_s(v,L"%02d.%02d   %.2f m",q.minute/60,q.minute%60,q.metres);
        const float x=x0+220*(i%2), y0=330.f+28*(i/2);
        c.text(text(q.high ? "flood" : "ebb"),pen::serif(),pen::size(19),SOFT,x,y0,60);
        c.text(v,L"Georgia",20,INK,x+58,y0,152,Canvas::LEFT,true);
    }
    c.text(ko() ? L"\ubc00\ubb3c\uc740 \ubaa8\ub798\ud1b1 \uc0ac\uc774 \ubb3c\uae38\ubd80\ud130 \ucc28\uc624\ub978\ub2e4." : L"The flood comes back through the runnels first.",
           pen::serif(),pen::size(18),SOFT,x0,411,ww,Canvas::LEFT,false,!ko());
    float y = (std::max)(f.y, 438.f) + 22;
    c.line(496, 118, 496, y - 12, 0x80302820, 1);
    c.line(34, y, W - 34, y, INK, 4);
    if (quiet(day)) return;
    c.text(text("ads"), heavy(), pen::size(30), INK, 40, y + 8, 640, Canvas::LEFT, true);
    c.text(text("ads.rate"), pen::serif(), pen::size(19), SOFT, 540, y + 16, 402, Canvas::RIGHT, false, !ko());
    y += 62;
    // The pipe-fitter advertises free from the day of the letters until he has found something.
    const bool fitter = day >= almanac::day_of(5, 31) && day < almanac::day_of(8, 31);
    const int m = many("ad", "");
    float col[3] = {y, y, y};
    for (int i = 0, k = day * 5 % m; i < m; ++i) {
        int which = fitter && i == 0 ? 1 : k;
        if (!(fitter && i == 0)) { k = (k + 1) % m; if (which == 1) continue; }
        const int q = int(std::min_element(col, col + 3) - col);
        const float x = 38 + q * 305.f;
        const std::wstring t2 = i == 1 && shen_news::played.load() ? shen_news::notice(ko()) : text("ad", which); // DAGGER shen
        const bool bold = (which * 7) % 5 == 0;
        const float h = c.text(t2, pen::serif(), pen::size(23), 0x00000000, x + 12, col[q] + 10, 270, Canvas::LEFT, bold, false, true) + 20;
        if (col[q] + h > 1240) { if (*std::min_element(col, col + 3) > 1160) break; col[q] += 1; if (i > 20) break; continue; }
        c.frame(x, col[q], 294, h, INK, bold ? 4.f : 1.5f);
        c.text(t2, pen::serif(), pen::size(23), INK, x + 12, col[q] + 10, 270, Canvas::LEFT, bold, false, true);
        col[q] += h + 11;
    }
}
}

class Courier final : public Leaves {
    Mark top_;
    Later small_;                                   // the front page as it lies on the pile
    int small_day_ = -1;
    bool small_ko_ = false;
    int small_fame_ = -1;
    static constexpr int SW = courier::W / 2, SH = 372;
    int count() const override { return 3; }
    void extent(int& w, int& h) const override { w = courier::W; h = courier::H; }
    bool halves() const override { return false; }
    const char* rustle() const override { return "paper_big"; }
    const char* down() const override { return "paper_fold"; }
    Painter painter(int page) const override {
        courier::ask(day_);
        return painted(courier::W, courier::H, [page, day = day_](paint::Canvas& c) {
            courier::sheet(c, page, day);
            if (page == 0) courier::front(c, day); else if (page == 1) courier::town(c, day); else courier::useful(c, day);
            c.speckle(uint32_t(day * 3 + page), .05f);
        });
    }
    static Pixels half(int day) {                   // its upper half, at half the size
        paint::Canvas c(courier::W, courier::H);
        courier::sheet(c, 0, day);
        courier::front(c, day);
        const auto& px = c.rgba();
        Pixels out(size_t(SW) * SH);
        for (int y = 0; y < SH; ++y) for (int x = 0; x < SW; ++x) {
            uint32_t sum[3] = {};
            for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) { const uint32_t v = px[size_t(y * 2 + 10 + j) * courier::W + size_t(x * 2 + i)]; for (int k = 0; k < 3; ++k) sum[k] += v >> (8 * k) & 255; }
            for (uint32_t& v : sum) v = (std::min)(255u, v / 4);
            out[size_t(y) * SW + size_t(x)] = 0xFF000000u | sum[2] << 16 | sum[1] << 8 | sum[0];
        }
        return out;
    }
public:
    using Leaves::Leaves;
    void idle(Play& p, float) override {
        if (!top_.there) top_ = p.mark("paper_top");
        const int edition = press::stamp() ^ (lasttrain::printed(p.day) ? 0x19620119 : 0);
        if (!top_.there || (small_day_ == p.day && small_ko_ == ko() && small_fame_ == edition)) return;
        small_day_ = p.day; small_ko_ = ko(); small_fame_ = edition;
        small_.ask([day = p.day]() { return half(day); });
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        const Pixels* const px = small_.get();
        if (!top_.there || !px) return;
        const int id = canvas("courier_today", SW, SH, *px, uint64_t(small_day_ * 2 + int(small_ko_)) + 1 + uint64_t(small_fame_ + 1) * 1000);
        if (id < 0) return;
        const float wide = .376f, deep = .286f;
        roomgl::Screen c;
        c.room = p.at; c.picture = id;
        float a[3], b[3];
        near_mark(top_, -wide * .5f, .001f, 0, c.o);
        near_mark(top_, wide * .5f, .001f, 0, a);
        near_mark(top_, -wide * .5f, .001f, -deep, b);
        for (int i = 0; i < 3; ++i) { c.u[i] = a[i] - c.o[i]; c.v[i] = b[i] - c.o[i]; }
        c.s0 = .012f; c.s1 = .988f; c.t0 = .004f; c.t1 = .996f; c.rough = .8f;
        s.push_back(c);
    }
    bool view(float* from, float* look) override {
        for (int i = 0; i < 3; ++i) { from[i] = eye_[i]; look[i] = at_[i]; }
        look[1] -= .45f;
        return true;
    }
};
// For whoever has a paper lying about: k.use('paper..', ..). The pile with today's front on it needs k.mark('paper_top', ..)
// at the middle of its near edge.
std::unique_ptr<Thing> make_courier(const float* p) { return std::make_unique<Courier>(p); }
static Registered r_paper("paper", [](const std::string&, const float* p) { return make_courier(p); });
