// See look.h.
#include "look.h"
#include "shortage.h"

#include <cmath>
#include <map>
#include <tuple>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")

namespace trmod {
namespace look {

using namespace Gdiplus;

namespace {

// One line of text as it is drawn: words, and keys between them.
struct Run {
    std::wstring text;
    keys::Cap cap;
    bool key = false;
};
std::vector<Run> runs_of(const std::wstring& t) {
    std::vector<Run> out;
    size_t i = 0;
    while (i < t.size()) {
        if (t[i] == L'{') {
            const size_t e = t.find(L'}', i);
            if (e != std::wstring::npos && e > i + 1 && e - i < 18) {
                Run r;
                r.key = true;
                r.cap = keys::cap(t.c_str() + i + 1, int(e - i - 1));
                if (r.cap.there) out.push_back(r);
                i = e + 1;
                continue;
            }
        }
        size_t e = t.find(L'{', i + 1);
        if (e == std::wstring::npos) e = t.size();
        if (out.empty() || out.back().key) out.push_back({});
        out.back().text += t.substr(i, e - i);
        i = e;
    }
    return out;
}

// GDI+ fonts may not be used by two threads at once: each has its own.
const Font* font(const Page& p, Face face, float size) {
    thread_local std::map<std::tuple<const void*, int, int>, Font*> kept;
    const FontFamily* const f = face == Strong ? p.f.strong : p.f.text;
    const int px = int(std::lround(size * p.s * 4)), style = face == Strong && p.f.strong_is_bold ? FontStyleBold : FontStyleRegular;
    Font*& q = kept[{f, px, style}];
    if (!q) q = new Font(f, px / 4.f, style, UnitPixel);
    return q;
}
const StringFormat* form() {
    thread_local StringFormat* f = nullptr;
    if (!f) {
        f = new StringFormat(StringFormat::GenericTypographic());
        f->SetFormatFlags(f->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    }
    return f;
}
float words_width(const Page& p, const std::wstring& t, float size, Face face) {   // in design units
    if (t.empty()) return 0;
    RectF r;
    p.g->MeasureString(t.c_str(), int(t.size()), font(p, face, size), PointF(0, 0), form(), &r);
    return r.Width / p.s;
}
void grow(const Page& p, float x, float y, float w, float h);
void words(const Page& p, const std::wstring& t, float x, float cy, float size, uint32_t c, float alpha, Face face) {
    if (t.empty()) return;
    if (p.reach) { grow(p, x - size * .1f, cy - size, words_width(p, t, size, face) + size * .2f, size * 2); return; }
    const FontFamily* const f = face == Strong ? p.f.strong : p.f.text;
    const int style = face == Strong && p.f.strong_is_bold ? FontStyleBold : FontStyleRegular;
    // The middle of a capital, or of a Korean syllable, stands on the middle of the line.
    const float up = float(f->GetCellAscent(style)) / float(f->GetEmHeight(style)) - .35f;
    SolidBrush b(rgb(c, alpha * p.a));
    p.g->DrawString(t.c_str(), int(t.size()), font(p, face, size), PointF(p.X(x), std::floor(p.Y(cy) - up * size * p.s + .5f)), form(), &b);
}
void grow(const Page& p, float x, float y, float w, float h) {
    const RectF r(p.X(x), p.Y(y), w * p.s, h * p.s);
    if (p.a <= 0 || r.Width <= 0 || r.Height <= 0) return;
    if (p.reach->Width <= 0) *p.reach = r;
    else RectF::Union(*p.reach, RectF(*p.reach), r);
}
void round_path(GraphicsPath& q, float x, float y, float w, float h, float r) {
    r = (std::min)(r, (std::min)(w, h) * .5f);
    const float d = r * 2;
    q.AddArc(x, y, d, d, 180, 90); q.AddArc(x + w - d, y, d, d, 270, 90);
    q.AddArc(x + w - d, y + h - d, d, d, 0, 90); q.AddArc(x, y + h - d, d, d, 90, 90);
    q.CloseFigure();
}
constexpr float kCap = 1.36f;             // a cap's height to the text beside it
constexpr float kGap = .42f;              // and the gap after it

FontFamily* first_of(std::initializer_list<const wchar_t*> names) {
    for (const wchar_t* n : names) {
        auto* f = new FontFamily(n);
        if (f->IsAvailable()) return f;
        delete f;
    }
    return FontFamily::GenericSansSerif()->Clone();
}

}  // namespace

bool ready() {
    static const bool ok = [] {
        GdiplusStartupInput in;
        ULONG_PTR token = 0;
        return GdiplusStartup(&token, &in, nullptr) == Ok;
    }();
    return ok;
}

Faces faces(bool korean, const wchar_t* named) {
    if (!ready()) return {};
    static const Faces latin = {first_of({L"Segoe UI", L"Tahoma", L"Arial"}), first_of({L"Segoe UI Semibold", L"Segoe UI", L"Tahoma"}), false};
    static const Faces hangul = {first_of({L"Malgun Gothic", L"Gulim", L"Segoe UI"}), first_of({L"Malgun Gothic", L"Gulim", L"Segoe UI"}), true};
    if (named && *named && (!korean || _wcsicmp(named, L"Malgun Gothic"))) {
        static SRWLOCK lock = SRWLOCK_INIT;
        static std::map<std::wstring, Faces> kept;
        shortage::Hold hold(lock);
        auto at = kept.find(named);
        if (at == kept.end()) {
            auto* f = new FontFamily(named);
            Faces q = korean ? hangul : latin;
            if (f->IsAvailable()) q = {f, f, true}; else delete f;
            at = kept.emplace(named, q).first;
        }
        const Faces q = at->second;
        hold.done();
        return q;
    }
    return korean ? hangul : latin;
}

void prepare(Graphics& g) {
    g.SetCompositingMode(CompositingModeSourceOver);
    g.SetCompositingQuality(CompositingQualityHighSpeed);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
}

Page page(Graphics& g, int w, int h, int top, bool korean, const wchar_t* named) {
    Page p;
    p.g = &g;
    p.f = faces(korean, named);
    p.s = (std::min)(float(w) / 1920.f, float(h) / 1080.f);
    p.ox = (float(w) - 1920.f * p.s) * .5f;
    p.oy = (float(h) - 1080.f * p.s) * .5f;
    p.left = -p.ox / p.s;
    p.top = -p.oy / p.s;
    p.right = 1920 + p.ox / p.s;
    p.bottom = 1080 + p.oy / p.s;
    p.oy -= float(top);
    return p;
}

Color rgb(uint32_t c, float alpha) {
    const float a = alpha < 0 ? 0 : alpha > 1 ? 1 : alpha;
    return Color(BYTE(a * 255 + .5f), BYTE(c >> 16), BYTE(c >> 8), BYTE(c));
}

void box(const Page& p, float x, float y, float w, float h, uint32_t c, float alpha, float round) {
    if (p.reach) { grow(p, x, y, w, h); return; }
    SolidBrush b(rgb(c, alpha * p.a));
    if (round <= 0) { p.g->FillRectangle(&b, p.X(x), p.Y(y), w * p.s, h * p.s); return; }
    GraphicsPath q;
    round_path(q, p.X(x), p.Y(y), w * p.s, h * p.s, round * p.s);
    p.g->FillPath(&b, &q);
}
void frame(const Page& p, float x, float y, float w, float h, uint32_t c, float alpha, float round, float thick) {
    if (p.reach) { grow(p, x - thick, y - thick, w + 2 * thick, h + 2 * thick); return; }
    Pen pen(rgb(c, alpha * p.a), (std::max)(1.f, thick * p.s));
    GraphicsPath q;
    round_path(q, p.X(x), p.Y(y), w * p.s, h * p.s, round * p.s);
    p.g->DrawPath(&pen, &q);
}
std::vector<RectF>* plates_seen = nullptr;
void plate(const Page& p, float x, float y, float w, float h, int dense, bool has_keys) {
    if (plates_seen && !p.reach) plates_seen->push_back(RectF(p.X(x), p.Y(y), w * p.s, h * p.s));
    box(p, x, y, w, h, Ground, float(dense) / 255, 8);
    if (has_keys) box(p, x + 8, y, w - 16, 3, Gold, .95f);
}

float cap_width(const Page& p, const keys::Cap& c, float high) {
    const float size = high * .60f;
    switch (c.shape) {
        case keys::Plain: return (std::max)(high, words_width(p, c.text, size, Strong) + high * .52f);
        case keys::Pill: return (std::max)(high * 1.3f, words_width(p, c.text, size * .92f, Strong) + high * .66f);
        case keys::MouseLeft: case keys::MouseRight: case keys::MouseMiddle: case keys::MouseRoll: return high * .74f;
        case keys::ArrowUpDown: case keys::ArrowLeftRight: case keys::ArrowAround: return high * 1.5f;
        default: return high;
    }
}

void cap(const Page& p, const keys::Cap& c, float x, float cy, float high, float alpha) {
    const float w = cap_width(p, c, high), y = cy - high * .5f, t = (std::max)(1.5f, high * .05f), cx = x + w * .5f;
    if (p.reach) { grow(p, x - t, y - t, w + 2 * t, high + 2 * t); return; }
    const float a = alpha * p.a;
    SolidBrush ink(rgb(Paper, a));
    const auto tri = [&](float mx, float my, float r, int way) {        // 0 up, 1 right, 2 down, 3 left
        static const float d[4][3][2] = {{{0, -1}, {.95f, .75f}, {-.95f, .75f}}, {{1, 0}, {-.75f, .95f}, {-.75f, -.95f}},
                                         {{0, 1}, {.95f, -.75f}, {-.95f, -.75f}}, {{-1, 0}, {.75f, .95f}, {.75f, -.95f}}};
        PointF q[3];
        for (int i = 0; i < 3; ++i) q[i] = PointF(p.X(mx + d[way][i][0] * r), p.Y(my + d[way][i][1] * r));
        p.g->FillPolygon(&ink, q, 3);
    };
    switch (c.shape) {
        case keys::Plain: case keys::ArrowUp: case keys::ArrowDown: case keys::ArrowLeft: case keys::ArrowRight: case keys::ArrowUpDown: case keys::ArrowLeftRight: case keys::ArrowAround:
            box(p, x, y, w, high, 0x05090C, .62f * alpha, high * .2f);
            frame(p, x, y, w, high, Paper, .62f * alpha, high * .2f, t);
            break;
        case keys::Pill:
            box(p, x, y + high * .06f, w, high * .88f, 0x05090C, .62f * alpha, high * .44f);
            frame(p, x, y + high * .06f, w, high * .88f, Paper, .62f * alpha, high * .44f, t);
            break;
        case keys::Round: case keys::Cross: case keys::Ring: case keys::Square: case keys::Triangle:
            box(p, x, y, high, high, 0x05090C, .62f * alpha, high * .5f);
            frame(p, x, y, high, high, Paper, .62f * alpha, high * .5f, t);
            break;
        default: break;
    }
    Pen pen(rgb(Paper, a), (std::max)(1.5f, high * .085f * p.s));
    const float r = high * .23f;
    switch (c.shape) {
        case keys::Plain: case keys::Round: case keys::Pill: {
            const float size = high * (c.shape == keys::Pill ? .55f : .60f);
            words(p, c.text, cx - words_width(p, c.text, size, Strong) * .5f, cy, size, Paper, alpha, Strong);
            break;
        }
        case keys::Cross:
            p.g->DrawLine(&pen, p.X(cx - r), p.Y(cy - r), p.X(cx + r), p.Y(cy + r));
            p.g->DrawLine(&pen, p.X(cx - r), p.Y(cy + r), p.X(cx + r), p.Y(cy - r));
            break;
        case keys::Ring: p.g->DrawEllipse(&pen, p.X(cx - r), p.Y(cy - r), 2 * r * p.s, 2 * r * p.s); break;
        case keys::Square: p.g->DrawRectangle(&pen, p.X(cx - r * .9f), p.Y(cy - r * .9f), 1.8f * r * p.s, 1.8f * r * p.s); break;
        case keys::Triangle: {
            const PointF q[3] = {PointF(p.X(cx), p.Y(cy - r * 1.1f)), PointF(p.X(cx + r * 1.1f), p.Y(cy + r * .8f)), PointF(p.X(cx - r * 1.1f), p.Y(cy + r * .8f))};
            p.g->DrawPolygon(&pen, q, 3);
            break;
        }
        case keys::ArrowUp: tri(cx, cy, r, 0); break;
        case keys::ArrowRight: tri(cx, cy, r, 1); break;
        case keys::ArrowDown: tri(cx, cy, r, 2); break;
        case keys::ArrowLeft: tri(cx, cy, r, 3); break;
        case keys::ArrowUpDown: tri(cx - high * .34f, cy, r, 0); tri(cx + high * .34f, cy, r, 2); break;
        case keys::ArrowLeftRight: tri(cx - high * .34f, cy, r, 3); tri(cx + high * .34f, cy, r, 1); break;
        case keys::ArrowAround: {
            const float s = high * .165f;
            tri(cx - high * .46f, cy, s, 3); tri(cx + high * .46f, cy, s, 1); tri(cx, cy - high * .24f, s, 0); tri(cx, cy + high * .24f, s, 2);
            break;
        }
        case keys::PadUp: case keys::PadDown: case keys::PadLeft: case keys::PadRight: case keys::PadUpDown: case keys::PadLeftRight: case keys::PadAll: {
            const float arm = high * .30f, half = high * .47f;
            const bool lit[4] = {c.shape == keys::PadUp || c.shape == keys::PadUpDown || c.shape == keys::PadAll,
                                 c.shape == keys::PadRight || c.shape == keys::PadLeftRight || c.shape == keys::PadAll,
                                 c.shape == keys::PadDown || c.shape == keys::PadUpDown || c.shape == keys::PadAll,
                                 c.shape == keys::PadLeft || c.shape == keys::PadLeftRight || c.shape == keys::PadAll};
            box(p, cx - arm * .5f, cy - arm * .5f, arm, arm, Paper, .45f * alpha);
            box(p, cx - arm * .5f, cy - half, arm, half - arm * .5f, Paper, (lit[0] ? 1.f : .30f) * alpha, high * .06f);
            box(p, cx + arm * .5f, cy - arm * .5f, half - arm * .5f, arm, Paper, (lit[1] ? 1.f : .30f) * alpha, high * .06f);
            box(p, cx - arm * .5f, cy + arm * .5f, arm, half - arm * .5f, Paper, (lit[2] ? 1.f : .30f) * alpha, high * .06f);
            box(p, cx - half, cy - arm * .5f, half - arm * .5f, arm, Paper, (lit[3] ? 1.f : .30f) * alpha, high * .06f);
            break;
        }
        case keys::MouseLeft: case keys::MouseRight: case keys::MouseMiddle: case keys::MouseRoll: {
            const float mw = high * .66f, mx = cx - mw * .5f, top = y + high * .04f, mh = high * .92f;
            box(p, mx, top, mw, mh, 0x05090C, .62f * alpha, mw * .48f);
            if (c.shape == keys::MouseLeft || c.shape == keys::MouseRight) {
                GraphicsPath q;
                round_path(q, p.X(mx), p.Y(top), mw * p.s, mh * p.s, mw * .48f * p.s);
                const GraphicsState kept = p.g->Save();
                p.g->SetClip(&q);
                box(p, c.shape == keys::MouseLeft ? mx : cx, top, mw * .5f, mh * .42f, Paper, alpha);
                p.g->Restore(kept);
            }
            frame(p, mx, top, mw, mh, Paper, .72f * alpha, mw * .48f, t);
            box(p, cx - high * .055f, top + mh * .14f, high * .11f, mh * .24f, Paper,
                (c.shape == keys::MouseMiddle || c.shape == keys::MouseRoll ? 1.f : .45f) * alpha, high * .05f);
            if (c.shape == keys::MouseRoll) { tri(cx, top + mh * .60f, high * .07f, 0); tri(cx, top + mh * .76f, high * .07f, 2); }
            break;
        }
    }
}

float width(const Page& p, const std::wstring& t, float size, Face face) {
    float x = 0;
    const auto runs = runs_of(t);
    for (size_t i = 0; i < runs.size(); ++i) {
        const auto& r = runs[i];
        x += r.key ? cap_width(p, r.cap, size * kCap) : words_width(p, r.text, size, face);
        if (r.key && i + 1 < runs.size()) x += size * (runs[i + 1].key ? .16f : kGap - .24f);
    }
    return x;
}
float line(const Page& p, const std::wstring& t, float x, float cy, float size, uint32_t c, float alpha, Face face) {
    const float from = x;
    const auto runs = runs_of(t);
    for (size_t i = 0; i < runs.size(); ++i) {
        const auto& r = runs[i];
        if (r.key) {
            cap(p, r.cap, x, cy, size * kCap, alpha);
            x += cap_width(p, r.cap, size * kCap);
            if (i + 1 < runs.size()) x += size * (runs[i + 1].key ? .16f : kGap - .24f);
        } else {
            words(p, r.text, x, cy, size, c, alpha, face);
            x += words_width(p, r.text, size, face);
        }
    }
    return x - from;
}
float centred(const Page& p, const std::wstring& t, float cx, float cy, float size, uint32_t c, float alpha, Face face) {
    const float w = width(p, t, size, face);
    line(p, t, cx - w * .5f, cy, size, c, alpha, face);
    return w;
}
float right(const Page& p, const std::wstring& t, float x, float cy, float size, uint32_t c, float alpha, Face face) {
    const float w = width(p, t, size, face);
    line(p, t, x - w, cy, size, c, alpha, face);
    return w;
}

float fitted(const Page& p, const std::wstring& t, float x, float cy, float wide, float size, uint32_t c, float alpha, Face face, int align) {
    std::wstring s = t;
    float w = width(p, s, size, face);
    if (w > wide && size > Small) {
        size = (std::max)(Small, size * wide / w * .995f);
        w = width(p, s, size, face);
    }
    while (w > wide && s.size() > 2) {
        s.resize(s.size() - (s.back() == L'\u2026' ? 2 : 1));
        while (!s.empty() && s.back() == L' ') s.pop_back();
        s += L'\u2026';
        w = width(p, s, size, face);
    }
    line(p, s, align < 0 ? x : align == 0 ? x + (wide - w) * .5f : x + wide - w, cy, size, c, alpha, face);
    return w;
}

std::vector<std::wstring> wrap(const Page& p, const std::wstring& t, float size, float wide, int most, Face face) {
    std::vector<std::wstring> out;
    std::wstring row;
    size_t i = 0;
    bool open = true;                                                // the last line may still take a word
    const auto push = [&] { out.push_back(row); row.clear(); };
    while (i <= t.size()) {
        size_t e = i;                                                // the next word; a key is one
        while (e < t.size() && t[e] != L' ' && t[e] != L'\n') ++e;
        std::wstring word = t.substr(i, e - i);
        const std::wstring next = row.empty() ? word : row + L" " + word;
        if (width(p, next, size, face) <= wide) row = next;
        else {
            if (!row.empty()) push();
            while (width(p, word, size, face) > wide && word.size() > 1) {   // wider than a line by itself
                size_t k = word.size() - 1;
                while (k > 1 && width(p, word.substr(0, k), size, face) > wide) --k;
                row = word.substr(0, k);
                push();
                word = word.substr(k);
            }
            row = word;
        }
        if (e >= t.size()) break;
        if (t[e] == L'\n') { push(); open = e + 1 < t.size(); }
        i = e + 1;
        if (!open) break;
    }
    if (!row.empty() || out.empty()) out.push_back(row);
    if (most > 0 && int(out.size()) > most) {
        out.resize(size_t(most));
        std::wstring& last = out.back();
        while (last.size() > 1 && width(p, last + L"\u2026", size, face) > wide) last.pop_back();
        while (!last.empty() && (last.back() == L' ' || last.back() == L',')) last.pop_back();
        last += L'\u2026';
    }
    return out;
}

std::vector<std::wstring> level(const Page& p, const std::wstring& t, float size, float wide, int most, Face face) {
    auto best = wrap(p, t, size, wide, most, face);
    if (best.size() < 2 || t.find(L'\n') != std::wstring::npos) return best;
    float low = wide * .5f, high = wide;
    for (int i = 0; i < 6; ++i) {                 // the narrowest that still takes no line more
        const float mid = (low + high) * .5f;
        auto now = wrap(p, t, size, mid, 0, face);
        if (now.size() <= best.size() && (most <= 0 || int(now.size()) <= most)) { high = mid; best = std::move(now); } else low = mid;
    }
    return best;
}

}  // namespace look
}  // namespace trmod
