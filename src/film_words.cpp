// See film_words.h.
#include "film_words.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "hud.h"
#include "keys.h"
#include "look.h"

namespace trmod { namespace filmwords {
namespace {

using look::Page;

constexpr float kRow = 46, kInBar = 112;             // a row of talk; so high must the black be for two of them
constexpr float kOne = 30, kTwo = 14;                // from the edge of the black to one row, to two
constexpr float kLow = kOne + kRow + kRow + 2;       // and so high for one row under a place
constexpr float kLeft = 96, kWide = 1560, kPlaceWide = 1100;

Sheet g_sheet[Parts];
size_t g_of[Parts] = {};                             // what each was made of
std::wstring g_low;                                  // the line that stands under a place, as long as it is said

float width_of(const Page& p, const std::vector<std::wstring>& rows) {
    float w = 0;
    for (const auto& r : rows) w = (std::max)(w, look::width(p, r, look::Speech));
    return w;
}

// A sheet as large as what `body` draws.
void make(Sheet& s, int w, int h, bool korean, const std::function<void(const Page&)>& body) {
    ++s.serial;
    s.x = s.y = s.w = s.h = 0;
    s.bgra.clear();
    if (!look::ready()) return;
    Gdiplus::RectF r;
    {
        Gdiplus::Bitmap dot(1, 1, PixelFormat32bppPARGB);
        Gdiplus::Graphics g(&dot);
        look::prepare(g);
        Page p = look::page(g, w, h, 0, korean);
        p.reach = &r;
        body(p);
    }
    if (r.Width <= 0 || r.Height <= 0) return;
    const int x0 = (std::max)(0, int(std::floor(r.X)) - 2), y0 = (std::max)(0, int(std::floor(r.Y)) - 2);
    const int x1 = (std::min)(w, int(std::ceil(r.X + r.Width)) + 2), y1 = (std::min)(h, int(std::ceil(r.Y + r.Height)) + 2);
    if (x1 <= x0 || y1 <= y0) return;
    s.x = x0; s.y = y0; s.w = x1 - x0; s.h = y1 - y0;
    s.bgra.assign(size_t(s.w) * size_t(s.h), 0);
    Gdiplus::Bitmap b(s.w, s.h, s.w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(s.bgra.data()));
    Gdiplus::Graphics g(&b);
    look::prepare(g);
    Page p = look::page(g, w, h, y0, korean);
    p.ox -= float(x0);
    body(p);
    g.Flush(Gdiplus::FlushIntentionSync);
}

// A place and a year: at the left of the lower black, level with what is said. Where there is no black, or it is taken, on a plate over
// the small map and over whoever speaks. Never on the bare picture: over snow nobody could read it.
void draw_caption(const Page& p, const std::wstring& t, float bar, bool up) {
    const auto rows = look::level(p, t, look::Speech, kPlaceWide, 2);
    const float high = kRow * float(rows.size());
    float y;
    if (bar >= kInBar && !up) y = p.bottom - bar + (rows.size() > 1 ? kTwo : kOne);
    else {
        y = (up ? p.bottom - bar - 26 : (std::min)(1080 * .755f - 30, p.bottom - bar - 160)) - 14 - high;
        look::plate(p, kLeft - 26, y - 14, width_of(p, rows) + 24 + 52, high + 28, look::Quiet);
    }
    look::box(p, kLeft, y + 5, 4, high - 10, look::Gold, 1, 2);
    for (size_t i = 0; i < rows.size(); ++i) look::line(p, rows[i], kLeft + 24, y + kRow * (float(i) + .5f), look::Speech, look::Paper);
}

void draw_line(const Page& p, const std::wstring& t, float said, float bar, bool low) {
    const bool in_bar = bar >= kInBar;
    auto rows = look::level(p, t, look::Speech, in_bar ? kWide : 1130.f);
    if (rows.size() > 2) {
        const std::wstring now = hud::piece(rows, (std::max)(0.f, said), 2);
        const size_t cut = now.find(L'\n');
        rows = {now.substr(0, cut)};
        if (cut != std::wstring::npos) rows.push_back(now.substr(cut + 1));
    }
    float y;
    if (in_bar) y = p.bottom - bar + (rows.size() > 1 ? kTwo : low ? kOne + kRow : kOne);
    else {
        const float wide = width_of(p, rows), high = 28 + kRow * float(rows.size()), foot = (std::min)(look::SpeechFoot, p.bottom - bar - 14);
        look::plate(p, 960 - wide / 2 - 30, foot - high, wide + 60, high, look::Quiet);
        y = foot - high + 14;
    }
    for (size_t i = 0; i < rows.size(); ++i) look::centred(p, rows[i], 960, y + kRow * (float(i) + .5f), look::Speech, look::Paper);
}

void draw_hint(const Page& p, bool korean, float held, float bar) {
    const std::wstring t = korean ? L"{space} \uae38\uac8c \ub20c\ub7ec \uac74\ub108\ub6f0\uae30" : L"{space} Hold to skip";
    const bool in_bar = bar >= 76;
    const float w = look::width(p, t, look::Small), x = 1920 - look::Margin - w - 22, y = in_bar ? p.top + (bar - 60) / 2 : 20;
    if (!in_bar) look::plate(p, x - 22, y, w + 44, 60);
    look::line(p, t, x, y + 26, look::Small, look::Paper);
    look::box(p, x, y + 50, w, 4, look::Paper, .26f, 2);
    if (held > 0) look::box(p, x, y + 50, w * (std::min)(1.f, held), 4, look::Gold, 1, 2);
}

// A place and a line at once: do they meet in the black, and how many rows has the line?
bool meet(int w, int h, bool korean, const std::wstring& place, const std::wstring& line, size_t& rows) {
    static std::wstring of;
    static bool yes = false;
    static size_t n = 1;
    const std::wstring now = std::to_wstring(w) + L" " + std::to_wstring(h) + (korean ? L"k" : L"e") + place + L"\n" + line;
    if (now != of && look::ready()) {
        of = now;
        Gdiplus::Bitmap dot(1, 1, PixelFormat32bppPARGB);
        Gdiplus::Graphics g(&dot);
        look::prepare(g);
        const Page p = look::page(g, w, h, 0, korean);
        const auto l = look::level(p, line, look::Speech, kWide);
        n = l.size();
        yes = kLeft + 24 + width_of(p, look::level(p, place, look::Speech, kPlaceWide, 2)) + 60 > 960 - width_of(p, l) / 2;
    }
    rows = n;
    return yes;
}

}  // namespace

const Sheet* draw(const Say& s, int w, int h) {
    const float scale = (std::min)(float(w) / 1920.f, float(h) / 1080.f);
    if (w < 64 || h < 64) { for (auto& q : g_sheet) q.density = 0; return g_sheet; }
    const float bar = (std::max)(0.f, s.bar) * float(h) / scale;
    const float dense[Parts] = {s.caption.empty() ? 0 : s.caption_in, s.line.empty() ? 0.f : s.thought ? .67f : 1.f, s.hint};
    const std::wstring size = std::to_wstring(w) + L" " + std::to_wstring(h) + L" " + std::to_wstring(int(bar)) + (s.korean ? L"k" : L"e");
    // They share the black: the place keeps its row, what is said goes under it and stays there; two rows of it need all the black, and the
    // place goes over it.
    bool up = false;
    size_t rows = 1;
    if (bar >= kInBar && dense[Caption] > 0 && dense[Line] > 0 && meet(w, h, s.korean, s.caption, s.line, rows)) {
        if (rows == 1 && bar >= kLow) g_low = s.line; else up = true;
    }
    const bool low = !s.line.empty() && s.line == g_low;
    if (!low) g_low.clear();
    const auto fresh = [&](Part k, const std::wstring& of) {
        const size_t q = std::hash<std::wstring>{}(size + of) | 1;
        g_sheet[k].density = (std::min)(1.f, (std::max)(0.f, dense[k]));
        if (g_sheet[k].density <= 0 || g_of[k] == q) return false;
        g_of[k] = q;
        return true;
    };
    if (fresh(Caption, (up ? L"^" : L"") + s.caption)) make(g_sheet[Caption], w, h, s.korean, [&](const Page& p) { draw_caption(p, s.caption, bar, up); });
    if (fresh(Line, (low ? L"_" : L"") + std::to_wstring(int((std::max)(0.f, s.said) * 40)) + s.line)) make(g_sheet[Line], w, h, s.korean, [&](const Page& p) { draw_line(p, s.line, s.said, bar, low); });
    if (fresh(Hint, std::to_wstring(int(keys::device())) + L" " + std::to_wstring(int(s.held * 250)))) make(g_sheet[Hint], w, h, s.korean, [&](const Page& p) { draw_hint(p, s.korean, s.held, bar); });
    return g_sheet;
}

bool leaving() { return keys::down(keys::Space) || keys::down(keys::Enter) || keys::down(keys::Back); }
bool touched() {
    static const keys::Key all[] = {keys::Space, keys::Enter, keys::Back, keys::Use, keys::Jump, keys::Fire, keys::Draw, keys::Roll, keys::Click, keys::Up, keys::Down, keys::Left, keys::Right};
    for (const auto k : all) if (keys::down(k)) return true;
    return false;
}

} }
